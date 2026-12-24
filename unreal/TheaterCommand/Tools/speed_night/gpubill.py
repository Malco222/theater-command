#!/usr/bin/env python3
"""gpubill.py: reads one of Unreal's CSV profiles (night-speed.sh's vin-gpu.csv and tula-gpu.csv) into a bill.

Unreal writes a first header row with the columns it knew at the start, then a row a frame (the first cell the frame's
events, then its numbers), then the full header row at the END (columns found later stand at the right, so an early row
is only shorter), then one line of [key],value pairs. Read here by the last header.

  gpubill.py file.csv            the whole capture
  gpubill.py file.csv 3000       from frame 3000 on
  gpubill.py file.csv 3000 5000  frames 3000 to 4999
  gpubill.py file.csv -t 12      the 12 largest of every group (8 if not said)

Printed: the frame's own times (frame, game, draw, RHI, chip: middle, mean, the slowest tenth), then every group of
columns (GPU/..., Exclusive/RenderThread/..., ...) with its largest columns by mean and each one's share of the
group's sum, and the same means for the capture's three thirds, to see what the fight adds.
"""
import csv
import sys
from collections import defaultdict

csv.field_size_limit(1 << 30)  # (one frame's events can run past the reader's 131,072 letters, as on the Mac 24 Dec)


def read(path):
    with open(path, newline="", errors="replace") as f:
        rows = list(csv.reader(f))
    last = max((i for i, r in enumerate(rows) if r and r[0] == "EVENTS"), default=-1)
    if last < 0:
        sys.exit(f"{path}: no header row (no line that begins EVENTS)")
    names = rows[last][1:]
    meta = {}
    for r in rows[last + 1:]:
        for k, v in zip(r[0::2], r[1::2]):
            if k.startswith("[") and k.endswith("]"):
                meta[k[1:-1]] = v
    first = 1 if rows and rows[0] and rows[0][0] == "EVENTS" and last != 0 else 0
    frames = []
    for r in rows[first:last]:
        if not r or r[0] == "EVENTS":
            continue
        vals = []
        for c in r[1:]:
            try:
                vals.append(float(c))
            except ValueError:
                vals.append(float("nan"))
        frames.append((r[0], vals))
    return names, frames, meta


def col(frames, i):
    out = []
    for _, v in frames:
        if i < len(v) and v[i] == v[i]:
            out.append(v[i])
    return out


def mid(xs, q=0.5):
    if not xs:
        return float("nan")
    s = sorted(xs)
    return s[min(len(s) - 1, int(q * len(s)))]


def mean(xs):
    return sum(xs) / len(xs) if xs else float("nan")


def main():
    args = sys.argv[1:]
    top = 8
    if "-t" in args:
        k = args.index("-t")
        top = int(args[k + 1])
        del args[k:k + 2]
    if not args:
        sys.exit(__doc__)
    names, frames, meta = read(args[0])
    lo = int(args[1]) if len(args) > 1 else 0
    hi = int(args[2]) if len(args) > 2 else len(frames)
    whole = len(frames)
    frames = frames[lo:hi]
    print(f"{args[0]}: {whole} frames, {len(names)} columns; read here: frames {lo} to {lo + len(frames) - 1}")
    for k in ("Platform", "DeviceProfile", "BuildVersion", "Config"):
        if k in meta:
            print(f"  {k}: {meta[k]}")
    events = [(lo + n, e) for n, (e, _) in enumerate(frames) if e]
    if events:
        print(f"  {len(events)} frames carry events; the first: frame {events[0][0]} {events[0][1][:90]}")
    thirds = [frames[n * len(frames) // 3:(n + 1) * len(frames) // 3] for n in range(3)]

    print("\nThe frame's own times, ms (middle, mean, the slowest tenth; then the mean of each third):")
    plain = [(i, n) for i, n in enumerate(names) if "/" not in n]
    for i, n in plain:
        xs = col(frames, i)
        if not xs or max(xs) == 0:
            continue
        if not (n.endswith("Time") or n.endswith("Ms") or n in ("FrameTime",)):
            continue
        t = "  ".join(f"{mean(col(p, i)):7.2f}" for p in thirds)
        print(f"  {n:<34}{mid(xs):8.2f}{mean(xs):8.2f}{mid(xs, 0.9):8.2f}    {t}")

    groups = defaultdict(list)
    for i, n in enumerate(names):
        if "/" in n:
            groups[n.rsplit("/", 1)[0]].append((i, n.rsplit("/", 1)[1]))
    for g in sorted(groups, key=lambda g: (not g.startswith("GPU"), g)):
        cols = []
        for i, short in groups[g]:
            xs = col(frames, i)
            if xs and mean(xs) != 0:
                cols.append((mean(xs), mid(xs), short, i))
        if not cols:
            continue
        cols.sort(reverse=True)
        # (a column named Total, or the group's largest when it is plainly the sum of the rest, is the whole: shares are of it)
        total = next((c for c in cols if c[2].lower() in ("total", "[total]", "total_gpu", "gpu")), None)
        rest = [c for c in cols if c is not total]
        whole_ms = total[0] if total else sum(c[0] for c in rest)
        print(f"\n{g}/  ({len(cols)} columns with something in them; "
              f"{'its Total' if total else 'their sum'} {whole_ms:.2f} a frame)   mean  middle  share    thirds")
        for m, md, short, i in rest[:top]:
            t = "  ".join(f"{mean(col(p, i)):7.2f}" for p in thirds)
            share = 100.0 * m / whole_ms if whole_ms else 0.0
            print(f"  {short:<40}{m:8.2f}{md:8.2f}{share:6.0f}%    {t}")
        if len(rest) > top:
            print(f"  (and {len(rest) - top} smaller, together {sum(c[0] for c in rest[top:]):.2f})")


if __name__ == "__main__":
    main()
