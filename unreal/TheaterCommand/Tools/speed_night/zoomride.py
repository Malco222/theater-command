#!/usr/bin/env python3
"""zoomride.py: the hitch as the campaign map's eye goes down over the armies and up again, block by block of one launch.

Why (26 December 2026). The army, air and fleet pieces throw shadows only from near, and the switch is thrown for all of
them in one frame, by the eye's height. Each model switched is handed to the draw thread again and every point of it is
turned over: on the Mac of 24 December 106 pieces and 850,087 points, 33 ms in frames of 39 and 42, on the way down and
again on the way up. The whole-game thread's tc.Speed.LeanStill 2 (0c9abdac7) keeps those points in the chip's form.

The flight (month_wait/lean-pieces.steps.txt, the piece speed-leanpieces) opens the same war four times in ONE launch, the
switch 1, 2, 2, 1 by a step before each opening, another war between two of them so that every piece is made again, and
each time turns the wheel down to the ground and up, twice. This reader cuts the log into those blocks at the line
    Speed: tc.Speed.LeanStill set to V, was W (a step of the step player)
and takes of each block its RIDE: from the last look before the first turn of the wheel to the last turn's line. In it:
    Speed: a long frame, N ms (game G, ...)[ beside the step player's look]; its jobs in ms ...: StillModelHandOver 33.1, ...
    Speed: made in that frame: ... N still models handed to the draw thread (P points), S pieces' shadows switched; ...
    Speed: still models of that frame by kind, the most points first: Body 102 (850087 points), ...
    Speed: 5.0 s, N frames a second (worst frame ...; A of F over 33 ms, ...); game ..., draw ..., graphics chip ... ms
    Speed: ms a frame (jobs inside others are counted in both): StillModelHandOver 0.62 (worst 35.2), ...
    Speed: made: ... (P points), S pieces' shadows switched; ... the game holds M MB of memory
What it tells, each way: the frames over 33 ms of the ride and the longest (a frame beside the step player's own look at
the game is the flight's, and in no figure); the most StillModelHandOver in any one frame; all of it over the ride and the
points handed over; whether the switch reached the pieces (at 2 the frame that switches their shadows turns over no point
of theirs); each turn of the wheel by itself; and the game's memory at the ride's end, a hint at best, for one launch
goes on holding what an earlier war left: two launches and memside.py tell that.

    python3 -I zoomride.py [--switch=tc.Speed.NAME --on=V] <the launch's log, .gz or not>

SPARES where every twin with the switch is under every twin without it; NOT TO BE TOLD where they overlap. NO READING where
the switch was never set or did not hold both ways, or no shadow of a piece was switched in a ride.
"""
import gzip
import re
import statistics as st
import sys
from datetime import datetime

HEAD = re.compile(r'^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):(\d{3})\]\[\s*(\d+)\](.*)')
SET = r'Speed: %s set to (\S+), was \S* ?\(a step of the step player\)'
LAUNCH = r'Speed: %s set to (\S+) \(-TheaterSet\)'
STEP = re.compile(r'Steps: (\d+) \(line \d+\) (\S+) ?(.*?): ([A-Z].*)$')
LONG = re.compile(r'Speed: a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+), graphics chip ([\d.]+) ms\)( \[beside the step player\'s look\])?; its jobs in ms[^:]*: (.*)$')
JOB = re.compile(r'([A-Za-z_][\w:.]*) ([\d.]+)')
MADE = re.compile(r'Speed: made( in that frame)?: (.*)$')
POINTS = re.compile(r'still models? handed to the draw thread \((\d+) points\)')
FLIPS = re.compile(r"(\d+) pieces?(?:'s|') shadows? switched")
HOLDS = re.compile(r'the game holds (\d+) MB of memory')
KINDS = re.compile(r'Speed: still models of that frame by kind, the most points first: (.*)$')
KIND = re.compile(r'(\w+) (\d+) \((\d+) points\)')
FRAMES = re.compile(r'Speed: ([\d.]+) s, ([\d.]+) frames a second \(worst frame ([\d.]+) ms; \d+ of (\d+) over 33 ms')
WINDOW = re.compile(r'Speed: ms a frame \(jobs inside others are counted in both\): (.*)$')
WORST = re.compile(r'([A-Za-z_][\w:.]*) ([\d.]+) \(worst ([\d.]+)\)')
JOBNAME = 'StillModelHandOver'
# (the kinds whose shadows the eye's height switches: a piece's own model, a fleet's ships, its camp, and a field army's troops)
PIECES = ('Body', 'Hull', 'Camp', 'Troops', 'TroopsFine')
MANY = 20    # (pieces' shadows switched in one frame from which it is a crossing, not a piece that came into reach)
SLOW = 33.4    # (ms: the log's own line between a frame and a long one)


