"""Run game routines from the compiled PRG on a 6502 with a flat address space.

Graphics and hardware waits are intercepted at subroutine boundaries. The bonus
transition runs its actual bitmap and text code. For route tests only the guard
timer is held. All movement, vault selection, collisions, scoring and progression
are performed by the game. Use VICE for real-time, sound and drive tests.
"""

import unittest
from collections import deque
from pathlib import Path

from py65.devices.mpu6502 import MPU

GAME = Path("build/raid-on-fort-knox-deluxe.prg")
SHAFT = 1 * 22 + 19
UP, LEFT, RIGHT, DOWN = range(4)
STEPS = (-22, -1, 1, 22)
JOY = (1, 4, 8, 2)
SPACE, GOLD, HALF = 0x20, 0x51, 0x57
PORT = 0xDC00


class Game:
    def __init__(self):
        self.cpu = MPU()
        self.ram = self.cpu.memory
        raw = GAME.read_bytes()
        start = int.from_bytes(raw[:2], "little")
        assert start == 0x0801 and start + len(raw) - 2 <= 0xD000
        self.ram[start : start + len(raw) - 2] = raw[2:]
        self.addr = {}
        for line in GAME.with_suffix(".lbl").read_text().splitlines():
            _, address, name = line.split()
            self.addr[name.lstrip(".")] = int(address, 16)
        self.ram[PORT] = 0xFF
        self.ram[1] = 0x35
        # Run the compiler startup code so the software stack and zero page
        # follow the linked program, including optional music builds.
        self.cpu.pc = int(raw[7 : raw.index(b"\0", 7)])
        for _ in range(30000):
            if self.cpu.pc == self.addr["main"]:
                break
            self.cpu.step()
        else:
            raise AssertionError("The PRG did not reach main")
        self.skip = {
            self.addr[name]
            for name in (
                "ui_splash",
                "ui_title",
                "ui_idle",
                "ui_level_start",
                "ui_count_step",
                "ui_bonus",
                "ui_death_step",
                "ui_over",
                "long_delay",
                "sweep_delay",
            )
            if name in self.addr
        }
        self.hooks = {}
        self.scans = 0
        self.write("level", 1)
        self.write("digit", 49)
        self.write("lives", 2)
        self.write("keycode", 64)
        self.write("sv", b"00000")
        self.write("sv", b"00000", 16)

    def queue_keys(self, trigger, keys):
        events = iter(keys)
        self.scans = 0

        def scan():
            self.scans += 1
            self.write("keycode", next(events, 64))

        self.hooks[self.addr[trigger]] = scan

    def call(self, name, limit=120000):
        cpu = self.cpu
        cpu.sp = 0xF6
        cpu.stPushWord(0x02FE)
        cpu.pc = self.addr[name]
        for _ in range(limit):
            pc = cpu.pc
            if pc == 0x02FF:
                if cpu.sp != 0xF6:
                    raise AssertionError(f"Unbalanced stack in {name}")
                return
            if pc in self.hooks:
                self.hooks[pc]()
            if pc in self.skip:
                cpu.pc = cpu.stPopWord() + 1
            else:
                cpu.step()
        raise AssertionError(f"{name} did not return, PC=${cpu.pc:04X}")

    def write(self, name, value, offset=0):
        pos = self.addr[name] + offset
        if isinstance(value, int):
            self.ram[pos] = value & 255
        else:
            self.ram[pos : pos + len(value)] = value

    def read(self, name, offset=0):
        return self.ram[self.addr[name] + offset]

    def data(self, name, size, offset=0):
        pos = self.addr[name] + offset
        return bytes(self.ram[pos : pos + size])

    def start(self, guards, maze=1):
        self.write("pal", maze)
        self.write("nguards", guards)
        self.write("vault", [guards] * 3)
        self.write("barperiod", 8)
        self.call("level_start")

    def player(self):
        return int.from_bytes(self.data("pp", 2), "little") - self.addr["shadow"]

    def tile(self, cell):
        return self.read("shadow", cell)

    def route(self, goal):
        start = self.player()
        queue = deque([(start, [])])
        seen = {start}
        while queue:
            pos, path = queue.popleft()
            if pos == goal:
                return path
            for d, step in enumerate(STEPS):
                nxt = pos + step
                if 0 <= nxt < 506 and nxt not in seen and self.tile(nxt) == SPACE:
                    seen.add(nxt)
                    queue.append((nxt, [*path, d]))
        raise AssertionError(f"No route from {divmod(start, 22)} to {divmod(goal, 22)}")

    def tick(self, direction):
        self.ram[PORT] = 255 ^ JOY[direction]
        self.write("jiffy", self.read("jiffy") + 1)
        for timer in range(4):
            self.write("tm", max(0, self.read("tm", timer) - 1), timer)
        self.write("tm", 255, 1)
        self.call("game_pass")
        if self.read("flow") == 1:
            raise AssertionError("Unexpected death")

    def step(self, direction):
        self.tick(direction)
        for _ in range(8):
            if not self.read("pcount"):
                return
            self.tick(direction)
        if self.read("pcount"):
            raise AssertionError("Movement did not settle")

    def walk(self, goal):
        for d in self.route(goal):
            self.step(d)
        if self.player() != goal:
            raise AssertionError(
                f"Stopped at {divmod(self.player(), 22)}, expected {divmod(goal, 22)}"
            )


