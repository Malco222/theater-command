#!/usr/bin/env python3
"""bargainbill.py: what the trade deals (the bargains) cost the campaign map's frames. Read from any log of the game
with its speed lines: a test flight's, or a sitting Brian played himself (~/Library/Logs/TheaterCommand/Sessions).

Why (25 December 2026, a lead of the thread "Make the whole game run faster" from the Mac's logs of 23 and 24
December). Two things stood in the map's long frames:
  - THE LOOK. The frame that shows the war again after an order asks the rules for the map's look at the bargains
    (job BargainShow; TC.bargainsLook: 81 asks of 4.3 ms on average, 37.9 at worst, the first after a month's end).
    tc.Speed.BargainsAhead (0 as it comes) asks it together with the order and keeps it, so that frame finds it
    answered. Priced by two launches of the same steps, without and with -TheaterSet=tc.Speed.BargainsAhead=1.
  - THE LANES. The trade lanes are laid again on each 8.5% of the eye's height (job BargainMeshes, 13 to 26 ms in 110
    long frames). Since 25 December two inner jobs say where that goes: BargainGround (the ground asked under every
    point) and BargainSections (the mesh's sections made). What is left of BargainMeshes is the lanes' plain geometry.
    And the game writes a line for every laying, long frame or not: its points, the ground's ms and the sections'.
    tc.Speed.LanesSpread (0 as it comes) puts the points on the ground over the frames that follow, so many ms a
    frame, and makes the sections once all stand: priced by two launches of the same steps, without and with
    -TheaterSet=tc.Speed.LanesSpread=3. What one frame then still holds is the sections' ms and the frame's share.

For each log: the long frames (one line of the game for each frame over 33 ms) that name BargainShow, with the worst
five and when; how often the rules were asked for the look and how often it was found kept ("Speed: rules calls");
every look asked ahead, by the order it went with; and the lanes' frames with the ground's and the sections' shares.
(A look asked ahead is counted by the game as asked, and the map's own asking after it as found kept.)
With more than one log a table ends it, one row a log, to set a launch with the switch beside one without. In a test
flight the frames beside the test's own looks are counted apart: the photographer holds the game up himself.
It judges nothing and writes nothing.

    python3 -I bargainbill.py <log> [<log> ...]        (a .gz log is read as it is)
"""
import gzip
import re
import sys

STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]\[\s*(\d+)\]')
LONG = re.compile(r'Speed: a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+), graphics chip ([\d.]+) ms\)(.*?); its jobs in ms \(inner jobs counted in their outer ones too\): (.*)')
JOB = re.compile(r'(\w+) ([\d.]+)')
AHEAD = re.compile(r"Speed: the bargains' look was asked ahead with (\w+), in ([\d.]+) ms (on the rules' own thread|of the press's own frame)")
TOOK = re.compile(r'Speed: the rules took ([\d.]+) ms over bargainsLook')
CALLS = re.compile(r'Speed: rules calls: (.*)')
TALLY = re.compile(r'bargainsLook (\d+) \((\d+) from memo\) ([\d.]+) ms each, worst ([\d.]+)')
SET = re.compile(r'tc\.Speed\.BargainsAhead=(\d)')
ONCE = re.compile(r'Speed: the trade lanes were laid at once, (\d+) points: the ground ([\d.]+) ms, the sections ([\d.]+) ms, ([\d.]+) ms in all')
OVER = re.compile(r'Speed: the trade lanes were laid again over (\d+) frames, (\d+) points: the ground ([\d.]+) ms, the sections ([\d.]+) ms \(tc\.Speed\.LanesSpread ([\d.]+) ms a frame\)')
BESIDE = "[beside the step player's look]"
SMALL = 0.5     # (the game names a job in a long frame from half a millisecond)


def lines_of(path):
    if path.endswith('.gz'):
        return gzip.open(path, 'rt', errors='replace')
    return open(path, errors='replace')


def clock(m):
    return '%s:%s:%s' % (m.group(4), m.group(5), m.group(6))


