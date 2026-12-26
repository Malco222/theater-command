#!/usr/bin/env python3
"""piecesspread.py: what the campaign map's armies and fleets cost at a month's end, made all at once or only where they are seen.

Why (25 December 2026). A month changes some 180 of the whole world's 310 army and fleet pieces in something they show,
and each was made again whole in the frame that laid the war: 270 to 360 ms of ShowArmies on the Mac (its logs of 24
December). The map graphics thread's tc.Speed.PiecesSpread (0 as it comes; 3 the value to try, ms a frame) makes only the
pieces in sight in that frame, the others a few ms a frame after it, or in the frame in which they come into sight.

The flight (pieces-spread.steps.txt) plays the same two months of one war four times in ONE launch, the switch set by a
step between them: 0, 3, 3, 0. This reader cuts the log into those blocks at the game's own line
    Speed: tc.Speed.PiecesSpread set to V, was W (a step of the step player)
and sets each frame beside its twins, from the game's own lines:
    Speed: a long frame, N ms (game G, draw D, ...); its jobs in ms ...: ShowWar 627.1, ShowArmies 333.9, FinishMonth 294.4, ...
    Speed: jobs of that frame run more than once: BuildPiece 182 times (the longest 4.1 ms), ...
    Speed: ms a frame (jobs inside others are counted in both): ..., KeepPieces 0.41 (worst 3.2), ...
    Tour near him: stop K of N (NATION) ... / Tour near him: over after K of N stops ...
    Calm travel: a frame of N ms fell in the eye's travel, and the eye went H hundredths ...
What it tells, each way: (1) the frames over a tenth of a second that fell in the eye's calm travel, how many and how
long; (2) the frame that lays a month (the one with FinishMonth), on the game thread, and ShowArmies in it; (3) the
pieces made in that frame (BuildPiece), how many and the longest single one; (4) KeepPieces in the frames after: the
most it took in any one frame, and the long frames it had a share of (not the frame in which the flight turns the
switch back to 0 and the game pays every piece still owed at once: that one is said apart). The same for each stop of the tour, and for the
frame that opens the war.

    python3 -I piecesspread.py [--switch=tc.Speed.KeepShips] <the launch's log, .gz or not>

Another switch of the same frames is read the same way (--switch=NAME: the blocks are cut at ITS set lines; the piece
speed-keepships, keep-ships.steps.txt, tc.Speed.KeepShips 0, 1, 1, 0: a fleet made again keeps the ships that stand
there). Its flight also holds one view still, several "look-at" steps of one place in a row, and the reader takes the
five seconds' lines that lie wholly inside that stretch,
    Speed: 5.0 s, 47.0 frames a second (worst frame 51.5 ms; ...); game 12.0 ms, draw 21.3 ms, graphics chip 16.9 ms
for the draw thread's ms a frame each way: the ships of a fleet at sea are handed to it every frame without the switch.

And --switch=tc.Speed.DeckPlanes (speed-deckplanes, deck-planes.steps.txt: 0, 1, 1, 0, another war opened between two
blocks so that every fleet is made again): the fighters on the decks of the map's ships in the map's own plain form. Its
flight holds the view twice in a block with the same view between them without the pieces' models (the step
"set tc.Speed.ProbeHide=Body+Hull", put back by the same step with nothing after the =), so each block says what the
models cost the chip with the Mac's heat left out, and the switch gives the difference of the two costs. The census's line
    Speed census, on screen by kind: ArmyPiece.Body 88 (102 sections, 640k triangles); ...
tells whether the switch reached the ships: with it the models have fewer triangles, or nothing here prices it. This one
is read in any game that has the switch: BuildPiece is not asked for, and a launch without its months still tells the view.

SPARES where every twin with the switch is under every twin without it; NOT TO BE TOLD where they overlap. NO READING
where the log has no step that set the switch, the switch did not hold, a block has no month's laying, or the game
names no BuildPiece (a game without the switch's commit).
"""
import gzip
import re
import statistics as st
import sys
from datetime import datetime

