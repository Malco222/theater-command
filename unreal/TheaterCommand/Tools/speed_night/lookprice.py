#!/usr/bin/env python3
"""lookprice.py <log with the looks> [<log without them>]: what each new look of a land battle costs, one by one.

A pair of flights, "every new look in" and "every new look out", says that the looks together are too dear and not
which of them is; and two flights' frames a second differ by the fanless Mac's heat. night-speed.sh's looksturns()
flies Vinnitsa under three placed eyes (the general's height over the river, the standing corn, low on the bank by the
bridge) and hides in turns what each look draws (tc.Speed.ProbeHide): the ground, the grass, the sky, the river, the walls, the
tracks. Each is read against the launch's own picture just before and after it, so heat and fight fall on both alike.
The second launch hides the same parts with those rows off: today's ground, grass, sky. What a part costs with its look
less what it costs without is the look's own price.

A part that is not there in the launch without (a river painted on the ground has no water to hide) costs nothing there.
A part not there yet (tracks before a tank has passed) is not counted for those windows. The error of every price comes from
how far all the turns of a launch swing round their own means: three pairs of one part alone may lie close by luck. A
price under twice its error is none. The two launches must fly one after the other at the same heat: a hot chip runs slower and makes every part dearer.
Not told: the looks that no part of the picture carries by itself or that this place has not (openshot, hours, trenches,
longshadows, which are laid only in the general's own view, shell bursts, rain and snow, city, desert and rice).

--views="first eye's name|second eye's name" names the eyes of another flight than Vinnitsa's three (night-speed.sh's
cornturns(): the thick grass alone, low in Prokhorovka's standing corn, where the graphics thread's count of 25 December
found its see-through cards heaviest).

Run with python3 -I. Standard library only; reads the placed eyes with eyeturns.py, which lies beside it.
"""
import importlib.util
import os
import statistics as st
import sys

# (each turn of the flight by its name, the row whose parts it hides, and what that is in plain words)
LOOKS = {"ground": ("fieldrows", "crop rows, furrows and wheel tracks on the ground"), "grass": ("thickgrass", "thick grass and standing corn"),
         "sky": ("filmsky", "the film sky"), "river": ("riverwater", "rivers of real water, with their reeds"),
         "walls": ("wallwork", "stone, plaster and wood"), "tracks": ("trackprints", "real tank tracks")}
VIEWS = {0: "the general's height", 1: "in the standing corn", 2: "low on the river bank"}


