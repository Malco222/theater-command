#!/usr/bin/env python3
"""startspan.py: what switches that are read as the game's module starts give a launch, from a few launches each way.

Why (25 December 2026). Two switches of the whole-game thread are read once, as the game's module starts, so they are
priced by launches: tc.Speed.GroundAhead begins the campaign map's ground on threads of its own some 1.7 s before the
campaign table asks for it, and tc.Speed.AssetsAhead begins the engine's search through its asset files there, which
the engine began at its very last step and stood still for. A launch's whole time ("(Engine Initialization) Total
time") can show neither: in the MacBook Air's 93 launches of the night of 24 December it ran from 11 to 27 s, and
nearly all of the swing lies in the 4.6 to 12.6 s the engine takes BEFORE the game's module is loaded, which no switch
of the game's can touch. What comes after the module's first line is steady, but for one toss of a coin:

    the module's first line to "Campaign table built"   alike to a tenth of a second in launches of one kind (1.7 to 1.8 s
                                                        to the map's data, then 2.9, 4.5 or 6.2 s of table by the map's
                                                        size): GroundAhead's own stretch
    the module's first line to the engine's last step   the same and 0.3 to 0.8 s more (sd about 0.1 s): all that is steady
    the engine's last step (from its last library to    either about 0.7 or about 2.2 s, in 48 of the 93 launches the long
    "Engine is initialized")                            one: it stands for the asset search, 0.55 or 2.1 s. AssetsAhead's

    python3 -I startspan.py <folder> <flight>=<what it flew with> [<flight>=<...> ...]

The folder holds <flight>.log of each; "as built" marks a launch with no switch, anything else is the launch's
-TheaterSet word (tc.Speed.GroundAhead=1,tc.Speed.AssetsAhead=1). For every launch: each stretch, the engine's total,
and what the switches said of themselves. Then, for every switch, each stretch with it against without it, launches
compared only where everything else was set alike (a slash parts such sets): A GAIN (or A LOSS) when in every such set
every launch with the switch lies clear of every launch without it by more than the stretch's bar; NOT TO BE TOLD
otherwise. The bars: 0.2 s for the two stretches that are a switch's own and 0.3 s for the two sums, or what launches
of one kind differ by among themselves where that is more (not for the last step and the sum it is in: there that
difference is the toss of a coin); for the engine's total 5 s or that difference. Only the two steady stretches are
judged from a single launch of a kind: one launch's toss of the coin is no price.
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
CALL = re.compile(r"Assets ahead: the engine's search of its asset files is begun as the game starts \(tc\.Speed\.AssetsAhead\); the call took (\d+) ms")
LEFT = re.compile(r"Assets ahead: the search was begun ([\d.]+) s before the engine's last step; (\d+) ms were left to wait for there")
NOLIST = 'Assets ahead: the engine has no list of assets yet'
BEGUN = "Assets ahead: the engine's search of its asset files had been begun already"
LIBRARY = 'LogModuleManager: InternalLoadLibrary:'
MODULE = "InternalLoadLibrary: 'TheaterCommand'"
SEARCH0 = 'AssetDataGatherer spent'      # (the engine's own two lines round its search)
SEARCH1 = 'AssetRegistryGather time'
READY = 'Engine is initialized'
HEAT = re.compile(r'Speed: the machine: heat (\w+ \(\d of \d\))')
PLAIN = 'as built'
GROUND, ASSETS = 'tc.Speed.GroundAhead', 'tc.Speed.AssetsAhead'
LONGCALL = 300   # (ms: a call that long searched inside itself, nothing was begun aside)
# (a stretch, its words, its bar in seconds, whether one launch of a kind may be judged, whether what launches of one
# kind differ by among themselves raises the bar: not where that difference is the toss of a coin itself)
STRETCHES = (
    ('span', "MODULE TO TABLE BUILT (the ground's own stretch)", 0.2, True, True),
    ('upto', 'MODULE TO THE LAST STEP (all of the start that is steady: what a switch costs or gives beside its own stretch)', 0.3, True, True),
    ('last', "THE ENGINE'S LAST STEP (it stands for the asset search, as built a toss of a coin: about 0.7 or 2.2 s)", 0.2, False, False),
    ('tail', "MODULE TO ENGINE READY (all a switch of the game's can change; the toss of a coin is in it)", 0.3, False, False),
    ('total', "the engine's own total (it swings by seconds whatever is set)", 5.0, False, True),
)


def seconds(m):
    """A stamp as seconds (a launch over midnight still subtracts right)."""
    y, mo, d, h, mi, s, ms = (int(x) for x in m.groups())
    return ((y * 372 + mo * 31 + d) * 86400) + h * 3600 + mi * 60 + s + ms / 1000.0


def switches(what):
    """The switches a launch flew with, out of its -TheaterSet word: those set to something other than 0."""
    if what == PLAIN:
        return frozenset()
    on = set()
    for word in what.split(','):
        name, _, value = word.strip().partition('=')
        if name and value.strip() not in ('0', ''):
            on.add(name)
    return frozenset(on)


def flight(folder, name):
    """One launch's times, or None without its log."""
    path = os.path.join(folder, name + '.log')
    if not os.path.exists(path):
        return None
    out = {'name': name, 'first': None, 'module': None, 'data': None, 'built': None, 'table': None, 'total': None, 'ready': None, 'regions': None,
           'done': None, 'thrown': False, 'unread': False, 'call': None, 'left': None, 'nolist': False, 'begun': False, 'library': None,
           's0': None, 's1': None, 'searches': 0, 'heat': None}
    with open(path, errors='replace') as lines:
        for line in lines:
            m = STAMP.match(line)
            if not m:
                continue
            at = seconds(m)
            if out['first'] is None:
                out['first'] = at
            # (the module's first word: its library loaded, or else the first line it writes)
            if out['module'] is None and (MODULE in line or 'LogTheater' in line):
                out['module'] = at
            if out['ready'] is None:
                if LIBRARY in line:
                    out['library'] = at      # (the last library the engine loads before it is ready: its last step begins there)
                if SEARCH0 in line and out['s0'] is None:
                    out['s0'] = at
                if SEARCH1 in line:
                    out['searches'] += 1
                    if out['s1'] is None:
                        out['s1'] = at
                if READY in line:
                    out['ready'] = at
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
                    out['total'] = float(t[1])
            if out['done'] is None:
                g = DONE.search(line)
                if g:
                    out['done'] = [float(x) for x in g.groups()]
            if out['call'] is None:
                c = CALL.search(line)
                if c:
                    out['call'] = int(c[1])
            if out['left'] is None:
                w = LEFT.search(line)
                if w:
                    out['left'] = (float(w[1]), int(w[2]))
            out['thrown'] = out['thrown'] or THROWN in line
            out['unread'] = out['unread'] or UNREAD in line
            out['nolist'] = out['nolist'] or NOLIST in line
            out['begun'] = out['begun'] or BEGUN in line
            if out['heat'] is None:
                h = HEAT.search(line)
                if h:
                    out['heat'] = h[1]
            if out['total'] is not None and out['heat'] is not None:
                break
    if None in (out['module'], out['built'], out['total'], out['ready']):
        out['short'] = True
        return out
    out['before'] = out['module'] - out['first']
    out['todata'] = None if out['data'] is None else out['data'] - out['module']
    out['span'] = out['built'] - out['module']
    out['tail'] = out['ready'] - out['module']
    step = out['library'] if out['library'] is not None and out['library'] >= out['built'] else None
    out['last'] = None if step is None else out['ready'] - step
    out['upto'] = None if step is None else step - out['module']
    out['step'] = step
    return out


