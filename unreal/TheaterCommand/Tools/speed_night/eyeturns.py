#!/usr/bin/env python3
"""eyeturns.py <log> [<second log>]: what a kind of part costs under a placed eye, read inside one launch.

A row of the ship list cannot be turned inside a launch, and two launches' frames a second differ by the Mac's heat
and by which whole refreshes of the screen a frame fell on: under some 2 ms nothing can be said of a pair. What a row
DRAWS can be hidden inside a launch: night-speed.sh's eyeturns() holds one placed eye for a minute or more, or a
few one after another (-TheaterLandEyes, its stills thinned by -TheaterLandEyesEvery) and lets the settings of -TheaterLookTime take turns
under it, the launch's own picture ("base") between every two, the other with the kind hidden by tc.Speed.ProbeHide.
This reader takes the timed windows that lie whole inside each placed eye (the log's own "placed eye NN from" and
"placed eye NN done" lines), sets each hidden window against the base windows beside it in the same eye, and says
what the kind costs there: the base's ms less the hidden picture's, with the error of the mean of its pairs. The
fight's swing and the Mac's warming fall on both alike.
A setting that takes a kind's shadows and leaves it drawn (tc.Speed.ProbeNoShade, speed-cityparts-kha) is read the same
way and told as the price of those shadows.

A setting that draws something else in a thing's place, not nothing, is named with --instead=<setting>:<its words>
(speed-fartrees-snow's old solid trees for the new leafy ones): its line then says what the launch's own picture costs
over it, and the frames a second with it. A minus there means the launch's own picture is the cheaper.

With a second log (the same launch without the row, or with it): each is read, and the difference of the two costs is
the row's own price in that view, the two errors taken together; under each eye by itself where the launches hold
several (eye for eye by its number: both launches are given the same eyes).

Run with python3 -I. Standard library only.
"""
import re, sys, statistics as st
from datetime import datetime
T = re.compile(r"^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]")
W = re.compile(r"Whole look timing: window (\d+), (.+?): ([\d.]+) frames a second \(game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms\), (\d+) frames timed, (\d+) longer")
SENT = re.compile(r"Whole look timing: sent in window (\d+), (.+?): RHI thread ([\d.]+) ms a frame, (\d+) draw calls")
FROM = re.compile(r"Land battle: placed eye (\d+) from ([\d.]+) s for (\d+) s: at ([\d.-]+), ([\d.-]+), ([\d.]+) m up, looking at ([\d.-]+), ([\d.-]+)")
DONE = re.compile(r"Land battle: placed eye (\d+) done at ([\d.]+) s")
HID = re.compile(r'Speed probe: tc\.Speed\.ProbeHide "([^"]*)" hid (\d+) parts \((\d+) copies\)')
SHADED = re.compile(r'tc\.Speed\.ProbeNoShade "([^"]*)" took the shadow of (\d+) parts \((\d+) copies\)')
HEAT = re.compile(r"Speed: the machine: heat (\w+) \((\d) of 4\)")
SETTLE = re.compile(r"-TheaterLookTimeSettle=([\d.]+)")
MEASURE = re.compile(r"-TheaterLookTimeMeasure=([\d.]+)")
ASKED = re.compile(r'-TheaterLookTime=([^\s"]+)')
WITH = re.compile(r"-TheaterR2With=([\w,]+)")


def when(m):
    return datetime(int(m[1]), int(m[2]), int(m[3]), int(m[4]), int(m[5]), int(m[6]), int(m[7]) * 1000).timestamp()


def read(path):
    """The log's placed eyes, each with the timed windows that lie whole inside it."""
    eyes, wins, hid, shaded, heat, last = [], [], [], [], "?", 0.0
    settle, measure, asked, row = 0.5, 2.0, "", ""
    for line in open(path, errors="replace"):
        if not asked and "TheaterLookTime=" in line:
            m = ASKED.search(line)
            asked = m[1] if m else ""
            m = SETTLE.search(line)
            settle = float(m[1]) if m else settle
            m = MEASURE.search(line)
            measure = float(m[1]) if m else measure
            m = WITH.search(line)
            row = m[1] if m else ""
        t = T.match(line)
        if not t:
            continue
        last = when(t)
        m = HEAT.search(line)
        if m:
            heat = m[2]
            continue
        m = FROM.search(line)
        if m:
            eyes.append(dict(n=int(m[1]), at=float(m[2]), secs=int(m[3]), where=f"at {m[4]}, {m[5]}, {m[6]} m up, looking at {m[7]}, {m[8]}", began=last, ended=None))
            continue
        m = DONE.search(line)
        if m:
            for e in eyes:
                if e["n"] == int(m[1]) and e["ended"] is None:
                    e["ended"] = last
            continue
        m = W.search(line)
        if m:
            wins.append(dict(s=last, n=int(m[1]), name=m[2], fps=float(m[3]), game=float(m[4]), draw=float(m[5]), chip=float(m[6]), frames=int(m[7]), long=int(m[8]), heat=heat))
            continue
        m = SENT.search(line)
        if m and wins and wins[-1]["n"] == int(m[1]):
            wins[-1]["rhi"], wins[-1]["calls"] = float(m[3]), int(m[4])
            continue
        m = SHADED.search(line)
        if m and m[1]:
            shaded.append(dict(s=last, kinds=m[1], parts=int(m[2]), copies=int(m[3])))
        m = HID.search(line)
        if m and m[1]:
            hid.append(dict(s=last, kinds=m[1], parts=int(m[2]), copies=int(m[3])))
    for e in eyes:
        end = e["ended"] if e["ended"] is not None else last
        # (a window's line is written as its measure ends; its setting was laid a settle and a measure before)
        e["wins"] = [w for w in wins if w["s"] - settle - measure >= e["began"] - 0.05 and w["s"] <= end + 0.05]
        e["hid"] = [h for h in hid if e["began"] <= h["s"] <= end + 0.05]
        e["shaded"] = [h for h in shaded if e["began"] <= h["s"] <= end + 0.05]
        e["cut"] = e["ended"] is None
    return dict(path=path, eyes=eyes, windows=len(wins), asked=asked, row=row, settle=settle, measure=measure)


