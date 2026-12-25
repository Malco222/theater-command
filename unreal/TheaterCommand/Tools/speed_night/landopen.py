#!/usr/bin/env python3
"""landopen.py: what a man waits for, and what he sees stand still, as a land battle he fights opens. IT ONLY READS.

  python3 -I landopen.py <folder> name[=what was set] [name[=...] ...]      (<folder>/<name>.log or .log.gz, flown with -TheaterSpeedLog)

Why: in the night of 24 December 2026 the Mac opened 26 land battles. From the click the campaign's map stood still 3.1
to 7.7 s while the field was laid; the field was shown for a third of a second; then the picture stood still again three
to seven times, 0.8 to 2.2 s in all, as the men and vehicles came and the Mac drew them for the first time. Two switches
go at it, both 0 as they come: tc.Speed.StraightCloth makes the men's meshes over all the cores (shorter), and
tc.Speed.BattleCard stands a title card before it all until the picture runs (hidden, not shorter).

One line a flight: the seconds from the click to the field; the first piece of news and the dressed men's share of it, ms;
the stops of 100 ms and more in the ten seconds after the field, how many, their seconds, and how long after the field the
last one ended (a stop that comes after two seconds without one is a later one, no longer the opening's, and named so);
the seconds from the click until the picture ran; and, where a card stood, how long and what stops came
after it had lifted. Under it, where the game says so, how the men's meshes were made. Stops the step player's own looks
make are left out. Two flights as built, first and last, say how much of a difference is chance.
"""
import gzip
import os
import re
import sys
from datetime import datetime

STAMP = re.compile(r"^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d{3})\]")
LONG = re.compile(r"Speed: a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+), graphics chip [\d.]+ ms\)( \[beside)?")
PIECE = re.compile(r"Land battle \(live\): a slow piece.*?, (\d+) ms at 0\.0 s .*?: read \d+, play \d+, men \d+, crowd (\d+), tanks \d+, mapped and bodies made (\d+)")
CARD = re.compile(r"the opening's title card stood ([\d.]+) s, ([\d.]+) s of it over the laid field: (\d+) frames, the slowest (\d+) ms \((.+)\)")
CLOTH = re.compile(r"the dressed men's (\d+) meshes \((\d+) points, \d+ triangles\) took (\d+) ms laid into the engine's description and (\d+) in the engine's build; the parts' components (\d+)")
AHEAD = re.compile(r"Land battle: (\d+) of those (\d+) meshes were worked out and filled over the cores first")
STOP, WINDOW, APART = 100.0, 10.0, 2.0


def clock(line):
    m = STAMP.match(line)
    return datetime.strptime(m.group(1), "%Y.%m.%d-%H.%M.%S:%f").timestamp() if m else None


def read(path):
    """The first land battle of a log: its times and what the game said of it; None where there is none."""
    got = {"click": None, "field": None, "stops": [], "piece": None, "card": None, "lifted": None, "cloth": None, "ahead": None}
    with (gzip.open if path.endswith(".gz") else open)(path, "rt", encoding="utf-8", errors="replace") as f:
        for line in f:
            now = clock(line)
            if now is None:
                continue
            if got["field"] is not None and now - got["field"] > WINDOW:
                break
            if "the rules are opening it" in line:
                got["click"] = got["click"] or now
            elif got["click"] and got["field"] is None and "Land battle: " in line and " opened: the ground built in " in line:
                got["field"] = now
            if got["field"] is None:
                continue
            m = LONG.search(line)
            if m:
                # (the frame that laid the field is told after the field's own line: its game time is the seconds before it)
                ms = max(float(m.group(1)), float(m.group(2)), float(m.group(3)))
                if not m.group(4) and ms >= STOP and now - ms / 1000.0 > got["field"] - 0.25:
                    got["stops"].append((now, ms))
                continue
            for key, what in (("piece", PIECE), ("cloth", CLOTH), ("ahead", AHEAD), ("card", CARD)):
                m = what.search(line)
                if m and got[key] is None:
                    got[key] = m.groups()
                    if key == "card":
                        got["lifted"] = now
    return got if got["field"] is not None else None


def main():
    if len(sys.argv) < 3:
        sys.stderr.write(__doc__)
        return 2
    print("%-28s %14s %13s %9s  %-34s %14s" % ("", "click to field", "first piece", "the men", "stops after the field", "until it runs"))
    for word in sys.argv[2:]:
        name, _, what = word.partition("=")
        path = next((p for p in (os.path.join(sys.argv[1], name + end) for end in (".log", ".log.gz")) if os.path.exists(p)), None)
        got = read(path) if path else None
        if not got:
            print("%-28s no land battle opened in this log" % (what or name) if path else "%-28s NOT FLOWN" % (what or name))
            continue
        wait = got["field"] - got["click"]
        opening, end = [], got["field"]
        for at, ms in got["stops"]:
            if at - ms / 1000.0 - end < APART:
                opening.append(ms)
                end = at
        last, more = end - got["field"], len(got["stops"]) - len(opening)
        stops = "%d, %.1f s, the last over at %.1f" % (len(opening), sum(opening) / 1000.0, last) if opening else "none"
        stops += " (+%d)" % more if more else ""
        print("%-28s %12.1f s %13s %9s  %-34s %12.1f s" % (what or name, wait, got["piece"][0] + " ms" if got["piece"] else "under 50 ms", got["piece"][1] + " ms" if got["piece"] else "", stops, wait + last))
        if got["cloth"]:
            meshes, points, first, second, parts = got["cloth"]
            if got["ahead"]:
                print("    %s of the men's %s meshes worked out over the cores in %s ms and finished in %s; their components %s ms" % (got["ahead"][0], meshes, first, second, parts))
            else:
                print("    the men's %s meshes one after another: %s ms laid out, %s ms in the engine's build; their components %s ms" % (meshes, first, second, parts))
        if got["card"]:
            stood, over, frames, slowest, why = got["card"]
            later = [ms for at, ms in got["stops"] if at - ms / 1000.0 > got["lifted"]]
            print("    behind the title card for %s s, %s s of it over the laid field (%s frames, the slowest %s ms; %s); stops after it lifted: %s" % (
                stood, over, frames, slowest, why, ", ".join("%.0f ms" % ms for ms in later) or "none"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
