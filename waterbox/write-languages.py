#!/usr/bin/env python3
"""Writes languages/<code>.json for every language but English, from i18n/texts.py.

English (languages/en.json) is written by gen-config.py. This script keeps each
other language's table to the same keys, in the same order, and fails if a key
has no text. A setting's description is its own sentence and then the one
sentence that says it is part of the machine.

usage: write-languages.py
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "i18n"))
from texts import REUSED, TRANSLATIONS  # noqa: E402

# the keys the translations list, in order
ORDER = [
    "error.data_file_is_missing",
    "error.data_file_is_not_the_game_s_data",
    "error.the_game_did_not_draw_its_first_picture",
    "error.the_game_did_not_start_its_data_file_may_not_be_the_game_s",
    "firmware.heroes2_agg",
    "firmware.heroes2_agg.about",
    "property.clock_ns.about",
    "property.current_player.about",
    "property.date_day.about",
    "property.date_month.about",
    "property.date_total_days.about",
    "property.date_week.about",
    "property.frame_count.about",
    "property.map_loaded.about",
    "property.random_next.about",
    "property.resource.about",
    "setting.aispeed", "setting.aispeed.about",
    "setting.battlespeed", "setting.battlespeed.about",
    "setting.heroesspeed", "setting.heroesspeed.about",
    "setting.randomseed", "setting.randomseed.about",
    "setting.resolution", "setting.resolution.about",
    "setting.starttime.about",
    "slot.expansion", "slot.expansion.help",
    "slot.maps", "slot.maps.help",
    "slot.savedata", "slot.savedata.help",
]
# the descriptions that end with the machine sentence
WITH_MACHINE = {k for k in ORDER if k.startswith("setting.") and k.endswith(".about")}


def main():
    en = json.load(open(os.path.join(HERE, "languages", "en.json"), encoding="utf-8"))["texts"]
    want = set(en)
    got = set(ORDER) | {"setting.starttime", "error.no_memory_for_the_game_s_stack", "error.save_data_file_could_not_be_read"}
    if want != got:
        sys.exit("keys without a translation: %s; translated but not in en.json: %s" % (sorted(want - got), sorted(got - want)))
    for lang, lines in sorted(TRANSLATIONS.items()):
        if len(lines) != len(ORDER):
            sys.exit("%s has %d texts, %d are needed" % (lang, len(lines), len(ORDER)))
        r = REUSED[lang]
        texts = {}
        for key, line in zip(ORDER, lines):
            texts[key] = line + " " + r["machine"] if key in WITH_MACHINE else line
        texts["setting.starttime"] = r["starttime"]
        texts["error.no_memory_for_the_game_s_stack"] = r["nomem"]
        texts["error.save_data_file_could_not_be_read"] = r["save"]
        # every %1 the English has, the translation has
        for key, english in en.items():
            for arg in ("%1",):
                if (arg in english) != (arg in texts[key]):
                    sys.exit("%s %s: the argument %s" % (lang, key, arg))
        with open(os.path.join(HERE, "languages", lang + ".json"), "w", encoding="utf-8") as f:
            json.dump({"texts": dict(sorted(texts.items()))}, f, indent="\t", ensure_ascii=False)
            f.write("\n")


if __name__ == "__main__":
    main()