def short(kinds):
    """A long list of kinds by its first two and its length: the line it stands in is read cut at 260 letters."""
    each = kinds.split("+")
    return kinds if len(kinds) <= 48 else f"{each[0]}+{each[1]}+... ({len(each)} kinds)"


def cost(eye):
    """Each setting but the base against the base windows beside it: (name, pairs, mean ms the base is over it, error of that mean, ...)."""
    wins = eye["wins"]
    if not wins:
        return "base", []
    base = "base" if any(w["name"] == "base" for w in wins) else wins[0]["name"]
    found = []
    for name in sorted(set(w["name"] for w in wins) - {base}):
        chip, fps, rhi, calls, mine = [], [], [], [], []
        for i, w in enumerate(wins):
            if w["name"] != name:
                continue
            mine.append(w)
            near = [x for x in (wins[i - 1] if i > 0 else None, wins[i + 1] if i + 1 < len(wins) else None) if x and x["name"] == base]
            if not near:
                continue
            chip.append(st.mean(x["chip"] for x in near) - w["chip"])
            fps.append(w["fps"] - st.mean(x["fps"] for x in near))
            if "rhi" in w and all("rhi" in x for x in near):
                rhi.append(st.mean(x["rhi"] for x in near) - w["rhi"])
                calls.append(st.mean(x["calls"] for x in near) - w["calls"])
        err = st.stdev(chip) / len(chip) ** 0.5 if len(chip) > 1 else float("nan")
        # (frames a second are whole refreshes of the screen counted over a window: their own error, for a bar set in frames a second)
        ferr = st.stdev(fps) / len(fps) ** 0.5 if len(fps) > 1 else float("nan")
        found.append(dict(name=name, wins=mine, chip=chip, fps=fps, rhi=rhi, calls=calls, mean=st.mean(chip) if chip else float("nan"), err=err, ferr=ferr))
    return base, found


