#!/usr/bin/env python3
"""settle.py: what laying a land battle and settling its torn ground cost, read out of the game's speed logs.

  settle.py log [log ...]      one line a log, and under a log whose settings took turns one line a setting

For tc.Speed.StraightMesh (24 December): a battle's still meshes handed straight to the drawing buffers and not through
Unreal's editing format. "opening" is what the log says of the field as it is laid: the ground's meshes, the things'
(trees, hedges, houses, clutter), all of it, and the men. "settling" is the frames too long for 60 a second in which a
settled piece of torn ground took 8 ms or more (SettleTorn): how many, how many a minute, their mean and their worst.
Seen in the night of 24 December, as built, on a cool Mac: opening 1.54 s, 2.29 s, 3.92 s; settling 81 frames, 20.8 ms.
A setting that never holds a frame up that long has nothing to show there, so each setting says beside it what the settling
cost a frame in the log's five-second windows that lie wholly inside its turns: the mean, and the worst frame at the middle
window and of all (since 26 December, for tc.Speed.SettleAhead, the same worked out on another core). And beside that the
same of a live battle's news, read as it comes from the rules (LandPumpLive), for the turn of tc.Speed.NewsCores: the next
commonest stutter, 10 to 18 ms at a time as built. And of the grass and litter laid round the eye (LandClutter), whose worst
frames are the film's cuts: some 30 squares of 16 m made in one frame, over the cores with tc.Speed.NewsCores. Its windows
are only those in which the film cut, and a flight without the film camera says that it had none: a view that never jumps
has no such frame to show.
Nothing is written; it only reads.
"""
import re
import sys

STAMP = re.compile(r'^\[[\d.]+-(\d+)\.(\d+)\.(\d+):(\d+)\]')
LAID = (('ground', re.compile(r'Land battle: the ground \(GS8\):.* in ([\d.]+) s;')), ('things', re.compile(r"Land battle: the ground's things:.*made in ([\d.]+) s")),
        ('in all', re.compile(r'opened: the ground built in [\d.]+ s and laid in ([\d.]+) s')), ('men', re.compile(r'opened: .*the men in ([\d.]+) s')))
LONG = re.compile(r'Speed: a long frame, \d+ ms ')
SPENT = re.compile(r'Speed: ms a frame \(jobs inside others are counted in both\): ')
GRASS = 'LandClutter'
JOBS = (('settling', 'LandSettleTorn'), ('the news', 'LandPumpLive'), ('the grass', GRASS))
CUT = re.compile(r'Land battle: the film cuts at ')
HELD_UP = {job: re.compile(job + r' ([\d.]+)') for _, job in JOBS}
COST = {job: re.compile(job + r' ([\d.]+) \(worst ([\d.]+)\)') for _, job in JOBS}
AHEAD = re.compile(r'Land battle: torn ground settled ahead \(tc\.Speed\.SettleAhead\): (.*)')
BEGUN = re.compile(r'Whole look timing: begun, ')
HELD = re.compile(r'Whole look timing: view \d+ (held|let go)')
TURN = re.compile(r'Whole look timing: window \d+, (.+?): [\d.]+ frames a second')


def said(ms, secs):
    if not ms:
        return f"none in {secs:.0f} s"
    return f"{len(ms)} in {secs:.0f} s ({60 * len(ms) / max(secs, 1):.1f} a minute), mean {sum(ms) / len(ms):.1f} ms, worst {max(ms):.1f}"


def spent(windows, mine, cuts=None):
    # (a window's line is written at its end, five seconds after its beginning)
    got = [(t, mean, worst) for t, mean, worst in windows if any(a <= t - 5.1 and t <= b for a, b in mine)]
    if not got:
        return 'no whole window'
    if cuts is not None:
        got = [w for w in got if any(w[0] - 5.0 <= cut <= w[0] for cut in cuts)]
        if not got:
            return 'no window with a cut of the film in it'
    got = [(mean, worst) for _, mean, worst in got]
    worsts = sorted(worst for _, worst in got)
    return f"{sum(mean for mean, _ in got) / len(got):.2f} ms a frame, worst frame {worsts[len(worsts) // 2]:.1f} at the middle of {len(got)} windows{'' if cuts is None else ' with a cut in them'}, {worsts[-1]:.1f} of all"


for path in sys.argv[1:]:
    laid, turns, since, first, last, ahead, cuts = {}, [], None, None, 0.0, [], []
    frames, windows = {job: [] for _, job in JOBS}, {job: [] for _, job in JOBS}
    for line in open(path, errors='replace'):
        m = STAMP.match(line)
        if not m:
            continue
        t = int(m[1]) * 3600 + int(m[2]) * 60 + int(m[3]) + int(m[4]) / 1e3
        if first is not None and t < first - 1:  # (a run over midnight)
            t += 86400
        for name, what in LAID:
            g = what.search(line)
            if g and name not in laid:
                laid[name] = g[1]
                if name == 'in all':
                    first = t
        first = t if first is None else first
        last = t
        for _, job in JOBS:
            g = HELD_UP[job].search(line) if LONG.search(line) else None
            if g and float(g[1]) >= 8:
                frames[job].append((t, float(g[1])))
            g = COST[job].search(line) if SPENT.search(line) else None
            if g:
                windows[job].append((t, float(g[1]), float(g[2])))
        if CUT.search(line):
            cuts.append(t)
        g = AHEAD.search(line)
        if g:
            ahead.append(g[1].strip())
        if BEGUN.search(line) or HELD.search(line):
            since = t
        g = TURN.search(line)
        if g:
            if since is not None:
                turns.append((since, t, g[1]))
            since = t
    print(f"{path.split('/')[-1]}: opening " + ', '.join(f"{n} {laid[n]} s" for n, _ in LAID if n in laid) + f"; " + '; '.join(f"{said_of} {said([x for _, x in frames[job]], last - (first or last))}" for said_of, job in JOBS if job == JOBS[0][1] or frames[job]))
    for name in dict.fromkeys(n for _, _, n in turns):
        mine = [(a, b) for a, b, n in turns if n == name]
        for said_of, job in JOBS:
            if job == JOBS[0][1] or windows[job]:
                print(f"    {name:<10} {said_of} {said([x for t, x in frames[job] if any(a <= t < b for a, b in mine)], sum(b - a for a, b in mine))}; in all {spent(windows[job], mine, cuts if job == GRASS else None)}")
    if ahead:
        print(f"    ahead: {len(ahead)} lines of it; the last: {ahead[-1]}")