def eyeturns():
    spec = importlib.util.spec_from_file_location("eyeturns", os.path.join(os.path.dirname(os.path.abspath(__file__)), "eyeturns.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def hides(asked):
    """Each turn's name with the kinds it hides, from the launch's own words."""
    found = {}
    for part in asked.split("|"):
        name, _, sets = part.partition(":")
        for one in sets.split(","):
            if one.startswith("tc.Speed.ProbeHide="):
                found[name] = one.split("=", 1)[1]
    return found


def price(run, eye):
    """Each turn of one eye: its pairs (the base beside it less it, ms of the chip), the mean, its error, and whether its parts were there."""
    wins, asked = eye["wins"], hides(run["asked"])
    out = {}
    for name, kinds in asked.items():
        pairs, gone = [], 0
        for i, w in enumerate(wins):
            if w["name"] != name:
                continue
            # (the probe's own line stands between the end of the window before and the end of this one)
            began = w["s"] - run["settle"] - run["measure"] - 0.4
            laid = [h for h in eye["hid"] if h["kinds"] == kinds and began <= h["s"] <= w["s"]]
            if laid and laid[-1]["parts"] == 0:
                gone += 1
                continue
            near = [x for x in (wins[i - 1] if i else None, wins[i + 1] if i + 1 < len(wins) else None) if x and x["name"] == "base"]
            if near:
                pairs.append(st.mean(x["chip"] for x in near) - w["chip"])
        out[name] = dict(pairs=pairs, mean=st.mean(pairs) if pairs else 0.0, err=0.0, none=not pairs and gone > 0, unread=not pairs and not gone)
    return out


def prices(run):
    """Every eye's turns by its number, each with the error that the whole launch's swing gives it."""
    eyes = {e["n"]: price(run, e) for e in run["eyes"]}
    turns = [p for e in eyes.values() for p in e.values()]
    spare = sum(len(p["pairs"]) - 1 for p in turns if p["pairs"])
    swing = (sum((d - p["mean"]) ** 2 for p in turns for d in p["pairs"]) / spare) ** 0.5 if spare > 0 else float("nan")
    for p in turns:
        p["err"] = swing / len(p["pairs"]) ** 0.5 if p["pairs"] else 0.0
    return eyes


def number(p):
    if p["none"]:
        return "not there"
    if p["unread"]:
        return "not read"
    return f"{p['mean']:.2f}+-{p['err']:.2f}"


def base(eye):
    b = [w for w in eye["wins"] if w["name"] == "base"]
    return (st.mean(w["chip"] for w in b), st.mean(w["fps"] for w in b), len(b)) if b else (float("nan"), float("nan"), 0)


def heats(eye):
    found = sorted(set(w["heat"] for w in eye["wins"]))
    return "?" if not found or found == ["?"] else found[0] + (f" to {found[-1]}" if len(found) > 1 else "")


def main():
    logs = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not logs:
        print(__doc__)
        return 2
    for a in sys.argv[1:]:
        if a.startswith("--views="):
            VIEWS.clear()
            VIEWS.update(enumerate(v.strip() for v in a.split("=", 1)[1].split("|") if v.strip()))
    read = eyeturns().read
    runs = [read(p) for p in logs[:2]]
    for r in runs:
        if not r["eyes"] or not hides(r["asked"]):
            print(f"== {r['path'].rsplit('/', 1)[-1]}: NO READING: " + ("no placed eye in this log" if not r["eyes"] else "the launch hid nothing in turns"))
            return 0
    pair = len(runs) == 2
    told = [prices(r) for r in runs]
    print("== WHAT EACH NEW LOOK COSTS A LAND BATTLE, ms of the graphics chip a frame" + ("" if pair else " (ONE LAUNCH ALONE: what each part costs at all, today's ground, grass and sky counted in: the most its look can cost)"))
    worst, saved, read = {}, {}, 0
    for eye in runs[0]["eyes"]:
        other = next((e for e in runs[1]["eyes"] if e["n"] == eye["n"]), None) if pair else None
        chip, fps, n = base(eye)
        line = f"   {VIEWS.get(eye['n'], 'eye %02d' % eye['n'])} (eye {eye['n']:02d}): with the looks {chip:.1f} ms, {fps:.1f} frames a second, heat {heats(eye)}, {n} windows"
        if other:
            c2, f2, n2 = base(other)
            line += f"; without them {c2:.1f} ms, {f2:.1f}, heat {heats(other)}, {n2} windows"
        print(line + ("; CUT SHORT" if eye["cut"] or (other and other["cut"]) else ""))
        if other and heats(eye) != heats(other):
            print("      NOT AT THE SAME HEAT: a hotter chip is slower and makes every part dearer, so a small price below may be the heat's: fly the pair again after a rest, or go by the large ones only")
        if pair and not other:
            print("      no such eye in the second log: no price here")
            continue
        a, b = told[0][eye["n"]], told[1][eye["n"]] if other else {}
        for name, p in a.items():
            row, plain = LOOKS.get(name, (name, name))
            q = b.get(name)
            if p["none"] or p["unread"] or (pair and (not q or q["unread"])):
                why = "its parts are not in this view's world with the looks on (the row off, or nothing of it here)" if p["none"] else "no window of it between two of the launch's own"
                print(f"      {name:<7} {row:<11} NOT TOLD: {why}")
                continue
            read += 1
            mean = p["mean"] - (q["mean"] if q else 0.0)
            err = (p["err"] ** 2 + (q["err"] if q else 0.0) ** 2) ** 0.5
            sure = err == err and mean > 2 * err
            said = "at the most" if not pair else "A PRICE" if sure else "cheaper than today's" if err == err and -mean > 2 * err else "no price to be seen" if err == err else "no error to be had: a hint"
            print(f"      {name:<7} {row:<11} {mean:+.2f} give or take {err:.2f}  {said}" + (f"  (with {number(p)}, without {number(q)}; {len(p['pairs'])} and {len(q['pairs'])} pairs)" if q else f"  ({len(p['pairs'])} pairs)"))
            if sure and pair:
                worst.setdefault(eye["n"], []).append((mean, row, plain))
            elif pair and err == err and -mean > 2 * err:
                saved[eye["n"]] = saved.get(eye["n"], 0.0) - mean # (a look cheaper than what it takes the place of pays for part of the others)
    if not pair:
        return 0
    for n, found in worst.items():
        eye = next(e for e in runs[0]["eyes"] if e["n"] == n)
        chip = base(eye)[0]
        # (the bar of the night's pairs, 2 frames a second, in ms of this view's own frame)
        bar = 1000.0 / (1000.0 / chip - 2.0) - chip if chip < 500 else float("nan")
        found.sort(reverse=True)
        total, off = sum(f[0] for f in found) - saved.get(n, 0.0), []
        for mean, row, _ in found:
            if total <= bar:
                break
            off.append(row)
            total -= mean
        print(f"== {VIEWS.get(n, 'eye %02d' % n).upper()}, DEAREST FIRST: " + ", ".join(f"{row} {mean:.1f} ms ({plain})" for mean, row, plain in found))
        print(f"   2 frames a second are {bar:.1f} ms at this view's {chip:.1f}. " + (f"The looks priced here stay within that together ({max(total, 0.0):.1f} ms{', what a cheaper one saves taken off' if n in saved else ''})." if not off else f"The fewest to take off so that the rest stays within it: {', '.join(off)} (leaves {max(total, 0.0):.1f} ms)."))
    if not read:
        print("== NOTHING TOLD: no look's parts were found under any eye of these flights, so there is no price, dear or cheap")
    elif not worst:
        asked = len(hides(runs[0]["asked"]))
        print("== NO LOOK HAS A PRICE TO BE SEEN in any of the views: " + ("a slow pair of flights was not slow for one of these six" if asked == 6 else "this look costs nothing that these flights can tell from what it takes the place of" if asked == 1 else f"a slow pair of flights was not slow for one of these {asked}"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
