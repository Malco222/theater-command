#!/usr/bin/env python3
"""fallpair.py <log of the cut fall> [<log of the whole fall>]: what rain or snow that holds only the drops that show saves.

The thread "Improve graphics while cutting waste" (25 December 2026) made a layer of falling rain or snow hold only
the drops the battle's strength can show (29,867 of 66,231 in the lightest rain, 31,917 of 90,938 in the lightest
snow); before, every drop was sent to the chip each frame and the chip folded the unseen ones to a point. There is
no switch: "-TheaterLandFallWhole" on the command line makes the layers whole again, so the pair is two launches,
and two launches differ by the Mac's heat by more than the few hundredths of a millisecond this can save.

So night-speed.sh's fallturns() hides the whole fall in turns inside EACH launch (tc.Speed.ProbeHide=WeatherFall_,
the layers' own names) under one placed eye held long. Each launch then tells what its fall costs, the heat left out,
and the saving is the whole fall's cost less the cut fall's: the drops that show are the same in both, so what is
left is the arithmetic of the points nobody sees. It is the difference of two small figures, each with its own error:
under twice the joined error it is "nothing to be seen", which is what the graphics thread expects ("expect little").

NO READING where a log has no line of the fall's meshes, where nothing was hidden, where the launch without the word
holds every drop (a downpour, or a game without the cut), where the launch with the word is not whole, or where the
two launches are not the same fall.

Run with python3 -I. Standard library only; the placed eyes are read with eyeturns.py and the sums are plainmen.py's,
which both lie beside it.
"""
import importlib.util
import os
import re
import statistics as st
import sys

TURN = "hidden"
FALL = re.compile(r"Land battle: (rain|snow) at ([\d.]+), wind .*?(\d+) showing in all; the meshes hold (\d+) of (\d+) drops \(made for a strength up to ([\d.]+)(, whole)?\)")
NONE = re.compile(r"Land battle: rain and snow seen falling (off|\(-TheaterLandFalling\): [^;]*$)")
WORD = "-TheaterLandFallWhole"


