#!/usr/bin/env python3
"""Writes a route (a movie for the core's test runners): one line per step, the
controls held and the pointer's place, from a list of actions.

    make-route.py <name> > route.txt

The routes play the free demonstration version's one map, Broken Alliance, from
power-on (640x480). Pixels are the game's picture's; the pointer's axes are
0..65535 across and down it.

  menu        New Game, Standard Game, the scenario's OK: the map's first day
  turn        the menu, then the hero walks to a place and the day ends
  save        turn, then Quick Save (F2)
  battle      Battle Only: a battle of two armies (the game's random numbers decide it)
  week        the menu, then eight days end: a new week (its random events) begins
"""
import sys

W, H = 640, 480


def axes(x, y):
    return "X=%d Y=%d" % (x * 65536 // W, y * 65536 // H)


class Route:
    def __init__(self):
        self.lines = {}
        self.t = 0

    def hold(self, tokens, frames=1):
        for f in range(self.t, self.t + frames):
            self.lines.setdefault(f, []).append(tokens)

    def wait(self, frames):
        self.t += frames

    def move(self, x, y):
        self.hold(axes(x, y))
        self.t += 8

    def click(self, x, y, button="MouseLeftButton"):
        self.move(x, y)
        self.hold(button, 6)
        self.t += 20

    def text(self):
        last = max(self.lines) + 1 if self.lines else 0
        out = []
        for f in range(max(last, self.t)):
            toks = self.lines.get(f, [])
            out.append(" ".join(toks))
        return "\n".join(out) + "\n"


def menu(r):
    r.wait(100)
    r.click(525, 235)   # New Game
    r.wait(30)
    r.click(340, 341)   # OKAY (the demo's warning)
    r.wait(30)
    r.click(525, 80)    # Standard Game
    r.wait(60)
    r.click(195, 418)   # OKAY (the scenario)
    r.wait(120)


def turn(r):
    menu(r)
    r.click(300, 300)   # the hero's path to a place
    r.click(300, 300)   # and its first step
    r.wait(240)
    r.click(503, 371)   # End Turn
    r.click(258, 290)   # YES: a hero may still move
    r.wait(900)         # the computer players' turns, and the new day


def battle(r):
    r.wait(100)
    r.click(525, 235)   # New Game
    r.wait(30)
    r.click(340, 341)   # OKAY (the demo's warning)
    r.wait(30)
    r.click(525, 272)   # Battle Only
    r.wait(60)
    r.click(226, 457)   # START: a battle of two armies, played at once
    r.wait(500)


def week(r):
    menu(r)
    for _ in range(8):
        r.click(503, 371)   # End Turn
        r.click(258, 290)   # YES: a hero may still move
        r.wait(450)         # the computer players' turns, and the new day


def save(r):
    turn(r)
    r.hold("KeyF2", 6)  # Quick Save
    r.wait(120)


def main():
    name = sys.argv[1] if len(sys.argv) > 1 else "menu"
    r = Route()
    {"menu": menu, "turn": turn, "save": save, "week": week, "battle": battle}[name](r)
    sys.stdout.write(r.text())


if __name__ == "__main__":
    main()
