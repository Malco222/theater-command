#!/usr/bin/env python3
"""bordersquares.py: the stop of a frame as a province falls, and what the borders in squares cost while the map stands still.

Why (26 December 2026). On the whole world one province that changes hands lays two or three of the three kinds of border
line again, and all their 469,082 points are turned over for the graphics chip: frames of 89 to 105 ms in the Mac's log
of 24 December, BuildBorders 24 to 36 of them and StillModelHandOver 21 to 36. The whole-game thread's
tc.Speed.BordersSquares (0 as it comes, 1 to try) keeps the lines in squares of country and lays only the squares near
the province. Its price is more draws: some 65 for 6 with the whole table in the picture.

The flight (borders-squares.steps.txt) opens one war four times in ONE launch, the switch 0, 1, 1, 0 by a step, and plays
two months each time. This reader cuts the log at the game's own line
    Speed: tc.Speed.BordersSquares set to V, was W (a step of the step player)
and reads, in each block, once the war stands open:
    Borders: N frontier edges, M region edges                            the borders were laid, in the frame of that line
    Borders in squares: N provinces changed hands or shade, A of B sections laid again, P points          (at 1 only)
    Speed: a long frame, N ms (game G, ...); its jobs in ms ...: ..., StillModelHandOver 35.6, BuildBorders 33.8, ...
    Speed: still models of that frame by kind, the most points first: Borders 1 (469082 points), OverSeam 1 (...), ...
A long frame is told one frame after it, so it is the laying's where its number is the next one. A laying with none was
in a frame that was no stop at all (33 ms at most, and no single job over 20).

The view held still (several looks at one place in a row) is taken from the five seconds' lines that lie wholly inside a
stretch, with the borders and without them (tc.Speed.ProbeHide=Borders), at tc.Speed.MapRuns 0 and at 1: what the
borders cost the draw thread and the chip, each block by itself, so the Mac's heat is left out.

After those two months each block may end two more, November and December 1943, one with the whole-game thread's other
switch, tc.Speed.RestSpread (0 as it comes; 2 here), and one without, the other way round in every second block, the
second with its tour:
    A month laid on the table, tc.Speed.RestSpread V: the rest of the table in N frames, the longest M ms (the haze 43); all of it F frames, T ms: 88 (...), ...
What stands after the first step of that switch is in no figure of the borders'. Each month is set beside itself: the
longest frame in which any of the rest was laid, whatever else that frame did, and how long all of it took. The camera's
stops in the enemy's month say the same in a line of their own ("A stop of the tour laid on the table, ..."; since that
thread's 28c8a40ab). A stop's whole war is one frame at 0, so there the longest frame of all is set beside itself.
The frame in which the month's borders are drawn is none of the rest's and is left to them ("76 (the borders 60)"; since
that thread's 553b576e1, at 0 as well): it is told for itself, by the way the borders were laid in that block, since it
is what can still be a stop once the rest is in parts. An older game puts a part of the rest beside them, or names none.

    python3 -I bordersquares.py <the launch's log, .gz or not>

SPARES where every twin with the switch is under every twin without it; NOT TO BE TOLD where they overlap. NO READING
where no step set the switch, it did not hold, or no borders were laid after a war had opened both ways.
"""
import importlib.util
import os
import re
import statistics as st
import sys

SWITCH = 'tc.Speed.BordersSquares'
LAID = re.compile(r'LogTheater: (?:Display: )?Borders: (\d+) frontier edges, (\d+) region edges')
SQUARES = re.compile(r'Borders in squares: (\d+) provinces changed hands or shade, (\d+) of (\d+) sections laid again, (\d+) points')
KINDS = re.compile(r'Speed: still models of that frame by kind, the most points first: (.*)$')
KIND = re.compile(r'(\w+) (\d+) \((\d+) points\)')
RUNSET = re.compile(r'Speed: tc\.Speed\.MapRuns set to (\S+), was (\S+) \(a step of the step player\)')
RESTSET = re.compile(r'Speed: tc\.Speed\.RestSpread set to (\S+), was (\S+) \(a step of the step player\)')
MONTH = re.compile(r'A month laid on the table, tc\.Speed\.RestSpread (\d+): the rest of the table in (\d+) frames, the longest (\d+) ms \((.*?) (\d+)\); all of it (\d+) frames, (\d+) ms')
TOUR = re.compile(r'A stop of the tour laid on the table, tc\.Speed\.RestSpread (\d+): .*?; all of it (\d+) frames, (\d+) ms: (.*)$')
TOOK = re.compile(r'(?:^|, )(\d+) \(')
DRAWN = re.compile(r'(?:^|, |: )(\d+) \(the borders (\d+)\)')
OWN_JOBS = ('BuildBorders', 'StillModelHandOver')    # (the laying and the hand-over; the second also has the month's trees and towns)
STOP_MS = 50.0    # (a frame that is seen as a stop: three pictures' time)
SHOWS = 0.3       # (ms a frame of the draw thread from which the squares' draws are worth larger squares)


