#!/usr/bin/env python3
"""gputurns.py <file.csv> <game log> [group ...] [-v] [--eye] [--bill] [--beside <csv> <log>]: what each setting of a -TheaterLookTime run saves, PASS BY PASS.

night-speed.sh's speed-turnbill-vin and speed-kindbill-vin fly a fight with settings taking turns while Unreal's CSV
profile is written. A window of the turns is judged as a rule by its whole frame, which swings by a millisecond or two
with the shot on screen; a pass (GPU/TemporalSuperResolution, GPU/Basepass) hardly swings, so a tenth of a millisecond
can be told. The log says when a window ended and how many frames it timed; its engine frame tag ([nnn], the count modulo
1000) gives the frames' rows in the CSV. Each setting's window is set against the mean of the base windows on either
side of it. Printed for each setting: windows, the frame's own times, then every column of the groups asked for (GPU/ and
VSM/ if none is) whose change is over 0.05 (GPU) or 5% (VSM), as "base -> setting (saved, give or take)". -v prints them all.
--eye: only the windows that lie whole after the launch's first placed eye began (-TheaterLandEyes: before it the battle runs at four
times its pace to get there, and its windows are of another picture).
--bill: first the bill itself, what every pass takes in the base windows (their mean, how far they swing, the share of all passes).
--beside <csv> <log>: the same bill of another launch in a second column, and the difference (two launches: the Mac's heat is in it).
The campaign map's own turns are read too (-TheaterTime, "Timing: round 2, base: ... of 236 frames over 33 ms": the photographer holds
one view still and times each setting; "base" is named between every two others on the command line).
Run with python3 -I. Standard library only.
"""
import csv, re, sys, statistics as st
csv.field_size_limit(1 << 30)
args = sys.argv[1:]; other = None
if "--beside" in args: k = args.index("--beside"); other = args[k + 1:k + 3]; del args[k:k + 3]
every = "-v" in args; eyed = "--eye" in args; billed = "--bill" in args or bool(other)
args = [a for a in args if a not in ("-v", "--eye", "--bill")]
def table(path):
    """(the columns' names, the frames' rows) of one of the engine's tables."""
    rows = list(csv.reader(open(path, newline="", errors="replace")))
    last = max((i for i, r in enumerate(rows) if r and r[0] == "EVENTS"), default=-1)
    if last < 1: sys.exit(path + ": no header row (no line that begins EVENTS)")
    return rows[last], rows[1:last]
names, frames = table(args[0])
groups = args[2:] or ["GPU/", "VSM/"]
TAG = re.compile(r"^\[[^\]]+\]\[\s*(\d+)\]")
WIN = re.compile(r"Whole look timing: window (\d+), (.+?): [\d.]+ frames a second .*?, (\d+) frames timed, (\d+) longer")
MAP = re.compile(r"Timing: round (\d+), (.+?): [\d.]+ frames a second .*?, \d+ of (\d+) frames over 33 ms")
def windows(path):
    """([(number, setting, first frame, end frame)], the frame in which the first placed eye began) of a launch's log."""
    turn, was, wins, eye = 0, 0, [], None
    for line in open(path, errors="replace"):
        t = TAG.match(line)
        if not t: continue
        n = int(t[1])
        if n - was > 500 and turn: at = (turn - 1) * 1000 + n        # a line written late, of the thousand before
        else:
            if n < was - 500: turn += 1
            was = n; at = turn * 1000 + n
        if eye is None and "Land battle: placed eye " in line and " from " in line: eye = at
        w = WIN.search(line)
        if w: wins.append((int(w[1]), w[2], at - int(w[3]) - int(w[4]), at))
        m = None if w else MAP.search(line)
        if m: wins.append((len(wins) + 1, m[2], at - int(m[3]), at))
    return wins, eye
wins, eye = windows(args[1])
wins = [w for w in wins if w[3] <= len(frames)]
if eyed:
    if eye is None: sys.exit(args[1] + ": no placed eye in this log")
    wins = [w for w in wins if w[2] >= eye]
    while wins and wins[0][1] != "base": wins.pop(0)  # (its base window before it was of the run up to the eye)
print(f"{args[0]}: {len(frames)} frames; {len(wins)} windows inside them")
def cell(r, c):
    try: return float(r[c])
    except Exception: return 0.0
