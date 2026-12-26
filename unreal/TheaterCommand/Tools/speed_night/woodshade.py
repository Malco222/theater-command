#!/usr/bin/env python3
"""woodshade.py <log>: what the woods' shadows from the general's height cost on the Mac (the row "woodshade").

The thread "Continue cutting waste from the graphics" (26 December 2026) gave every wood, hedgerow tree and palm a
shadow past the distance where the tree itself stops throwing one: beside each kind of tree unseen stand-ins of four
triangles that only throw, out to 800 m. By its count the shadow map holds 0.02 to 0.09 million triangles more; what
the wider area costs that is now filled and kept, only the Mac can say.

The shadow map keeps what stands still, so a view held still pays little and a view that moves pays for each strip of
ground that comes in new. night-speed.sh's woodshade() therefore holds ONE launch under an eye that stands 200 m up
(the highest a placed eye goes; the general's own is some 225), then rides the eye sideways over the same woods and
back, then down to 110 m and up again, and turns tc.Battle.WoodShade to 0 and back all the while, the launch's own
picture (1, the shadows) between every two. Each window without them is set against the launch's own just before and
after it, in each eye by itself, so the fight's swing and the heat fall on both alike.

Told for each eye: what the shadows cost the chip, the game thread and the draw thread, the frames a second, and the
frames over a tenth of a second left out of each side's windows. The error is plainmen.py's, whose sums these are.
Then one line for the standing eye and one for the moving ones, against the speed thread's bar for a look seen from
the general's height: at most 0.4 ms a frame standing and 0.6 moving, of the chip and of each thread.
HELD where the figure and its error stay under the bar, OVER where it is over the bar by more than its error, and
TOO NEAR TO CALL between the two. Last, which still shows the woods with their shadows and which without, for whoever
wants to see the two side by side.

NO READING where the row was not laid (the game says how many trees throw), where the launch turned nothing or the game
never turned, or where no placed eye held.

Run with python3 -I. Standard library only; the placed eyes are read with eyeturns.py and the sums are plainmen.py's,
which both lie beside it.
"""
import importlib.util
import math
import os
import re
import statistics as st
import sys

OFF = "bare"
SWITCH = "tc.Battle.WoodShade"
BAR = {"standing": 0.4, "moving": 0.6}
LAID = re.compile(r"Land battle: (\d+) trees of (\d+) kinds throw their shadow from where they are drawn with none, to (\d+) m, by stand-ins never seen of ([\d.]+) triangles each \(woodshade\)")
TURNED = re.compile(r"Land battle: the far woods throw (?:their|no) shadow \(tc\.Battle\.WoodShade (\d)\), (\d+) kinds of tree")
RIDES = re.compile(r"Land battle: placed eye (\d+) rides to ([\d.-]+), ([\d.-]+), ([\d.]+) m up")
STILL = re.compile(r"Land battle: placed eye (\d+), still (\d+) at ([\d.]+) s")
AT = re.compile(r"at ([\d.-]+), ([\d.-]+), ([\d.]+) m up")
NOVAR = re.compile(r"names no console variable|Whole look timing: no such setting")


