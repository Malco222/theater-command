#!/usr/bin/env python3
"""fightstart.py: does the picture stand still as a land fight begins? Read from any log of the game with its speed
lines (-TheaterSpeedLog): a test flight's, or a sitting Brian played himself (~/Library/Logs/TheaterCommand/Sessions).

Why (25 December 2026). The cure for the one-second freeze at a fight's start (tc.Speed.WarmField, row warmfield) was
judged on step runs of one battle, and on the night of 25 December that battle did not freeze with it or without. What
Brian meets is the first seconds of the fights he plays, so this reads exactly those, in every battle of every log it
is given. It needs no bill: only the game's own "Speed: a long frame" lines (one for each frame over 33 ms).

The freeze was the chip's programs (pipelines) made at the first sight of a kind of thing. So three moments of each
battle are judged, each the first of its kind:
  - THE FIGHT BEGINS: "the setup step closed; the clock runs" (a battle he commands), else the step player's
    "land-key enter: DID" (a step run); a battle with neither is judged from 2 s after its field opened. 10 s.
  - THE FIRST THING KNOCKED DOWN: the first "driven through so far" line (the game prints it as the first tree, shrub
    or fence falls, but never in a battle's first ten seconds: a count that early is said to be late). From half a
    second before it to 4 s after.
  - THE FILM'S FIRST CLOSE CUT: the first "the film cuts at" line that is not the opening's wide shot. To 3 s after.
A moment's verdict: A FREEZE (a frame of 200 ms or more, or three of 100 ms or more inside a second), A HITCH (a frame
of 100 ms or more), or SMOOTH. In a test flight the frames beside the test's own looks and stills are counted apart:
the photographer holds the game up himself. Whether the cure was on is read from "Land battle: the opening hung N
sheets". A table of all battles ends it. It judges nothing else and writes nothing.

    python3 -I fightstart.py <log> [<log> ...]        (a .gz log is read as it is)
"""
import gzip
import re
import sys

STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]\[\s*(\d+)\]')
LONG = re.compile(r'Speed: a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+), graphics chip ([\d.]+) ms\)(.*)')
OPENED = re.compile(r'Land battle: (\S+) opened: ')
ENDED = re.compile(r'Land battle: ended at')
CLOSED = 'the setup step closed; the clock runs'
ENTER = re.compile(r'Steps: \d+ \(line \d+\) land-key enter: DID')
HUNG = re.compile(r'Land battle: the opening hung (\d+) sheets and (\d+) fallen copies')
DOWN = re.compile(r'Land battle: driven through so far, battle (\d+) s: (\d+) trees and poles, (\d+) hedge shrubs and bushes, (\d+) fences and gates down')
FILM = re.compile(r'Land battle: the film cuts at ([\d.]+) s of battle: an? (\w+) shot')
STILL = re.compile(r'Land battle \(script\): still |Land battle: (?:the film|the general\'s view) has a still asked of it at ')
CLEAR = re.compile(r'EngineClearOut ([\d.]+)')

HITCH, FREEZE = 100, 200
# (a moment's name, seconds before its mark, seconds after)
BEGINS, FALLS, CUTS = 'the fight begins', 'the first thing knocked down', "the film's first close cut"
SPANS = {BEGINS: (0.5, 10.0), FALLS: (0.5, 4.0), CUTS: (0.3, 3.0)}
NO_SETUP = 2.0      # a battle with no setup step: its first frames are the field coming up, not the fight
WIDE = ('open', 'wide')     # the film's shots that show nothing near
COUNT_AFTER = 13.0  # the game's first count of things down comes no sooner than ten real seconds into a battle


def seconds(m):
    # (the day too, so that a sitting over midnight does not run backwards)
    return int(m.group(3)) * 86400 + int(m.group(4)) * 3600 + int(m.group(5)) * 60 + int(m.group(6)) + int(m.group(7)) / 1000.0


def lines_of(path):
    if path.endswith('.gz'):
        return gzip.open(path, 'rt', errors='replace')
    return open(path, errors='replace')


