#!/usr/bin/env python3
"""farholes.py <log>: what the far shell holes' bare level saves a land battle late in a fight, view by view.

The thread "Improve graphics while cutting waste" (25 December 2026) gave a settled piece of a land battle's shell
holes a second level of detail behind tc.Speed.FarHolesBare, 0 as it comes: the same piece without the loose soil
that does not stand out from what it lies on (clods, spray, lumps: 57 % of a hole's triangles), drawn from where the
piece's nearest point is 250 m off at the 50 degree lens. A shell's hole has no far level and no end distance, and
the holes of a battle pile up (Prokhorovka's recording ends with 1,099 holes of 1.1 million triangles), so its price
grows with the fight: a pair in the first minute shows nothing.

So the switch has three values, and the launch is read LATE. night-speed.sh's farholes() begins ONE launch with 2
(every piece baked with its far level, held at its whole one), holds placed eyes at the general's height from battle
second 200 on and turns the switch to 1 (the far level drawn) and back, the launch's own picture between every two:
the same meshes made, the same holes lying, only the level drawn differs. This reader sets each bare window against
the launch's own picture just before and after it, in each eye by itself, so the heat and the growing fight fall on
both alike: what the bare level saves of the chip's time, and what it does to the game thread and the draw thread,
where it must add nothing (one mesh and one draw a piece, as before). The error is plainmen.py's, whose sums these
are: how far all the pairs of the launch swing round their own eye's mean, and how far a pair goes with the next one,
since two neighbours share the window between them. A GAIN where the saving is over twice its error, NO GAIN TO BE
SEEN where it is not, DEARER where the chip is slower with it for sure. The last line takes the eyes together, each
by the weight of its pairs.

It also says what the game says: how many pieces of the holes were baked with a far level, how many triangles they
hold whole and at the far level, how many holes lay under each eye, and how many baked pieces each turn set free.
Which of those pieces stood in the picture and past the 250 m no log can say: the eyes were placed for that by the
battles fought in the cloud. And the slowest frame's baking of a piece of torn ground, which is a little longer with
1 or 2 than with 0 (a piece's bake makes one more level): held against the same figure of a launch of the same
battle without the switch, it is that cost.

NO READING where the game has no such line (a game without the switch, or a launch that began with 0), where no
piece was baked with a far level, where no turn set a baked piece free, or where the launch turned nothing.

Run with python3 -I. Standard library only; the placed eyes are read with eyeturns.py and the sums are plainmen.py's,
which both lie beside it.
"""
import importlib.util
import os
import re
import statistics as st
import sys

TURN = "bare"
SWITCH = "tc.Speed.FarHolesBare"
HIGH = 30.0   # (m over the ground: from there up an eye is counted as the general's view)
UP = re.compile(r", ([\d.]+) m up")
BARE = re.compile(r"Land battle: far holes bare \(tc\.Speed\.FarHolesBare (\d)\): (\d+) pieces of the holes baked with a far level since the last line, "
                  r"(\d+) triangles whole and (\d+) at the far level; (\d+) holes lie in all")
TURNED = re.compile(r"Land battle: far holes bare \(tc\.Speed\.FarHolesBare\) turned from (\d) to (\d): (\d+) baked pieces of the holes with a far level")
BAKE = re.compile(r"the torn ground \(GS8\) (\d+) sections sent, (\d+) baked static, (\d+) procedural now, the slowest frame's baking ([\d.]+) ms")
BEGAN = re.compile(r"-TheaterSet=[^\s\"]*tc\.Speed\.FarHolesBare=(\d)")
NOVAR = re.compile(r'names no console variable|Whole look timing: no such setting')


