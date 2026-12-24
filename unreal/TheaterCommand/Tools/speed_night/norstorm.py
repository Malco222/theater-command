#!/usr/bin/env python3
"""norstorm.py: the short stutters of a live land battle, read out of the game's speed logs (-TheaterSpeedLog).

  norstorm.py nor-1.log nor-2.log ...      one block a log, then all of them side by side
  norstorm.py -b 40 logs...                call it a stutter from 40 ms of the chip's time a frame (30 if not said)

A stutter here is three or more long frames in a row, each within half a second of the one before, in which the
graphics chip's time is at the bar or over it and the game thread's under 25 ms: the picture slows for a quarter of a
second to a second with nothing made and the game itself quick. On the Mac's nights of 23 and 24 December Normandy had
them in rows 4 to 4.6 s apart on a warm Mac and none at all on a cool one, with the same battle seen from the same
place. What the block of a log says:
  the run as a whole (frames a second over its 5 s windows after the first two, the chip's time, the heat it had)
  its stutters: how many, how long the picture was slow in all, the worst frame's chip time
  the rows: how many stutters came 3.5 to 5.5 s after the one before, and those gaps' middle in seconds and in frames
  four strips, one sign for every 5 s window: the Mac's heat level (0 cool to 3), the stutters begun in it, the
  chip's time (0 to 9 and A to F: ms over 10, so 4 is 14 ms and A is 20), and the window's form:
    F full (58 frames a second and over), e evenly slow (under 56 with no stutter begun in it), p pulsed (a stutter
    begun in it), - between
  the forms counted over 45 to 265 s of the run, where the cool run of 24 December makes 59.5 a second: a warm Mac
  slows Normandy there evenly (49 to 54 a second, chip 17 to 20 ms) or in pulses (full between two stutters), and both
  come to about the same rate. (A run with a frame cap under 56 is "evenly slow" by its cap: read its stutters.)
  by setting, in a run whose settings take turns (-TheaterLookTime): how long each was in hand, how many stutters began
  in it, how many a minute, and how many seconds after it took over each began. (One begun within half a second of a
  change belongs to the setting before.) Seen on 24 December (nor-looks.log, turns of 3.5 s): the stutters came 2.4 to
  3.5 s after the game as built took over again from a lighter setting, and none in the smaller picture's own turns.
Nothing is written; it only reads.
"""
import re
import sys
import statistics as st

STAMP = re.compile(r'^\[[\d.]+-(\d+)\.(\d+)\.(\d+):(\d+)\]\[\s*(\d+)\]')
WIN = re.compile(r'Speed: ([\d.]+) s, ([\d.]+) frames a second \(worst frame ([\d.]+) ms; (\d+) of (\d+) over 33 ms.*?graphics chip ([\d.]+) ms')
HEAT = re.compile(r'Speed: the machine: heat (\w+) \((\d) of 4\)')
LONG = re.compile(r'Speed: a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+), graphics chip ([\d.]+) ms\)')
SET = re.compile(r'names no console variable')
ENDED = re.compile(r'Land battle: ended at')
TURN = re.compile(r'Whole look timing: window \d+, (.+?): [\d.]+ frames a second')
BEGUN = re.compile(r'Whole look timing: begun, ')
HELD = re.compile(r'Whole look timing: view \d+ (held|let go)')
STRETCH = (45.0, 265.0)  # (s into the run: the stretch the forms are counted over)


def read(path, bar):
    t0 = None
    last, base = None, 0
    wins, longs, unknown, ended = [], [], 0, None
    turns, since = [], None  # (each turn of a setting: from, to, name)
    for line in open(path, errors='replace'):
        m = STAMP.match(line)
        if not m:
            continue
        t = int(m[1]) * 3600 + int(m[2]) * 60 + int(m[3]) + int(m[4]) / 1e3
        if t0 is None:
            t0 = t
        if t < t0 - 1:  # (a run over midnight)
            t += 86400
        f = int(m[5])
        if last is not None and f < last - 500:  # (the log's frame number wraps at 1000)
            base += 1000
        last = f
        w = WIN.search(line)
        if w:
            wins.append(dict(t=t - t0, secs=float(w[1]), fps=float(w[2]), chip=float(w[6]), heat=None))
            continue
        h = HEAT.search(line)
        if h and wins and wins[-1]['heat'] is None:
            wins[-1]['heat'] = int(h[2])
            continue
        g = LONG.search(line)
        if g:
            longs.append((t - t0, base + f, float(g[1]), float(g[2]), float(g[4])))
            continue
        if BEGUN.search(line) or HELD.search(line):
            since = t - t0  # (the first turn begins, or begins again after a held view)
            continue
        c = TURN.search(line)
        if c:
            if since is not None:
                turns.append((since, t - t0, c[1]))
            since = t - t0
            continue
        if SET.search(line):
            unknown += 1
        if ended is None and ENDED.search(line):
            ended = t - t0
    storms, cur = [], []
    for e in longs:
        ok = e[4] >= bar and e[3] < 25
        if ok and cur and e[0] - cur[-1][0] <= 0.5:
            cur.append(e)
        else:
            if len(cur) >= 3:
                storms.append(cur)
            cur = [e] if ok else []
    if len(cur) >= 3:
        storms.append(cur)
    return wins, storms, unknown, ended, turns


def hexsign(chip):
    return '%X' % min(15, max(0, int(round(chip - 10))))


