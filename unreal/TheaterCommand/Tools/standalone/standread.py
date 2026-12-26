#!/usr/bin/env python3
"""standread.py: the game run as a program of its own, read against the same sitting run inside Unreal's editor.

Beside package.sh (which builds the stand-alone trial) and run.sh (which starts it). This reads the logs of launches
flown both ways: the same scene, the same steps, the same launch words but for -game.

    python3 -I standread.py "in the editor"=<log> [more] "stand-alone"=<log> [more]     (.log or .log.gz)

The first kind named is what the others are held against. A kind may be given several launches (name it again): its
figures are then the middle one of them, with the least and the most. For every kind:
  what program wrote the log (the editor's, or one of its own), the engine's "(Engine Initialization) Total time",
  the campaign table's build, the libraries loaded and plugins mounted, the asset search, the lines of the cache
  store and of the shader compiler (work a stand-alone game should not have), the speed log's frames a second with
  the game's, the draw thread's and the graphics chip's share, the long frames, and the memory the game holds.
And against the first kind:
  DID NOT START            a launch whose log never says "Engine is initialized": nothing else of it is judged
  NOT A PROGRAM OF ITS OWN a kind called stand-alone whose log was written by the editor's program after all
  THE PICTURE MAY DIFFER   a line that says a material fell back to the engine's grey one, or a shader was not there.
                           In the editor's program a material is finished the moment something asks for it; a cooked
                           game has only what the cook prepared. One such line and the pictures are not the same.
  NEW IN ITS LOG           a complaint (error, warning, something failed, missing or not found) that every launch of
                           the kind has and no launch of the first kind: read each one. A file the game reaches for
                           and the pack did not carry shows here (reaches.py says what it should carry).
  gone from its log        complaints the first kind has and this one not
  the rules                whether they run in the Mac's own JavaScript shell (the helper) or inside the game: a
                           stand-alone game that cannot write the helper's doorway file falls back to inside, and a
                           month's end then takes far longer. That is a fault of the pack, not a price.
What this cannot say: whether the pictures ARE the same (set the sitting's pictures side by side), and what a long
evening does to memory. A launch's total swings by seconds from launch to launch (11 to 27 s in December's nights):
price it over several launches each way. Run with python3 -I. Standard library only.
"""
import gzip
import re
import statistics
import sys

READY = 'Engine is initialized'
TOTAL = re.compile(r'\(Engine Initialization\) Total time: ([\d.]+) seconds')
TABLE = re.compile(r'Campaign table built in ([\d.]+) s')
LEVEL = re.compile(r'Bringing up level for play took: ([\d.]+)')
GATHER = re.compile(r'AssetRegistryGather time ([\d.]+)s')
MOUNT = re.compile(r'LogPluginManager: Mounting (?:Engine|Project) plugin ([A-Za-z0-9_]+)')
LIBRARY = re.compile(r"InternalLoadLibrary: '([^']+)'")
SPEED = re.compile(r'Speed: ([\d.]+) s, ([\d.]+) frames a second \(worst frame ([\d.]+) ms; (\d+) of (\d+) over 33 ms.*?\); '
                   r'game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms')
LONG = 'Speed: a long frame'
HOLDS = re.compile(r'the game holds (\d+) MB of memory')
STORE = re.compile(r'LogZenServiceInstance|LogDerivedDataCache|LogZenStore')
SHADERS = re.compile(r'LogShaderCompilers|ShaderCompileWorker')
PICTURE = re.compile(r"Default Material will be used|missing bUsedWith|needed to have new flag set|[Mm]issing cached shader ?map|"
                     r"[Ff]ailed to find shader|shader map .*(?:missing|incomplete)|is missing shader|[Uu]sing default material")
COMPLAINT = re.compile(r"Error|Warning|Fatal|[Ee]nsure|[Ff]ailed|[Uu]nable to|[Cc]an't find|[Cc]annot find|[Cc]ould not|"
                       r"[Cc]ouldn't|[Mm]issing|[Nn]ot found|[Nn]o such file|[Uu]nknown (?:class|struct|property|module|plugin)")
STAMPED = re.compile(r'^\[\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d{3}\]\[ *\d+\]')
SHOWN = 40


def plain(line):
    """A log line without what differs from launch to launch: its stamp, its numbers."""
    line = STAMPED.sub('', line)
    line = re.sub(r'0x[0-9A-Fa-f]+', '#', line)
    line = re.sub(r'\d+(?:\.\d+)?', '#', line)
    return re.sub(r'\s+', ' ', line).strip()


def text_of(path):
    opener = gzip.open if path.endswith('.gz') else open
    with opener(path, 'rt', errors='replace') as f:
        return f.read()


