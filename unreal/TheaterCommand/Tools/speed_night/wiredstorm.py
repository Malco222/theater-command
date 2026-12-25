#!/usr/bin/env python3
"""wiredstorm.py: the Mac's memory under the short stutters of a flight (wiredwatch.py's file beside the game's log).

  wiredstorm.py <the flight's log> <wiredwatch.py's .tsv>
  wiredstorm.py -b 40 <log> <tsv>          call it a stutter from 40 ms of the chip's time a frame (30 if not said)

A stutter is what norstorm.py counts: three or more long frames in a row, each within half a second of the one before,
the graphics chip's time at the bar or over it and the game thread's under 25 ms. Two readings of them stand side by
side, and the watcher's file is what parts them:
  the memory reading   macOS takes the game's graphics memory out of residency some seconds after its last declared use
                       and wires it back at the next; meanwhile every pass waits. Then the Mac's WIRED memory falls and
                       rises by hundreds of MB in step with the stutters, and the chip stands IDLE inside them.
  the heat reading     the fanless Mac holds its chip back while warm. Then wired memory stays LEVEL through the
                       stutters and the chip is BUSY inside them.
What is printed:
  the head             the Mac (macOS, memory), its iogpu settings as read, how many readings, what a reading cost
  the flight           its stutters, their middle gap, the heat levels met
  wired memory         its level over the run; how far it moves inside a quiet window of 3.5 s (no stutter within 3 s),
                       and how far in the same span round each stutter (from 1 s before it to 1.5 s after its end);
                       how many stutters move it over the bar (32 MB and more than nine in ten quiet windows do)
  the chip             the driver's own busy share in quiet readings, in the 3 s before a stutter and inside it; the
                       driver's memory in use the same way
  compressor and swap  pages compressed, swapped and paged out in the stutters' seconds against the whole flight (a
                       third reading, said under READS AS where they gather there: the Mac running short of memory)
  the beat             the span between 2 and 10 s at which wired memory best repeats itself, beside the stutters' gap
  the largest falls    of wired memory within a second, each with the stutter that began after it, if one did
  the first stutters   one line each
  READS AS             which reading the numbers fit. A help for the one who judges; a flight with under three
                       stutters says nothing (it needs a warm Mac), and so do readings that miss half the stutters.
Nothing is written; it only reads. The log's clock is UTC, as the watcher's; a log on another clock is shifted by whole
half hours and that is said.
"""
import calendar
import re
import statistics as st
import sys

STAMP = re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]\[\s*(\d+)\]')
HEAT = re.compile(r'Speed: the machine: heat (\w+) \((\d) of 4\)')
LONG = re.compile(r'Speed: a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+), graphics chip ([\d.]+) ms\)')
ENDED = re.compile(r'Land battle: ended at')
QUIET = 3.5          # (s: a quiet window's length, and about a stutter's own span with its edges)
CLEAR = 3.0          # (s: a quiet window keeps this far from every stutter)
FROM = 45.0          # (s into the run: quiet windows are taken from here on, past the load and the opening)
BAR_MB = 32.0
BUSY = ('Device Utilization %', 'Renderer Utilization %', 'Tiler Utilization %')
IN_USE = ('In use system memory', 'Alloc system memory')
COUNTS = ('compressions', 'decompressions', 'swapouts', 'swapins', 'pageouts')


def read_log(path, bar):
    t0, longs, heats, ended = None, [], set(), None
    for line in open(path, errors='replace'):
        m = STAMP.match(line)
        if not m:
            continue
        t = calendar.timegm(tuple(int(m[k]) for k in range(1, 7))) + int(m[7]) / 1e3
        if t0 is None:
            t0 = t
        g = LONG.search(line)
        if g:
            longs.append((t, float(g[1]), float(g[2]), float(g[4])))
            continue
        h = HEAT.search(line)
        if h:
            heats.add(int(h[2]))
            continue
        if ended is None and ENDED.search(line):
            ended = t
    storms, cur = [], []
    for e in longs:
        ok = e[3] >= bar and e[2] < 25
        if ok and cur and e[0] - cur[-1][0] <= 0.5:
            cur.append(e)
        else:
            if len(cur) >= 3:
                storms.append(cur)
            cur = [e] if ok else []
    if len(cur) >= 3:
        storms.append(cur)
    # (a long frame's line is written as the frame ends: a stutter begins that frame's length before its first line)
    return t0, [(s[0][0] - s[0][1] / 1e3, s[-1][0], max(e[3] for e in s)) for s in storms], heats, ended


