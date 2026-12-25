#!/usr/bin/env python3
"""monthends.py: every month's end in a log of the game: which month, how long the rules took, and whether the map moved on.

Why (25 December 2026). Late in a war on the whole world the other countries' month takes the rules many seconds. They
play it in a helper of their own, so the map should go on at its usual pace: that is what a player sees while he waits.
The speed log says the rules' time in one line ("Speed: the rules took N ms over endMonth") and nothing of the frames
in it, but every line of the log carries the number of its frame, counted to 999 and round again. Between the lines
that stand inside the wait the frames are counted from those numbers.

For each month's end: the month played, the rules' seconds, the frames a second while they worked, the longest frame
of that time as far as the log names it (it names frames over its own bar), and the longest in the three seconds
after, when the new month is laid on the map. The month comes from the turn the game's trade book is read for just
after ("Bargains: the book for turn N"; turn 1 is September 1939); a log without that line gets no name for it.

    python3 -I monthends.py <a log of the game, .gz or not> [...]
"""
import gzip
import re
import sys
from datetime import datetime

MONTH_NAMES = ('January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December')
HEAD = re.compile(r'^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):(\d{3})\]\[\s*(\d+)\](.*)')
ENDED = re.compile(r'Speed: the rules took ([\d.]+) ms over endMonth')
TURN = re.compile(r'Bargains: the book for turn (\d+) read')
LONG = re.compile(r'Speed: a long frame, (\d+) ms')
OPENED = re.compile(r'Steps: \d+ \(line \d+\) (?:load|start) (\S+)')
MAP = re.compile(r'Campaign data: (\d+) regions')
AFTER = 3.0      # (s after the answer in which the new month is laid)
TURN_IN = 20.0   # (s after the answer in which the trade book is looked for)


def month(turn):
    """The month a turn plays: turn 1 is September 1939."""
    at = 8 + turn - 1
    return '%s %d' % (MONTH_NAMES[at % 12], 1939 + at // 12)


def lines(path):
    """[(seconds, frames since the log's first, text)] of the log's dated lines."""
    out, last, turns = [], 0, 0
    with (gzip.open if path.endswith('.gz') else open)(path, 'rt', encoding='utf-8', errors='replace') as f:
        for line in f:
            m = HEAD.match(line)
            if not m:
                continue
            frame = int(m[3])
            if frame < last:
                turns += 1
            last = frame
            out.append((datetime.strptime(m[1], '%Y.%m.%d-%H.%M.%S').timestamp() + int(m[2]) / 1e3, turns * 1000 + frame, m[4]))
    return out


def month_ends(log):
    """One dict a month's end, in the log's order."""
    out, war = [], ''
    for i, (t, frame, text) in enumerate(log):
        m = OPENED.search(text)
        if m:
            war = re.sub(r'(\.save)?(\.json)?:?$', '', m[1])
        m = ENDED.search(text)
        if not m:
            continue
        ms = float(m[1])
        got = {'war': war, 'ms': ms, 'fps': None, 'worst': 0, 'laid': 0, 'turn': None}
        j = i
        while j > 0 and log[j - 1][0] >= t - ms / 1e3:
            j -= 1
            n = LONG.search(log[j][2])
            if n:
                got['worst'] = max(got['worst'], int(n[1]))
        # (from the last line before the wait, where one stands within a second of its start, else from the first inside
        # it, to the answer's own: a second of the wait at least, or the count says nothing)
        if j > 0 and log[j - 1][0] >= t - ms / 1e3 - 1.0:
            j -= 1
        if t - log[j][0] >= 1.0:
            got['fps'] = (frame - log[j][1]) / (t - log[j][0])
        for u, _, after in log[i + 1:]:
            if u > t + TURN_IN or ENDED.search(after):
                break
            n = LONG.search(after)
            if n and u <= t + AFTER:
                got['laid'] = max(got['laid'], int(n[1]))
            n = TURN.search(after)
            if n and got['turn'] is None:
                got['turn'] = int(n[1]) - 1  # (the book is read for the new month)
        out.append(got)
    return out


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    for path in sys.argv[1:]:
        log = lines(path)
        ends = month_ends(log)
        regions = next((m[1] for m in (MAP.search(x[2]) for x in log) if m), None)
        print('%s: %d month%s ended%s' % (path.split('/')[-1], len(ends), '' if len(ends) == 1 else 's', ', a map of %s provinces' % regions if regions else ''))
        for e in ends:
            name = month(e['turn']) if e['turn'] else 'a month without a name'
            pace = 'too short to count its frames' if e['fps'] is None else '%.0f frames a second meanwhile%s' % (e['fps'], ', the longest %d ms' % e['worst'] if e['worst'] else '')
            print('  %-15s the rules took %5.1f s; %s; laying the new month: %s%s' % (name, e['ms'] / 1e3, pace, 'the longest frame %d ms' % e['laid'] if e['laid'] else 'no long frame', '   [%s]' % e['war'] if e['war'] else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main())
