"""Run BOOT on a 6502 and replace only the two calls to the external drive code."""

import unittest
from pathlib import Path

from py65.devices.mpu6502 import MPU

from tools.link import labels


class Bootstrap(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.symbols = labels(Path("build/boot"))
        cls.boot = Path("build/boot.raw.prg").read_bytes()[2:]
        cls.game = Path("build/game.prg").read_bytes()[2:]

    def run_boot(self, payload, install_error=False, read_error=False):
        cpu = MPU(pc=self.symbols[".boot_start"])
        ram = cpu.memory
        ram[0x0801 : 0x0801 + len(self.boot)] = self.boot
        # A retry can leave a perfectly valid last byte in RAM.
        ram[0x0800 + len(self.game)] = self.game[-1]
        loaded = False
        for _ in range(600000):
            if cpu.pc == 0x2000:
                error = install_error
            elif cpu.pc == 0x0334:
                name = cpu.x + 256 * cpu.y
                self.assertEqual(bytes(ram[name : name + 5]), b"GAME\0")
                self.assertNotEqual(ram[0x0800 + len(self.game)], self.game[-1])
                loaded = True
                ram[0x0801 : 0x0801 + len(payload)] = payload
                error = read_error
            elif loaded and cpu.pc == 0x080D:
                self.assertEqual(ram[1], 0x37)
                return "RUN"
            elif cpu.pc == 0xA474:
                self.assertEqual(ram[1], 0x37)
                message = ram[0x0400 + 800 : 0x0400 + 819]
                return "".join(chr(c + 64 if c < 32 else c) for c in message if c)
            else:
                cpu.step()
                continue
            cpu.p = (cpu.p & ~cpu.CARRY) | int(error)
            cpu.pc = cpu.stPopWord() + 1
        self.fail(f"BOOT did not finish, PC=${cpu.pc:04X}")

    def test_valid_game(self):
        self.assertLessEqual(self.symbols[".__STUB_SIZE__"], 0x50)
        self.assertLess(self.symbols[".stub_rti"], 0x0250)
        self.assertEqual(self.run_boot(self.game), "RUN")

    def test_read_failure(self):
        self.assertTrue(self.run_boot(b"", install_error=True).startswith("BOOT: INSTALL ERROR"))
        self.assertTrue(self.run_boot(b"", read_error=True).startswith("NO GAME"))
        self.assertTrue(self.run_boot(self.game, read_error=True).startswith("NO GAME"))

    def test_short_reads(self):
        for size in (0, 254, len(self.game) - 1):
            with self.subTest(length=size):
                self.assertTrue(self.run_boot(self.game[:size]).startswith("BAD PRG"))

    def test_damaged_game(self):
        for offset in (0, len(self.game) // 2, len(self.game) - 1):
            damaged = bytearray(self.game)
            damaged[offset] ^= 0x80
            with self.subTest(byte=offset):
                self.assertTrue(self.run_boot(damaged).startswith("BAD PRG"))