def lines(path):
    """[(seconds, text)] of the log's dated lines."""
    out = []
    with (gzip.open if path.endswith('.gz') else open)(path, 'rt', encoding='utf-8', errors='replace') as f:
        for line in f:
            m = HEAD.match(line)
            if m:
                out.append((datetime.strptime(m[1], '%Y.%m.%d-%H.%M.%S').timestamp() + int(m[2]) / 1e3, m[4].rstrip()))
    return out


def number(word):
    try:
        return float(word)
    except ValueError:
        return None


def new_block(way, how):
    return dict(way=way, how=how, looked=None, turns=[], frames=[], windows=[], astray=[])


def read(path, switch):
    """The log cut into blocks at each step that set the switch, each with its turns of the wheel, long frames and windows."""
    set_line, launch = re.compile(SET % re.escape(switch)), re.compile(LAUNCH % re.escape(switch))
    blocks = [new_block(None, 'as launched')]
    for t, text in lines(path):
        m = launch.search(text)
        if m and len(blocks) == 1 and blocks[0]['way'] is None:
            blocks[0]['way'] = number(m[1])
            continue
        m = set_line.search(text)
        if m:
            blocks.append(new_block(number(m[1]), 'set by a step'))
            continue
        b = blocks[-1]
        m = STEP.search(text)
        if m:
            if m[2] == 'wheel':
                b['turns'].append(dict(t=t, what=m[3]))
                if 'NOT AS EXPECTED' in m[4] or 'MISSING' in m[4]:
                    b['astray'].append(m[1])
            elif not b['turns']:
                b['looked'] = t    # (the last step before the first turn of the wheel: from here on the eye rides)
            continue
        m = LONG.search(text)
        if m:
            b['frames'].append(dict(t=t, ms=float(m[1]), game=float(m[2]), beside=bool(m[5]), jobs={j[1]: float(j[2]) for j in JOB.finditer(m[6])}, points=0, flips=0, kinds={}))
            continue
        m = FRAMES.search(text)
        if m:
            b['windows'].append(dict(t=t, secs=float(m[1]), frames=int(m[4]), each=0.0, worst=0.0, points=0, flips=0, holds=None))
            continue
        m = WINDOW.search(text)
        if m and b['windows']:
            for w in WORST.finditer(m[1]):
                if w[1] == JOBNAME:
                    b['windows'][-1].update(each=float(w[2]), worst=float(w[3]))
            continue
        m = MADE.search(text)
        if m:
            to = b['frames'] if m[1] else b['windows']
            if to:
                p, s, h = POINTS.search(m[2]), FLIPS.search(m[2]), HOLDS.search(m[2])
                to[-1].update(points=int(p[1]) if p else 0, flips=int(s[1]) if s else 0)
                if h and not m[1]:
                    to[-1]['holds'] = int(h[1])
            continue
        m = KINDS.search(text)
        if m and b['frames']:
            b['frames'][-1]['kinds'] = {k[1]: int(k[3]) for k in KIND.finditer(m[1])}
    return blocks


