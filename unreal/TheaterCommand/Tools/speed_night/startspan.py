#!/usr/bin/env python3
"""startspan.py: what a switch that is read as the game's module starts gives a launch, from a few launches each way.

Why (25 December 2026). The whole-game thread's tc.Speed.GroundAhead begins the campaign map's ground on threads of its
own as the module starts, some 1.7 s before the campaign table asks for it. It is read once, there, so it is priced by
launches, and a launch's whole time ("(Engine Initialization) Total time") cannot show it: in the MacBook Air's 93
launches of the night of 24 December that time ran from 11 to 27 s, and nearly all of the swing lies in the 4.6 to 12.6 s
the engine takes BEFORE the game's module is loaded, which no switch of the game's can touch. From the module's first
line to "Campaign table built" the same launches are alike to a tenth of a second (1.70 to 1.82 s to the map's data,
then 2.9, 4.5 or 6.2 s of table by the map's size). So that span is the price, two launches each way tell it, and the
engine's own total is printed beside it only to show how far the launches differ by themselves.

    python3 -I startspan.py <folder> <flight>=<what it flew with> [<flight>=<...> ...]

The folder holds <flight>.log of each; "as built" marks the launches without the switch. For every launch: the engine
before the game's module, the module to the map's data, the table's own time, the table to the engine ready, the
engine's total, and what the switch said of itself. Then the span's verdict: A GAIN or A LOSS only if every launch with
the switch lies on one side of every launch without and the means are further apart than the launches without are from
each other (and than 0.2 s, twice what such launches differed by on 24 December); NOT TO BE TOLD otherwise. The engine's
total and the stretches before and after the span are set beside it the same way, with bars of their own (5 s, 5 s and
1.6 s: what two launches against two can tell of them) and never from one launch without.
Run with python3 -I. Standard library only.
"""
import os
import re
import statistics as st
import sys

STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]')
DATA = re.compile(r'Campaign data: (\d+) regions')
BUILT = re.compile(r'Campaign table built in ([\d.]+) s')
TOTAL = re.compile(r'\(Engine Initialization\) Total time: ([\d.]+) seconds')
DONE = re.compile(r"Ground ahead: done ([\d.]+) s after the game's start for the map's data, ([\d.]+) s Europe's ground, "
                  r"([\d.]+) s the world's, ([\d.]+) s the patterns; the table stood waiting for them ([\d.]+) s")
THROWN = 'is not what the table asks for now'
UNREAD = 'could not be read ahead'
HEAT = re.compile(r'Speed: the machine: heat (\w+ \(\d of \d\))')
PLAIN = 'as built'
LEAST = 0.2      # (s; a span's difference under this is none: twice the 0.1 s such launches differed by on 24 December)
LEASTTOTAL = 5.0  # (s; the engine's own total differed by 1.3 to 2.7 s a launch within one kind: two against two cannot tell less)


def seconds(m):
    """A stamp as seconds of its day and the day's number (a launch over midnight still subtracts right)."""
    y, mo, d, h, mi, s, ms = (int(x) for x in m.groups())
    return ((y * 372 + mo * 31 + d) * 86400) + h * 3600 + mi * 60 + s + ms / 1000.0


def flight(folder, name):
    """One launch's times, or None without its log."""
    path = os.path.join(folder, name + '.log')
    if not os.path.exists(path):
        return None
    out = {'name': name, 'first': None, 'module': None, 'data': None, 'built': None, 'table': None, 'total': None, 'ready': None,
           'regions': None, 'done': None, 'thrown': False, 'unread': False, 'heat': None}
    with open(path, errors='replace') as lines:
        for line in lines:
            m = STAMP.match(line)
            if not m:
                continue
            at = seconds(m)
            if out['first'] is None:
                out['first'] = at
            # (the module's first word: its library loaded, or else the first line it writes)
            if out['module'] is None and ("InternalLoadLibrary: 'TheaterCommand'" in line or 'LogTheater' in line):
                out['module'] = at
            if out['data'] is None:
                d = DATA.search(line)
                if d:
                    out['data'], out['regions'] = at, int(d[1])
            if out['built'] is None:
                b = BUILT.search(line)
                if b:
                    out['built'], out['table'] = at, float(b[1])
            if out['total'] is None:
                t = TOTAL.search(line)
                if t:
                    out['ready'], out['total'] = at, float(t[1])
            if out['done'] is None:
                g = DONE.search(line)
                if g:
                    out['done'] = [float(x) for x in g.groups()]
            out['thrown'] = out['thrown'] or THROWN in line
            out['unread'] = out['unread'] or UNREAD in line
            if out['heat'] is None:
                h = HEAT.search(line)
                if h:
                    out['heat'] = h[1]
            if out['total'] is not None and out['heat'] is not None:
                break
    if None in (out['module'], out['built'], out['total']):
        out['short'] = True
        return out
    out['before'] = out['module'] - out['first']
    out['todata'] = None if out['data'] is None else out['data'] - out['module']
    out['span'] = out['built'] - out['module']
    out['after'] = out['ready'] - out['built']
    return out