def read(path):
    """One launch out of its log."""
    text = text_of(path)
    lines = text.split('\n')
    mounted = []
    for m in MOUNT.finditer(text):
        if m.group(1) not in mounted:
            mounted.append(m.group(1))
    if 'UnrealEditor' in text:
        program = "the editor's"
    elif 'LogPakFile' in text or 'LogIoDispatcher' in text or 'IoStore' in text:
        program = 'its own'
    else:
        program = 'not told'
    speeds = [tuple(float(x) for x in m.groups()) for m in SPEED.finditer(text)]
    holds = [int(x) for x in HOLDS.findall(text)]
    total, table, level, gather = TOTAL.search(text), TABLE.search(text), LEVEL.search(text), GATHER.search(text)
    complaints, picture = set(), set()
    for line in lines:
        if PICTURE.search(line):
            picture.add(plain(line))
        if COMPLAINT.search(line) and 'InternalLoadLibrary' not in line and 'Command Line:' not in line:
            complaints.add(plain(line))
    if "Rules: running in the Mac's own JavaScript shell" in text:
        rules = 'helper'
    elif 'Rules: running inside the game' in text:
        rules = 'inside'
    else:
        rules = None
    return {
        'path': path, 'program': program, 'ready': READY in text or 'LogInit:' not in text,
        'thin': 'LogInit:' not in text,          # (a log kept with the game's own lines only: the engine's are not in it)
        'total': float(total.group(1)) if total else None,
        'table': float(table.group(1)) if table else None,
        'level': float(level.group(1)) if level else None,
        'gather': float(gather.group(1)) if gather else None,
        'libs': len(LIBRARY.findall(text)), 'plugins': len(mounted),
        'store': sum(1 for line in lines if STORE.search(line)),
        'refused': text.count('Insufficient Storage'),
        'shader_lines': sum(1 for line in lines if SHADERS.search(line)),
        'fps': statistics.median([s[1] for s in speeds]) if speeds else None,
        'game': statistics.median([s[5] for s in speeds]) if speeds else None,
        'draw': statistics.median([s[6] for s in speeds]) if speeds else None,
        'chip': statistics.median([s[7] for s in speeds]) if speeds else None,
        'over': sum(s[3] for s in speeds) if speeds else None,
        'frames': sum(s[4] for s in speeds) if speeds else None,
        'long': text.count(LONG),
        'holds_first': holds[0] if holds else None,
        'holds_most': max(holds) if holds else None,
        'rules': rules, 'complaints': complaints, 'picture': picture,
    }


def spread(values, unit, places=2):
    """The middle one of several, with the least and the most where they differ."""
    values = [v for v in values if v is not None]
    if not values:
        return 'not said'
    fmt = '%%.%df' % places
    mid = fmt % statistics.median(values)
    if len(values) > 1 and min(values) != max(values):
        return '%s%s (%s to %s)' % (mid, unit, fmt % min(values), fmt % max(values))
    return mid + unit


def middle(values):
    values = [v for v in values if v is not None]
    return statistics.median(values) if values else None


def against(a, b, unit, places=1, more_is_good=False):
    """How b stands against a, in words."""
    if a is None or b is None:
        return 'not to be said'
    d = b - a
    fmt = '%%.%df' % places
    if abs(d) < 0.5 * 10 ** -places:
        return 'the same'
    word = ('more' if d > 0 else 'less') if more_is_good == (d > 0) else ('MORE' if d > 0 else 'LESS')
    return '%s%s %s' % (fmt % abs(d), unit, word)