def beside(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(os.path.dirname(os.path.abspath(__file__)), name + ".py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def said(path, when, stamp):
    """What the game says of the holes: its 10 s lines and its turns with their time, the bakes, the launch's first value."""
    lines, turns, bakes, began, novar = [], [], [], None, False
    for line in open(path, errors="replace"):
        if began is None and "TheaterSet=" in line:
            m = BEGAN.search(line)
            began = int(m[1]) if m else None
        if SWITCH in line and NOVAR.search(line):
            novar = True
        t = stamp.match(line)
        m = BARE.search(line)
        if m and t:
            lines.append(dict(s=when(t), value=int(m[1]), made=int(m[2]), whole=int(m[3]), far=int(m[4]), holes=int(m[5])))
            continue
        m = TURNED.search(line)
        if m and t:
            turns.append(dict(s=when(t), was=int(m[1]), to=int(m[2]), pieces=int(m[3])))
            continue
        m = BAKE.search(line)
        if m and t:
            bakes.append(dict(s=when(t), baked=int(m[2]), hot=int(m[3]), ms=float(m[4])))
    return dict(lines=lines, turns=turns, bakes=bakes, began=began, novar=novar)


def main():
    logs = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not logs:
        print(__doc__)
        return 2
    turns, sums = beside("eyeturns"), beside("plainmen")
    sums.TURN = TURN   # (plainmen.py's pairs() sets the windows of that name against the launch's own beside them)
    run = turns.read(logs[0])
    name = run["path"].rsplit("/", 1)[-1]
    game = said(logs[0], turns.when, turns.T)
    if not game["lines"] and not game["turns"]:
        why = f"the launch's own words name no console variable {SWITCH}" if game["novar"] else f"a game without {SWITCH}, a launch that began with 0, or no land battle opened"
        print(f'== {name}: NO READING: the game has no line "far holes bare" ({why})')
        return 0
    made, whole, far = (sum(x[key] for x in game["lines"]) for key in ("made", "whole", "far"))
    holes = game["lines"][-1]["holes"] if game["lines"] else 0
    if made <= 0:
        print(f"== {name}: NO READING: NO PIECE OF THE HOLES WAS BAKED WITH A FAR LEVEL in the whole launch ({holes} holes lay at its end): both settings drew the same holes"
              + (", and it BEGAN WITH 0, when nothing is asked of a bake" if game["began"] == 0 else ""))
        return 0
    if not run["eyes"] or f"{TURN}:{SWITCH}=1" not in run["asked"]:
        print(f"== {name}: NO READING: " + ("no placed eye in this log" if not run["eyes"] else f'the launch did not turn the switch (asked: {run["asked"] or "nothing"})'))
        return 0
    freed = [x for x in game["turns"] if x["to"] == 1]
    if not freed:
        print(f"== {name}: NO READING: THE SWITCH NEVER TURNED IN THE GAME (the launch asked for its turns, the game has no line \"turned from 2 to 1\": it is asked "
              "once a frame only while the battle runs): every window drew the same holes, and what would stand below is the launch's own swing")
        return 0
    began = ("began with 2, every piece held at its whole level" if game["began"] == 2
             else f"BEGAN WITH {game['began']}, NOT 2: its own picture is not 'made, held whole', and what is read below is not the far level's price" if game["began"] is not None
             else "its first value is not in the log")
    print(f"== WHAT THE FAR SHELL HOLES' BARE LEVEL SAVES ({SWITCH}), ms a frame (the game: {made} pieces of the holes baked with a far level in the whole launch, "
          f"{whole} triangles whole and {far} at the far level, {1 - far / max(whole, 1):.2f} of them left out far off; {holes} holes lay at its end; the launch {began})")
    found, views, most = [], {}, 0
    for eye in run["eyes"]:
        p = sums.pairs(eye)
        p["eye"] = eye
        found.append(p)
    err = {key: sums.swing(found, key) for key in ("chip", "game", "draw", "rhi", "calls")}
    for p in found:
        eye = p["eye"]
        up = UP.search(eye["where"])
        view = "the general's view" if up and float(up[1]) >= HIGH else "a low view"
        base = [w for w in eye["wins"] if w["name"] == "base"]
        heats = sorted(set(w["heat"] for w in eye["wins"]))
        heat = "?" if not heats or heats == ["?"] else heats[0] + (f" to {heats[-1]}" if len(heats) > 1 else "")
        if not base:
            print(f"   eye {eye['n']:02d}, {view}, from battle second {eye['at']:.0f} ({eye['where']}): no window of the launch's own picture inside it" + ("; CUT SHORT" if eye["cut"] else ""))
            continue
        print(f"   eye {eye['n']:02d}, {view}, from battle second {eye['at']:.0f} ({eye['where']}): {st.mean(w['chip'] for w in base):.1f} ms of the chip, {st.mean(w['fps'] for w in base):.1f} frames a second, "
              f"game thread {st.mean(w['game'] for w in base):.1f} ms, heat {heat}, {len(base)} windows of its own picture" + ("; CUT SHORT" if eye["cut"] else ""))
        end = eye["ended"] if eye["ended"] is not None else float("inf")
        lay = [x["holes"] for x in game["lines"] if eye["began"] <= x["s"] <= end + 0.05]
        free = [x["pieces"] for x in freed if eye["began"] <= x["s"] <= end + 0.05]
        most = max([most] + free)
        print("      the holes under it, by the game's own lines: " + (f"{lay[0]} lying at its first line, {lay[-1]} at its last" if lay else "no 10 s line inside this eye") + "; "
              + (f"{len(free)} turns to the far level, {free[0]} baked pieces set free at the first and {free[-1]} at the last" if free else "NO TURN TO THE FAR LEVEL inside this eye"))
        if eye["at"] < 150.0:
            print(f"      (this eye begins at battle second {eye['at']:.0f}, before 150: the holes' price grows with the fight, and so early it is the lower one)")
        n = len(p["chip"])
        if not n:
            print(f"      NOT TOLD: no window of '{TURN}' between two of the launch's own")
            continue
        if not free:
            print("      NOT TOLD: its windows drew the same holes both ways")
            continue
        e = {key: sums.error(err[key], len(p[key])) for key in err}
        mean = st.mean(p["chip"])
        print(f"      the chip         {mean:+.2f} give or take {e['chip']:.2f}  {sums.word(mean, e['chip'])}  ({n} pairs; a plus is what the far level saves)")
        print(f"      the game thread  {st.mean(p['game']):+.2f} give or take {e['game']:.2f}  {sums.adds(st.mean(p['game']), e['game'])}")
        print(f"      the draw thread  {st.mean(p['draw']):+.2f} give or take {e['draw']:.2f}  {sums.adds(st.mean(p['draw']), e['draw'])}"
              + (f"; RHI thread {st.mean(p['rhi']):+.2f}, {-st.mean(p['calls']):+.0f} draw calls with it (one draw a piece either way: it should be none)" if p["rhi"] else ""))
        seen = views.setdefault(view, dict(eyes=[], chip=[], game=[], draw=[]))
        seen["eyes"].append(f"{eye['n']:02d}")
        for key in ("chip", "game", "draw"):
            seen[key].append((st.mean(p[key]), e[key]))
    if not views:
        print("== NO READING: no eye has a bare window between two of the launch's own with a turn of the game's inside it")
        return 0
    if most <= 0:
        print("== NO READING: NO BAKED PIECE WAS SET FREE by any turn under these eyes (every \"turned from 2 to 1\" counts 0 pieces): both settings drew the same holes, "
              "and what stands above is the launch's own swing")
        return 0
    for view, seen in views.items():
        eyes = "eye " + seen["eyes"][0] if len(seen["eyes"]) == 1 else "eyes " + " and ".join(seen["eyes"]) + " together"
        chip, gamet, draw = sums.joined(seen["chip"]), sums.joined(seen["game"]), sums.joined(seen["draw"])
        if chip is None:
            print(f"== SO, {view} ({eyes}): one pair alone, no error to be had: a hint, no reading")
            continue
        verdict = ("A GAIN THE SPEED THREAD CAN READ" if chip[0] > 2 * chip[1] else "THE CHIP IS SLOWER WITH IT" if -chip[0] > 2 * chip[1]
                   else "NO GAIN TO BE SEEN (under twice its error: the bar for 1 by default is a gain that can be read)")
        cost = [f"{what} {sums.adds(*one).lower()}" for what, one in (("the game thread", gamet), ("the draw thread", draw)) if one]
        print(f"== SO, {view} ({eyes}): the far level saves {chip[0]:+.2f} ms of the chip a frame, give or take {chip[1]:.2f}: {verdict}; " + "; ".join(cost)
              + ". The pictures are the other half of its bar: speed-farholes-ride's stills, and these eyes' own.")
    slow = [x["ms"] for x in game["bakes"] if x["ms"] > 0.0]
    if slow:
        print(f"== the bakes: the slowest frame's baking of a piece of torn ground, a 10 s line: {st.median(slow):.1f} ms at the median, {max(slow):.1f} at the most "
              f"({len(slow)} lines with a bake; {game['bakes'][-1]['baked']} pieces baked and {game['bakes'][-1]['hot']} still changing at the last). With 1 or 2 a piece of the "
              "holes is baked with one more level: hold these against the same figures of a launch of the same battle without the switch.")
    else:
        print("== the bakes: no line of the frame's drawing with a bake of torn ground in this log")
    return 0


if __name__ == "__main__":
    sys.exit(main())
