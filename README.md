# Raid on Fort Knox Deluxe

A one-player maze game for the **PAL Commodore 64**, based on *Raid on Fort Knox* for the VIC-20. Slip past the guards, steal a gold bar and get back to the shaft before the timer runs out.

[**Download the D64**](release/raid-on-fort-knox-deluxe.d64?raw=1) · [Player guide](release/PLAY.txt) · [SHA-256](release/SHA256SUMS) · [Build guide](docs/build.md)

<p>
  <img src="docs/title.png" width="49%" alt="Fort Knox at night in the beams of searchlights on the title screen">
  <img src="docs/game.png" width="49%" alt="A player carrying gold dodges four guards in the red stone maze">
</p>

## Play

Mount the disk in **drive 8**. In VICE, select a PAL C64, enable true drive emulation and leave the borders visible. The score and timer use the top and bottom borders.

```basic
LOAD"*",8,1
RUN
```

Connect a joystick to **port 2** or use the keyboard. Press **Space** to choose a starting level from 1 to 4, then **Fire** or **F1** to play. You can start during the demo as well.

| Action | Joystick | C64 keyboard |
| --- | --- | --- |
| Move up | Up | `P` |
| Move left | Left | `L` |
| Move right | Right | `;` |
| Move down | Down | `.` |
| Start | Fire | `F1` |
| Select starting level | | `Space` |
| Show credits from the title screen | | `C` |
| Switch between bass and high siren | | `M` |

The **Level** number shows your starting difficulty. **Guards** shows the current patrol size.

## Bank the gold

1. Leave the shaft at the top right and head for one of the three vaults on the left. You keep moving until you hit a wall. Steer at the junctions.
2. Walk into the gold to pick up one bar. The guards speed up. Race back to the shaft and **push up** to bank it.
3. Each remaining unit of time scores one point. If the timer empties, the guards reach full speed. You can still deliver the bar for zero points.

If a guard catches you, you lose a life. Any bar you were carrying goes back into its vault. You keep the points from earlier deliveries.

Empty all three vaults to earn **100 points per guard** and advance to the next maze. Each round adds one guard and one bar per vault, up to seven of each. The four mazes repeat.

You start with three lives. The icons along the bottom count all remaining lives, including your current one. Reaching **1,000 points** earns one extra life per game.

## High scores

Type three letters, or move up and down to choose a letter. Fire, F1 or Return accepts it. Left or Del takes you back one position. After 20 seconds the game accepts the initials on screen. The five best scores stay in memory until reset or reload.

## Build and test

Run `make` to build the disk or `make verify` to run the tests and compare the result with the included D64. The [build guide](docs/build.md) lists the tools, versions, emulator checks and asset formats.

The [maze layouts](assets/mazes.txt), [SpritePad sheet](assets/characters.spd) and [SID scores](assets/music) are editable.

## Credits

Original VIC-20 game developed by **John Moynihan**. Original game (C) Commodore 1982.

The *VIC-20 Contract Report – ROM Cartridge Software* dated May 5, 1982 lists Moynihan as the developer of cartridge VIC 1913 and gives *Bank Robber* as the earlier title.

**Loader by Krill** (Gunnar Ruthenberg). The [loader notes](vendor/krill/NOTICE.md) describe the source and build settings. The [loader license](vendor/krill/README) is also on the disk.

[Oscar64](https://github.com/drmortalwombat/oscar64) by **drmortalwombat and contributors** compiles the game. The [license supplied with Oscar64](licenses/GPL-3.0.txt) is included in the player ZIP.

The [cc65](https://github.com/cc65/cc65) tools `ca65` and `ld65` assemble and link the bootstrap. **Exomizer** by **Magnus Lind** packs the programs. **VICE** provides `c1541` for building the disk and `x64sc` for testing.

The [in-game credits](docs/credits.png) follow the high scores. Hold **C** on the title screen to keep them in view.

## License

Our own code in this repository is available under the [MIT License](LICENSE). That covers the source, tools, tests and build files.

The license does not cover the Raid on Fort Knox name, graphics, sound or maze data, including the copies in `assets`, `src/gfx`, the D64 and the screenshots. Rights in the original game belong to their owners. Original game (C) Commodore 1982. This is a free fan-made port, not affiliated with or endorsed by Commodore.

Krill's loader and Oscar64 keep their own licenses: [vendor/krill/README](vendor/krill/README) and [licenses/GPL-3.0.txt](licenses/GPL-3.0.txt).