HEAD = re.compile(r'^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):(\d{3})\]\[\s*(\d+)\](.*)')
SET = re.compile(r'Speed: tc\.Speed\.PiecesSpread set to (\S+), was (\S+) \(a step of the step player\)')
LAUNCH = re.compile(r'Speed: tc\.Speed\.PiecesSpread set to (\S+) \(-TheaterSet\)')
LONG = re.compile(r'Speed: a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+)[^)]*\)[^;]*; its jobs in ms[^:]*: (.*)$')
OFTEN = re.compile(r'Speed: jobs of that frame run more than once: (.*)$')
RUNS = re.compile(r'([A-Za-z_][\w:.]*) (\d+) times \(the longest ([\d.]+) ms\)')
JOB = re.compile(r'([A-Za-z_][\w:.]*) ([\d.]+)')
WINDOW = re.compile(r'Speed: ms a frame \(jobs inside others are counted in both\): (.*)$')
WORST = re.compile(r'([A-Za-z_][\w:.]*) ([\d.]+) \(worst ([\d.]+)\)')
STOP = re.compile(r'Tour near him: stop (\d+) of (\d+) \(([^)]*)\)')
OVER = re.compile(r'Tour near him: over after (\d+) of (\d+) stops')
STALL = re.compile(r"Calm travel: a frame of (\d+) ms fell in the eye's travel")
ENDED = re.compile(r'Speed: the rules took ([\d.]+) ms over endMonth')
FRAMES = re.compile(r'Speed: ([\d.]+) s, ([\d.]+) frames a second \(worst frame ([\d.]+) ms;[^)]*\); game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms')
STEP = re.compile(r'Steps: (\d+) \(line \d+\) (\S+) ?(.*?): [A-Z]')
HIDE = re.compile(r'Speed: tc\.Speed\.ProbeHide set to (.*), was .*? ?\(a step of the step player\)')
HID = re.compile(r'Speed probe: tc\.Speed\.ProbeHide "([^"]+)" hid (\d+) parts')
CENSUS = 'Speed census, on screen by kind: '
MODEL = re.compile(r'ArmyPiece\.(?:Body|Hull) (\d+) \((\d+) sections?, (\d+)k triangles')
OWN = 'tc.Speed.PiecesSpread'    # (the switch this reader was written for; --switch names another)
FEWER = ('tc.Speed.DeckPlanes',)    # (switches that take triangles out of the pieces' models: no BuildPiece needed, and the census must show it)
SWITCH = OWN
AFTER = 2.0    # (s after a month's laying in which a long frame with KeepPieces is "the frames after")
SHARE = 5.0    # (ms of KeepPieces in a long frame from which the frame is named)


def for_switch(name):
    """The blocks cut at another switch's lines than the pieces' own."""
    global SET, LAUNCH, SWITCH
    SWITCH = name
    SET = re.compile(SET.pattern.replace(re.escape(OWN), re.escape(name)))
    LAUNCH = re.compile(LAUNCH.pattern.replace(re.escape(OWN), re.escape(name)))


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
    return dict(way=way, how=how, opened=None, months=[], stalls=[], keep_worst=0.0, keep_frames=[], windows=0, named=False, turned_off=False, paid=[], steady=[], place=None, bare=[], hid=0, seen=[])


def new_month():
    return dict(stops=[], tour=[], laid=None, over=None)