def ride(b):
    """What fell between the last look before the first turn of the wheel and the last turn's line."""
    ends = b['turns'][-1]['t']
    frames = [f for f in b['frames'] if b['looked'] < f['t'] <= ends and not f['beside']]
    # (a five seconds' line that began a little before the ride holds only the eye standing still there: two looks before it)
    windows = [w for w in b['windows'] if w['t'] > b['looked'] and w['t'] <= ends]
    b['crossings'] = [f for f in frames if f['flips'] >= MANY]
    b['long'] = [f for f in frames if f['ms'] >= SLOW - 0.5]
    b['ride'] = frames
    b['worst'] = max([f['ms'] for f in b['long']] or [0.0])
    b['most'] = max([w['worst'] for w in windows] + [f['jobs'].get(JOBNAME, 0.0) for f in frames] or [0.0])
    b['all'] = sum(w['each'] * w['frames'] for w in windows)
    b['points'] = sum(w['points'] for w in windows)
    b['flips'] = sum(w['flips'] for w in windows)
    b['theirs'] = max([sum(f['kinds'].get(k, 0) for k in PIECES) for f in b['crossings']] or [0])
    held = [w['holds'] for w in windows if w['holds']]
    b['holds'] = held[-1] if held else None
    # (each turn's own frames: from the line of the step before it to its own)
    begins = b['looked']
    for turn in b['turns']:
        turn['frames'] = [f for f in frames if begins < f['t'] <= turn['t']]
        begins = turn['t']


def both(values, fmt='%.0f'):
    """Each twin's figure, one after another; said once where they are the same."""
    said = [fmt % v for v in values]
    return 'none' if not said else said[0] if len(set(said)) == 1 else ' and '.join(said)


def told(off, on, fmt='%.0f', unit=' ms'):
    """What the switch does to a figure: every twin with it under every twin without it, or not to be told."""
    if not off or not on:
        return 'no twin to set beside it'
    less = st.mean(off) - st.mean(on)
    if max(on) < min(off):
        return ('SPARES ' + fmt + unit) % less + ('' if len(off) > 1 and len(on) > 1 else ' with a single twin on one side: a hint')
    if min(on) > max(off):
        return ('COSTS ' + fmt + unit + ' MORE WITH THE SWITCH') % -less
    return 'NOT TO BE TOLD (the twins overlap)'


