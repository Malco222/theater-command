#!/usr/bin/env python3
"""townsbuilt.py: what building the campaign map's towns again costs, and what tc.Speed.TownsChanged spares of it.

Why (25 December 2026). Whenever one town of the campaign map changes, ACampaignMapActor::BuildTowns raises every town
again and lays every square of country they stand in afresh: on the whole world 892 towns in 277 squares, 554 meshes.
In the Mac's logs of 24 December that is 203 to 278 ms of the game thread each time and 48 to 120 ms more for handing
the models over, twice within a few frames as a sitting's first war opens (SetTownPlots, then the yards in
ShowBuildings) and again in play when a yard is seated or a works wrecked. The whole-game thread's
tc.Speed.TownsChanged (0 as it comes) still raises every town, but lays again only the squares that came out
different (in the cloud 90 of 554 for the plots, 98 for the yards). Its BuildTowns writes a line at every building,
with the switch off too:

    Towns built in N ms: raised in N, summed in N, K of M squares laid again in N (tc.Speed.TownsChanged on|off),
    their grounds, flags and lights in N

    python3 -I townsbuilt.py <folder> <flight>=0 <flight>=1 [<flight>=1 <flight>=0]

The folder holds <flight>.log of each flight of open_war/towns-changed.steps.txt (night-speed.sh's piece
speed-townschanged flies it with the switch off, on, on, off); =0 and =1 say what each was asked. For every building,
by the step it falls in (the launch's own first, a war opened, a month's end) and its place among that step's: the
line's own figures off and on, flight by flight; the game's long frame it falls in (the job BuildTowns, and the jobs
round it) and the long frame right after, where the models are handed over. SPARES where every flight with the switch
is under every flight without, NOT TO BE TOLD where they overlap. Then each step's buildings together, the whole
sitting, and how a building's time splits between raising, laying and the rest, which the Mac's logs never told.

The raising is spared by nothing, so it is the check: where it differs between the two ways by more than a sixth,
the launches differ by themselves and the reader says so.

NO READING where the game does not write the line (the switch's commit not built in), where a flight did not hold
the switch it was asked, where one way has no flight, or where every square was still laid with the switch on.

Run with python3 -I. Standard library only.
"""
import os
import re
import statistics as st
import sys

BUILT = re.compile(r'Towns built in ([\d.]+) ms: raised in ([\d.]+), summed in ([\d.]+), (\d+) of (\d+) squares laid again in ([\d.]+) '
                   r'\(tc\.Speed\.TownsChanged (on|off)\), their grounds, flags and lights in ([\d.]+)')
LONG = re.compile(r'Speed: a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+)[^)]*\).*?; its jobs in ms[^:]*: (.*)$')
JOB = re.compile(r'([A-Za-z_][\w:.]*) ([\d.]+)')
STEP = re.compile(r'Steps: (\d+) \(line \d+\) (\S+) (.*?): ')
BEGUN = 'steps to play from'  # (the launch's own building stands before this line and belongs to no step)
STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]')
ROUND = ('LayOutWar', 'SetTownPlots', 'ShowBuildings', 'ShowWrecked')
AFTER = 1.0   # (s: a long frame this soon after a building's own, and the next one logged, is the frame after it)


def when(line):
    m = STAMP.match(line)
    if not m:
        return None
    d, h, mi, s, ms = (int(m[k]) for k in (3, 4, 5, 6, 7))
    return ((d * 24 + h) * 60 + mi) * 60 + s + ms / 1000.0


def flight(folder, name):
    """Every building of one flight in the order of its log, each with its step, its long frame and the one after; None without the log."""
    path = os.path.join(folder, name + '.log')
    if not os.path.exists(path):
        return None
    done, waiting, open_, last, begun = [], [], [], None, False
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if BEGUN in line and not begun:
                begun = True
                for b in open_:
                    b['step'] = (0, 'the launch', "the table's first building")
                open_ = []
                continue
            m = BUILT.search(line)
            if m:
                b = dict(total=float(m[1]), raised=float(m[2]), summed=float(m[3]), laid_n=int(m[4]), of=int(m[5]), laid=float(m[6]), way=m[7], rest=float(m[8]),
                         step=None, frame=None, after=None)
                done.append(b)
                waiting.append(b)
                open_.append(b)
                last = None
                continue
            m = LONG.search(line)
            if m:
                jobs = {j[1]: float(j[2]) for j in JOB.finditer(m[4])}
                frame = dict(ms=float(m[1]), game=float(m[2]), draw=float(m[3]), jobs=jobs, t=when(line))
                if waiting and 'BuildTowns' in jobs:
                    for b in waiting:
                        b['frame'] = frame
                    frame['of'] = list(waiting)
                    waiting, last = [], frame
                elif last is not None and 'BuildTowns' not in jobs and (frame['t'] is None or last['t'] is None or frame['t'] - last['t'] <= AFTER):
                    for b in last['of']:
                        b['after'] = frame
                    last = None
                else:
                    last = None
                continue
            m = STEP.search(line)
            if m:
                for b in open_:
                    b['step'] = (int(m[1]), m[2], m[3].strip())
                open_, waiting, last = [], [], None
    for b in open_:
        b['step'] = (0, 'the launch', "the table's first building") if not begun else (10 ** 6, 'after the last step', '')
    return done