def read(path):
    """The battles of one log, each with its marks and its long frames."""
    battles = []
    now = None
    first = None
    stills = []
    with lines_of(path) as lines:
        for line in lines:
            m = STAMP.match(line)
            if not m:
                continue
            s = seconds(m)
            if first is None:
                first = s
            o = OPENED.search(line)
            if o:
                now = {'place': o.group(1), 'opened': s, 'began': None, 'how': None, 'ended': None, 'hung': None,
                       'down': None, 'cut': None, 'frames': [], 'last': s}
                battles.append(now)
                continue
            if now is None:
                continue
            now['last'] = s
            if ENDED.search(line):
                now['ended'] = s
                now = None
                continue
            if now['began'] is None and CLOSED in line:
                now['began'], now['how'] = s, 'the setup step closed'
            elif now['began'] is None and ENTER.search(line):
                now['began'], now['how'] = s, "the step player's Enter"
            h = HUNG.search(line)
            if h and now['hung'] is None:
                now['hung'] = (int(h.group(1)), int(h.group(2)))
            d = DOWN.search(line)
            if d and now['down'] is None:
                now['down'] = (s, '%d trees and poles, %d shrubs, %d fences' % (int(d.group(2)), int(d.group(3)), int(d.group(4))))
            c = FILM.search(line)
            if c and now['cut'] is None and c.group(2) not in WIDE:
                now['cut'] = (s, 'a %s shot' % c.group(2))
            if STILL.search(line):
                stills.append(s)
            g = LONG.search(line)
            if g:
                j = CLEAR.search(g.group(5))
                now['frames'].append({'s': s, 'ms': int(g.group(1)), 'game': float(g.group(2)), 'draw': float(g.group(3)), 'chip': float(g.group(4)),
                                      'look': 'beside the step player' in g.group(5), 'clear': float(j.group(1)) if j else 0.0})
    for b in battles:
        if b['began'] is None:
            b['began'], b['how'] = b['opened'] + NO_SETUP, 'no setup step: counted from %.0f s after the opening' % NO_SETUP
        for f in b['frames']:
            # (a still asked by the walk's script holds the game up for the frame that takes it)
            if not f['look'] and any(-0.05 <= f['s'] - t <= 0.45 for t in stills):
                f['look'] = True
    return {'path': path, 'first': first, 'battles': battles}


def told(frames):
    """Count, sum and worst of the frames of 100 ms or more, the test's own looks apart."""
    own = [f for f in frames if f['ms'] >= HITCH and not f['look']]
    looks = [f for f in frames if f['ms'] >= HITCH and f['look']]
    out = '%d frames of %d ms or more' % (len(own), HITCH)
    if own:
        out += ', %d ms together, the worst %d ms' % (sum(f['ms'] for f in own), max(f['ms'] for f in own))
    if looks:
        out += "; beside the test's own looks and stills %d more, %d ms together" % (len(looks), sum(f['ms'] for f in looks))
    return out


def verdict(frames):
    """(word, worst ms, ms of long frames) for one moment. The test's own looks count only where they stand in a row with the game's own."""
    own = sorted([f for f in frames if f['ms'] >= HITCH and not f['look']], key=lambda f: f['s'])
    every = sorted([f for f in frames if f['ms'] >= HITCH], key=lambda f: f['s'])
    row = False
    for i in range(len(every)):
        inside = [f for f in every[i:] if f['s'] - every[i]['s'] <= 1.0]
        # (three stills in a second are the photographer's: a row needs a frame that is the game's own)
        if len(inside) >= 3 and any(not f['look'] for f in inside):
            row = True
    total = sum(f['ms'] for f in own)
    if own and (row or any(f['ms'] >= FREEZE for f in own)):
        return 'A FREEZE', max(f['ms'] for f in own), total
    if own:
        return 'A HITCH', max(f['ms'] for f in own), total
    return 'SMOOTH', 0, 0


def moments(b):
    """The battle's first moments that the log holds: (name, mark s, what it was)."""
    out = [(BEGINS, b['began'], b['how'])]
    if b['down'] is not None:
        late = b['down'][0] - b['opened'] < COUNT_AFTER
        out.append((FALLS, b['down'][0], b['down'][1] + ("; THE GAME'S FIRST COUNT, which waits for a battle's tenth second: they may have fallen earlier" if late else '')))
    if b['cut'] is not None:
        out.append((CUTS, b['cut'][0], b['cut'][1]))
    return out