def read_watch(path):
    head, vm, gpu = {}, [], []
    for line in open(path, errors='replace'):
        line = line.rstrip('\n')
        if line.startswith('#'):
            body = line[1:].strip()
            m = re.match(r'page (\d+) bytes', body)
            if m:
                head['page'] = int(m[1])
            m = re.match(r'begun ([\d.]+)', body)
            if m:
                head['begun'] = float(m[1])
            for key in ('macOS', 'memory bytes', 'sysctl iogpu', 'gpu command', 'vm_stat'):
                if body.startswith(key + ':'):
                    head[key] = body[len(key) + 1:].strip()
            continue
        parts = line.split('\t')
        if len(parts) != 4:
            continue
        try:
            t, took = float(parts[0]), float(parts[2])
            row = {}
            for pair in parts[3].split(';'):
                k, _, v = pair.partition('=')
                if v.lstrip('-').isdigit():
                    row[k] = int(v)
        except ValueError:
            continue
        (vm if parts[1] == 'vm' else gpu).append((t, took, row))
    return head, vm, gpu


def between(rows, a, b):
    """The rows read from a to b (rows in time's order)."""
    lo, hi = 0, len(rows)
    while lo < hi:
        mid = (lo + hi) // 2
        if rows[mid][0] < a:
            lo = mid + 1
        else:
            hi = mid
    out = []
    while lo < len(rows) and rows[lo][0] <= b:
        out.append(rows[lo])
        lo += 1
    return out


def mb(n):
    return f"{n:,.0f} MB"


def beat(series, step=0.1):
    """The span between 2 and 10 s at which a series best repeats itself (its own slow drift taken off), and how well:
    the shortest span that is a peak of its own and within a quarter of the best (twice a beat repeats as well as once)."""
    if len(series) < 200:
        return None
    t, grid, k = series[0][0], [], 0
    while t <= series[-1][0]:
        while k + 1 < len(series) and series[k + 1][0] < t:
            k += 1
        a, b = series[k], series[min(k + 1, len(series) - 1)]
        grid.append(a[1] if b[0] <= a[0] else a[1] + (b[1] - a[1]) * min(1.0, max(0.0, (t - a[0]) / (b[0] - a[0]))))
        t += step
    half = int(5.0 / step)
    flat = [v - st.median(grid[max(0, i - half):i + half + 1]) for i, v in enumerate(grid)]
    mean = sum(flat) / len(flat)
    flat = [v - mean for v in flat]
    power = sum(v * v for v in flat)
    if power <= 0:
        return None
    first = int(2.0 / step)
    like = [sum(flat[i] * flat[i + lag] for i in range(len(flat) - lag)) / power for lag in range(first - 1, int(10.0 / step) + 2)]
    best = max(range(1, len(like) - 1), key=lambda j: like[j])
    for j in range(1, len(like) - 1):
        if like[j] >= 0.75 * like[best] and like[j] >= like[j - 1] and like[j] >= like[j + 1]:
            best = j
            break
    return ((first - 1 + best) * step, like[best])