def months(folder, name):
    """The numbers of a flight's steps that ended a month, in the order of its log."""
    path = os.path.join(folder, name + '.log')
    found = []
    if os.path.exists(path):
        with open(path, encoding='utf-8', errors='replace') as f:
            for line in f:
                m = STEP.search(line)
                if m and m[2] == 'end-month':
                    found.append(int(m[1]))
    return found


def both(values, fmt='%.0f'):
    """Each flight's figure, one after another; said once where they are the same."""
    said = [fmt % v for v in values]
    return 'none' if not said else said[0] if len(set(said)) == 1 else ' and '.join(said)


def told(offs, ons):
    """What the switch does to one figure, flights off against flights on."""
    if not offs or not ons:
        return None, 'one way only'
    less = st.mean(offs) - st.mean(ons)
    if max(ons) < min(offs):
        return less, ('SPARES %.0f ms' % less) + ('' if len(offs) > 1 and len(ons) > 1 else ' by one launch each way: a hint')
    if min(ons) > max(offs):
        return less, 'DEARER BY %.0f ms' % -less
    return less, 'NOT TO BE TOLD (%+d ms with the switch, the launches overlap)' % round(-less)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) < 2:
        print(__doc__)
        return 2
    folder, asked = args[0], [a.rsplit('=', 1) for a in args[1:] if '=' in a]
    flights, lost = [], []
    for name, way in asked:
        got = flight(folder, name)
        if got is None:
            lost.append(name)
        else:
            flights.append(dict(name=name, way='on' if way.strip() in ('1', 'on') else 'off', built=got))
    head = "== WHAT BUILDING THE CAMPAIGN MAP'S TOWNS AGAIN COSTS, AND WHAT tc.Speed.TownsChanged SPARES"
    if lost:
        print(f"   no log of {', '.join(lost)} in {folder}")
    if not any(f['built'] for f in flights):
        print(f'{head}: NO READING: no flight writes the line "Towns built in" (a game without the switch\'s commit, or no campaign table was laid)')
        return 0
    for f in flights:
        said = sorted(set(b['way'] for b in f['built']))
        if not f['built']:
            print(f"   {f['name']}: no line \"Towns built in\" in its log: left out")
        elif said != [f['way']]:
            print(f"{head}: NO READING: THE SWITCH DID NOT HOLD in {f['name']} (asked {f['way']}, the game says {' and '.join(said)})")
            return 0
    flights = [f for f in flights if f['built']]
    ways = {way: [f for f in flights if f['way'] == way] for way in ('off', 'on')}
    for way in ('off', 'on'):
        if not ways[way]:
            print(f"{head}: NO READING: no flight with the switch {way}")
            return 0
    later = [b for f in ways['on'] for b in f['built'] if b['step'] and b['step'][0] > 0]
    if later and all(b['laid_n'] >= b['of'] for b in later):
        print(f"{head}: NO READING: WITH THE SWITCH ON EVERY SQUARE WAS STILL LAID AGAIN ({later[0]['laid_n']} of {later[0]['of']} in each of {len(later)} buildings after the launch's own): "
              "tc.Speed.TownSquares is off, or no square's sum holds from one building to the next")
        return 0
    print(f"{head}, ms of the game thread (the switch {', '.join(f['way'] + ' in ' + f['name'] for f in flights)})")
    # (a building's place: its step, and which of that step's buildings it is)
    for f in flights:
        seen = {}
        for b in f['built']:
            step = b['step'] or (10 ** 6, 'after the last step', '')
            seen[step[0]] = seen.get(step[0], 0) + 1
            b['key'] = (step[0], seen[step[0]])
            b['step'] = step
    steps = sorted(set(b['step'] for f in flights for b in f['built']))
    whole = dict(off=[0.0] * len(ways['off']), on=[0.0] * len(ways['on']))
    lines = []
    for step in steps:
        count = {way: [sum(1 for b in f['built'] if b['step'][0] == step[0]) for f in ways[way]] for way in ways}
        name = "the launch, the table's first building (every square is laid, with the switch too)" if step[0] == 0 else \
            'after the last step' if step[0] == 10 ** 6 else f"step {step[0]}, {step[1]} {step[2]}".rstrip()
        most = max(count['off'] + count['on'])
        odd = '' if len(set(count['off'] + count['on'])) == 1 else f"; ANOTHER COUNT OF BUILDINGS from flight to flight ({both(count['off'], '%d')} off, {both(count['on'], '%d')} on): only those that every flight has are set side by side"
        print(f"   {name}: {most} building{'s' if most != 1 else ''}{odd}")
        each = min(count['off'] + count['on'])
        sums = dict(off=[0.0] * len(ways['off']), on=[0.0] * len(ways['on']))
        for k in range(1, most + 1):
            row = {way: [next((b for b in f['built'] if b['key'] == (step[0], k)), None) for f in ways[way]] for way in ways}
            for way in ('off', 'on'):
                got = [b for b in row[way] if b]
                if not got:
                    print(f"      building {k}  {way:3s} none")
                    continue
                print(f"      building {k}  {way:3s} {both([b['total'] for b in got])} ms: raised in {both([b['raised'] for b in got])}, {both([b['laid_n'] for b in got], '%d')} of {got[0]['of']} squares laid in {both([b['laid'] for b in got])}, "
                      f"summed in {both([b['summed'] for b in got])}, the rest {both([b['rest'] for b in got])}")
            if k > each:
                continue
            for way in ('off', 'on'):
                for i, b in enumerate(row[way]):
                    sums[way][i] += b['total']
            less, word = told([b['total'] for b in row['off']], [b['total'] for b in row['on']])
            if step[0] == 0:   # (the table's first building lays every square whatever the switch says: with it, it only sums them too)
                less, word = told([b['total'] for b in row['off']], [b['total'] - b['summed'] for b in row['on']])
                word = 'the same but for the summing, as it should be' if word.startswith('NOT TO BE TOLD') else word + ' beside the summing, WHICH THE FIRST BUILDING SHOULD NOT SHOW: the launches differ by themselves'
            frames, own, hand, shared, round_ = [], [], [], 1, None
            for way in ('off', 'on'):
                got = [b['frame'] for b in row[way] if b['frame']]
                if got:
                    shared = max([shared] + [len(fr['of']) for fr in got])
                    round_ = round_ or next((j for j in ROUND if all(j in fr['jobs'] for fr in got)), None)
                    own.append(f"{way} {both([fr['jobs']['BuildTowns'] for fr in got])}")
                after = [b['after'] for b in row[way] if b['after']]
                if after:
                    hand.append(f"{way} {st.mean(fr['game'] for fr in after):.0f} and {st.mean(fr['draw'] for fr in after):.0f}")
            if own and shared > 1 and k > 1:
                frames.append("its long frame is the building's before it")
            elif own:
                frames.append("its long frame's BuildTowns " + ', '.join(own) + (f" (the frame's {shared} buildings together)" if shared > 1 else '') + (f", inside {round_}" if round_ else ''))
                if hand:
                    frames.append('the long frame after it, game and draw thread: ' + ', '.join(hand))
            print(f"                  {word}; " + ('; '.join(frames) if frames else 'no long frame of the game names it'))
        if step[0] > 0 and each:
            less, word = told(sums['off'], sums['on'])
            lines.append(f"{name}: {'its building' if each == 1 else f'its {each} buildings together'} {both(sums['off'])} ms off, {both(sums['on'])} on: {word}")
            for way in ('off', 'on'):
                whole[way] = [a + b for a, b in zip(whole[way], sums[way])]
    for line in lines:
        print('== ' + line)
    if lines:
        less, word = told(whole['off'], whole['on'])
        print(f"== SO, the whole sitting after its launch: the towns' buildings take {both(whole['off'])} ms of the game thread off and {both(whole['on'])} on: {word}")
    # (a month's end builds the towns again only where a town changed in it: a month that changed none prices nothing)
    ended = sorted(set(k for f in flights for k in months(folder, f['name'])))
    if ended:
        said = []
        for k in ended:
            most = max(sum(1 for b in f['built'] if b['step'][0] == k) for f in flights)
            said.append(f"step {k} {'built the towns again' if most else 'changed no town and built none (it prices nothing)'}")
        print('   the months played: ' + '; '.join(said))
        if not any('again' in word for word in said):
            print("   NO MONTH'S END BUILT THE TOWNS AGAIN in these flights: what the switch spares at a month's end is not told here, only at a war's opening")
    parts = {}
    for way in ('off', 'on'):
        built = [b for f in ways[way] for b in f['built'] if b['step'][0] > 0] or [b for f in ways[way] for b in f['built']]
        parts[way] = {key: st.mean(b[key] for b in built) for key in ('total', 'raised', 'summed', 'laid', 'rest')}
        parts[way]['n'] = st.mean(b['laid_n'] for b in built)
        parts[way]['of'] = built[0]['of']
    for way in ('off', 'on'):
        p = parts[way]
        print(f"   a building on average, the switch {way:3s}: {p['total']:.0f} ms: raising {p['raised']:.0f}, summing {p['summed']:.0f}, laying {p['n']:.0f} of {p['of']} squares {p['laid']:.0f}, grounds, flags and lights {p['rest']:.0f}")
    a, b = parts['off']['raised'], parts['on']['raised']
    if max(a, b) > 0 and abs(a - b) / max(a, b) > 1 / 6:
        print(f"   THE RAISING DIFFERS BETWEEN THE TWO WAYS ({a:.0f} ms off, {b:.0f} on), which no switch touches: the launches differ by themselves, so read the saving with care")
    print(f"   TO LOOK AT: the steps' pictures of {ways['on'][0]['name']} beside {ways['off'][0]['name']}'s, step for step (shots/<flight>): the same towns, plots, yards and far form in both")
    return 0


if __name__ == '__main__':
    sys.exit(main())
