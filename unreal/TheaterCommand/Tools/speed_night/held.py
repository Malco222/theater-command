#!/usr/bin/env python3
"""A held view beside the same view moving, from a log of the in-battle timing with holds (-TheaterLookTimeHold).

For each hold and each setting: the windows of that setting timed with the battle moving, in the seconds just before
the hold and just after it is let go (the battle stands still meanwhile, so both sides are the same moment of the
fight), and the two readings of the standing picture ("held still", "held still again"). Frames a second, the
graphics chip's ms, and, in a game that says so, the RHI thread's ms and the draw calls a frame. The last columns
are what standing still saves of the chip's and the RHI thread's time: what moves and is sent anew each frame.
Where the draw calls are alike moving and held, the picture's own parts are not the difference.

Usage: held.py <log> [--near=<seconds on each side of the hold, default 10>]
A wider --near gives each setting more windows and risks another view or pace among them (at Vinnitsa the film's
close shots end 90 s after the field is laid). A paused Mac's processor idles, which may itself speed the chip a
little: read the baseline's row first.
"""
import re
import sys

STAMP = re.compile(r"\[\d{4}\.\d\d\.\d\d-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]")
WINDOW = re.compile(r"Whole look timing: window (\d+), (.+?): ([\d.]+) frames a second \(game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms\), (\d+) frames timed")
SENT = re.compile(r"Whole look timing: sent in window (\d+), (.+?): RHI thread ([\d.]+) ms a frame, ([\d.]+) draw calls")
HOLD = re.compile(r"Whole look timing: view (\d+) held, ([\d.]+) s after the field was laid")
GONE = re.compile(r"Whole look timing: view (\d+) let go")
READ = re.compile(r"Whole look timing: view (\d+), (.+?), (held still again|held still): ([\d.]+) frames a second \(game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms\), (\d+) frames timed(?:; RHI thread ([\d.]+) ms, ([\d.]+) draw calls)?")


def clock(line):
    m = STAMP.match(line)
    return None if not m else int(m.group(1)) * 3600 + int(m.group(2)) * 60 + int(m.group(3)) + int(m.group(4)) / 1000.0


def mean(values):
    values = [v for v in values if v is not None]
    return sum(values) / len(values) if values else None


def cell(value, form):
    return (form % value) if value is not None else "-".rjust(len(form % 0.0))


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    near = 10.0
    for arg in argv[2:]:
        if arg.startswith("--near="):
            near = float(arg.split("=", 1)[1])
    windows, holds, last, day = {}, [], None, 0.0
    with open(argv[1], errors="replace") as log:
        for line in log:
            at = clock(line)
            if at is not None:
                # (a night's log may pass midnight: the clock only ever runs on)
                if last is not None and at + day < last - 43200.0:
                    day += 86400.0
                at += day
                last = at
            m = WINDOW.search(line)
            if m and int(m.group(7)) > 0:
                windows[int(m.group(1))] = {"at": at, "set": m.group(2), "fps": float(m.group(3)), "game": float(m.group(4)), "chip": float(m.group(6)), "rhi": None, "calls": None}
                continue
            m = SENT.search(line)
            if m and int(m.group(1)) in windows:
                windows[int(m.group(1))].update(rhi=float(m.group(3)), calls=float(m.group(4)))
                continue
            m = HOLD.search(line)
            if m:
                holds.append({"view": int(m.group(1)), "at": at, "gone": None, "field": float(m.group(2)), "reads": {}, "order": []})
                continue
            m = GONE.search(line)
            if m and holds and holds[-1]["view"] == int(m.group(1)):
                holds[-1]["gone"] = at
                continue
            m = READ.search(line)
            if m and holds and holds[-1]["view"] == int(m.group(1)):
                name = m.group(2)
                if name not in holds[-1]["reads"]:
                    holds[-1]["reads"][name] = {}
                    holds[-1]["order"].append(name)
                holds[-1]["reads"][name][m.group(3)] = {"fps": float(m.group(4)), "game": float(m.group(5)), "chip": float(m.group(7)),
                                                         "rhi": float(m.group(9)) if m.group(9) else None, "calls": float(m.group(10)) if m.group(10) else None}
    if not holds:
        print("no held view in this log (a line \"Whole look timing: view N held\")")
        return 1
    for hold in holds:
        print("view %d, held %.0f s after the field was laid; moving: the windows timed in the %.0f s before it and the %.0f s after it was let go%s"
              % (hold["view"], hold["field"], near, near, "" if hold["gone"] is not None else " (never let go in this log: before it only)"))
        print("  %-12s | %2s %5s %5s %5s %6s | %5s %5s %5s %6s | %5s %5s %5s %6s | %6s %6s" % ("setting", "n", "fps", "chip", "RHI", "calls", "fps", "chip", "RHI", "calls", "fps", "chip", "RHI", "calls", "chip", "RHI"))
        print("  %-12s | %-27s | %-25s | %-25s | %-13s" % ("", "moving", "held still", "held still again", "saved held"))
        if not hold["reads"]:
            print("  no held reading in this log: the game is older than the held timing")
        for name in hold["order"]:
            # (a window's line is written as it ends: one that ends up to "near" before the hold, or up to "near" and one
            # window's own length after the battle goes on, was timed within that reach)
            beside = [w for w in windows.values() if w["set"] == name and w["at"] is not None and hold["at"] is not None
                      and (0.0 <= hold["at"] - w["at"] <= near or (hold["gone"] is not None and 0.0 < w["at"] - hold["gone"] <= near + 3.0))]
            moving = {key: mean([w[key] for w in beside]) for key in ("fps", "chip", "rhi", "calls")}
            first = hold["reads"][name].get("held still", {})
            again = hold["reads"][name].get("held still again", {})
            still_chip = mean([first.get("chip"), again.get("chip")])
            still_rhi = mean([first.get("rhi"), again.get("rhi")])
            row = "  %-12s | %2d %s %s %s %s" % (name[:12], len(beside), cell(moving["fps"], "%5.1f"), cell(moving["chip"], "%5.1f"), cell(moving["rhi"], "%5.2f"), cell(moving["calls"], "%6.0f"))
            for reading in (first, again):
                row += " | %s %s %s %s" % (cell(reading.get("fps"), "%5.1f"), cell(reading.get("chip"), "%5.1f"), cell(reading.get("rhi"), "%5.2f"), cell(reading.get("calls"), "%6.0f"))
            saved_chip = moving["chip"] - still_chip if moving["chip"] is not None and still_chip is not None else None
            saved_rhi = moving["rhi"] - still_rhi if moving["rhi"] is not None and still_rhi is not None else None
            print(row + " | %s %s" % (cell(saved_chip, "%6.1f"), cell(saved_rhi, "%6.2f")))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
