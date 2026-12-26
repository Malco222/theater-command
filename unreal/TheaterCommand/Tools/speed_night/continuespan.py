#!/usr/bin/env python3
"""continuespan.py: what reading the saved war ahead gives whoever presses CONTINUE (tc.Speed.ContinueAhead).

Why (26 December 2026). Before a saved war is laid on the table, the rules are asked which map it was saved on and then
read it; the game's own thread stands for that, 122 to 540 ms on the whole world in the MacBook Air's logs of 24
December (276 at the median of 15 openings), of an opening of 1 to 3 s. With the whole-game thread's switch (0 as it
comes; 1 in the player's hand, 2 in runs of steps too) the rules are told both while the opening screen is looked at,
and CONTINUE takes their answers. All it can give stands in one job of the speed log, ReadSavedWar, which is there with
the switch off too; the rest of that frame, LayOutWar above all, is not touched by it and differs from launch to launch
by more than the gain. So the job is the price, and the whole stop is said beside it.

    python3 -I continuespan.py <folder> <flight>=<what it flew with> [<flight>=<...> ...]

The folder holds <flight>.log and <flight>.steps.jsonl of each; "as built" marks a launch with no switch, anything else
is its -TheaterSet word. A launch counts by what its log says, not by what it was asked: WITH where CONTINUE took the
war read ahead, WITHOUT where nothing was begun, and neither where what was read was thrown away (said with the game's
own why), where the switch did not act, or where CONTINUE opened nothing. A GAIN (or A LOSS) where every launch with it
lies clear of every launch without it by more than 25 ms, NOT TO BE TOLD otherwise; NO READING without a launch each way.

The figure is worth nothing if the war is another one: the step player's digest of the game (month, money, armies and a
stamp of the whole saved text) is compared after CONTINUE and after the month's end. A launch with the switch that
stands apart from launches without it that agree among themselves is said in capitals, and then the switch stays 0; a
launch without it that opened another war (the save was written over by a flight cut short) is left out by itself.
Run with python3 -I. Standard library only.
"""
import json
import os
import re
import statistics as st
import sys

LONG = re.compile(r'Speed: a long frame, \d+ ms \(game ([\d.]+), draw ([\d.]+)')
STEP = re.compile(r'Steps: (\d+) \(line \d+\) (\S+) (.*?): ([A-Z][A-Z ]*)')
BEGUN = re.compile(r'Continue ahead: the saved war on the opening screen is told to the rules .*: (\d+) characters')
READING = 'Continue ahead: the saved war can be laid on this table'
TAKEN = re.compile(r'Continue ahead: taken ([\d.]+) s after it was begun; the rules had said which map in ([\d.]+) ms and read the war in ([\d.]+) ms .* and ([\d.]+) ms were left to wait')
HALF = re.compile(r'Continue ahead: which map the saved war was saved on is taken \(asked in ([\d.]+) ms, ([\d.]+) ms left to wait\)')
THROWN = re.compile(r'Continue ahead: what the rules were told ahead is not used \((.*)\)\. A saved war is read')
UNFIT = re.compile(r'Continue ahead: the saved war is not read ahead, since CONTINUE would not lay it \((.*)\)')
BAR = 25.0


def job(line, name):
    found = re.search(r'\b%s ([\d.]+)' % name, line)
    return float(found[1]) if found else None


