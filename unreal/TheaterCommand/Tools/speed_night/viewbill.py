#!/usr/bin/env python3
"""viewbill.py <log> [--windows]: a land battle step run's speed by the VIEW that was on screen.

A step file opens a battle in the general's high view, starts the shooting, turns the film on (land-key v: the
close track, tank and watch shots), leaves it again (land-key esc) and plays the rest of the fight in the general's
view. The log says which view is on screen: "the film cuts ..." and "the film has a still asked of it ..." in the
film, "the general's view has a still asked of it ..." in the general's view. This reader sorts every 5 s speed window,
and every timed window of a -TheaterLookTime run, into three views: general before the film, film, general in the
fight; for a timed run it sets each setting against the base windows beside it in the same view.

Why it exists: readers that labelled a window by the film's last cut alone (24 December) took the general's view in
the fight for one long tracking shot, and the opening for the whole general's view.
Since 24 December a view's second line gives its draw and RHI threads and, from a game with the speed log's
"sent to the graphics chip" line, its draw calls and triangles a frame (a view held by many separate parts, not by pixels).
From a game with the line "its threads at work" (24 December) a third line gives what each of its threads had of a core a
frame, their waiting left out: a draw thread of 30 ms with 12 ms of work waits for the chip, one of 28 holds the view back.
--windows also prints each 5 s window. Run with python3 -I. Standard library only.
"""
import re, sys, statistics as st
T = re.compile(r"^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]")
W = re.compile(r"Whole look timing: window (\d+), (.+?): ([\d.]+) frames a second \(game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms\), (\d+) frames timed")
S5 = re.compile(r"Speed: ([\d.]+) s, ([\d.]+) frames a second \(worst frame ([\d.]+) ms; (\d+) of (\d+) over 33 ms.*?game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms")
VIEW = re.compile(r"Land battle: (the film cuts|the film has a still asked of it|the general's view has a still asked of it) at ([\d.]+) s of battle: (.+?)[;,]")
STEP = re.compile(r"Steps: (\d+) \(line \d+\) (.*?): ")
HEAT = re.compile(r"Speed: the machine: heat (\w+) \((\d) of 4\)")
RHI = re.compile(r"Speed: RHI thread ([\d.]+) ms a frame")
SENT = re.compile(r"Speed: sent to the graphics chip a frame: (\d+) draw calls, (\d+) thousand triangles")
WORK = re.compile(r"Speed: its threads at work, ms of a core a frame, their waiting left out: (.+)$")
KIND = re.compile(r"(?:^|, )(?:(\d+) of )?([^,;]+?) ([\d.]+)(?=, |;|$)")
def secs(m): return int(m[4]) * 3600 + int(m[5]) * 60 + int(m[6]) + int(m[7]) / 1000
view, shot, at, step, heat, seen_film, speed = None, "", 0.0, "", "?", False, "x1"
wins, fives = [], []
for line in open(sys.argv[1], errors="replace"):
    t = T.match(line)
    if not t: continue
    s = secs(t)
    m = VIEW.search(line)
    if m:
        film = m[1].startswith("the film")
        seen_film = seen_film or film
        view = "film" if film else ("general, in the fight" if seen_film else "general, before the film")
        shot, at = m[3][:24], float(m[2]); continue
    m = STEP.search(line)
    if m:
        step = f"{m[1]} {m[2][:22]}"
        k = re.match(r"land-key ([123])$", m[2])
        if k: speed = {"1": "x1", "2": "x2", "3": "x4"}[k[1]]
        continue
    m = HEAT.search(line)
    if m: heat = m[2]; continue
    m = RHI.search(line)
    if m and fives and abs(fives[-1]["s"] - s) < 0.01: fives[-1]["rhi"] = float(m[1]); continue
    m = SENT.search(line)
    if m and fives and abs(fives[-1]["s"] - s) < 0.01: fives[-1]["calls"], fives[-1]["tris"] = int(m[1]), int(m[2]); continue
    m = WORK.search(line)
    if m and fives and abs(fives[-1]["s"] - s) < 0.05: fives[-1]["work"] = {k[1]: float(k[2]) for k in KIND.findall(m[1].strip())}; continue
    m = W.search(line)
    if m and view: wins.append(dict(s=s, n=int(m[1]), name=m[2], fps=float(m[3]), chip=float(m[6]), view=view, shot=shot, at=at, heat=heat, speed=speed)); continue
    m = S5.search(line)
    if m and view: fives.append(dict(s=s, fps=float(m[2]), game=float(m[6]), draw=float(m[7]), chip=float(m[8]), view=view, shot=shot, at=at, heat=heat, step=step, speed=speed))
