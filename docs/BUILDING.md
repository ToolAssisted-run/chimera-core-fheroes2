# Building and testing the fheroes2 core

## Requirements

- Linux on x86-64, with GCC and G++ (the guest kit's compiler is the system's,
  over miniBox's sysroot), make, Python 3, git, binutils.
- A Chimera checkout beside this one, with miniBox built: its host library
  and C guest toolchain (`meson-linux`), and its C++ toolchain (`meson-cpp`),
  which the game's C++ is built with:

      mb=<chimera>/extern/chimera-common-minibox
      meson setup "$mb/build/meson-linux" "$mb" && meson compile -C "$mb/build/meson-linux"
      meson setup "$mb/build/meson-cpp" "$mb" -Dguest_cpp=true && meson compile -C "$mb/build/meson-cpp"

- For the frontend test: Chimera built (its `chimera-run` and its window,
  built by `<chimera>/tools/ci-chimera.sh`). The window runs headless and
  needs no display.
- No system library: SDL 2 and zlib are built from their own sources, in the
  submodules.

## Sources

    git clone --recursive https://github.com/ToolAssisted-run/chimera-core-fheroes2

`extern/fheroes2` is fheroes2 at commit 01c56a6 (version 1.1.18, in
development, 2026-11-14), `extern/SDL` SDL 2.32.10 and `extern/zlib` zlib
1.3.2. The build applies `patches/` to `extern/fheroes2` in place;
`waterbox/apply-patches.sh` leaves a tree that already has the whole series
alone and refuses one that has part of it.

## The steps

From `waterbox/`, with `MB=<chimera>/extern/chimera-common-minibox`:

1. `make -f native.mk -j8 MB=$MB`: `build/native/run-native`, the native
   reference (the game, SDL and zlib compiled for this computer), and
   `build/native/run-wbx`, which runs a `core.wbx` in the sandbox. Both builds
   compile every file of the game: about 250 files of C++ each.
2. `make -f guest.mk -j8 MB=$MB`: `build/guest/core.wbx`, checked by miniBox's
   `check-wbx.sh` (no thread-local variables without a segment, no red zone).
3. `./build-package.sh -m $MB` (or `-r <chimera>` to install it in that
   checkout's `build/Cores`): `fheroes2.chimeraCore`. It does step 2 itself.

## The tests

- `waterbox/run-gate.sh -m <mb> [-g <HEROES2.AGG> -M <a .mp2 map>]`: builds
  both, then the core's tests. The tests that need no game data (refusals,
  the clock, the firmware, the declarations) run anywhere; the rest need
  `HEROES2.AGG` and a map, and are skipped, and said to be skipped, without
  them. The free demonstration version of the game has both (`DATA/HEROES2.AGG`,
  `MAPS/BROKENA.MP2`).
- `tests/run-frontend.sh --chimera-root <chimera> -g <HEROES2.AGG> -M <map>`:
  the package through `chimera-run` and through Chimera's window.
- Chimera's contract tests, against the package's folder:

      CHIMERA_CORES_DIR=<folder> <chimera>/build/meson-linux/source/ui/test-packages

The runners take a work folder holding what Chimera would mount: `HEROES2.AGG`,
a `slots` file (`{"maps":["BROKENA.MP2"]}`) and a `settings` file. A movie for
them is `--movie <file>` (one line a step naming the controls held, such as
`MouseLeftButton KeyReturn`, and the pointer's place as `X=<0..65535>
Y=<0..65535>`), or `--press AT:TOKENS:LEN` and `--mouse AT:X,Y`.
`tests/make-route.py` writes the routes the tests play. The tokens are
`waterbox.config`'s control names without spaces.

`--screenshot AT:file.tga` writes a step's picture.

## What CI covers

A public runner has no game data, and none may be put there. It builds both
flavours, checks the guest, refuses a missing and a damaged data file the same
way in both, checks the declarations, builds the package and runs Chimera's
contract tests on it. Everything that plays the game is run where the data
file is.

## Troubleshooting

- "error.data_file_is_missing": the work folder has no `HEROES2.AGG`.
- A game that opens and shows a picture saying the data files are missing:
  the data file is damaged (the core refuses the obvious cases).
- The native reference's build changes when `waterbox/sources.mk` does: every
  object depends on the flags it was built with, so a flag change rebuilds the
  game (a quarter of an hour on a busy machine).
