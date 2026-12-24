#!/usr/bin/env python3
"""stormbill.py: finds the moments in one of Unreal's CSV profiles when the graphics chip was suddenly several times
busier than just before (a "storm": in the Mac's logs of 23 Dec about a second long, a frame taking 50 to 170 ms),
and says for each what grew: every pass alike (the chip itself ran slower: heat or power, or something outside the
game), or a few passes (the game's own drawing, and which).

  stormbill.py file.csv             storms of 3 frames and more at 2.5 times the calm before them
  stormbill.py file.csv -x 2.0      at 2.0 times
  stormbill.py file.csv -n 2        of 2 frames and more
  stormbill.py file.csv -t 14       the 14 passes that added most (10 if not said)

The chip's time of a frame is the column GPU/Total where there is one, else GPUTime, else the sum of the GPU/ columns.
The calm is the middle value of the 120 frames before the storm that are not themselves in a storm.
Where the capture was taken with -csvCategories=VSM, the shadow system's own counts of a frame (the VSM/ columns: pages
free in its pool, pages let go, pages newly given out, meshes drawn into pages) are printed for the whole run and
beside every storm: they say whether the shadows were drawn again, and why.
Read with gpubill.py's reader (the header row stands at the END of these files).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gpubill import read, mid, mean  # noqa: E402


def pick_total(names):
    low = [n.lower() for n in names]
    for want in ("gpu/total", "gputime"):
        if want in low:
            return [low.index(want)], names[low.index(want)]
    cols = [i for i, n in enumerate(names) if n.startswith("GPU/")]
    return cols, "the sum of the GPU/ columns"


def at(frame, i):
    v = frame[1]
    return v[i] if i < len(v) and v[i] == v[i] else 0.0


def find(frames, total, times, least):
    chip = [sum(at(f, i) for i in total) for f in frames]
    storms, calm_before, run = [], [], None
    recent = []  # (the calm frames lately)
    for n, c in enumerate(chip):
        calm = mid(recent[-120:]) if len(recent) >= 30 else None
        if calm and calm > 0 and c >= times * calm:
            if run and n - run[1] <= 2:
                run[1] = n
            else:
                run = [n, n, calm]
                storms.append(run)
        else:
            recent.append(c)
    return chip, [s for s in storms if s[1] - s[0] + 1 >= least]


def main():
    args = sys.argv[1:]
    times, least, top = 2.5, 3, 10
    for flag, cast in (("-x", float), ("-n", int), ("-t", int)):
        if flag in args:
            k = args.index(flag)
            val = cast(args[k + 1])
            del args[k:k + 2]
            if flag == "-x":
                times = val
            elif flag == "-n":
                least = val
            else:
                top = val
    if not args:
        sys.exit(__doc__)
    names, frames, _ = read(args[0])
    total, what = pick_total(names)
    if not total:
        sys.exit(f"{args[0]}: no column of the chip's time (no GPU/Total, GPUTime or GPU/...)")
    chip, storms = find(frames, total, times, least)
    print(f"{args[0]}: {len(frames)} frames; the chip's time of a frame read from {what}; its middle value {mid(chip):.2f} ms")
    print(f"{len(storms)} storms of {least} frames and more at {times} times the calm before them")
    gpu = [(i, n) for i, n in enumerate(names) if n.startswith("GPU/") and i not in total]
    counts = [(i, n) for i, n in enumerate(names) if n.startswith("VSM/")]
    if counts:
        print("the shadow system's own counts over the whole run:        least     middle       most")
        for i, n in counts:
            xs = [at(f, i) for f in frames if i < len(f[1]) and f[1][i] == f[1][i]]
            if xs and (min(xs) or max(xs)):
                print(f"    {n[4:]:<44}{min(xs):10.0f}{mid(xs):11.0f}{max(xs):11.0f}")
    own = [(i, n) for i, n in enumerate(names) if "/" not in n and (n.endswith("Time") or n.endswith("Ms"))]
    for first, last, calm in storms:
        span = frames[first:last + 1]
        before = [f for n, f in enumerate(frames[max(0, first - 150):first], max(0, first - 150))
                  if sum(at(f, i) for i in total) < times * calm][-120:]
        peak = max(chip[first:last + 1])
        whole = mean(chip[first:last + 1])
        ratio = whole / calm if calm else float("nan")
        events = "; ".join(f[0][:60] for f in frames[max(0, first - 240):last + 1] if f[0])[:200]
        print(f"\nframes {first} to {last} ({last - first + 1}): the chip {whole:.1f} ms a frame, {peak:.1f} at the most, "
              f"against {calm:.1f} before: {ratio:.1f} times")
        if events:
            print(f"  events in the 240 frames before and in it: {events}")
        for i, n in own:
            b, s = mean([at(f, i) for f in before]), mean([at(f, i) for f in span])
            if b > 0.05 or s > 0.05:
                print(f"  {n:<28}{b:8.2f} before {s:8.2f} in it   {s / b if b else float('nan'):5.1f} times")
        rows = []
        for i, n in gpu:
            b, s = mean([at(f, i) for f in before]), mean([at(f, i) for f in span])
            if b > 0.0 or s > 0.0:
                rows.append((s - b, b, s, n))
        rows.sort(reverse=True)
        added = sum(r[0] for r in rows if r[0] > 0)
        print("  what grew, the most added first:              before      in it   times   share of what was added")
        for d, b, s, n in rows[:top]:
            print(f"    {n[4:]:<40}{b:8.2f}{s:11.2f}{(s / b if b else float('nan')):8.1f}{(100.0 * d / added if added else 0.0):8.0f}%")
        if counts:
            print("  the shadow system's own counts:               before      in it   its most  its least")
            for i, n in counts:
                bs, ss = [at(f, i) for f in before], [at(f, i) for f in span]
                if any(bs) or any(ss):
                    print(f"    {n[4:]:<40}{mean(bs):8.0f}{mean(ss):11.0f}{max(ss):11.0f}{min(ss):11.0f}")
        # (the verdict: do the passes that made up four fifths of the calm frame all grow by about the frame's own factor?)
        big = sorted(rows, key=lambda r: -r[1])
        kept, acc, base = [], 0.0, sum(r[1] for r in rows)
        for r in big:
            if base and acc >= 0.8 * base:
                break
            kept.append(r)
            acc += r[1]
        ratios = [r[2] / r[1] for r in kept if r[1] > 0]
        if ratios and ratio == ratio:
            alike = sum(1 for x in ratios if 0.6 * ratio <= x <= 1.6 * ratio)
            heavy = [r for r in rows if added and r[0] >= 0.25 * added]
            if alike >= 0.8 * len(ratios):
                print(f"  => {alike} of the {len(ratios)} largest passes grew by about the frame's own {ratio:.1f} times: "
                      f"the chip ran slower as a whole (heat, power, or something outside the game), not one part of the picture")
            elif heavy:
                print("  => the added time is the game's own drawing: " + ", ".join(f"{r[3][4:]} ({r[0]:.1f} ms more)" for r in heavy))
            else:
                print(f"  => mixed: {alike} of the {len(ratios)} largest passes grew like the frame, and no one pass added a quarter")


if __name__ == "__main__":
    main()
