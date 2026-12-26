#!/usr/bin/env python3
"""rulesspan.py: what beginning the rules before the campaign table gives a launch (tc.Speed.RulesAhead).

Why (25 December 2026). The whole-game thread's tc.Speed.RulesAhead (0 as it comes, read as the launch has it) starts
the rules' helper before the campaign table is built and tells it the whole start without waiting, so that the rules
read their 14 MB book beside the table instead of after it. All it can give is the game thread's wait between two
lines of the log, and that wait is steady: in the MacBook Air's 46 full logs of 23 December

    "Campaign table built in N s"  to  "Bringing up level for play took: N"    0.215 to 0.273 s (median 0.24)

whatever the map (31 launches of the whole map, 15 of the small one). A launch's whole time cannot show a quarter of a
second (9 to 29 s in those logs), and the level's own bring-up, the engine's count of the data, the table and the wait
together, differs by 0.36 s among launches of one kind. So the wait is the price, read by the log's stamps; the table's
own seconds and the bring-up are said beside it for the one thing the switch could cost: a table built more slowly
with a helper reading beside it.

    python3 -I rulesspan.py <folder> <flight>=<what it flew with> [<flight>=<...> ...]

The folder holds <flight>.log of each; "as built" marks a launch with no switch, anything else is its -TheaterSet word.
A launch counts by what its log says, not by what it was asked: WITH where the head start was taken ("Rules ahead:
taken ..."), WITHOUT where nothing was begun, and neither where the head start was thrown away (said with the game's
own why: a launch word that changes tc.UI.HomeFront, BuildDoor, HoldOrder or WorldMoves always ends so), where the
switch did not act, or where the level never came up after the table stood (the one fault the cloud's proof could not
rule out: the Mac's own shell not reading lines that already wait in its pipe). A GAIN (or A LOSS) where every launch
with it lies clear of every launch without it by more than 0.1 s, NO GAIN where the table is slower by as much, NOT
TO BE TOLD otherwise; NO READING without a launch each way. Run with python3 -I. Standard library only.
"""
import os
import re
import statistics as st
import sys

STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]')
BUILT = re.compile(r'Campaign table built in ([\d.]+) s')
TOOK = re.compile(r'Bringing up level for play took: ([\d.]+)')
HELPER = "Rules: running in the Mac's own JavaScript shell"
INSIDE = 'Rules: running inside the game'
BEGUN = re.compile(r'Rules ahead: the rules are begun before the table is built and not waited for \(tc\.Speed\.RulesAhead\): lines told (\d+); starting their helper and telling them took ([\d.]+) ms')
TAKEN = re.compile(r'Rules ahead: taken ([\d.]+) s after they were begun; what was told then was told again letter for letter \(lines (\d+)\), and ([\d.]+) ms were left to wait for the answers')
THROWN = re.compile(r'Rules ahead: what was begun before the table is not used \((.*)\)\. The rules are begun again')
NOTHING = re.compile(r'Rules ahead: nothing is begun before the table \((.*)\)\. The rules are begun once')
NOHELPER = 'Rules ahead: the rules have no helper here'
UNWANTED = 'Rules ahead: what was begun was not wanted'
BAR = 0.1


def seconds(line):
    found = STAMP.match(line)
    if not found:
        return None
    return int(found[3]) * 86400 + int(found[4]) * 3600 + int(found[5]) * 60 + int(found[6]) + int(found[7]) / 1000.0


