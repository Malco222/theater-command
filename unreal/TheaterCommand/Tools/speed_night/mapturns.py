#!/usr/bin/env python3
"""mapturns.py <log> [<log> ...]: what the campaign map's country-wide models cost the graphics chip under one view held still.

Rivers, borders, railways, works, buildings and their copies over the seam are one model each for the whole chart, so
the engine sends each of them whole wherever the eye is. night-speed.sh's mapmesh() holds one view (the photographer's
-TheaterTime) and lets four settings take turns, 2 s settled and 4 s timed each, eight rounds:
  base      the map as it is played                    hidden     the same with the five kinds hidden (tc.Speed.ProbeHide)
  big       the map drawn at its window's full size    bighidden  the same with the five kinds hidden
The second pair is there because the map holds 60 frames a second with the chip hardly over 14 ms: a chip with time to
spare may run slower, so that a saving hides in its own time. At the full size it has none to spare, and points and
triangles are as many as before: a saving that both pairs name is one.
In a game with tc.Speed.MapRuns (only the stretches in the picture are sent) the launch is begun with 2, all sent whole,
and two settings more turn it to 1: runs beside base, bigruns beside big. What it saves on the chip it pays in part on the
drawing thread, which asks the boxes, so both threads' times are told.
This reader sets each round's hidden window against the window with everything beside it and says what the five cost,
with the error of the mean of its pairs. Over open sea with none of the five in the picture, all of it is waste.

Run with python3 -I. Standard library only.
"""
import re, sys, statistics as st
W = re.compile(r"Timing: round (\d+), (.+?): ([\d.]+) frames a second \(game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms\), (\d+) of (\d+) frames over 33 ms")
HID = re.compile(r'Speed probe: tc\.Speed\.ProbeHide "([^"]+)" hid (\d+) parts')
KIND = re.compile(r"\.(Rivers|Borders|Railways|Works|Buildings|OverSeam) (\d+) \((\d+) sections?, (\d+)k triangles")
HEAT = re.compile(r"Speed: the machine: heat (\w+)")
SENT = re.compile(r"Campaign map: only what is in the picture \(tc\.Speed\.MapRuns 1\): ([\d.]+) in a hundred .*? in ([\d.]+) draws a model, for ([\d.]+) ms a model")
VIEW = re.compile(r'-TheaterLook=([^"]+?)(?="| -|$)')
ENOUGH = 0.5  # (ms of the chip: under it the graphics thread leaves the models as they are, its own word of 26 December)


def mean(values):
    return sum(values) / len(values)


def off(values):
    return st.stdev(values) / len(values) ** 0.5 if len(values) > 1 else 0.0


def read(path):
    rounds, hid, kinds, heat, sent, view = {}, 0, {}, [], [], "?"
    for line in open(path, encoding="utf-8", errors="replace"):
        if m := W.search(line):
            rounds.setdefault(int(m[1]), {})[m[2]] = dict(fps=float(m[3]), game=float(m[4]), draw=float(m[5]), chip=float(m[6]))
        elif m := HID.search(line):
            hid = max(hid, int(m[2]))
        elif "Speed census, on screen by kind:" in line:
            for name, parts, _, many in KIND.findall(line):
                kinds[name] = max(kinds.get(name, (0, 0)), (int(many), int(parts)))
        elif m := SENT.search(line):
            sent.append((float(m[1]), float(m[2]), float(m[3])))
        elif m := HEAT.search(line):
            heat.append(m[1])
        elif "ommand line" in line.lower() and (m := VIEW.search(line)):
            view = m[1]
    return rounds, hid, kinds, heat, sent, view


def main(paths):
    for path in paths:
        rounds, hid, kinds, heat, sent, view = read(path)
        print(f"== {path.split('/')[-1]}: the view {view}, {len(rounds)} rounds; heat {heat[0] + ' to ' + heat[-1] if heat else 'not told'}")
        if kinds:
            print(f"   counted as drawn in this view: {', '.join(f'{k} {n}k triangles' for k, (n, _) in sorted(kinds.items(), key=lambda e: -e[1][0]))}: {sum(n for n, _ in kinds.values())}k in all")
        else:
            print("   the log's census names none of the five kinds as drawn in this view")
        told = []
        for with_it, without, said in (("base", "hidden", "as it is played"), ("big", "bighidden", "at the window's full size, the chip never idle")):
            pairs = [(r[with_it], r[without]) for _, r in sorted(rounds.items()) if with_it in r and without in r]
            if len(pairs) < 3 or not hid:
                continue
            gain = {k: [a[k] - b[k] for a, b in pairs] for k in ("chip", "draw", "game")}
            print(f"   {said}: {mean([a['fps'] for a, _ in pairs]):.1f} frames a second, chip {mean([a['chip'] for a, _ in pairs]):.2f} ms; without the five {mean([b['fps'] for _, b in pairs]):.1f} and {mean([b['chip'] for _, b in pairs]):.2f} ms")
            print(f"      THE FIVE COST {mean(gain['chip']):+.2f} ms of the chip a frame, give or take {off(gain['chip']):.2f} ({len(pairs)} pairs); draw thread {mean(gain['draw']):+.2f}, game thread {mean(gain['game']):+.2f}")
            told.append((mean(gain["chip"]), off(gain["chip"])))
        if not hid:
            print("   NO READING: the probe hid no part of the five kinds")
        elif len(told) < 2:
            print("   NO READING: under three whole rounds of one of the pairs")
        else:
            least = min(g - 2 * e for g, e in told)
            most = max(g + 2 * e for g, e in told)
            print(f"   SO {'BOTH PAIRS NAME MORE THAN' if least > ENOUGH else 'BOTH PAIRS NAME LESS THAN' if most < ENOUGH else 'NOT TO BE TOLD FROM'} {ENOUGH} ms, the bar of the graphics thread")
        switch(rounds, sent)


def switch(rounds, sent):
    """What tc.Speed.MapRuns gave, where the launch turned it."""
    if not any("runs" in r for r in rounds.values()):
        return
    if not sent:
        print("   NO WORD OF tc.Speed.MapRuns IN THE LOG: it came too late or the engine did not ask it; the lines below price nothing")
    else:
        print(f"   tc.Speed.MapRuns 1 sent {mean([s[0] for s in sent]):.1f} in a hundred of the models' triangles, in {mean([s[1] for s in sent]):.0f} draws a model, for {mean([s[2] for s in sent]):.3f} ms a model on the drawing thread ({len(sent)} times told)")
    for whole, part, said in (("base", "runs", "as it is played"), ("big", "bigruns", "at the window's full size")):
        pairs = [(r[whole], r[part]) for _, r in sorted(rounds.items()) if whole in r and part in r]
        if len(pairs) >= 3:
            gain = {k: [a[k] - b[k] for a, b in pairs] for k in ("chip", "draw")}
            print(f"   {said} THE SWITCH GIVES {mean(gain['chip']):+.2f} ms of the chip, give or take {off(gain['chip']):.2f}, and {mean(gain['draw']):+.2f} of the draw thread, give or take {off(gain['draw']):.2f} ({len(pairs)} pairs; plus = quicker with it)")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main(sys.argv[1:])
