#!/usr/bin/env python3
"""stormsteps.py: the one-second stutters ("storms") of a step run on the campaign map, from its speed log, set against
the steps: how many frames and seconds after the eye's last jump each storm came.

  stormsteps.py run.log [more.log ...]      each log, then all of them side by side
  stormsteps.py -x 2.0 run.log              a storm from 2.0 times the run's middle chip time (2.5 if not said)

A storm: three or more long frames in a row whose chip time is that many times the run's middle value (the middle of
its five-second lines) while the game thread took under 25 ms, so loads and month ends are not counted. Its start is
moved back over the frames just before it that were already 1.5 times the middle.
The eye's jump: the beginning of the last step before the storm whose words differ from the step before it (a look-at
that repeats the one before changes nothing, so the storm is counted from the first of the two).
What it is for (storm-test.sh): Unreal moves a part to its kept shadows once it has stood 100 frames unchanged
(r.Shadow.Virtual.Cache.FramesStaticThreshold). If the storms are that move, a run with the setting at 30 has them some
70 frames sooner after each jump, a run at 250 some 150 frames later, a run at 1000000 none, and a run held to 30
frames a second as many frames after the jump as a free run, so twice the seconds.
The log names a making only beside a frame over 33 ms, so "frames after the last making" can be longer than the truth.
"At N s of the run" is counted from the log's first line. On 23 December the worst storm of nine runs of five different
scenes began 19.6 to 25.3 s into the run, wherever the steps stood: storms that keep to the run's clock and not to its
steps come from outside the game (run.sh calls its window to the front on its 8th and 20th second).
"""
import re
import statistics
import sys

LONG = re.compile(r'^\[[\d.]+-(\d+)\.(\d+)\.(\d+):(\d+)\]\[\s*(\d+)\]LogTheater: Display: Speed: a long frame, (\d+) ms '
                  r'\(game ([\d.]+), draw ([\d.]+), graphics chip ([\d.]+) ms\)')
STAMP = re.compile(r'^\[[\d.]+-(\d+)\.(\d+)\.(\d+):(\d+)\]\[\s*(\d+)\]')
FIVE = re.compile(r'Speed: 5\.0 s, ([\d.]+) frames a second.*graphics chip ([\d.]+) ms')
STEP = re.compile(r'Steps: (\d+) \(line \d+\) (\S+) ?(.*?): (DID|DEAD|SAID WHY|MISSING)')
MADE = re.compile(r'made in that frame: (.*)')
SET = re.compile(r'Speed: (\S+) set to (\S+) \(-TheaterSet\)')
UNKNOWN = re.compile(r'-TheaterSet names no console variable called (\S+)')
HEAT = re.compile(r'the machine: heat (\w+)')


def seconds(m):
    return int(m.group(1)) * 3600 + int(m.group(2)) * 60 + int(m.group(3)) + int(m.group(4)) / 1000.0


def short(name):
    return name.replace('r.Shadow.Virtual.Cache.', '').replace('r.Shadow.Virtual.', '').replace('rhi.Metal.', '')


