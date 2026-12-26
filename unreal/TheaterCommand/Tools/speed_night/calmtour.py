#!/usr/bin/env python3
"""calmtour.py: the tour of the others' month near the player, read from a log of the game: where the eye went after each stop.

Why (25 December 2026). The calm tour (tc.UI.SmoothMonth; Brian, 16 December: "right now its very choppy, clunky") eases
the eye from stop to stop and home. But each stop lays the whole war as it stood at that step in the very frame that
sends the eye on, and the month's last picture is laid in the frame that sends it home: on the whole world such a frame
stands still for some 0.4 to 0.6 s (the whole-game thread's reading of the Mac's logs of 24 December). The eye eases by
what is left of its way times the frame's seconds times its rate, 3.75 on the calm tour: a frame of 0.27 s or more is
the whole way in one step, a cut where a glide was meant. tc.Speed.SteadyGlide (0 as it comes) has a long frame count
as a thirtieth of a second on a calm travel: an eighth of the way.

The game says it itself, with the switch or without:
    Tour near him: stop K of N (NATION), the war as it stood then laid and the eye sent on, calmly|in a hurry
    Tour near him: over after K of N stops, the month's last picture laid and the eye sent home, calmly|in a hurry
    Calm travel: a frame of N ms fell in the eye's travel, and the eye went H hundredths of the way it had left in one
                 step (tc.Speed.SteadyGlide D)
A long frame is one over a tenth of a second with a way still to go. This reader sets each such frame beside the stop
or the tour's end it follows (within three seconds), launch by launch.

    python3 -I calmtour.py "<what this launch is>=<its log, .gz or not>" [...]

It says NO READING where a log has no line of the tour (a game without the lines, the option off, or nothing came near
him), or where no stop was calm. A CUT is a step of more than half the way that was left.
"""
import gzip
import re
import statistics
import sys
from datetime import datetime

HEAD = re.compile(r'^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):(\d{3})\]\[\s*(\d+)\](.*)')
STOP = re.compile(r'Tour near him: stop (\d+) of (\d+) \(([^)]*)\), .*, (calmly|in a hurry)\s*$')
OVER = re.compile(r'Tour near him: over after (\d+) of (\d+) stops, .*, (calmly|in a hurry)\s*$')
STALL = re.compile(r'Calm travel: a frame of (\d+) ms fell in the eye\'s travel, and the eye went (\d+) hundredths .*\(tc\.Speed\.SteadyGlide (\d)\)')
ENDED = re.compile(r'Speed: the rules took ([\d.]+) ms over endMonth')
AFTER = 3.0   # (s after a stop or the tour's end in which a long frame is its own)
CUT = 50      # (hundredths of the way left in one step: more is a cut)


def lines(path):
    """[(seconds, text)] of the log's dated lines."""
    out = []
    with (gzip.open if path.endswith('.gz') else open)(path, 'rt', encoding='utf-8', errors='replace') as f:
        for line in f:
            m = HEAD.match(line)
            if m:
                out.append((datetime.strptime(m[1], '%Y.%m.%d-%H.%M.%S').timestamp() + int(m[2]) / 1e3, m[4]))
    return out


def read(path):
    """The tour's places (stops and ends) with the long frames after each, the long frames with no place, the months ended, the switch."""
    places, loose, months, switch = [], [], 0, None
    for t, text in lines(path):
        if ENDED.search(text):
            months += 1
            continue
        m = STOP.search(text)
        if m:
            places.append({'t': t, 'what': 'stop %s of %s (%s)' % (m[1], m[2], m[3]), 'calm': m[4] == 'calmly', 'end': False, 'month': months, 'stalls': []})
            continue
        m = OVER.search(text)
        if m:
            places.append({'t': t, 'what': 'the way home after %s of %s stops' % (m[1], m[2]), 'calm': m[3] == 'calmly', 'end': True, 'month': months, 'stalls': []})
            continue
        m = STALL.search(text)
        if m:
            switch = int(m[3])
            stall = (int(m[1]), int(m[2]))
            if places and t - places[-1]['t'] <= AFTER:
                places[-1]['stalls'].append(stall)
            else:
                loose.append(stall)
    return places, loose, months, switch


def told(name, path):
    """Prints a launch; returns (calm places, those with a cut, the largest step, the long frames' ms) or None for no reading."""
    places, loose, months, switch = read(path)
    calm = [p for p in places if p['calm']]
    print('%s: %d months ended, %d stops of the tour near him and %d ways home, %d of them calm; tc.Speed.SteadyGlide %s' % (
        name, months, sum(1 for p in places if not p['end']), sum(1 for p in places if p['end']), len(calm),
        'not told (no long frame fell in a calm travel)' if switch is None else switch))
    if not places:
        print('    NO READING: the log has no "Tour near him:" line (a game without the lines, the option off, or nothing came near him)')
        return None
    if not calm:
        print('    NO READING: no stop was calm (the calm tour, tc.UI.SmoothMonth, is off in this launch, or every move was watched)')
        return None
    cuts, largest, ms = 0, 0, []
    print('    (each long frame after a stop: its ms and the hundredths of the way left that the eye went in that one step)')
    for p in calm:
        if not p['stalls']:
            print('    month %d, %s: no long frame fell in the eye\'s travel after it' % (p['month'], p['what']))
            continue
        step = max(h for _, h in p['stalls'])
        gone = 100.0
        for _, h in p['stalls']:
            gone *= 1.0 - h / 100.0
        cuts += 1 if step > CUT else 0
        largest = max(largest, step)
        ms += [m for m, _ in p['stalls']]
        print('    month %d, %s: %s; %.0f of its way gone as the table moved again%s' % (
            p['month'], p['what'], ', then '.join('%d ms and %d' % s for s in p['stalls']), 100.0 - gone, ': A CUT' if step > CUT else ''))
    if loose:
        print('    and %d long frames in a calm travel that follow no stop of the tour (a moment at the front, or a later stall): %s' % (
            len(loose), ', '.join('%d ms %d hundredths' % s for s in loose[:6])))
    if ms:
        print('    the long frames after a stop or the tour\'s end: %d, median %d ms, longest %d ms' % (len(ms), statistics.median(ms), max(ms)))
    return len(calm), cuts, largest, ms


def main(argv):
    if not argv or any('=' not in a for a in argv):
        print(__doc__)
        return 2
    seen = []
    for a in argv:
        name, path = a.split('=', 1)
        seen.append((name, told(name, path)))
    if any(got is None for _, got in seen):
        return 1
    for name, (calm, cuts, largest, ms) in seen:
        if not ms:
            print('== %s: NOTHING TO CURE HERE: no frame over a tenth of a second fell in the eye\'s calm travel (%d stops and ways home)' % (name, calm))
        elif cuts:
            print('== %s: THE CALM TOUR IS CUT: after %d of %d stops and ways home the eye went more than half its way in one step (the largest step %d hundredths)' % (name, cuts, calm, largest))
        else:
            print('== %s: THE EYE GLIDES: no step over %d hundredths of the way left (the largest %d), after frames of up to %d ms' % (name, CUT, largest, max(ms)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
