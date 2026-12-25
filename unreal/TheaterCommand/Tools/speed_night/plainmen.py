#!/usr/bin/env python3
"""plainmen.py <log>: what the far dressed men's plainer body saves a land battle, view by view.

The thread "Improve graphics while cutting waste" (25 December 2026) gave a land battle's far dressed men a plainer
body behind tc.Speed.PlainMen, 0 as it comes: made as each set of men is first dressed (0.63 of the points, 0.83 of
the triangles of the farthest size) and worn by men under 26 of the window's lines tall, the same picture. Its guess
is 0.2 to 0.35 ms of the graphics chip a frame from the general's height, of the 1.32 ms that all the men cost at
Vinnitsa on 24 December. Two flights, with and without, cannot tell so little: under some 2 ms two launches differ
by the fanless Mac's heat alone.

So the switch has three values. night-speed.sh's plainmen() begins ONE launch with 2 (the body made, worn by no
one), holds placed eyes at the general's height and turns the switch to 1 (worn) and back, the launch's own picture
between every two: the same meshes made, the same men placed, only the body drawn differs. This reader sets each
worn window against the launch's own picture just before and after it, in each eye by itself, so the heat and the
fight fall on both alike: what the plainer body saves of the chip's time, and what it does to the game thread and
the draw thread, where it must add nothing (the men cost the game thread 1.9 + 1.0 ms there; one look into the
parts for a man, as before). The error comes from how far all the pairs of the launch swing round their own eye's
mean, and from how far a pair goes with the next one, since two neighbours share the window between them (with
one setting in turns the plain error of the mean is a sixth too small on a quiet chip, and one launch in ten of
no difference at all would be called one). A GAIN where the saving is over twice its error, NO GAIN TO BE SEEN
where it is not, DEARER where the chip is slower with it for sure. The last line takes the eyes together, each
by the weight of its pairs.

It also says what the game says: for how many sets of men the body was made, of how many points and triangles, and
how many of the farthest men wore it a frame (the men's own line every 10 s counts made and worn frames alike, and
the turns wear it half the time, so about twice that many wore it while it was worn).

NO READING where the game has no such line (a game without the switch, or a launch that began with 0), where
no body was made, where nobody wore one under the eyes, or where the launch turned nothing.

The timed window has 878 lines, where a man takes the body about 65 m off at the 50 degree lens; the player's own
window has 1,786 and he takes it about 133 m off. From the general's height nearly every man is past both. A price
read in a low view in the timed window would be the lower one.

Run with python3 -I. Standard library only; reads the placed eyes with eyeturns.py, which lies beside it.
"""
import importlib.util
import os
import re
import statistics as st
import sys

TURN = "worn"
HIGH = 30.0   # (m over the ground: from there up an eye is counted as the general's view)
UP = re.compile(r", ([\d.]+) m up")
MADE = re.compile(r"Land battle: the dressed men's set (\d+) \(([^)]*)\): a plainer far body of (\d+) points for (\d+), (\d+) triangles for (\d+)")
NONE = re.compile(r"Land battle: the dressed men's set (\d+) \(([^)]*)\): no plainer far body \(([^)]*)\)")
SETS = re.compile(r"Land battle: the far dressed men's plainer body \(tc\.Speed\.PlainMen (\d)\): made for (\d+) of the (\d+) sets dressed now, (\d+) of (\d+) in all; (.+)$")
MEN = re.compile(r"Land battle: dressed men a frame, near to far: (\d+), (\d+), (\d+), (\d+); bones sent for \d+ lines in \d+ runs(?:; of the farthest (\d+) a frame in the plainer body \(tc\.Speed\.PlainMen (\d)\))?")
BEGAN = re.compile(r"-TheaterSet=[^\s\"]*tc\.Speed\.PlainMen=(\d)")
NOVAR = re.compile(r'names no console variable|Whole look timing: no such setting')


