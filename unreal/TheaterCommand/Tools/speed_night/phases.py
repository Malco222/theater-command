#!/usr/bin/env python3
"""A land battle's run five seconds at a time, from the game's own speed log (no engine bill needed).

Each "Speed: 5.0 s" report of a log becomes one row: frames a second, the game thread's time and what of it
is the battle's own tick (LandTick) and what is outside it, the tick's larger jobs, the RHI thread, the draw
thread and the graphics chip. Read beside the views (viewbill.py) it says, second by second, whether the
processor or the chip is over a frame's 16.7 ms.

Usage: phases.py <log> [<job> ...]     (jobs default to the land battle's larger ones)
       phases.py <log> smoke           (the effects' end split: its wait for the kit's worker, its sending and what
                                        was asked of the kit meanwhile, and the worker's own time for the kit's Draw)
The first column is seconds since "Whole look timing: begun" (the field laid) where the log has that line,
else since the first report. Jobs inside others are counted in both, as in the log.
"""
import re
import sys

JOBS = ["LandPumpLive", "LandMen", "LandEffectsEnd", "LandArmour", "LandDrawArmour", "LandDrawMen", "LandPlaceMovers", "Slate"]
SMOKE = ["LandEffectsEnd", "EffectsWait", "EffectsSend", "EffectsAsked", "EffectsKitOnWorker", "LandDrawMen", "LandDrawArmour"]
STAMP = re.compile(r"\[\d{4}\.\d\d\.\d\d-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]")
REPORT = re.compile(r"Speed: [\d.]+ s, ([\d.]+) frames a second .*?game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms")
RHI = re.compile(r"Speed: RHI thread ([\d.]+) ms")
SHARES = re.compile(r"Speed: ms a frame \(jobs inside others are counted in both\): (.*)")
JOB = re.compile(r"(\w+) ([\d.]+) \(worst")


def clock(line):
    m = STAMP.match(line)
    return None if not m else int(m.group(1)) * 3600 + int(m.group(2)) * 60 + int(m.group(3)) + int(m.group(4)) / 1000.0


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    jobs = SMOKE if argv[2:] == ["smoke"] else argv[2:] or JOBS
    wide = max(7, max(len(j.replace("Land", "")) for j in jobs))
    rows, row, begun = [], None, None
    with open(argv[1], errors="replace") as log:
        for line in log:
            if begun is None and "Whole look timing: begun" in line:
                begun = clock(line)
            m = REPORT.search(line)
            if m:
                row = {"at": clock(line), "fps": float(m.group(1)), "game": float(m.group(2)), "draw": float(m.group(3)), "chip": float(m.group(4))}
                rows.append(row)
                continue
            if row is None:
                continue
            m = RHI.search(line)
            if m:
                row["rhi"] = float(m.group(1))
            m = SHARES.search(line)
            if m:
                for name, value in JOB.findall(m.group(1)):
                    row[name] = float(value)
    if not rows:
        print("no \"Speed:\" reports in this log")
        return 1
    zero = begun if begun is not None else rows[0]["at"] or 0.0
    print("seconds since %s; ms a frame" % ("the field was laid" if begun is not None else "the first report"))
    print("%6s %6s %6s %6s %7s " % ("s", "fps", "game", "tick", "outside") + " ".join("%*s" % (wide, j.replace("Land", "")) for j in jobs) + " %6s %6s %6s" % ("RHI", "draw", "chip"))
    for r in rows:
        tick = r.get("LandTick", 0.0)
        at = (r["at"] - zero) if r["at"] is not None else 0.0
        print("%6.0f %6.1f %6.1f %6.1f %7.1f " % (at, r["fps"], r["game"], tick, r["game"] - tick) + " ".join("%*.2f" % (wide, r.get(j, 0.0)) for j in jobs)
              + " %6.1f %6.1f %6.1f" % (r.get("rhi", 0.0), r["draw"], r["chip"]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