def beside(name):
    """Another reader of this folder, whose reading of the game's lines is used here too."""
    spec = importlib.util.spec_from_file_location(name, os.path.join(os.path.dirname(os.path.abspath(__file__)), name + '.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


P = beside('piecesspread')
P.for_switch(SWITCH)


def lines(path):
    """[(seconds, the frame's number as the log counts it, text)] of the log's dated lines."""
    out = []
    with (P.gzip.open if path.endswith('.gz') else open)(path, 'rt', encoding='utf-8', errors='replace') as f:
        for line in f:
            m = P.HEAD.match(line)
            if m:
                out.append((P.datetime.strptime(m[1], '%Y.%m.%d-%H.%M.%S').timestamp() + int(m[2]) / 1e3, int(m[3]), m[4].rstrip()))
    return out


def new_block(way):
    return dict(way=way, open=False, layings=[], rest=[], still={}, hid=0, months=0, turned=False, tail=[], tour=[])


def read(path):
    blocks, look, runs, hiding, laid_long = [new_block(None)], None, 0.0, False, None
    for t, number, text in lines(path):
        b = blocks[-1]
        m = P.LAUNCH.search(text)
        if m and len(blocks) == 1 and b['way'] is None:
            b['way'] = P.number(m[1])
            continue
        m = P.SET.search(text)
        if m:
            blocks.append(new_block(P.number(m[1])))
            look, laid_long = None, None
            continue
        m = RUNSET.search(text)
        if m:
            runs, look = P.number(m[1]), None
            continue
        m = P.HIDE.search(text)
        if m:
            hiding, look = bool(m[1].strip()), None
            continue
        m = P.HID.search(text)
        if m:
            b['hid'] = max(b['hid'], int(m[2]))
            continue
        m = P.STEP.search(text)
        if m:
            # (a step's line is written when the step is done: from a load's on the war stands open)
            if m[2] == 'load':
                b['open'] = True
            if m[2] == 'look-at' and look is not None and look['place'] == m[3]:
                b['still'].setdefault((1 if runs else 0, hiding), []).extend(w for w in look['pending'] if w['t'] - w['secs'] >= look['since'])
                look['pending'] = []
            else:
                look = dict(place=m[3], since=t, pending=[]) if m[2] == 'look-at' else None
            continue
        m = RESTSET.search(text)
        if m:
            b['turned'], laid_long = True, None
            continue
        m = MONTH.search(text)
        if m:
            if b['turned']:
                b['tail'].append(dict(way=int(m[1]), frames=int(m[2]), longest=float(m[3]), part=m[4], all_ms=float(m[7]),
                                      borders=[(float(d[1]), float(d[2])) for d in DRAWN.finditer(text, m.end())]))
            continue
        m = TOUR.search(text)
        if m:
            if b['turned']:
                # (a stop comes before the line of its month's end: it is of the month that is not told yet)
                b['tour'].append(dict(month=len(b['tail']), way=int(m[1]), longest=max([float(ms) for ms in TOOK.findall(m[4])] or [float(m[3])]), all_ms=float(m[3])))
            continue
        m = P.FRAMES.search(text)
        if m:
            if look is not None:
                look['pending'].append(dict(t=t, secs=float(m[1]), draw=float(m[5]), chip=float(m[6]), game=float(m[4])))
            continue
        if P.ENDED.search(text):
            b['months'] += not b['turned']
            continue
        m = LAID.search(text)
        if m:
            laid_long = None
            if b['open'] and not b['turned']:
                b['layings'].append(dict(t=t, number=number, squares=None, frame=None, points=None))
            continue
        m = SQUARES.search(text)
        if m:
            if b['layings'] and t - b['layings'][-1]['t'] < 1.0:
                b['layings'][-1]['squares'] = tuple(int(g) for g in m.groups())
            continue
        m = P.LONG.search(text)
        if m:
            jobs = {j[1]: float(j[2]) for j in P.JOB.finditer(m[4])}
            laid_long = None
            last = b['layings'][-1] if b['layings'] else None
            if last and last['frame'] is None and (number - last['number']) % 1000 == 1 and t - last['t'] < 2.0:
                last['frame'] = dict(ms=max(float(m[1]), float(m[2])), jobs=jobs)
                laid_long = last
            if b['open'] and not b['turned'] and jobs.get('ShowWarRest', 0.0) >= 1.0:
                b['rest'].append((jobs['ShowWarRest'], float(m[2])))
            continue
        m = KINDS.search(text)
        if m and laid_long is not None:
            laid_long['points'] = sum(int(k[3]) for k in KIND.finditer(m[1]) if k[1] in ('Borders', 'OverSeam'))
            laid_long = None
    return blocks


def own(laying):
    """The ms of a laying's frame that are the borders' (their laying, and the hand-over of every still model in it)."""
    return 0.0 if laying['frame'] is None else sum(laying['frame']['jobs'].get(job, 0.0) for job in OWN_JOBS)


def say_block(b):
    found = b['layings']
    print('   block %d, the switch at %g: %d months ended, the borders laid %d time%s after the war had opened' % (b['n'], b['way'], b['months'], len(found), '' if len(found) == 1 else 's'))
    stops = [l for l in found if l['frame'] and l['frame']['ms'] >= STOP_MS]
    long = [l for l in found if l['frame']]
    if found:
        print('      in %d of them the frame was a stop of %g ms or more%s; %d in a frame of 33 ms or less' % (
            len(stops), STOP_MS, '' if not stops else ' (%s)' % ', '.join('%.0f' % l['frame']['ms'] for l in stops[:12]), len(found) - len(long)))
        print('      the laying and the hand-over in it, ms: %s' % ', '.join('%.0f+%.0f' % tuple(l['frame']['jobs'].get(j, 0.0) for j in OWN_JOBS) if l['frame'] else 'no long frame' for l in found[:12]))
    told = [l['squares'] for l in found if l['squares']]
    if told:
        print('      by squares: %s provinces changed, %s of %d sections laid again, %s points (the middle laying: %d)' % (
            span([s[0] for s in told]), span([s[1] for s in told]), told[0][2], span([s[3] for s in told]), st.median(s[3] for s in told)))
    points = [l['points'] for l in found if l['points'] is not None]
    if points:
        print('      points of borders and copies over the seam handed to the chip in those long frames: %s' % span(points))
    if b['rest']:
        print('      (beside them, the month\'s last step, ShowWarRest: %s ms)' % ', '.join('%.0f in a frame of %.0f' % r for r in b['rest'][:6]))
    for runs in (0, 1):
        shown, bare = b['still'].get((runs, False), []), b['still'].get((runs, True), [])
        if shown or bare:
            print('      the view held still, tc.Speed.MapRuns %d: draw thread %s ms a frame with the borders (%d lines), %s without (%d); chip %s and %s' % (
                runs, mean(shown, 'draw'), len(shown), mean(bare, 'draw'), len(bare), mean(shown, 'chip'), mean(bare, 'chip')))


def span(values):
    return '%d' % values[0] if min(values) == max(values) else '%d to %d' % (min(values), max(values))


def mean(windows, key):
    return '%.2f' % P.chip(windows, key) if windows else 'no line'


def standing(off, on):
    """What the borders cost while nothing changes, by hiding them, and what the squares add to it."""
    if any(b['hid'] == 0 for b in off + on):
        print('== WHILE THE MAP STANDS STILL: NO PRICE, the probe hid no part in block %s' % ', '.join(str(n) for n in sorted(b['n'] for b in off + on if b['hid'] == 0)))
        return
    for runs in (0, 1):
        for what, key in (('the draw thread', 'draw'), ('the graphics chip', 'chip')):
            cost = [[P.chip(b['still'][runs, False], key) - P.chip(b['still'][runs, True], key) for b in some if b['still'].get((runs, False)) and b['still'].get((runs, True))] for some in (off, on)]
            if not cost[0] or not cost[1]:
                if key == 'draw':
                    print('== WHILE THE MAP STANDS STILL, tc.Speed.MapRuns %d: not held both ways: not told' % runs)
                break
            more = st.mean(cost[1]) - st.mean(cost[0])
            apart = min(cost[1]) > max(cost[0])
            print('%s the borders cost %s %s ms a frame at 0, %s at 1: %s' % ('== WHILE THE MAP STANDS STILL, tc.Speed.MapRuns %d:' % runs if key == 'draw' else '      and', what, P.both(cost[0], '%.2f'), P.both(cost[1], '%.2f'), P.told(cost[0], cost[1], '%.2f')))
            if key == 'draw':
                print('      %s' % ('THE SQUARES\' DRAWS SHOW (%.2f ms a frame, %g is the bar): larger squares, one number in SquareBorderEdges' % (more, SHOWS) if apart and more >= SHOWS else
                                    'under the bar of %g ms a frame%s' % (SHOWS, '' if apart or more < SHOWS else ' in no way that can be told: the blocks overlap, though their means are %.2f apart' % more)))


def parts(blocks):
    """The rest of the table after a month's end, in one frame or in parts: the same month each way, block beside block."""
    if not any(b['turned'] for b in blocks):
        return
    head = '== THE REST OF THE TABLE AFTER A MONTH\'S END, IN ONE FRAME OR IN PARTS (tc.Speed.RestSpread)'
    laid = [m for b in blocks for m in b['tail']]
    if not any(m['way'] for m in laid) or all(m['way'] for m in laid):
        print(head + ': NO READING: %s' % ('no month was laid after the switch was set' if not laid else 'the switch did not hold both ways'))
        return
    print(head)
    better, all_told, value = 0, 0, max(m['way'] for m in laid)
    for k in range(max(len(b['tail']) for b in blocks)):
        both = [[b['tail'][k] for b in blocks if len(b['tail']) > k and (b['tail'][k]['way'] > 0) == bool(way)] for way in (0, 1)]
        for way, some in enumerate(both):
            for m in some:
                print('   month %d at %d: %d frames, the longest %.0f ms (%s), all of the month\'s picture %.0f ms' % (k + 1, m['way'], m['frames'], m['longest'], m['part'], m['all_ms']))
        if both[0] and both[1]:
            long, whole = [[m['longest'] for m in some] for some in both], [[m['all_ms'] for m in some] for some in both]
            print('   month %d, the longest frame: %s ms at 0, %s at %d: %s; the whole picture %s at 0, %s at %d' % (
                k + 1, P.both(long[0]), P.both(long[1]), value, P.told(long[0], long[1]), P.both(whole[0]), P.both(whole[1]), value))
            all_told += 1
            better += max(long[1]) < min(long[0])
    longest = [max(m['longest'] for m in laid if (m['way'] > 0) == bool(way)) for way in (0, 1)]
    print('== THE STOP AFTER A MONTH\'S END: %s (the longest frame of any month %.0f ms at 0, %.0f at %d)' % (
        'NOT TO BE TOLD, no month was laid both ways' if not all_told else 'SHORTER IN EVERY MONTH, AND NONE OF %g ms IS LEFT' % STOP_MS if better == all_told and longest[1] < STOP_MS
        else 'SHORTER IN EVERY MONTH' if better == all_told else 'SHORTER IN %d OF %d MONTHS: look at the parts named above' % (better, all_told), longest[0], longest[1], value))
    borders_frame(blocks)


def borders_frame(blocks):
    """The frame of a month's end that is left to the borders: what still stands after the rest is in parts, by the way they are laid."""
    drawn = [[d for b in blocks if (b['way'] > 0) == bool(way) for m in b['tail'] for d in m['borders']] for way in (0, 1)]
    if not drawn[0] and not drawn[1]:
        print('   (the borders\' own frame has no name in those lines: a game without the whole-game thread\'s 553b576e1)')
        return
    said = ['%s ms at %d (the borders %s)' % (span([d[0] for d in some]), way, span([d[1] for d in some])) if some else 'not named at %d' % way for way, some in enumerate(drawn)]
    left = [max((d[0] for d in some), default=0.0) >= STOP_MS for some in drawn]
    print('== BESIDE IT, THE FRAME LEFT TO THE MONTH\'S BORDERS, by %s: %s%s' % (
        SWITCH, ', '.join(said), ': A STOP OF ITS OWN AT 0, AND NONE AT 1: the two switches belong together' if left[0] and drawn[1] and not left[1] else ''))


def tour(blocks):
    """The camera's stops in the enemy's month: the longest frame of each, the same month each way."""
    if not any(b['turned'] for b in blocks):
        return
    head = '== THE STOPS OF THE TOUR, EACH LAID IN ONE FRAME OR IN PARTS (tc.Speed.RestSpread 2)'
    found = [s for b in blocks for s in b['tour']]
    if not found:
        print(head + ': NOT TOLD: no stop has a line in the log (a game without the whole-game thread\'s 28c8a40ab, or no enemy was near)')
        return
    print(head)
    for month in sorted({s['month'] for s in found}):
        each = [[[s for s in b['tour'] if s['month'] == month and (s['way'] >= 2) == bool(way)] for b in blocks] for way in (0, 1)]
        each = [[some for some in blocks_of if some] for blocks_of in each]
        for way, blocks_of in enumerate(each):
            for some in blocks_of:
                print('   month %d at %d: %d stops, the longest frame of each %s ms, all of each %s ms' % (
                    month + 1, 2 * way, len(some), ', '.join('%.0f' % s['longest'] for s in some), ', '.join('%.0f' % s['all_ms'] for s in some)))
        if not each[0] or not each[1]:
            print('   month %d: NOT TO BE TOLD, its stops were not laid both ways' % (month + 1))
            continue
        middle = [[st.median(s['longest'] for s in some) for some in blocks_of] for blocks_of in each]
        print('   month %d, the longest frame of a stop, the middle one of each opening: %s ms at 0, %s at 2: %s' % (month + 1, P.both(middle[0]), P.both(middle[1]), P.told(middle[0], middle[1])))


def main(argv):
    if len(argv) != 1:
        print(__doc__)
        return 2
    head = '== THE STOP AS A PROVINCE FALLS, THE BORDERS LAID WHOLE OR BY SQUARES OF COUNTRY (%s)' % SWITCH
    blocks = read(argv[0])
    if len(blocks) == 1:
        print(head + ': NO READING: the log has no step that set the switch')
        return 0
    if blocks[0]['way'] is None:
        blocks[0]['way'] = 0.0
    if any(b['way'] is None for b in blocks):
        print(head + ': NO READING: a step set the switch to something that is no number')
        return 0
    for k, b in enumerate(blocks):
        b['n'] = k + 1
    off, on = [b for b in blocks if b['way'] <= 0.0], [b for b in blocks if b['way'] > 0.0]
    if not off or not on:
        print(head + ': NO READING: the switch did not hold both ways (%s)' % ', '.join('block %d at %g' % (b['n'], b['way']) for b in blocks))
        return 0
    print(head + ' (%s)' % ', '.join('block %d at %g' % (b['n'], b['way']) for b in blocks))
    for b in blocks:
        say_block(b)
    parts(blocks)
    tour(blocks)
    laid = [[b for b in some if b['layings']] for some in (off, on)]
    if not laid[0] or not laid[1]:
        print('== NO READING: no borders were laid after the war had opened at %s (no province fell, or the months did not end)' % ('0' if not laid[0] else '1'))
        return 0
    if not any(l['squares'] for b in on for l in b['layings']):
        print('== NO READING: THE SWITCH DID NOT REACH THE BORDERS: at 1 the log has no "Borders in squares" line (tc.Speed.BordersKept or tc.Speed.KeptHeights at 0, or a game without it)')
        return 0
    counts = [len(b['layings']) for b in blocks]
    if len(set(counts)) > 1:
        print('   (the borders were laid another number of times from block to block, %s: the middle laying of each is set side by side)' % ', '.join(str(c) for c in counts))
    middle = [[st.median(own(l) for l in b['layings']) for b in some] for some in laid]
    stops = [[sum(1 for l in b['layings'] if l['frame'] and l['frame']['ms'] >= STOP_MS) for b in some] for some in laid]
    print('== the borders\' own part of a laying (BuildBorders and the hand-over; none where the frame was no long one), the middle of each block: %s ms at 0, %s at 1: %s' % (
        P.both(middle[0], '%.0f'), P.both(middle[1], '%.0f'), P.told(middle[0], middle[1], '%.0f')))
    print('== STOPS OF %g ms OR MORE AS THE BORDERS ARE LAID, two months: %s at 0, %s at 1: %s' % (STOP_MS, P.both(stops[0], '%d'), P.both(stops[1], '%d'),
        'THEY ARE GONE' if max(stops[1]) == 0 and min(stops[0]) > 0 else 'NONE EITHER WAY' if max(stops[0] + stops[1]) == 0 else 'FEWER' if max(stops[1]) < min(stops[0]) else 'NO FEWER: look at what else those frames did'))
    standing(off, on)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