def read(path):
    """The log cut into blocks at each step that set the switch; None for the first block's way where the launch did not say."""
    blocks = [new_block(None, 'as launched')]
    month, last, laid_at, wants_month = None, None, None, False
    look = None    # (a view held still: the place of the look-at step last done, since when, and the five seconds' lines since)
    hiding = False    # (a step has the pieces' models left out of the picture: tc.Speed.ProbeHide)
    for t, text in lines(path):
        m = LAUNCH.search(text)
        if m and len(blocks) == 1 and blocks[0]['way'] is None:
            blocks[0]['way'] = number(m[1])
            continue
        m = SET.search(text)
        if m:
            before = blocks[-1]['way']
            blocks.append(new_block(number(m[1]), 'set by a step'))
            # (turned back to 0, the game makes every piece that still owes its model in the next frame: the flight's own
            # doing between two wars, which no month of play has)
            blocks[-1]['turned_off'] = bool(before and before > 0.0 and blocks[-1]['way'] is not None and blocks[-1]['way'] <= 0.0)
            month, last, laid_at, wants_month = None, None, None, False
            look = None
            continue
        b = blocks[-1]
        m = HIDE.search(text)
        if m:
            hiding = bool(m[1].strip())
            look = None
            continue
        m = HID.search(text)
        if m:
            b['hid'] = max(b['hid'], int(m[2]))
            continue
        if CENSUS in text:
            # (what was drawn in that moment, while the eye stood at its place)
            models = MODEL.findall(text)
            if look is not None and not hiding and models:
                b['seen'].append(sum(int(m[2]) for m in models))
            continue
        m = STEP.search(text)
        if m:
            # (a step's line is written when the step is done: after a look-at's the eye stands at its place, and it stands
            # there until a step that is no look-at of the same place is done)
            if m[2] == 'look-at' and look is not None and look['place'] == m[3]:
                b['bare' if hiding else 'steady'] += [w for w in look['pending'] if w['t'] - w['secs'] >= look['since']]
                b['place'] = m[3]
                look['pending'] = []
            elif m[2] == 'look-at':
                look = dict(place=m[3], since=t, pending=[])
            else:
                look = None
            continue
        m = FRAMES.search(text)
        if m:
            if look is not None:
                look['pending'].append(dict(t=t, secs=float(m[1]), rate=float(m[2]), game=float(m[4]), draw=float(m[5]), chip=float(m[6])))
            continue
        if ENDED.search(text):
            # (the rules have played a month: what is laid from here on is that month's tour and its last picture)
            month = new_month()
            b['months'].append(month)
            last, laid_at = None, None
            continue
        m = STOP.search(text)
        if m and month is not None:
            month['tour'].append('%s of %s (%s)' % (m[1], m[2], m[3]))
            continue
        m = OVER.search(text)
        if m and month is not None:
            month['over'] = '%s of %s' % (m[1], m[2])
            continue
        m = STALL.search(text)
        if m:
            b['stalls'].append(int(m[1]))
            continue
        m = LONG.search(text)
        if m:
            jobs = {j[1]: float(j[2]) for j in JOB.finditer(m[4])}
            frame = dict(ms=float(m[1]), game=float(m[2]), draw=float(m[3]), jobs=jobs, runs={}, t=t)
            last = frame
            b['named'] = b['named'] or 'BuildPiece' in jobs
            if 'LayOutWar' in jobs and b['months']:
                # (a war opened after the block's months: another one, there so that the next block makes every piece again)
                month = None
            elif 'LayOutWar' in jobs:
                if b['opened'] is None or jobs['LayOutWar'] > b['opened']['jobs'].get('LayOutWar', 0.0):
                    b['opened'] = frame
            elif month is not None and 'FinishMonth' in jobs and jobs.get('ShowWar', 0.0) >= 20.0:
                if month['laid'] is None:
                    month['laid'] = frame
                    laid_at = t
            elif month is not None and month['laid'] is None and jobs.get('ShowWar', 0.0) >= 20.0:
                month['stops'].append(frame)
            if jobs.get('KeepPieces', 0.0) >= SHARE and b['turned_off'] and b['opened'] is None:
                b['paid'].append(dict(keep=jobs['KeepPieces'], game=float(m[2])))
            elif jobs.get('KeepPieces', 0.0) >= SHARE:
                b['keep_frames'].append(dict(keep=jobs['KeepPieces'], game=float(m[2]), after=laid_at is not None and 0.0 < t - laid_at <= AFTER))
            continue
        m = OFTEN.search(text)
        if m and last is not None:
            last['runs'] = {r[1]: (int(r[2]), float(r[3])) for r in RUNS.finditer(m[1])}
            continue
        m = WINDOW.search(text)
        if m:
            b['windows'] += 1
            for w in WORST.finditer(m[1]):
                if w[1] == 'KeepPieces':
                    b['keep_worst'] = max(b['keep_worst'], float(w[3]))
    return blocks


