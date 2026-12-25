#!/usr/bin/env python3
"""tidybill.py: what the engine's clear-out (Unreal's garbage collection) cost in a flight, and where it fell.

  tidybill.py <a flight's log> [<another> ...]

The game's speed log names every frame over 33 ms with its jobs, and the clear-out is one of them (EngineClearOut).
Today's rule (tc.Speed.TidyAside) asks for a clear-out behind any pause of a quarter of a second, wherever the eye is:
behind a battle's load that is hidden, but in a fight it makes a real stop longer (Mac, 24 December 2026: a stop of
266 ms followed at once by a frame of 247 ms, 229 of them the clear-out). tc.Speed.TidyBattle keeps it out of a
battle's fight. This reader says, for each log:
  the clear-outs   every long frame with a clear-out of 5 ms or more in it: the run's second, the battle's second, the
                   frame's ms, the clear-out's ms, and WHERE: "on the table" before a battle's first line, "opening"
                   until the battle's first clear-out is done (five seconds at the least, 45 at the most: the switch's
                   own rule), "IN THE FIGHT" after that and before the battle's end, "after" behind it
  the asks         how many were asked for behind a pause, how many pauses were left untaken (tc.Speed.TidyBattle), and
                   the switch's own lines (held off, let go, with the memory that had piled up meanwhile)
  IN THE FIGHT     their number, their sum and the worst, and the longest stop they lengthened (the pause before it and
                   the clear-out's own frame together)
Given two logs or more, a last table sets them side by side. A clear-out in a frame under 33 ms is not in the log and
not counted: that one nobody sees. Nothing is written; it only reads.
"""
import os
import re
import sys

STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]\[\s*(\d+)\]')
LONG = re.compile(r'Speed: a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+), graphics chip ([\d.]+) ms\)(.*)')
JOB = re.compile(r'EngineClearOut ([\d.]+)')
BATTLE = re.compile(r'LogTheater: (?:Display|Warning): (Land battle|Air battle|Sea battle|Air stage)[ (:]')
ENDED = re.compile(r'(Land battle|Air battle|Sea battle): ended at')
OPENING_LEAST, OPENING_MOST = 5.0, 45.0  # (TidyOpeningLeast and TidyOpeningMost in TheaterSpeed.cpp)


def seconds(m):
    # (the day too, so that a flight over midnight does not run backwards)
    return int(m.group(3)) * 86400 + int(m.group(4)) * 3600 + int(m.group(5)) * 60 + int(m.group(6)) + int(m.group(7)) / 1000.0


def read(path):
    first = None
    battle = None
    ended = None
    outs = []      # (run s, frame ms, clear-out ms, the long frame before it within 0.6 s or None)
    asks = []
    left = 0
    own = []
    last_long = None
    with open(path, errors='replace') as lines:
        for line in lines:
            m = STAMP.match(line)
            if not m:
                continue
            s = seconds(m)
            if first is None:
                first = s
            if battle is None and BATTLE.search(line):
                battle = s
            if ended is None and ENDED.search(line):
                ended = s
            if 'clear-out is asked for' in line:
                p = re.search(r'pause of (\d+) ms', line)
                asks.append((s, int(p.group(1)) if p else -1))
            elif 'is not taken for the engine' in line:
                left += 1
            elif '(tc.Speed.TidyBattle)' in line and 'Speed: the engine' in line:
                own.append((s, line.split('Speed: ', 1)[1].strip()[:230]))
            g = LONG.search(line)
            if g:
                j = JOB.search(g.group(5))
                ms = int(g.group(1))
                if j and float(j.group(1)) >= 5.0:
                    before = last_long if last_long and s - last_long[0] < 0.6 else None
                    outs.append((s, ms, float(j.group(1)), before))
                last_long = (s, ms)
    # (the opening ends with the battle's first clear-out that the log shows, as the switch's own rule has it; one in a
    # frame under 33 ms is not in the log, and the opening then counts to its most)
    opened = None
    if battle is not None:
        opened = battle + OPENING_MOST
        for (s, _, _, _) in outs:
            if battle <= s <= battle + OPENING_MOST:
                opened = max(s, battle + OPENING_LEAST)
                break
    return {'path': path, 'first': first, 'battle': battle, 'opened': opened, 'ended': ended, 'outs': outs, 'asks': asks, 'left': left, 'own': own}


def where(run, s):
    if run['battle'] is None or s < run['battle']:
        return 'on the table'
    if run['ended'] is not None and s > run['ended']:
        return 'after'
    return 'opening' if s <= run['opened'] else 'IN THE FIGHT'


def show(run):
    name = os.path.basename(run['path'])
    if run['first'] is None:
        print('%s: no stamped lines, not a game log' % name)
        return None
    print('%s' % name)
    if run['battle'] is None:
        print('  no battle in it: every clear-out is on the table')
    else:
        print('  the battle\'s first line %.0f s into the run%s' % (run['battle'] - run['first'],
              ', its end at %.0f s' % (run['ended'] - run['first']) if run['ended'] is not None else ', no end line (stopped at its limit)'))
    fight = []
    for (s, ms, out, before) in run['outs']:
        w = where(run, s)
        stop = ms + (before[1] if before else 0)
        if w == 'IN THE FIGHT':
            fight.append((out, ms, stop))
        print('  %6.1f s  %s  frame %4d ms, the clear-out %6.1f%s   %s' % (
            s - run['first'], ('battle %5.0f s' % (s - run['battle'])) if run['battle'] is not None and s >= run['battle'] else '              ',
            ms, out, (', behind a frame of %d ms: a stop of %d' % (before[1], stop)) if before else '', w))
    if not run['outs']:
        print('  no long frame has a clear-out of 5 ms or more in it')
    in_fight = sum(1 for (s, _) in run['asks'] if where(run, s) == 'IN THE FIGHT')
    print('  asked for behind a pause: %d times, %d of them in the fight; pauses left untaken (tc.Speed.TidyBattle): %d' % (len(run['asks']), in_fight, run['left']))
    for (s, text) in run['own']:
        print('  %6.1f s  %s' % (s - run['first'], text))
    total = sum(f[0] for f in fight)
    worst = max([f[0] for f in fight], default=0.0)
    stop = max([f[2] for f in fight], default=0)
    print('  IN THE FIGHT: %d clear-outs seen, %.0f ms in all, the worst %.0f ms, the longest stop with one in it %d ms' % (len(fight), total, worst, stop))
    return (name, len(fight), total, worst, stop, in_fight, run['left'], bool(run['own']))


def main(argv):
    paths = [a for a in argv[1:] if not a.startswith('-')]
    if not paths:
        print(__doc__)
        return 2
    rows = []
    for path in paths:
        if not os.path.exists(path):
            print('%s: not there' % path)
            continue
        row = show(read(path))
        if row:
            rows.append(row)
    if len(rows) > 1:
        print('side by side (clear-outs in the fight):')
        print('  %-34s %5s %8s %7s %9s %6s %6s  %s' % ('flight', 'seen', 'ms', 'worst', 'longest', 'asked', 'left', 'the switch'))
        for (name, n, total, worst, stop, asked, left, on) in rows:
            print('  %-34s %5d %8.0f %7.0f %9d %6d %6d  %s' % (name[:34], n, total, worst, stop, asked, left, 'tc.Speed.TidyBattle spoke' if on else 'as before'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
