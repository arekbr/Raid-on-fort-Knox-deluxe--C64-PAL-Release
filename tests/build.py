"""Build inputs, disk structure and optional music."""

import struct
import tempfile
import unittest
from pathlib import Path

from tools import assets, disk, link, music, psid


class Graphics(unittest.TestCase):
    def test_maze_pack(self):
        text = Path("assets/mazes.txt").read_text()
        packed = assets.pack_mazes(text)
        self.assertEqual(len(packed), 180)
        for i, cell in enumerate(text.replace("\n", "")):
            self.assertEqual(packed[i // 8] >> (i % 8) & 1, cell == "#")

    def test_invalid_mazes(self):
        text = Path("assets/mazes.txt").read_text()
        for bad in (
            text[1:],
            text.replace("G", ".", 1),
            text.replace(".", "?", 1),
            text[:18] + "#" + text[19:],
            text.replace(".GGG", "#GGG", 1),
        ):
            with self.subTest(row=bad[:20]), self.assertRaises(ValueError):
                assets.pack_mazes(bad)

    def test_sprite_layout(self):
        sheet = Path("assets/characters.spd").read_bytes()
        packed = assets.sprites(sheet)
        self.assertEqual(len(packed), 60 * 64)
        self.assertFalse(any(packed[63::64]))
        for byte, value in ((3, 4), (5, 59), (15, 2), (22, 1), (65, 1), (83, 0)):
            bad = bytearray(sheet)
            bad[byte] = value
            with self.subTest(byte=byte), self.assertRaises(ValueError):
                assets.sprites(bad)


class ScoreCompiler(unittest.TestCase):
    source = Path("assets/music")
    sample = """instr gbass wave=pulse
song bass gspeed=10,7,4 rows=2
track 3 range=e1..e3
bar g1 : @gbass a1:1 r:1
order: | g1
"""

    def read_score(self, bass):
        score = music.Score()
        score.read(bass)
        score.read(self.source / "jingles.mus")
        score.read(self.source / "title.mus")
        return score

    def test_driver_tables(self):
        base = Path("build/raid-on-fort-knox-deluxe")
        symbols, image = link.labels(base), link.read_prg(base)
        tables = self.read_score(self.source / "bass.mus").encode()
        for name, data in tables.items():
            with self.subTest(table=name):
                offset = symbols["." + name] - 0x0801
                self.assertGreaterEqual(offset, 0)
                self.assertEqual(image[offset : offset + len(data)], bytes(data))

    def test_bass_pitch_tempo_and_loop(self):
        with tempfile.TemporaryDirectory() as folder:
            edited = Path(folder) / "bass.mus"
            edited.write_text(self.sample)
            original = self.read_score(edited).encode()
            edited.write_text(self.sample.replace("a1:1", "b1:1", 1))
            tables = self.read_score(edited).encode()
        self.assertEqual(tables["mp_data"][0], original["mp_data"][0] + 2)
        self.assertEqual(tables["mp_data"][1:], original["mp_data"][1:])
        self.assertEqual(tables["snd_gsp"], [4, 4, 7, 10])
        self.assertEqual(tables["sg_shi"][:3], [255, 255, 0])
        self.assertEqual(tables["sg_llo"][2], 0)
        self.assertTrue(tables["mp_data"][5] & 128)

    def test_invalid_score(self):
        text = self.sample
        with tempfile.TemporaryDirectory() as folder:
            edited = Path(folder) / "bass.mus"
            for old, new in (
                ("a1:1", "a1:2"),
                ("a1:1", "a1:26"),
                ("a1:1", "z9:1"),
                ("a1:1", "e4:1"),
                ("@gbass", "@unknown"),
                ("wave=pulse", "wave=unknown"),
                ("gspeed=10,7,4", "gspeed=0,7,4"),
                ("track 3", "track 1"),
                ("track 3", "track 4"),
                ("| g1", "| missing"),
                ("| g1", "| g1 | g1"),
            ):
                edited.write_text(text.replace(old, new, 1))
                with self.subTest(change=new), self.assertRaises(ValueError):
                    self.read_score(edited).encode()


class Credits(unittest.TestCase):
    def test_player_credits(self):
        for path, heading in (("README.md", "## Credits"), ("release/PLAY.txt", "CREDITS")):
            _, divider, credits = Path(path).read_text().partition(heading)
            self.assertTrue(divider, path)
            for name in (
                "John Moynihan",
                "(C) Commodore 1982",
                "Krill",
                "Oscar64",
                "drmortalwombat",
                "Exomizer",
                "Magnus Lind",
                "cc65",
                "VICE",
                "GPL-3.0.txt",
            ):
                with self.subTest(path=path, name=name):
                    self.assertIn(name, credits)


class Disk(unittest.TestCase):
    def setUp(self):
        self.raw = Path("build/raid-on-fort-knox-deluxe.d64").read_bytes()

    def test_file_contents(self):
        files = disk.read_disk(self.raw)
        for name in ("BOOT", "GAME"):
            self.assertEqual(files[name], Path(f"build/{name.lower()}.prg").read_bytes())
        self.assertEqual(files["LOADER BY KRILL"], disk.credit())

    def test_reject_corruption(self):
        bam = 17 * 21 * 256
        directory = bam + 256
        credit = self.raw.index(disk.credit()[:24])
        for offset in (
            bam,
            bam + 4,
            bam + 5,
            bam + 144,
            bam + 162,
            directory + 2,
            directory + 5,
            directory + 30,
            credit,
        ):
            bad = bytearray(self.raw)
            bad[offset] ^= 1
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                disk.read_disk(bad)
        with self.assertRaises(ValueError):
            disk.read_disk(self.raw[:-1])

    def test_reject_sector_loop(self):
        directory = (17 * 21 + 1) * 256
        bad = bytearray(self.raw)
        t, s = bad[directory + 3 : directory + 5]
        start = (sum(disk.SECTORS[:t]) + s) * 256
        bad[start : start + 2] = bytes([t, s])
        with self.assertRaisesRegex(ValueError, "Duplicate sector"):
            disk.read_disk(bad)


class Linker(unittest.TestCase):
    def test_relocated_code(self):
        base = Path("build/raid-on-fort-knox-deluxe")
        blob = link.demo(Path("build/pass1"))
        image = link.read_prg(base)
        offset = 0x6000 - 0x0801
        self.assertEqual(image[offset : offset + len(blob)], blob)
        link.verify_regions(base)

    def test_reject_memory_overlap(self):
        source = Path("build/raid-on-fort-knox-deluxe.map").read_text()
        with tempfile.TemporaryDirectory() as work:
            base = Path(work) / "overlap"
            for name, end in (("zeropage", "00f9"), ("sndbss", "5471"), ("democode", "e501")):
                line = next(row for row in source.splitlines() if row.endswith(", " + name))
                damaged = line[:7] + end + line[11:]
                self.assertNotEqual(damaged, line)
                base.with_suffix(".map").write_text(source.replace(line, damaged, 1))
                with self.subTest(section=name), self.assertRaisesRegex(ValueError, name):
                    link.verify_regions(base)


def tune(code=b"\xa9\x0f\x8d\x18\xd4\x60", load=0xE500):
    # A one-byte init routine followed by the play routine.
    header = bytearray(124)
    struct.pack_into(">4s7HI", header, 0, b"PSID", 2, 124, load, 0, 0xE501, 1, 1, 0)
    header[119] = 4
    return header + (b"" if load else b"\x00\xe5") + b"\x60" + code


class Music(unittest.TestCase):
    def test_direct_and_embedded_load_addresses(self):
        parsed = psid.parse(tune())
        self.assertEqual(parsed, psid.parse(tune(load=0)))
        self.assertEqual(psid.check(parsed, frames=5), (6, 12))

    def test_header_restrictions(self):
        for byte, value in (
            (0, 82),
            (5, 1),
            (7, 45),
            (8, 0xE4),
            (10, 0xD4),
            (12, 0),
            (15, 0),
            (17, 2),
            (21, 1),
            (119, 8),
            (122, 0x42),
        ):
            data = tune()
            data[byte] = value
            with self.subTest(byte=byte), self.assertRaises(ValueError):
                psid.parse(data)
        with self.assertRaises(ValueError):
            psid.parse(tune() + bytes(0xB00))

    def test_player_restrictions(self):
        for code, reason in (
            (b"\x85\xf6\x60", "outside"),
            (b"\x8d\x19\xd4\x60", "outside"),
            (b"\x4c\x00\x10", "left"),
            (b"\x60", "never wrote"),
            (b"\x4c\x01\xe5", "cycles"),
            (b"\x20\x01\xe5", "stack"),
            (b"\xf8\x60", "flags"),
            (b"\x58\x60", "flags"),
        ):
            with self.subTest(code=code), self.assertRaisesRegex(ValueError, reason):
                psid.check(psid.parse(tune(code)), frames=2)