def both(values, fmt='%.0f'):
    """Each twin's figure, one after another; said once where they are the same."""
    said = [fmt % v for v in values]
    return 'none' if not said else said[0] if len(set(said)) == 1 else ' and '.join(said)


def told(off, on, fmt='%.0f'):
    """What the switch does to a figure: every twin with it under every twin without it, or not to be told."""
    if not off or not on:
        return 'no twin to set beside it'
    less = st.mean(off) - st.mean(on)
    if max(on) < min(off):
        return ('SPARES ' + fmt + ' ms') % less + ('' if len(off) > 1 and len(on) > 1 else ' with a single twin on one side: a hint')
    if min(on) > max(off):
        return ('COSTS ' + fmt + ' ms MORE WITH THE SWITCH') % -less
    if (fmt % abs(less)).strip('0.') == '':
        return 'NOT TO BE TOLD (no difference, the twins overlap)'
    return ('NOT TO BE TOLD (' + fmt.replace('%', '%+') + ' ms with the switch, the twins overlap)') % -less


def chip(windows, key='chip'):
    """The mean of the five seconds' lines (told to a tenth of a ms each: the mean of several is finer than their median)."""
    return st.mean(w[key] for w in windows)


def models(off, on):
    """What the pieces' models cost in the view held still, by hiding them there, and what the switch takes off that."""
    seen = {way: [max(b['seen']) for b in some if b['seen']] for way, some in (('off', off), ('on', on))}
    if SWITCH in FEWER:
        if not seen['off'] or not seen['on']:
            print('== NOT TO BE TOLD WHETHER THE SWITCH REACHED THE SHIPS: the census names no ArmyPiece.Body or Hull in the view held still both ways')
        elif max(seen['on']) < min(seen['off']):
            print('== the pieces\' models in that view: %s thousand triangles at 0, %s with the switch: it reached the ships' % (both(seen['off'], '%d'), both(seen['on'], '%d')))
        else:
            print('== THE SWITCH DID NOT REACH THE SHIPS: %s thousand triangles of the models in that view at 0, %s with it. Nothing in this log prices it' % (both(seen['off'], '%d'), both(seen['on'], '%d')))
    asked = [b for b in off + on if b['bare'] and b['steady']]
    if not asked:
        if SWITCH in FEWER:
            print('== the pieces\' models were never hidden in the view held still: no price of them')
        return
    if not all(b['hid'] for b in asked):
        print('== NO PRICE OF THE PIECES: the probe hid no part in block %s' % ', '.join(str(n) for n in sorted(b['n'] for b in asked if not b['hid'])))
        return
    for what, key in (('of the graphics chip', 'chip'), ('of the draw thread', 'draw')):
        cost = {way: [chip(b['steady'], key) - chip(b['bare'], key) for b in some if b in asked] for way, some in (('off', off), ('on', on))}
        if cost['off'] and cost['on']:
            print('%s %s, armies and fleets: %s ms a frame at 0, %s with the switch: %s' % ('== WHAT THE PIECES\' MODELS COST IN THAT VIEW (each block\'s own, the Mac\'s heat left out)' if key == 'chip' else '      and', what, both(cost['off'], '%.2f'), both(cost['on'], '%.2f'), told(cost['off'], cost['on'], '%.2f')))
        else:
            print('== what the pieces\' models cost in that view %s: %s ms a frame, one way only' % (what, both(cost['off'] or cost['on'], '%.2f')))


