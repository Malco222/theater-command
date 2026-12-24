#!/usr/bin/env python3
"""A stand-in fleet action to look at a navy's own ships in when no recorded action has them: the recorded action "Two
battle lines" (Content/Data/SeaBattles/two-lines.json) under other flags. The first side has three battleships, four
cruisers and eight destroyers. Only for pictures: no such battle was fought by the rules.

    python3 Tools/sea_show/stand-ins/navy_line.py <out.json> SOV          the Soviet navy against the Germans
    python3 Tools/sea_show/stand-ins/navy_line.py <out.json> FRA ITA      the French navy against the Italian

then  -TheaterSeaBattle=<out.json>, a full path.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FROM = os.path.join(HERE, "..", "..", "..", "Content", "Data", "SeaBattles", "two-lines.json")
WORDS = {"UK": "British", "GER": "German", "SOV": "Soviet", "FRA": "French", "ITA": "Italian", "USA": "American", "JAP": "Japanese"}


def main(out, first, second="GER"):
    with open(FROM) as f:
        action = json.load(f)
    flags = {"UK": first, "GER": second}
    action["what"] = "STAND-IN for pictures: two-lines.json under other flags, %s against %s (navy_line.py)." % (first, second)
    action["key"] = "%s-line" % WORDS[first].lower()
    action["field"]["title"] = "The %s battle line" % WORDS[first]
    action["field"]["att"].update(nat=first, adj=WORDS[first])
    action["field"]["def"].update(nat=second, adj=WORDS[second])
    for view in action["views"]:
        for unit in view["units"]:
            if unit.get("nat") in flags:
                unit["nat"] = flags[unit["nat"]]
    # (what is said of them too, both in one pass, so that no word is changed twice)
    text = json.dumps(action, separators=(",", ":"))
    parts = [p.replace("German", WORDS[second]) for p in text.split("British")]
    with open(out, "w") as f:
        f.write(WORDS[first].join(parts))


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4) or any(n not in WORDS for n in sys.argv[2:]):
        sys.exit(__doc__)
    main(*sys.argv[1:])
