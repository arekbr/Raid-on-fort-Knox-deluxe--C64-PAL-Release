"""Pack the four mazes and convert a SpritePad Pro sheet to VIC-II frames."""

import sys
from pathlib import Path


def pack_mazes(text):
    grids = text.strip().split("\n\n")
    if len(grids) != 4:
        raise ValueError("Expected four mazes separated by blank lines")

    vaults = {(r, c) for r in (7, 9, 11) for c in range(3, 6)}
    doors = {(r, 2) for r in (7, 9, 11)}
    entrance = (0, 18)
    data = bytearray()
    for index, grid in enumerate(grids):
        rows = grid.splitlines()
        if len(rows) != 18 or any(len(row) != 20 for row in rows):
            raise ValueError(f"Maze {index} must have 18 rows of 20 cells")
        if set("".join(rows)) - set("#.G"):
            raise ValueError(f"Unknown tile in maze {index}")
        gold = {(r, c) for r, row in enumerate(rows) for c, tile in enumerate(row) if tile == "G"}
        if gold != vaults:
            raise ValueError(f"Maze {index} has misplaced vaults")

        # Every vault must be reachable before picking up any gold.
        seen = set()
        todo = [entrance]
        while todo:
            r, c = todo.pop()
            if (r, c) in seen or not (0 <= r < 18 and 0 <= c < 20) or rows[r][c] != ".":
                continue
            seen.add((r, c))
            todo.extend(((r, c - 1), (r, c + 1), (r - 1, c), (r + 1, c)))
        if not doors <= seen:
            raise ValueError(f"Maze {index} has an unreachable vault")

        # The renderer and the collision grid share 360 bits per maze.
        # Vault tiles start open. The game places the bars at level start.
        bits = sum(1 << i for i, tile in enumerate("".join(rows)) if tile == "#")
        data.extend(bits.to_bytes(45, "little"))
    return bytes(data)


def sprites(sheet):
    if sheet[:4] != b"SPD\x05" or len(sheet) < 20 + 60 * 64:
        raise ValueError("Expected a SpritePad v5 file with 60 frames")
    if sheet[4] & 1 or int.from_bytes(sheet[5:7], "little") != 60:
        raise ValueError("Use 60 separate sprites with tile mode off")
    if sheet[14:16] != bytes([0, 10]):
        raise ValueError("Use shared colors 0 and 10")

    frames = bytearray(sheet[20 : 20 + 60 * 64])
    for n in range(60):
        start = n * 64
        frame = frames[start : start + 64]
        if frame[63] & 0xF0 != 0x80:
            raise ValueError(f"Frame {n} must be multicolor without expansion or overlay")
        if any(frame[45:63]) or any(frame[2:45:3]) or not any(frame[42:44]):
            raise ValueError(f"Frame {n} must fit in 8 by 15 multicolor pixels with feet on row 14")
        frames[start + 63] = 0  # VIC-II ignores the editor's attribute byte.
    return bytes(frames)


def main():
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    (out / "mazes.bin").write_bytes(pack_mazes(Path("assets/mazes.txt").read_text()))
    (out / "sprites.bin").write_bytes(sprites(Path("assets/characters.spd").read_bytes()))


if __name__ == "__main__":
    try:
        main()
    except ValueError as exc:
        sys.exit(str(exc))