def beside(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(os.path.dirname(os.path.abspath(__file__)), name + ".py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def said(path, when, stamp):
    """What the game says of the body: the sets it was made for, the last word on all sets, the men's own lines with their time, the launch's first value."""
    made, none, sets, men, began, novar = {}, {}, None, [], None, False
    for line in open(path, errors="replace"):
        if began is None and "TheaterSet=" in line:
            m = BEGAN.search(line)
            began = int(m[1]) if m else None
        if "tc.Speed.PlainMen" in line and NOVAR.search(line):
            novar = True
        m = MADE.search(line)
        if m:
            made[int(m[1])] = dict(name=m[2], points=int(m[3]), was=int(m[4]), tris=int(m[5]), tris_was=int(m[6]))
            continue
        m = NONE.search(line)
        if m:
            none[int(m[1])] = (m[2], m[3])
            continue
        m = SETS.search(line)
        if m:
            sets = dict(value=int(m[1]), made=int(m[4]), all=int(m[5]), how=m[6].strip())
            continue
        m = MEN.search(line)
        t = stamp.match(line)
        if m and t:
            men.append(dict(s=when(t), at=[int(m[k]) for k in range(1, 5)], plain=int(m[5]) if m[5] else None, value=int(m[6]) if m[6] else None))
    return dict(made=made, none=none, sets=sets, men=men, began=began, novar=novar)


def pairs(eye):
    """Each worn window of one eye against the launch's own beside it: what the base is over it, of the chip, the game thread, the draw thread, the RHI thread and the draw calls."""
    wins = eye["wins"]
    out = dict(chip=[], game=[], draw=[], rhi=[], calls=[])
    for i, w in enumerate(wins):
        if w["name"] != TURN:
            continue
        near = [x for x in (wins[i - 1] if i else None, wins[i + 1] if i + 1 < len(wins) else None) if x and x["name"] == "base"]
        if not near:
            continue
        for key in ("chip", "game", "draw"):
            out[key].append(st.mean(x[key] for x in near) - w[key])
        if "rhi" in w and all("rhi" in x for x in near):
            out["rhi"].append(st.mean(x["rhi"] for x in near) - w["rhi"])
            out["calls"].append(st.mean(x["calls"] for x in near) - w["calls"])
    return out


def swing(found, key):
    """How far all the pairs of the launch swing round their own eye's mean, and how far a pair goes with the next one.

    Two neighbouring pairs share the window of the launch's own picture that lies between them, so they do not swing
    freely of each other: on a quiet chip a pair goes a sixth of the way with its neighbour, and the mean of an eye's
    pairs is less sure than their swing alone says. The second figure is that share, from the launch's own pairs
    (never under nothing, never over a half); error() takes it in.
    """
    spare = sum(len(f[key]) - 1 for f in found if f[key])
    if spare <= 0:
        return float("nan"), 0.0
    means = {id(f): st.mean(f[key]) for f in found if f[key]}
    square = sum((d - means[id(f)]) ** 2 for f in found if f[key] for d in f[key]) / spare
    cross = sum((a - means[id(f)]) * (b - means[id(f)]) for f in found if f[key] for a, b in zip(f[key], f[key][1:])) / spare
    return square ** 0.5, min(max(cross / square, 0.0), 0.5) if square > 0 else 0.0


def error(swung, n):
    """The error of the mean of n pairs one after another."""
    s, goes = swung
    return s / n ** 0.5 * (1 + 2 * goes * (n - 1) / n) ** 0.5 if n else float("nan")


def joined(found):
    """Some eyes' means as one: each by the weight its error gives it."""
    found = [(m, e) for m, e in found if e == e]
    if not found:
        return None
    if any(e <= 0 for _, e in found):   # (a figure that never moved, as a thread's time in a made-up log: its plain mean, no error)
        still = [m for m, e in found if e <= 0]
        return st.mean(still), 0.0
    weight = sum(1 / e ** 2 for _, e in found)
    return sum(m / e ** 2 for m, e in found) / weight, weight ** -0.5


def word(mean, err):
    if err != err:
        return "no error to be had: a hint"
    return "A GAIN" if mean > 2 * err else "DEARER WITH IT" if -mean > 2 * err else "no gain to be seen"


def adds(mean, err):
    """Of a thread that must not pay for it: the base less the worn picture, so a minus is what the body costs there."""
    if err != err:
        return "no error to be had"
    return "IT COSTS %.2f ms THERE" % -mean if -mean > 2 * err and -mean >= 0.05 else "it saves there too" if mean > 2 * err and mean >= 0.05 else "nothing added"


def main():
    logs = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not logs:
        print(__doc__)
        return 2
    turns = beside("eyeturns")
    run = turns.read(logs[0])
    name = run["path"].rsplit("/", 1)[-1]
    game = said(logs[0], turns.when, turns.T)
    if game["sets"] is None and not game["made"] and not game["none"]:
        why = "the launch's own words name no console variable tc.Speed.PlainMen" if game["novar"] else "a game without tc.Speed.PlainMen, a launch that began with 0, or no land battle opened"
        print(f'== {name}: NO READING: the game has no line "the far dressed men\'s plainer body" ({why})')
        return 0
    if not game["made"]:
        print(f"== {name}: NO READING: NO PLAINER BODY WAS MADE for any of the {len(game['none'])} sets of men dressed ({'; '.join(sorted(set(w for _, w in game['none'].values()))) or 'the game says nothing of why'}): both settings are the same picture")
        return 0
    if not run["eyes"] or TURN + ":tc.Speed.PlainMen=1" not in run["asked"]:
        print(f"== {name}: NO READING: " + ("no placed eye in this log" if not run["eyes"] else f'the launch did not turn the switch (asked: {run["asked"] or "nothing"})'))
        return 0
    made = list(game["made"].values())
    points, tris = sum(m["points"] for m in made) / sum(m["was"] for m in made), sum(m["tris"] for m in made) / sum(m["tris_was"] for m in made)
    sets = game["sets"] or dict(made=len(made), all=len(made) + len(game["none"]), how="", value=game["began"])
    began = "began with 2, the body made and worn by no one" if game["began"] == 2 else f"BEGAN WITH {game['began']}, NOT 2: its own picture is not 'made, worn by no one', and what is read below is not the body's price" if game["began"] is not None else "names no first value of the switch"
    print(f"== WHAT THE FAR MEN'S PLAINER BODY SAVES (tc.Speed.PlainMen), ms a frame (the game: made for {sets['made']} of {sets['all']} sets of men, "
          f"{points:.2f} of the points and {tris:.2f} of the triangles where made; the launch {began})")
    found, views, wore = [], {}, 0
    for eye in run["eyes"]:
        p = pairs(eye)
        p["eye"] = eye
        found.append(p)
    err = {key: swing(found, key) for key in ("chip", "game", "draw", "rhi", "calls")}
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
        men = [m for m in game["men"] if eye["began"] + 10.0 <= m["s"] <= end + 0.05]   # (a line counts the 10 s before it: only lines whole inside the eye)
        if men:
            far = st.mean(m["at"][3] for m in men)
            told = [m["plain"] for m in men if m["plain"] is not None]
            plain = st.mean(told) if told else 0.0
            wore = max(wore, plain)
            print(f"      the men a frame, near to far: {', '.join('%.0f' % st.mean(m['at'][k] for m in men) for k in range(4))} ({len(men)} lines of the game's own); of the farthest {far:.0f}, "
                  + (f"{plain:.0f} a frame in the plainer body over made and worn frames alike: about {min(2 * plain, far):.0f} wore it while it was worn" if told else "NO COUNT of the plainer body in the men's line"))
        else:
            print("      no line of the game's own count of the men whole inside this eye")
        n = len(p["chip"])
        if not n:
            print(f"      NOT TOLD: no window of '{TURN}' between two of the launch's own")
            continue
        e = {key: error(err[key], len(p[key])) for key in err}
        mean = st.mean(p["chip"])
        print(f"      the chip         {mean:+.2f} give or take {e['chip']:.2f}  {word(mean, e['chip'])}  ({n} pairs; a plus is what the body saves)")
        print(f"      the game thread  {st.mean(p['game']):+.2f} give or take {e['game']:.2f}  {adds(st.mean(p['game']), e['game'])}")
        print(f"      the draw thread  {st.mean(p['draw']):+.2f} give or take {e['draw']:.2f}  {adds(st.mean(p['draw']), e['draw'])}"
              + (f"; RHI thread {st.mean(p['rhi']):+.2f}, {-st.mean(p['calls']):+.0f} draw calls with it" if p["rhi"] else ""))
        seen = views.setdefault(view, dict(eyes=[], chip=[], game=[], draw=[]))
        seen["eyes"].append(f"{eye['n']:02d}")
        for key in ("chip", "game", "draw"):
            seen[key].append((st.mean(p[key]), e[key]))
    if not views:
        print("== NO READING: no eye has a worn window between two of the launch's own")
        return 0
    if wore <= 0:
        print("== NO READING: NOBODY WORE THE PLAINER BODY under these eyes (the men's own line counts none in it, or has no count): both settings drew the same men, and what stands above is the launch's own swing")
        return 0
    for view, seen in views.items():
        eyes = "eye " + seen["eyes"][0] if len(seen["eyes"]) == 1 else "eyes " + " and ".join(seen["eyes"]) + " together"
        chip, gamet, draw = joined(seen["chip"]), joined(seen["game"]), joined(seen["draw"])
        if chip is None:
            print(f"== SO, {view} ({eyes}): one pair alone, no error to be had: a hint, no reading")
            continue
        verdict = ("A GAIN THE SPEED THREAD CAN READ" if chip[0] > 2 * chip[1] else "THE CHIP IS SLOWER WITH IT" if -chip[0] > 2 * chip[1] else "NO GAIN TO BE SEEN (under twice its error: the bar for 1 by default is a gain that can be read)")
        cost = [f"{what} {adds(*one).lower()}" for what, one in (("the game thread", gamet), ("the draw thread", draw)) if one]
        print(f"== SO, {view} ({eyes}): the plainer body saves {chip[0]:+.2f} ms of the chip a frame, give or take {chip[1]:.2f}: {verdict}; " + "; ".join(cost)
              + ". The pictures are the other half of its bar: speed-plainmen-ride's stills, and these eyes' own.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
