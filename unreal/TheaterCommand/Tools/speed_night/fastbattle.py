#!/usr/bin/env python3
"""fastbattle.py: whether a land battle fought live keeps the speed it is watched at, from the game's own words on its clock.

    fastbattle.py <the launch as the game comes> [<with both cures> [<with the clock eased alone>]]

Why (26 December 2026). At x4 a battle second lasts half a real one. The rules of the biggest campaign battles may take
longer over it than that; the clock then runs into the end of what they have decided, stands until the next half second of
battle is in, and runs again, about three times a second. Two cures, both 0 as the game comes: tc.Speed.EasePace slows the
clock evenly instead, tc.Speed.WideStride has the drawn men moved on every other step while the rules are short of time.

The game says every ten seconds or so how many battle seconds its clock was asked for and gave, how often and how long it
stood, and what a battle second takes the rules. Taken here: every such stretch at x2 or more, the first left out (the
rules are getting ahead then). Verdicts, for the launch as it comes: KEEPS UP (it gave 98 of 100 asked and stood less than
twice a minute: nothing to mend, the other launches are not needed) or FALLS BEHIND. For the others: SMOOTH (stood less
than twice a minute), STILL JERKS, and how much of the speed was won back or lost.
"""
import re
import sys
from datetime import datetime

CLOCK = re.compile(
    r'^\[(?P<day>\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):(?P<part>\d{3})\].*Land battle \(live\): the clock was asked for (?P<asked>[\d.]+) battle seconds and gave (?P<gave>[\d.]+); '
    r'it stood (?P<stands>\d+) times, (?P<stood>\d+) ms in all, (?P<longest>\d+) ms at the longest; the rules take (?P<ms>\d+) ms over a battle second, '
    r'the men moved on every (?P<stride>\d) of their steps; x(?P<x>[\d.]+), ease (?P<ease>\d), stride (?P<wide>\d)')
AHEAD = re.compile(r'Land battle \(live\): .*fought to (?P<to>[\d.]+) s, (?P<ahead>-?[\d.]+) s ahead of the picture')
HEAT = re.compile(r'Speed: the machine: heat (\w+)')
LIFE = 2.0  # (at x1 a battle second lasts two real ones: FLandBattleState::Life)
KEPT, FEW = 0.98, 2.0  # (the share of the speed that counts as kept, and the stands a minute that nobody would call jerks)


def moment(m):
    return datetime.strptime(m['day'], '%Y.%m.%d-%H.%M.%S').timestamp() + int(m['part']) / 1e3


class Launch:
    """One launch's stretches at x2 or more, without the first (the rules are still getting ahead) nor any that began at another speed."""

    def __init__(self, path):
        self.name = path.replace('\\', '/').rsplit('/', 1)[-1].replace('.log', '')
        self.rows, self.heat, self.there = [], '?', True
        ahead, last = None, None
        try:
            text = open(path, encoding='utf-8', errors='replace')
        except OSError:
            text, self.there = [], False
        for line in text:
            h, a, c = HEAT.search(line), AHEAD.search(line), CLOCK.match(line)
            self.heat = h[1] if h else self.heat
            ahead = (float(a['to']), float(a['ahead'])) if a else ahead
            if c:
                now = moment(c)
                row = {'secs': now - last if last else 0.0, 'to': ahead[0] if ahead else 0.0, 'ahead': ahead[1] if ahead else 0.0}
                row.update({k: float(c[k]) for k in ('asked', 'gave', 'stands', 'stood', 'longest', 'ms', 'stride', 'x', 'ease', 'wide')})
                # (the clock's own count of what it was asked for tells a stretch that was at this speed throughout)
                row['whole'] = row['secs'] > 0.0 and abs(row['asked'] / (row['secs'] * row['x'] / LIFE) - 1.0) < 0.15
                self.rows.append(row)
                last = now
        fast = [r for r in self.rows if r['x'] >= 2.0 and r['whole']]
        self.used = fast[1:]

    def sum(self, key):
        return sum(r[key] for r in self.used)

    def tell(self):
        """The figures of the stretches used, or None where there are too few."""
        if len(self.used) < 3:
            return None
        secs, asked = self.sum('secs'), self.sum('asked')
        return {'secs': secs, 'kept': self.sum('gave') / asked, 'x': self.used[0]['x'], 'stands': 60.0 * self.sum('stands') / secs, 'stood': self.sum('stood') / 1000.0 / secs,
                'longest': max(r['longest'] for r in self.used), 'ms': self.sum('ms') / len(self.used), 'most': max(r['ms'] for r in self.used),
                'ahead': min(r['ahead'] for r in self.used), 'wide': sum(r['stride'] >= 2.0 for r in self.used) / len(self.used),
                'ease': self.used[0]['ease'], 'switch': self.used[0]['wide'], 'to': self.used[-1]['to']}


