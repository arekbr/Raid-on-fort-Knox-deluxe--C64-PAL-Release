# Building the disk

The default build creates `build/raid-on-fort-knox-deluxe.d64`. The game targets the PAL Commodore 64 and uses the screen borders for the status display.

## Tools

Use a POSIX shell, GNU Make, Perl, awk and Python 3.10 or later. Put the following executables on your path. These versions produced the disk in [release](../release).

| Executable | Version used |
| --- | --- |
| `oscar64` | [Oscar64 1.32.273 at 4a19987](https://github.com/drmortalwombat/oscar64/tree/4a19987a3cf788f2b5ce98464396f944e795867e) with its matching include directory |
| `ca65`, `ld65` | [cc65 at e11fb5c](https://github.com/cc65/cc65/tree/e11fb5c39371046ebe25485f984f644c5a0d65d3) |
| `exomizer` | Exomizer 3.1.2 |
| `c1541` | VICE 3.10 |
| `x64sc` | VICE 3.10 for the optional drive test |

Run the commands from the repository root. The standard disk build uses only the Python standard library.

```sh
make
```

Override `OSCAR64`, `EXOMIZER`, `C1541` or `PYTHON` to select a specific executable. Set `CC65DIR` to the directory containing both `ca65` and `ld65` if needed.

## Verification

The tests run compiled game routines on a 6502 emulator. Install the pinned Python dependency in a virtual environment.

```sh
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r requirements.txt
make clean
make verify
```

| Command | Result |
| --- | --- |
| `make game` | Unpacked PRG, symbols, memory map and assembly listing |
| `make test` | Rebuilt disk and tests for gameplay, graphics, memory placement, music and disk structure |
| `make verify` | All tests plus a byte comparison with the published disk and a SHA-256 check |
| `make package` | Verified player ZIP with disk, instructions, checksum and the Krill and Oscar64 license texts |
| `make smoke` | Rebuilt disk booted on a PAL C64 with an emulated 1541 |
| `make clean` | Remove the generated `build` directory |

The route tests hold the guard timer while collecting and delivering every bar at each difficulty, including all four mazes with seven guards. The screen tests check the title sequence and compare the credits bitmap with the expected glyphs. A separate collision test puts a moving guard next to the player and checks life loss, Game Over and restart. The Python CPU runs in flat memory with hardware waits intercepted.

The drive test uses the VICE binary monitor on localhost. It waits for the interactive title, checks the sky colors in every frame until the screen changes, presses Fire and checks that the player moves down from the shaft. It runs on a temporary disk copy. Use `X64SC` to point to a different emulator executable. With a graphical build on a headless Linux machine, run the following commands.

```sh
xvfb-run -a make smoke
xvfb-run -a python3 tools/smoke.py --drive 1571
xvfb-run -a python3 tools/smoke.py --drive virtual
```

The virtual drive run exercises the KERNAL fallback. The build also tests the 6502 bootstrap with missing, damaged and truncated game data.

To check a downloaded disk without compiling, run `shasum -a 256 -c SHA256SUMS` or `sha256sum -c SHA256SUMS` in the directory containing both files.

## Source and assets

- [Game rules](../src/logic.c) use a 22 by 23 collision grid. [Rendering](../src/render.c) converts each actor's movement phases into sprite coordinates.
- [Mazes](../assets/mazes.txt) are four 20 by 18 grids separated by blank lines. A dot marks a passage, `#` marks a wall and `G` marks a vault slot. The build checks that all three vault entrances are reachable from the shaft.
- [Characters](../assets/characters.spd) is a SpritePad Pro v5 sheet of 60 multicolor frames. Keep tile mode off, use shared colors 0 and 10, and fit each pose into the top-left 8 by 15 multicolor pixels. The feet sit on row 14, counting from zero. [Frame IDs](../src/gfx/sprite_ids.h) define the order.
- [Graphics](../src/gfx) include the 8,000-byte title bitmap and its two 1,000-byte screen and color arrays, the status font, maze lookup tables, palettes, flares and gold patches. Binary assets are raw VIC-II data without a load address.
- [Music and sound effects](../assets/music) are text scores. The [score compiler](../tools/music.py) builds instrument and event tables for the [SID player](../src/sound.h) in `build/music`.

### Editing the score

Start with [the guard bass](../assets/music/bass.mus). Each `instr` defines a SID sound. A `song` sets the number of PAL frames per row with `speed` and the length of a bar with `rows` (default 16). The guard bass uses voice 3 and `gspeed` gives the row lengths for slow, normal and fast guards.

A `track` selects a SID voice and pitch range. In a bar, `@lead` selects an instrument, `e5:2` plays E for two rows and `r:2` rests for two rows. The title tune also uses `!kick:1` for a fixed drum pitch and `^a3m:3` for an A minor arpeggio. Use `#` inside a note for a sharp or after a space to start a comment.

Each bar must fill exactly the specified number of rows. List bar names on the `order:` line and place `|` before the first bar to repeat. Without a loop marker, the track ends after the last bar. Run `make test` to rebuild and check the disk. Use `make verify` for the unmodified release.

### Optional title music

Use a compatible PSID v2–v4 file and the Python dependency above.

```sh
make test PSID=path/to/title.sid
```

The default song must support PAL, one SID and VBI playback. The code and data must fit at `$E500–$EFFF`. Both entry points must be in the image. Zero page `$F7–$FE` is available. The checker runs initialization and 15,000 play calls, checks writes, and limits each call to 1,900 cycles and 40 hardware stack bytes. This is a compatibility check for trusted music. Test the result in VICE before using it on a machine.

Run `make` without `PSID` to restore the built-in title music. The release comparison uses the built-in music.

## Memory and timing

Oscar64 builds the demo twice. The first pass resolves its routines under KERNAL. The second pass stores the same bytes in unused bitmap memory so the PRG can end below the I/O area. Startup copies the demo and optional PSID to their execution addresses before drawing the title.

| Range | Purpose during play |
| --- | --- |
| `$00E8–$00EF` | Maze renderer scratch space |
| `$0400–$07FF` | Maze workspace after loading |
| `$0801–$3FFF` | BASIC entry point, main code, state and stack |
| `$4000–$43FF` | Screen matrix and sprite pointers |
| `$4400–$53FF` | Actor frames and title flares |
| `$5400–$546F` | SID state and optional player jumps |
| `$5470–$5BFF` | Screen transitions and record table |
| `$5C00–$5FFF` | Border sprite strips |
| `$6000–$7F3F` | Multicolor bitmap |
| `$7F40–$7FFE` | Help text beyond the bitmap |
| `$8000–$CFFF` | Drawing tables, routines, graphics and music |
| `$E000–$E4FF` | Demo code |
| `$E500–$EFFF` | Optional title player |
| `$F000–$FFEF` | Demo workspace below the interrupt vectors |

CIA2 timer A drives the simulation at about 60 Hz. The PAL display samples that clock once per frame. Raster interrupts at lines 8, 43 and 246 reuse the same eight sprites for the upper strip, actors and lower strip. The bottom interrupt also scans the keyboard and calls the SID player.

## Disk layout

The disk contains `BOOT`, `GAME` and a sequential file with the [loader license](../vendor/krill/README). The bootstrap moves to `$0200` before loading the game. Exomizer uses `$0250` for its table so it leaves the stub and the loader at `$0334` intact. The game makes no disk writes.

Before loading `GAME`, the bootstrap places a CRC-16/XMODEM routine at `$C000`. It checks the complete packed payload, excluding the two-byte disk load address, before starting the unpacker. The unpacked game then reuses that memory. `NO GAME` indicates a failed read. `BAD PRG` indicates a checksum mismatch. Keep `BOOT` and `GAME` from the same build.
