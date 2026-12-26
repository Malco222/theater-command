#!/usr/bin/env python3
"""rowsfirst.py: what a new war gives that is set up and drawn once instead of twice (tc.Speed.RowsFirst).

Why (26 December 2026). A new war is begun by the rules and its picture drawn; then the ship list's rules are told, and
the war is drawn again and the first picture thrown away. At Anything goes it is begun whole twice as well. With the
whole-game thread's switch (0 as it comes) the list goes with the call that begins the war. All of it stands in one
line of the log, "Rules: the campaign was set up in N ms", which the game's own thread waits for: 53 to 297 ms in the
MacBook Air's logs of 24 December, 834 and 886 as Japan, 841 at Anything goes.

    python3 -I rowsfirst.py <folder> <flight>=<way>,<history> [<flight>=<...> ...]

The folder holds <flight>.log and <flight>.steps.jsonl of each; <way> is the switch as the launch began (0 or 1), and
<history> the dial's stop (3 as history began, 5 Anything goes). A step file begins the same two wars again and again
and turns the switch between them (rows_first/rows-first.steps.txt). The first war of each country in a launch is not
counted with the others, for the rules run slower the first time; the launch's very first stands by itself, since a
player begins one war a sitting. CLEAR where every war with the switch lies on one side of every war without it.

The figure is worth nothing if the war is another one: the length of the picture the rules answered with, and the step
player's digest (month, money, armies, fleets, orders), must be the same both ways. The digest's stamp of the whole
saved text may differ: the picture thrown away notes which fleets were seen, and the switch draws none (in the cloud
Germany's war lacks one such note, and every other letter is the same). It is said, and it is not held against it.
Run with python3 -I. Standard library only.
"""
import json
import os
import re
import statistics as st
import sys

SET = re.compile(r'Speed: tc\.Speed\.RowsFirst set to (\d)')
LISTED = "Release 2 ship list: this war's rule switches set on"
SETUP = re.compile(r'Rules: the campaign was set up in (\d+) ms \((\d+) characters of picture\)')
LONG = re.compile(r'Speed: a long frame, \d+ ms \(game ([\d.]+), draw ')
STEP = re.compile(r'Steps: (\d+) \(line \d+\) (\S+) ?(.*?): ([A-Z][A-Z ]*)')
NAMES = {'GER': 'Germany', 'JAP': 'Japan'}
DIALS = {'3': 'as history began', '5': 'at Anything goes'}


def read(folder, name, way):
    """The wars one launch began: which country, the switch, the ms, the picture's letters, the stopped frame, the digest."""
    told = {}
    path = os.path.join(folder, name + '.steps.jsonl')
    if os.path.exists(path):
        with open(path, encoding='utf-8', errors='replace') as lines:
            for line in lines:
                try:
                    one = json.loads(line)
                except ValueError:  # (a flight cut short leaves half a line)
                    continue
                told[one.get('n')] = one.get('after')
    wars, now, listed = [], None, False
    with open(os.path.join(folder, name + '.log'), encoding='utf-8', errors='replace') as lines:
        for line in lines:
            found = SET.search(line)
            if found:
                way = int(found[1])
                continue
            if LISTED in line:
                listed = True
                continue
            found = SETUP.search(line)
            if found:
                now = {'way': way, 'ms': float(found[1]), 'letters': int(found[2]), 'listed': listed, 'stop': None}
                continue
            found = LONG.search(line)
            if found and now is not None and now['stop'] is None:
                now['stop'] = float(found[1])  # (the line after it is that frame's own)
                continue
            found = STEP.search(line)
            if found:
                if found[2] == 'start' and now is not None:
                    now.update(nation=found[3].split(' ')[0], digest=told.get(int(found[1])))
                    now['cold'] = not wars
                    now['first'] = all(w['nation'] != now['nation'] for w in wars)
                    wars.append(now)
                now, listed = None, False
    return wars


def told_as(values):
    return ' '.join('%.0f' % v for v in sorted(values)) or 'none'


