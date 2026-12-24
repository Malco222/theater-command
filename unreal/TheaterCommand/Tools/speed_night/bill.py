#!/usr/bin/env python3
"""The graphics chip's bill from a -TheaterLookTime log (night-speed.sh's speed-parts-*.log, speed-trims-*.log and
speedlooks.sh's *-looks.log).

The game times its settings in turn inside one fight, the first (the baseline) between every two others: A B A C A D ...
A setting's price is read window by window against the two baseline windows beside it, so the fight's own ups and downs
and the Mac's heat fall out. Usage: bill.py <log> [<log> ...]   (any text holding the game's "Whole look timing:" lines)
"""
import re
import statistics
import sys

WINDOW = re.compile(r"Whole look timing: window (\d+), (.+?): ([\d.]+) frames a second \(game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms\), (\d+) frames timed, (\d+) longer")
WHOLE = re.compile(r"Whole look timing: THE WHOLE BATTLE, (\d+) windows, (.+?): graphics chip ([\d.]+) ms a frame, ([\d.]+) frames a second, game ([\d.]+) ms, draw ([\d.]+) ms")
BEGUN = re.compile(r"Whole look timing: begun, (\d+) settings \(the first, (.+?), the baseline")
MISSING = re.compile(r"Whole look timing: no such setting: (.+)")
HEAT = re.compile(r"Speed: the machine: heat (\w+) \((\d) of 4\)")


def read(path):
    windows, whole, base, missing, heat = [], [], None, [], []
    with open(path, errors="replace") as f:
        for line in f:
            m = WINDOW.search(line)
            if m:
                windows.append({"n": int(m[1]), "name": m[2], "fps": float(m[3]), "game": float(m[4]), "draw": float(m[5]), "chip": float(m[6]), "frames": int(m[7])})
                continue
            m = WHOLE.search(line)
            if m:
                whole.append((m[2], float(m[3]), float(m[4]), float(m[5]), float(m[6]), int(m[1])))
                continue
            m = BEGUN.search(line)
            if m:
                base = m[2]
                continue
            m = MISSING.search(line)
            if m:
                missing.append(m[1].strip())
                continue
            m = HEAT.search(line)
            if m:
                heat.append(int(m[2]))
    return windows, whole, base, missing, heat


def bill(path):
    windows, whole, base, missing, heat = read(path)
    print(f"== {path}")
    if not windows:
        print("   no timed windows in it" + (f" (the game's own summary has {len(whole)} lines)" if whole else ""))
    if missing:
        print("   NO SUCH SETTING: " + "; ".join(sorted(set(missing))))
    if heat:
        print(f"   heat through the run: {min(heat)} to {max(heat)} of 4 (middle {statistics.median(heat):.0f}), {len(heat)} readings")
    if windows:
        base = base or windows[0]["name"]
        names = []
        for w in windows:
            if w["name"] not in names:
                names.append(w["name"])
        base_rows = [w for w in windows if w["name"] == base]
        print(f"   baseline {base}: {len(base_rows)} windows, chip {statistics.median(w['chip'] for w in base_rows):.2f} ms, {statistics.median(w['fps'] for w in base_rows):.1f} frames a second, game {statistics.median(w['game'] for w in base_rows):.2f} ms")
        print(f"   {'setting':<14}{'windows':>8}{'chip ms':>9}{'beside it':>10}{'saved ms':>10}{'  (lowest to highest)':<24}{'saved %':>8}{'fps':>7}{'beside':>8}")
        rows = []
        for name in names:
            if name == base:
                continue
            diffs, chips, besides, fps, fps_beside = [], [], [], [], []
            for i, w in enumerate(windows):
                if w["name"] != name:
                    continue
                near = [windows[j] for j in (i - 1, i + 1) if 0 <= j < len(windows) and windows[j]["name"] == base]
                if not near:
                    continue
                beside = statistics.mean(x["chip"] for x in near)
                diffs.append(beside - w["chip"])
                chips.append(w["chip"])
                besides.append(beside)
                fps.append(w["fps"])
                fps_beside.append(statistics.mean(x["fps"] for x in near))
            if not diffs:
                continue
            rows.append((statistics.median(diffs), name, len(diffs), statistics.median(chips), statistics.median(besides), min(diffs), max(diffs), statistics.median(fps), statistics.median(fps_beside)))
        for saved, name, n, chip, beside, low, high, fps, fps_beside in sorted(rows, reverse=True):
            spread = f"  ({low:+.2f} to {high:+.2f})"
            print(f"   {name:<14}{n:>8}{chip:>9.2f}{beside:>10.2f}{saved:>10.2f}{spread:<24}{100.0 * saved / beside if beside else 0.0:>7.0f}%{fps:>7.1f}{fps_beside:>8.1f}")
    for name, chip, fps, game, draw, n in whole:
        print(f"   the game's own line, {name}: chip {chip:.2f} ms, {fps:.1f} frames a second, game {game:.2f}, draw {draw:.2f} ({n} windows)")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    for p in sys.argv[1:]:
        bill(p)
