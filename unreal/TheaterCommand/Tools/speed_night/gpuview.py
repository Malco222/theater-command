#!/usr/bin/env python3
"""gpuview.py <csv> <log> [group]: the chip's bill (Unreal's CSV profile) by the VIEW on screen.

The log's [nnn] tag is the engine's frame count modulo 1000 and the CSV holds a row a frame from the first on, so a view's
frames can be told: general before the film, the film, general in the fight (as viewbill.py sorts them). Python 3 -I."""
import csv, re, sys
csv.field_size_limit(1 << 30)
rows = list(csv.reader(open(sys.argv[1], newline="", errors="replace")))
last = max(i for i, r in enumerate(rows) if r and r[0] == "EVENTS")
names, frames = rows[last], [r for r in rows[1:last] if len(r) > 4]
VIEW = re.compile(r"Land battle: (the film cuts|the film has a still asked of it|the general's view has a still asked of it) at")
TAG = re.compile(r"^\[[^\]]+\]\[\s*(\d+)\]")
turn, was, marks = 0, 0, []
for line in open(sys.argv[2], errors="replace"):
    t = TAG.match(line)
    if not t: continue
    n = int(t[1])
    if n < was - 500: turn += 1
    was = n
    v = VIEW.search(line)
    if v: marks.append((turn * 1000 + n, "film" if "film" in v[1] else "general"))
    if "the setup step closed" in line or "field is laid" in line: marks.append((turn * 1000 + n, "laid"))
views, now, seen = [None] * len(frames), None, False
at = 0
for i in range(len(frames)):
    while at < len(marks) and marks[at][0] <= i:
        now = marks[at][1]; seen = seen or now == "film"; at += 1
    if now == "film": views[i] = "film"
    elif now == "general": views[i] = "fight" if seen else "before"
print("frames by view:", {v: views.count(v) for v in ("before", "film", "fight")}, "marks", len(marks), marks[:3], marks[-2:])
groups = sys.argv[3:] or ["GPU/", "VSM/"]
def val(r, c):
    try: return float(r[c])
    except Exception: return 0.0
def show(cols, title, least):
    print("\n%-44s %9s %9s %9s   (means a frame)" % (title, "before", "film", "fight"))
    out = []
    for c in cols:
        m = []
        for v in ("before", "film", "fight"):
            xs = [val(frames[i], c) for i in range(300, len(frames)) if views[i] == v and i > 800]
            m.append(sum(xs) / len(xs) if xs else 0.0)
        out.append((max(m), names[c], m))
    for big, n, m in sorted(out, reverse=True):
        if big > least: print("  %-42s %9.2f %9.2f %9.2f" % (n, *m))
show([i for i, n in enumerate(names) if n in ("FrameTime", "GameThreadTime", "RenderThreadTime", "RHIThreadTime", "GPUTime")], "times, ms", 0)
for g in groups: show([i for i, n in enumerate(names) if n.startswith(g)], g, 0.03)