def read(folder, name):
    """One launch: the frame CONTINUE stood in, what the log says of the head start, and the war by the steps' digests."""
    got = {'name': name, 'stop': None, 'read': None, 'laid': None, 'screen': 0.0, 'pressed': None, 'begun': None, 'reading': False,
           'taken': None, 'half': None, 'thrown': None, 'unfit': None, 'opened': None, 'ended': None}
    frames, waiting = [], False
    with open(os.path.join(folder, name + '.log'), encoding='utf-8', errors='replace') as lines:
        for line in lines:
            found = LONG.search(line)
            if found:
                frames.append((float(found[1]), job(line, 'ReadSavedWar'), job(line, 'LayOutWar'), waiting))
                continue
            found = STEP.search(line)
            if found:  # (the line stands at the step's end: the long frames since the one before are its own)
                if got['pressed'] is None:
                    # (the opening screen while the head start runs: the file is read from the disk there, in one frame)
                    got['screen'] = max([got['screen']] + [f[0] for f in frames if f[3]])
                    if found[2] == 'press' and found[3] == 'CONTINUE':
                        got['pressed'] = found[4].strip()
                        laid = [at for at, f in enumerate(frames) if f[1] is not None or f[2] is not None]
                        if laid:
                            got['read'] = sum(frames[at][1] or 0.0 for at in laid)
                            got['laid'] = sum(frames[at][2] or 0.0 for at in laid)
                            # (the engine counts a frame's length one line later than its jobs, at times: the line before and after too)
                            got['stop'] = max(f[0] for f in frames[max(laid[0] - 1, 0):laid[-1] + 2])
                frames = []
                continue
            if 'Continue ahead: ' not in line:
                continue
            for key, pattern in (('begun', BEGUN), ('taken', TAKEN), ('half', HALF), ('thrown', THROWN), ('unfit', UNFIT)):
                found = pattern.search(line)
                if found and got[key] is None:
                    got[key] = found.groups()
            if READING in line:
                got['reading'] = True
            waiting = got['begun'] is not None and not (got['taken'] or got['half'] or got['thrown'] or got['unfit'])
    told = os.path.join(folder, name + '.steps.jsonl')
    if os.path.exists(told):
        with open(told, encoding='utf-8', errors='replace') as lines:
            for line in lines:
                try:
                    one = json.loads(line)
                except ValueError:  # (a flight cut short leaves half a line)
                    continue
                if one.get('verb') == 'press' and one.get('target') == 'CONTINUE' and got['opened'] is None:
                    got['opened'] = one.get('after')
                elif one.get('verb') == 'end-month' and one.get('after'):
                    got['ended'] = one['after']
    return got


def kind(got):
    """with, without, or why the launch is neither."""
    if got['pressed'] is None:
        return 'void', 'CONTINUE was never pressed (the launch was cut short)'
    if got['pressed'] == 'MISSING':
        return 'void', 'NO CONTINUE ON THE OPENING SCREEN: no saved war stood where the run looks for it'
    if got['read'] is None:
        return 'void', 'no long frame with ReadSavedWar or LayOutWar under CONTINUE (%s)' % got['pressed']
    if got['taken'] is not None:
        return 'with', ''
    if got['half'] is not None:
        return 'half', 'ONLY THE MAP WAS ASKED AHEAD: the opening screen was left before the war was given to the rules'
    if got['thrown'] is not None:
        return 'thrown', 'WHAT WAS READ AHEAD WAS THROWN AWAY (%s)' % got['thrown'][0][:170]
    if got['unfit'] is not None:
        return 'void', 'NOT READ AHEAD (%s)' % got['unfit'][0][:170]
    if got['begun'] is not None:
        return 'void', 'begun ahead, and neither taken nor thrown away by its log'
    return 'without', ''


def war(digest):
    if not digest:
        return 'no digest of the war'
    return '%s, treasury %s, %s corps, %s fleets, stamp %s' % (digest.get('month'), digest.get('treasury'), digest.get('corps'), digest.get('fleets'), digest.get('stamp'))


def spread(values):
    return '%.0f' % values[0] if len(values) == 1 else '%.0f to %.0f' % (min(values), max(values))


