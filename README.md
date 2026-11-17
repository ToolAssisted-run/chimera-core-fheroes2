# chimera-core-fheroes2

[fheroes2](https://github.com/ihhub/fheroes2), the open source engine for
Heroes of Might and Magic II, as a [Chimera](https://github.com/ToolAssisted-run/chimera)
core: a game core, run by Chimera's engine, sandbox, projects, movies and
TAStudio like any other core. The game is played with the mouse and the
keyboard.

## What the user brings

The core carries no game data. A project supplies:

- **HEROES2.AGG** (firmware): the data file of Heroes of Might and Magic II,
  from the original game's DATA folder or from its free demonstration version.
- Optionally the expansion's HEROES2X.AGG (Price of Loyalty), maps (`.mp2`,
  `.mx2`, `.fh2m`) and saved games (`.sav`), as project files.

## What is different from the game on a computer

- The game runs on a clock of its own, sixty steps a second, so a movie plays
  the same every time. The random seed, the starting date, the walking, computer
  player and battle speeds and the picture's size are the project's settings.
- The sound effects play through the core's own mixer and the music (the game's
  MIDI) through a software synthesizer inside the core, the same in every run.
- Nothing is written to the computer's disk: the game's settings and its saved
  games live in the machine's memory and travel in savestates. Emulator > Export
  Save Data writes the saved games out.

See [docs/BUILDING.md](docs/BUILDING.md) to build it and
[docs/PLAN.md](docs/PLAN.md) for what was decided and measured.

## Licence

The files of this repository are MIT. The built core contains fheroes2
(GPL-2.0-or-later), whose pictures in `resurrection.h2d` are CC-BY-SA-4.0, so
the package is distributed under the GPL-2.0-or-later with the source of every
component named in it. See [LICENSE](LICENSE).
