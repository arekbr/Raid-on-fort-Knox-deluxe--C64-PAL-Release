"""Generate the disk bootstrap's CRC-16/XMODEM constants and lookup tables."""

import sys
from binascii import crc_hqx
from pathlib import Path


def prepare(path):
    raw = path.read_bytes()
    if not raw.startswith(b"\x01\x08\x0b\x08") or raw[6:13] != b"\x9e2061\0\0":
        raise ValueError("The packed game needs a BASIC SYS 2061 entry at $0801")
    payload = raw[2:]
    end = 0x0801 + len(payload)
    if not 0x1000 <= end <= 0xC000:
        raise ValueError("The packed game must fit below the disk verification routine")

    crc = crc_hqx(payload, 0)
    path.with_name("game.inc").write_text(
        f"GAME_END = ${end:04X}\nGAME_CRC = ${crc:04X}\nEND_MARKER = ${payload[-1] ^ 255:02X}\n"
    )
    table = [crc_hqx(bytes([n]), 0) for n in range(256)]
    lo = bytes(c & 255 for c in table)
    hi = bytes(c >> 8 for c in table)
    path.with_name("crc.bin").write_bytes(lo + hi)


if __name__ == "__main__":
    try:
        prepare(Path(sys.argv[1]))
    except ValueError as exc:
        sys.exit(str(exc))
