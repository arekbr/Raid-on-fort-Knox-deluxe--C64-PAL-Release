"""Move the demo out of the load range and check the final Oscar64 image."""

import re
import sys
from pathlib import Path


def symbol(base, name):
    text = base.with_suffix(".map").read_text()
    match = re.search(rf"^([0-9a-f]{{4}}) \(0000\) : {name}, ", text, re.MULTILINE)
    if not match:
        raise ValueError(f"{base} has no {name} symbol")
    return int(match[1], 16)


def labels(base):
    result = {}
    for line in base.with_suffix(".lbl").read_text().splitlines():
        _, addr, name = line.split()
        result[name] = int(addr, 16)
    return result


def read_prg(base):
    raw = base.with_suffix(".prg").read_bytes()
    if raw[:2] != b"\x01\x08" or len(raw) < 15:
        raise ValueError(f"{base} must load at $0801")
    return raw[2:]


def demo(base):
    start, end = symbol(base, "DemoStart"), symbol(base, "DemoEnd")
    data = read_prg(base)
    if not (start == 0xE000 < end <= 0xE500 and end <= 0x0801 + len(data)):
        raise ValueError("Demo code does not fit in $E000-$E4FF")
    return data[start - 0x0801 : end - 0x0801]


def verify_regions(base):
    text = base.with_suffix(".map").read_text()
    sections = re.findall(
        r"^([0-9a-f]{4}) - ([0-9a-f]{4}) : [0-9a-f]{4}, ([0-9a-f]{4}), (\w+)$", text, re.MULTILINE
    )
    regions = {
        name: (int(start, 16), int(end, 16), int(size, 16)) for start, end, size, name in sections
    }
    sections = re.findall(r"^([0-9a-f]{4}) - ([0-9a-f]{4}) : [A-Z]+, (\w+)$", text, re.MULTILINE)
    active = {name: (int(start, 16), int(end, 16)) for start, end, name in sections}
    bounds = {
        "startup": (0x0801, 0x0880),
        "mdbss": (0x0400, 0x0800),
        "mdblob": (0x8000, 0x8100),
        "mazedata": (0x8100, 0xD000),
        "zeropage": (0xE8, 0xF0),
        "sprdata": (0x4400, 0x5300),
        "flaredata": (0x5300, 0x5400),
        "sndbss": (0x5400, 0x5470),
        "flowcode": (0x5470, 0x5B30),
        "flowbss": (0x5B30, 0x5C00),
        "stripbss": (0x5C00, 0x6000),
        "democopy": (0x6000, 0x6800),
        "flowtxt": (0x7F40, 0x7FFF),
        "democode": (0xE000, 0xE500),
        "demobss": (0xF000, 0xFFF0),
    }
    if "psidcopy" in regions or "psidcopy" in active:
        bounds["psidcopy"] = (0x6800, 0x7300)
    for name, (low, high) in bounds.items():
        start, end, size = regions.get(name, (0, 0, 0))
        if (
            (start, end) != (low, high)
            or not 0 < size <= end - start
            or active.get(name) != (start, start + size)
        ):
            raise ValueError(f"Invalid allocation for {name} in {base}.map")


def verify(first, final):
    # The code running under KERNAL contains absolute references to both passes.
    a, b = labels(first), labels(final)
    b.pop(".demo_blob", None)
    if a != b:
        changed = sorted(k for k in a.keys() | b.keys() if a.get(k) != b.get(k))
        raise ValueError(f"Symbol addresses changed between passes: {changed[:10]}")
    image = read_prg(final)
    expected = demo(first)
    offset = 0x6000 - 0x0801
    if image[offset : offset + len(expected)] != expected:
        raise ValueError("The demo in bitmap RAM differs from the first pass")
    if len(image) + 0x0801 > 0xD000:
        raise ValueError("PRG extends into the I/O area")
    verify_regions(final)
    print(f"Checked {len(a)} symbols and {len(expected)} bytes of relocated code")


if __name__ == "__main__":
    try:
        mode, source, target = sys.argv[1:]
        if mode == "extract":
            Path(target).write_bytes(demo(Path(source)))
        elif mode == "verify":
            verify(Path(source), Path(target))
        else:
            sys.exit("Use extract or verify")
    except ValueError as exc:
        sys.exit(str(exc))
