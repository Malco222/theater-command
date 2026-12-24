#!/usr/bin/env python3
"""What each look of a campaign step run cost, from the game's speed log (shade-test.sh's logs, or any -TheaterSteps
run with -TheaterSpeedLog), and the same looks of several runs side by side.

A "look" is one place and height of the step file: its pan-zoom and look-at steps in a row. The log has a line every
5 s (frames a second, the game's, the draw thread's and the graphics chip's ms a frame); a look is given the 5 s
windows that lie wholly inside it, so a look needs 15 s or more (two pan-zoom steps) to have two or three.

Usage: shadebill.py <log> [<log> ...]
One log: its settings, its looks, what threw shadows. Several: a table of the chip's ms and the frame rate, look by
look, each run a column, and each column's difference from the first.
"""
import datetime
import os
import re
import statistics
import sys

STAMP = re.compile(r"^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]")
STEP = re.compile(r"Steps: (\d+) \(line \d+\) (\S+) ?(.*?): ([A-Z][A-Z ]*)$")
FIVE = re.compile(r"Speed: ([\d.]+) s, ([\d.]+) frames a second \(worst frame ([\d.]+) ms; (\d+) of (\d+) over 33 ms.*?\); game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms")
SET = re.compile(r"Speed: (\S+) set to (\S+) \(-TheaterSet\)")
UNKNOWN = re.compile(r"-TheaterSet names no console variable called (\S+)")
HEAT = re.compile(r"Speed: the machine: heat (\w+) \((\d) of 4\)")
CENSUS = re.compile(r"Speed census: (\d+) parts registered, (\d+) shown, (\d+) of them throwing shadows; procedural meshes shown: (\d+) points, (\d+) triangles \((\d+) throwing shadows\)")
BODIES = re.compile(r"ArmyPiece\.Body (\d+) \((\d+) sections, (\d+)k triangles(, still)?\)(?: \[(\d+) throw shadows\])?")
LONG = re.compile(r"Speed: a long frame, ([\d.]+) ms")


def when(line):
    m = STAMP.match(line)
    if not m:
        return None
    y, mo, d, h, mi, s, ms = (int(g) for g in m.groups())
    return datetime.datetime(y, mo, d, h, mi, s).timestamp() + ms / 1000.0


def read(path):
    run = {"name": os.path.basename(path).rsplit(".", 1)[0], "sets": [], "unknown": [], "steps": [], "fives": [], "heat": [], "census": [], "long": []}
    last = None
    with open(path, errors="replace") as f:
        for line in f:
            line = line.rstrip("\n")
            t = when(line)
            last = t if t is not None else last
            m = SET.search(line)
            if m:
                run["sets"].append(f"{m[1]}={m[2]}")
                continue
            m = UNKNOWN.search(line)
            if m:
                run["unknown"].append(m[1])
                continue
            m = STEP.search(line)
            if m and last is not None:
                run["steps"].append({"n": int(m[1]), "verb": m[2], "target": m[3].strip(), "said": m[4].strip(), "end": last})
                continue
            m = FIVE.search(line)
            if m and last is not None:
                run["fives"].append({"end": last, "len": float(m[1]), "fps": float(m[2]), "worst": float(m[3]), "over": int(m[4]), "frames": int(m[5]),
                                     "game": float(m[6]), "draw": float(m[7]), "chip": float(m[8])})
                continue
            m = HEAT.search(line)
            if m:
                run["heat"].append((last, m[1], int(m[2])))
                continue
            m = CENSUS.search(line)
            if m:
                run["census"].append({"at": last, "shown": int(m[2]), "throwing": int(m[3]), "tris": int(m[5]), "tris_throwing": int(m[6]), "bodies": None})
                continue
            if "Speed census, on screen by kind" in line and run["census"]:
                m = BODIES.search(line)
                if m:
                    run["census"][-1]["bodies"] = {"seen": int(m[1]), "ktris": int(m[3]), "still": bool(m[4]), "throw": int(m[5] or 0)}
                continue
            m = LONG.search(line)
            if m and last is not None:
                run["long"].append((last, float(m[1])))
    return run


