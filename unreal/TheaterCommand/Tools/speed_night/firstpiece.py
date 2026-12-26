#!/usr/bin/env python3
"""firstpiece.py: what a live land battle's opening and its first piece of news cost, log by log. IT ONLY READS.

  python3 -I firstpiece.py A.log [B.log ...]        (a .log.gz is read too)

Why: on the Mac a live land battle stands twice before its armies show. First the frame that lays the field (4.4 to
7.5 s in the night of 25 December 2026), then, about ten frames later, the frame that takes the rules' first piece:
0.5 to 1.3 s, in which the dressed men's parts are made (about 4 ms a part) and the vehicles' bodies (about 4 ms a
vehicle). A reset in the setup step that brings new sets stands again. The game's own lines say so; since the head of
25 December two more say where the time inside the two makers goes:

  Land battle: the dressed men's N meshes (P points, T triangles) took A ms laid into the engine's description and
      B in the engine's build; the parts' components C, the inks and their pictures D, the rest E
  Land battle: N bodies of V vehicles made in M ms (P points): their components A, the points laid B, the sections
      handed to the engine C, the vehicles' inks D, the far crowd's enlisting E, the rest F

For each log this prints the field's frame as the game itemised it, the first piece and every later slow one, and for
each maker THE DEAR PART: the count that took most. "the points laid" and "laid into the engine's description" are
plain arithmetic that other cores could do; the engine's build, the components and the sections want the game thread.
A log of a game without the two lines says so and gives the rest.
"""
import gzip
import os
import re
import sys

OPENED = re.compile(r"Land battle: (.+?) opened: the ground built in ([\d.]+) s and laid in ([\d.]+) s, the men in ([\d.]+) s \((\d+)\), the tanks in ([\d.]+) s \((\d+)\)")
PIECE = re.compile(r"Land battle \(live\): a slow piece.*?, (\d+) ms at ([\d.]+) s \((\d+) KB(.*?), piece \d+ of this frame; (\d+) men, (\d+) tracks, (\d+) vehicles, (\d+) new\): "
                   r"read (\d+), play (\d+), men (\d+), crowd (\d+), tanks (\d+), mapped and bodies made (\d+)")
CLOTH = re.compile(r"Land battle: the men dressed in cloth: (\d+) sets, (\d+) parts made now, (\d+) in all, bones for (\d+) men; (\d+) ms")
CLOTH_SPLIT = re.compile(r"Land battle: the dressed men's (\d+) meshes \((\d+) points, (\d+) triangles\) took (\d+) ms laid into the engine's description and (\d+) in the engine's build; "
                         r"the parts' components (\d+), the inks and their pictures (\d+), the rest (\d+)")
BODIES = re.compile(r"Land battle: (\d+) bodies of (\d+) vehicles made in (\d+) ms \((\d+) points\): their components (\d+), the points laid (\d+), "
                    r"the sections handed to the engine (\d+), the vehicles' inks (\d+), the far crowd's enlisting (\d+), the rest (\d+)")
CLOTH_NAMES = ("laid into the engine's description", "the engine's build", "the parts' components", "the inks and their pictures", "the rest")
BODY_NAMES = ("their components", "the points laid", "the sections handed to the engine", "the vehicles' inks", "the far crowd's enlisting", "the rest")
# (what other cores could do: plain arithmetic over points, no object of the engine's touched)
OTHER_CORES = {"laid into the engine's description", "the points laid"}


def lines_of(path):
    opener = gzip.open if path.endswith('.gz') else open
    with opener(path, 'rt', encoding='utf-8', errors='replace') as f:
        for line in f:
            yield line


def dear(names, values):
    """The count that took most, its share, and the share other cores could do."""
    total = sum(values)
    if total <= 0:
        return 'nothing measurable', 0.0
    k = max(range(len(values)), key=lambda i: values[i])
    could = sum(v for n, v in zip(names, values) if n in OTHER_CORES)
    return '%s, %d of %d ms (%d%%)' % (names[k], values[k], total, round(100.0 * values[k] / total)), 100.0 * could / total


