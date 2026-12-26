#!/usr/bin/env python3
"""bladesnear.py <log>: whether rice, or wheat and rye, with single blades only near the eye is a gain on the Mac.

The thread "Improve graphics while cutting waste" (25 December 2026) gave rice country's patch of rice a lean form
behind tc.Speed.BladesNear, 0 as it comes: 16 cards and ONE thin solid blade (74 triangles on 144 points) for the
16 cards and 32 blades of today (384 on 640), laid in the carpet's 16 m squares past 25 m of the eye, the whole patch
inside them. It trades points for draws: fewer triangles for the chip, up to 18 more draws a pass for the draw
thread, and more patches changed in the instanced meshes for every metre the eye moves, which the game thread pays.
Which way the Mac falls nobody knows; this reader says.

The same switch thins the corn (wheat and rye, 26 December): past the carpet's shadowed squares, 25 m of the eye, a
bundle keeps its cards and one of its five blades (34 triangles on 52 points for 74 on 116). Those squares have
meshes of their own already, so it adds no draw and no patch changes mesh as the eye moves: it is priced standing
only. A field with no such rice but with corn is read as the corn's; one with both, as both together.

night-speed.sh's bladesnear() begins ONE launch with 2 (the lean meshes made, every patch held whole: today's
picture and triangles), holds a placed eye standing in the rice, then rides the same eye through it at a tank's
pace, and turns the switch to 1 and back all the while, the launch's own picture between every two. Each lean
window is set against the launch's own picture just before and after it, in each eye by itself, so the heat falls
on both alike. Under the riding eye a window's measure is the ride at that value: the squares the turn itself lays
again are laid in the settle before it (the game says its count two seconds after a turn).

Told for each eye: what the lean patches save of the chip's time, what they add to the game thread and the draw
thread, the RHI thread and the draw calls where the log has them, the frames a second, and the frames over a tenth
of a second left out of each side's windows; and the game's own count of patches laid whole and lean round the eye.
The error is plainmen.py's, whose sums these are. Then one line for the standing eye and one for the ride:
A GAIN where the chip saves over twice its error and no thread pays as much for sure; A TRADE where a thread pays
for sure as much as the chip saves or more (which of the three holds the frame then decides, and it is named);
A WASH where nothing is over twice its error; A LOSS where a thread pays for sure and the chip saves nothing to be
seen, or the chip is slower for sure.

NO READING where the game has no line of the switch (a game without it, a launch that began with 0, or no land
battle), where the field has no rice, where the launch turned nothing or the game never turned, or where no patch
was ever laid lean under an eye; for the corn, where the engine refused any of its meshes the change (the game's "0 of 9").

Run with python3 -I. Standard library only; the placed eyes are read with eyeturns.py and the sums are plainmen.py's,
which both lie beside it.
"""
import importlib.util
import math
import os
import re
import statistics as st
import sys

TURN = "lean"
SWITCH = "tc.Speed.BladesNear"
LAID = re.compile(r"Land battle: single blades only near the eye \(tc\.Speed\.BladesNear (\d)\): (\d+) kinds of clutter are cards and many thin blades; "
                  r"a patch is (\d+) triangles whole and (\d+) lean; (.+)$")
