#!/usr/bin/env python3
"""openwar.py: what quicker openings of a war and quicker buttons give, from two or three flights of one step file.

Why (25 December 2026). The whole-game thread built five switches, all 0 as they come: tc.Speed.PiecesTogether (the
models of a war's pieces read by several cores), tc.Speed.LandQuick (its rivers, bridges and railways laid by several),
tc.Speed.LandOnce (the same kept for the next war of a sitting), tc.Speed.HeightsOnce (the map's heights read once) and
tc.Speed.PressAside (a page's button answered on the rules' own thread). open_war/open-war.steps.txt opens four wars in
one sitting and presses nine buttons; the piece speed-openwar flies it as built, with the five on, and as built again.
The first flight and the third say how far two launches differ by themselves: a gain smaller than that is none.

    python3 -I openwar.py <folder> <flight as built> <flight with the switches> [<flight as built, again>]

The folder holds <flight>.log and <flight>.steps.jsonl of each. For every war opened: the frame it is laid in, the
longest of its step ("game" of the log's line on a long frame: the engine cuts the frame's own length at 400 ms), in it
LayOutWar, SculptedRead (the pieces' model files) and SetLand (rivers, bridges, railways), and the longest the draw
thread stood right after it, which none of the five switches touches (groundstop.py's matter). For every button: the
longest frame from the press on, which is how long the picture stood still, and how long until the page showed the
answer (steps.jsonl: fps_low, first_ms). Then what the switches said of themselves, and every step that went another way
with them than without.
"""
import json
import os
import re
import sys

LONG = re.compile(r'Speed: a long frame, \d+ ms \(game ([\d.]+), draw ([\d.]+)')
BEGUN = 'steps to play from'  # (the launch's own frames stand before this line and belong to no step)
STEP = re.compile(r'Steps: (\d+) \(line \d+\) ')
JOBS = ('LayOutWar', 'SculptedRead', 'SetLand')
SAID = (  # (what a switch says in the log when it does its work; the words are the game's own)
    ('tc.Speed.PiecesTogether', re.compile(r"Speed: (\d+) model files of the war's pieces read at once")),
    ('tc.Speed.LandOnce', re.compile(r'The land is the one on the table: its (\d+) rivers')),
    ('tc.Speed.HeightsOnce', re.compile(r"The map's heights are read once and kept")),
)


def flight(folder, name):
    """{'steps': [...], 'long': {step: {job: ms}}, 'said': {switch: how often}} of one flight; None without its log."""
    path = os.path.join(folder, name + '.log')
    if not os.path.exists(path):
        return None
    out = {'steps': [], 'long': {}, 'said': {}}
    told = os.path.join(folder, name + '.steps.jsonl')
    if os.path.exists(told):
        with open(told, encoding='utf-8', errors='replace') as f:
            for line in f:
                try:
                    out['steps'].append(json.loads(line))
                except ValueError:  # (a flight cut short leaves half a line)
                    continue
    worst = {}
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if BEGUN in line:
                worst = {}
            m = LONG.search(line)
            if m and float(m[1]) > worst.get('game', 0.0):
                worst = {'game': float(m[1]), 'draw': worst.get('draw', 0.0)}
                for job in JOBS:
                    n = re.search(r'\b%s ([\d.]+)' % job, line)
                    worst[job] = float(n[1]) if n else 0.0
            if m:
                worst['draw'] = max(worst.get('draw', 0.0), float(m[2]))
            m = STEP.search(line)
            if m:  # (the line stands at the step's end: the long frames since the one before are its own)
                out['long'][int(m[1])] = worst
                worst = {}
            for switch, words in SAID:
                if words.search(line):
                    out['said'][switch] = out['said'].get(switch, 0) + 1
    return out


def step(one, n):
    return next((s for s in one['steps'] if s.get('n') == n), None)


def ms(value):
    return '%6.0f' % value if value is not None else '     -'


def stood(s):
    """How long the picture stood still from the press on: the longest frame of the step, in ms."""
    return 1000.0 / s['fps_low'] if s and s.get('fps_low') else None


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    names = sys.argv[2:5]
    read = [flight(sys.argv[1], name) for name in names]
    if read[0] is None or read[1] is None:
        print('    the first two flights are not both there: nothing to set side by side')
        return 1
    flown = [(label, one) for label, one in zip(('as built', 'switched', 'as built'), read) if one is not None]
    wars = [s for s in flown[0][1]['steps'] if s.get('verb') == 'load'] or [s for s in flown[1][1]['steps'] if s.get('verb') == 'load']
    print('    %-29s%s' % ('the wars opened, in ms', '   '.join('%8s' % label for label, _ in flown)))
    for at, war in enumerate(wars):
        print('      %d. %s' % (at + 1, re.sub(r'\.json$', '', war['target'].split('/')[-1])))
        for job, words in (('game', 'the longest frame'), ('LayOutWar', 'laying the war'), ('SculptedRead', "its pieces' models"), ('SetLand', 'rivers and railways'), ('draw', 'the stop after it')):
            print('         %-22s %s' % (words, '   '.join('  ' + ms(one['long'].get(war['n'], {}).get(job)) for _, one in flown)))
    print('    the buttons, in ms: the picture stood still / until the page showed the answer')
    sums = [[] for _ in flown]
    for n in sorted({s['n'] for _, one in flown for s in one['steps'] if s.get('verb') == 'press'}):
        row = [step(one, n) for _, one in flown]
        named = next(s for s in row if s)
        print('      %-28s %s' % (named['target'][:28], '   '.join('%s /%s' % (ms(stood(s)), ms(s.get('first_ms') if s else None)) for s in row)))
        if all(s and s.get('verdict') == 'DID' for s in row):
            for k, s in enumerate(row):
                sums[k].append((stood(s), s.get('first_ms')))
    if sums[0]:
        print('      %-28s %s' % ('on average, %d that did' % len(sums[0]), '   '.join('%s /%s' % (ms(sum(a or 0 for a, _ in k) / len(k)), ms(sum(b or 0 for _, b in k) / len(k))) for k in sums)))
    said = flown[1][1]['said']
    print('    what the switches said of themselves: %s (LandQuick and PressAside say nothing: their figures do)'
        % '; '.join('%s %s' % (switch, '%d x' % said[switch] if switch in said else 'NOTHING: was it set?') for switch, _ in SAID))
    apart = 0
    for s in flown[1][1]['steps']:
        was = [step(one, s['n']) for label, one in flown if label == 'as built']
        verdicts = {w['verdict'] for w in was if w}
        if verdicts and s.get('verdict') not in verdicts:
            apart += 1
            print('    ANOTHER WAY WITH THE SWITCHES: step %d, %s %s: %s, as built %s' % (s['n'], s['verb'], s['target'], s['verdict'], ' and '.join(sorted(verdicts))))
    missing = [s for s in flown[0][1]['steps'] if s.get('verdict') == 'MISSING']
    for s in missing:
        print('    not found as built either: step %d, %s %s' % (s['n'], s['verb'], s['target']))
    looks = [s['n'] for s in flown[1][1]['steps'] if s.get('verb') == 'look-at' or s.get('verb') == 'press']
    print('    %s steps went the same way; to look at side by side: the pictures of steps %s' % ('ALL' if not apart else 'the other', ', '.join('%d' % n for n in looks)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
