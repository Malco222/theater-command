#!/usr/bin/env python3
"""A stand-in fleet action with the Soviet navy in it, to look at her own battleship, cruiser and destroyer: the recorded
action "Two battle lines" (Content/Data/SeaBattles/two-lines.json) with the British side sailing under the Soviet flag.
Three battleships, four cruisers and eight destroyers of hers. Only for pictures: no such battle was fought by the rules.

    python3 Tools/sea_show/stand-ins/soviet_line.py <out.json>        then  -TheaterSeaBattle=<out.json>, a full path
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FROM = os.path.join(HERE, "..", "..", "..", "Content", "Data", "SeaBattles", "two-lines.json")


def main(out):
    with open(FROM) as f:
        action = json.load(f)
    action["what"] = "STAND-IN for pictures: two-lines.json with the Soviet navy in the Royal Navy's place (soviet_line.py)."
    action["key"] = "soviet-line"
    action["field"]["title"] = "The Soviet battle line"
    action["field"]["att"].update(nat="SOV", adj="Soviet")
    for view in action["views"]:
        for unit in view["units"]:
            if unit.get("nat") == "UK":
                unit["nat"] = "SOV"
    with open(out, "w") as f:
        f.write(json.dumps(action, separators=(",", ":")).replace("British", "Soviet"))    # (what is said of her too)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
