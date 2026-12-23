#!/usr/bin/env python3
"""Reads a folder made by hot.sh: how fast each leg ran once the Mac was hot, held to the design director's bars.

    python3 -I Tools/speed_hot/read_hot.py OUT

Every five seconds the game writes its frames a second, its worst frame and what the graphics chip took. A battle's first
twenty seconds are left out (its shaders and its first pictures). Frames under a cap (60, or the pace's own 50 or 45) say
only "at least this fast", so A and B are held to each other by the graphics chip's milliseconds too, at the same second
of the battle: the fight is heavier at some seconds than at others.
"""
import os
import re
import statistics
import sys

BARS = {"normandy": (45, None), "prokhorovka": (45, None), "map": (50, 45)}  # (typical, lowest) frames a second, hot
SKIP = 20  # seconds of a battle left out at its start
SPEED = re.compile(r"Speed: ([\d.]+) s, ([\d.]+) frames a second \(worst frame ([\d.]+) ms; (\d+) of (\d+) over 33 ms.*?"
                   r"game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms")
BATTLE = re.compile(r"Land battle: (\d+) s of battle, ")
HEAT = re.compile(r"the machine: heat \w[\w ]*\((\d) of 4\)")
MIDDLE = re.compile(r"Timing: MIDDLE OF (\d+) ROUNDS, ([^:]+): ([\d.]+) frames a second \(game ([\d.]+) ms, draw ([\d.]+) ms, "
                    r"graphics chip ([\d.]+) ms\)")


def read(path):
    """The five-second readings of a log, each with the battle's second it was taken at, and the map's own table."""
    rows, table, second = [], [], None
    with open(path, errors="replace") as log:
        for line in log:
            if m := BATTLE.search(line):
                second = int(m.group(1))
            elif m := SPEED.search(line):
                rows.append(dict(second=second, fps=float(m.group(2)), worst=float(m.group(3)), slow=int(m.group(4)),
                                 frames=int(m.group(5)), game=float(m.group(6)), chip=float(m.group(8)), heat=None))
            elif (m := HEAT.search(line)) and rows:
                rows[-1]["heat"] = int(m.group(1))
            elif m := MIDDLE.search(line):
                table.append((m.group(2), float(m.group(3)), float(m.group(4)), float(m.group(6))))
    return [r for r in rows if r["second"] is not None and r["second"] >= SKIP], table


def told(rows):
    heats = [r["heat"] for r in rows if r["heat"] is not None]
    slow, frames = sum(r["slow"] for r in rows), sum(r["frames"] for r in rows)
    return (f"typical {statistics.median(r['fps'] for r in rows):5.1f}  lowest five seconds {min(r['fps'] for r in rows):5.1f}  "
            f"over 33 ms {100 * slow / max(frames, 1):4.1f}%  chip {statistics.median(r['chip'] for r in rows):5.1f} ms  "
            f"game {statistics.median(r['game'] for r in rows):5.1f} ms  heat {min(heats, default='?')} to {max(heats, default='?')}")


def by_second(rows):
    """The chip's milliseconds by ten seconds of battle, over every run of an arm."""
    out = {}
    for r in rows:
        out.setdefault(r["second"] // 10, []).append(r["chip"])
    return {k: statistics.mean(v) for k, v in out.items()}


def main(folder):
    arms = {}
    with open(os.path.join(folder, "runs.tsv")) as runs:
        for line in runs:
            if line.startswith("#") or not line.strip():
                continue
            leg, arm, log, ended, started, before, after, charger = line.rstrip("\n").split("\t")
            rows, table = read(os.path.join(folder, log)) if os.path.exists(os.path.join(folder, log)) else ([], [])
            print(f"{started}  {leg} {arm}  {ended}, heat {before} to {after}, charger {charger}")
            if rows:
                print("          " + told(rows))
                if leg != "warm" and ended == "played":
                    arms.setdefault(leg, {}).setdefault(arm, []).extend(rows)
            for name, fps, game, chip in table:
                print(f"          {name:9} {fps:5.1f} frames a second  chip {chip:5.1f} ms  game {game:5.1f} ms")
            if leg == "map" and table:
                base = [fps for name, fps, _, _ in table if name.startswith("base")]
                typical, lowest = BARS["map"]
                print(f"map, as it stands: {min(base):.1f} at its lowest of {len(base)}; the bar is {lowest} at the lowest and {typical} typical")
    for leg, both in arms.items():
        typical, _ = BARS[leg]
        print()
        for arm in sorted(both):
            middle = statistics.median(r["fps"] for r in both[arm])
            print(f"{leg} {arm} ({'as it stands' if arm == 'A' else 'with the trims'}), all runs: {told(both[arm])}  "
                  f"{'HOLDS' if middle >= typical else 'BELOW'} the bar of {typical}")
        if "A" in both and "B" in both:
            a, b = by_second(both["A"]), by_second(both["B"])
            same = [b[k] - a[k] for k in a if k in b]
            if same:
                print(f"{leg}: at the same seconds of battle the trims change the chip's time by {statistics.mean(same):+.1f} ms a frame "
                      f"({len(same)} stretches of ten seconds)")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