def show(run):
    rows = []
    name = run['path'].rsplit('/', 1)[-1]
    print('The first moments of each land fight, %s:' % name)
    if not run['battles']:
        print('  no land battle opened in this log')
        return rows
    for b in run['battles']:
        end = b['ended'] if b['ended'] is not None else b['last']
        cure = 'the cure ON (%d sheets and %d fallen copies hung at the opening)' % b['hung'] if b['hung'] else 'the cure off (nothing hung at the opening)'
        print('  %s: opened %.0f s into the log, %s%s' % (b['place'], b['opened'] - run['first'], cure,
                                                        '' if b['ended'] is not None else '; THE LOG ENDS INSIDE THE BATTLE'))
        up = [f for f in b['frames'] if b['opened'] <= f['s'] < b['began'] - SPANS[BEGINS][0]]
        print('    as the field came up and stood (%.0f s): %s' % (max(0.0, b['began'] - SPANS[BEGINS][0] - b['opened']), told(up)))
        words = {}
        judged = []
        for (what, mark, how) in moments(b):
            before, after = SPANS[what]
            inside = [f for f in b['frames'] if mark - before <= f['s'] < min(mark + after, end + 0.001)]
            judged += inside
            word, worst, total = verdict(inside)
            words[what] = (word, worst, total)
            # (the verdict first: the night's script shows only a line's beginning)
            print('    %s: %s%s, %.1f s after the field opened (%s), judged for %.0f s: %s' % (
                what.upper(), word, '' if word == 'SMOOTH' else ' (%d ms the worst)' % worst, mark - b['opened'], how, after, told(inside)))
            for f in sorted([f for f in inside if f['ms'] >= HITCH], key=lambda f: f['s'])[:8]:
                print('        %5.2f s: %4d ms (game %.0f, draw %.0f, chip %.0f)%s%s' % (
                    f['s'] - mark, f['ms'], f['game'], f['draw'], f['chip'],
                    " [beside the test's own look]" if f['look'] else '', " [the engine's clear-out %.0f ms]" % f['clear'] if f['clear'] >= 5.0 else ''))
        seen = set(id(f) for f in judged)
        rest = [f for f in b['frames'] if f['s'] >= b['began'] and f['s'] <= end + 0.001 and id(f) not in seen]
        print('    the rest of the battle (%.0f s): %s' % (max(0.0, end - b['began']), told(rest)))
        rows.append((name, b['place'], 'on' if b['hung'] else 'off', words))
    return rows


def cell(words, what):
    if what not in words:
        return '-'
    word, worst, _ = words[what]
    return 'smooth' if word == 'SMOOTH' else '%s %d' % ('FREEZE' if word == 'A FREEZE' else 'hitch', worst)


def main(argv):
    if len(argv) < 2:
        print(__doc__.strip())
        return 2
    rows = []
    shown = 0
    for path in argv[1:]:
        name = path.rsplit('/', 1)[-1]
        try:
            run = read(path)
        except (OSError, EOFError) as e:
            print('The first moments of each land fight, %s: NOT READ (%s)' % (name, getattr(e, 'strerror', None) or e))
            continue
        if run['first'] is None:
            print('The first moments of each land fight, %s: no stamped line in it' % name)
            continue
        if shown:
            print()
        shown += 1
        rows += show(run)
    if rows:
        print()
        print("All %d fights side by side (the worst frame in ms; long frames beside a test's own looks left out):" % len(rows))
        print('  %-34s %-20s %-5s %-13s %-13s %-13s' % ('log', 'battle', 'cure', 'fight begins', 'first down', 'first close cut'))
        for (name, place, cure, words) in rows:
            print('  %-34s %-20s %-5s %-13s %-13s %-13s' % (name[:34], place[:20], cure, cell(words, BEGINS), cell(words, FALLS), cell(words, CUTS)))
        for (label, key) in (('without the cure', 'off'), ('with the cure', 'on')):
            mine = [r for r in rows if r[2] == key]
            if mine:
                froze = sum(1 for r in mine if any(w[0] == 'A FREEZE' for w in r[3].values()))
                print('  %s: %d of %d fights froze at one of their first moments' % (label, froze, len(mine)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
