#!/usr/bin/env python3
"""grandprice.py [--worst | --fires] <log>: what the war on the skyline and the smoke over a long fight cost a land battle, view by view.

The thread "Make land battles grand and epic" (25 December 2026) draws two new things in a land battle: the war beyond
the field's edge (row farfront: smoke columns, far barrages and gun flashes, one mesh "LandFarWar") and the smoke of
shells, guns and burning tanks gathered in banks (row battlesmoke, one mesh "LandBanks"). The speed thread's budget
for both together is 0.4 ms of the graphics chip a frame in the general's view and 0.6 ms in the film's. Two flights,
with and without, cannot tell so little: under some 2 ms two launches differ by the fanless Mac's heat alone.

night-speed.sh's grandwar() flies Prokhorovka's live battle with both rows on under placed eyes and hides each mesh
in turns, and both (tc.Speed.ProbeHide), the launch's own picture between every two. This reader sets each hidden
window against the launch's own picture just before and after it, in each eye by itself, so the heat and the fight
fall on both alike: what the far war costs there, what the smoke banks cost, and both together against the budget of
that view (an eye 30 m up or more is the general's, a lower one the film's). WITHIN where the price and twice its
error stay under the budget, OVER where the price less twice its error is above it, NOT TO BE TOLD between. The error
comes from how far all the turns of the launch swing round their own means (lookprice.py's way).

One eye has about five turns of each, which tells 0.4 ms only on a quiet chip. So the last lines take a view's eyes
together (the general's two, the film's two), each by the weight of its turns: the price over the whole fight, with
an error about half an eye's. A view is OVER where its eyes together are, or where one eye alone is for sure.

--worst: the log is speed-grandworst-pro's, the same battle under eyes that stand where the two looks cover most of
the picture (the land thread's count, taken again on 26 December in the fight with the game's own rules: 105 to 116 %
of it, coat over coat, where the field's mean is 23 to 30 %). The reading is the same and so are the budgets, which should hold there too; the words say that OVER there
alone is the land thread's to cure by thinner smoke near the lens, and no word against the rows.

--fires: the log is speed-grandfires-pro's, the same battle under eyes that stand round its burning fields (row fieldfires,
26 December 2026: ripe wheat and dry grass that catch fire round burning tanks; the flames and their smoke one mesh
"LandFieldFires", the black ground a mesh "LandBurnt" for each 32 m that has burned). The turns there hide the flames and
smoke, the black ground, and those together with the other two looks' meshes: the same two budgets are for all of them.
The reader says how far from the point looked at the nearest field burned and when it was lit. An eye with none within
FAR metres prices no fire and is left out of the verdict; a launch in which no eye had one is NO READING. It adds what
the game's own thread spent on the fires while each eye stood (the job LandFields of the speed log), which no turn hides.

The eyes were placed by that battle fought in the cloud with the rules the game shipped on 26 December (it ends at
second 231). A Mac whose rules end it sooner leaves the last eye waiting for a clock that stands still 8 s after the
end; the reader says so, for that eye then looks at a field at rest and the launch is stopped by its limit.

Not told: the haze that battlesmoke thickens (the same fog pass, no mesh), the grand opening and the film's big shots
(a camera's path, nothing drawn).

Run with python3 -I. Standard library only; reads with lookprice.py and eyeturns.py, which lie beside it.
"""
import importlib.util
import os
import re
import sys

PARTS = {"far": ("farfront", "the war on the skyline"), "banks": ("battlesmoke", "the smoke over the fight"), "both": ("both rows", "the two together"),
         "fires": ("fieldfires", "the flames and smoke of burning fields"), "burnt": ("fieldfires", "the black ground they leave"),
         "all": ("all three", "skyline, smoke, fires and black ground together")}
