#!/usr/bin/env python3
"""The openings of the land battles in the Mac's game logs, frame by frame, for card_test.cpp to play the card's rule over:

    openings.py <logs folder> > openings.txt        (game logs, *.log or *.log.gz, flown with -TheaterSpeedLog)

A line a battle: its log's name, the seconds from the click to the field laid, the frame (counted from the first whole one
after the field was laid) in which the rules' first piece was taken, then its frames for ten seconds, "ms/game/draw" each;
"NxMS" for N quick frames of MS each. The log names only frames over 33 ms; the frames between two of them are counted by
the log's own frame number and share the time between them. A frame longer than 400 ms is given as 400, for so the game is
told it (Unreal's own limit on a frame's step), with what the game and the drawing thread took. The step player's own looks
(a test's, not the game's) are left out as long frames."""
import glob
import gzip
import os
import re
import sys
from datetime import datetime

STAMP = re.compile(r"^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d{3})\]\[\s*(\d+)\]")
LONG = re.compile(r"Speed: a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+), graphics chip [\d.]+ ms\)( \[beside)?")


def stamp(line):
    m = STAMP.match(line)
    return (datetime.strptime(m.group(1), "%Y.%m.%d-%H.%M.%S:%f").timestamp(), int(m.group(2))) if m else None


def main():
    names = sorted(glob.glob(os.path.join(sys.argv[1], "*.log")) + glob.glob(os.path.join(sys.argv[1], "*.log.gz")))
    for name in names:
        lines = (gzip.open if name.endswith(".gz") else open)(name, "rt", errors="replace").read().splitlines()
        click = laid = None
        for at, line in enumerate(lines):
            if "the rules are opening it" in line:
                click = stamp(line)
            if click and not laid and "handed to the rules (" in line and "gateways" in line:
                laid = at
        if not laid:
            continue
        began, first = stamp(lines[laid])
        out, frame, clock, piece = [], first, began, -1
        for line in lines[laid + 1:]:
            now = stamp(line)
            if not now:
                continue
            if now[0] - began > 10.0:
                break
            if piece < 0 and "men dressed in cloth:" in line:
                # (the frame's number goes round at 1000; the first frame after the field is number 0 here)
                piece = (now[1] - first) % 1000 - 1
            m = LONG.search(line)
            if not m or m.group(4):
                continue
            # (told in the frame after the long one: that long frame, and the quick ones since the last told)
            ms, game, draw = float(m.group(1)), float(m.group(2)), float(m.group(3))
            count = (now[1] - frame) % 1000
            real = max(ms, game if ms >= 400 else 0.0) / 1000.0
            if count > 1:
                each = max(4.0, min(33.0, (now[0] - clock - real) * 1000.0 / (count - 1)))
                out.append("%dx%.1f" % (count - 1, each))
            if count > 0:
                out.append("%.0f/%.0f/%.0f" % (ms, game, draw))
            frame, clock = now[1], now[0]
        out.append("200x16.7")
        # (the first of them is the long frame that laid the field itself)
        print(os.path.basename(name).split(".log")[0], "%.1f" % (began - click[0]), piece, " ".join(out[1:] if "/" in out[0] else out))


main()
