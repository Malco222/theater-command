#!/usr/bin/env python3
"""The standing picture in an air raid's opening, read from a game log written with -TheaterSpeedLog.

    python3 raidstall.py raid-1.log [raid-2.log ...]

For each log: when the flyover begins, when the bombers near the eye take their close-up shapes (the log's line
"... close-up shapes made ..." is written in the frame in which more of them ask than a battle keeps, so that many were
made in that frame), and every frame over 100 ms in the four seconds after, with what the game thread, the draw thread
and the graphics chip took. The chip's figure in a long frame's line is of a frame or two before, so the chip's own
standing shows in the line after. Prints one line a log at the end to lay runs side by side."""
import re, sys

STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]\[\s*(\d+)\]')
LONG = re.compile(r'Speed: a long frame, ([\d.]+) ms \(game ([\d.]+), draw ([\d.]+), graphics chip ([\d.]+) ms\)')
MADE = re.compile(r'Air battle: finer (?:B-17|bombers and attack aircraft): (\d+) close-up shapes made')
HEAT = re.compile(r'Speed: the machine: heat (\w+) \((\d) of 4\)')


def clock(m):
    return int(m.group(4)) * 3600 + int(m.group(5)) * 60 + int(m.group(6)) + int(m.group(7)) / 1000.0


def read(path):
    begins = made = None
    count = 0
    heat = '?'
    longs = []
    for line in open(path, errors='replace'):
        m = STAMP.match(line)
        if not m:
            continue
        t = clock(m)
        if 'the flyover begins' in line and begins is None:
            begins = t
        h = HEAT.search(line)
        if h and made is None:
            heat = h.group(1)
        k = MADE.search(line)
        if k and made is None:
            made, count = t, int(k.group(1))
        f = LONG.search(line)
        if f:
            longs.append((t, int(m.group(8)), float(f.group(1)), float(f.group(2)), float(f.group(3)), float(f.group(4))))
    return begins, made, count, heat, longs


def main(paths):
    lines = []
    for path in paths:
        name = path.split('/')[-1]
        begins, made, count, heat, longs = read(path)
        print('== %s' % name)
        if made is None:
            print('   no close-up shapes line: no box came near, or the run is no raid')
            lines.append('%-24s none' % name)
            continue
        since = '%.1f s after the flyover begins' % (made - begins) if begins is not None else 'no flyover line'
        print('   %d close-up shapes made in one frame, %s (heat %s)' % (count, since, heat))
        # the log's stamp is the frame's end and its long frames are cut at 400 ms: the draw thread's figure is the frame's true length
        stall = [f for f in longs if made - 0.05 <= f[0] <= made + 4.0 and max(f[2], f[4]) >= 100.0]
        for t, frame, ms, game, draw, chip in stall:
            print('   +%.2f s frame %4d: game %7.1f ms, draw %7.1f ms, chip (of a frame before) %7.1f ms' % (t - made, frame, game, draw, chip))
        stood = sum(max(f[3], f[4]) for f in stall) / 1000.0
        worst_chip = max([f[5] for f in longs if made <= f[0] <= made + 4.5] or [0.0])
        print('   the picture stood %.2f s in %d frames; the chip\'s longest frame there %.0f ms' % (stood, len(stall), worst_chip))
        lines.append('%-24s %2d shapes  stood %.2f s in %d frames  (game thread at most %.0f ms, chip at most %.0f ms)  heat %s' % (
            name, count, stood, len(stall), max([f[3] for f in stall] or [0.0]), worst_chip, heat))
    print()
    for each in lines:
        print(each)


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main(sys.argv[1:])
