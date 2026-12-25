#!/usr/bin/env python3
"""Which model files the game read in the frame that first showed them, and what that frame cost.

    python3 -I latereads.py <log or folder> [more ...]

The campaign reads its models' files ahead on a thread of its own (tc.Speed.ModelWarm: "Speed: model X read aside in
N ms"). A model that no queue named is read in the frame that first asks for it ("Speed: model X was read late, in the
frame that asked, N ms"), and that frame stands still for as long. For each log this says:

  - how many files the queue read ahead, and how long after the game's first line it was done;
  - the late reads at the table's first frame (before the queue began: behind the loading screen, seen by nobody);
  - the late reads after it, each with the seconds since the game's first line, the scene it fell in (the last line
    that names a battle), and the long frame the speed log tells of beside it, if any. These are the ones a player
    can meet: a carrier aircraft's first coming over a fleet, an air battle's opening;
  - with tc.Speed.ModelWarmSea, the carrier aircraft queued, and whether each was read aside.

It reads test flights and the sittings Brian plays alike (.log and .log.gz), needs no bill, and judges nothing.
A battle begun by a launch word (-TheaterSeaBattle=, -TheaterAirBattle=) opens before the queue has run: its late
reads say nothing of a played sitting, and the foot says so.
"""
import gzip
import os
import re
import sys

STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]\[\s*(\d+)\]')
ASIDE = re.compile(r'Speed: model (\S+) read aside in (\d+) ms')
LATE = re.compile(r'Speed: model (\S+) was read late, in the frame that asked, (\d+) ms')
LONG = re.compile(r'Speed: a long frame, (\d+) ms .*?SculptedRead ([\d.]+)')
QUEUED = re.compile(r'Speed: (\d+) carrier aircraft a sea battle can show are queued')
SCENE = re.compile(r'LogTheater: (?:Display: )?(Sea battle|Air battle|Land battle)\b')
WORDS = re.compile(r'-Theater(SeaBattle|AirBattle|LandLive|LandBattle)=')
CARRIED = ('Wildcat', 'Hellcat', 'Seafire', 'Dauntless', 'Devastator', 'Avenger', 'Kate', 'Val', 'Skua', 'Swordfish')


def seconds(m):
    d, h, mi, s, ms = int(m.group(3)), int(m.group(4)), int(m.group(5)), int(m.group(6)), int(m.group(7))
    return ((d * 24 + h) * 60 + mi) * 60 + s + ms / 1000.0


def lines_of(path):
    opener = gzip.open if path.endswith('.gz') else open
    with opener(path, 'rt', encoding='utf-8', errors='replace') as f:
        for line in f:
            yield line


def read(path):
    first = None
    aside, late, longs = [], [], []
    queued = None
    scene = 'the map'
    by_word = False
    for line in lines_of(path):
        m = STAMP.match(line)
        if not m or 'LogTheater' not in line:
            continue
        t = seconds(m)
        if first is None:
            first = t
        if t < first:
            t += 31 * 86400.0  # (a month's turn inside one log)
        if 'the launch words now:' in line and WORDS.search(line):
            by_word = True
        s = SCENE.search(line)
        if s:
            scene = s.group(1).lower()
        a = ASIDE.search(line)
        if a:
            aside.append((t - first, a.group(1), int(a.group(2))))
            continue
        b = LATE.search(line)
        if b:
            late.append({'at': t - first, 'name': b.group(1), 'ms': int(b.group(2)), 'scene': scene, 'frame': None})
            continue
        c = LONG.search(line)
        if c:
            longs.append((t - first, int(c.group(1)), float(c.group(2))))
            continue
        q = QUEUED.search(line)
        if q:
            queued = int(q.group(1))
    for one in late:
        near = [l for l in longs if -0.05 <= l[0] - one['at'] <= 1.0]
        if near:
            one['frame'] = max(near, key=lambda l: l[2])[1]
    return {'first': first, 'aside': aside, 'late': late, 'queued': queued, 'by_word': by_word}


def tell(path, got):
    name = os.path.basename(path)
    if got['first'] is None:
        print(f'{name}: no line of the game in it')
        return 0, 0
    aside, late = got['aside'], got['late']
    began = aside[0][0] if aside else None
    opening = [l for l in late if began is not None and l['at'] < began]
    after = [l for l in late if l not in opening]
    print(f'{name}')
    if aside:
        print(f'  read ahead by the queue: {len(aside)} files, {sum(a[2] for a in aside)} ms on its own thread, done {aside[-1][0]:.0f} s after the game\'s first line')
    else:
        print('  read ahead by the queue: none' + (' (a battle begun by a launch word: the queue had not run)' if got['by_word'] else ''))
    if opening:
        print(f'  read late at the table\'s first frame, behind the loading screen: {len(opening)} files, {sum(l["ms"] for l in opening)} ms')
    if after:
        print(f'  READ LATE AFTER THAT, in the frame that asked: {len(after)} reads, {sum(l["ms"] for l in after)} ms in all')
        for l in after:
            frame = f', the frame stood {l["frame"]} ms' if l['frame'] else ''
            print(f'    {l["at"]:7.1f} s  {l["name"]:<24} {l["ms"]:4d} ms  ({l["scene"]}{frame})')
    else:
        print('  read late after that: none')
    if got['queued'] is not None:
        read_aside = {a[1]: a[2] for a in aside}
        have = [f'{n} {read_aside[n]} ms' for n in CARRIED if n in read_aside]
        late_names = sorted({l['name'] for l in late if l['name'] in CARRIED})
        print(f'  tc.Speed.ModelWarmSea: {got["queued"]} carrier aircraft queued; read aside: {", ".join(have) if have else "none yet"}'
              + (f'; STILL READ LATE: {", ".join(late_names)}' if late_names else ''))
    return len(after), sum(l['ms'] for l in after)


def main(args):
    paths = []
    for arg in args:
        if os.path.isdir(arg):
            for name in sorted(os.listdir(arg)):
                if name.endswith('.log') or name.endswith('.log.gz'):
                    paths.append(os.path.join(arg, name))
        else:
            paths.append(arg)
    if not paths:
        print(__doc__)
        return 2
    many, took, by_word = 0, 0, 0
    for path in paths:
        got = read(path)
        n, ms = tell(path, got)
        many += n
        took += ms
        by_word += 1 if got['by_word'] and n else 0
    print(f'In all: {many} late reads after the table\'s first frame in {len(paths)} logs, {took} ms.'
          + (f' {by_word} of the logs with any are battles begun by a launch word, which open before the queue has run.' if by_word else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