def read(path):
    """One log's frames and lines of the bargains."""
    out = {'path': path, 'asked': None, 'long': 0, 'show': [], 'lanes': [], 'ahead': [], 'took': [],
           'calls': 0, 'memo': 0, 'ms': 0.0, 'worst': 0.0, 'once': [], 'over': []}
    with lines_of(path) as lines:
        for line in lines:
            if out['asked'] is None and 'tc.Speed.BargainsAhead=' in line:
                s = SET.search(line)
                if s:
                    out['asked'] = s.group(1) != '0'
            if 'Speed: ' not in line:
                continue
            stamp = STAMP.match(line)
            when = clock(stamp) if stamp else '?'
            m = LONG.search(line)
            if m:
                out['long'] += 1
                jobs = dict((name, float(ms)) for name, ms in JOB.findall(m.group(6)))
                beside = BESIDE in m.group(5)
                frame = int(m.group(1))
                if 'BargainShow' in jobs:
                    out['show'].append({'when': when, 'frame': frame, 'ms': jobs['BargainShow'], 'beside': beside,
                                        'rest': 'ShowWarRest' in jobs})
                if 'BargainMeshes' in jobs:
                    out['lanes'].append({'when': when, 'frame': frame, 'ms': jobs['BargainMeshes'], 'beside': beside,
                                         'ground': jobs.get('BargainGround'), 'sections': jobs.get('BargainSections')})
                continue
            m = AHEAD.search(line)
            if m:
                out['ahead'].append({'when': when, 'order': m.group(1), 'ms': float(m.group(2)), 'thread': m.group(3).startswith('on the rules')})
                continue
            m = TOOK.search(line)
            if m:
                out['took'].append(float(m.group(1)))
                continue
            m = ONCE.search(line)
            if m:
                out['once'].append({'when': when, 'points': int(m.group(1)), 'ground': float(m.group(2)), 'sections': float(m.group(3)), 'all': float(m.group(4))})
                continue
            m = OVER.search(line)
            if m:
                out['over'].append({'when': when, 'frames': int(m.group(1)), 'points': int(m.group(2)), 'ground': float(m.group(3)), 'sections': float(m.group(4)),
                                    'budget': float(m.group(5))})
                continue
            m = CALLS.search(line)
            if m:
                t = TALLY.search(m.group(1))
                if t:
                    calls, memo, each, worst = int(t.group(1)), int(t.group(2)), float(t.group(3)), float(t.group(4))
                    out['calls'] += calls
                    out['memo'] += memo
                    out['ms'] += calls * each
                    out['worst'] = max(out['worst'], worst)
    return out


def mean(values):
    return sum(values) / len(values) if values else 0.0


def switch_of(log):
    if log['ahead']:
        return 'ON (the look was asked ahead %d times)' % len(log['ahead'])
    if log['asked']:
        return 'asked for on the command line, but no look was asked ahead: is the switch in this build?'
    return 'off (no look asked ahead)'