def beside(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(os.path.dirname(os.path.abspath(__file__)), name + ".py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def said(path, when, stamp):
    """What the game says of the row as the field is laid, its turns and its stills with their time, and where an eye rides to."""
    laid, turns, stills, rides, novar = None, [], [], {}, False
    for line in open(path, errors="replace"):
        if SWITCH in line and NOVAR.search(line):
            novar = True
        t = stamp.match(line)
        if not t:
            continue
        m = LAID.search(line)
        if m:
            laid = dict(trees=int(m[1]), kinds=int(m[2]), to=int(m[3]), tris=float(m[4]))
            continue
        m = TURNED.search(line)
        if m:
            turns.append(dict(s=when(t), to=int(m[1]), kinds=int(m[2])))
            continue
        m = RIDES.search(line)
        if m:
            rides[int(m[1])] = (float(m[2]), float(m[3]), float(m[4]))
            continue
        m = STILL.search(line)
        if m:
            stills.append(dict(s=when(t), eye=int(m[1]), n=int(m[2])))
    return dict(laid=laid, turns=turns, stills=stills, rides=rides, novar=novar)


def faster(eye):
    """Each bare window's frames a second less the launch's own beside it, and both sides' frames over a tenth of a second."""
    wins, out, slow = eye["wins"], [], {OFF: 0, "base": 0}
    for i, w in enumerate(wins):
        if w["name"] in slow:
            slow[w["name"]] += w["long"]
        if w["name"] != OFF:
            continue
        near = [x for x in (wins[i - 1] if i else None, wins[i + 1] if i + 1 < len(wins) else None) if x and x["name"] == "base"]
        if near:
            out.append(w["fps"] - st.mean(x["fps"] for x in near))
    return out, slow


def against(bar, what, mean, err):
    """One figure against the bar: (its word, how it stands)."""
    if mean + err <= bar:
        return "HELD", f"{what} {mean:+.2f} ({err:.2f})"
    if mean - err > bar:
        return "OVER", f"{what} {mean:+.2f} ({err:.2f}) OVER IT"
    return "NEAR", f"{what} {mean:+.2f} ({err:.2f}) too near to call"


def main():
    logs = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not logs:
        print(__doc__)
        return 2
    turns, sums = beside("eyeturns"), beside("plainmen")
    sums.TURN = OFF   # (plainmen.py's pairs() sets the windows of that name against the launch's own beside them)
    run = turns.read(logs[0])
    name = run["path"].rsplit("/", 1)[-1]
    game = said(logs[0], turns.when, turns.T)
    laid = game["laid"]
    if not laid or laid["trees"] == 0:
        print(f"== {name}: NO READING: " + ("no tree of this field throws by a stand-in" if laid else 'THE ROW WAS NOT LAID (the game has no line that ends in "(woodshade)": the trial word did not hold, or no land battle opened)'))
        return 0
    if not run["eyes"] or f"{OFF}:{SWITCH}=0" not in run["asked"] or game["novar"]:
        print(f"== {name}: NO READING: " + ("no placed eye in this log" if not run["eyes"] else f"the launch's own words name no console variable {SWITCH}" if game["novar"]
                                          else f'the launch did not turn the switch (asked: {run["asked"] or "nothing"})'))
        return 0
    away = [x for x in game["turns"] if x["to"] == 0]
    if not away:
        print(f'== {name}: NO READING: THE SWITCH NEVER TURNED IN THE GAME (no line "the far woods throw no shadow"): every window drew the same picture')
        return 0
    print(f"== WHAT THE WOODS' SHADOWS FROM THE GENERAL'S HEIGHT COST ({SWITCH}), ms a frame: {laid['trees']:,} trees of {laid['kinds']} kinds throw to {laid['to']} m by stand-ins of {laid['tris']:.1f} triangles; "
          f"taken away {len(away)} times in the whole run")
    found, views = [], {}
    for eye in run["eyes"]:
        p = sums.pairs(eye)
        p["eye"] = eye
        p["fps"], p["slow"] = faster(eye)
        found.append(p)
    err = {key: sums.swing(found, key) for key in ("chip", "game", "draw", "fps")}
    for p in found:
        eye = p["eye"]
        to, at = game["rides"].get(eye["n"]), AT.search(eye["where"])
        view, how = "standing", "standing"
        if to and at:
            over = math.hypot(to[0] - float(at[1]), to[1] - float(at[2]))
            took = eye["ended"] - eye["began"] if eye["ended"] is not None else 2.0 * eye["secs"]
            view = "moving"
            how = f"riding {over:.0f} m over the ground in {took:.0f} s, from {float(at[3]):.0f} to {to[2]:.0f} m up"
        base = [w for w in eye["wins"] if w["name"] == "base"]
        heats = sorted(set(w["heat"] for w in eye["wins"]))
        heat = "?" if not heats or heats == ["?"] else heats[0] + (f" to {heats[-1]}" if len(heats) > 1 else "")
        cut = "; CUT SHORT" if eye["cut"] else ""
        if not base or not p["chip"]:
            print(f"   eye {eye['n']:02d}, {how} ({eye['where']}): NOT TOLD, no window of '{OFF}' beside one of the launch's own{cut}")
            continue
        print(f"   eye {eye['n']:02d}, {how} ({eye['where']}): {st.mean(w['fps'] for w in base):.1f} frames a second with the shadows, chip {st.mean(w['chip'] for w in base):.1f} ms, "
              f"draw thread {st.mean(w['draw'] for w in base):.1f}, game thread {st.mean(w['game'] for w in base):.1f}, heat {heat}{cut}")
        e = {key: sums.error(err[key], len(p[key])) for key in err}
        print(f"      they cost the chip {st.mean(p['chip']):+.2f} give or take {e['chip']:.2f}, the draw thread {st.mean(p['draw']):+.2f} ({e['draw']:.2f}), the game thread {st.mean(p['game']):+.2f} ({e['game']:.2f}); "
              f"{st.mean(p['fps']):+.1f} frames a second without them ({e['fps']:.1f}); frames over 0.1 s left out: {p['slow']['base']} with, {p['slow'][OFF]} without ({len(p['chip'])} pairs)")
        seen = views.setdefault(view, dict(eyes=[], pairs=0, chip=[], draw=[], game=[]))
        seen["eyes"].append(f"{eye['n']:02d}")
        seen["pairs"] += len(p["chip"])
        for key in ("chip", "draw", "game"):
            seen[key].append((st.mean(p[key]), e[key]))
    words = []
    for view in ("standing", "moving"):
        seen = views.get(view)
        if not seen:
            print(f"== {view}: NOT TOLD (no eye {view} with a reading in this log)")
            continue
        got = {key: sums.joined(seen[key]) for key in ("chip", "draw", "game")}
        if any(v is None for v in got.values()):
            print(f"== {view}: NOT TOLD (one pair alone, no error to be had)")
            continue
        each = [against(BAR[view], what, *got[key]) for key, what in (("chip", "the chip"), ("draw", "the draw thread"), ("game", "the game thread"))]
        word = "OVER" if any(w == "OVER" for w, _ in each) else "TOO NEAR TO CALL" if any(w == "NEAR" for w, _ in each) else "HELD"
        words.append(word)
        print(f"== SO, {view} (eye {', '.join(seen['eyes'])}; {seen['pairs']} pairs): " + ", ".join(t for _, t in each) + f" ms a frame for the woods' shadows; the bar of {BAR[view]:.1f} ms: {word}")
    shown = []
    for s in game["stills"]:
        before = [x for x in game["turns"] if x["s"] <= s["s"] + 0.05]
        # (the shadow map is filled anew within some frames of a turn, and the picture is smoothed over time: a still within a second of one may show neither)
        shown.append(f"{s['eye']:02d}-{s['n']:02d} " + ("too soon after a turn" if before and s["s"] - before[-1]["s"] < 1.0 else "without" if before and before[-1]["to"] == 0 else "with"))
    if shown:
        print("   stills (eye-number), with the woods' shadows or without: " + "; ".join(shown))
    if len(words) == 2:
        print("   (whether the row goes on is Brian's to say, with the pictures; these figures only say whether his Mac can carry it)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
