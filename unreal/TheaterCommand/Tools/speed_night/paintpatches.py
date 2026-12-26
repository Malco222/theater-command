#!/usr/bin/env python3
"""paintpatches.py: what the campaign map's paint takes when provinces change hands and when the season turns, all of it in one box or patch by patch.

Why (26 December 2026). When ground changed hands the map's paint was made again in one box round all of it: a village in
Poland and one in China were all of Eurasia, measured, painted, sent to the graphics chip in three pictures and painted in
every fine sheet that lies in it. On the whole world, in the Mac's logs of 24 December: SetHolders 77 ms at the median and
175 at worst, and the season's stripes on occupied land (SeasonSnowPaint) 43 and 62. The whole-game thread's
tc.Speed.PaintPatches (ad89c53fb; 0 as it comes, 1 to try) paints and sends only the provinces that changed. Its price is
more and smaller boxes for the draw thread to take in: 88 for 55 where 17 provinces change hands, 194 for 66 at 40.

The flight is speed-borders (borders-squares.steps.txt): one war opened four times in ONE launch, September 1943 played with
its tour and October hurried, 17 and 18 provinces changing hands. The switch takes turns from month to month, so that each
month is laid twice each way, once with either kind of borders (tc.Speed.BordersSquares, whose reader is bordersquares.py).
This reader cuts the log at the game's own lines
    Speed: tc.Speed.PaintPatches set to V, was W (a step of the step player)
    Speed: tc.Speed.BordersSquares set to V, was W (a step of the step player)              (the war is opened again)
and reads in each month
    Holders: ground changed hands (...)                                                    the ground was laid, in the frame of that line
    Tour near him: stop N of M (...)                                                       (in the same frame: at a stop of the tour, else at the month's end)
    Speed: a long frame, N ms (game G, draw D, ...); its jobs in ms (...): ..., SetHolders 93.9, RepaintBeyond 52.9, ...
A long frame is told one frame after it. Not told are the frames of 33 ms and less with no job over 20: of a laying in one
of those the worst SetHolders of its five seconds stands here, from the line "Speed: ms a frame (jobs inside others ...)".
The draw thread works a frame or two behind, and the log does not say of which frame its ms are. So its ms in the four lines
from the laying's on are taken together (the ground, the season, the first of the rest): whatever the boxes cost lies in
them, beside other work that is the same both ways; and each month is set only beside the one with the same borders,
whose own hand-over can fall into the last of those lines.

At 1 the first laying of a month adds up the sums of its pictures afresh (they are kept from then on): in play that is paid
once after a war is opened, here in each month at 1. It is marked with a star, and October's only laying is one of those.

    python3 -I paintpatches.py <the launch's log, .gz or not>

SPARES where both twins with the switch are under both without it; NOT TO BE TOLD where they overlap. NO READING where no
step set the switch, it did not hold both ways, or no ground changed hands. Whether the pictures are the same is for the
eye: one thing differs, ground beside a siege, which 0 may leave a shade behind.
"""
import importlib.util
import os
import re
import statistics as st
import sys

SWITCH = 'tc.Speed.PaintPatches'
TURNED = re.compile(r'Speed: tc\.Speed\.(PaintPatches|BordersSquares|RestSpread) set to (\S+), was (\S+) \(a step of the step player\)')
GROUND = re.compile(r'LogTheater: (?:Display: )?Holders: ground changed hands')
INNER = ('RepaintBeyond', 'MeasureFrontiers', 'PaintTint')
SHORT_MS = 20.0    # (a job of more than that is told even where its frame was a short one)
BOXES_MS = 3.0     # (ms more of the draw thread, over those four lines, from which fewer and larger boxes are worth asking for)
PAYS_MS = 10.0     # (ms less at a month's end, in every month, from which it is a gain worth asking for)
BEHIND = 4         # (the lines from the laying's on in which the draw thread's share of it can stand)
MONTHS = ('the first month, its tour watched', 'the second month, hurried')


