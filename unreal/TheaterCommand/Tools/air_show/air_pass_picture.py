#!/usr/bin/env python3
"""Pictures of the fighters' attacks on a bomber box (the CSV air_pass_probe writes: each attacker's place in the frame of
the box it is fighting, four times an air second).

  python3 Tools/air_show/air_pass_picture.py <pass.csv> <out.png> [title] [from-air-s] [to-air-s] [most-fighters]

Left: from above, the box at the middle flying up the page; right: from the side, the box flying to the right. Each
fighter's path is drawn in the colour of what it is doing: red on a firing pass ("attacking"; thick where its guns fire),
orange breaking away, grey positioning or waiting, blue going home, green anything else. A circle round the box marks
its gunners' reach (1,000 m). Below: the share of the fighters about the box on a pass, breaking, positioning and going
home, through the fight.
"""
import csv
import sys
from collections import defaultdict

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

COLOURS = {"attacking": "#c0392b", "breaking": "#e67e22", "positioning": "#7f8c8d", "going home": "#2e86c1"}


def main():
    path, out = sys.argv[1], sys.argv[2]
    title = sys.argv[3] if len(sys.argv) > 3 else path
    t0 = float(sys.argv[4]) if len(sys.argv) > 4 else -1e18
    t1 = float(sys.argv[5]) if len(sys.argv) > 5 else 1e18
    most = int(sys.argv[6]) if len(sys.argv) > 6 else 8
    rows = []
    with open(path, newline="") as f:
        for r in csv.DictReader(f):
            for k in ("air", "along", "across", "up", "speed"):
                r[k] = float(r[k])
            rows.append(r)
    # The box most fought over, and the fighters that spent longest about it in the window.
    boxes = defaultdict(int)
    for r in rows:
        if t0 <= r["air"] <= t1:
            boxes[r["box"]] += 1
    if not boxes:
        print("nothing in the window")
        return
    box = max(boxes, key=boxes.get)
    by = defaultdict(list)
    for r in rows:
        if r["box"] == box and t0 <= r["air"] <= t1:
            by[r["key"]].append(r)
    keys = sorted(by, key=lambda k: -len(by[k]))[:most]
    fig = plt.figure(figsize=(14, 10))
    top = fig.add_subplot(2, 2, 1)
    side = fig.add_subplot(2, 2, 2)
    share = fig.add_subplot(2, 1, 2)
    for k in keys:
        pts = by[k]
        for a, b in zip(pts, pts[1:]):
            if b["air"] - a["air"] > 1.0:
                continue
            c = COLOURS.get(a["task"], "#27ae60")
            w = 2.6 if a["firing"] == "1" else 0.9
            top.plot([a["across"] / 1000, b["across"] / 1000], [a["along"] / 1000, b["along"] / 1000], color=c, lw=w, alpha=0.85)
            side.plot([a["along"] / 1000, b["along"] / 1000], [a["up"] / 1000, b["up"] / 1000], color=c, lw=w, alpha=0.85)
    import math
    th = [i * 2 * math.pi / 90 for i in range(91)]
    top.plot([math.cos(t) for t in th], [math.sin(t) for t in th], color="k", lw=0.6, ls="--")
    top.scatter([0], [0], marker="^", s=120, c="k", zorder=5)
    side.scatter([0], [0], marker=">", s=120, c="k", zorder=5)
    top.set_xlim(-4.5, 4.5)
    top.set_ylim(-4.5, 4.5)
    side.set_xlim(-4.5, 4.5)
    side.set_ylim(-2.0, 1.5)
    top.set_xlabel("km to the box's right")
    top.set_ylabel("km ahead of the box")
    top.set_aspect("equal")
    top.set_title("from above (the box flies up the page; dashed: its gunners' reach)")
    side.set_xlabel("km ahead of the box")
    side.set_ylabel("km over the box")
    side.set_title("from the side (the box flies to the right)")
    for name, c in COLOURS.items():
        top.plot([], [], color=c, label=name)
    top.plot([], [], color="#27ae60", label="other")
    top.plot([], [], color="#c0392b", lw=2.6, label="guns firing")
    top.legend(loc="lower left", fontsize=8)
    # The shares through the fight (every fighter about any box).
    bins = defaultdict(lambda: defaultdict(int))
    for r in rows:
        if t0 <= r["air"] <= t1:
            bins[int(r["air"] // 10) * 10][r["task"]] += 1
    xs = sorted(bins)
    for name, c in COLOURS.items():
        share.plot(xs, [bins[x][name] / max(1, sum(bins[x].values())) for x in xs], color=c, label=name, lw=1.6)
    share.set_ylim(0, 1)
    share.set_xlabel("air seconds")
    share.set_ylabel("share of the fighters about the boxes")
    share.legend(loc="upper right", fontsize=8)
    share.grid(alpha=0.3)
    fig.suptitle(title)
    fig.tight_layout()
    fig.savefig(out, dpi=100)
    print("wrote", out, "box", box, "fighters", len(keys))


if __name__ == "__main__":
    main()
