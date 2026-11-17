# AGENTS.md - chimera-core-fheroes2

fheroes2 (Heroes of Might and Magic II) as a Chimera game core: the game's
own code, SDL 2 and zlib, built for miniBox's sandbox and driven a step at a
time. The user brings HEROES2.AGG. Read Chimera's `docs/new-core.md` and
`docs/game-cores.md` and this repository's `docs/PLAN.md` first.

## Layout

- `extern/` - submodules, each at a pinned commit: `fheroes2`, `SDL` (2.32),
  `zlib`, `TinySoundFont`, `stb` (its `stb_vorbis.c`). The build applies `patches/` to `extern/fheroes2` in place
  (`waterbox/apply-patches.sh`, which checks the whole series).
- `patches/` - numbered patches to fheroes2.
- `waterbox/` - the core: `h2-driver.cpp` (the machine: the step, the clock, the
  input, the picture), `seams.c` (every call of the game's and SDL's the core
  answers, by the linker's `--wrap`), `vfs.cpp` (the machine's files),
  `mixer.c` (the sound effects), `music.c` (the music: a MIDI sequencer and TinySoundFont), `game-state.cpp` (the properties), `wbx-entry.c` (the
  exports), `coroutine.c` (the game's own stack); the makefiles (`sources.mk`,
  `native.mk`, `guest.mk`); the package's declarations (`waterbox.config`,
  `file_slots.json`, `default_keybinds.json`, `package-licenses.json`, written
  or checked by `gen-config.py`); the harness (`gate-harness.h`, `run-native.c`,
  `run-wbx.c`) and `run-gate.sh`.
- `tests/` - the frontend test and its helpers.
- `build/` - every output. Ignored by git.

## Commands

    mb=<chimera>/extern/chimera-common-minibox
    make -C waterbox -f native.mk -j8 MB=$mb     # the native reference
    make -C waterbox -f guest.mk -j8 MB=$mb      # core.wbx
    waterbox/run-gate.sh -m $mb -g <HEROES2.AGG> # the core's tests
    waterbox/build-package.sh -r <chimera>       # the package, installed
    tests/run-frontend.sh --chimera-root <chimera>

## Rules

- Everything the game can observe comes from the core: no host clock, no host
  file, no environment, no time zone. A new call the game makes to the outside
  gets an answer in `seams.c` that is the same in both builds, and its name in
  `sources.mk`'s WRAPS.
- Nothing is written to the host: the game's files are `vfs.cpp`'s.
- The texts a person reads: English in `gen-config.py`, the other 25 languages in
  `waterbox/i18n/texts.py`, written by `write-languages.py` (it refuses a key
  without a translation).
- A change to `waterbox.config`'s controls is made in `gen-config.py`, which
  writes `input-keys.h`, `input-names.h` and the keybinds.
- Every new test is broken on purpose once and seen to fail.
- Write in plain language; prose is ASCII.
- Stop a run by its PID, never with `pkill -f`.