def same(on, off, key, when):
    """Whether the war is the same with and without the switch at one moment; True, False, or None where nobody can say."""
    was = [got[key] for got in off if got[key]]
    now = [got[key] for got in on if got[key]]
    if not was or not now:
        print('   %s: no digest each way: compare the pictures' % when)
        return None
    if any(d != was[0] for d in was):
        print('   %s: the launches WITHOUT the switch differ among themselves, so nothing is said of it: %s' % (when, ' | '.join(war(d) for d in was)))
        return None
    if all(d == was[0] for d in now):
        print('   %s: the same war in every launch, to the letter of its save (%s)' % (when, war(was[0])))
        return True
    print('== %s: ANOTHER WAR WITH THE SWITCH: %s; without it %s. THE SWITCH STAYS 0, and the whole-game thread is to be told' % (when.upper(), ' | '.join(war(d) for d in now if d != was[0]), war(was[0])))
    return False


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    folder, flights = argv[1], []
    for word in argv[2:]:
        name, _, asked = word.partition('=')
        if not os.path.exists(os.path.join(folder, name + '.log')):
            print('    %s: no log' % name)
            continue
        got = read(folder, name)
        got['asked'] = asked
        got['kind'], got['why'] = kind(got)
        if got['kind'] == 'without' and 'ContinueAhead=' in asked:
            got['kind'], got['why'] = 'idle', 'THE SWITCH DID NOT ACT (asked for, and nothing was begun)'
        flights.append(got)
    print('== THE SAVED WAR READ WHILE THE OPENING SCREEN IS LOOKED AT (tc.Speed.ContinueAhead): what stands before the war is laid, the job ReadSavedWar, ms (all that comes before the laying took 122 to 540 on the whole world on 24 December, 276 at the median)')
    # (a launch that opened another war than most is a save written over by a flight cut short: said, and not counted, where it had no switch)
    opened = [json.dumps(got['opened'], sort_keys=True) for got in flights if got['opened'] and got['kind'] == 'without']
    usual = max(set(opened), key=opened.count) if opened else None
    for got in flights:
        if got['kind'] == 'without' and got['opened'] and opened.count(usual) > 1 and json.dumps(got['opened'], sort_keys=True) != usual:
            got['kind'], got['why'] = 'void', 'ANOTHER SAVED WAR WAS OPENED (%s): not counted' % war(got['opened'])
    for got in flights:
        parts = ['ReadSavedWar %.0f, LayOutWar %.0f, the whole stop %.0f' % (got['read'], got['laid'], got['stop'])] if got['read'] is not None else ['no figures']
        if got['taken'] is not None:
            parts.append('taken %s s after it was begun; which map %s ms, the war read in %s ms on the rules\' own time, %s ms left to wait' % got['taken'])
        if got['begun'] is not None and got['screen'] > 0.0:
            parts.append('the longest frame of the opening screen meanwhile %.0f' % got['screen'])
        print('    %s (%s): %s%s' % (got['name'], got['asked'], '; '.join(parts), '. ' + got['why'] if got['why'] else ''))
    on = [got for got in flights if got['kind'] == 'with']
    off = [got for got in flights if got['kind'] == 'without']
    if not on or not off:
        print('== NO READING: %d launch%s with the war read ahead and %d without it; one each is the least' % (len(on), '' if len(on) == 1 else 'es', len(off)))
        return 0
    true = [same(on, off, 'opened', 'after CONTINUE'), same(on, off, 'ended', 'after the month\'s end')]
    with_read, without_read = [got['read'] for got in on], [got['read'] for got in off]
    gain = st.median(without_read) - st.median(with_read)
    print('== SO, before the war is laid: %s ms without it (%d launch%s), %s with it (%d)' % (spread(without_read), len(off), '' if len(off) == 1 else 'es', spread(with_read), len(on)))
    left = [float(got['taken'][3]) for got in on]
    if max(left) > 0.0:
        print('   the rules were not done when CONTINUE was pressed in %d of %d launches with it: %.0f ms left to wait at the most' % (sum(1 for ms in left if ms > 0.0), len(on), max(left)))
    print('   the whole stop, laying and all: %s ms without it, %s with it (the laying alone %s and %s: launches of one kind differ there by more than this switch gives)' % (
        spread([got['stop'] for got in off]), spread([got['stop'] for got in on]), spread([got['laid'] for got in off]), spread([got['laid'] for got in on])))
    if False in true:
        print('== THE SWITCH STAYS 0: the war is not the same with it')
    elif max(with_read) + BAR < min(without_read):
        print('== A GAIN OF %.0f ms WHENEVER CONTINUE IS PRESSED%s' % (gain, '' if true == [True, True] else ', once somebody has seen that the war is the same'))
    elif min(with_read) > max(without_read) + BAR:
        print('== A LOSS OF %.0f ms' % -gain)
    else:
        print('== NOT TO BE TOLD (the two overlap, or lie within %.0f ms of each other)' % BAR)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