def main():
    args = sys.argv[1:]
    bar = 30.0
    if '-b' in args:
        k = args.index('-b')
        bar = float(args[k + 1])
        del args[k:k + 2]
    if len(args) != 2:
        sys.exit(__doc__)
    t0, storms, heats, ended = read_log(args[0], bar)
    head, vm, gpu = read_watch(args[1])
    name = args[0].split('/')[-1]
    if t0 is None:
        print(f"{name}: no stamped line in the log: nothing read")
        return 0
    page = head.get('page', 16384)
    total = int(head['memory bytes']) / 2 ** 30 if head.get('memory bytes', '').isdigit() else None
    print(f"{name}: the Mac: macOS {head.get('macOS', '?')}, " + (f"{total:.0f} GB of memory" if total else "memory not read")
          + f"; its graphics memory settings as read: {head.get('sysctl iogpu', 'not read')[:300]}")
    if not vm:
        print(f"  NO READINGS in {args[1].split('/')[-1]} ({head.get('vm_stat', 'the watcher wrote no row')}): nothing can be read. Was the watcher run on the Mac, beside the flight?")
        return 0
    shift = 0.0
    if 'begun' in head and not -60 <= t0 - head['begun'] <= 1200:
        shift = round((t0 - head['begun'] - 30) / 1800.0) * 1800.0
        if abs(shift) > 14 * 3600 or not -60 <= t0 - shift - head['begun'] <= 300:
            print(f"  THE READINGS ARE FROM ANOTHER TIME (the log begins {(t0 - head['begun']) / 3600:+.1f} h from the watcher's start): another flight's file? Nothing read")
            return 0
        t0 -= shift
        storms = [(a - shift, b - shift, w) for a, b, w in storms]
        ended = ended - shift if ended else None
        print(f"  THE LOG'S CLOCK STANDS {shift / 3600:+.1f} h FROM THE WATCHER'S: shifted by that")
    if vm[-1][0] < t0 or vm[0][0] > t0 + 600:
        print(f"  THE READINGS ({vm[0][0] - t0:+.0f} to {vm[-1][0] - t0:+.0f} s of the run) DO NOT COVER THE FLIGHT: another flight's file?")
        return 0
    span = vm[-1][0] - vm[0][0]
    print(f"  {len(vm)} memory readings over {span:.0f} s (one every {span / max(len(vm) - 1, 1):.2f} s, {st.mean(r[1] for r in vm):.0f} ms each) and {len(gpu)} of the "
          f"graphics driver" + (f" ({st.mean(r[1] for r in gpu):.0f} ms each)" if gpu else f": {head.get('gpu command', 'none')}"))
    wired = [(t, row['wired'] * page / 2 ** 20) for t, _, row in vm if 'wired' in row]
    if not wired:
        print("  no 'wired' count in the readings: nothing can be read")
        return 0
    inside = [w for w in wired if w[0] >= t0]
    levels = [v for _, v in inside] or [v for _, v in wired]
    gaps = [b[0] - a[0] for a, b in zip(storms, storms[1:]) if 3.5 <= b[0] - a[0] <= 5.5]
    print(f"  the flight: {len(storms)} stutters (chip {bar:.0f} ms and over)"
          + (f", {len(gaps)} of them 3.5 to 5.5 s after the one before (middle gap {st.median(gaps):.2f} s)" if gaps else "")
          + f"; heat levels met: {''.join(str(h) for h in sorted(heats)) or '?'}"
          + ("" if ended else "; NO 'Land battle: ended' LINE: the run was cut short"))
    print(f"  wired memory: {mb(st.median(levels))} at the middle of the run (lowest {mb(min(levels))}, highest {mb(max(levels))})")

    def move(a, b):
        got = [v for _, v in between(wired, a, b)]
        return max(got) - min(got) if len(got) >= 3 else None

    end = min(ended or wired[-1][0], wired[-1][0])
    quiet, t = [], t0 + FROM
    while t + QUIET <= end:
        if all(t + QUIET < a - CLEAR or t > b + CLEAR for a, b, _ in storms):
            m = move(t, t + QUIET)
            if m is not None:
                quiet.append(m)
        t += 1.0
    moves = [(s, move(s[0] - 1.0, s[1] + 1.5)) for s in storms]
    moves = [(s, m) for s, m in moves if m is not None]
    limit = BAR_MB
    if quiet:
        nine = sorted(quiet)[min(len(quiet) - 1, int(0.9 * len(quiet)))]
        limit = max(BAR_MB, nine)
        print(f"  in {len(quiet)} quiet windows of {QUIET:.1f} s it moves {mb(st.median(quiet))} at the middle (nine in ten under {mb(nine)}; the most {mb(max(quiet))})")
    else:
        print(f"  no quiet window of {QUIET:.1f} s in the run from {FROM:.0f} s on: the bar is {mb(BAR_MB)} alone")
    over = sum(1 for _, m in moves if m >= limit)
    quiet_over = sum(1 for m in quiet if m >= limit)
    if moves:
        print(f"  round the stutters it moves {mb(st.median(m for _, m in moves))} at the middle (the most {mb(max(m for _, m in moves))}): "
              f"{over} of {len(moves)} stutters at the bar of {mb(limit)} or over it (quiet windows: {quiet_over} of {len(quiet)})")

    def busy_of(rows, key):
        got = [row[key] for _, _, row in rows if key in row]
        return st.mean(got) if got else None

    key = next((k for k in BUSY if any(k in row for _, _, row in gpu)), None)
    busy_in = busy_out = None
    if key:
        ins, pre, out = [], [], []
        for r in gpu:
            if r[0] < t0 + FROM or key not in r[2]:
                continue
            if any(a <= r[0] <= b + 0.2 for a, b, _ in storms):
                ins.append(r)
            elif any(a - 3.0 <= r[0] < a for a, b, _ in storms):
                pre.append(r)
            elif all(r[0] < a - CLEAR or r[0] > b + CLEAR for a, b, _ in storms):
                out.append(r)
        busy_in, busy_pre, busy_out = busy_of(ins, key), busy_of(pre, key), busy_of(out, key)
        say = lambda v, n: f"{v:.0f}% ({n} readings)" if v is not None else "no reading"
        print(f"  the chip's busy share by its driver (\"{key}\"): {say(busy_out, len(out))} in quiet readings, {say(busy_pre, len(pre))} in the 3 s before a stutter, "
              f"{say(busy_in, len(ins))} inside one")
    else:
        print("  the graphics driver gave no busy share: only the memory can be read")
    for key2 in IN_USE:
        series = [(t, row[key2] / 2 ** 20) for t, _, row in gpu if key2 in row]
        if len(series) < 10:
            continue
        rows = [(t, 0.0, {'v': v}) for t, v in series]

        def move2(a, b):
            got = [r[2]['v'] for r in between(rows, a, b)]
            return max(got) - min(got) if len(got) >= 2 else None
        q, t = [], t0 + FROM
        while t + QUIET <= end:
            if all(t + QUIET < a - CLEAR or t > b + CLEAR for a, b, _ in storms):
                m = move2(t, t + QUIET)
                if m is not None:
                    q.append(m)
            t += 1.0
        s2 = [m for m in (move2(a - 1.0, b + 1.5) for a, b, _ in storms) if m is not None]
        vals = [v for _, v in series]
        print(f"  the driver's \"{key2}\": {mb(st.median(vals))} at the middle ({mb(min(vals))} to {mb(max(vals))}); it moves "
              + (f"{mb(st.median(q))} in a quiet window" if q else "(no quiet window)") + (f" and {mb(st.median(s2))} round a stutter" if s2 else ""))
    pressed = ""
    if len(vm) >= 2 and all(k in vm[0][2] and k in vm[-1][2] for k in COUNTS):
        whole = {k: vm[-1][2][k] - vm[0][2][k] for k in COUNTS}
        near = {k: 0 for k in COUNTS}
        spans = []  # (the stutters' seconds with their edges, those that touch joined)
        for a, b, _ in storms:
            if spans and a - 1.0 <= spans[-1][1]:
                spans[-1][1] = max(spans[-1][1], b + 1.5)
            else:
                spans.append([a - 1.0, b + 1.5])
        for a, b in spans:
            got = between(vm, a, b)
            if len(got) >= 2:
                for k in COUNTS:
                    near[k] += got[-1][2].get(k, 0) - got[0][2].get(k, 0)
        secs = sum(b - a for a, b in spans)
        print("  compressor and swap, pages in the stutters' " + f"{secs:.0f} s against the whole {span:.0f} s: "
              + ', '.join(f"{k} {near[k]:,} of {whole[k]:,}" for k in COUNTS))
        heavy = [k for k in COUNTS if whole[k] >= 500 and secs > 0 and near[k] / whole[k] >= min(0.9, 3.0 * secs / max(span, 1.0))]
        if heavy:
            pressed = (f" The Mac's {' and '.join(heavy)} fall in the stutters' seconds ({', '.join(f'{near[k]:,} of {whole[k]:,}' for k in heavy)} pages in "
                       f"{100.0 * secs / max(span, 1.0):.0f}% of the time): memory running short is a third reading.")
    got = beat(inside)
    if got and got[1] >= 0.2:
        print(f"  wired memory's own beat: it best repeats itself after {got[0]:.1f} s (likeness {got[1]:.2f} of 1)"
              + (f"; the stutters' middle gap is {st.median(gaps):.2f} s" if gaps else ""))
    elif got:
        print(f"  wired memory has no beat of its own between 2 and 10 s (best likeness {got[1]:.2f} of 1 at {got[0]:.1f} s)")
    falls = []
    for i, (t, v) in enumerate(inside):
        j = i + 1
        low = None
        while j < len(inside) and inside[j][0] - t <= 1.0:
            if low is None or inside[j][1] < low[1]:
                low = inside[j]
            j += 1
        if low and v - low[1] >= limit:
            falls.append((v - low[1], t, low[0]))
    picked = []
    for f in sorted(falls, reverse=True):
        if all(abs(f[1] - p[1]) > 2.0 for p in picked):
            picked.append(f)
        if len(picked) == 6:
            break
    if picked:
        print(f"  the largest falls of wired memory within a second ({len(falls)} readings begin a fall of {mb(limit)} or more):")
        for size, t, tl in sorted(picked, key=lambda f: f[1]):
            nxt = min((a - t for a, b, _ in storms if -1.0 <= a - t <= 4.0), default=None, key=abs)
            print(f"    {t - t0:6.1f} s into the run: {mb(size)} down in {tl - t:.1f} s; "
                  + (f"a stutter began {nxt:+.1f} s from it" if nxt is not None else "no stutter from 1 s before it to 4 s after"))
    else:
        print(f"  no fall of wired memory of {mb(limit)} or more within a second in the whole flight")
    for s, m in moves[:10]:
        a, b, worst = s
        pre = [v for _, v in between(wired, a - 3.0, a - 1.0)]
        mid = between(wired, a - 1.0, b + 1.5)
        post = [v for _, v in between(wired, b + 1.5, b + 3.5)]
        if not pre or not mid:
            continue
        low = min(mid, key=lambda r: r[1])
        chip = busy_of(between(gpu, a, b + 0.2), key) if key else None
        print(f"    stutter at {a - t0:6.1f} s ({b - a:.1f} s long, chip to {worst:.0f} ms): wired {mb(st.median(pre))} before, lowest {mb(low[1])} "
              f"{low[0] - a:+.1f} s from its start, highest {mb(max(v for _, v in mid))}" + (f", {mb(st.median(post))} after" if post else "")
              + (f"; the chip {chip:.0f}% busy inside" if chip is not None else ""))
    if len(storms) >= 3 and len(moves) < max(3, (len(storms) + 1) // 2):
        print(f"  READS AS: nothing. The readings cover only {len(moves)} of the flight's {len(storms)} stutters (they run from {wired[0][0] - t0:+.0f} to {wired[-1][0] - t0:+.0f} s "
              "of the run): was the watcher stopped early?")
        return 0
    if len(storms) < 3:
        print(f"  READS AS: nothing. Only {len(storms)} stutters in this flight (heat levels met: {''.join(str(h) for h in sorted(heats)) or '?'}): "
              "Normandy stutters on a warm Mac only, so fly it again straight after other battles")
        return 0
    share = over / max(len(moves), 1)
    quiet_share = quiet_over / max(len(quiet), 1)
    chip_says = ""
    if busy_in is not None and busy_out is not None:
        if busy_in <= busy_out - 20:
            chip_says = f" The chip stands idler inside them ({busy_in:.0f}% against {busy_out:.0f}%): it waits, it is not held back."
        elif busy_in >= 85 or busy_in >= busy_out - 5:
            chip_says = f" The chip is as busy inside them as outside ({busy_in:.0f}% against {busy_out:.0f}%): held back, or more to draw."
        else:
            chip_says = f" The chip is a little idler inside them ({busy_in:.0f}% against {busy_out:.0f}%)."
    if share >= 0.6 and quiet_share <= 0.2:
        print(f"  READS AS: THE MEMORY READING. Wired memory moves with the stutters ({over} of {len(moves)}; quiet windows {quiet_over} of {len(quiet)})." + chip_says + pressed)
    elif share <= 0.2:
        print(f"  READS AS: NOT THE MEMORY, by this measure. Wired memory stays level through the stutters ({over} of {len(moves)} at the bar)." + chip_says + pressed)
    else:
        print(f"  READS AS: MIXED. Wired memory moves in {over} of {len(moves)} stutters and in {quiet_over} of {len(quiet)} quiet windows." + chip_says + pressed)
    return 0


if __name__ == '__main__':
    sys.exit(main())
