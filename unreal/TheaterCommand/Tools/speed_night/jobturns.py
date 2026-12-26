#!/usr/bin/env python3
"""What a setting saves of the processor's named jobs, read from one flight whose settings take turns.

The game's timing turns ("Whole look timing: window N, <setting>: ...") say frames, game, draw and chip ms by
setting, but not what a single job costs. Its speed log does ("Speed: 5.0 s ..." and "Speed: ms a frame ..."), five
seconds at a time. This sets the two together: a speed report counts for a setting when its five seconds lie wholly
inside one of that setting's windows, so the windows must be longer than the reports (-TheaterLookTimeSettle=2.5
-TheaterLookTimeMeasure=7.5: ten seconds each).

Each report of a setting is set against the reports of "base" nearest before and after it, since smoke and heat change
as a battle goes on. Printed for each setting: how many reports, the jobs' ms under it and under base beside it, and
what is saved, with the middle of the report-by-report savings, which one odd window cannot carry, and the pictures a
second beside it.

A warm Mac's chip has slow spells of its own, half a second to a second in which every picture takes it 30 to 90 ms with
no more to draw than before, in rows some 4.3 s apart. They fall on whatever setting has its turn, so they are counted
by setting as well, and a table's pictures a second can be told from luck.

Usage: jobturns.py <log> [--with=<job>] [--over=<job>:<ms>] [<job> ...]     (default: the effects kit's jobs)
       --with=SeaTick: only the reports in which that job ran (a sea battle's own, not the launch's before it)
       --over=EffectsKitOnWorker:4: after the whole flight, the same once more for its thick part alone: the reports
       beside which that job took so many ms or more under base
"""
import re
import statistics
import sys

JOBS = ["EffectsKitOnWorker", "EffectsWait", "EffectsSend"]
STAMP = re.compile(r"\[\d{4}\.\d\d\.\d\d-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]")
REPORT = re.compile(r"Speed: ([\d.]+) s, ([\d.]+) frames a second .*?game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms")
SHARES = re.compile(r"Speed: ms a frame \(jobs inside others are counted in both\): (.*)")
JOB = re.compile(r"(\w+) ([\d.]+) \(worst")
BEGUN = re.compile(r"Whole look timing: begun.*?each settled ([\d.]+) s and timed ([\d.]+) s")
WINDOW = re.compile(r"Whole look timing: window \d+, ([^:]+): ")
LONG = re.compile(r"Speed: a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+), graphics chip ([\d.]+) ms\)")
SPELL = 5  # (long pictures in a row, by the chip alone, that make a slow spell)


def clock(line):
    m = STAMP.match(line)
    return None if not m else int(m.group(1)) * 3600 + int(m.group(2)) * 60 + int(m.group(3)) + int(m.group(4)) / 1000.0


def read(path):
    """The windows (from, to, setting) and the speed reports (from, to, numbers) of a log, seconds since its first stamp."""
    windows, reports, row, long, last, first, day = [], [], None, None, None, None, 0.0
    with open(path, errors="replace") as log:
        for line in log:
            at = clock(line)
            if at is None:
                continue
            if first is None:
                first = at
            at += day
            if at < first - 1.0:  # (midnight went by)
                day += 86400.0
                at += 86400.0
            m = BEGUN.search(line)
            if m:
                long, last = float(m.group(1)) + float(m.group(2)), at
                continue
            m = WINDOW.search(line)
            if m and long is not None:
                # (a view held for stills lies between two windows: a window never began before its own length ago)
                windows.append((max(last, at - long - 0.5), at, m.group(1)))
                last = at
                continue
            m = REPORT.search(line)
            if m:
                row = {"game": float(m.group(3)), "draw": float(m.group(4)), "chip": float(m.group(5)), "fps": float(m.group(2))}
                reports.append((at - float(m.group(1)), at, row))
                continue
            m = SHARES.search(line)
            if m and row is not None:
                for name, value in JOB.findall(m.group(1)):
                    row[name] = float(value)
    return windows, reports