def pieces(frame):
    """(BuildPiece's ms in a frame, how many pieces, the longest single one); None where the log does not tell a part."""
    if frame is None:
        return None, None, None
    ms = frame['jobs'].get('BuildPiece')
    runs = frame['runs'].get('BuildPiece')
    if runs:
        return ms, runs[0], runs[1]
    # (the line of runs names a job that ran more than once and took 20 ms together: under that, one piece or none)
    return ms, None, None


def say_frame(frame, counts=True):
    if frame is None:
        return 'NO SUCH FRAME IN THE LOG'
    ms, count, longest = pieces(frame)
    jobs = frame['jobs']
    words = 'game thread %.0f ms' % frame['game']
    for name in ('LayOutWar', 'ShowWar', 'ShowArmies', 'ShowFleets', 'FinishMonth'):
        if name in jobs:
            words += ', %s %.0f' % (name, jobs[name])
    if not counts:
        pass    # (a game that does not time BuildPiece at all: nothing is said of the pieces made)
    elif ms is None:
        words += ', no piece made in it that the log names (BuildPiece under half a ms)'
    elif count is None:
        words += ', BuildPiece %.1f ms (one piece, or under 20 ms together: the log does not count them)' % ms
    else:
        words += ', BuildPiece %.0f ms in %d pieces, the longest single one %.1f' % (ms, count, longest)
    return words


