#!/usr/bin/env python3
"""
Losses to flak, made from Bremen's B-17 raid (combatfx; Brian, 11 December 2026: "i never saw flak shoot down a plane or
do any damage"), for "Flak that hits" (AirShow::Show::SetFlakHits, the Battle rules card's flyFlakHits).

The three recordings carry next to no flak losses over land: the rules give flak a small share of a raid's losses
(src/battle/air/sim.ts: owed only by bombers inside SKY.flakR before their bombs are gone, and with SKY.flak.hold the
share falls to the defending fighters while they go in on a box; ten fights of 300 bombers over Alsace: 32 of 637 losses
to flak, 40 of 565 hits survived), Bremen's none, Oahu's and Midway's under the ships' guns. So every second bomber lost
here is given to flak ("by": "flak"), its way down and look as the rules had them. Everything here is the test's own: it
checks what the show draws for a loss to flak, not how many the rules give it.

  python3 flak_kills_recording.py <recording.json> <out.json>
"""
import json
import sys


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    with open(sys.argv[1]) as f:
        rec = json.load(f)
    lost = given = 0
    for view in rec["views"]:
        for e in view.get("events", []):
            extra = e.get("extra", {})
            if e.get("what") != "air:lost" or extra.get("air") != "bmr":
                continue
            lost += 1
            if lost % 2 == 0:
                extra["by"] = "flak"
                extra.pop("gunBox", None)
                extra.pop("gunSeat", None)
                given += 1
    rec["key"] = rec.get("key", "raid") + "-flak"
    with open(sys.argv[2], "w") as f:
        json.dump(rec, f)
    print(f"{given} of {lost} bombers lost given to flak")
    return 0


if __name__ == "__main__":
    sys.exit(main())
