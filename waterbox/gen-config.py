#!/usr/bin/env python3
"""Writes what the frontend is told about this core, and the tables the code
shares with it, from one list of the controls:

  waterbox.config          the machine: video, sound, settings, firmware,
                           the controls, their letters and headers
  default_keybinds.json    the keyboard to the keyboard, the mouse to the mouse
  input-keys.h             what each control sends to SDL (the core)
  input-names.h            the controls' tokens (the test harness)
  languages/en.json        the English of every key named here (merged with
                           the keys the code names, which are kept)

usage: gen-config.py
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

# ---- the texts a person reads ----------------------------------------------
TEXTS = {}


def text(key, english):
    if TEXTS.setdefault(key, english) != english:
        sys.exit("%s has two texts: %r and %r" % (key, TEXTS[key], english))
    return key


# ---- the controls -----------------------------------------------------------
# (name in waterbox.config, kind, code (the mouse's SDL button, the wheel's
#  direction), SDL's key symbol, SDL's scancode, movie letter, header, what
#  Chimera sends for it by default)
MOUSE, WHEEL, KEY = "H2_CTRL_MOUSE", "H2_CTRL_WHEEL", "H2_CTRL_KEY"


def k(name, sym, scan, letter, header, bind):
    return (name, KEY, 0, sym, scan, letter, header, bind)


CONTROLS = [
    ("Mouse Left Button", MOUSE, "SDL_BUTTON_LEFT", "0", "0", "l", "ML", "WMouse L"),
    ("Mouse Right Button", MOUSE, "SDL_BUTTON_RIGHT", "0", "0", "r", "MR", "WMouse R"),
    ("Mouse Middle Button", MOUSE, "SDL_BUTTON_MIDDLE", "0", "0", "m", "MM", "WMouse M"),
    ("Mouse Wheel Up", WHEEL, "1", "0", "0", "u", "WU", ""),
    ("Mouse Wheel Down", WHEEL, "-1", "0", "0", "d", "WD", ""),
    k("Key Escape", "SDLK_ESCAPE", "SDL_SCANCODE_ESCAPE", "e", "Esc", "Escape"),
]
for n in range(1, 13):
    CONTROLS.append(k("Key F%d" % n, "SDLK_F%d" % n, "SDL_SCANCODE_F%d" % n, "%d" % (n % 10), "F%d" % n, "F%d" % n))
CONTROLS += [
    k("Key PrintScreen", "SDLK_PRINTSCREEN", "SDL_SCANCODE_PRINTSCREEN", "p", "PrSc", "PrintScreen"),
    k("Key Grave", "SDLK_BACKQUOTE", "SDL_SCANCODE_GRAVE", "`", "`", "Backtick"),
]
for d in "1234567890":
    CONTROLS.append(k("Key " + d, "SDLK_" + d, "SDL_SCANCODE_" + d, d, d, "Number" + d))
CONTROLS += [
    k("Key Minus", "SDLK_MINUS", "SDL_SCANCODE_MINUS", "-", "-", "Minus"),
    k("Key Equals", "SDLK_EQUALS", "SDL_SCANCODE_EQUALS", "=", "=", "Equals"),
    k("Key Backspace", "SDLK_BACKSPACE", "SDL_SCANCODE_BACKSPACE", "b", "Bksp", "Backspace"),
    k("Key Tab", "SDLK_TAB", "SDL_SCANCODE_TAB", "t", "Tab", "Tab"),
]
ROWS = ["QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"]
PUNCT_AFTER = {
    "P": [k("Key LeftBracket", "SDLK_LEFTBRACKET", "SDL_SCANCODE_LEFTBRACKET", "[", "[", "LeftBracket"),
          k("Key RightBracket", "SDLK_RIGHTBRACKET", "SDL_SCANCODE_RIGHTBRACKET", "]", "]", "RightBracket"),
          k("Key Backslash", "SDLK_BACKSLASH", "SDL_SCANCODE_BACKSLASH", "\\", "\\", "Backslash")],
    "L": [k("Key Semicolon", "SDLK_SEMICOLON", "SDL_SCANCODE_SEMICOLON", ";", ";", "Semicolon"),
          k("Key Quote", "SDLK_QUOTE", "SDL_SCANCODE_APOSTROPHE", "'", "'", "Apostrophe"),
          k("Key Enter", "SDLK_RETURN", "SDL_SCANCODE_RETURN", "e", "Ent", "Enter"),
          k("Key LeftShift", "SDLK_LSHIFT", "SDL_SCANCODE_LSHIFT", "s", "LSh", "Shift, LeftShift")],
    "M": [k("Key Comma", "SDLK_COMMA", "SDL_SCANCODE_COMMA", ",", ",", "Comma"),
          k("Key Period", "SDLK_PERIOD", "SDL_SCANCODE_PERIOD", "p", ".", "Period"),
          k("Key Slash", "SDLK_SLASH", "SDL_SCANCODE_SLASH", "/", "/", "Slash"),
          k("Key RightShift", "SDLK_RSHIFT", "SDL_SCANCODE_RSHIFT", "s", "RSh", "RightShift")],
}
for row in ROWS:
    for c in row:
        CONTROLS.append(k("Key " + c, "SDLK_" + c.lower(), "SDL_SCANCODE_" + c, c, c, c))
    CONTROLS += PUNCT_AFTER[row[-1]]
CONTROLS += [
    k("Key LeftCtrl", "SDLK_LCTRL", "SDL_SCANCODE_LCTRL", "c", "LCtl", "Ctrl, LeftCtrl"),
    k("Key LeftAlt", "SDLK_LALT", "SDL_SCANCODE_LALT", "a", "LAlt", "Alt, LeftAlt"),
    k("Key Space", "SDLK_SPACE", "SDL_SCANCODE_SPACE", "s", "Spc", "Space"),
    k("Key RightAlt", "SDLK_RALT", "SDL_SCANCODE_RALT", "a", "RAlt", "RightAlt"),
    k("Key RightCtrl", "SDLK_RCTRL", "SDL_SCANCODE_RCTRL", "c", "RCtl", "RightCtrl"),
    k("Key Home", "SDLK_HOME", "SDL_SCANCODE_HOME", "h", "Home", "Home"),
    k("Key PageUp", "SDLK_PAGEUP", "SDL_SCANCODE_PAGEUP", "p", "PgUp", "PageUp"),
    k("Key Delete", "SDLK_DELETE", "SDL_SCANCODE_DELETE", "d", "Del", "Delete"),
    k("Key End", "SDLK_END", "SDL_SCANCODE_END", "e", "End", "End"),
    k("Key PageDown", "SDLK_PAGEDOWN", "SDL_SCANCODE_PAGEDOWN", "p", "PgDn", "PageDown"),
    k("Key Up", "SDLK_UP", "SDL_SCANCODE_UP", "^", "Up", "Up"),
    k("Key Left", "SDLK_LEFT", "SDL_SCANCODE_LEFT", "<", "Left", "Left"),
    k("Key Down", "SDLK_DOWN", "SDL_SCANCODE_DOWN", "v", "Down", "Down"),
    k("Key Right", "SDLK_RIGHT", "SDL_SCANCODE_RIGHT", ">", "Rght", "Right"),
    k("Key KeyPadDivide", "SDLK_KP_DIVIDE", "SDL_SCANCODE_KP_DIVIDE", "/", "KP/", "KeypadDivide"),
    k("Key KeyPadMultiply", "SDLK_KP_MULTIPLY", "SDL_SCANCODE_KP_MULTIPLY", "*", "KP*", "KeypadMultiply"),
    k("Key KeyPadMinus", "SDLK_KP_MINUS", "SDL_SCANCODE_KP_MINUS", "-", "KP-", "KeypadSubtract"),
]
for d in "789":
    CONTROLS.append(k("Key KeyPad" + d, "SDLK_KP_" + d, "SDL_SCANCODE_KP_" + d, d, "KP" + d, "Keypad" + d))
CONTROLS.append(k("Key KeyPadPlus", "SDLK_KP_PLUS", "SDL_SCANCODE_KP_PLUS", "+", "KP+", "KeypadAdd"))
for d in "456123":
    CONTROLS.append(k("Key KeyPad" + d, "SDLK_KP_" + d, "SDL_SCANCODE_KP_" + d, d, "KP" + d, "Keypad" + d))
CONTROLS += [
    k("Key KeyPadEnter", "SDLK_KP_ENTER", "SDL_SCANCODE_KP_ENTER", "e", "KPEn", "KeypadEnter"),
    k("Key KeyPad0", "SDLK_KP_0", "SDL_SCANCODE_KP_0", "0", "KP0", "Keypad0"),
    k("Key KeyPadPeriod", "SDLK_KP_PERIOD", "SDL_SCANCODE_KP_PERIOD", "p", "KP.", "KeypadDecimal"),
]

AXES = [
    {"name": "Mouse Position X", "min": 0, "max": 65535, "neutral": 32768, "header": "MPX"},
    {"name": "Mouse Position Y", "min": 0, "max": 65535, "neutral": 32768, "header": "MPY"},
]
AXIS_BINDS = {"Mouse Position X": "WMouse X", "Mouse Position Y": "WMouse Y"}

# ---- the settings, firmware ---------------------------------------------------
MACHINE = "It is part of the machine, so a movie needs the same value."
RESOLUTIONS = ["640x480", "800x600", "1024x768", "1280x720", "1280x1024", "1600x1200", "1920x1080"]
SETTINGS = [
    {"name": "startTime", "display": text("setting.starttime", "Starting Clock"),
     "type": "datetime", "min": 0, "max": 4102444800, "default": 946684800,
     "description": text("setting.starttime.about",
                         "The date and time the game reads when it starts, in UTC; it then runs with the steps. "
                         "The dates in its saved games and its records are from it. The default is the first of "
                         "January 2000. " + MACHINE)},
    {"name": "randomSeed", "display": text("setting.randomseed", "Random seed"),
     "type": "int", "min": 0, "max": 2147483647, "default": 0,
     "description": text("setting.randomseed.about",
                         "The number the game's random numbers start from: its battles, its map events and the "
                         "choices of its computer players. The same seed and the same inputs give the same game. " + MACHINE)},
    {"name": "resolution", "display": text("setting.resolution", "Game resolution"),
     "type": "enum", "options": RESOLUTIONS, "default": "640x480",
     "description": text("setting.resolution.about",
                         "The size of the game's picture, in pixels. 640x480 is the original game's. A bigger one "
                         "shows more of the map. The game's own options screen can change it too. " + MACHINE)},
    {"name": "heroesSpeed", "display": text("setting.heroesspeed", "Hero speed"),
     "type": "int", "min": 1, "max": 10, "default": 4,
     "description": text("setting.heroesspeed.about",
                         "How fast your heroes walk across the map, from 1 (slowest) to 10. It changes how long a "
                         "move takes, in steps. " + MACHINE)},
    {"name": "aiSpeed", "display": text("setting.aispeed", "Computer player speed"),
     "type": "int", "min": 0, "max": 10, "default": 4,
     "description": text("setting.aispeed.about",
                         "How fast the computer players' heroes move on the map, from 0 (not shown) to 10. " + MACHINE)},
    {"name": "battleSpeed", "display": text("setting.battlespeed", "Battle speed"),
     "type": "int", "min": 1, "max": 10, "default": 4,
     "description": text("setting.battlespeed.about",
                         "How fast the animations of a battle play, from 1 (slowest) to 10. " + MACHINE)},
]

# what the code's own answers say (h2-driver.cpp, vfs.cpp, game-state.cpp): keys of the tables
for key, english in [
    ("error.data_file_is_missing", "The game's data file (%1) is missing."),
    ("error.data_file_is_not_the_game_s_data", "%1 is not a Heroes of Might and Magic II data file."),
    ("error.save_data_file_could_not_be_read", "The saved game %1 could not be read."),
    ("error.no_memory_for_the_game_s_stack", "There is no memory for the game's stack."),
    ("error.the_game_did_not_start_its_data_file_may_not_be_the_game_s",
     "The game did not start. Its data file may not be the game's, or may be damaged."),
    ("error.the_game_did_not_draw_its_first_picture_in_%d_steps",
     "The game did not draw its first picture in %1 steps."),
    ("property.frame_count.about", "The steps the machine has run."),
    ("property.clock_ns.about", "The machine's clock, in nanoseconds since power-on."),
    ("property.date_day.about", "The day of the week, from 1 to 7."),
    ("property.date_week.about", "The week of the month, from 1 to 4."),
    ("property.date_month.about", "The month, from 1."),
    ("property.date_total_days.about", "The days since the game began, from 1."),
    ("property.current_player.about", "The player whose turn it is."),
    ("property.map_loaded.about", "Whether a map is being played."),
    ("property.random_next.about", "The next number the game's random generator will give. Reading it does not use it."),
    ("property.resource.about", "A kingdom's stock of this resource. A change is the game's from the next step."),
    ("slot.expansion", "Expansion data"),
    ("slot.expansion.help", "HEROES2X.AGG, the data file of the expansion, The Price of Loyalty. It adds the expansion's maps, campaigns and objects."),
    ("slot.maps", "Maps"),
    ("slot.maps.help", "Maps for the game's scenario list: the original game's .mp2 maps, the expansion's .mx2 maps and fheroes2's .fh2m maps."),
    ("slot.savedata", "Saved games"),
    ("slot.savedata.help", "The game's own saved games (.sav), as Export Save Data writes them. The game can load them from its Load Game screen."),
]:
    text(key, english)

FIRMWARE = [
    {"id": "HEROES2.AGG", "display": text("firmware.heroes2_agg", "Heroes of Might and Magic II data file"),
     "description": text("firmware.heroes2_agg.about",
                         "HEROES2.AGG, the data file of the original game (in its DATA folder), or of its free "
                         "demonstration version. The game's pictures, sounds and texts are in it; the core has none "
                         "of its own."),
     "name": "HEROES2.AGG", "nameHints": ["heroes2.agg"]},
]


def write_json(path, obj):
    with open(path, "w", encoding="utf-8") as f:
        json.dump(obj, f, indent=2, ensure_ascii=False)
        f.write("\n")


def main():
    names = [c[0] for c in CONTROLS]
    if len(set(names)) != len(names):
        sys.exit("a control is listed twice")
    config = {
        "coreName": "fheroes2",
        "systemId": "HoMM2",
        "systemNames": {"HoMM2": "Heroes of Might and Magic II"},
        "_system_note": "fheroes2, the open source engine for Heroes of Might and Magic II: the game is the original's, whose data file the project brings as firmware.",
        "kind": "game",
        "author": "The fheroes2 Team (ihhub/fheroes2); Heroes of Might and Magic II by New World Computing; chimera core by Sergio Martin",
        "url": "https://github.com/ihhub/fheroes2",
        "runsOn": ["windows-x86_64", "linux-x86_64", "macos-x86_64"],
        "deterministic": True,
        "memoryLayoutMiB": [512, 1024, 16, 16, 1024],
        "_memoryLayoutMiB_note": "sbrk, sealed, invisible, plain, mmap. The game's own memory (the pictures it has unpacked from the data file, its map, its heroes and armies) on the heap; the data file itself is read where Chimera mounted it; the game's stack (8 MiB) and SDL's and C++'s larger allocations are mmap'd.",
        "video": {
            "_comment": "What the game draws through SDL's software renderer into its window: the game's picture at the Game resolution setting (640x480 by default), its pointer included. Capacity here is the largest allowed.",
            "width": 1920,
            "height": 1200,
            "virtualWidth": 640,
            "virtualHeight": 480,
            "getBgra": "GetVideoBgra",
            "vsyncNumerator": 60,
            "vsyncDenominator": 1,
        },
        "audio": {
            "_comment": "The core's own mixer (the game's sound effects; its music is off), run for exactly one sixtieth of a second each step: 735 stereo samples at 44100 Hz.",
            "rate": 44100,
            "samplesPerFrame": 735,
            "channels": 2,
            "get": "GetAudio",
        },
        "lag": {"inputWasRead": "InputWasRead"},
        "settings": SETTINGS,
        "firmware": FIRMWARE,
        "input": {
            "name": "Heroes II",
            "_comment": "A PC's keyboard and mouse, as the game uses them. The mouse's place is two absolute axes, 0 to 65535 across and down the picture; the pointer moves when they change. The wheel's two controls each turn it one step when pressed.",
            "buttons": names,
            "mnemonics": {c[0]: c[5] for c in CONTROLS},
            "headers": {c[0]: c[6] for c in CONTROLS},
            "axes": AXES,
        },
    }
    write_json(os.path.join(HERE, "waterbox.config"), config)

    write_json(os.path.join(HERE, "default_keybinds.json"), {
        "_comment": ["The keyboard binds to the host's same key, and the mouse to the host's mouse: its place in",
                     "the window to the two position axes, its buttons to the buttons. The wheel ships unbound."],
        "AllTrollers": {"Heroes II": {c[0]: c[7] or "" for c in CONTROLS}},
        "AllTrollersAutoFire": {"Heroes II": {}},
        "AllTrollersAnalog": {"Heroes II": {a["name"]: {"Value": AXIS_BINDS[a["name"]], "Mult": 1.0, "Deadzone": 0.0}
                                           for a in AXES}},
    })

    with open(os.path.join(HERE, "input-keys.h"), "w") as f:
        f.write("/* input-keys.h - written by gen-config.py: what each control of waterbox.config\n"
                " * sends to SDL, in waterbox.config's order. */\n"
                "#ifndef H2_INPUT_KEYS_H\n#define H2_INPUT_KEYS_H\n\n#include <SDL.h>\n\n"
                "enum { H2_CTRL_MOUSE, H2_CTRL_WHEEL, H2_CTRL_KEY };\n"
                "struct h2_control { int kind; int code; int sym; int scancode; };\n\n"
                "static const struct h2_control k_controls[H2_BTN_COUNT] = {\n")
        for c in CONTROLS:
            f.write("\t{ %s, %s, %s, %s }, /* %s */\n" % (c[1], c[2], c[3], c[4], c[0]))
        f.write("};\n\n#endif\n")

    with open(os.path.join(HERE, "input-names.h"), "w") as f:
        f.write("/* input-names.h - written by gen-config.py: the controls in waterbox.config's\n"
                " * order, for the test harness. A movie line names what is held by these\n"
                " * tokens (the config's names without spaces), and the mouse's place as\n"
                " * X=<0..65535> and Y=<0..65535>. */\n"
                "#ifndef H2_INPUT_NAMES_H\n#define H2_INPUT_NAMES_H\n\n"
                "#define H2_BTN_COUNT %d\n#define H2_AXIS_COUNT %d\n"
                "static const char *const gate_button_tokens[H2_BTN_COUNT] = {\n" % (len(CONTROLS), len(AXES)))
        for c in CONTROLS:
            f.write('\t"%s",\n' % c[0].replace(" ", ""))
        f.write("};\n\n#endif\n")

    en = os.path.join(HERE, "languages", "en.json")
    table = json.load(open(en, encoding="utf-8")) if os.path.exists(en) else {"texts": {}}
    table["texts"].update(TEXTS)
    table["texts"] = dict(sorted(table["texts"].items()))
    os.makedirs(os.path.dirname(en), exist_ok=True)
    with open(en, "w", encoding="utf-8") as f:
        json.dump(table, f, indent="\t", ensure_ascii=False)
        f.write("\n")


if __name__ == "__main__":
    main()
