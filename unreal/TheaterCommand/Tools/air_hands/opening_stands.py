#!/usr/bin/env python3
"""How an air battle's opening ran, from the game's logs: python3 -I Tools/air_hands/opening_stands.py <log> [<log> ...]

One block a log (AIR-SCENE.md item 165):
  - how long the opening was held behind its black frame;
  - when the ground, the take-off's field and the target town were laid, in seconds after the black lifted (below nought: under
    it), and how long each was painted;
  - the frames of the flyover's first 15 s that the picture stood still for, 50 ms and more of the draw thread's time while
    neither the game thread nor the graphics chip was that busy: it waited for something. P: while one of the three was painted
    or an aircraft's paint laid.
"""
import re
import sys

STAMP = re.compile(r"\[[\d.]+-(\d+)\.(\d+)\.(\d+):(\d+)\]")
LONG = re.compile(r"a long frame, (\d+) ms \(game ([\d.]+), draw ([\d.]+), graphics chip ([\d.]+)")
PAINTED = re.compile(r"painted aside in ([\d.]+) s(?: \([^)]*\))?, laid ([\d.]+) s after")
LAID = re.compile(r"([\d.]+) ms on a thread")
KINDS = (("Air battle ground:", "the ground"), ("the take-off's field", "the take-off's field"), ("the target seen close", "the target town"))
FIRST_S = 15.0


def seconds(line):
    at = STAMP.match(line)
    return int(at[1]) * 3600 + int(at[2]) * 60 + int(at[3]) + int(at[4]) / 1000 if at else None


def read(path):
    with open(path, errors="replace") as log:
        lines = [(seconds(line), line) for line in log]
    lines = [(at, line) for at, line in lines if at is not None]
    lifted = next(((at, line) for at, line in lines if "behind its black frame" in line), None)
    print(path)
    if lifted is None:
        print("  no opening held behind a black frame in it")
        return
    zero = lifted[0]
    held = re.search(r"held ([\d.]+) s", lifted[1])
    own = any("threads of their own" in line for _, line in lines)
    print(f"  painted {'on threads of their own' if own else 'in the engine pool'}; the black held {held[1] if held else '?'} s")
    painting = []
    for at, line in lines:
        done = PAINTED.search(line)
        if done:
            what = next((name for key, name in KINDS if key in line), "?")
            painting.append((at - float(done[2]), at - float(done[2]) + float(done[1])))
            print(f"  {what}: laid {at - zero:+.2f} s, painted in {done[1]} s")
        paint = LAID.search(line)
        if paint:
            painting.append((at - float(paint[1]) / 1000, at))
    stands = []
    for at, line in lines:
        frame = LONG.search(line)
        if frame and zero < at < zero + FIRST_S:
            game, draw, chip = float(frame[2]), float(frame[3]), float(frame[4])
            if draw >= 50 and game < 0.6 * draw and chip < 0.55 * draw:
                began = at - draw / 1000
                stands.append((began - zero, draw, any(a <= at and began <= b for a, b in painting)))
    told = ", ".join(f"{draw:.0f} ms at {at:.1f} s{' P' if beside else ''}" for at, draw, beside in stands)
    print(f"  stood still {len(stands)} times in the first {FIRST_S:.0f} s, {sum(draw for _, draw, _ in stands):.0f} ms in all{': ' + told if told else ''}")


for name in sys.argv[1:]:
    read(name)