def main(argv):
    named = [a.split('=', 1)[1] for a in argv if a.startswith('--switch=')]
    argv = [a for a in argv if not a.startswith('--switch=')]
    if len(argv) != 1 or len(named) > 1 or any(not n.startswith('tc.') for n in named):
        print(__doc__)
        return 2
    if named and named[0] != OWN:
        for_switch(named[0])
    blocks = read(argv[0])
    head = "== THE CAMPAIGN MAP'S ARMIES AND FLEETS AT A MONTH'S END, ALL MADE AT ONCE OR ONLY THOSE IN SIGHT (tc.Speed.PiecesSpread)"
    if SWITCH != OWN:
        head = "== THE CAMPAIGN MAP'S ARMIES AND FLEETS AT A MONTH'S END AND IN A VIEW HELD STILL, WITHOUT AND WITH %s" % SWITCH
    if len(blocks) == 1:
        print(head + ': NO READING: the log has no step that set the switch ("set" is not a verb of this game\'s step player, or the step file is another)')
        return 0
    if blocks[0]['way'] is None:
        blocks[0]['way'] = 0.0
        blocks[0]['how'] = 'as it comes: the launch did not say'
    if any(b['way'] is None for b in blocks):
        print(head + ': NO READING: a step set the switch to something that is no number')
        return 0
    off = [b for b in blocks if b['way'] <= 0.0]
    on = [b for b in blocks if b['way'] > 0.0]
    if not off or not on:
        print(head + ': NO READING: THE SWITCH DID NOT HOLD both ways (%s)' % ', '.join('block %d at %g' % (k + 1, b['way']) for k, b in enumerate(blocks)))
        return 0
    if not any(b['named'] for b in blocks) and SWITCH not in FEWER:
        print(head + ': NO READING: no long frame of this log names BuildPiece (a game without the switch\'s commit, or no piece was made)')
        return 0
    for k, b in enumerate(blocks):
        b['n'] = k + 1
    short = [b for b in blocks if not any(m['laid'] for m in b['months'])]
    whole = [b for b in blocks if b not in short]
    if SWITCH in FEWER and [b for b in off if b['steady']] and [b for b in on if b['steady']]:
        if short:
            print('   no month was laid in block %s (the months did not end, or the launch ran out of time): the view held still is read all the same' % ', '.join(str(b['n']) for b in short))
        whole, short = blocks, []
    if short and not ([b for b in whole if b['way'] <= 0.0] and [b for b in whole if b['way'] > 0.0]):
        print(head + ': NO READING: no month was laid in block %s (no long frame with FinishMonth: the months did not end, or the launch ran out of time)' % ', '.join(str(b['n']) for b in short))
        return 0
    counts = any(b['named'] for b in blocks)
    print(head + ', ms (%s)' % ', '.join('block %d at %g' % (b['n'], b['way']) for b in blocks))
    if short:
        print('   BLOCK %s HAS NO MONTH LAID (the launch ran out of time?): left out, so a way has fewer twins' % ', '.join(str(b['n']) for b in short))
        blocks = whole
        off = [b for b in blocks if b['way'] <= 0.0]
        on = [b for b in blocks if b['way'] > 0.0]
    for b in blocks:
        k = b['n'] - 1
        print('   block %d, the switch at %g (%s): %d months ended' % (k + 1, b['way'], b['how'], len(b['months'])))
        for f in b['paid']:
            print('      as the switch was turned back to 0 the pieces still owed were made at once: KeepPieces %.0f ms in a frame of %.0f on the game thread (the flight\'s own doing between two wars, no frame of play: in no figure but this block\'s five seconds\' lines)' % (f['keep'], f['game']))
        print('      the war opened: ' + say_frame(b['opened'], counts))
        for i, month in enumerate(b['months']):
            print('      month %d, %d stop%s of the tour near him%s' % (i + 1, len(month['tour']), '' if len(month['tour']) == 1 else 's', ' (%s)' % ', '.join(month['tour']) if month['tour'] else ''))
            for j, frame in enumerate(month['stops']):
                print('         a frame that lays a stop: ' + say_frame(frame, counts))
            print('         the frame that lays the month: ' + say_frame(month['laid'], counts))
        if b['steady']:
            print('      the view held still (look-at %s): %d five seconds\' lines wholly inside it, the draw thread %.1f ms a frame at the median (%.1f to %.1f), the game thread %.1f, the graphics chip %.1f, %.1f frames a second' % (
                b['place'], len(b['steady']), st.median(w['draw'] for w in b['steady']), min(w['draw'] for w in b['steady']), max(w['draw'] for w in b['steady']),
                st.median(w['game'] for w in b['steady']), st.median(w['chip'] for w in b['steady']), st.median(w['rate'] for w in b['steady'])))
        if b['bare'] or b['hid']:
            print('      the same view without the pieces\' models (%d parts hidden): %s' % (b['hid'], 'no five seconds\' line wholly inside it' if not b['bare'] else
                '%d five seconds\' lines, the graphics chip %.2f ms a frame for %.2f with them%s' % (len(b['bare']), chip(b['bare']), chip(b['steady']) if b['steady'] else float('nan'),
                    '' if not b['seen'] else '; the census counts %dk triangles of the models on screen' % max(b['seen']))))
        keep = sorted(b['keep_frames'], key=lambda f: -f['keep'])
        if SWITCH == OWN or keep or b['keep_worst'] > 0.0:
            print('      KeepPieces: at most %.1f ms in any one frame by the five seconds\' lines (%d of them); %d long frames had %g ms of it or more%s' % (
                b['keep_worst'], b['windows'], len(keep), SHARE,
                '' if not keep else ', the most %.1f ms in a frame of %.0f on the game thread; %d of them within %g s after a month was laid' % (
                    keep[0]['keep'], keep[0]['game'], sum(1 for f in keep if f['after']), AFTER)))
        print('      frames over a tenth of a second in the eye\'s calm travel: %d%s' % (
            len(b['stalls']), '' if not b['stalls'] else ' (%s ms)' % ', '.join(str(s) for s in b['stalls'][:12])))
    # (the same war opened again plays the same months: where it did not, a frame has no twin)
    tours = [[(len(m['tour']), m['over']) for m in b['months']] for b in blocks]
    same = all(t == tours[0] for t in tours)
    if not same:
        print('   THE MONTHS DIFFER FROM BLOCK TO BLOCK (stops of the tour, month by month: %s): the war did not play the same months again, so a frame is set beside one that is not its twin' % (
            '; '.join('block %d %s' % (b['n'], ' '.join(str(n) for n, _ in t)) for b, t in zip(blocks, tours))))
    count = min(len(b['months']) for b in blocks)
    sums = dict(off=[0.0] * len(off), on=[0.0] * len(on))
    for i in range(count):
        laid = dict(off=[b['months'][i]['laid'] for b in off], on=[b['months'][i]['laid'] for b in on])
        if any(f is None for f in laid['off'] + laid['on']):
            print('== month %d: its laying is not in every block: not set side by side' % (i + 1))
            continue
        game = {way: [f['game'] for f in laid[way]] for way in laid}
        armies = {way: [f['jobs'].get('ShowArmies', 0.0) for f in laid[way]] for way in laid}
        made = {way: [pieces(f) for f in laid[way]] for way in laid}
        for way in ('off', 'on'):
            sums[way] = [a + g for a, g in zip(sums[way], game[way])]
        def many(way):
            got = [p for p in made[way] if p[1] is not None]
            if len(got) < len(made[way]):
                return 'BuildPiece %s ms, its pieces not counted by the log' % both([p[0] or 0.0 for p in made[way]])
            return '%s pieces in %s ms, the longest single one %s' % (both([p[1] for p in got], '%d'), both([p[0] for p in got]), both([p[2] for p in got], '%.1f'))
        print('== month %d, the frame that lays it (with FinishMonth), game thread: %s ms at 0, %s with the switch: %s' % (i + 1, both(game['off']), both(game['on']), told(game['off'], game['on'])))
        print('      ShowArmies in it %s at 0, %s with the switch; ' % (both(armies['off']), both(armies['on'])) + (
            'made in it at 0: %s; with the switch: %s' % (many('off'), many('on')) if counts else 'this game times no BuildPiece, so the pieces made in it are not counted'))
        if not any('ShowFleets' in f['jobs'] for f in laid['off'] + laid['on']):
            print('      (ShowFleets is no timed job of this game: %s)' % ('the fleets\' pieces are in BuildPiece, their laying in ShowWar\'s other jobs' if counts else 'the fleets\' pieces are in ShowWar\'s other jobs'))
        else:
            fleets = {way: [f['jobs'].get('ShowFleets', 0.0) for f in laid[way]] for way in laid}
            print('      ShowFleets in it %s ms at 0, %s with the switch: %s' % (both(fleets['off'], '%.1f'), both(fleets['on'], '%.1f'), told(fleets['off'], fleets['on'], '%.1f')))
        stops = dict(off=[[f['game'] for f in b['months'][i]['stops']] for b in off], on=[[f['game'] for f in b['months'][i]['stops']] for b in on])
        if any(stops['off']) or any(stops['on']):
            each = min(len(s) for s in stops['off'] + stops['on'])
            for j in range(each):
                a, c = [s[j] for s in stops['off']], [s[j] for s in stops['on']]
                print('      its tour\'s stop %d, the frame that lays it: %s ms at 0, %s with the switch: %s' % (j + 1, both(a), both(c), told(a, c)))
            if any(len(s) != each for s in stops['off'] + stops['on']):
                print('      (another count of laid stops from block to block: %s at 0, %s with the switch; only those every block has are set side by side)' % (
                    both([len(s) for s in stops['off']], '%d'), both([len(s) for s in stops['on']], '%d')))
    # (the launch's first war is dearer than any later one whatever the switch says: it has no twin)
    opened = dict(off=[b['opened']['game'] for b in off if b['n'] > 1 and b['opened']], on=[b['opened']['game'] for b in on if b['n'] > 1 and b['opened']])
    first = next((b['opened'] for b in blocks if b['n'] == 1), None)
    if opened['on'] and opened['off']:
        print('== the frame that opens the war again (a second war of the sitting; the launch\'s first, %s ms, is left out): %s ms at 0, %s with the switch: %s' % (
            'not in the log' if first is None else '%.0f' % first['game'], both(opened['off']), both(opened['on']), told(opened['off'], opened['on'])))
    elif opened['on']:
        print('== the frame that opens the war again: %s ms with the switch, and no second war at 0 in this log to set beside it (the launch\'s first, %s ms, is dearer whatever the switch says)' % (
            both(opened['on']), 'not in the log' if first is None else '%.0f' % first['game']))
    stalls = dict(off=[s for b in off for s in b['stalls']], on=[s for b in on for s in b['stalls']])
    def travel(way):
        got = stalls[way]
        return 'none' if not got else '%d, median %.0f ms, longest %d' % (len(got), st.median(got), max(got))
    print('== frames over a tenth of a second in the eye\'s calm travel: at 0 %s; with the switch %s' % (travel('off'), travel('on')))
    # (a view held still: each block's median of its five seconds' lines is one twin)
    still = dict(off=[b for b in off if b['steady']], on=[b for b in on if b['steady']])
    if SWITCH != OWN and not still['off'] and not still['on']:
        print('== no view held still in this log (no five seconds\' line lies wholly between the first and the last of several looks at one place): nothing told of the draw thread')
    if still['off'] or still['on']:
        if not still['off'] or not still['on']:
            print('== the view held still: its five seconds\' lines are not in blocks of both ways (%d at 0, %d with the switch): not set side by side' % (len(still['off']), len(still['on'])))
        else:
            for what, key in (('the draw thread', 'draw'), ('the game thread', 'game'), ('the graphics chip', 'chip')):
                a, c = [st.median(w[key] for w in b['steady']) for b in still['off']], [st.median(w[key] for w in b['steady']) for b in still['on']]
                print('%s %s, ms a frame: %s at 0, %s with the switch: %s' % ('== the view held still (look-at %s),' % still['off'][0]['place'] if key == 'draw' else '      in it', what, both(a, '%.1f'), both(c, '%.1f'), told(a, c, '%.1f')))
            print('      (%s five seconds\' lines at 0, %s with the switch; a line is taken only where all of it lies between the first and the last look of the stretch)' % (
                both([len(b['steady']) for b in still['off']], '%d'), both([len(b['steady']) for b in still['on']], '%d')))
    models(off, on)
    worst = max(b['keep_worst'] for b in on)
    keep = sorted((f for b in on for f in b['keep_frames']), key=lambda f: -f['keep'])
    if SWITCH == OWN or keep or worst > 0.0:
        print('== KeepPieces with the switch (the pieces made after, and those that come into sight): at most %.1f ms in any one frame; %s' % (
            worst, 'no long frame had %g ms of it' % SHARE if not keep else '%d long frames had %g ms of it or more, the most %.1f ms in a frame of %.0f on the game thread%s' % (
                len(keep), SHARE, keep[0]['keep'], keep[0]['game'], ': A FRAME OVER 33 MS THAT THE SWITCH MADE, to be weighed against what it spares' if keep[0]['game'] > 33.4 and keep[0]['keep'] > 0.5 * keep[0]['game'] else '')))
    if count > 1 and all(sums[way] for way in sums) and any(s > 0 for s in sums['off']):
        print('== SO, %s together: %s ms of the game thread at 0, %s with the switch: %s' % ('the %d months\' laying frames' % count, both(sums['off']), both(sums['on']), told(sums['off'], sums['on'])))
    if SWITCH == OWN:
        print('   TO LOOK AT: the pictures after each month of a block with the switch beside the same month of one without (the steps\' pictures, the same step numbers a block apart): the same armies and fleets, none missing and none with an old number')
    else:
        print('   TO LOOK AT: the pictures of the view held still and after each month, a block with the switch beside one without (the steps\' pictures, the same step numbers a block apart): the same picture')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