GENERAL, FILM = 0.4, 0.6   # (ms of the chip a frame: the speed thread's budget for the rows together, by the view)
HIGH = 30.0                # (m over the ground: from there up an eye is counted as the general's view)
UP = re.compile(r", ([\d.]+) m up")
LAID = re.compile(r'Land battle look: the war beyond the field \("farfront"\) (\w+), (\d+) pieces, its size ([\d.]+); the smoke over the fight \("battlesmoke"\) (\w+)')
MISSING = "Land battle look: M_LandVeil is missing"
FAR = 120.0                # (m from the point looked at to where a field was lit: farther, and the eye prices no fire)
BURNS = 'Land battle look: ripe corn and dry grass can catch fire ("fieldfires")'
CAUGHT = re.compile(r"Land battle look: a field has caught fire at (-?[\d.]+), (-?[\d.]+) \(([\d.]+) s of the battle")
LOOKED = re.compile(r"looking at (-?[\d.]+), (-?[\d.]+)")
OVER = re.compile(r"Land battle \(live\): over at ([\d.]+) s")
OWN = re.compile(r"Speed: ms a frame \(jobs inside others are counted in both\): .*?\bLandFields ([\d.]+) \(worst ([\d.]+)\)")


def beside(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(os.path.dirname(os.path.abspath(__file__)), name + ".py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def said(path):
    """What the game says it laid, from its own line; None without one."""
    laid, missing = None, False
    for line in open(path, errors="replace"):
        if MISSING in line:
            missing = True
        m = LAID.search(line)
        if m and laid is None:
            laid = dict(far=m[1] == "laid", pieces=int(m[2]), size=float(m[3]), banks=m[4] == "on")
    return laid, missing


def burning(path):
    """The fields that caught fire, (x, y, battle second) each; None in a game or a launch without the row."""
    lit, on = [], False
    for line in open(path, errors="replace"):
        on = on or BURNS in line
        m = CAUGHT.search(line)
        if m:
            lit.append((float(m[1]), float(m[2]), float(m[3])))
    return lit if on else None


def fought(path):
    """The battle second the fight was over at, None in a launch that quit after its last eye with the fight still on."""
    for line in open(path, errors="replace"):
        m = OVER.search(line)
        if m:
            return float(m[1])
    return None


def nearest(eye, lit):
    """The field on fire nearest to what an eye looks at, of those lit before it was done: (metres, second), None without one."""
    at = LOOKED.search(eye["where"])
    found = [(((x - float(at[1])) ** 2 + (y - float(at[2])) ** 2) ** 0.5, s) for x, y, s in lit if s < eye["at"] + eye["secs"] - 10] if at else []
    return min(found) if found else None


def own(path, turns, eyes):
    """The game thread's own ms for the burning fields while each eye stood, by its number: (mean, worst frame)."""
    told = {e["n"]: [] for e in eyes}
    for line in open(path, errors="replace"):
        m, t = OWN.search(line), turns.T.match(line)
        if not m or not t:
            continue
        for e in eyes:
            # (a report speaks for the five seconds before it)
            if e["began"] + 5 <= turns.when(t) <= (e["ended"] or float("inf")):
                told[e["n"]].append((float(m[1]), float(m[2])))
    return {n: (sum(a for a, _ in v) / len(v), max(b for _, b in v)) for n, v in told.items() if v}


def together(turns):
    """The meshes' price in one view: the turn that hides them all, or else the two single turns added."""
    both = turns.get("all") or turns.get("both")
    if both and both["pairs"]:
        return both["mean"], both["err"], "hidden together"
    far, banks = turns.get("far"), turns.get("banks")
    if far and banks and far["pairs"] and banks["pairs"]:
        return far["mean"] + banks["mean"], (far["err"] ** 2 + banks["err"] ** 2) ** 0.5, "the two added"
    return None


def joined(found):
    """Some eyes' prices as one: each by the weight its error gives it (the more turns, the more weight)."""
    found = [(m, e) for m, e in found if e == e and e > 0]
    if not found:
        return None
    weight = sum(1 / e ** 2 for _, e in found)
    return sum(m / e ** 2 for m, e in found) / weight, weight ** -0.5


def judged(mean, err, budget):
    return "WITHIN" if mean + 2 * err <= budget else "OVER" if mean - 2 * err > budget else "NOT TO BE TOLD against"


def main():
    logs = [a for a in sys.argv[1:] if not a.startswith("--")]
    worst, fires = "--worst" in sys.argv[1:], "--fires" in sys.argv[1:]
    if not logs:
        print(__doc__)
        return 2
    look = beside("lookprice")
    eyes_ = look.eyeturns()
    run = eyes_.read(logs[0])
    name = run["path"].rsplit("/", 1)[-1]
    laid, missing = said(logs[0])
    if missing:
        print(f"== {name}: M_LandVeil IS MISSING on this Mac (Tools/build_content.sh makes it): neither look was drawn, NO READING")
        return 0
    if laid is None:
        print(f"== {name}: NO READING: the game has no line \"Land battle look: the war beyond the field\" (a game without the two rows, or no land battle opened)")
        return 0
    if not laid["far"] and not laid["banks"]:
        print(f"== {name}: NEITHER ROW WAS ON (the game says farfront off, battlesmoke off: -TheaterR2With did not hold): NO READING")
        return 0
    if not run["eyes"] or not look.hides(run["asked"]):
        print(f"== {name}: NO READING: " + ("no placed eye in this log" if not run["eyes"] else "the launch hid nothing in turns"))
        return 0
    lit, near, spent = [], {}, {}
    if fires:
        lit = burning(logs[0])
        if lit is None:
            print(f"== {name}: NO READING: the game does not say that its fields can catch fire (the row fieldfires off, or a game without it)")
            return 0
        near = {e["n"]: nearest(e, lit) for e in run["eyes"]}
        spent = own(logs[0], eyes_, run["eyes"])
        if not any(n and n[0] <= FAR for n in near.values()):
            print(f"== {name}: NO READING: {len(lit)} field{'' if len(lit) == 1 else 's'} caught fire ({'; '.join('%.0f, %.0f at second %.0f' % f for f in lit) or 'none'}) and none within {FAR:.0f} m of what an eye looked at")
            return 0
    head = "WHAT BURNING FIELDS COST CLOSE TO THEM AND FROM HIGH UP" if fires else "THE SAME WHERE THE TWO LOOKS COVER MOST OF THE PICTURE (the count of 26 December: 105 to 116 % of it, 23 to 30 % on the field's mean)" if worst else "WHAT THE WAR ON THE SKYLINE AND THE SMOKE OVER THE FIGHT COST"
    print(f"== {head}, ms of the graphics chip a frame (the game: farfront {'laid, %d pieces' % laid['pieces'] if laid['far'] else 'OFF'}, "
          f"battlesmoke {'on' if laid['banks'] else 'OFF'}; the budget for {'all of it' if fires else 'both'} together: {GENERAL} in the general's view, {FILM} in the film's)")
    end = fought(logs[0])
    late = [f"{e['n']:02d}" for e in run["eyes"] if end is not None and e["at"] + e["secs"] > end]
    if late:
        print(f"   THE FIGHT WAS OVER at second {end:.0f}, under eye {', '.join(late)}: its last turns are of a field at rest. The rules have changed since the eyes were placed; the speed thread is to place them again")
    told = look.prices(run)
    over, views = [], {}
    for eye in run["eyes"]:
        up = UP.search(eye["where"])
        high = float(up[1]) >= HIGH if up else False
        budget, view = (GENERAL, "the general's view") if high else (FILM, "the film's view")
        chip, fps, n = look.base(eye)
        print(f"   eye {eye['n']:02d}, {view}, from battle second {eye['at']:.0f} ({eye['where']}): {chip:.1f} ms, {fps:.1f} frames a second, heat {look.heats(eye)}, {n} windows of its own picture" + ("; CUT SHORT" if eye["cut"] else ""))
        turns = told[eye["n"]]
        if fires:
            at = near[eye["n"]]
            burns = at is not None and at[0] <= FAR
            print("      " + (f"a field was lit {at[0]:.0f} m from what it looks at, at battle second {at[1]:.0f}" if burns else f"NO FIELD BURNED within {FAR:.0f} m of what it looks at: it prices no fire and is left out below")
                  + (f"; the game's own thread spent {spent[eye['n']][0]:.2f} ms a frame on the fires, {spent[eye['n']][1]:.1f} in its worst" if eye["n"] in spent else ""))
        for turn, p in sorted(turns.items(), key=lambda t: t[0] in ("both", "all")):  # (what they cost together last)
            row, plain = PARTS.get(turn, (turn, turn))
            if p["none"] or p["unread"]:
                why = "its mesh is not in this battle (the row off, or M_LandVeil missing)" if p["none"] else "no window of it between two of the launch's own"
                print(f"      {turn:<6} {row:<11} NOT TOLD: {why}")
                continue
            sure = p["err"] == p["err"] and abs(p["mean"]) > 2 * p["err"]
            print(f"      {turn:<6} {row:<11} {p['mean']:+.2f} give or take {p['err']:.2f}  {'a price' if sure and p['mean'] > 0 else 'no price to be seen'}  ({plain}; {len(p['pairs'])} pairs)")
        sum_ = together(turns)
        tag = f"eye {eye['n']:02d}"
        if fires and not burns:
            continue
        seen = views.setdefault(view, dict(budget=budget, eyes=[], found=[]))
        seen["eyes"].append(f"{eye['n']:02d}")
        if sum_ is None:
            print(f"      NOT TO BE TOLD against the {budget} ms of {view}: no reading of {'all' if fires else 'both'}")
            continue
        mean, err, how = sum_
        if err != err:
            print(f"      {mean:+.2f} ms ({how}) against the {budget} ms of {view}: NO ERROR TO BE HAD (one pair): a hint")
            continue
        seen["found"].append((mean, err))
        word = judged(mean, err, budget)
        print(f"      {word} the {budget} ms of {view}: {mean if word != 'WITHIN' else max(mean, 0.0):.2f} give or take {err:.2f} ({how})")
        if word == "OVER":
            over.append(f"{tag} alone ({mean:.2f})")
    said_, bad = [], bool(over)
    for view, seen in views.items():
        one = joined(seen["found"])
        eyes = "eye " + seen["eyes"][0] if len(seen["eyes"]) == 1 else "eyes " + ", ".join(seen["eyes"][:-1]) + " and " + seen["eyes"][-1] + " together"
        if one is None:
            said_.append(f"{view} ({eyes}) NOT TO BE TOLD, no reading of {'all' if fires else 'both'}")
            continue
        word = judged(one[0], one[1], seen["budget"])
        bad = bad or word == "OVER"
        said_.append(f"{view} ({eyes}) {word} {seen['budget']} ms: {one[0]:.2f} give or take {one[1]:.2f}" + (f", {one[0] - seen['budget']:.2f} too much" if fires and word == "OVER" else ""))
    if fires:
        print("== THE BUDGET, where fields burn: " + "; ".join(said_) + (f". OVER for sure in {', '.join(over)}" if over else "")
              + (". These eyes stand where the fires fill the picture most. Tell the land thread by how much it is over: it thins the smoke near the lens first."
                 if bad else ". Look at each eye's still first: a fire should stand in the middle of it."))
        return 0
    if worst:
        print("== THE BUDGET, where the two looks cover most of the picture: " + "; ".join(said_) + (f". OVER for sure in {', '.join(over)}" if over else "")
              + (". OVER here while speed-grandwar-pro is WITHIN is the land thread's to cure (thinner smoke near the lens), no word against the rows."
                 if bad else ". Look at each eye's still first: these eyes should stand in the thick of the smoke, or they price less than the worst."))
        return 0
    print("== THE BUDGET, over the whole fight: " + "; ".join(said_) + (f". OVER for sure in {', '.join(over)}" if over else "")
          + (". The stills show what stood in each view." if bad else ". Look at each eye's still first: a view with no skyline or no smoke in it prices nothing."))
    return 0


if __name__ == "__main__":
    sys.exit(main())
