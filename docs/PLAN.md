# The fheroes2 core: the design log

What was decided, why, and what was measured. Newest last.

## Build a Heroes of Might and Magic II core (user-decided, 2026-11-17)

Chimera issue 601 asked for engines for Heroes of Might and Magic II and III.
The owner decided to make a game core of fheroes2 (Heroes II) and to park VCMI
(Heroes III). The repository stayed on this computer until the owner decided
to publish it (2026-11-19, the last entry).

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
- **Sound effects** are the core's own mixer (`mixer.c`) in place of SDL_mixer: chunks
  on channels with volumes, a position (pan and distance) and the "channel
  finished" report, run once a step for 735 samples. It is not SDL_mixer's code.
- **Music** (owner, 2026-11-17: "add a built-in software MIDI synthesizer so
  the music plays, deterministic"). The game converts its music (XMI in its data
  file) to a standard MIDI file in memory and gives it to SDL_mixer, which plays
  it through a synthesizer; the core's `music.c` is that part. It reads the MIDI
  file into events timed in samples (whole-number arithmetic from the file's
  ticks and tempos), plays them on a synthesizer driven only by the samples a
  step asks for (never a clock), and tells the game "music finished" where it
  waits (`chimera_delay_us`), not from inside the mixing, because the game's
  answer starts the next track. The synthesizer is **TinySoundFont** (MIT, one
  header, `extern/TinySoundFont`), reading SF3 SoundFonts through **stb_vorbis**
  (public domain or MIT, `extern/stb`). The instruments are **fheroes2's own
  SoundFont**, `files/soundfonts/fheroes2.sf3`: GeneralUser GS v1.471 by S.
  Christian Collins, cut down by fheroes2 to the instruments the game's
  tracks use (2.6 MB), built into the core and found by the game in its
  folder like any file. Why these: TinySoundFont is the smallest synthesizer
  that reads SoundFonts, in plain C with no threads and no dependencies, and
  its floating-point math goes through `detmath.c` like the game's, so the
  samples are the same in both builds; the SoundFont is the one fheroes2 itself
  plays the same tracks with, so the music is what players of fheroes2 hear.
  GeneralUser GS's licence (v2.0, `extern/fheroes2/files/soundfonts/
  GeneralUser-GS-LICENSE.txt`) says it may be used without restriction, in
  software projects too, and modified or repackaged; its author adds that he
  cannot be sure where every sample came from, though none are from commercial
  banks (the same is said of it in fheroes2, which ships it). The project's
  settings file gives the game the music type "original" and volume 6, the
  game's own defaults; the game's options screen changes them.
- **Environment.** `getenv` answers nothing; the time zone is UTC; the dates
  in saved games are the Starting Clock setting plus the machine's time.
- **Math.** The game's few transcendental calls (sine, cosine, pow, atan2) are
  `detmath.c`'s in both builds, as in the Retro Engine core.

## Properties

The "Game State" domain holds the step count and clock, the date (day, week,
month, total days), whose turn it is, whether a map is being played, and each
of the six kingdoms' seven resources, which can be written. The date and the
rest are the game's own to move.

## Things that were found building it (2026-11-17)

- **The sound was silent in both builds, and the two builds agreed.** SDL's audio
  converters on x86-64 are the SSE2 ones, chosen by asking the CPU, which this
  build turns off (SDL_CPUINFO_DISABLED); every sound effect failed to convert.
  Native = sandbox passed on silence. One SDL file is built without SSE2
  declared, which makes SDL choose its C converters. The gate's "sound" test
  now requires samples that are not silence (2,735,672 of 3,234,000 on the route)
  and the same in both builds.
- **The random seed did nothing.** The program's globals drew from the generator
  before the settings were read; it is started again from the seed at Init
  (`chimera_random_reseed`). Shown by the property Random Next, which differs by
  seed and is the same in both builds. A battle (Battle Only) played with seed 1
  and seed 2 has other pictures.
- **A picture presented while turbo (the picture not wanted) was lost** when the
  next step wanted it and the game drew nothing new: chimera-run's last picture
  was the game's first splash screen. The present is now remembered and read at
  the end of the first step that wants it. Seen failing in the frontend test
  (480 of 480 lines differ) before the change, and passing (every pixel the same)
  after.
- **The data file is checked** (a count of files and a table that fit the file's
  size). A file of zeros used to start the game, which drew its own "data files
  missing" picture and was taken for a game that had started.

## Measured (2026-11-17)

On the free demonstration version's data file (HEROES2.AGG, 43,362,148 bytes, SHA-1
1A8D746D968A5E28BDE7815BD572E01DFF223FF7) and its one map (BROKENA.MP2), on
jaffanator01 (a computer shared with other jobs, load about 230), x86-64 only:

- The route (tests/make-route.py "save"): from power-on, New Game, the demo's
  warning, Standard Game, the scenario's OK, a hero walks, End Turn, the computer
  players' turns, Day 2, Quick Save: 2200 steps. Native = sandbox on every step's
  picture, sound, length and lag, the step count, the memory domain and the bytes
  of the two saved games (AUTOSAVE.sav 59,577 and QUICKSAVE.sav 60,041 bytes).
- A state saved and loaded before every step = straight (27,286,784 bytes a state).
  Saved at steps 100, 700 and 1500, loaded in a new host = straight.
- The host stopped for 300 ms at step 1000 = no change. On a test build whose clock
  adds the computer's own time (`-DH2_HOST_CLOCK`, never shipped), the same
  stall changes the picture hash (f4cef02129d64d6f without the stall, 9baa9127eec2d18f
  with it, over 900 steps); the real build's is 5e75366d74053d57 either way.
- Turbo: the first half not drawn, the second half's pictures, the clock and the
  memory are the straight run's.
- Settings: resolution 800x600 draws 800x600; seed 12345 native = sandbox.
- Pokes: Blue.Gold written before step 1150 is 99999 ten steps later, both builds.
- Disk: strace of both builds playing the route (it saves the game) shows nothing
  opened for writing, made, removed or renamed outside the test's own folder.
- Speed: 2200 steps in 9 s native and 11 s sandbox on the loaded computer, with the
  music (about 200 a second in the sandbox; the game's own rate is 60). core.wbx is
  23.5 MB, the package 5.6 MB (the 44 KB pictures file and the 2.6 MB SoundFont inside).
- The package through Chimera (a build of the commit with Chimera's core windows,
  issue 610): `chimera-run` on a hand-made project (the data file its firmware, the
  map in its slot) ends on the reference's last picture, every pixel the same;
  Chimera's window run headless plays the same project to the same picture;
  the package's bindings are Chimera's defaults; Chimera's package checks (the
  contract tests) pass, 0 failed. The package carries Export Save Data (miniBox's
  window), nothing else.
- The gate: 30 tests pass, 0 fail, 0 skipped with the data file (the 5 that need no game
  data pass without it, and the rest are skipped, and said so). The music test: the main
  menu with nothing pressed gives 280,926 of 441,000 samples that are not silence (peak
  3,725), the same in both builds; the route's sound effects and music together are
  the same in both builds, and a state saved and loaded around every step and in a new
  process is the same, so the synthesizer's state travels in a savestate.
- The check of the music test sees silence: on a file of zeros it exits 1.

Each new test was broken on purpose and seen to fail: refusals (a file of zeros
started the game before the data file was checked), equivalence (the saved games
differed in the script until they were compared in both runs), the seed
(unchanged picture and Random Next before the reseed), the picture's frontend test
(before the remembered present), sound (silent before the converters), stall
(the host-clock build above), teeth (one extra key press changes the digests).
Not broken on purpose: turbo's "memory is the straight run's", pokes, save data,
disk (a run that writes was not tried) and the settings' resolution.

## Not proved

- Windows and macOS (the package is the same guest; the frontend test was run on
  Linux only).
- A retail data file, the expansion (HEROES2X.AGG), campaigns, multiplayer, the
  editor: not tried. Only the demo's one scenario was played.
- The game's videos (no slot for them: the intro videos are
  skipped when absent).
- A public runner cannot play the game: no data file may be put there.
- The translations were written for this core (`waterbox/i18n/texts.py`, written
  out by `write-languages.py`); no native speaker has read them. The sentence
  "It is part of the machine, so a movie needs the same value." and a few others
  are the OpenBOR core's own translations, reused.

## Music, the demo in CI and the translations (user-decided, 2026-11-17)

The owner asked for four things after the first report: rebuild against the
Chimera with miniBox's window kit (done: the core's one window, Export Save Data,
is the kit's; the core has none of its own), a built-in synthesizer for the music
(above), the free demo fetched by CI from the Internet Archive and checked by its
pinned SHA-256 so the whole gate plays it on the runner (`.github/workflows/
chimera.yml`; nothing committed), and the 25 other languages (written, not read by
native speakers). The repository's own files stay MIT with the GPL note, the pin
stays the tested commit, and HEROES2.AGG has no pinned hash.

## Published (user-decided, 2026-11-19)

The owner asked for the core to be published once Chimera's core tools had
moved into the cores. Before the first push it was built and tested again
against Chimera's main of that day (53341840, miniBox 3a483f3), with every step
of this repository's CI run as GitHub runs it, in an Ubuntu 24.04 container on
jaffanator01 (load about 240): the demo fetched and checked, the test script 30
passed, 0 failed, 0 skipped; the frontend test 4 of 4; Chimera's package checks
26 passed, 0 failed.
Export Save Data, opened as Chimera's window opens it on the frontend test's
project played to step 2300, listed the route's two saved games
(AUTOSAVE.sav 59,577 bytes, QUICKSAVE.sav 60,041) and wrote them as one zip.

The workflow uploaded the package as `fheroes2-<commit>-x86_64` and named its
one CPU to the publish step. Given a CPU, that step looks for a folder per CPU,
and a download that matches one artifact makes none: the Sonic 3 A.I.R. core's
first nightly failed that way. It now uploads `fheroes2-<commit>` and names no
CPU, as the other x86_64-only cores do.

## 2026-12-11: the picture handed out is in no state (Chimera's turbo states check)

Chimera's Turbo seek runs steps without drawing them
(`SetRenderingEnabled(0)`) and stores states on the way. A state stored on
such a step must be the same bytes as one stored after the same steps drawn,
and was not: TAStudio's state history check reported them as bad. Chimera's
check named three things:

- the picture handed out (`g.picture`) and the switch (`g.render`, with
  `g.unread`, a present not yet read back), in the driver's `g`;
- SDL's renderer: `SDL_RenderPresent` is the core's (`seams.c`) and never
  reached SDL's, so what the game drew stayed in SDL's queue of drawing
  commands until `SDL_RenderReadPixels`, which runs only on a step read, drew
  it;
- the heap: `SDL_RenderReadPixels` takes and gives back memory, so after a
  stretch of steps not read, the game's later allocations were at other
  addresses (the allocator's own state, and pointers in the game's AI and
  world objects).

Now the queue is drawn into the window at every present and at the end of
every step, read or not (`SDL_RenderFlush`); the picture is copied from the
window's surface directly, at the end of a step that is read, and is
`g_picture`, in no state (`ECL_INVISIBLE`); the switch and `g.unread` are
gone. Every step read copies the whole window again and nothing reads the
copy back, so it is only output. Drawing the queue on every step costs
little: it was drawn anyway at the next step read, or when the game next
changed a texture it used.

The owner decided that every core's test script runs Chimera's check for
this (user-decided, 2026-12-10): `run-frontend.sh`'s `engine:turbo-states`
plays the route's project on the demo's data and compares the states at
steps 500, 1000 and 1500 stored drawn and not drawn
(`chimera-run --check-turbo-states`, 4 to 7 seconds for its 4 runs). Before
the change it named `g` and about 120 places in the heap; with the picture
only moved out and the read still `SDL_RenderReadPixels`, it still named the
allocator and the AI's objects; with `g_picture` put back into the state,
broken on purpose, it failed and named `g_picture`.