def looks(run):
    """The looks in the order played: [name, from, to]. A look begins where the step before its first step ended."""
    out, before = [], None
    for step in run["steps"]:
        if step["verb"] in ("pan-zoom", "look-at"):
            name = step["target"]
            if out and out[-1]["name"] == name and out[-1]["last"] == step["n"] - 1:
                out[-1]["to"] = step["end"]
                out[-1]["last"] = step["n"]
            elif before is not None:
                out.append({"name": name, "from": before, "to": step["end"], "last": step["n"]})
        before = step["end"]
    for look in out:
        inside = [w for w in run["fives"] if w["end"] <= look["to"] + 0.3 and w["end"] - w["len"] >= look["from"] - 0.3]
        look["windows"] = len(inside)
        for key in ("fps", "game", "draw", "chip"):
            look[key] = statistics.mean(w[key] for w in inside) if inside else None
        look["worst"] = max((w["worst"] for w in inside), default=None)
        look["over"] = sum(w["over"] for w in inside)
        look["frames"] = sum(w["frames"] for w in inside)
        look["long"] = [ms for at, ms in run["long"] if look["from"] <= at <= look["to"]]
        seen = [c for c in run["census"] if c["at"] is not None and look["from"] <= c["at"] <= look["to"]]
        look["census"] = seen[-1] if seen else None
    return out


def num(value, form="%.1f"):
    return "-" if value is None else form % value


def one(run):
    print(f"== {run['name']}")
    print("   settings from the command line: " + (", ".join(run["sets"]) if run["sets"] else "none (the game as built)"))
    if run["unknown"]:
        print("   NOT KNOWN TO THIS BUILD (so the run is not what its name says): " + ", ".join(run["unknown"]))
    if run["heat"]:
        print("   heat: " + " ".join(f"{word}" for _, word, _ in run["heat"][:1] + run["heat"][-1:]) + f" (first and last of {len(run['heat'])} readings)")
    bad = [s for s in run["steps"] if s["said"] not in ("DID", "DEAD")]
    if bad:
        print("   steps that did not go through: " + "; ".join(f"{s['n']} {s['verb']} {s['target']}: {s['said']}" for s in bad))
    print("   look                      5 s windows  frames/s   chip ms   draw ms   game ms   worst ms  over 33 ms   what threw shadows there")
    for look in looks(run):
        c = look["census"]
        shade = "-"
        if c:
            shade = f"{c['throwing']} parts, {c['tris_throwing'] // 1000}k triangles"
            if c["bodies"]:
                b = c["bodies"]
                shade += f"; army models in sight {b['seen']}, throwing {b['throw']}" + (", still" if b["still"] else "")
        print(f"   {look['name']:<26}{look['windows']:>8}{num(look['fps']):>12}{num(look['chip'], '%.2f'):>10}{num(look['draw'], '%.2f'):>10}{num(look['game'], '%.2f'):>10}"
              f"{num(look['worst']):>11}{look['over']:>8} of {look['frames']:<6}{shade}")
    return looks(run)


def main(paths):
    runs = [read(p) for p in paths]
    tables = [one(r) for r in runs]
    if len(runs) < 2:
        return
    names = []
    for table in tables:
        for look in table:
            if look["name"] not in names:
                names.append(look["name"])
    print()
    print("Side by side: the chip's ms a frame, and (frames a second). The difference is from the first run: under 0 is quicker.")
    print("   " + "look".ljust(26) + "".join(r["name"][:20].rjust(22) for r in runs))
    for name in names:
        row, first = "   " + name.ljust(26), None
        for table in tables:
            look = next((x for x in table if x["name"] == name and x["chip"] is not None), None)
            if not look:
                row += "-".rjust(22)
                continue
            first = look["chip"] if first is None else first
            cell = f"{look['chip']:.2f} ({look['fps']:.1f})"
            if look["chip"] is not first:
                cell += f" {look['chip'] - first:+.2f}"
            row += cell.rjust(22)
        print(row)
    print("   A look is the same eye path in every run. Runs differ also by the Mac's heat: go by pairs flown one after the other (new-1 with old-1, old-2 with new-2).")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main(sys.argv[1:])