def read(path):
    """One launch: the stamps of its table and of its level, and what the rules said of their start."""
    got = {'table at': None, 'table': None, 'level at': None, 'took': None, 'helpers': 0, 'helper first': None, 'inside': False,
           'begun': None, 'taken': None, 'thrown': None, 'nothing': None, 'no helper': False, 'unwanted': False}
    with open(path, errors='replace') as lines:
        for line in lines:
            if got['table at'] is None:
                found = BUILT.search(line)
                if found:
                    got['table at'] = seconds(line)
                    got['table'] = float(found[1])
                    continue
            if got['table at'] is not None and got['level at'] is None:
                found = TOOK.search(line)
                if found:
                    got['level at'] = seconds(line)
                    got['took'] = float(found[1])
                    continue
            if HELPER in line:
                got['helpers'] += 1
                if got['helper first'] is None:
                    got['helper first'] = 'before the table' if got['table at'] is None else 'after it'
            elif INSIDE in line:
                got['inside'] = True
            elif 'Rules ahead: ' in line:
                for key, pattern in (('begun', BEGUN), ('taken', TAKEN), ('thrown', THROWN), ('nothing', NOTHING)):
                    found = pattern.search(line)
                    if found and got[key] is None:
                        got[key] = found.groups()
                if NOHELPER in line:
                    got['no helper'] = True
                if UNWANTED in line:
                    got['unwanted'] = True
    if got['table at'] is not None and got['level at'] is not None:
        wait = got['level at'] - got['table at']
        got['wait'] = wait + 86400.0 if wait < -43200.0 else wait
    else:
        got['wait'] = None
    return got


def kind(got):
    """with, without, or why the launch is neither."""
    if got['table at'] is None:
        return 'void', 'no "Campaign table built" in its log'
    if got['wait'] is None:
        if got['begun'] is not None:
            return 'stuck', 'DID NOT COME UP: no "Bringing up level for play" after "Campaign table built", with the rules begun ahead'
        return 'void', 'no "Bringing up level for play" after "Campaign table built" in its log'
    if got['taken'] is not None:
        return 'with', ''
    if got['thrown'] is not None:
        return 'thrown', 'THE HEAD START WAS THROWN AWAY (%s)' % got['thrown'][0][:150]
    if got['begun'] is not None:
        return 'void', 'begun ahead, and neither taken nor thrown away by its log'
    return 'without', ''


def said(got):
    parts = []
    if got['begun'] is not None:
        parts.append('begun: %s lines told in %s ms' % got['begun'])
    if got['taken'] is not None:
        parts.append('taken %s s after, %s lines told again, %s ms left to wait' % got['taken'])
    if got['nothing'] is not None:
        parts.append('nothing begun (%s)' % got['nothing'][0][:90])
    if got['no helper'] or got['inside']:
        parts.append('the rules have no helper in this launch')
    if got['unwanted']:
        parts.append('begun and not wanted: no table stood')
    if got['helper first']:
        parts.append('the helper %s' % got['helper first'] + (', %d helpers started' % got['helpers'] if got['helpers'] > 1 else ''))
    return '; '.join(parts) if parts else 'no word of the rules\' start'


