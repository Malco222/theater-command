#!/usr/bin/env python3
"""flights.py: whether two timed flights may be set side by side, read from the game's own speed log.

    python3 -I flights.py FLIGHT.log [FLIGHT.log ...]        (a .log.gz is read as it is)

One line a flight: its five-second windows, the frames a second in the middle and in its slowest tenth, the three
threads' ms a frame, the frames over 33 ms, and THE MAC'S HEAT THROUGH THE WHOLE FLIGHT, window by window (the speed
log's line "Speed: the machine: heat <word> (N of 4)"). With two flights or more it says which of them ran at another
heat than the first, and under the first two it sets the game thread's jobs whose ms a frame differ most.

Why (speed thread, 25 December 2026). In the night of 24 to 25 December the Bremen raid ran 59.4 frames a second in the
middle in one flight and 57.0 in another that carried a newer look, slowest tenth 57.4 against 48.2. Both began at heat
0. The first rose to heat 1 after 265 s and no further; the second was at heat 1 after 50 s and at heat 2 in half of its
windows. Window by window, at heat 0 and 1 the night's Bremen flights held 59.2 to 59.6 in the middle (the late one
57.9 at heat 1); at heat 2 the two that reached it ran 58.0 and 55.6, and the effects kit's worker, for which the game
thread waits each frame, took 3.9 and 5.6 ms a frame against 1.5 to 2.6. The effects' mesh was the same size in all. So
a look's price needs both flights at the same heat ALL THE WAY THROUGH, and the heat at a flight's start says little.

It only reads. Nothing here is a verdict on a look: it says when a pair of flights cannot give one.
"""
import collections
import gzip
import re
import sys

WINDOW = re.compile(r"Speed: ([\d.]+) s, ([\d.]+) frames a second \(worst frame ([\d.]+) ms; (\d+) of (\d+) over 33 ms"
                    r".*?game ([\d.]+) ms, draw ([\d.]+) ms, graphics[^\d]*([\d.]+)")
JOBS = re.compile(r"Speed: ms a frame \([^)]*\): (.*)")
JOB = re.compile(r"([A-Za-z0-9_]+) ([\d.]+) \(worst [\d.]+\)")
HEAT = re.compile(r"Speed: the machine: heat [^(]*\((\d) of 4\)")


def read(path):
    """A flight's windows: frames a second, the threads' ms, the long frames, the heat of each, the jobs' ms a frame."""
    opened = gzip.open(path, "rt", encoding="utf-8", errors="replace") if path.endswith(".gz") else open(path, encoding="utf-8", errors="replace")
    flight = {"name": path.split("/")[-1].split("__")[-1].replace(".log.gz", "").replace(".log", ""), "fps": [], "seconds": [], "game": [],
              "draw": [], "chip": [], "slow": 0, "frames": 0, "heat": [], "jobs": collections.defaultdict(float), "first": "", "last": ""}
    with opened as lines:
        for line in lines:
            if "Speed: " not in line:
                continue
            found = WINDOW.search(line)
            if found:
                flight["first"] = flight["first"] or line[12:20]
                flight["last"] = line[12:20]
                flight["seconds"].append(float(found.group(1)))
                flight["fps"].append(float(found.group(2)))
                flight["slow"] += int(found.group(4))
                flight["frames"] += int(found.group(5))
                flight["game"].append(float(found.group(6)))
                flight["draw"].append(float(found.group(7)))
                flight["chip"].append(float(found.group(8)))
                continue
            found = JOBS.search(line)
            if found:
                for name, ms in JOB.findall(found.group(1)):
                    flight["jobs"][name] += float(ms)
                continue
            found = HEAT.search(line)
            if found:
                flight["heat"].append(int(found.group(1)))
    return flight


def course(flight):
    """The heat through a flight in words: 'heat 0 throughout', or each stretch with its seconds."""
    heat = flight["heat"]
    if not heat:
        return "no word of the Mac's heat in this log"
    each = sum(flight["seconds"]) / len(flight["seconds"]) if flight["seconds"] else 5.0
    runs = []
    for one in heat:
        if runs and runs[-1][0] == one:
            runs[-1][1] += 1
        else:
            runs.append([one, 1])
    if len(runs) == 1:
        return "heat %d throughout" % runs[0][0]
    return "heat " + ", then ".join("%d for %.0f s" % (level, count * each) for level, count in runs[:6]) + (" and on" if len(runs) > 6 else "")


def share(flight, level):
    """The share of a flight's windows at this heat or above."""
    return sum(1 for one in flight["heat"] if one >= level) / len(flight["heat"]) if flight["heat"] else 0.0


def main(paths):
    if not paths:
        print(__doc__.strip().split("\n\n")[0])
        return 2
    flights = [read(path) for path in paths]
    for flight in flights:
        count = len(flight["fps"])
        if not count:
            print("%-22s no window of the speed log in it (a flight without -TheaterSpeedLog, or cut before its first five seconds)" % flight["name"])
            continue
        ranked = sorted(flight["fps"])
        mean = lambda values: sum(values) / len(values)
        print("%-22s %s to %s, %3d windows: %.1f frames a second in the middle, %.1f in the slowest tenth; game %.1f, draw %.1f, chip %.1f ms; "
              "%d of %d frames over 33 ms; %s" % (flight["name"], flight["first"], flight["last"], count, ranked[count // 2], ranked[count // 10],
                                                   mean(flight["game"]), mean(flight["draw"]), mean(flight["chip"]), flight["slow"], flight["frames"], course(flight)))
    timed = [flight for flight in flights if flight["fps"] and flight["heat"]]
    if len(timed) >= 2:
        first = timed[0]
        base = max(first["heat"])
        for other in timed[1:]:
            top = max(other["heat"])
            if top != base or abs(share(other, max(top, 1)) - share(first, max(top, 1))) > 0.25:
                level = max(top, base, 1)
                print("NOT TO BE SET SIDE BY SIDE FOR A LOOK'S PRICE: %s was at heat %d or above in %.0f%% of its windows, %s in %.0f%%. "
                      "Fly the pair again, each after the same rest" % (first["name"], level, 100 * share(first, level), other["name"], 100 * share(other, level)))
            else:
                print("%s and %s ran at the same heat all the way through: the pair can be set side by side" % (first["name"], other["name"]))
        a, b = timed[0], timed[1]
        windows_a, windows_b = len(a["fps"]), len(b["fps"])
        names = set(a["jobs"]) | set(b["jobs"])
        rows = sorted(names, key=lambda name: -abs(b["jobs"].get(name, 0.0) / windows_b - a["jobs"].get(name, 0.0) / windows_a))[:8]
        print("The game thread's jobs that differ most, ms a frame over the windows (jobs inside others are counted in both): %s | %s | the difference" % (a["name"], b["name"]))
        for name in rows:
            one, two = a["jobs"].get(name, 0.0) / windows_a, b["jobs"].get(name, 0.0) / windows_b
            print("  %-24s %6.2f %6.2f %+6.2f" % (name, one, two, two - one))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