def main(argv):
    named = {a.split('=', 1)[0]: a.split('=', 1)[1] for a in argv if a.startswith('--') and '=' in a}
    paths = [a for a in argv if not a.startswith('--')]
    switch, wants = named.get('--switch', 'tc.Speed.LeanStill'), number(named.get('--on', '2'))
    if len(paths) != 1 or set(named) - {'--switch', '--on'} or not switch.startswith('tc.') or wants is None:
        print(__doc__)
        return 2
    head = '== THE EYE DOWN OVER THE ARMIES AND UP AGAIN, WITHOUT AND WITH %s %g' % (switch, wants)
    blocks = read(paths[0], switch)
    if len(blocks) == 1:
        print(head + ': NO READING: the log has no step that set the switch (a game without it, or whose step player has no "set")')
        return 0
    if any(b['way'] is None for b in blocks):
        print(head + ': NO READING: the launch or a step did not say the switch\'s number')
        return 0
    for n, b in enumerate(blocks):
        b['n'] = n + 1
    ways = ', '.join('block %d at %g' % (b['n'], b['way']) for b in blocks)
    most = max(len(b['turns']) for b in blocks)
    cut = [b for b in blocks if b['looked'] is None or not b['turns'] or len(b['turns']) < most]
    whole = [b for b in blocks if b not in cut]
    off, on = [b for b in whole if b['way'] < wants], [b for b in whole if b['way'] >= wants]
    if not off or not on:
        print(head + ': NO READING: no whole ride both ways (%s%s)' % (ways, '' if not cut else '; the ride is missing or cut short in block %s' % ', '.join(str(b['n']) for b in cut)))
        return 0
    for b in whole:
        ride(b)
    if not all(b['crossings'] or b['flips'] >= MANY for b in whole) or not any(b['crossings'] for b in off):
        print(head + ': NO READING: no frame of a ride without the switch says that many pieces\' shadows were switched (the eye did not come down, or few pieces stood there; %s)' % ways)
        return 0
    print(head + ' (%s)' % ways)
    if cut:
        print('   THE RIDE IS MISSING OR CUT SHORT IN BLOCK %s (the launch ran out of time?): left out, so a way has fewer twins' % ', '.join(str(b['n']) for b in cut))
    for b in whole:
        print('   block %d at %g (%s): %d turns of the wheel, %d shadows of pieces switched, %.2f million points handed over, %.0f ms of %s in all, at most %.1f in one frame; %d frames over 33 ms%s' % (
            b['n'], b['way'], b['how'], len(b['turns']), b['flips'], b['points'] / 1e6, b['all'], JOBNAME, b['most'], len(b['long']),
            '' if not b['long'] else ' (%s)' % ', '.join('%.0f' % f['ms'] for f in b['long'][:14])))
        if b['astray']:
            print('      THE WHEEL DID NOT MOVE THE EYE in step %s: this ride is another than its twins' % ', '.join(b['astray']))
        for f in sorted(b['crossings'], key=lambda f: -f['ms'])[:4]:
            print('      a frame that switched %d pieces\' shadows: %.0f ms, %s %.1f, %s' % (
                f['flips'], f['ms'], JOBNAME, f['jobs'].get(JOBNAME, 0.0), ', '.join('%s %dk points' % (k, round(p / 1e3)) for k, p in list(f['kinds'].items())[:5]) or 'no still model named'))
    # (which turn of the wheel each long frame fell in: the same turn of every ride is one set of twins)
    print('   turn by turn, the longest frame of each, ms (a dash: none over 33):')
    for k in range(most):
        each = [max([f['ms'] for f in b['turns'][k]['frames'] if f['ms'] >= SLOW - 0.5] or [0.0]) for b in whole]
        if any(each):
            print('      turn %2d, %-6s %s' % (k + 1, whole[0]['turns'][k]['what'], '   '.join('block %d (%g) %s' % (b['n'], b['way'], '%.0f' % v if v else '-') for b, v in zip(whole, each))))
    flips = [b['flips'] for b in whole]
    if max(flips) > 1.15 * min(flips):
        print('   THE RIDES ARE NOT TWINS: %s shadows of pieces switched from block to block; the figures of one frame still stand, the sums over a ride do not' % ', '.join(str(f) for f in flips))
    theirs = dict(off=[b['theirs'] for b in off], on=[b['theirs'] for b in on])
    if max(theirs['on']) < 0.1 * max(min(theirs['off']), 1):
        print('== the switch reached the pieces: in the frames that switch their shadows at most %s points of theirs were turned over without it, %s with it' % (both(theirs['off'], '%d'), both(theirs['on'], '%d')))
    else:
        print('== THE SWITCH DID NOT REACH THE PIECES: in the frames that switch their shadows %s points of theirs were turned over without it, %s with it. Nothing in this log prices it' % (both(theirs['off'], '%d'), both(theirs['on'], '%d')))
    def say(what, key, fmt='%.0f', unit=' ms', scale=1.0):
        a, c = [b[key] / scale for b in off], [b[key] / scale for b in on]
        print('== %s: %s without the switch, %s with it: %s' % (what, both(a, fmt), both(c, fmt), told(a, c, fmt, unit)))
    counts = dict(off=[len(b['long']) for b in off], on=[len(b['long']) for b in on])
    print('== frames over 33 ms in a ride: %s without the switch, %s with it: %s' % (both(counts['off'], '%d'), both(counts['on'], '%d'), told(counts['off'], counts['on'], '%.1f', '')))
    say('the longest frame of a ride, ms (0: none over 33)', 'worst')
    say('the most %s in one frame, ms' % JOBNAME, 'most', '%.1f')
    say('%s over a whole ride, ms' % JOBNAME, 'all')
    say('points handed over in a whole ride, millions', 'points', '%.2f', ' million', 1e6)
    if all(b['holds'] for b in whole):
        say('the game\'s memory at the ride\'s end, MB (a hint at best: the launch goes on holding what an earlier war left; two launches tell it)', 'holds', '%.0f', ' MB')
    print('   TO LOOK AT: the pictures of the ride, a block with the switch beside one without (the same step numbers a block apart): the same picture, every army, camp, ship and shadow where it was')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