def beside(name):
    """Another reader of this folder, whose reading of the game's lines is used here too."""
    spec = importlib.util.spec_from_file_location(name, os.path.join(os.path.dirname(os.path.abspath(__file__)), name + '.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


B = beside('bordersquares')
P = B.P


def read(path):
    """The months in which the switch was turned: which opening of the war, which month of it, the switch, the borders, and what was laid."""
    months, now, opening, borders, turns, stop_at = [], None, 1, 0.0, 0, None
    for t, number, text in B.lines(path):
        m = TURNED.search(text)
        if m:
            if m[1] == 'BordersSquares':
                opening, borders, turns, now = opening + 1, P.number(m[2]), 0, None
            elif m[1] == 'RestSpread':
                now = None    # (the months that turn the other switch are none of these)
            else:
                turns += 1
                now = dict(opening=opening, k=turns - 1, way=P.number(m[2]), borders=borders, laid=[], season=[], later=[], ink=[], ended=0)
                if turns <= len(MONTHS):
                    months.append(now)
                else:
                    now = None
            continue
        if now is None:
            continue
        if P.ENDED.search(text):
            now['ended'] += 1
            continue
        if P.STOP.search(text):
            stop_at = (t, number)
            continue
        if GROUND.search(text):
            stop = stop_at is not None and stop_at[1] == number and t - stop_at[0] < 2.0
            now['laid'].append(dict(t=t, number=number, stop=stop, jobs=None, ms=None, worst=None, draw={}, first=bool(now['way']) and not now['laid']))
            continue
        m = P.LONG.search(text)
        if m:
            jobs = {j[1]: float(j[2]) for j in P.JOB.finditer(m[4])}
            if 'SeasonSnowPaint' in jobs:
                now['season'].append(dict(ms=jobs['SeasonSnowPaint'], frame=float(m[1])))
            last = now['laid'][-1] if now['laid'] else None
            if last is not None and t - last['t'] < 2.0 and 1 <= (number - last['number']) % 1000 <= BEHIND and 'beside the step player' not in text:
                last['draw'][(number - last['number']) % 1000] = float(m[3])
            mine = last is not None and last['jobs'] is None and (number - last['number']) % 1000 == 1 and t - last['t'] < 2.0
            if mine:
                last['jobs'], last['ms'] = jobs, float(m[1])
            elif 'SetHolders' not in jobs and 'SeasonSnowPaint' not in jobs:
                if jobs.get('RepaintBeyond', 0.0) >= 0.5:
                    now['later'].append(jobs['RepaintBeyond'])
                if 'StepInk' in jobs or 'EndInk' in jobs:
                    now['ink'].append(max(jobs.get('StepInk', 0.0) + jobs.get('EndInk', 0.0) - jobs.get('BuildBorders', 0.0), 0.0))
            continue
        m = P.WINDOW.search(text)
        if m:
            worst = {w[1]: float(w[3]) for w in P.WORST.finditer(m[1])}.get('SetHolders')
            for each in now['laid']:
                if each['jobs'] is None and each['worst'] is None and worst is not None:
                    each['worst'] = min(worst, SHORT_MS)
    return [m for m in months if m['ended']]


def took(laying):
    """The ms of SetHolders in a laying (of one in a short frame the worst of its five seconds, 20 where that is not told)."""
    if laying['jobs'] is not None:
        return laying['jobs'].get('SetHolders', 0.0)
    return laying['worst'] if laying['worst'] is not None else SHORT_MS


def end_of(month):
    """The laying of the month's end: the last one that was at no stop of the tour."""
    return next((l for l in reversed(month['laid']) if not l['stop']), None)


def stops(month):
    return [l for l in month['laid'] if l['stop']]


def star(laying):
    return '*' if laying['first'] else ''


def say_month(m):
    print('   opening %d, %s, the borders at %g, the switch at %g: the ground laid %d time%s' % (
        m['opening'], MONTHS[m['k']], m['borders'], m['way'], len(m['laid']), '' if len(m['laid']) == 1 else 's'))
    last = end_of(m)
    if last:
        inner = '' if last['jobs'] is None else ' (%s)' % ', '.join('%s %.0f' % (job, last['jobs'].get(job, 0.0)) for job in INNER)
        print('      at the month\'s end SetHolders %.0f%s ms%s %s; the draw thread in the lines from there on %s ms' % (
            took(last), star(last), inner, 'in a frame of %.0f' % last['ms'] if last['jobs'] is not None else 'in a frame of 33 ms or less', ', '.join('%.0f' % last['draw'][k] if k in last['draw'] else 'not told' for k in range(1, BEHIND + 1))))
    if stops(m):
        print('      at the tour\'s stops SetHolders %s ms' % ', '.join('%.0f%s' % (took(l), star(l)) for l in stops(m)[:12]))
    for s in m['season'][:3]:
        print('      the season\'s stripes: SeasonSnowPaint %.0f ms in a frame of %.0f' % (s['ms'], s['frame']))
    if m['later']:
        print('      sheets painted as they came back into view, in frames of their own: %s ms' % ', '.join('%.0f' % l for l in m['later'][:12]))
    if m['ink']:
        print('      the ink\'s own part of its long frames, the borders left out: %s ms' % ', '.join('%.0f' % i for i in m['ink'][:12]))


def set_beside(months, what, figure, fmt='%.0f'):
    """One figure of each month, twin beside twin. Returns [(k, off, on)] of the months that have it both ways."""
    out, said = [], []
    for k in range(len(MONTHS)):
        off, on = [[v for v in (figure(m) for m in months if m['k'] == k and (m['way'] > 0) == way) if v is not None] for way in (False, True)]
        if off and on:
            out.append((k, off, on))
            said.append('month %d %s ms at 0, %s at 1: %s' % (k + 1, P.both(off, fmt), P.both(on, fmt), P.told(off, on, fmt)))
    print('== %s: %s' % (what, '; '.join(said) if said else 'not told both ways'))
    return out


def boxes(months):
    """What the draw thread had more to do at 1 at a month's end, each month beside the same one with the same borders."""
    more, said = [], []
    for k in range(len(MONTHS)):
        for borders in sorted({m['borders'] for m in months}):
            off, on = [[end_of(m)['draw'] for m in months if m['k'] == k and m['borders'] == borders and (m['way'] > 0) == way and end_of(m)] for way in (False, True)]
            if off and on and set(off[0]) & set(on[0]):
                both = set(off[0]) & set(on[0])
                more.append(sum(on[0][lag] for lag in both) - sum(off[0][lag] for lag in both))
                said.append('month %d, the borders at %g: %.0f ms at 0, %.0f at 1' % (k + 1, borders, sum(off[0][lag] for lag in both), sum(on[0][lag] for lag in both)))
    print('== THE DRAW THREAD OVER THOSE FRAMES, the boxes\' price in it: %s' % ('; '.join(said) if said else 'not told both ways'))
    return more


def spares(pairs):
    """The least a month is spared, where every month is; None where one is not told."""
    return min((st.mean(off) - st.mean(on) for _, off, on in pairs), default=None) if pairs and all(max(on) < min(off) for _, off, on in pairs) else None


def main(argv):
    if len(argv) != 1:
        print(__doc__)
        return 2
    head = '== THE MAP\'S PAINT AS GROUND CHANGES HANDS AND THE SEASON TURNS, IN ONE BOX OR PATCH BY PATCH (%s)' % SWITCH
    months = read(argv[0])
    if not months:
        print(head + ': NO READING: no month ended after a step had set the switch')
        return 0
    if any(m['way'] is None for m in months) or len({m['way'] > 0 for m in months}) < 2:
        print(head + ': NO READING: the switch did not hold both ways')
        return 0
    if not all(any(m['laid'] for m in months if (m['way'] > 0) == way) for way in (False, True)):
        print(head + ': NO READING: no ground changed hands both ways in the months played')
        return 0
    print(head)
    for m in months:
        say_month(m)
    if any(l['first'] for m in months for l in m['laid']):
        print('   (* the first laying after the switch was turned to 1 adds the pictures\' sums up afresh, which play pays once after a war is opened)')
    ground = set_beside(months, 'THE GROUND AT A MONTH\'S END, SetHolders', lambda m: took(end_of(m)) if end_of(m) else None)
    set_beside(months, 'THE GROUND AT A STOP OF THE TOUR, the middle one', lambda m: st.median(took(l) for l in stops(m)) if stops(m) else None)
    season = set_beside(months, 'THE SEASON\'S STRIPES, SeasonSnowPaint', lambda m: sum(s['ms'] for s in m['season']) if m['season'] else 0.0 if m['laid'] else None)
    set_beside(months, 'THE FRAME THAT LAYS THE GROUND, all of it', lambda m: end_of(m)['ms'] if end_of(m) else None)
    set_beside(months, 'SHEETS PAINTED AS THEY CAME BACK INTO VIEW, all of the month\'s', lambda m: sum(m['later']))
    draw = boxes(months)
    more = max(min(draw, default=0.0), 0.0)
    if draw and more >= BOXES_MS:
        print('== THE BOXES SHOW: %.0f ms more of the draw thread at a month\'s end, %g is the bar: patches joined sooner, one number (BoxCosts in Campaign/PaintPatches.h)' % (more, BOXES_MS))
    elif draw:
        print('== the boxes do not show on the draw thread (the bar is %g ms in each of those pairs)' % BOXES_MS)
    less, snow = spares(ground), spares(season)
    if less is None:
        print('== NO GAIN TOLD AS GROUND CHANGES HANDS: look at the months above, and at whether the switch reached the paint')
    elif less < PAYS_MS:
        print('== LESS THAN THE BAR OF %g ms AS GROUND CHANGES HANDS: %.0f ms' % (PAYS_MS, less))
    else:
        print('== %s: at least %.0f ms less as ground changes hands%s' % ('IT PAYS' if less > 2.0 * more else 'IT SPARES THE GAME WHAT IT COSTS THE DRAW THREAD', less, ', %.0f as the season turns' % snow if snow is not None else '; as the season turns nothing is told'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
