#!/usr/bin/env python3
"""trimread.py: what a launch with fewer of the engine's plugins saved, and whether anything missed them.

Beside trimwords.py, which writes the launch word (-DisablePlugins=...) and says why. This reads the logs of launches
flown with and without the word: the same game, the same scene, some as built and some with a list.

    python3 -I trimread.py "as built"=<log> [more as built] "list B"=<log> [more ...]

The first kind named is what the others are held against. A kind may be given several launches (name it again):
its figures are then the middle one of them, with the least and the most. For every kind:
  the plugins it mounted, the libraries it loaded (all, and those out of plugins), what the plugins' libraries cost
  by the log's stamps (the libraries loaded before the log has stamps are counted, not timed), the files and seconds
  of the engine's asset search, and the engine's own "(Engine Initialization) Total time".
And against the first kind:
  DID NOT START            a launch whose log never says "Engine is initialized": nothing else of it is judged
  THE WORD WAS NOT TAKEN   every plugin asked off is mounted all the same (this engine reads no such word, or it
                           was misspelt): what such a launch took says nothing
  STILL MOUNTED            asked off and mounted all the same: something left in needs it, which is as it should
                           be, or the engine cut the word short (then they are the word's last names)
  NEW IN ITS LOG           a complaint (error, warning, ensure, something failed, missing or not found) that every
                           launch of the kind has and no launch of the first kind: read each one. Numbers in a line
                           are taken for the same, so a count that differs is no new line.
  gone from its log        complaints the first kind has and this one not (plugins that complained are away)
  IT WORKED AT SHADERS     the shader compiler wrote more lines than in any launch of the first kind. A material's
                           shaders are kept under a name that takes in the kinds of mesh the engine knows, and
                           plugins bring such kinds: the first launch with another set of plugins can make some
                           shaders anew, once. Such a launch's pictures can show unfinished materials and its times
                           are no price: fly the kind again and read the later launches.
The engine's total swings by seconds from launch to launch (11 to 27 s in the nights of December), so a list is priced
by its libraries' seconds and the asset search first, by the total only over several launches each way. Whether the
pictures are the same is not read here: set the scene's pictures side by side.
Run with python3 -I. Standard library only.
"""
import os
import re
import statistics
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # (-I leaves this folder off the path: trimwords.py)
import trimwords  # noqa: E402

ASKED = re.compile(r'-DisablePlugins=([A-Za-z0-9_,]+)')
GATHER = re.compile(r'AssetRegistryGather time ([\d.]+)s')
FILES = re.compile(r'NumCachedDirectories (\d+)\. NumUncachedDirectories (\d+)\. NumCachedFiles (\d+)\. NumUncachedFiles (\d+)')
TOTAL = re.compile(r'\(Engine Initialization\) Total time: ([\d.]+) seconds')
READY = 'Engine is initialized'
SHADERS = re.compile(r'LogShaderCompilers|LogMaterial:|LogShaders:|ShaderCompileWorker')
COMPLAINT = re.compile(r"Error|Warning|Fatal|[Ee]nsure|[Ff]ailed|[Uu]nable to|[Cc]an't find|[Cc]annot find|[Cc]ould not|"
                       r"[Mm]issing|[Nn]ot found|[Uu]nknown (?:class|struct|property|module|plugin)")
STAMPED = re.compile(r'^\[\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d{3}\]\[ *\d+\]')
SHOWN = 40


def plain(line):
    """A log line without what differs from launch to launch: its stamp, its numbers, the launch's own words."""
    line = STAMPED.sub('', line)
    line = re.sub(r'0x[0-9A-Fa-f]+', '#', line)
    line = re.sub(r'\d+(?:\.\d+)?', '#', line)
    return re.sub(r'\s+', ' ', line).strip()