if not seen_film:
    for w in wins + fives: w["view"] = "general (no film this run)"
order = ["general, before the film", "film", "general, in the fight", "general (no film this run)"]
if "--windows" in sys.argv:
    for f in fives: print(f"{f['fps']:>5.1f} fps chip {f['chip']:>5.1f} game {f['game']:>5.1f} draw {f['draw']:>5.1f} rhi {f.get('rhi', 0):>4.1f} calls {f.get('calls', 0):>5} tris {f.get('tris', 0):>5}k heat {f['heat']} {f['speed']} | {f['view']:<24} {f['shot']:<24} @{f['at']:>5.0f} | {f['step']}")
print(f"== {sys.argv[1].rsplit('/', 1)[-1]}: {len(fives)} five-second windows, {len(wins)} timed windows")
for v in order:
    mine = [f for f in fives if f["view"] == v]
    if mine:
        print(f"  5 s windows, {v:<26} {len(mine):>3}: {st.mean(f['fps'] for f in mine):>5.1f} fps (lowest {min(f['fps'] for f in mine):.1f}, highest {max(f['fps'] for f in mine):.1f}), chip {st.mean(f['chip'] for f in mine):>5.1f} ms, game {st.mean(f['game'] for f in mine):>5.1f}; speeds {sorted(set(f['speed'] for f in mine))}")
        r, c = [f["rhi"] for f in mine if "rhi" in f], [f for f in mine if "calls" in f]
        if r or c:
            print(f"      {'':<39}draw thread {st.mean(f['draw'] for f in mine):>5.1f} ms" + (f", RHI thread {st.mean(r):>5.1f}" if r else "") + (f"; sent to the chip a frame: {st.mean(f['calls'] for f in c):>6.0f} draw calls (most {max(f['calls'] for f in c)}), {st.mean(f['tris'] for f in c):>5.0f} thousand triangles" if c else "; no count of draw calls in this log"))
        k = [f["work"] for f in mine if "work" in f]
        if k:
            sums = {n: st.mean(w.get(n, 0.0) for w in k) for n in set(n for w in k for n in w)}
            print(f"      {'':<39}work without waiting, ms of a core a frame: " + ", ".join(f"{n} {ms:.1f}" for n, ms in sorted(sums.items(), key=lambda x: -x[1])[:9]))
if wins:
    base = "base" if any(w["name"] == "base" for w in wins) else wins[0]["name"]
    for v in order:
        mine = [w for w in wins if w["view"] == v]
        if not mine: continue
        b = [w for w in mine if w["name"] == base]
        print(f"  timed windows, {v}: {base} {len(b)} windows, {st.mean(w['fps'] for w in b):.1f} fps, chip {st.mean(w['chip'] for w in b):.2f} ms" if b else f"  timed windows, {v}: no base window")
        for name in sorted(set(w["name"] for w in mine) - {base}):
            diffs, fpss, chips = [], [], []
            for i, w in enumerate(wins):
                if w["name"] != name or w["view"] != v: continue
                near = [x for x in (wins[i - 1] if i > 0 else None, wins[i + 1] if i + 1 < len(wins) else None) if x and x["name"] == base and x["view"] == v]
                fpss.append(w["fps"]); chips.append(w["chip"])
                if near: diffs.append((st.mean(x["chip"] for x in near) - w["chip"], st.mean(x["fps"] for x in near), w["fps"]))
            if diffs:
                print(f"     {name:<12} {len(fpss):>2} windows: {st.mean(fpss):>5.1f} fps, chip {st.mean(chips):>5.2f}; against the base beside it: chip {st.mean(d[0] for d in diffs):+.2f} ms saved (each: {' '.join(f'{d[0]:+.1f}' for d in diffs)}), fps {st.mean(d[1] for d in diffs):.1f} -> {st.mean(d[2] for d in diffs):.1f}")
            else:
                print(f"     {name:<12} {len(fpss):>2} windows: {st.mean(fpss):>5.1f} fps, chip {st.mean(chips):>5.2f}; no base beside it in this view")
