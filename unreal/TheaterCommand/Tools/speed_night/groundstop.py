#!/usr/bin/env python3
"""groundstop.py: how long the picture stands still while the fine ground of a new part of the world is modelled.

Why (25 December 2026). On the whole-world map the MacBook Air's logs of the night of 24 December show the picture
standing still for about 2 s as the map first appears, about 3 s more just after a war opens, and 1 to 3 s when the eye
goes to a part of the world it has not seen: 58 stops in 50 flights, the draw thread waiting each time and nothing else
at work but the modelling of one or two fine sheets. A stop ends 0.1 to 0.2 s after its sheets are done. The engine has
four worker threads on that Mac (the log names two of either kind), a sheet's loops spread over all of them, and what the
draw thread needs from a worker the first time it draws something new waits in the queue behind them. That is read from
the times alone. This flight proves it or not: tc.Speed.QuietModel is in the game already and says where a sheet is
modelled (0 on all the workers, 3 on a thread of its own, 2 on the workers at the background's priority, 1 on one worker).

    python3 -I groundstop.py <folder> <flight>=<what it flew with> [<flight>=<...> ...]

The folder holds <flight>.log and <flight>.steps.jsonl of each. For every flight: how long the draw thread stood while
ground was being modelled (every frame of over 250 ms), how many sheets were modelled and how long one took, and how long
the ground was in coming at every place looked at. The first flight is the one the others are set beside.
"""
import json
import os
import re
import sys

LINE = re.compile(r'^\[\d{4}\.\d\d\.\d\d-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]')
LONG = re.compile(r'Speed: a long frame, \d+ ms \(game ([\d.]+), draw ([\d.]+)')
MADE = re.compile(r'fine sheet (-?\d+,-?\d+) was modelled in ([\d.]+) s')
RATE = re.compile(r'Speed: ([\d.]+) s, ([\d.]+) frames a second')
STEP = re.compile(r'Steps: (\d+) \(line \d+\) ')
BEGUN = 'steps to play from'
SET = re.compile(r'Speed: tc\.Speed\.QuietModel set to (\d)')
STOOD = 250.0  # (ms: a draw frame longer than this counts as the picture standing still)


def clock(line):
    m = LINE.match(line)
    return int(m[1]) * 3600 + int(m[2]) * 60 + int(m[3]) + int(m[4]) / 1000.0 if m else None


def flight(folder, name):
    """What one flight's log and steps say; None without its log."""
    path = os.path.join(folder, name + '.log')
    if not os.path.exists(path):
        return None
    out = {'stops': [], 'sheets': [], 'steps': [], 'set': 0, 'last': 0, 'frames': 0.0, 'seconds': 0.0}
    at = 'as the map appears'
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if BEGUN in line:
                at = 1
            m = LONG.search(line)
            if m and float(m[2]) > STOOD and '[beside the step player' not in line:
                out['stops'].append({'end': clock(line), 'ms': float(m[2]), 'step': at})
            m = MADE.search(line)
            if m:
                out['sheets'].append({'end': clock(line), 'key': m[1], 's': float(m[2])})
            m = STEP.search(line)
            if m:  # (the line stands at the step's end)
                out['last'] = int(m[1])
                at = out['last'] + 1
            m = RATE.search(line)
            if m and at != 'as the map appears':
                out['seconds'] += float(m[1])
                out['frames'] += float(m[1]) * float(m[2])
            m = SET.search(line)
            if m:
                out['set'] = int(m[1])
    told = os.path.join(folder, name + '.steps.jsonl')
    if os.path.exists(told):
        with open(told, encoding='utf-8', errors='replace') as f:
            for line in f:
                try:
                    out['steps'].append(json.loads(line))
                except ValueError:  # (a flight cut short leaves half a line)
                    continue
    # A stop is the modelling's when a sheet was at work through most of it (a sheet's line is written by the game
    # thread's next frame, so just after the stop it may have caused).
    for stop in out['stops']:
        began = stop['end'] - stop['ms'] / 1000.0
        over = [min(stop['end'], s['end']) - max(began, s['end'] - s['s'] - 0.3) for s in out['sheets']]
        stop['ground'] = bool(over) and max(over) > 0.6 * stop['ms'] / 1000.0
    return out


def main():
    if len(sys.argv) < 3 or '=' not in sys.argv[2]:
        sys.exit(__doc__)
    flown = []
    for word in sys.argv[2:]:
        name, _, label = word.partition('=')
        one = flight(sys.argv[1], name)
        if one is None:
            print('    %s: no log, not flown' % name)
        else:
            flown.append((label or name, one))
            asked = re.search(r'QuietModel=(\d)', label)
            if int(asked[1] if asked else 0) != one['set']:
                print('    %s: ITS LOG SAYS QuietModel %d, not what it was to fly with' % (name, one['set']))
    if not flown:
        return 1
    print('    %-32s %9s %7s %8s %9s %9s %8s' % ('fine ground modelled', 'stood s', 'stops', 'longest', 'sheets', 's a sheet', 'fps'))
    for label, one in flown:
        mine = [s for s in one['stops'] if s['ground']]
        sheets = [s['s'] for s in one['sheets']]
        print('    %-32s %9.1f %7d %8.1f %9d %9s %8s' % (label, sum(s['ms'] for s in mine) / 1000.0, len(mine), max((s['ms'] for s in mine), default=0.0) / 1000.0, len(sheets),
            '%.1f' % (sum(sheets) / len(sheets)) if sheets else '-', '%.1f' % (one['frames'] / one['seconds']) if one['seconds'] else '-'))
    print('    where it stood, ms: at the map\'s first pictures / in step 1 / 2 / 3 ... (a dot: no stop there)')
    count = max(one['last'] for _, one in flown)
    for label, one in flown:
        cells = []
        for where in ['as the map appears'] + list(range(1, count + 1)):
            here = sum(s['ms'] for s in one['stops'] if s['ground'] and s['step'] == where)
            cells.append('%5.0f' % here if here else '    .')
        print('      %-30s %s' % (label, ' '.join(cells)))
    print('    how long the ground was in coming, s from the step\'s press until it stood, step by step')
    for label, one in flown:
        by = {s.get('n'): s for s in one['steps']}
        print('      %-30s %s' % (label, ' '.join('%5.1f' % (by[n]['settled_ms'] / 1000.0) if n in by and by[n].get('settled_ms') is not None else '    -' for n in range(1, count + 1))))
    other = [(label, s) for label, one in flown for s in one['stops'] if not s['ground']]
    for label, s in other[:6]:
        print('    a stop with no ground being modelled, %s: %.0f ms, %s' % (label, s['ms'], s['step'] if isinstance(s['step'], str) else 'in step %d' % s['step']))
    was = sum(s['ms'] for s in flown[0][1]['stops'] if s['ground']) / 1000.0
    if was < 1.0:
        print('    THE STOPS DID NOT COME AS BUILT EITHER: nothing is said about the ways of modelling')
    else:
        for label, one in flown[1:]:
            now = sum(s['ms'] for s in one['stops'] if s['ground']) / 1000.0
            if now < 0.25 * was:
                print('    %s: THE STOPS ARE GONE (%.1f s of %.1f): it was the workers the draw thread waited for' % (label, now, was))
            elif now < 0.75 * was:
                print('    %s: fewer stops (%.1f s of %.1f)' % (label, now, was))
            else:
                print('    %s: the stops stay (%.1f s of %.1f)' % (label, now, was))
    return 0


if __name__ == '__main__':
    sys.exit(main())