def told(values):
    return ', '.join(f'{v:.2f}' for v in values)


def verdict(plain, other, least, what, steady=False):
    """The words on two sets of seconds: fewer with the switch is a gain. Only a steady span is judged from one launch without."""
    if not plain or not other:
        return f'{what}: NO PAIR (launches without {len(plain)}, with {len(other)})'
    if len(plain) < 2 and not steady:
        return f'{what}: without {told(plain)} s; with {told(other)} s: NOT TO BE TOLD from one launch without'
    gain = st.fmean(plain) - st.fmean(other)
    apart = max(plain) - min(plain) if len(plain) > 1 else None
    bar = max(least, apart or 0.0)
    head = f'{what}: without {told(plain)} s; with {told(other)} s'
    by = 'ONE LAUNCH WITHOUT: how far two differ by themselves is not known here' if apart is None else f'the launches without are {apart:.2f} s apart by themselves'
    if gain > bar and max(other) < min(plain):
        return f'{head}: {gain:.2f} s LESS with it, A GAIN ({by})'
    if -gain > bar and min(other) > max(plain):
        return f'{head}: {-gain:.2f} s MORE with it, A LOSS ({by})'
    return f'{head}: {abs(gain):.2f} s {"less" if gain >= 0 else "more"} with it, NOT TO BE TOLD ({by}; under {bar:.2f} s, or the launches overlap)'


def main(words):
    if len(words) < 3:
        sys.exit(__doc__)
    folder, flown = words[1], []
    for word in words[2:]:
        name, _, what = word.partition('=')
        one = flight(folder, name)
        if one is None:
            print(f'{name} ({what or PLAIN}): NO LOG')
            continue
        one['what'] = what or PLAIN
        flown.append(one)
    read = []
    for f in flown:
        if f.get('short'):
            print(f"{f['name']} ({f['what']}): NO READING: the log lacks the module's first line, the table's or the engine's total")
            continue
        read.append(f)
        todata = 'no line of the map\'s data' if f['todata'] is None else f"module to the map's data {f['todata']:.2f}"
        print(f"{f['name']} ({f['what']}): engine before the module {f['before']:.2f} s, {todata}, the table {f['table']:.2f}, MODULE TO TABLE BUILT {f['span']:.2f}, "
              f"table to engine ready {f['after']:.2f}, the engine's total {f['total']:.2f}; {f['regions'] or '?'} regions; heat {f['heat'] or 'not told'}")
        if f['done']:
            d = f['done']
            print(f"    {f['name']}: ground ahead said: done {d[0]:.2f} s after the game's start for the map's data, {d[1]:.2f} Europe's ground, {d[2]:.2f} the world's, {d[3]:.2f} the patterns; THE TABLE STOOD WAITING {d[4]:.2f} s")
        if f['what'] != PLAIN and 'GroundAhead=1' in f['what'] and not f['done']:
            print(f"    {f['name']}: THE SWITCH DID NOT ACT: set, and no line \"Ground ahead: done\" (a game without it, or the word did not reach the module's start)")
        if f['thrown']:
            print(f"    {f['name']}: THE HEAD START WAS THROWN AWAY: the table asked for other ground than was begun (\"{THROWN}\")")
        if f['unread']:
            print(f"    {f['name']}: the map's data {UNREAD}: the table read it itself")
    if not read:
        print('NO READING in any launch')
        return
    if len({f['regions'] for f in read}) > 1:
        print('NOT THE SAME MAP in every launch: ' + ', '.join(f"{f['name']} {f['regions']}" for f in read) + ' regions. No verdict.')
        return
    plain = [f for f in read if f['what'] == PLAIN]
    for what in sorted({f['what'] for f in read if f['what'] != PLAIN}):
        other = [f for f in read if f['what'] == what]
        print(f'== {what}')
        print('   ' + verdict([f['span'] for f in plain], [f['span'] for f in other], LEAST, "MODULE TO TABLE BUILT (all the switch can change before the table stands)", True))
        print('   ' + verdict([f['total'] for f in plain], [f['total'] for f in other], LEASTTOTAL, "the engine's own total (it swings by seconds whatever is set)"))
        print('   ' + verdict([f['before'] for f in plain], [f['before'] for f in other], LEASTTOTAL, "the engine before the module (nothing of the game's runs yet: the Mac's own swing)"))
        print('   ' + verdict([f['after'] for f in plain], [f['after'] for f in other], 1.6, "the table to the engine ready (0.8 s of swing on 24 December)"))
        if len(plain) > 1 and len(other) > 0:
            heats = {f['heat'] for f in plain + other}
            if len(heats) > 1:
                print('   NOT AT THE SAME HEAT: ' + ', '.join(f"{f['name']} {f['heat']}" for f in plain + other))


if __name__ == '__main__':
    main(sys.argv)