def plain(digest):
    """The war by its digest, but for the stamp of its saved text and what is in the hand."""
    return json.dumps({k: v for k, v in digest.items() if k not in ('stamp', 'hand')}, sort_keys=True) if digest else None


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    wars = []
    for word in argv[2:]:
        name, _, asked = word.partition('=')
        way, _, dial = asked.partition(',')
        if not os.path.exists(os.path.join(argv[1], name + '.log')):
            print('    %s: no log' % name)
            continue
        begun = read(argv[1], name, int(way or 0))
        print('    %s (%s, the switch at %s first): %d wars begun' % (name, DIALS.get(dial, 'history ' + dial), way, len(begun)))
        for war in begun:
            war['dial'] = dial
        wars += begun
    print('== A NEW WAR SET UP AND DRAWN ONCE, NOT TWICE (tc.Speed.RowsFirst): how long the game stands for the rules, ms (24 December: 53 to 297, 834 and 886 as Japan, 841 at Anything goes)')
    idle = [w for w in wars if w['way'] == 1 and w['listed']]
    if idle:
        print('== THE SWITCH DID NOT ACT in %d of %d wars begun with it: the ship list was still told after them, so they are not counted' % (len(idle), sum(1 for w in wars if w['way'] == 1)))
        wars = [w for w in wars if w not in idle]
    gains, losses, other, stamped, blind = [], [], [], [], 0
    for dial, nation in sorted({(w['dial'], w['nation']) for w in wars}):
        name = '%s %s' % (NAMES.get(nation, nation), DIALS.get(dial, 'at history ' + dial))
        both = [[w for w in wars if (w['dial'], w['nation'], w['way']) == (dial, nation, way)] for way in (0, 1)]
        if not both[0] or not both[1]:
            print('    %s: only one way was begun: nothing to set side by side' % name)
            continue
        off, on = ([w['ms'] for w in side if not w['first']] for side in both)
        if off and on:
            gain = st.median(off) - st.median(on)
            clear = 'CLEAR' if max(on) < min(off) or min(on) > max(off) else 'NOT TO BE TOLD APART'
            stops = [[w['stop'] for w in side if w['stop'] is not None and not w['first']] for side in both]
            print('   %s: %s without it, %s with it: %.0f ms %s, %.0f %%, %s%s' % (name, told_as(off), told_as(on), abs(gain), 'less' if gain >= 0 else 'MORE', 100.0 * abs(gain) / max(st.median(off), 1.0), clear,
                '; the frame it stands in %.0f and %.0f' % (st.median(stops[0]), st.median(stops[1])) if stops[0] and stops[1] else ''))
            if clear == 'CLEAR':
                (gains if gain > 0 else losses).append((name, gain))
        for words, key in (('the first war of its launch, as a player meets it', 'cold'), ("that country's first war in a launch", 'first')):
            off, on = ([w['ms'] for w in side if w[key] and (key == 'cold' or not w['cold'])] for side in both)
            if off and on:
                print('      %s: %s without it, %s with it' % (words, told_as(off), told_as(on)))
        # (the same war both ways: by the picture's length and the digest; the stamp apart)
        letters = [sorted({w['letters'] for w in side}) for side in both]
        digests = [{plain(w['digest']) for w in side} - {None} for side in both]
        if len(letters[0]) == 1 and letters[1] != letters[0]:
            other.append('%s: a picture of %s letters for %d' % (name, ' and '.join(map(str, letters[1])), letters[0][0]))
        elif len(letters[0]) > 1:
            print('      the wars begun WITHOUT the switch differ among themselves (pictures of %s letters): nothing is said of its likeness' % ' and '.join(map(str, letters[0])))
            blind += 1
        if not digests[0] or not digests[1]:
            blind += 1
        elif len(digests[0]) == 1 and digests[1] != digests[0]:
            other.append('%s: %s for %s' % (name, ' | '.join(sorted(digests[1] - digests[0])), next(iter(digests[0]))))
        stamps = [{w['digest'].get('stamp') for w in side if w['digest']} for side in both]
        if stamps[0] and stamps[1] and stamps[0] != stamps[1]:
            stamped.append(name)
    if not any(w['way'] == 1 and not w['first'] for w in wars) or not any(w['way'] == 0 and not w['first'] for w in wars):
        print('== NO READING: no war begun each way after the first of its country')
        return 0
    if stamped:
        print('   the stamp of the saved text differs for %s: a note of a fleet seen, which the picture thrown away left there; expected, and no letter of the picture' % ', '.join(stamped))
    if other:
        for line in other:
            print('== ANOTHER WAR WITH THE SWITCH: %s' % line[:300])
        print('== THE SWITCH STAYS 0, and the whole-game thread is to be told')
        return 0
    print('   %s' % ('the same war both ways: the pictures as long to the letter, the same month, money, armies, fleets and orders' if not blind else 'WHETHER IT IS THE SAME WAR could not be read everywhere: compare the pictures'))
    if losses:
        print('== A LOSS: %s' % '; '.join('%s %.0f ms' % (name, -gain) for name, gain in losses))
    elif gains:
        print('== A GAIN WHENEVER A NEW WAR IS BEGUN: %s' % '; '.join('%s %.0f ms' % one for one in gains))
    else:
        print('== NOT TO BE TOLD: with it and without it overlap everywhere')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