def spread(values):
    return '%.2f' % values[0] if len(values) == 1 else '%.2f to %.2f' % (min(values), max(values))


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    folder = argv[1]
    flights = []
    for word in argv[2:]:
        name, _, asked = word.partition('=')
        path = os.path.join(folder, name + '.log')
        if not os.path.exists(path):
            print('    %s: no log' % name)
            continue
        got = read(path)
        got['name'], got['asked'] = name, asked
        got['kind'], got['why'] = kind(got)
        flights.append(got)
    print('== THE RULES BEGUN BEFORE THE CAMPAIGN TABLE (tc.Speed.RulesAhead): the game thread\'s wait from "Campaign table built" to "Bringing up level for play", s, by the log\'s stamps (0.215 to 0.273 in the Mac\'s 46 full logs of 23 December)')
    for got in flights:
        wanted = 'RulesAhead=1' in got['asked'].replace('tc.Speed.', '')
        figures = 'wait %.3f, the table %.2f, the level\'s bring-up %.2f' % (got['wait'], got['table'], got['took']) if got['wait'] is not None else 'no wait to read'
        note = ''
        if got['why']:
            note = ' ' + got['why']
        elif wanted and got['kind'] == 'without':
            note = ' THE SWITCH DID NOT ACT (asked for, and nothing was begun)'
            got['kind'] = 'idle'
        elif not wanted and got['kind'] == 'with':
            note = ' (as built already begins the rules ahead)'
        print('    %s (%s): %s; %s.%s' % (got['name'], got['asked'], figures, said(got), note))
    on = [got for got in flights if got['kind'] == 'with']
    off = [got for got in flights if got['kind'] == 'without']
    stuck = [got for got in flights if got['kind'] == 'stuck']
    thrown = [got for got in flights if got['kind'] == 'thrown']
    if stuck:
        print('== %d LAUNCH%s DID NOT COME UP WITH THE RULES BEGUN AHEAD (%s): the fault the whole-game thread asked to be told of. THE SWITCH STAYS 0' % (len(stuck), '' if len(stuck) == 1 else 'ES', ', '.join(got['name'] for got in stuck)))
    if thrown:
        print('== %d launch%s threw the head start away and began the rules again as before (%s): no price of the switch; a launch word that changes tc.UI.HomeFront, BuildDoor, HoldOrder or WorldMoves always ends so' % (len(thrown), '' if len(thrown) == 1 else 'es', ', '.join(got['name'] for got in thrown)))
    if not on or not off:
        print('== NO READING: %d launch%s with the head start taken and %d without it; one each is the least' % (len(on), '' if len(on) == 1 else 'es', len(off)))
        return 0
    with_wait, without_wait = [got['wait'] for got in on], [got['wait'] for got in off]
    gain = st.median(without_wait) - st.median(with_wait)
    if max(with_wait) + BAR < min(without_wait):
        wait = '%.2f s SHORTER' % gain
    elif min(with_wait) > max(without_wait) + BAR:
        wait = '%.2f s LONGER' % -gain
    else:
        wait = 'NOT TO BE TOLD APART (the two overlap, or lie within %.1f s of each other)' % BAR
    print('== SO, the wait: %s s without it (%d launches), %s s with it (%d): %s' % (spread(without_wait), len(off), spread(with_wait), len(on), wait))
    left = [float(got['taken'][2]) for got in on]
    if max(left) > 0.0:
        print('   the book was not read when the table stood in %d of %d launches with it: %.0f ms left to wait at the most' % (sum(1 for ms in left if ms > 0.0), len(on), max(left)))
    with_table, without_table = [got['table'] for got in on], [got['table'] for got in off]
    slower = st.median(with_table) - st.median(without_table)
    slow = min(with_table) > max(without_table) and slower > BAR
    print('   the table\'s own seconds: %s without it, %s with it: %s' % (spread(without_table), spread(with_table),
          'THE TABLE IS BUILT %.2f s MORE SLOWLY WITH THE HELPER READING BESIDE IT' % slower if slow else 'no slower table to be seen (launches of one kind differed by 0.3 s on 23 December)'))
    with_took, without_took = [got['took'] for got in on], [got['took'] for got in off]
    print('   the level\'s bring-up by the engine\'s own count (the data, the table and the wait together): %s s without it, %s with it, %.2f s %s at the median' % (
        spread(without_took), spread(with_took), abs(st.median(without_took) - st.median(with_took)), 'less' if st.median(with_took) <= st.median(without_took) else 'MORE'))
    if 'SHORTER' in wait and not slow:
        print('== A GAIN OF %.2f s A START' % gain)
    elif 'SHORTER' in wait and slower >= gain:
        print('== NO GAIN: the wait is %.2f s shorter and the table %.2f s slower' % (gain, slower))
    elif 'SHORTER' in wait:
        print('== A GAIN OF %.2f s A START: the wait\'s %.2f less the table\'s %.2f' % (gain - slower, gain, slower))
    elif 'LONGER' in wait:
        print('== A LOSS OF %.2f s A START' % (-gain + (slower if slow else 0.0)))
    else:
        print('== NOT TO BE TOLD')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