def read(path):
    """One launch out of its log."""
    with open(path, errors='replace') as f:
        text = f.read()
    lines = text.split('\n')
    names = []
    for m in trimwords.MOUNT.finditer(text):
        if m.group(1) not in names:
            names.append(m.group(1))
    known = set(names)
    asked = []
    m = ASKED.search(text)
    if m:
        asked = [n for n in m.group(1).split(',') if n]
    libs = trimwords.libraries(lines, known | set(asked))
    of_plugins = [x for x in libs if x[1] is not None]
    timed = [x[2] for x in of_plugins if x[2] is not None]
    gather = GATHER.search(text)
    files = FILES.search(text)
    total = TOTAL.search(text)
    complaints = set()
    for line in lines:
        # (a launch's own words name every plugin asked off, "Missing" and all: not a complaint)
        if COMPLAINT.search(line) and '-DisablePlugins=' not in line and 'InternalLoadLibrary' not in line:
            complaints.add(plain(line))
    return {
        'path': path, 'mounted': names, 'asked': asked, 'ready': READY in text,
        'libs': len(libs), 'plugin_libs': len(of_plugins), 'untimed': len(of_plugins) - len(timed),
        'plugin_seconds': sum(timed),
        'gather': float(gather.group(1)) if gather else None,
        'files': int(files.group(3)) + int(files.group(4)) if files else None,
        'cached': int(files.group(3)) if files else None,
        'total': float(total.group(1)) if total else None,
        'complaints': complaints,
        'shader_lines': sum(1 for line in lines if SHADERS.search(line)),
    }


def middle(values):
    values = [v for v in values if v is not None]
    return statistics.median(values) if values else None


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


def less(a, b, unit, places=2):
    """How much less (or more) b is than a, in words."""
    if a is None or b is None:
        return 'not to be said'
    d = a - b
    fmt = '%%.%df' % places
    if abs(d) < 0.5 * 10 ** -places:
        return 'the same'
    return (fmt % abs(d)) + unit + (' less' if d > 0 else ' MORE')


def fewer(values, what):
    """How many fewer (or more) of something, the middle one of several launches."""
    values = [v for v in values if v is not None]
    if not values:
        return 'not to be said how many %s fewer' % what
    d = statistics.median(values)
    if d == 0:
        return 'as many %s' % what
    return '%d %s %s' % (abs(d), what, 'fewer' if d > 0 else 'MORE')