def tell(run, instead=None):
    """Prints one log's reading; returns each eye's first costed setting by the eye's number (for a pair of logs)."""
    instead = instead or {}
    name = run["path"].rsplit("/", 1)[-1]
    row = f" with {run['row']}" if run["row"] else ", the game as built"
    print(f"== {name}{row}: {len(run['eyes'])} placed eyes, {run['windows']} timed windows in the whole run (settled {run['settle']:g} s, measured {run['measure']:g} s); asked: {run['asked'] or 'nothing'}")
    first = {}
    if not run["eyes"]:
        print("   NO PLACED EYE in this log: nothing to read (the launch needs -TheaterLandEyes)")
    for e in run["eyes"]:
        wins = e["wins"]
        heats = sorted(set(w["heat"] for w in wins))
        print(f"   eye {e['n']:02d}, from {e['at']:.0f} s of battle for {e['secs']} s ({e['where']}): {len(wins)} windows whole inside it"
              + (f", heat {heats[0]}" + (f" to {heats[-1]}" if len(heats) > 1 else "") + " of 4" if heats and heats != ["?"] else "")
              + ("; THE EYE WAS CUT SHORT (no 'done' line: the run ended under it)" if e["cut"] else ""))
        if not wins:
            continue
        base, found = cost(e)
        b = [w for w in wins if w["name"] == base]
        if b:
            sent = [w for w in b if "rhi" in w]
            print(f"      {base:<10} {len(b):>2} windows: {st.mean(w['fps'] for w in b):>5.1f} frames a second, graphics chip {st.mean(w['chip'] for w in b):>5.2f} ms (game {st.mean(w['game'] for w in b):.1f}, draw {st.mean(w['draw'] for w in b):.1f})"
                  + (f"; RHI thread {st.mean(w['rhi'] for w in sent):.2f} ms, {st.mean(w['calls'] for w in sent):.0f} draw calls" if sent else ""))
        most = max((h["parts"] for h in e["hid"]), default=0)
        kinds = e["hid"][-1]["kinds"] if e["hid"] else ""
        # (a setting that takes a kind's shadows and leaves it drawn, tc.Speed.ProbeNoShade: told as that, by its own words in the launch)
        sets = dict(part.split(":", 1) for part in run["asked"].split("|") if ":" in part)
        for f in found:
            mine = f["wins"]
            line = f"      {f['name']:<10} {len(mine):>2} windows: {st.mean(w['fps'] for w in mine):>5.1f} frames a second, graphics chip {st.mean(w['chip'] for w in mine):>5.2f} ms"
            if f["chip"]:
                line += f"; the base beside it is {f['mean']:+.2f} ms over it (each: {' '.join(f'{d:+.1f}' for d in f['chip'])})"
                if f["rhi"]:
                    line += f", RHI thread {st.mean(f['rhi']):+.2f} ms, {st.mean(f['calls']):+.0f} draw calls"
            else:
                line += "; no base window beside it"
            print(line)
            # (several settings that hide, speed-tornbill-pro: each told by its own kinds, and by what the probe found of them)
            own = sets.get(f["name"], "")
            mine_kinds, mine_most = kinds, most
            if own.count("tc.Speed.ProbeHide=") and sum("tc.Speed.ProbeHide=" in v for v in sets.values()) > 1:
                mine_kinds = own.split("tc.Speed.ProbeHide=", 1)[1].split(",")[0]
                mine_most = max((h["parts"] for h in e["hid"] if h["kinds"] == mine_kinds), default=0)
                if mine_most == 0:
                    print(f'      NOTHING OF {mine_kinds} WAS HIDDEN (the probe found no part of that name in the world): no reading of it')
            elif own and "tc.Speed.ProbeHide=" not in own:
                mine_kinds, mine_most = "", 0  # (a switch of the game's own between settings that hide)
            if f["chip"] and not (mine_kinds and mine_most == 0):
                give = f", give or take {f['err']:.2f}" if f["err"] == f["err"] else " (one pair: no error to give)"
                fgive = f", give or take {f['ferr']:.1f}" if f["ferr"] == f["ferr"] else ""
                what = f'what tc.Speed.ProbeHide "{short(mine_kinds)}" hides ({mine_most} parts at the most)' if mine_kinds else f'what "{f["name"]}" leaves out'
                costs, it = "costs", "without it"
                if "tc.Speed.ProbeNoShade=" in own and "tc.Speed.ProbeHide=" not in own:
                    took = max((h["parts"] for h in e["shaded"]), default=0)
                    what = f'the shadows of what tc.Speed.ProbeNoShade "{short(own.split("tc.Speed.ProbeNoShade=", 1)[1].split(",")[0])}" names ({took} parts at the most)'
                    costs, it = "cost", "without them"
                over = ""
                if f["name"] in instead:
                    what, over, it = "the launch's own picture", f" over {instead[f['name']]}", "with those"
                print(f"      SO {what} {costs} {f['mean']:+.2f} ms of the chip a frame{over} in this view{give} ({len(f['chip'])} pairs; {st.mean(f['fps']):+.1f} frames a second {it}{fgive})")
                first.setdefault(e["n"], f)
        if kinds and most == 0:
            print("      NOTHING WAS HIDDEN (the probe found no part of that name in the world): no reading")
        elif not e["hid"] and "ProbeHide" in run["asked"]:
            print("      (no 'Speed probe:' line inside the eye: a game without the probe, or its lines were not logged; the reading stands only if the stills show the kind gone)")
    return first


def main():
    logs = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not logs:
        print(__doc__)
        return 2
    instead = dict(a.split("=", 1)[1].split(":", 1) for a in sys.argv[1:] if a.startswith("--instead=") and ":" in a)
    runs = [read(p) for p in logs[:2]]
    costs = [tell(r, instead) for r in runs]
    both = sorted(set(costs[0]) & set(costs[1])) if len(runs) == 2 else []
    several = any(len(r["eyes"]) > 1 for r in runs)
    for n in both:
        a, b = costs[0][n], costs[1][n]
        if a["err"] == a["err"] and b["err"] == b["err"]:
            err = (a["err"] ** 2 + b["err"] ** 2) ** 0.5
            give = f", give or take {err:.2f}"
        else:
            give = ""
        names = [r["row"] or "as built" for r in runs]
        under = f" UNDER EYE {n:02d}" if several else ""
        print(f"== THE DIFFERENCE{under}: {names[0]} {a['mean']:+.2f} ms, {names[1]} {b['mean']:+.2f} ms: the first costs {a['mean'] - b['mean']:+.2f} ms of the chip a frame more than the second in this view{give}")
    if both:
        print("   (under two errors it is no price at all; a view the kind fills more would cost more: this is one eye)" if not several
              else "   (under two errors it is no price at all; each is one view: one the kind fills more would cost more)")
    if len(runs) == 2 and several:
        for k, r in enumerate(runs):
            lone = sorted(set(costs[k]) - set(both))
            if lone:
                print(f"   (eye {', '.join(f'{n:02d}' for n in lone)} has a reading in {r['path'].rsplit('/', 1)[-1]} alone: no difference there)")
    if len(runs) == 2 and not both:
        print("== THE DIFFERENCE: not to be had, one of the two logs has no costed setting inside a placed eye")
    return 0


if __name__ == "__main__":
    sys.exit(main())