def by_setting(turns, storms):
    """The stutters of a run whose settings take turns, by the setting in hand as each began."""
    secs, begun = {}, {}
    for a, b, name in turns:
        secs[name] = secs.get(name, 0.0) + b - a
        begun.setdefault(name, [])
    for s in storms:
        at = s[0][0]
        for k, (a, b, name) in enumerate(turns):
            if a <= at < b:
                if at - a < 0.5 and k and turns[k - 1][1] == a:
                    a, b, name = turns[k - 1]
                begun[name].append(at - a)
                break
    for name in secs:
        n = len(begun[name])
        print(f"  {name:<12} in hand {secs[name]:4.0f} s: {n:2d} stutters, {60.0 * n / max(secs[name], 1.0):4.1f} a minute"
              + (f"; begun {' '.join(f'{x:.1f}' for x in begun[name])} s after it took over" if n else ""))


def block(path, bar):
    wins, storms, unknown, ended, turns = read(path, bar)
    name = path.split('/')[-1]
    if len(wins) < 4:
        print(f"{name}: no speed windows in it (was it flown with -TheaterSpeedLog?)")
        return None
    body = wins[2:]
    frames = sum(w['fps'] * w['secs'] for w in body)
    secs = sum(w['secs'] for w in body)
    heats = [w['heat'] for w in body if w['heat'] is not None]
    slow = sum(sum(e[2] for e in s) for s in storms) / 1000.0
    worst = max((e[4] for s in storms for e in s), default=0.0)
    gaps = [(b[0][0] - a[0][0], b[0][1] - a[0][1]) for a, b in zip(storms, storms[1:]) if 3.5 <= b[0][0] - a[0][0] <= 5.5]
    forms, strip, inside = dict(F=0, e=0, p=0), [], []
    for w in wins:
        begun = any(w['t'] - w['secs'] <= s[0][0] < w['t'] for s in storms)
        sign = 'p' if begun else 'F' if w['fps'] >= 58 else 'e' if w['fps'] < 56 else '-'
        strip.append(sign)
        if STRETCH[0] <= w['t'] <= STRETCH[1]:
            inside.append(w)
            if sign in forms:
                forms[sign] += 1
    row = dict(name=name, fps=frames / secs, chip=st.mean(w['chip'] for w in body), storms=len(storms), slow=slow, worst=worst,
               full=forms['F'], even=forms['e'], pulsed=forms['p'],
               rows=len(gaps), gap_s=st.median(g[0] for g in gaps) if gaps else 0.0, gap_f=st.median(g[1] for g in gaps) if gaps else 0.0,
               heat=''.join(str(h) for h in sorted(set(heats))), unknown=unknown)
    print(f"{name}: {row['fps']:.1f} frames a second over {secs:.0f} s, the chip {row['chip']:.1f} ms a frame; heat levels met: {row['heat'] or '?'}"
          + ("" if ended else "; NO 'Land battle: ended' LINE: the run was cut short"))
    if unknown:
        print(f"  {unknown} of its settings named no console variable: THE RUN IS AS BUILT, NOT WHAT ITS NAME SAYS")
    print(f"  stutters (chip {bar:.0f} ms and over): {len(storms)}; the picture slow for {slow:.1f} s in all; the worst frame's chip time {worst:.0f} ms")
    if gaps:
        print(f"  in rows: {len(gaps)} came 3.5 to 5.5 s after the one before (middle gap {row['gap_s']:.2f} s, {row['gap_f']:.0f} frames)")
    if storms:
        print("  begun at (s into the run): " + ' '.join(f"{s[0][0]:.0f}" for s in storms)[:300])
    print("  heat   " + ''.join('?' if w['heat'] is None else str(w['heat']) for w in wins))
    print("  begun  " + ''.join((lambda n: str(min(n, 9)) if n else '.')(sum(1 for s in storms if w['t'] - w['secs'] <= s[0][0] < w['t'])) for w in wins))
    print("  chip   " + ''.join(hexsign(w['chip']) for w in wins))
    print("  form   " + ''.join(strip))
    if turns:
        by_setting(turns, storms)
    if inside:
        print(f"  {STRETCH[0]:.0f} to {STRETCH[1]:.0f} s of the run: {sum(w['fps'] * w['secs'] for w in inside) / sum(w['secs'] for w in inside):.1f} frames a second, the chip "
              f"{st.mean(w['chip'] for w in inside):.1f} ms; of its {len(inside)} windows {forms['F']} full, {forms['e']} evenly slow, {forms['p']} with a stutter")
    return row


def main():
    args = sys.argv[1:]
    bar = 30.0
    if '-b' in args:
        k = args.index('-b')
        bar = float(args[k + 1])
        del args[k:k + 2]
    if not args:
        sys.exit(__doc__)
    rows = [r for r in (block(p, bar) for p in args) if r]
    if len(rows) > 1:
        print(f"\nSide by side (stutters at chip {bar:.0f} ms and over):")
        print(f"  {'run':<28}{'frames/s':>9}{'chip ms':>9}{'heat':>6}{'stutters':>10}{'slow s':>8}{'worst':>7}{'in rows':>9}{'gap s':>7}{'full':>6}{'even':>6}{'pulsed':>8}")
        for r in rows:
            print(f"  {r['name'][:27]:<28}{r['fps']:9.1f}{r['chip']:9.1f}{r['heat']:>6}{r['storms']:10d}{r['slow']:8.1f}{r['worst']:7.0f}{r['rows']:9d}"
                  + (f"{r['gap_s']:7.2f}" if r['rows'] else f"{'':>7}") + f"{r['full']:6d}{r['even']:6d}{r['pulsed']:8d}"
                  + ("   SETTING NOT KNOWN" if r['unknown'] else ""))
        print(f"  (full, even, pulsed: 5 s windows between {STRETCH[0]:.0f} and {STRETCH[1]:.0f} s of the run at 58 frames a second and over, under 56 with no stutter, with a stutter)")


if __name__ == '__main__':
    main()