def told(values):
    return ', '.join(f'{v:.2f}' for v in values)


def verdict(read, switch, key, words, least, alone, raised):
    """A stretch with a switch against without it, launches compared only where everything else was set alike."""
    sets, kinds = {}, {}
    for f in read:
        if f.get(key) is None:
            continue
        sets.setdefault(f['on'] - {switch}, {True: [], False: []})[switch in f['on']].append(f[key])
        kinds.setdefault(f['on'], []).append(f[key])
    pairs = [sets[k] for k in sorted(sets, key=lambda k: (len(k), sorted(k))) if sets[k][True] and sets[k][False]]
    if not pairs:
        return f'{words}: NO PAIR (no launch with it beside one without it, all else alike)'
    head = f"{words}: without {' / '.join(told(p[False]) for p in pairs)} s; with {' / '.join(told(p[True]) for p in pairs)} s"
    single = any(len(p[False]) < 2 or len(p[True]) < 2 for p in pairs)
    if single and not alone:
        return f'{head}: NOT TO BE TOLD from one launch of a kind'
    spreads = [max(v) - min(v) for v in kinds.values() if len(v) > 1]
    apart = max(spreads) if spreads else None
    by = 'no two launches of one kind here' if apart is None else f'launches of one kind lie up to {apart:.2f} s apart by themselves'
    need = max(least, apart or 0.0) if raised else least
    gain = st.fmean(st.fmean(p[False]) - st.fmean(p[True]) for p in pairs)
    clear = min(min(p[False]) - max(p[True]) for p in pairs)    # (over 0: every launch with it is the quicker, in every set)
    behind = min(min(p[True]) - max(p[False]) for p in pairs)   # (over 0: every launch with it is the slower)
    one = 'ONE LAUNCH OF A KIND in a pair; ' if single else ''
    if clear > need:
        return f'{head}: {gain:.2f} s LESS with it, A GAIN ({one}at least {clear:.2f} s in every pair; {by})'
    if behind > need:
        return f'{head}: {-gain:.2f} s MORE with it, A LOSS ({one}at least {behind:.2f} s in every pair; {by})'
    return f"{head}: {abs(gain):.2f} s {'less' if gain >= 0 else 'more'} with it, NOT TO BE TOLD ({by}; the launches overlap or lie within {need:.2f} s)"


