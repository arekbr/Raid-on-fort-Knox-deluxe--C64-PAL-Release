"""Build the 35-track disk and read every sector back independently of c1541."""

import os
import subprocess
import sys
import tempfile
from pathlib import Path

SECTORS = [0] + [21] * 17 + [19] * 7 + [18] * 6 + [17] * 5
NAMES = [(0x82, "BOOT"), (0x82, "GAME"), (0x81, "LOADER BY KRILL")]


def credit():
    text = Path("vendor/krill/README").read_text()
    start = text.index("\nLicense\n-------\n")
    end = text.index("\nThanks\n------\n", start)
    return (
        "LOADER BY KRILL (Gunnar Ruthenberg), r194. "
        "Raid on Fort Knox C64 Deluxe uses it for disk loading.\n"
        "Source: vendor/krill/README (License).\n\n" + text[start:end].strip() + "\n"
    ).encode()


def read_disk(raw):
    if len(raw) != 256 * sum(SECTORS):
        raise ValueError("Expected a 35-track D64")
    used = set()

    def sector(track, number):
        if not (1 <= track <= 35 and 0 <= number < SECTORS[track]):
            raise ValueError(f"Invalid track/sector {track}/{number}")
        if (track, number) in used:
            raise ValueError(f"Duplicate sector {track}/{number}")
        used.add((track, number))
        offset = 256 * (sum(SECTORS[:track]) + number)
        return raw[offset : offset + 256]

    bam = sector(18, 0)
    if (
        bam[:3] != bytes([18, 1, 0x41])
        or bam[144:160].rstrip(b"\xa0") != b"RAID FORT KNOX"
        or bam[162:167] != b"RK\xa02A"
    ):
        raise ValueError("Wrong disk header")
    directory = sector(18, 1)
    if directory[0]:
        raise ValueError("Unexpected second directory sector")
    files = {}
    seen = []
    for pos in range(0, 256, 32):
        entry = directory[pos : pos + 32]
        if not entry[2]:
            continue
        name = entry[5:21].rstrip(b"\xa0").decode("ascii")
        seen.append((entry[2], name))
        track, number = entry[3:5]
        data = bytearray()
        blocks = 0
        while track:
            block = sector(track, number)
            track, number = block[:2]
            blocks += 1
            if not track and not number:
                raise ValueError(f"Invalid final sector of {name}")
            data.extend(block[2:] if track else block[2 : number + 1])
        if not blocks or blocks != int.from_bytes(entry[30:32], "little"):
            raise ValueError(f"Wrong block count for {name}")
        files[name] = bytes(data)
    if seen != NAMES:
        raise ValueError(f"Unexpected disk directory: {seen}")

    for track in range(1, 36):
        entry = bam[4 * track : 4 * track + 4]
        free = {n for n in range(SECTORS[track]) if (track, n) not in used}
        if entry[0] != len(free) or int.from_bytes(entry[1:], "little") != sum(
            1 << n for n in free
        ):
            raise ValueError(f"Block allocation mismatch on track {track}")
    for name in ("BOOT", "GAME"):
        if not files[name].startswith(b"\x01\x08"):
            raise ValueError(f"{name} must load at $0801")
    if files["LOADER BY KRILL"] != credit():
        raise ValueError("The loader credit or license is incomplete")
    return files


def build(path):
    output = path.parent
    loader = output / "loader.txt"
    loader.write_bytes(credit())
    boot, game = output / "boot.prg", output / "game.prg"
    with tempfile.TemporaryDirectory(dir=output) as temp:
        image = Path(temp) / "game.d64"
        subprocess.run(
            [
                os.environ.get("C1541", "c1541"),
                "-format",
                "raid fort knox,rk",
                "d64",
                image,
                "-write",
                boot,
                "boot",
                "-write",
                game,
                "game",
                "-write",
                loader,
                "loader by krill,s",
            ],
            stdout=subprocess.DEVNULL,
            check=True,
        )
        files = read_disk(image.read_bytes())
        if files["BOOT"] != boot.read_bytes() or files["GAME"] != game.read_bytes():
            raise ValueError("Disk readback differs from the packed programs")
        image.replace(path)
    print(f"Verified {path} ({path.stat().st_size} bytes)")


if __name__ == "__main__":
    try:
        build(Path(sys.argv[1]))
    except ValueError as exc:
        sys.exit(str(exc))