COUNT = re.compile(r"Land battle: single blades only near the eye \(tc\.Speed\.BladesNear (\d)\): (\d+) patches laid whole and (\d+) lean, (\d+) triangles for the (\d+) they were")
TURNED = re.compile(r"Land battle: single blades only near the eye turned from (\d) to (\d) \(tc\.Speed\.BladesNear\)")
CORNLAID = re.compile(r"Land battle: single blades only near the eye \(tc\.Speed\.BladesNear (\d)\), the corn: (\d+) unshadowed meshes; a bundle is (\d+) triangles whole and (\d+) lean; (.+)$")
CORNCOUNT = re.compile(r"Land battle: single blades only near the eye.*the corn: (\d+) bundles in the shadowed meshes and (\d+) in the unshadowed \((\w+)[^)]*\), (\d+) triangles for the (\d+) they were")
CORNTURN = re.compile(r"the corn's unshadowed meshes given their (\w+) mesh: (\d+) of (\d+)")
RIDES = re.compile(r"Land battle: placed eye (\d+) rides to ([\d.-]+), ([\d.-]+), ([\d.]+) m up")
AT = re.compile(r"at ([\d.-]+), ([\d.-]+), ([\d.]+) m up")
BEGAN = re.compile(r"-TheaterSet=[^\s\"]*tc\.Speed\.BladesNear=(\d)")
EYES = re.compile(r"-TheaterLandEyes=([\d./,-]+)")
NOVAR = re.compile(r'names no console variable|Whole look timing: no such setting')