class Gameplay(unittest.TestCase):
    def test_title_pages(self):
        g = Game()
        g.skip.add(g.addr["wait_frame"])
        # Startup relocates the demo code before the first bitmap wipe.
        size = g.addr["DemoEnd"] - g.addr["DemoStart"]
        g.write("DemoStart", g.data("demo_blob", size))
        g.call("flow_newgame")
        g.call("flow_title")
        for page, duration in enumerate((500, 500, 300, 300)):
            self.assertEqual(g.read("fl_page"), page)
            self.assertFalse(g.read("demo_on"))
            g.write("fl_t", (duration - 2).to_bytes(2, "little"))
            for _ in range(2):
                self.assertEqual(g.read("fl_page"), page)
                g.write("frame_lo", g.read("frame_lo") + 1)
                g.call("flow_idle", 500000)
        self.assertTrue(g.read("demo_on"))
        self.assertFalse(g.read("fl_active"))

    def test_credits_shortcut(self):
        g = Game()
        g.skip.add(g.addr["wait_frame"])
        g.call("flow_title")
        g.write("keycode", 20)  # C
        g.write("frame_lo", 1)
        g.call("flow_idle", 500000)
        self.assertEqual(g.read("fl_page"), 3)
        rows = {
            0: "CREDITS",
            2: "ORIGINAL VIC-20 GAME",
            3: "BY JOHN MOYNIHAN",
            4: "(C) COMMODORE 1982",
            7: "LOADER BY KRILL",
            8: "Oscar64 + Exomizer",
            11: "F1 OR FIRE TO PLAY",
        }
        # Reconstruct the expected bitmap from the glyphs. Each source pixel
        # fills two columns and two scanlines in a VIC-II character cell.
        bitmap = bytearray(8000)
        for row, text in rows.items():
            self.assertLessEqual(len(text), 20)
            for column, char in enumerate(text):
                if char == " ":
                    continue
                if char.islower():
                    code = 65 + ord(char) - ord("a")
                elif char.isupper():
                    code = 1 + ord(char) - ord("A")
                else:
                    code = ord(char)
                glyph = g.data("font8", 8, 8 * code)
                self.assertTrue(any(glyph), char)
                x = (20 - len(text) + 2 * column) * 8
                for y, bits in enumerate(glyph):
                    start = 640 * row + x + 320 * (y // 4) + (y % 4) * 2
                    for bit in range(8):
                        if bits & (128 >> bit):
                            pos = start + 8 * (bit // 4)
                            mask = 192 >> (2 * (bit % 4))
                            bitmap[pos] |= mask
                            bitmap[pos + 1] |= mask
        self.assertEqual(bytes(g.ram[0x6000:0x7F40]), bytes(bitmap))
        # Holding C keeps the page visible. It must not restart the cycle.
        g.write("fl_t", (299).to_bytes(2, "little"))
        g.write("frame_lo", 2)
        g.call("flow_idle")
        self.assertEqual(g.read("fl_page"), 3)
        self.assertEqual(g.data("fl_t", 2), bytes(2))

    def test_bonus_keeps_instructions(self):
        g = Game()
        g.write("nguards", 7)
        g.ram[0x6000:0x7F40] = [255] * 8000
        text = bytes(g.ram[0x7F40:0x7FFF])
        self.assertIn(b"HOW TO PLAY", text)
        g.call("flow_bonus")
        for frame in range(1, 26):
            g.write("frame_lo", frame)
            g.call("flow_idle")
            if g.read("fl_job") == 2:
                break
        self.assertEqual(g.read("fl_job"), 2)
        self.assertFalse(any(g.ram[0x6000:0x7F40]))
        self.assertEqual(bytes(g.ram[0x7F40:0x7FFF]), text, "Bonus wipe damaged the help screen")
        for frame in range(26, 50):
            g.write("frame_lo", frame)
            g.call("flow_idle")
        self.assertEqual(g.read("fl_job"), 0)
        self.assertTrue(any(g.ram[0x6000:0x7F40]))

    def test_high_score_all_five_digits(self):
        for score, best in (
            (10001, 10009),
            (2394, 1997),
            (12340, 12339),
            (101, 100),
            (130, 130),
            (99, 100),
            (99999, 1),
        ):
            with self.subTest(score=score, best=best):
                g = Game()
                g.write("sv", f"{score:05}".encode())
                g.write("sv", f"{best:05}".encode(), 16)
                g.ram[PORT] = 0xEF
                g.call("front_end")
                self.assertEqual(g.data("sv", 5, 16), f"{max(score, best):05}".encode())
                self.assertEqual(g.data("sv", 5, 8), f"{score:05}".encode())
                self.assertEqual(g.data("sv", 5), b"00000")

    def test_first_title_input(self):
        for key in ("fire", "F1", "space then F1"):
            with self.subTest(key=key):
                self.check_first_input(key)

    def check_first_input(self, key):
        g = Game()

        def press():
            if key == "fire":
                g.ram[PORT] = 0xEF
            else:
                g.write("keycode", 4 if key == "F1" else 60)

        def release():
            g.ram[PORT] = 0xFF
            g.write("keycode", 64)

        def next_key():
            if key == "space then F1" and g.read("level") == 2:
                g.write("keycode", 4)
            else:
                release()

        g.hooks[g.addr["ui_title"]] = press
        g.hooks[g.addr["long_delay"]] = release
        g.hooks[g.addr["ui_idle"]] = next_key
        g.call("front_end", 15000)
        self.assertEqual(g.read("level"), 2 if key == "space then F1" else 1)
        self.assertEqual(g.read("nguards"), g.read("level"))

    def test_level_selection_wraps(self):
        for count in range(1, 6):
            with self.subTest(presses=count):
                g = Game()
                # Repeat each pressed key for several scans. Only its leading
                # edge should advance the selected difficulty.
                g.queue_keys("ui_idle", [60, 60, 60, 64, 64] * count + [4])
                g.call("front_end", 55000)
                level = 1 + count % 4
                self.assertEqual(g.read("level"), level)
                self.assertEqual(g.read("digit"), 48 + level)
                self.assertEqual(g.read("nguards"), level)
                self.assertEqual(g.data("vault", 3), bytes([level] * 3))
                self.assertEqual(g.read("barperiod"), 9 - level)

    def test_status_strip(self):
        g = Game()
        g.call("hud_init")
        g.write("hud_m", 2)
        g.write("level", 4)
        g.write("nguards", 7)
        for spare in (2, 1, 0, -1, 3):
            with self.subTest(spare=spare):
                g.write("lives", spare)
                for _ in range(4):
                    g.call("hud_frame")
                self.assertEqual(g.data("top_cache", 5, 6), b"00000")
                self.assertEqual(g.data("top_cache", 5, 15), b"00000")
                self.assertEqual(g.data("bot_cache", 4, 8).count(0x80), 1 + spare)
                self.assertEqual(g.read("bot_cache", 6), ord("4"))
                self.assertEqual(g.read("bot_cache", 19), ord("7"))

    def test_move_after_clock_wrap(self):
        # The eight-bit clock can return to the last step's timestamp while
        # standing at a wall. The next step still has a new direction.
        g = Game()
        g.skip.add(g.addr["wait_frame"])
        g.start(1)
        g.tick(UP)
        self.assertEqual(g.player(), SHAFT)
        start = g.read("p_jiffy")
        g.write("sample_jiffy", start)
        g.call("render_start")
        for elapsed in range(1, 256):
            g.write("frame_lo", elapsed)
            g.write("sample_jiffy", start + elapsed)
            g.call("render_frame")
        self.assertEqual(g.read("spr_y", g.read("front")), 51)
        g.write("jiffy", start - 1)
        g.tick(DOWN)
        self.assertEqual(g.read("p_jiffy"), start)
        self.assertEqual(g.player(), SHAFT + 22)
        g.write("frame_lo", 0)
        g.write("sample_jiffy", start)
        g.write("sample_frac", 4)
        g.call("render_frame")
        self.assertIn(g.read("spr_y", g.read("front")), (51, 52))
        self.assertEqual(g.read("k_adir"), DOWN)

    def test_initials(self):
        # Wait for the controls to be released, then accept one event per press.
        # Keys are CIA matrix indices. 64 is the idle scan.
        for keys, expected in (
            ([21, 21, 21, 64, 38, 64, 23], b"FOX"),
            ([42, 0, 0, 64, 12, 12, 64, 10, 64, 41], b"ZAP"),
            ([20, 64, 10, 64, 22], b"CAT"),
            ([10, 64, 10, 64, 10], b"AAA"),
            ([4, 4, 64, 1, 1, 64, 4], b"AAA"),
            ([], b"AAA"),
        ):
            with self.subTest(keys=keys):
                g = Game()
                g.call("flow_newgame")
                g.write("sv", b"01234")
                g.skip.update(g.addr[name] for name in ("wait_frame", "hud_frame", "render_hide"))
                g.queue_keys("wait_frame", [41] * 8 + [64] * 3 + keys)
                g.call("flow_over", 4000000)
                self.assertEqual(g.data("rec_row", 11), b"1 " + expected + b" 01234")
                self.assertEqual(g.data("sv", 5, 16), b"01234")
                if keys:
                    self.assertLess(g.scans, 220)
                else:
                    self.assertGreaterEqual(g.scans, 1002)

    def test_guard_collision_and_restart(self):
        class Restart(Exception):
            pass

        g = Game()
        g.skip.add(g.addr["engine_init"])
        g.ram[PORT] = 0xEF
        lives, collisions, over = [], [], []

        def intercept():
            lives.append(g.read("lives"))
            if len(lives) == 4:
                raise Restart
            # A guard stepping into the occupied shaft must cost exactly one life.
            address = g.addr["shadow"] + SHAFT + 22
            g.write("gpos", address.to_bytes(2, "little"))
            g.write("gdir", UP)
            g.write("gphase", 0)

        g.hooks[g.addr["ui_level_start"]] = intercept
        g.hooks[g.addr["ui_idle"]] = lambda: collisions.append(g.read("flow"))
        g.hooks[g.addr["ui_over"]] = lambda: over.append(g.read("lives"))
        with self.assertRaises(Restart):
            g.call("main", 400000)
        self.assertEqual(collisions, [1, 1, 1])
        self.assertEqual(lives, [2, 1, 0, 2])
        self.assertEqual(over, [0])

    def test_empty_timer(self):
        g = Game()
        g.start(1)
        g.tick(UP)
        g.walk(9 * 22 + 3)
        for _ in range(3):
            g.step(RIGHT)
        self.assertEqual(g.read("carry"), 1)
        g.walk(SHAFT)
        g.write("bar", 1)
        g.write("tm", 0, 3)
        g.write("tm", 2)
        g.tick(UP)
        self.assertEqual(g.read("bar"), 0)
        self.assertEqual(g.read("gspeed"), 1)
        g.step(UP)
        self.assertEqual(g.read("gspeed"), 3)
        self.assertEqual(g.data("vault", 3), bytes([0, 1, 1]))
        self.assertEqual(g.data("sv", 5), b"00000")
        self.assertEqual(g.read("carry"), 0)

    def test_extra_life_boundaries(self):
        # Deliver the bar at the shaft. With both other vaults empty, the
        # delivery also earns the one-guard maze bonus.
        for score, timer, bonus, awarded in (
            (990, 9, False, False),
            (990, 10, False, True),
            (900, 0, True, True),
            (950, 60, True, True),
            (1990, 10, False, False),
            (99990, 12, False, False),
        ):
            with self.subTest(score=score, timer=timer, bonus=bonus):
                g = Game()
                g.start(1)
                g.tick(UP)
                g.write("sv", f"{score:05}".encode())
                g.write("extra_latch", int(score >= 1000))
                g.write("vidx", 0)
                g.write("carry", 1)
                g.write("bar", timer)
                if bonus:
                    g.write("vault", [1, 0, 0])
                g.step(UP)
                total = score + timer + (100 if bonus else 0)
                self.assertEqual(g.data("sv", 5), f"{total % 100000:05}".encode())
                self.assertEqual(g.read("lives"), 2 + int(awarded))
                self.assertEqual(g.read("extra_latch"), int(total >= 1000))

    def test_unbanked_gold_returns(self):
        g = Game()
        g.start(2)
        g.tick(UP)
        door = 9 * 22 + 3
        for expected in (GOLD, HALF):
            g.walk(door)
            self.assertEqual(g.tile(door + 3), expected)
            for _ in range(3):
                g.step(RIGHT)
            self.assertEqual(g.read("carry"), 1)
            if expected == GOLD:
                g.walk(SHAFT)
                g.step(UP)
        # Restart this maze after the player drops the second bar.
        g.call("level_start")
        self.assertFalse(g.read("carry"))
        self.assertEqual(g.data("vault", 3), bytes([1, 2, 2]))
        self.assertEqual(g.tile(door + 3), HALF)

    def test_record_order_and_ties(self):
        g = Game()
        g.call("flow_newgame")
        g.skip.update(g.addr[name] for name in ("wait_frame", "hud_frame", "render_hide"))
        # Equal results go below earlier entries. A tied sixth result stays out.
        for score, key in [
            (110, 10),
            (200, 28),
            (111, 20),
            (111, 18),
            (300, 14),
            (110, 21),
            (251, 26),
            (0, 29),
        ]:
            g.write("sv", f"{score:05}".encode())
            g.queue_keys("wait_frame", [64] * 5 + [key, 64, key, 64, key])
            g.call("flow_over", 4000000)
        expected = [b"1 EEE 00300", b"2 GGG 00251", b"3 BBB 00200", b"4 CCC 00111", b"5 DDD 00111"]
        self.assertEqual([g.data("rec_row", 11, 12 * i) for i in range(5)], expected)
        self.assertEqual(g.data("sv", 5, 16), b"00300")

    def test_joystick_initials(self):
        g = Game()
        g.call("flow_newgame")
        g.write("sv", b"00100")
        g.skip.update(g.addr[name] for name in ("wait_frame", "hud_frame", "render_hide"))
        # Hold Fire through the transition, then enter B, go back and change it.
        moves = iter([16] * 10 + [0, 1, 0, 16, 0, 4, 0, 1, 0, 16, 0, 2, 0, 16, 0, 16])

        def poll():
            g.ram[PORT] = 255 ^ next(moves, 0)

        g.hooks[g.addr["wait_frame"]] = poll
        g.call("flow_over", 4000000)
        self.assertEqual(g.data("rec_row", 11), b"1 CZA 00100")

    def test_vaults(self):
        # Clear all three vaults at each guard count, including the seventh bar.
        # The patrol stops growing at seven but all four mazes keep cycling.
        rounds = [(n, n % 4) for n in range(1, 7)] + [(7, maze) for maze in range(4)]
        for guards, maze in rounds:
            with self.subTest(guards=guards, maze=maze):
                g = Game()
                g.start(guards, maze)
                g.tick(UP)
                points = 0
                for index in range(3):
                    entry = (9 + index * 2) * 22 + 3
                    for count in range(guards, 0, -1):
                        self.assertEqual(g.read("vault", index), count)
                        g.walk(entry)
                        for _ in range(3):
                            g.step(RIGHT)
                            if g.read("carry"):
                                break
                        self.assertEqual(
                            g.read("carry"), index + 1, f"Vault {index + 1}, {count} left"
                        )
                        self.assertEqual(g.read("gspeed"), 2)
                        g.walk(SHAFT)
                        points += g.read("bar")
                        g.step(UP)
                        self.assertFalse(g.read("carry"))
                        if index == 2 and count == 1:
                            points += guards * 100
                            self.assertEqual(g.read("flow"), 2)
                            self.assertEqual(g.read("pal"), (maze + 1) & 3)
                            self.assertEqual(g.read("nguards"), min(guards + 1, 7))
                        else:
                            self.assertEqual(g.read("vault", index), count - 1)
                            self.assertFalse(g.read("flow"))
                        self.assertEqual(int(g.data("sv", 5)), points)
                        self.assertEqual(g.read("lives"), 2 + int(points >= 1000))
                        self.assertEqual(g.read("extra_latch"), int(points >= 1000))


if __name__ == "__main__":
    unittest.main(verbosity=2)