def main(argv):
    kinds, order = {}, []
    for arg in argv:
        if '=' not in arg:
            sys.stderr.write(__doc__)
            return 2
        kind, path = arg.split('=', 1)
        if kind not in kinds:
            kinds[kind] = []
            order.append(kind)
        kinds[kind].append(read(path))
    if len(order) < 1:
        sys.stderr.write(__doc__)
        return 2
    base_kind = order[0]
    base = [x for x in kinds[base_kind] if x['ready']]
    verdicts = []
    for kind in order:
        all_of = kinds[kind]
        runs = [x for x in all_of if x['ready']]
        print('%s: %d launch%s' % (kind, len(all_of), '' if len(all_of) == 1 else 'es'))
        for x in all_of:
            if not x['ready']:
                print('  DID NOT START  %s' % x['path'])
                verdicts.append('%s: DID NOT START (%s)' % (kind, x['path']))
        if not runs:
            continue
        for x in runs:
            if x['thin']:
                print("  (%s carries the game's own lines only, none of the engine's: its start is not to be read)" % x['path'])
        programs = sorted({x['program'] for x in runs})
        print('  written by: %s program' % ' and '.join(programs))
        if 'stand' in kind.lower() and "the editor's" in programs:
            print("  NOT A PROGRAM OF ITS OWN: this log was written by the editor's program")
            verdicts.append('%s: NOT A PROGRAM OF ITS OWN' % kind)
        print('  the engine\'s start: %s; the campaign table %s; the level brought up in %s'
              % (spread([x['total'] for x in runs], ' s'), spread([x['table'] for x in runs], ' s'), spread([x['level'] for x in runs], ' s')))
        print('  libraries loaded %s, plugins mounted %s, the asset search %s'
              % (spread([x['libs'] for x in runs], '', 0), spread([x['plugins'] for x in runs], '', 0),
                 spread([x['gather'] for x in runs], ' s') if any(x['gather'] is not None for x in runs) else 'not run'))
        print("  lines of the cache store %s (refusals for want of room: %s), of the shader compiler %s"
              % (spread([x['store'] for x in runs], '', 0), spread([x['refused'] for x in runs], '', 0), spread([x['shader_lines'] for x in runs], '', 0)))
        if any(x['fps'] is not None for x in runs):
            over, frames = sum(x['over'] or 0 for x in runs), sum(x['frames'] or 0 for x in runs)
            print('  the speed log: %s frames a second; game %s, draw %s, graphics chip %s; %d of %d frames over 33 ms (%.1f%%); %s long frames'
                  % (spread([x['fps'] for x in runs], '', 1), spread([x['game'] for x in runs], ' ms', 1), spread([x['draw'] for x in runs], ' ms', 1),
                     spread([x['chip'] for x in runs], ' ms', 1), over, frames, 100.0 * over / frames if frames else 0.0,
                     spread([x['long'] for x in runs], '', 0)))
        else:
            print('  the speed log: no line (the launch had no -TheaterSpeedLog, or ended before its first five seconds)')
        print('  memory the game holds: %s at its first reading, %s at its most'
              % (spread([x['holds_first'] for x in runs], ' MB', 0), spread([x['holds_most'] for x in runs], ' MB', 0)))
        ways = sorted({x['rules'] or 'not said' for x in runs})
        print('  the rules: %s' % ', '.join({'helper': "in the Mac's own JavaScript shell (the helper)", 'inside': 'INSIDE THE GAME (no helper)'}.get(w, w) for w in ways))
        if 'inside' in ways and any(x['rules'] == 'helper' for x in base):
            verdicts.append("%s: THE RULES RUN INSIDE THE GAME (the helper did not start: could its doorway file be written?)" % kind)
        picture = set().union(*[x['picture'] for x in runs]) - (set().union(*[x['picture'] for x in base]) if kind != base_kind and base else set())
        if picture and kind != base_kind:
            print('  THE PICTURE MAY DIFFER, %d kinds of line:' % len(picture))
            for line in sorted(picture)[:SHOWN]:
                print('    ' + line[:230])
            verdicts.append('%s: THE PICTURE MAY DIFFER (%d kinds of line about materials or shaders)' % (kind, len(picture)))
        if kind == base_kind or not base:
            print('')
            continue
        b = {k: middle([x[k] for x in base]) for k in ('total', 'table', 'fps', 'game', 'draw', 'chip', 'holds_first', 'holds_most', 'libs')}
        k = {key: middle([x[key] for x in runs]) for key in b}
        print('  against %s: the start %s, the table %s, %s frames a second (game %s, draw %s, chip %s), memory %s at first and %s at most, %s libraries'
              % (base_kind, against(b['total'], k['total'], ' s', 2), against(b['table'], k['table'], ' s', 2),
                 against(b['fps'], k['fps'], '', 1, True), against(b['game'], k['game'], ' ms'), against(b['draw'], k['draw'], ' ms'),
                 against(b['chip'], k['chip'], ' ms'), against(b['holds_first'], k['holds_first'], ' MB', 0),
                 against(b['holds_most'], k['holds_most'], ' MB', 0), against(b['libs'], k['libs'], '', 0)))
        theirs = set.intersection(*[x['complaints'] for x in runs])
        ours = set().union(*[x['complaints'] for x in base])
        new = sorted(theirs - ours)
        gone = sorted(set.intersection(*[x['complaints'] for x in base]) - set().union(*[x['complaints'] for x in runs]))
        if new:
            print('  NEW IN ITS LOG, %d kinds of line:' % len(new))
            for line in new[:SHOWN]:
                print('    ' + line[:230])
            if len(new) > SHOWN:
                print('    ... and %d more' % (len(new) - SHOWN))
            verdicts.append('%s: %d kinds of complaint NEW IN ITS LOG' % (kind, len(new)))
        else:
            print('  nothing new in its log')
        print('  gone from its log: %d kinds of line%s' % (len(gone), (', such as: ' + gone[0][:150]) if gone else ''))
        print('')
    print('standread.py: %s' % ('; '.join(verdicts) if verdicts else 'every launch started, nothing new in a log, no line about a missing material'))
    return 1 if verdicts else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