def main(argv):
    kinds, order = {}, []
    for a in argv[1:]:
        if '=' not in a:
            print('trimread.py: give each launch as <kind>=<its log>, the kind as built first: ' + a, file=sys.stderr)
            return 2
        kind, path = a.split('=', 1)
        if not os.path.exists(path):
            print('trimread.py: no such log: ' + path, file=sys.stderr)
            return 2
        if kind not in kinds:
            kinds[kind] = []
            order.append(kind)
        kinds[kind].append(read(path))
    if not order:
        print(__doc__)
        return 2
    first = order[0]
    base = [x for x in kinds[first] if x['ready']]
    worst = 0
    for kind in order:
        flown = kinds[kind]
        stood = [x for x in flown if x['ready']]
        for x in flown:
            if not x['ready']:
                worst = 1
                print('%s: DID NOT START (no "%s" in %s)' % (kind, READY, x['path']))
        if not stood:
            continue
        print('%s (%d launch%s): %s plugins mounted, %s libraries (%s out of plugins), the plugins\' libraries %s by '
              'the stamps (%s loaded before the stamps begin), the asset search %s files in %s, the engine\'s start %s' % (
                  kind, len(stood), '' if len(stood) == 1 else 'es',
                  spread([len(x['mounted']) for x in stood], '', 0), spread([x['libs'] for x in stood], '', 0),
                  spread([x['plugin_libs'] for x in stood], '', 0),
                  spread([x['plugin_seconds'] for x in stood], ' s'), spread([x['untimed'] for x in stood], '', 0),
                  spread([x['files'] for x in stood], '', 0), spread([x['gather'] for x in stood], ' s'),
                  spread([x['total'] for x in stood], ' s', 1)))
        if any((x['cached'] or 0) > 0 for x in stood):
            print('    the asset search found files it had kept from an earlier launch: %s of them' % spread(
                [x['cached'] for x in stood], '', 0))
        asked = set()
        for x in stood:
            asked |= set(x['asked'])
        if kind == first:
            if asked:
                print('    NOTE: the first kind was flown with a word itself (%d plugins asked off)' % len(asked))
            continue
        if not base:
            print('    nothing of the first kind stood to hold it against')
            continue
        was = set()
        for x in base:
            was |= set(x['mounted'])
        now_all, now_any = set(stood[0]['mounted']), set()
        for x in stood:
            now_all &= set(x['mounted'])
            now_any |= set(x['mounted'])
        base_files = middle([b['files'] for b in base])
        print('    against %s: %s, the plugins\' libraries %s, the asset search %s and %s, '
              'the engine\'s start %s' % (
                  first,
                  fewer([middle([b['libs'] for b in base]) - x['libs'] for x in stood], 'libraries'),
                  less(middle([b['plugin_seconds'] for b in base]), middle([x['plugin_seconds'] for x in stood]), ' s'),
                  fewer([base_files - x['files'] for x in stood
                         if x['files'] is not None and base_files is not None], 'files'),
                  less(middle([b['gather'] for b in base]), middle([x['gather'] for x in stood]), ' s'),
                  less(middle([b['total'] for b in base]), middle([x['total'] for x in stood]), ' s', 1)))
        if asked:
            still = sorted(asked & now_any, key=str.lower)
            never = sorted(n for n in asked if n not in was)
            went = sorted(n for n in asked if n in was and n not in now_any)
            print('    asked off: %d; gone: %d' % (len(asked), len(went)))
            if still and not went:
                worst = 1
                print('    THE WORD WAS NOT TAKEN: every plugin asked off is mounted all the same')
            elif still:
                print('    STILL MOUNTED though asked off (%d; something left in needs them, or the word was cut short): %s'
                      % (len(still), ' '.join(still)))
            if never:
                print('    asked off but never mounted as built either (%d): %s' % (len(never), ' '.join(never)))
        else:
            print('    no -DisablePlugins= word in its log')
        usual = max(b['shader_lines'] for b in base)
        busy = [x for x in stood if x['shader_lines'] > usual]
        if busy:
            worst = max(worst, 1)
            print('    IT WORKED AT SHADERS in %d of its %d launch%s (the shader compiler wrote %s lines, as built at most %d): '
                  'such a launch\'s pictures and times are no price, fly the kind again' % (
                      len(busy), len(stood), '' if len(stood) == 1 else 'es',
                      ' and '.join(str(x['shader_lines']) for x in busy), usual))
        fresh = sorted(now_any - was, key=str.lower)
        if fresh:
            print('    MOUNTED HERE AND NOT AS BUILT (%d): %s' % (len(fresh), ' '.join(fresh)))
        base_all = set()
        for b in base:
            base_all |= b['complaints']
        new = set(stood[0]['complaints'])
        for x in stood:
            new &= x['complaints']
        new = sorted(new - base_all)
        base_every = set(base[0]['complaints'])
        for b in base:
            base_every &= b['complaints']
        here_any = set()
        for x in stood:
            here_any |= x['complaints']
        gone = base_every - here_any
        if new:
            worst = max(worst, 1)
            print('    NEW IN ITS LOG (%d; in every launch of the kind, in none as built):' % len(new))
            for line in new[:SHOWN]:
                print('      ' + line[:300])
            if len(new) > SHOWN:
                print('      ... and %d more' % (len(new) - SHOWN))
        else:
            print('    nothing new in its log')
        print('    gone from its log: %d complaint line%s' % (len(gone), '' if len(gone) == 1 else 's'))
    return worst


if __name__ == '__main__':
    sys.exit(main(sys.argv))