def tell(log):
    print('== %s' % log['path'])
    print('   tc.Speed.BargainsAhead: %s' % switch_of(log))
    print('   long frames in all: %d' % log['long'])
    # The look.
    own = [f for f in log['show'] if not f['beside']]
    beside = [f for f in log['show'] if f['beside']]
    if not log['show']:
        print('   THE LOOK: no long frame names BargainShow.')
    else:
        print("   THE LOOK: %d long frames name BargainShow (and %d more beside the test's own looks): %.1f ms of them in all, %.1f on average, %.1f at worst."
              % (len(own), len(beside), sum(f['ms'] for f in own), mean([f['ms'] for f in own]), max([f['ms'] for f in own] or [0.0])))
        for f in sorted(own, key=lambda f: -f['ms'])[:5]:
            print('      %s  BargainShow %.1f ms in a frame of %d ms%s' % (f['when'], f['ms'], f['frame'], ' (the frame that shows the war again)' if f['rest'] else ''))
    asked = log['calls'] - log['memo']
    if log['calls']:
        print('   the rules were asked for the look %d times and it was found kept %d times; the asking took %.0f ms in all, %.1f at worst.'
              % (asked, log['memo'], log['ms'], log['worst']))
    else:
        print('   no "rules calls" line names bargainsLook (no war with the bargains on, or a log without the speed lines).')
    if log['took']:
        print('   asked in over 15 ms: %d times (%s ms).' % (len(log['took']), ', '.join('%.1f' % v for v in sorted(log['took'], reverse=True)[:8])))
    if log['ahead']:
        by = {}
        for a in log['ahead']:
            by.setdefault((a['order'], a['thread']), []).append(a['ms'])
        for (order, thread), ms in sorted(by.items()):
            print("   asked ahead with %s, %s: %d times, %.1f ms on average, %.1f at worst."
                  % (order, "on the rules' own thread" if thread else "in the press's own frame", len(ms), mean(ms), max(ms)))
    # The lanes.
    lanes = [f for f in log['lanes'] if not f['beside']]
    if not log['lanes']:
        print('   THE LANES: no long frame names BargainMeshes.')
    else:
        timed = [f for f in lanes if f['ground'] is not None or f['sections'] is not None]
        print("   THE LANES: %d long frames name BargainMeshes (and %d more beside the test's own looks): %.1f ms on average, %.1f at worst."
              % (len(lanes), len(log['lanes']) - len(lanes), mean([f['ms'] for f in lanes]), max([f['ms'] for f in lanes] or [0.0])))
        if timed:
            whole = sum(f['ms'] for f in timed)
            ground = sum(f['ground'] or 0.0 for f in timed)
            sections = sum(f['sections'] or 0.0 for f in timed)
            print('      in the %d of them with the inner jobs: the ground %.0f%% (%.1f ms a frame), the sections %.0f%% (%.1f ms), the rest, the plain geometry, %.0f%% (%.1f ms).'
                  % (len(timed), 100.0 * ground / whole, ground / len(timed), 100.0 * sections / whole, sections / len(timed),
                     100.0 * (whole - ground - sections) / whole, (whole - ground - sections) / len(timed)))
            print('      (an inner job under %.1f ms is not named by the game and counts as nothing here.)' % SMALL)
        elif lanes:
            print('      no frame names BargainGround or BargainSections: a build from before 25 December.')
    # Every laying, long frame or not.
    if log['once']:
        once = log['once']
        print('   laid at once %d times, %d points on average (%d at most): the ground %.1f ms on average, the sections %.1f; one frame held %.1f ms on average, %.1f at worst (%s).'
              % (len(once), round(mean([o['points'] for o in once])), max(o['points'] for o in once), mean([o['ground'] for o in once]),
                 mean([o['sections'] for o in once]), mean([o['all'] for o in once]), max(o['all'] for o in once), max(once, key=lambda o: o['all'])['when']))
    if log['over']:
        over = log['over']
        print('   LAID OVER FRAMES %d times (tc.Speed.LanesSpread %s ms a frame), %d points on average (%d at most): %.1f frames on average, %d at most; the ground %.1f ms on average in all;'
              % (len(over), '/'.join(sorted(set('%g' % o['budget'] for o in over))), round(mean([o['points'] for o in over])), max(o['points'] for o in over),
                 mean([o['frames'] for o in over]), max(o['frames'] for o in over), mean([o['ground'] for o in over])))
        print('      the frame that made the sections held %.1f ms of them on average, %.1f at worst (%s): that, and a frame\'s share of the ground, is what one frame still holds.'
              % (mean([o['sections'] for o in over]), max(o['sections'] for o in over), max(over, key=lambda o: o['sections'])['when']))
    if not log['once'] and not log['over'] and log['lanes']:
        print('   no line on a laying: a build from before the lanes\' own lines (25 December, later).')
    print('')


def main(paths):
    if not paths:
        print(__doc__)
        return 2
    logs = []
    for path in paths:
        try:
            logs.append(read(path))
        except OSError as wrong:
            print('== %s\n   could not be read: %s\n' % (path, wrong))
    for log in logs:
        tell(log)
    if len(logs) > 1:
        print('SIDE BY SIDE (frames beside the test\'s own looks left out)')
        print('%-34s %-6s %7s %9s %9s %8s %8s %7s %8s %8s %9s' % ('log', 'ahead', 'frames', 'sum ms', 'worst ms', 'asked', 'kept', 'lanes', 'at once', 'spread', 'one frame'))
        for log in logs:
            own = [f['ms'] for f in log['show'] if not f['beside']]
            name = log['path'].split('/')[-1]
            # (what one frame held of a laying at worst: all of one laid at once, or the sections' making and a frame's share of the ground)
            held = max([o['all'] for o in log['once']] + [o['sections'] + o['budget'] for o in log['over']] + [0.0])
            print('%-34s %-6s %7d %9.1f %9.1f %8d %8d %7d %8d %8d %9.1f' % (name[-34:], 'ON' if log['ahead'] else 'off', len(own), sum(own), max(own or [0.0]),
                                                                        log['calls'] - log['memo'], log['memo'], len([f for f in log['lanes'] if not f['beside']]),
                                                                        len(log['once']), len(log['over']), held))
        print('(frames: long frames that name BargainShow; asked and kept: how often the rules were asked for the look and how often it was found kept.')
        print(' A look asked ahead counts as asked, the map\'s own asking after it as kept: so with the switch the asked stay about as many,')
        print(' the kept rise by as many, and what tells is BargainShow, the frames and their sum.')
        print(' lanes: long frames that name BargainMeshes; at once and spread: layings of the lanes in one frame and over frames;')
        print(' one frame: the most ms one frame held of a laying, all of one laid at once, or the sections and a frame\'s share of the ground.)')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