def main(words):
    if len(words) < 3:
        sys.exit(__doc__)
    folder, flown = words[1], []
    for word in words[2:]:
        name, _, what = word.partition('=')
        what = what or PLAIN
        one = flight(folder, name)
        if one is None:
            print(f'{name} ({what}): NO LOG')
            continue
        one['what'], one['on'] = what, switches(what)
        flown.append(one)
    read = []
    for f in flown:
        n = f['name']
        if f.get('short'):
            if f['module'] is not None and f['ready'] is None:
                print(f"{n} ({f['what']}): THE ENGINE NEVER SAID IT WAS READY: no \"{READY}\" in the log (stopped, or it hung). NO READING")
            else:
                print(f"{n} ({f['what']}): NO READING: the log lacks the module's first line, the table's or the engine's total")
            continue
        read.append(f)
        todata = "no line of the map's data" if f['todata'] is None else f"module to the map's data {f['todata']:.2f}"
        step = 'no library loaded after the table: THE LAST STEP NOT FOUND' if f['last'] is None else f"MODULE TO THE LAST STEP {f['upto']:.2f}, THE LAST STEP {f['last']:.2f}"
        print(f"{n} ({f['what']}): before the module {f['before']:.2f} s; {todata}, the table {f['table']:.2f}, MODULE TO TABLE BUILT {f['span']:.2f}, {step}, "
              f"MODULE TO ENGINE READY {f['tail']:.2f}; the engine's total {f['total']:.2f}; {f['regions'] or '?'} regions; heat {f['heat'] or 'not told'}")
        if f['s0'] is not None and f['s1'] is not None and f['step'] is not None:
            took = f['s1'] - f['s0']
            if f['s0'] >= f['step']:
                print(f"    {n}: the engine's own lines: its asset search began in the last step and the step stood {took:.2f} s for it")
            elif f['s1'] <= f['step']:
                print(f"    {n}: the engine's own lines: its asset search began {f['step'] - f['s0']:.2f} s BEFORE the last step and was over {f['step'] - f['s1']:.2f} s before it ({took:.2f} s of search)")
            else:
                print(f"    {n}: the engine's own lines: its asset search began {f['step'] - f['s0']:.2f} s BEFORE the last step and ended {f['s1'] - f['step']:.2f} s into it ({took:.2f} s of search)")
        if f['searches'] > 1:
            print(f"    {n}: THE ENGINE SEARCHED ITS ASSET FILES {f['searches']} TIMES (\"{SEARCH1}\" that often): what was begun ahead was done again")
        if f['done']:
            d = f['done']
            print(f"    {n}: ground ahead said: done {d[0]:.2f} s after the game's start for the map's data, {d[1]:.2f} Europe's ground, {d[2]:.2f} the world's, {d[3]:.2f} the patterns; THE TABLE STOOD WAITING {d[4]:.2f} s")
        if GROUND in f['on'] and not f['done']:
            print(f"    {n}: THE SWITCH DID NOT ACT: {GROUND} set, and no line \"Ground ahead: done\" (a game without it, or the word did not reach the module's start)")
        if f['thrown']:
            print(f"    {n}: THE HEAD START WAS THROWN AWAY: the table asked for other ground than was begun (\"{THROWN}\")")
        if f['unread']:
            print(f"    {n}: the map's data {UNREAD}: the table read it itself")
        if f['call'] is not None or f['left']:
            call = 'no line of the call' if f['call'] is None else f"the call took {f['call']} ms"
            left = 'NO LINE OF WHAT WAS LEFT at the last step' if not f['left'] else f"begun {f['left'][0]:.2f} s before the engine's last step, {f['left'][1]} ms LEFT TO WAIT FOR there"
            print(f"    {n}: assets ahead said: {call}; {left}")
            if f['call'] is not None and f['call'] >= LONGCALL:
                print(f"    {n}: THE SEARCH RAN INSIDE THE CALL ({f['call']} ms): nothing was begun aside, no gain to expect of {ASSETS}")
        if ASSETS in f['on'] and f['call'] is None:
            why = ("the engine had no list of assets yet at the module's start" if f['nolist'] else 'the search had been begun already' if f['begun']
                   else 'no line "Assets ahead: ... begun as the game starts" (a game without it, or the word did not reach the module\'s start)')
            print(f"    {n}: THE SWITCH DID NOT ACT: {ASSETS} set; {why}")
    if not read:
        print('NO READING in any launch')
        return
    if len({f['regions'] for f in read}) > 1:
        print('NOT THE SAME MAP in every launch: ' + ', '.join(f"{f['name']} {f['regions']}" for f in read) + ' regions. No verdict.')
        return
    before = [f['before'] for f in read]
    print(f"the engine before the module, which no switch of the game's can touch: {min(before):.2f} to {max(before):.2f} s in these {len(read)} launches")
    every = []
    for f in read:
        every += [s for s in sorted(f['on']) if s not in every]
    for switch in every:
        print(f'== {switch}')
        for key, name, least, alone, raised in STRETCHES:
            print('   ' + verdict(read, switch, key, name, least, alone, raised))
    if every and len({f['heat'] for f in read}) > 1:
        print('NOT AT THE SAME HEAT: ' + ', '.join(f"{f['name']} {f['heat']}" for f in read))


if __name__ == '__main__':
    main(sys.argv)
