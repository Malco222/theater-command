#!/usr/bin/env python3
"""How long an air battle stands behind its black before it opens, and what the making of its aircraft takes of that.

    python3 raidopening.py speed-quickplanes-1.log="as it comes" speed-quickplanes-2.log=quick ...

Each launch's own lines, one launch under the other: the whole wait ("the opening held 5.70 s behind its black frame"),
its slowest frame, all the raid's aircraft made ready, and of those the new B-17's meshes, the parts that tear off her
and the painted types' own. Launches told by the same name are one kind of way, and the first name told is what the
others are set beside.

Then the soot: when an engine of the new B-17 burns, the streak behind it is a mesh made while the player watches, and
the frame that makes it is a long one. Every one is told with the ms its mesh took and the long frame it stood in, so
that the way that makes meshes faster can be judged there too. A log may be packed (.gz).

It ends "NO READING" where no launch told how long its opening held."""
import gzip, re, sys

STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]')
HELD = re.compile(r'Air battle: the opening held ([\d.]+) s behind its black frame \((\d+) frames, the slowest ([\d.]+) ms')
READY = re.compile(r"Air battle: the raid's (\d+) aircraft shapes made ready under the opening's black \((\d+) near and far shapes new this run\).* in (\d+) ms")
BODY = re.compile(r'Air battle: new B-17: her \d+ meshes made in (\d+) ms')
TORN = re.compile(r'Air battle: wings and tails that tear off: .*cut in (\d+) ms, their meshes made in (\d+) ms')
PAINTED = re.compile(r'Air battle: painted aircraft: (\w+): its \d+ meshes made in (\d+) ms')
SOOT = re.compile(r"Air battle: the soot behind the new B-17's engine \d, stage \d: \d+ ms on a thread, its mesh ([\d.]+) ms")
LONG = re.compile(r'Speed: a long frame, ([\d.]+) ms')
# the long frame a mesh stood in is told once that frame is over, 7 to 10 ms after the mesh's own line in the logs of 24 December
SAME = 0.1


def clock(m):
    return int(m.group(4)) * 3600 + int(m.group(5)) * 60 + int(m.group(6)) + int(m.group(7)) / 1000.0


def read(path):
    out = {'held': None, 'slowest': None, 'ready': None, 'shapes': None, 'body': None, 'torn': None, 'painted': [], 'soot': []}
    waiting = None
    with (gzip.open if path.endswith('.gz') else open)(path, 'rt', errors='replace') as f:
        for line in f:
            stamp = STAMP.match(line)
            if not stamp:
                continue
            at = clock(stamp)
            m = HELD.search(line)
            if m and out['held'] is None:
                out['held'], out['slowest'] = float(m.group(1)) * 1000, float(m.group(3))
                continue
            m = READY.search(line)
            if m and out['ready'] is None:
                out['shapes'], out['ready'] = int(m.group(1)), float(m.group(3))
                continue
            m = BODY.search(line)
            if m and out['body'] is None:
                out['body'] = float(m.group(1))
                continue
            m = TORN.search(line)
            if m and out['torn'] is None:
                out['torn'] = float(m.group(2))
                continue
            m = PAINTED.search(line)
            if m:
                out['painted'].append((m.group(1), float(m.group(2))))
                continue
            m = SOOT.search(line)
            if m:
                waiting = [at, float(m.group(1)), None]
                out['soot'].append(waiting)
                continue
            m = LONG.search(line)
            if m and waiting:
                if at - waiting[0] <= SAME:
                    waiting[2] = float(m.group(1))
                waiting = None
    return out


def middle(numbers):
    s = sorted(numbers)
    return (s[(len(s) - 1) // 2] + s[len(s) // 2]) / 2.0


def main(args):
    kinds, runs = [], {}
    for a in args:
        path, _, kind = a.partition('=')
        kind = kind or 'the raid'
        try:
            one = read(path)
        except OSError as e:
            print('    %s: not read (%s)' % (path, e.strerror))
            continue
        if kind not in runs:
            kinds.append(kind)
            runs[kind] = []
        runs[kind].append(one)
        name = path.rsplit('/', 1)[-1]
        if one['held'] is None:
            print('    %s (%s): the log has no "the opening held": the raid never opened, or the game stopped before' % (name, kind))
            continue
        painted = ', '.join('%s %.0f' % p for p in one['painted'])
        told = lambda key: '?' if one[key] is None else '%.0f' % one[key]
        print('    %s (%s): black for %.0f ms, its slowest frame %.0f; %s aircraft made ready in %s ms, of it the new B-17 %s, her torn parts %s, the painted types\' own %s' % (
            name, kind, one['held'], one['slowest'], one['shapes'] or '?', told('ready'), told('body'), told('torn'), painted or '?'))
    print()
    base = None
    for kind in kinds:
        some = [r for r in runs[kind] if r['held'] is not None]
        if not some:
            continue
        ready = [r['ready'] for r in some if r['ready'] is not None]
        here = (middle([r['held'] for r in some]), middle(ready) if ready else None)
        line = '    == %s: black for %.2f s in the middle of %d launch%s' % (kind, here[0] / 1000, len(some), '' if len(some) == 1 else 'es')
        if len(some) > 1:
            line += ' (%.2f s apart)' % ((max(r['held'] for r in some) - min(r['held'] for r in some)) / 1000)
        if here[1] is not None:
            line += ', the aircraft %.2f s of it' % (here[1] / 1000)
        if base is None:
            base = here
        else:
            line += ': %+.2f s on the wait' % ((here[0] - base[0]) / 1000)
            if here[1] is not None and base[1] is not None:
                line += ', %+.2f s on the aircraft' % ((here[1] - base[1]) / 1000)
        print(line)
    for kind in kinds:
        soot = [s for r in runs[kind] for s in r['soot']]
        if soot:
            stood = [s[2] for s in soot if s[2] is not None]
            print('    -- %s: soot behind a burning engine made %d times in sight: its mesh %.0f ms in the middle, %.0f at the most; %d of them in a long frame%s' % (
                kind, len(soot), middle([s[1] for s in soot]), max(s[1] for s in soot), len(stood), ', %.0f ms in the middle, %.0f at the most' % (middle(stood), max(stood)) if stood else ''))
    if base is None:
        print('    NO READING: no launch told how long its opening held')
        return 1
    return 0


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1:]))
