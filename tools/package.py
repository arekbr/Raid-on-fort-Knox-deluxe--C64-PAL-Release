"""Verify the checked-in disk and optionally create the player download."""

import sys
import zipfile
from hashlib import sha256
from pathlib import Path

from disk import credit, read_disk

NAME = "raid-on-fort-knox-deluxe"
RELEASE = Path("release")


def files():
    name = NAME + ".d64"
    image = (RELEASE / name).read_bytes()
    if image != (Path("build") / name).read_bytes():
        raise ValueError("The rebuilt disk differs from the release disk")
    read_disk(image)
    digest = sha256(image).hexdigest()
    checksum = (RELEASE / "SHA256SUMS").read_bytes()
    if checksum != f"{digest}  {name}\n".encode("ascii"):
        raise ValueError("The published SHA-256 checksum does not match the disk")
    print(f"Verified {name} ({digest})")
    return {
        name: image,
        "PLAY.txt": (RELEASE / "PLAY.txt").read_bytes(),
        "LOADER.txt": credit(),
        "GPL-3.0.txt": Path("licenses/GPL-3.0.txt").read_bytes(),
        "SHA256SUMS": checksum,
    }


def package(entries):
    # Fixed ZIP metadata keeps local paths, user names and build times out.
    target = Path("build") / (NAME + ".zip")
    with zipfile.ZipFile(target, "w") as archive:
        for name, data in entries.items():
            entry = zipfile.ZipInfo(name)
            entry.create_system = 3
            entry.external_attr = 0o100644 << 16
            archive.writestr(entry, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(target) as archive:
        if archive.namelist() != list(entries) or any(
            archive.read(k) != v for k, v in entries.items()
        ):
            raise ValueError("ZIP readback differs from the release files")
    print(f"Created {target}")


if __name__ == "__main__":
    try:
        entries = files()
        if sys.argv[1:] == ["--zip"]:
            package(entries)
    except (ValueError, OSError) as exc:
        sys.exit(str(exc))
