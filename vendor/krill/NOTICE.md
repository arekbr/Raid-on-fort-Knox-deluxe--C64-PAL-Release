# Loader by Krill

The disk loader is the November 2022 release by Gunnar Ruthenberg (Krill of Plush), revision 194. The [upstream README](README) includes the copyright notice, license and technical documentation.

The source comes from [ys2-intro](https://codigo.otomatalabs.net/otomatalabs/ys2-intro) at revision `31286bcad530238aa4034a1f35e16752bc1ea0d6`.

This build uses raw file loading, an installer at `$2000`, a resident at `$0334` and zero page starting at `$80`. It targets PAL machines with KERNAL fallback enabled.

The [1541 drive code](source/loader/src/drives/drivecode1541.s) skips speculative prefetch of the next file. This prevents a stale block length when loading a single-sector file after a longer file. Three NOPs replace the decrement of `prpnxtfjmp`, and the drive jumps to `idleloop41` after a load. Use explicit file names. Empty-name sequential loading is unavailable.

The [C64 KERNAL fallback](source/loader/src/resident.s) preserves the status of the last read across channel close. This keeps the end-of-file indication intact when a virtual drive changes the status during close. Read errors still propagate to the caller.