def beside(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(os.path.dirname(os.path.abspath(__file__)), name + ".py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def said(path):
    """The fall's own line (the last one: a strength that rose makes the meshes again), whether the launch had the word, and whether none fell."""
    fall, word, none, made = None, False, None, 0
    for line in open(path, errors="replace"):
        if WORD in line and ("ommand line" in line or "ommandline" in line.lower()):
            word = True
        m = FALL.search(line)
        if m:
            fall = dict(kind=m[1], strength=float(m[2]), showing=int(m[3]), held=int(m[4]), drops=int(m[5]), upto=float(m[6]), whole=bool(m[7]))
            made += 1
            continue
        m = NONE.search(line.rstrip())
        if m:
            none = line.rstrip().split("Land battle: ", 1)[1][:150]
    return dict(fall=fall, word=word, none=none, made=made)


def one(path, turns, sums):
    """One launch: what its fall costs the chip and the threads under its eyes, as (mean, error), or None with why not."""
    run = turns.read(path)
    name = run["path"].rsplit("/", 1)[-1]
    game = said(path)
    fall = game["fall"]
    if not fall:
        print(f"   {name}: NO READING: no line of the fall's meshes (\"the meshes hold N of M drops\")" + (f"; the game: \"{game['none']}\"" if game["none"] else ": a game without the cut, or no rain or snow fell"))
        return None
    cut = fall["held"] < fall["drops"]
    print(f"   {name}: {fall['kind']} at {fall['strength']:.2f}: the meshes hold {fall['held']:,} of {fall['drops']:,} drops ({'whole' if fall['whole'] else 'cut'}, made for a strength up to {fall['upto']:.2f}; "
          f"{fall['showing']:,} show), so {4 * (fall['drops'] - fall['held']):,} points fewer a frame than whole" + (f"; THE MESHES WERE MADE {game['made']} TIMES (the strength rose in the battle)" if game["made"] > 1 else ""))
    if not run["eyes"] or f"{TURN}:tc.Speed.ProbeHide=WeatherFall_" not in run["asked"]:
        print("      NO READING: " + ("no placed eye in this log" if not run["eyes"] else f'the launch did not hide the fall in turns (asked: {run["asked"] or "nothing"})'))
        return None
    found = []
    for eye in run["eyes"]:
        p = sums.pairs(eye)
        p["eye"] = eye
        found.append(p)
    err = {key: sums.swing(found, key) for key in ("chip", "game", "draw")}
    means = dict(chip=[], game=[], draw=[])
    for p in found:
        eye = p["eye"]
        most = max((h["parts"] for h in eye["hid"]), default=0)
        n = len(p["chip"])
        head = f"      eye {eye['n']:02d}, from battle second {eye['at']:.0f} for {eye['secs']} s ({eye['where']})" + ("; CUT SHORT" if eye["cut"] else "")
        if not eye["hid"] or most <= 0:
            print(head + ": NOTHING WAS HIDDEN (" + ("the probe found no part named WeatherFall_" if eye["hid"] else "no 'Speed probe:' line inside the eye: a game without the probe") + "): no reading")
            continue
        if not n:
            print(head + ": no window with the fall hidden between two of the launch's own")
            continue
        e = {key: sums.error(err[key], len(p[key])) for key in err}
        mean = {key: st.mean(p[key]) for key in err}
        base = [w for w in eye["wins"] if w["name"] == "base"]
        print(head + f": {st.mean(w['fps'] for w in base):.1f} frames a second with the fall, chip {st.mean(w['chip'] for w in base):.1f} ms; the probe hid {most} parts")
        print(f"         the fall costs the chip {mean['chip']:+.2f} ms a frame, give or take {e['chip']:.2f} ({n} pairs); the game thread {mean['game']:+.2f} ({e['game']:.2f}), the draw thread {mean['draw']:+.2f} ({e['draw']:.2f})"
              + (f"; RHI thread {st.mean(p['rhi']):+.2f}, {st.mean(p['calls']):+.0f} draw calls" if p["rhi"] else ""))
        for key in means:
            means[key].append((mean[key], e[key]))
    if not means["chip"]:
        return None
    joined = {key: sums.joined(means[key]) for key in means}
    if joined["chip"] is None:
        print("      one pair alone, no error to be had: a hint, no reading")
        return None
    return dict(name=name, fall=fall, word=game["word"], cut=cut, **joined)


def main():
    logs = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not logs:
        print(__doc__)
        return 2
    turns, sums = beside("eyeturns"), beside("plainmen")
    sums.TURN = TURN   # (plainmen.py's pairs() sets the windows of that name against the launch's own beside them)
    print("== WHAT THE FALLING DROPS COST, THEIR MESHES CUT TO THE DROPS THAT SHOW AND WHOLE, ms a frame (in each launch the fall is hidden in turns, so the heat between two launches is in neither figure)")
    got = [one(path, turns, sums) for path in logs[:2]]
    if len(logs) < 2:
        print("== ONE LAUNCH ALONE: its fall's own cost stands above; the saving wants the other launch beside it (python3 -I fallpair.py <cut> <whole>)" if got[0]
              else "== NO READING from this launch")
        return 0
    if got[0] is None or got[1] is None:
        print("== NO READING: " + ("neither launch" if got[0] is None and got[1] is None else "the launch without the word" if got[0] is None else "the launch with -TheaterLandFallWhole") + " tells what its fall costs")
        return 0
    a, b = got
    if (a["fall"]["kind"], a["fall"]["strength"], a["fall"]["drops"]) != (b["fall"]["kind"], b["fall"]["strength"], b["fall"]["drops"]):
        print(f"== NO READING: THE TWO LAUNCHES ARE NOT THE SAME FALL ({a['fall']['kind']} at {a['fall']['strength']:.2f} of {a['fall']['drops']:,} drops, and {b['fall']['kind']} at {b['fall']['strength']:.2f} of {b['fall']['drops']:,})")
        return 0
    if not a["cut"]:
        print(f"== NO READING: THE CUT IS NOT AT WORK in the launch without the word: its meshes hold all {a['fall']['drops']:,} drops (a downpour shows every drop; or a game without the cut"
              + ("; or the launch had the word after all" if a["word"] or a["fall"]["whole"] else "") + ")")
        return 0
    if b["cut"] or not b["fall"]["whole"]:
        print(f"== NO READING: THE LAUNCH WITH {WORD} IS NOT WHOLE: its meshes hold {b['fall']['held']:,} of {b['fall']['drops']:,} drops (the word was not taken)")
        return 0
    saves = b["chip"][0] - a["chip"][0]
    err = (a["chip"][1] ** 2 + b["chip"][1] ** 2) ** 0.5
    fewer = 4 * (a["fall"]["drops"] - a["fall"]["held"])
    if saves > 2 * err:
        so = f"A SAVING TO BE SEEN, of the arithmetic of {fewer:,} points a frame nobody sees"
    elif -saves > 2 * err:
        so = "THE CUT FALL COSTS MORE THAN THE WHOLE ONE, which nothing in it explains: fly the pair again before it is believed"
    else:
        so = f"nothing to be seen over twice its error (little was expected: {fewer:,} points fewer a frame, no dots saved); the cut costs nothing either"
    print(f"== SO the cut saves {saves:+.2f} ms of the chip a frame, give or take {err:.2f} (the whole {a['fall']['kind']}'s cost {b['chip'][0]:+.2f}, give or take {b['chip'][1]:.2f}, less the cut's {a['chip'][0]:+.2f}, give or take {a['chip'][1]:.2f}): {so}")
    threads = "; ".join(f"the {what} thread {b[key][0] - a[key][0]:+.2f} ({(a[key][1] ** 2 + b[key][1] ** 2) ** 0.5:.2f})" for what, key in (("game", "game"), ("draw", "draw")) if a[key] and b[key])
    print(f"   (the same difference on the threads: {threads}. The pictures are not this piece's: the same streaks or flakes in the same places want a held clock, the graphics thread's own pair of stills; "
          "the stills here only show that drops fall in both, as dense near and far)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