def mean(w, c): return st.fmean(cell(frames[i], c) for i in range(max(0, w[2]), w[3]))
own = [i for i, n in enumerate(names) if n in ("FrameTime", "GPUTime", "GameThreadTime", "RenderThreadTime", "RHIThreadTime")]
cols = own + [i for i, n in enumerate(names) if any(n.startswith(g) for g in groups)]
base, kinds = wins[0][1] if wins else "base", {}
def bill(names, frames, wins):
    """{pass: (its mean over the base windows, how far the windows swing)} and the frame's own times the same way."""
    out = {}
    for c, name in enumerate(names):
        if name.startswith("GPU/") or name in ("FrameTime", "GPUTime"):
            each = [st.fmean(cell(frames[i], c) for i in range(max(0, w[2]), w[3])) for w in wins if w[1] == base]
            if each: out[name] = (st.fmean(each), st.stdev(each) if len(each) > 1 else 0.0)
    return out
if billed:
    mine = bill(names, frames, wins); beside = {}
    if other:
        its_names, its_frames = table(other[0])
        beside = bill(its_names, its_frames, [w for w in windows(other[1])[0] if w[3] <= len(its_frames)])
    passes = [n for n in {**mine, **beside} if n.startswith("GPU/") and n != "GPU/Unaccounted"]
    whole = sum(mine[n][0] for n in passes if n in mine)
    print(f"\n== THE BILL of the {base} windows ({sum(1 for w in wins if w[1] == base)} of them), ms a frame, the dearest first" + (f"; beside it {other[0]}" if other else ""))
    def said(name, title):
        a, b = mine.get(name), beside.get(name)
        text = f"   {title:<44} " + (f"{a[0]:7.2f} (swings {a[1]:.2f})" if a else f"{'none':>7}              ")
        if name in passes and a and whole: text += f" {100 * a[0] / whole:5.1f} %"
        if other: text += (f"   beside {b[0]:7.2f}" if b else f"   beside {'none':>7}") + f"   {(b[0] if b else 0.0) - (a[0] if a else 0.0):+7.2f}"
        print(text)
    said("FrameTime", "the whole frame"); said("GPUTime", "the graphics chip")
    for n in sorted(passes, key=lambda n: -max(mine.get(n, (0, 0))[0], beside.get(n, (0, 0))[0])):
        if every or max(mine.get(n, (0, 0))[0], beside.get(n, (0, 0))[0]) >= 0.05: said(n, n)
    print(f"   {'ALL PASSES (without Unaccounted)':<44} {whole:7.2f}" + (f"                        beside {sum(beside[n][0] for n in passes if n in beside):7.2f}" if other else ""))
for k, w in enumerate(wins):
    if w[1] == base: continue
    near = [x for x in (wins[k - 1] if k else None, wins[k + 1] if k + 1 < len(wins) else None) if x and x[1] == base]
    if near: kinds.setdefault(w[1], []).append((w, near))
for name, ws in kinds.items():
    print(f"\n== {name}: {len(ws)} windows")
    out = []
    for c in cols:
        b = [st.fmean(mean(x, c) for x in near) for _, near in ws]; s = [mean(w, c) for w, _ in ws]
        d = [x - y for x, y in zip(b, s)]; m = st.fmean(d); e = st.stdev(d) / len(d) ** 0.5 if len(d) > 1 else 0.0
        big = abs(m) > (0.05 if names[c].startswith("GPU/") else 0.05 * max(1.0, abs(st.fmean(b))))
        out.append((c in own, abs(m), names[c], st.fmean(b), st.fmean(s), m, e, big))
    for o in [x for x in out if x[0]] + sorted((x for x in out if not x[0]), key=lambda x: (x[2].split("/")[0], -x[1])):
        if o[0] or o[7] or every: print(f"   {o[2]:<44} {o[3]:9.2f} -> {o[4]:9.2f}   saved {o[5]:+8.2f} give or take {o[6]:.2f}")
    acc = [i for i, n in enumerate(names) if n.startswith("GPU/") and n != "GPU/Unaccounted"]
    d = [st.fmean(sum(mean(x, c) for c in acc) for x in near) - sum(mean(w, c) for c in acc) for w, near in ws]
    print(f"   {'ALL PASSES (without Unaccounted)':<44} {'':9}    {'':9}   saved {st.fmean(d):+8.2f} give or take {st.stdev(d) / len(d) ** 0.5 if len(d) > 1 else 0:.2f}")