def words(t):
    return ('%.0f s at x%.0f: it kept x%.2f (%.0f %% of the speed); the picture stood %.0f times a minute, %.0f %% of the time, %.0f ms at the longest; the rules %.0f ms over a battle second '
            '(%.0f at the most, %.0f are there); their lead down to %.1f s' % (
                t['secs'], t['x'], t['x'] * t['kept'], 100 * t['kept'], t['stands'], 100 * t['stood'], t['longest'], t['ms'], t['most'], 1000.0 * LIFE / t['x'], t['ahead']))


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    flights = [Launch(p) for p in sys.argv[1:4]]
    base = flights[0].tell()
    print('A big battle watched fast (tc.Speed.EasePace, tc.Speed.WideStride)')
    if not base:
        print('   NO READING: %s %s' % (flights[0].name, 'is not there' if not flights[0].there else 'has %d whole stretches at x2 or more, three are the least (%d lines of the clock in all)' % (
            len(flights[0].used), len(flights[0].rows))))
        return 1
    if base['ease'] or base['switch']:
        print('   NO READING: %s was flown with a cure on, so there is nothing to set the others against' % flights[0].name)
        return 1
    print('   as it comes   %s; heat %s' % (words(base), flights[0].heat))
    if base['kept'] >= KEPT and base['stands'] < FEW:
        print('   THE MAC KEEPS UP: nothing to mend at this size of battle; the other launches are not needed')
        return 0
    print('   as it comes the battle FALLS BEHIND%s' % (' and jerks' if base['stands'] >= FEW else ''))
    for launch, asked in zip(flights[1:], ('both cures', 'eased alone')):
        t = launch.tell()
        if not t:
            print('   %-13s NO READING: %s' % (asked, 'not flown' if not launch.there else '%d whole stretches at x2 or more' % len(launch.used)))
            continue
        print('   %-13s %s; the men on every other step %.0f %% of the time; heat %s' % (asked, words(t), 100 * t['wide'], launch.heat))
        if not t['ease'] or (asked == 'both cures') != bool(t['switch']):
            print('   %-13s NO READING: its switches stood at ease %d, stride %d' % ('', t['ease'], t['switch']))
            continue
        # (the same stretch of the battle in both: the rules' cost grows as the fight does)
        pace, was = t['x'] * t['kept'], base['x'] * base['kept']
        jerks = 'SMOOTH' if t['stands'] < FEW else 'STILL JERKS (%.0f stands a minute for %.0f)' % (t['stands'], base['stands'])
        won = 'x%.2f for x%.2f' % (pace, was)
        verdict = 'THE SPEED IS KEPT, ' + won if t['kept'] >= KEPT else 'faster, ' + won if pace > was + 0.05 else 'the same pace, ' + won if pace > was - 0.1 else 'SLOWER, ' + won
        print('   %-13s %s; %s' % ('', jerks, verdict))
    return 0


if __name__ == '__main__':
    sys.exit(main())