def beside(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(os.path.dirname(os.path.abspath(__file__)), name + ".py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def said(path, when, stamp):
    """What the game says of the rice and of the corn: each one's line as the field is laid, its counts and turns with their time; where an eye rides to and whether one was asked to; the launch's first value."""
    laid, counts, turns, rides, began, novar = None, [], [], {}, None, False
    corn, corncounts, cornturns, ride = None, [], [], False
    for line in open(path, errors="replace"):
        if "-TheaterLandEyes=" in line and not ride:
            m = EYES.search(line)
            ride = bool(m) and any(len(e.split("/")) > 9 for e in m[1].split(","))
        if began is None and "TheaterSet=" in line:
            m = BEGAN.search(line)
            began = int(m[1]) if m else None
        if SWITCH in line and NOVAR.search(line):
            novar = True
        t = stamp.match(line)
        if not t:
            continue
        m = COUNT.search(line)
        if m:
            counts.append(dict(s=when(t), value=int(m[1]), whole=int(m[2]), lean=int(m[3]), tris=int(m[4]), were=int(m[5])))
            continue
        m = LAID.search(line)
        if m:
            laid = dict(value=int(m[1]), kinds=int(m[2]), whole=int(m[3]), lean=int(m[4]), how=m[5].strip())
            continue
        m = TURNED.search(line)
        if m:
            turns.append(dict(s=when(t), was=int(m[1]), to=int(m[2])))   # (the corn's half stands at the end of the same line)
        m = CORNLAID.search(line)
        if m:
            corn = dict(value=int(m[1]), meshes=int(m[2]), whole=int(m[3]), lean=int(m[4]), how=m[5].strip())
            continue
        m = CORNCOUNT.search(line)
        if m:
            corncounts.append(dict(s=when(t), near=int(m[1]), far=int(m[2]), lean=m[3] == "lean", tris=int(m[4]), were=int(m[5])))
            continue
        m = CORNTURN.search(line)
        if m:
            cornturns.append(dict(s=when(t), to=m[1], got=int(m[2]), of=int(m[3])))
            continue
        m = RIDES.search(line)
        if m:
            rides[int(m[1])] = (float(m[2]), float(m[3]))
    return dict(laid=laid, counts=counts, turns=turns, rides=rides, began=began, novar=novar, corn=corn, corncounts=corncounts, cornturns=cornturns, ride=ride)


def faster(eye):
    """Each lean window's frames a second over the launch's own beside it, and both sides' frames over a tenth of a second."""
    wins, out, slow = eye["wins"], [], dict(lean=0, base=0)
    for i, w in enumerate(wins):
        if w["name"] in slow:
            slow[w["name"]] += w["long"]
        if w["name"] != TURN:
            continue
        near = [x for x in (wins[i - 1] if i else None, wins[i + 1] if i + 1 < len(wins) else None) if x and x["name"] == "base"]
        if near:
            out.append(w["fps"] - st.mean(x["fps"] for x in near))
    return out, slow


def verdict(chip, threads):
    """One view's line: chip is (what the lean patches save, its error), threads the same of the game and the draw thread (a minus is what they pay)."""
    saves = chip[0] > 2 * chip[1]
    slower = -chip[0] > 2 * chip[1]
    pays = [(what, -m) for what, (m, e) in threads if -m > 2 * e and -m >= 0.05]
    most = max((p for _, p in pays), default=0.0)
    if slower:
        return "A LOSS: the chip is slower with the lean ones"
    if saves and most >= chip[0]:
        return "A TRADE: " + " and ".join(f"{what} pays {p:.2f} ms" for what, p in pays) + f" for the chip's {chip[0]:.2f}; whichever of the three holds the frame decides"
    if saves:
        return "A GAIN THE SPEED THREAD CAN READ" + ("".join(f"; {what} pays {p:.2f} ms of it back" for what, p in pays))
    if pays:
        return "A LOSS: " + " and ".join(f"{what} pays {p:.2f} ms" for what, p in pays) + " and the chip saves nothing to be seen"
    return "A WASH (nothing over twice its error: by the graphics thread's bar no gain to switch it on for)"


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
    laid, corn = game["laid"], game["corn"]
    if not laid and not corn:
        why = f"the launch's own words name no console variable {SWITCH}" if game["novar"] else f"a game without {SWITCH}, a launch that began with 0, or no land battle opened"
        print(f'== {name}: NO READING: the game has no line "single blades only near the eye" ({why})')
        return 0
    rice = bool(laid) and laid["kinds"] > 0
    corn = corn if corn and corn["meshes"] > 0 else None
    if not rice and not corn:
        print(f"== {name}: NO READING: NO RICE WITH SINGLE BLADES IN THIS FIELD" + (f" (the game: \"{laid['how']}\")" if laid else "") + ", and no line of corn with a mesh to thin: not rice country, no standing corn, "
              "or the row thickgrass (for rice the row rice too) was not on; nothing was made, both settings are one picture")
        return 0
    if not run["eyes"] or f"{TURN}:{SWITCH}=1" not in run["asked"]:
        print(f"== {name}: NO READING: " + ("no placed eye in this log" if not run["eyes"] else f'the launch did not turn the switch (asked: {run["asked"] or "nothing"})'))
        return 0
    to_lean = [x for x in game["turns"] if x["to"] == 1] if rice else [x for x in game["cornturns"] if x["to"] == "lean"]
    if not to_lean:
        print(f"== {name}: NO READING: THE SWITCH NEVER TURNED IN THE GAME (the launch asked for its turns, the game has no line "
              + ('"turned from 2 to 1"' if rice else "\"the corn's unshadowed meshes given their lean mesh\"") + "): every window drew "
              "the same field, and what would stand below is the launch's own swing")
        return 0
    refused = [x for x in game["cornturns"] if x["got"] < x["of"]]   # (a field without corn says "0 of 0")
    if refused:
        print(f"== {name}: NO READING: THE ENGINE REFUSED THE CORN'S CHANGE OF MESH (\"{refused[0]['got']} of {refused[0]['of']}\" in {len(refused)} of {len(game['cornturns'])} turns): the turn is not live there, "
              "the windows are no pair of the two; the graphics thread wants to know, and the price then wants two launches")
        return 0
    began = ("began with 2, everything held whole" if game["began"] == 2
             else f"BEGAN WITH {game['began']}, NOT 2: its own picture is not 'made, held whole', and what is read below is not the lean meshes' price" if game["began"] is not None
             else "its first value is not in the log")
    plant = "rice and corn" if rice and corn else "rice" if rice else "corn"
    parts = ([f"{laid['kinds']} kind of clutter is cards and many thin blades, a patch {laid['whole']} triangles whole and {laid['lean']} lean"] if rice else []) \
        + ([f"the corn's {corn['meshes']} meshes past the shadowed squares, a bundle {corn['whole']} triangles whole and {corn['lean']} lean"] if corn else [])
    print(f"== WHAT THE {plant.upper()}'S SINGLE BLADES ONLY NEAR THE EYE SAVE AND COST ({SWITCH}), ms a frame (the game: {'; '.join(parts)}; the launch {began}; {len(to_lean)} turns to the lean ones in all)")
    found, views, leanest = [], {}, 0
    for eye in run["eyes"]:
        p = sums.pairs(eye)
        p["eye"] = eye
        p["fps"], p["slow"] = faster(eye)
        found.append(p)
    err = {key: sums.swing(found, key) for key in ("chip", "game", "draw", "rhi", "calls", "fps")}
    for p in found:
        eye = p["eye"]
        to = game["rides"].get(eye["n"])
        at = AT.search(eye["where"])
        view = "standing"
        how = f"standing in the {plant}"
        if to and at:
            far = math.hypot(to[0] - float(at[1]), to[1] - float(at[2]))
            view = "riding"
            # (the eye's own seconds are the battle's, each about two real ones: the log's clock says how long the ride took)
            took = eye["ended"] - eye["began"] if eye["ended"] is not None else 2.0 * eye["secs"]
            how = f"riding {far:.0f} m in {took:.0f} s, {far / max(took, 1):.1f} m a second ({3.6 * far / max(took, 1):.0f} km an hour)"
        base = [w for w in eye["wins"] if w["name"] == "base"]
        heats = sorted(set(w["heat"] for w in eye["wins"]))
        heat = "?" if not heats or heats == ["?"] else heats[0] + (f" to {heats[-1]}" if len(heats) > 1 else "")
        if not base:
            print(f"   eye {eye['n']:02d}, {how}, from battle second {eye['at']:.0f} ({eye['where']}): no window of the launch's own picture inside it" + ("; CUT SHORT" if eye["cut"] else ""))
            continue
        chip0, game0, draw0 = (st.mean(w[key] for w in base) for key in ("chip", "game", "draw"))
        holds = max((("the chip", chip0), ("the draw thread", draw0), ("the game thread", game0)), key=lambda x: x[1])[0]
        print(f"   eye {eye['n']:02d}, {how}, from battle second {eye['at']:.0f} ({eye['where']}): {st.mean(w['fps'] for w in base):.1f} frames a second in its own picture, "
              f"chip {chip0:.1f} ms, draw thread {draw0:.1f}, game thread {game0:.1f} ({holds} is the longest), heat {heat}, {len(base)} windows" + ("; CUT SHORT" if eye["cut"] else ""))
        end = eye["ended"] if eye["ended"] is not None else float("inf")
        mine = [x for x in game["counts"] if eye["began"] <= x["s"] <= end + 0.05]
        one, two = [x for x in mine if x["value"] == 1], [x for x in mine if x["value"] == 2]
        leanest = max([leanest] + [x["lean"] for x in one])
        span = (lambda v: f"{min(v):,} to {max(v):,}" if min(v) != max(v) else f"{v[0]:,}")
        if one:
            share = [1 - x["tris"] / max(x["were"], 1) for x in one]
            print(f"      the rice round it, by the game's own count two seconds after each turn: with 1, {span([x['whole'] for x in one])} patches whole and {span([x['lean'] for x in one])} lean, "
                  f"{st.median(share):.2f} of the rice's triangles left out at the median ({len(one)} counts)" + (f"; with 2, {span([x['whole'] for x in two])} whole and none lean" if two else ""))
        elif rice:
            print("      the rice round it: NO COUNT OF THE GAME'S WITH 1 inside this eye")
        far = [x for x in game["corncounts"] if eye["began"] <= x["s"] <= end + 0.05]
        if corn and far:
            thin = [x for x in far if x["lean"]]
            print(f"      the corn round it, by the game's own count two seconds after each turn: {span([x['near'] for x in far])} bundles in the shadowed squares and {span([x['far'] for x in far])} past them"
                  + (f", {st.median([1 - x['tris'] / max(x['were'], 1) for x in thin]):.2f} of the corn's triangles left out with 1 ({len(thin)} counts)" if thin else f" (none of the {len(far)} counts was taken at 1)"))
        elif corn:
            print("      the corn round it: no count of the game's inside this eye")
        cornlean = max((x["far"] for x in far), default=None) if corn else 0   # (None: not counted; the turn's own line still says that all its meshes changed)
        leanest = max(leanest, cornlean or 0)
        n = len(p["chip"])
        if not n:
            print(f"      NOT TOLD: no window of '{TURN}' between two of the launch's own")
            continue
        if max((x["lean"] for x in one), default=0) <= 0 and cornlean == 0:
            print(f"      NOT TOLD: nothing was laid lean under this eye, both settings drew the same {plant}")
            continue
        e = {key: sums.error(err[key], len(p[key])) for key in err}
        mean = st.mean(p["chip"])
        print(f"      the chip         {mean:+.2f} give or take {e['chip']:.2f}  {sums.word(mean, e['chip'])}  ({n} pairs; a plus is what the lean ones save)")
        print(f"      the game thread  {st.mean(p['game']):+.2f} give or take {e['game']:.2f}  {sums.adds(st.mean(p['game']), e['game'])}" + ("  (the patches that change mesh as the eye moves are paid here)" if view == "riding" and rice else ""))
        print(f"      the draw thread  {st.mean(p['draw']):+.2f} give or take {e['draw']:.2f}  {sums.adds(st.mean(p['draw']), e['draw'])}"
              + (f"; RHI thread {st.mean(p['rhi']):+.2f}, {-st.mean(p['calls']):+.0f} draw calls with it" + (" (the twin meshes: up to 18 more a pass)" if rice else " (none was expected)") if p["rhi"] else "; no line of the RHI thread and the draw calls in this log"))
        if p["fps"]:
            print(f"      frames a second  {st.mean(p['fps']):+.1f} with it, give or take {e['fps']:.1f} (the screen's own 60 is the most either can show); frames over 0.1 s left out: "
                  f"{p['slow']['lean']} with it, {p['slow']['base']} without")
        seen = views.setdefault(view, dict(eyes=[], chip=[], game=[], draw=[], holds=holds))
        seen["eyes"].append(f"{eye['n']:02d}")
        for key in ("chip", "game", "draw"):
            seen[key].append((st.mean(p[key]), e[key]))
    if not views:
        print("== NO READING: no eye has a lean window between two of the launch's own with a patch laid lean under it" + ("" if leanest else " (NO PATCH WAS EVER LAID LEAN: the eyes stand where no rice is, or the line did not hold)"))
        return 0
    for view in ("standing", "riding") if game["ride"] or "riding" in views else ("standing",):
        seen = views.get(view)
        if not seen:
            print(f"== {view}: NOT TOLD (no eye {view} with a reading in this log)")
            continue
        eyes = "eye " + seen["eyes"][0] if len(seen["eyes"]) == 1 else "eyes " + " and ".join(seen["eyes"]) + " together"
        chip, gamet, draw = sums.joined(seen["chip"]), sums.joined(seen["game"]), sums.joined(seen["draw"])
        if chip is None or gamet is None or draw is None:
            print(f"== SO, {view} ({eyes}): one pair alone, no error to be had: a hint, no reading")
            continue
        print(f"== SO, {view} ({eyes}): the lean ones save {chip[0]:+.2f} ms of the chip a frame, give or take {chip[1]:.2f}; the game thread {gamet[0]:+.2f} ({gamet[1]:.2f}), "
              f"the draw thread {draw[0]:+.2f} ({draw[1]:.2f}), a minus what it pays; {seen['holds']} is the longest of the three here: "
              + verdict(chip, (("the game thread", gamet), ("the draw thread", draw))))
    print(f"   (the pictures are the other half of its bar: {'speed-bladeslook-cha' if rice else 'speed-cornlook-pro'}'s stills at 1 against 2. One switch thins the rice and the corn alike, so 1 wants both flown. "
          "Whether it becomes what it comes with is the land thread's and the speed thread's to say, with these figures)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