def spells(path):
    """When each slow spell of the chip began, seconds since the log's first stamp, as read() counts them."""
    begun, first, day, last, run = [], None, 0.0, None, 0
    with open(path, errors="replace") as log:
        for line in log:
            at = clock(line)
            if at is None:
                continue
            if first is None:
                first = at
            at += day
            if at < first - 1.0:
                day += 86400.0
                at += 86400.0
            m = LONG.search(line)
            if not m or int(m.group(1)) >= 90 or float(m.group(4)) < max(28.0, float(m.group(2))):
                continue
            if last is None or at - last > 0.35:
                start, run = at, 0
            last = at
            run += 1
            if run == SPELL:
                begun.append(start)
    return begun


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    needed = [a.split("=", 1)[1] for a in argv[2:] if a.startswith("--with=")]
    thick = [a.split("=", 1)[1].rsplit(":", 1) for a in argv[2:] if a.startswith("--over=")]
    jobs = [a for a in argv[2:] if not a.startswith("--")] or JOBS
    windows, reports = read(argv[1])
    reports = [r for r in reports if all(j in r[2] for j in needed)]
    if not windows:
        print("no timing windows in this log")
        return 1
    held = []  # (each report that lies inside one window, a tenth of a second allowed at either end)
    for start, end, row in reports:
        for a, b, name in windows:
            if start >= a - 0.1 and end <= b + 0.1:
                held.append((end, name, row))
                break
    base = [(at, row) for at, name, row in held if name == "base"]
    names = [n for n in dict.fromkeys(name for _, name, _ in held) if n != "base"]
    print("%d windows, %d speed reports, %d of them inside one window (%d of base)" % (len(windows), len(reports), len(held), len(base)))
    if not base or not names:
        print("nothing to set side by side: the windows must be longer than a speed report")
        return 1
    tell(jobs, held, base, names, None, 0.0)
    for job, least in thick:
        print("")
        print("the thick of it: the reports beside which %s took %s ms or more under base" % (job, least))
        tell(jobs, held, base, names, job, float(least))
    begun = spells(argv[1])
    told = []
    for name in ["base"] + names:
        turns = [(a, b) for a, b, setting in windows if setting == name]
        many = sum(1 for at in begun if any(a <= at < b for a, b in turns))
        told.append("%s %d in %.0f s" % (name, many, sum(b - a for a, b in turns)))
    print("")
    print("the chip's own slow spells begun in each setting's turns: %s" % ", ".join(told))
    return 0


def tell(jobs, held, base, names, over, least):
    """A table for each setting, its reports beside base's; over a job, only those beside which it took so many ms."""
    columns = jobs + ["game", "draw", "chip"]
    wide = max(len(c) for c in columns)
    for name in names:
        saved = {c: [] for c in columns}
        own = {c: [] for c in columns}
        beside = {c: [] for c in columns}
        count, shown = 0, [0.0, 0.0]
        for at, setting, row in held:
            if setting != name:
                continue
            before = [r for t, r in base if t < at][-1:]
            after = [r for t, r in base if t > at][:1]
            near = before + after
            if over and sum(r.get(over, 0.0) for r in near) / len(near) < least:
                continue
            count += 1
            shown[0] += sum(r["fps"] for r in near) / len(near)
            shown[1] += row["fps"]
            for c in columns:
                if not any(c in r for r in near + [row]):
                    continue  # (a job that never ran beside it: no smoke in the air yet)
                was = sum(r.get(c, 0.0) for r in near) / len(near)
                own[c].append(row.get(c, 0.0))
                beside[c].append(was)
                saved[c].append(was - row.get(c, 0.0))
        if not count:
            print("%s: no such report" % name)
            continue
        print("%s: %d reports, %.1f pictures a second beside base's %.1f" % (name, count, shown[1] / count, shown[0] / count))
        print("  %-*s %9s %9s %9s %9s" % (wide, "ms a frame", "base", name[:9], "saved", "middle"))
        for c in columns:
            if not saved[c]:
                print("  %-*s %9s" % (wide, c, "never ran"))
                continue
            n = len(saved[c])
            print("  %-*s %9.2f %9.2f %9.2f %9.2f" % (wide, c, sum(beside[c]) / n, sum(own[c]) / n, sum(saved[c]) / n, statistics.median(saved[c])))


if __name__ == "__main__":
    sys.exit(main(sys.argv))
