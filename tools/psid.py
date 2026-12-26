"""Check an optional title tune before embedding it in the bitmap area."""

import struct
import sys
from dataclasses import dataclass
from pathlib import Path

from py65.devices.mpu6502 import MPU


@dataclass(frozen=True)
class Tune:
    load: int
    init: int
    play: int
    song: int
    image: bytes


def parse(data):
    if len(data) < 124 or data[:4] != b"PSID":
        raise ValueError("Expected a complete PSID v2, v3 or v4 file")
    version, offset, load, init, play, songs, start, speed = struct.unpack_from(">7HI", data, 4)
    if not (2 <= version <= 4 and 124 <= offset < len(data)):
        raise ValueError("Invalid PSID version or data offset")
    flags = int.from_bytes(data[118:120], "big")
    if flags & 3 or data[122] or data[123]:
        raise ValueError("Expected a single SID with no MUS player or PlaySID samples")
    if (flags >> 2) & 3 not in (1, 3):
        raise ValueError("The tune must declare PAL support")
    if not 1 <= start <= songs <= 256:
        raise ValueError("Invalid default song number")
    if speed & (1 << min(start - 1, 31)):
        raise ValueError("The default song must use VBI timing")

    image = data[offset:]
    if load == 0:
        load = int.from_bytes(image[:2], "little")
        image = image[2:]
    end = load + len(image)
    if not 0xE500 <= load < end <= 0xF000:
        raise ValueError("The tune must fit in $E500-$EFFF")
    init = init or load
    if not (load <= init < end and load <= play < end):
        raise ValueError("Both init and play must point inside the tune")
    return Tune(load, init, play, start - 1, image)


def check(tune, frames=15000):
    """Run the actual entry points for five minutes of PAL playback."""
    end = tune.load + len(tune.image)

    class Memory(bytearray):
        sid_writes = 0

        def __setitem__(self, address, value):
            if 0xD400 <= address <= 0xD418:
                self.sid_writes += 1
            elif 0x100 <= address < 0x200:
                if address < 0x200 - 40:
                    raise ValueError("The tune exceeds its 40-byte stack allowance")
            elif not (tune.load <= address < end or 0xF7 <= address <= 0xFE):
                raise ValueError(f"Tune wrote outside its RAM at ${address:04X}")
            super().__setitem__(address, value)

    memory = Memory(65536)
    memoryview(memory)[tune.load : end] = tune.image
    cpu = MPU(memory=memory)

    def call(entry, accumulator=0):
        cpu.pc, cpu.sp = entry, 0xFF
        cpu.a, cpu.x, cpu.y = accumulator, 0, 0
        cpu.p = cpu.UNUSED | cpu.INTERRUPT
        cpu.stPushWord(0x0302)
        start = cpu.processorCycles
        while cpu.pc != 0x0303:
            if not tune.load <= cpu.pc < end:
                raise ValueError("Execution left the tune")
            cpu.step()
            if cpu.processorCycles - start > 1900:
                raise ValueError(f"Entry ${entry:04X} exceeded 1900 cycles")
        if cpu.sp != 0xFF or cpu.p & cpu.DECIMAL or not cpu.p & cpu.INTERRUPT:
            raise ValueError("Invalid stack or CPU flags on return")
        return cpu.processorCycles - start

    init = call(tune.init, tune.song)
    memory.sid_writes = 0
    peak = max(call(tune.play) for _ in range(frames))
    if not memory.sid_writes:
        raise ValueError("The play routine never wrote to the SID")
    return init, peak


def convert(source, output):
    tune = parse(source.read_bytes())
    init, peak = check(tune)
    output.mkdir(exist_ok=True, parents=True)
    (output / "psid_blob.bin").write_bytes(tune.image)
    (output / "psid.h").write_text(
        f"#define PSID_LOAD 0x{tune.load:04X}\n"
        f"#define PSID_LEN {len(tune.image)}\n"
        f"#define PSID_INIT 0x{tune.init:04X}\n"
        f"#define PSID_PLAY 0x{tune.play:04X}\n"
        f"#define PSID_SONG {tune.song}\n"
    )
    print(f"Title tune checked. Init took {init} cycles, peak play took {peak}.")


if __name__ == "__main__":
    try:
        convert(Path(sys.argv[1]), Path(sys.argv[2]))
    except (ValueError, OSError) as exc:
        sys.exit(str(exc))