def read(path, times):
    lines = open(path, errors='replace').read().split('\n')
    out = {'name': path.split('/')[-1].replace('.log', ''), 'storms': [], 'set': [], 'unknown': [], 'heat': {}}
    chips, rates = [], []
    frame_of, time_of, base, last, day = [], [], 0, None, 0.0
    for line in lines:
        m = STAMP.match(line)
        if m:
            f = int(m.group(5))
            if last is not None and f < last - 500:
                base += 1000  # (the log's frame counter turns over at 1000)
            last = f
            t = seconds(m) + day
            if time_of and time_of[-1] is not None and t < time_of[-1] - 43200:
                day += 86400.0  # (a run over midnight)
                t += 86400.0
            frame_of.append(base + f)
            time_of.append(t)
        else:
            frame_of.append(None)
            time_of.append(time_of[-1] if time_of else None)
    longs, makings, steps = [], [], []
    zero = next((t for t in time_of if t is not None), 0.0)
    for i, line in enumerate(lines):
        m = FIVE.search(line)
        if m:
            rates.append(float(m.group(1)))
            chips.append(float(m.group(2)))
        m = SET.search(line)
        if m:
            out['set'].append('%s=%s' % (short(m.group(1)), m.group(2)))
        m = UNKNOWN.search(line)
        if m:
            out['unknown'].append(m.group(1))
        m = HEAT.search(line)
        if m:
            out['heat'][m.group(1)] = out['heat'].get(m.group(1), 0) + 1
        m = STEP.search(line)
        if m and frame_of[i] is not None:
            steps.append((frame_of[i], time_of[i], int(m.group(1)), (m.group(2) + ' ' + m.group(3)).strip()))
        m = LONG.match(line)
        if m:
            longs.append((frame_of[i], time_of[i], int(m.group(6)), float(m.group(7)), float(m.group(9))))
            made = MADE.search(lines[i + 1]) if i + 1 < len(lines) else None
            if made:
                what = made.group(1)
                shade = re.search(r"(\d+) pieces' shadows switched", what)
                still = re.search(r'(\d+) still models? handed to the draw thread \((\d+) points\)', what)
                tiles = re.search(r'(\d+) tiles? of ground stood up', what)
                if shade or still or tiles:
                    makings.append((frame_of[i], '%s tiles, %s still models (%s points), %s shadows switched' % (
                        tiles.group(1) if tiles else 0, still.group(1) if still else 0, still.group(2) if still else 0,
                        shade.group(1) if shade else 0)))
    out['rate'] = statistics.mean(rates) if rates else 0.0
    out['mid'] = statistics.median(chips) if chips else 0.0
    out['steps'] = steps
    out['jumps'] = sum(1 for k in range(1, len(steps)) if steps[k][3] != steps[k - 1][3])
    if not chips:
        return out
    mid = out['mid']
    run, runs = [], []
    for one in longs:
        if one[4] >= times * mid and one[3] < 25.0:
            if run and one[1] - run[-1][1] < 0.3:
                run.append(one)
                continue
            if len(run) >= 3:
                runs.append(run)
            run = [one]
        else:
            if len(run) >= 3:
                runs.append(run)
            run = []
    if len(run) >= 3:
        runs.append(run)
    joined = []
    for run in runs:  # (a storm that dips for a few frames is one storm)
        if joined and run[0][0] - joined[-1][-1][0] <= 12:
            joined[-1].extend(run)
        else:
            joined.append(list(run))
    for run in joined:
        first, began = run[0][0], run[0][1]
        lead = [x for x in longs if 0 < run[0][0] - x[0] <= 12 and x[4] >= 1.5 * mid]
        if lead:
            first, began = min((x[0], x[1]) for x in lead)
        # the step the storm began in, and the step whose beginning was the eye's last jump
        k = next((n for n, s in enumerate(steps) if s[0] >= first), None)
        storm = {'frame': first, 'frames': run[-1][0] - first + 1, 'peak': max(x[4] for x in run),
                 'worst': max(x[2] for x in run), 'step': None, 'what': 'after the last step',
                 'after': None, 'secs': None, 'second': False, 'clock': began - zero}
        if k is None and steps:
            storm['after'], storm['secs'] = first - steps[-1][0], began - steps[-1][1]
        elif k is not None:
            j = k
            while j > 0 and steps[j][3] == steps[j - 1][3]:
                j -= 1
            storm['step'], storm['what'], storm['second'] = steps[k][2], steps[j][3], j != k
            if j > 0:
                storm['after'], storm['secs'] = first - steps[j - 1][0], began - steps[j - 1][1]
        made = [m for m in makings if m[0] < first]
        storm['since'] = first - made[-1][0] if made else None
        storm['made'] = made[-1][1] if made else ''
        out['storms'].append(storm)
    return out


def show(run):
    heat = ', '.join('%s %d' % kv for kv in sorted(run['heat'].items(), key=lambda kv: -kv[1]))
    print('== %s: %.1f frames a second, middle chip %.1f ms, heat %s; %d steps, %d jumps of the eye; set: %s' % (
        run['name'], run['rate'], run['mid'], heat or 'not said', len(run['steps']), run['jumps'],
        ', '.join(run['set']) or 'nothing'))
    for name in run['unknown']:
        print('   NO SUCH SETTING in this game: %s' % name)
    if not run['storms']:
        print('   no storm')
    for s in run['storms']:
        where = 'step %s' % s['step'] if s['step'] is not None else 'after the last step'
        if s['after'] is None:
            when = 'before the first jump'
        else:
            when = '%d frames, %.1f s after the jump to "%s"%s' % (
                s['after'], s['secs'], s['what'], ' (in the second, still look)' if s['second'] else '')
        print('   storm at %.1f s of the run, in %s: %s; %s frames after the last making in the log (%s); %d frames long, '
              'chip up to %.0f ms, longest frame %d ms' % (
                  s['clock'], where, when, s['since'] if s['since'] is not None else '?', s['made'] or 'none',
                  s['frames'], s['peak'], s['worst']))


def main():
    args = sys.argv[1:]
    times = 2.5
    if '-x' in args:
        k = args.index('-x')
        times = float(args[k + 1])
        del args[k:k + 2]
    if not args:
        print(__doc__)
        return 2
    runs = []
    for path in args:
        try:
            runs.append(read(path, times))
        except OSError as why:
            print('cannot read %s: %s' % (path, why))
    for run in runs:
        show(run)
    if len(runs) > 1:
        print('Side by side (frames a second; storms of how many jumps; each storm by the run\'s own clock, then in frames and '
              'in seconds after its jump):')
        for run in runs:
            frames = ' '.join(str(s['after']) for s in run['storms'] if s['after'] is not None) or '-'
            secs = ' '.join('%.1f' % s['secs'] for s in run['storms'] if s['secs'] is not None) or '-'
            clock = ' '.join('%.1f' % s['clock'] for s in run['storms']) or '-'
            heat = ' '.join('%s %d' % (k[:3], v) for k, v in sorted(run['heat'].items(), key=lambda kv: -kv[1])) or '?'
            print('   %-16s %-30s %4.1f a second, heat %-14s | %d storms, %d jumps | at %-22s | frames %-18s | seconds %s' % (
                run['name'], (', '.join(run['set']) or 'as built')[:30], run['rate'], heat, len(run['storms']),
                run['jumps'], clock, frames, secs))
    return 0


if __name__ == '__main__':
    sys.exit(main())
