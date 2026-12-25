#!/usr/bin/env python3
"""ownside.py: one battle flown in Brian's own window beside the same battle in the timed test window.

  ownside.py <the own-window flight's log> [<the test-window flight's log>]

Every timed land flight up to 25 December 2026 used the test window (1441 by 878 pixels). Brian plays in a fine window
of 2881 by 1786, drawn at half its lines and filled out; sizes that go by the window's pixels, the lettering at every
pixel and the last doubling are dearer there, and no bill showed by how much. This reader sets the two side by side:
  the windows      each log's own "Window:" lines, and how often the picture's size was changed (tc.Speed.Size)
  by half minutes  from the battle's first line on: frames a second and the graphics chip's ms a frame, from the speed
                   log's five-second lines, each flight in its own column; a flight with timed turns in it
                   (-TheaterLookTime) has both settings' frames in these lines, which the reader says
  the whole fight  the same over the whole battle, and the share of five-second lines at 58 frames a second or over
  the turns        the game's own sums of its timed turns (Whole look timing), as they stand in the own-window log
  the men          the dressed men's lines summed: how many were drawn at each of the four sizes a frame, and the most
                   at the finer ones. The sizes go by the window's pixels, so his window draws more men finely than the
                   test window does from the same place: this line says how many
The Mac has no fan: two launches differ by its heat as well, so a difference under about 2 ms of the chip's time
between the columns says nothing. Nothing is written; it only reads.
"""
import os
import re
import sys

STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]')
FIVE = re.compile(r'Speed: [\d.]+ s, ([\d.]+) frames a second .*?game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms')
BATTLE = re.compile(r'LogTheater: (?:Display|Warning): (Land battle|Air battle|Sea battle|Air stage)[ (:]')
ENDED = re.compile(r'(Land battle|Air battle|Sea battle): ended at')


def seconds(m):
    return int(m.group(3)) * 86400 + int(m.group(4)) * 3600 + int(m.group(5)) * 60 + int(m.group(6)) + int(m.group(7)) / 1000.0


def read(path):
    run = {'name': os.path.basename(path), 'windows': [], 'sizes': 0, 'fives': [], 'turns': [], 'men': [], 'heat': [], 'battle': None, 'ended': None, 'timed': False}
    with open(path, errors='replace') as lines:
        for line in lines:
            m = STAMP.match(line)
            if not m:
                continue
            s = seconds(m)
            if 'LogTheater' in line and 'Window: ' in line:
                run['windows'].append(line.split('Window: ', 1)[1].strip()[:200])
            if 'Speed: the picture is drawn at' in line:
                run['sizes'] += 1
            if run['battle'] is None and BATTLE.search(line):
                run['battle'] = s
            if run['ended'] is None and ENDED.search(line):
                run['ended'] = s
            if 'Whole look timing: ' in line:
                run['timed'] = True
                if 'THE WHOLE BATTLE' in line or 'settings read' in line or 'no such setting' in line:
                    run['turns'].append(line.split('Whole look timing: ', 1)[1].strip()[:300])
            d = re.search(r'dressed men a frame, near to far: (\d+), (\d+), (\d+), (\d+)', line)
            if d:
                run['men'].append(tuple(int(d.group(k)) for k in (1, 2, 3, 4)))
            h = re.search(r'Speed: the machine: heat (\w+) \((\d) of 4\)', line)
            if h:
                run['heat'].append(int(h.group(2)))
            g = FIVE.search(line)
            if g and run['battle'] is not None and (run['ended'] is None or s <= run['ended']):
                run['fives'].append((s - run['battle'], float(g.group(1)), float(g.group(4)), float(g.group(2))))
    return run


def mean(v):
    return sum(v) / len(v) if v else float('nan')


def column(run, a, b):
    rows = [f for f in run['fives'] if a <= f[0] < b]
    return ('%5.1f %5.1f' % (mean([r[1] for r in rows]), mean([r[2] for r in rows]))) if rows else '    -     -'


def main(argv):
    paths = [a for a in argv[1:] if not a.startswith('-')]
    if not paths:
        print(__doc__)
        return 2
    runs = []
    for path in paths[:2]:
        if not os.path.exists(path):
            print('%s: not there' % path)
            continue
        runs.append(read(path))
    if not runs:
        return 1
    for run in runs:
        print(run['name'])
        for w in run['windows'][:3]:
            print('  window: %s' % w)
        print('  the picture\'s size changed %d times (tc.Speed.Size); heat levels met %s; %s' % (
            run['sizes'], ', '.join(str(h) for h in sorted(set(run['heat']))) or 'none said',
            'TIMED TURNS IN IT: its lines hold every setting\'s frames' if run['timed'] else 'no timed turns in it'))
        if run['battle'] is None:
            print('  NO BATTLE IN IT')
    last = max([f[0] for run in runs for f in run['fives']], default=0.0)
    print('by half minutes from the battle\'s first line: frames a second and the chip\'s ms a frame')
    print('  %-12s %s' % ('', '   '.join('%-22s' % run['name'][:22] for run in runs)))
    t = 0.0
    while t < last:
        print('  %4.0f-%-4.0f s  %s' % (t, t + 30.0, '              '.join(column(run, t, t + 30.0) for run in runs)))
        t += 30.0
    for run in runs:
        rates = [f[1] for f in run['fives']]
        if not rates:
            continue
        print('the whole fight, %s: %.1f frames a second, the chip %.1f ms a frame, the game thread %.1f; %d of %d five-second lines at 58 or over' % (
            run['name'], mean(rates), mean([f[2] for f in run['fives']]), mean([f[3] for f in run['fives']]), sum(1 for r in rates if r >= 58.0), len(rates)))
    if len(runs) == 2 and runs[0]['fives'] and runs[1]['fives']:
        d = mean([f[2] for f in runs[0]['fives']]) - mean([f[2] for f in runs[1]['fives']])
        print('the first against the second: the chip %+.1f ms a frame, %+.1f frames a second%s' % (
            d, mean([f[1] for f in runs[0]['fives']]) - mean([f[1] for f in runs[1]['fives']]),
            ' (under 2 ms: within what the Mac\'s heat alone does between two launches)' if abs(d) < 2.0 else ''))
    for run in runs:
        for line in run['turns'][:8]:
            print('  %s: %s' % (run['name'][:22], line))
        if run['men']:
            men = run['men']
            print('  %s: the dressed men a frame, near to far, over %d lines of the log: %.1f, %.1f, %.1f, %.1f; the most in one line at the two finer sizes %d, at the third %d' % (
                run['name'][:22], len(men), mean([m[0] for m in men]), mean([m[1] for m in men]), mean([m[2] for m in men]), mean([m[3] for m in men]),
                max(m[0] + m[1] for m in men), max(m[2] for m in men)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
