# The fheroes2 core: the design log

What was decided, why, and what was measured. Newest last.

## Build a Heroes of Might and Magic II core (user-decided, 2026-11-17)

Chimera issue 601 asked for engines for Heroes of Might and Magic II and III.
The owner decided to make a game core of fheroes2 (Heroes II) and to park VCMI
(Heroes III). Nothing is pushed: the repository is local until the owner is
asked.

## Feasibility (answers to docs/new-core.md, section 1)

- **Licence.** fheroes2's code is GPL-2.0-or-later and its pictures
  (`files/data/resurrection.h2d`, built into the core) are CC-BY-SA-4.0;
  libsmacker, which it carries, is LGPL-2.1-or-later. The built core is a
  combination of this repository's code (MIT) and fheroes2's, so the package
  is distributed under the GPL-2.0-or-later with the source of every component
  named in it (`waterbox/package-licenses.json`). The game's data is not the
  core's: the project brings it.
- **One thread on one clock.** The game is one thread. Its only other threads
  are the audio and logging workers (`engine/thread.cpp`), which upstream
  already runs synchronously for a WebAssembly build without threads;
  `patches/0001` takes the same path in the core. The game measures time on the
  wall clock only (`engine/timing.h`, `SDL_Delay` in `LocalEvent::HandleEvents`);
  both are the machine's clock here (below).
- **The picture.** The game draws with its own software renderer into an 8-bit
  picture and hands it to SDL, which converts it with the game's palette. The
  core runs the real SDL 2 with its dummy video driver and software renderer
  and reads the window back after each present, the way the other SDL cores do.
  No GPU, no OpenGL.
- **It does not recompile code.** No JIT.
- **What the user brings.** `HEROES2.AGG` (the original game's data file, or
  the free demonstration version's). Optionally the expansion's `HEROES2X.AGG`,
  maps and saved games. The game cannot start without its data file, so a
  public runner proves the build, the guest and the declarations only
  (docs/BUILDING.md).
- **Randomness.** One generator, a PCG32 seeded from `std::random_device`
  (`engine/rand.cpp`). The patch seeds it from the project's Random seed
  setting.

## The shape

- **The step.** The game owns its loops: the main menu, the map, a battle and
  every dialog each loop on their own, call `LocalEvent::HandleEvents` and wait
  a millisecond when idle. The game runs on a stack of its own (`coroutine.c`,
  the OpenBOR core's) and the core switches back to the caller when a sixtieth
  of a second of the machine's time is over.
- **The clock** counts nanoseconds from power-on. It moves where the game waits
  (`SDL_Delay`, `delayforMs`, 1 ms in every `HandleEvents`) and by one microsecond
  at each read of it, so a loop that only polls the clock still ends, the same
  way in every run. Step k ends at (k + 1) / 60 s. SDL's own readings do not
  move it: SDL asks from inside its own calls.
- **Input** is SDL's events: at the start of each step what changed since the
  last becomes key presses, the mouse's motion, buttons and wheel. The pointer
  is two absolute axes, 0 to 65535 across and down the picture, as ScummVM's
  core has it. The game's own cursor is drawn into the picture (the setting
  `cursor soft rendering`). A step in which the game never asked for events is a
  lag step.
- **Files.** `vfs.cpp`: a small file system in the machine's memory (the game's
  folders), with the data file and the maps opened where Chimera mounted them,
  saved games and settings written to memory. The game's own file-system calls
  (`System::IsFile`, `MakeDirectory`, the folder listing, `GetConfigDirectory`)
  go to it by patch, and its `fopen` by the link. The game's pictures file is
  built into the core.
- **Sound** is the core's own mixer (`mixer.c`) in place of SDL_mixer: chunks
  on channels with volumes, a position (pan and distance) and the "channel
  finished" report, run once a step for 735 samples. It is not SDL_mixer's code.
- **Music is off** (decision of the work, not the owner's: see the questions
  in the report). The game's music is XMI converted to MIDI and played by
  SDL_mixer through a MIDI synthesizer; the core has none. The settings file
  the core writes gives the game no music source and a music volume of 0, and
  the mixer accepts the tracks it is given and plays them in silence. A
  synthesizer inside the core (a built-in software one, the way the DOS cores
  have an MT-32) is possible later.
- **Environment.** `getenv` answers nothing; the time zone is UTC; the dates
  in saved games are the Starting Clock setting plus the machine's time.
- **Math.** The game's few transcendental calls (sine, cosine, pow, atan2) are
  `detmath.c`'s in both builds, as in the Retro Engine core.

## Properties

The "Game State" domain holds the step count and clock, the date (day, week,
month, total days), whose turn it is, whether a map is being played, and each
of the six kingdoms' seven resources, which can be written. The date and the
rest are the game's own to move.
