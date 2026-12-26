#!/usr/bin/env python3
"""memside.py: what two flights left of the Mac's memory, side by side, from the watcher's files (wiredwatch.py).

Why (25 December 2026). A switch that only saves memory (tc.Speed.LeanStill: the map's largest still models give
Unreal's editing copy of their points back, 96 bytes a point) shows in no frame time of a short flight. It shows in
what the Mac has left: more pages free, fewer pressed into the compressor, fewer written out. Those are the Mac's own
counts for all programs together, so two launches differ by themselves: a difference under some 150 MB says nothing.

For each file: the middle of the run's middle half (so that the launch and the end are left out) for the pages free,
wired down and held by the compressor, in MB, and over the whole run how many pages were pressed, unpressed and
written out. Then every later file against the first. It reads and prints, nothing else.

    python3 -I memside.py <first.tsv> <second.tsv> [...]
"""
import statistics as st
import sys

SAYS_NOTHING_MB = 150.0
LEVELS = (('free', 'free'), ('wired', 'wired down'), ('compressor', 'in the compressor'))
COUNTS = (('compressions', 'pressed'), ('decompressions', 'unpressed'), ('pageouts', 'paged out'), ('swapouts', 'swapped out'))


def read(path):
    page = 16384
    rows = []
    with open(path, errors='replace') as lines:
        for line in lines:
            if line.startswith('# page '):
                try:
                    page = int(line.split()[2])
                except (IndexError, ValueError):
                    pass
                continue
            parts = line.rstrip('\n').split('\t')
            if len(parts) < 4 or parts[1] != 'vm':
                continue
            try:
                t = float(parts[0])
                row = {k: int(v) for k, v in (kv.split('=', 1) for kv in parts[3].split(';') if '=' in kv)}
            except ValueError:
                continue
            rows.append((t, row))
    return page, rows


def told(path):
    """(name, {level: MB}, {count: MB}, seconds) or (name, None, why, 0)."""
    name = path.rsplit('/', 1)[-1]
    try:
        page, rows = read(path)
    except OSError as e:
        return name, None, 'NOT READ (%s)' % (e.strerror or e), 0.0
    if len(rows) < 8:
        return name, None, 'no readings in it (was the watcher run on the Mac, beside the flight?)', 0.0
    t0, t1 = rows[0][0], rows[-1][0]
    mid = [r for (t, r) in rows if t0 + 0.25 * (t1 - t0) <= t <= t0 + 0.75 * (t1 - t0)]
    mb = page / (1024.0 * 1024.0)
    levels = {k: st.median(r[k] for r in mid if k in r) * mb for (k, _) in LEVELS if any(k in r for r in mid)}
    counts = {k: (rows[-1][1][k] - rows[0][1][k]) * mb for (k, _) in COUNTS if k in rows[0][1] and k in rows[-1][1]}
    return name, levels, counts, t1 - t0


def main(argv):
    if len(argv) < 3:
        print(__doc__.strip())
        return 2
    all_ = [told(p) for p in argv[1:]]
    print("The Mac's memory beside %d flights (all programs together; MB):" % len(all_))
    for (name, levels, counts, span) in all_:
        if levels is None:
            print('  %s: %s' % (name, counts))
            continue
        print('  %s (%.0f s watched): at the middle %s; over the run %s' % (
            name, span, ', '.join('%.0f %s' % (levels[k], w) for (k, w) in LEVELS if k in levels) or 'no level read',
            ', '.join('%.0f %s' % (counts[k], w) for (k, w) in COUNTS if k in counts) or 'no count read'))
    first = all_[0]
    if first[1] is None:
        print('  the first file gave nothing: no flight can be set against it')
        return 0
    for (name, levels, counts, _) in all_[1:]:
        if levels is None:
            continue
        diff = ['%+.0f %s' % (levels[k] - first[1][k], w) for (k, w) in LEVELS if k in levels and k in first[1]]
        more = ['%+.0f %s' % (counts[k] - first[2][k], w) for (k, w) in COUNTS if k in counts and k in first[2]]
        free = levels.get('free', 0.0) - first[1].get('free', 0.0)
        squeezed = levels.get('compressor', 0.0) - first[1].get('compressor', 0.0)
        if max(abs(free), abs(squeezed)) < SAYS_NOTHING_MB:
            word = 'under %.0f MB either way: two launches differ by that themselves, so this says nothing' % SAYS_NOTHING_MB
        elif free > 0 or squeezed < 0:
            word = 'the Mac had MORE room in this flight'
        else:
            word = 'the Mac had LESS room in this flight'
        print('  %s against %s: %s; over the run %s  ->  %s' % (name, first[0], ', '.join(diff) or 'nothing to compare', ', '.join(more) or 'nothing to compare', word))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
