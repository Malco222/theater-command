#!/usr/bin/env python3
"""settle.py: what laying a land battle and settling its torn ground cost, read out of the game's speed logs.

  settle.py log [log ...]      one line a log, and under a log whose settings took turns one line a setting

For tc.Speed.StraightMesh (24 December): a battle's still meshes handed straight to the drawing buffers and not through
Unreal's editing format. "opening" is what the log says of the field as it is laid: the ground's meshes, the things'
(trees, hedges, houses, clutter), all of it, and the men. "settling" is the frames too long for 60 a second in which a
settled piece of torn ground took 8 ms or more (SettleTorn): how many, how many a minute, their mean and their worst.
Seen in the night of 24 December, as built, on a cool Mac: opening 1.54 s, 2.29 s, 3.92 s; settling 81 frames, 20.8 ms.
Nothing is written; it only reads.
"""
import re
import sys

STAMP = re.compile(r'^\[[\d.]+-(\d+)\.(\d+)\.(\d+):(\d+)\]')
LAID = (('ground', re.compile(r'Land battle: the ground \(GS8\):.* in ([\d.]+) s;')), ('things', re.compile(r"Land battle: the ground's things:.*made in ([\d.]+) s")),
        ('in all', re.compile(r'opened: the ground built in [\d.]+ s and laid in ([\d.]+) s')), ('men', re.compile(r'opened: .*the men in ([\d.]+) s')))
JOB = re.compile(r'Speed: a long frame, \d+ ms .*?LandSettleTorn ([\d.]+)')
BEGUN = re.compile(r'Whole look timing: begun, ')
HELD = re.compile(r'Whole look timing: view \d+ (held|let go)')
TURN = re.compile(r'Whole look timing: window \d+, (.+?): [\d.]+ frames a second')


def said(ms, secs):
    if not ms:
        return f"none in {secs:.0f} s"
    return f"{len(ms)} in {secs:.0f} s ({60 * len(ms) / max(secs, 1):.1f} a minute), mean {sum(ms) / len(ms):.1f} ms, worst {max(ms):.1f}"


for path in sys.argv[1:]:
    laid, frames, turns, since, first, last = {}, [], [], None, None, 0.0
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
        g = JOB.search(line)
        if g and float(g[1]) >= 8:
            frames.append((t, float(g[1])))
        if BEGUN.search(line) or HELD.search(line):
            since = t
        g = TURN.search(line)
        if g:
            if since is not None:
                turns.append((since, t, g[1]))
            since = t
    print(f"{path.split('/')[-1]}: opening " + ', '.join(f"{n} {laid[n]} s" for n, _ in LAID if n in laid) + f"; settling {said([x for _, x in frames], last - (first or last))}")
    for name in dict.fromkeys(n for _, _, n in turns):
        mine = [(a, b) for a, b, n in turns if n == name]
        print(f"    {name:<10} settling {said([x for t, x in frames if any(a <= t < b for a, b in mine)], sum(b - a for a, b in mine))}")