def read(path):
    got = {'opened': None, 'pieces': [], 'cloth': [], 'split': [], 'bodies': []}
    for line in lines_of(path):
        if 'Land battle' not in line:
            continue
        m = OPENED.search(line)
        if m:
            got['opened'] = got['opened'] or m.groups()
            continue
        m = PIECE.search(line)
        if m:
            got['pieces'].append(m.groups())
            continue
        m = CLOTH_SPLIT.search(line)
        if m:
            got['split'].append([int(x) for x in m.groups()])
            continue
        m = CLOTH.search(line)
        if m:
            got['cloth'].append([int(x) for x in m.groups()])
            continue
        m = BODIES.search(line)
        if m:
            got['bodies'].append([int(x) for x in m.groups()])
    return got


def tell(path):
    name = os.path.basename(path)
    for end in ('.gz', '.log'):
        if name.endswith(end):
            name = name[:-len(end)]
    got = read(path)
    if not got['opened'] and not got['pieces'] and not got['cloth']:
        print('%s: no live land battle in this log' % name)
        return
    if got['opened']:
        field, built, laid, men, _, tanks, _ = got['opened']
        print('%s: %s: the field\'s frame: the ground built %s s and laid %s s, then the men %s s and the tanks %s s with nobody on the field yet' % (name, field, built, laid, men, tanks))
    else:
        print('%s: the field\'s own line is not in this log' % name)
    first = [p for p in got['pieces'] if float(p[1]) == 0.0]
    later = [p for p in got['pieces'] if float(p[1]) != 0.0]
    for p in first[:1]:
        print('    THE FIRST PIECE STOOD %s ms (%s men, %s vehicles): the dressed men %s, the bodies and their mapping %s, the rest %d' % (
            p[0], p[4], p[6], p[11], p[13], int(p[0]) - int(p[11]) - int(p[13])))
    if not first:
        print('    no slow first piece (under 50 ms, or the battle is not a live one)')
    for p in later:
        what = 'a reset' if 'a reset' in p[3] else 'in the fight'
        print('    a later slow piece, %s: %s ms at %s s: read %s, men %s, the dressed men %s, tanks %s, the bodies and their mapping %s' % (what, p[0], p[1], p[8], p[10], p[11], p[12], p[13]))
    parts = sum(c[1] for c in got['cloth'])
    ms = sum(c[4] for c in got['cloth'])
    if parts:
        print('    the dressed men: %d parts made in %d ms over %d growth%s, %.1f ms a part' % (parts, ms, len(got['cloth']), '' if len(got['cloth']) == 1 else 's', ms / parts))
    if got['split']:
        sums = [sum(s[k] for s in got['split']) for k in range(8)]
        word, could = dear(CLOTH_NAMES, sums[3:8])
        print('        %d meshes of %d points: %s' % (sums[0], sums[1], ', '.join('%s %d' % (n, v) for n, v in zip(CLOTH_NAMES, sums[3:8]))))
        print('        THE DEAR PART: %s; other cores could do %d%% of it' % (word, round(could)))
    elif parts:
        print('        this game has not the line that splits that time (it comes with the head of 25 December)')
    if got['bodies']:
        sums = [sum(b[k] for b in got['bodies']) for k in range(10)]
        word, could = dear(BODY_NAMES, sums[4:10])
        print('    the bodies: %d of %d vehicles made in %d ms, %.1f ms a vehicle (%d points): %s' % (
            sums[0], sums[1], sums[2], sums[2] / max(1, sums[1]), sums[3], ', '.join('%s %d' % (n, v) for n, v in zip(BODY_NAMES, sums[4:10]))))
        print('        THE DEAR PART: %s; other cores could do %d%% of it' % (word, round(could)))
    elif first:
        print('    the bodies: this game has not the line that splits their time (it comes with the head of 25 December)')


def main():
    paths = [a for a in sys.argv[1:] if not a.startswith('-')]
    if not paths:
        sys.stderr.write(__doc__)
        return 2
    for path in paths:
        try:
            tell(path)
        except OSError as why:
            print('%s: not read: %s' % (os.path.basename(path), why))
    return 0


if __name__ == '__main__':
    sys.exit(main())
