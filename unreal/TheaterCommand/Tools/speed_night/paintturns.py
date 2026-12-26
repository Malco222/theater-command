#!/usr/bin/env python3
"""paintturns.py <log> [<log of the same launch without the look>]: what a look costs that a paint's own arithmetic draws.

Snow torn into mud (the land thread's row snowmud), the fields' rows, a wet street: no part is added for them. The
ground's one paint works them out dot by dot and asks one of its numbers whether to, so tc.Speed.ProbeHide has nothing
to hide. tc.Speed.ProbePaint turns that number inside one fight (FieldHow.x:1@1.25 makes the fields' FieldHow begin
with 1, snow as it lay before the row, where it begins with the row's 1.25, and nowhere else), and night-speed.sh's
paintturns() lets it take turns with the launch's own picture under placed eyes, as eyeturns() does with a hidden kind.

This reader takes the timed windows whole inside each placed eye (eyeturns.py's, which must lie beside it), sets each
window with the number turned against the base windows beside it, and says what the paint's work costs the chip there,
with the error of the mean of its pairs. It reads the probe's own lines too: on how many paints the number was changed
and what they had. NO READING where the game has no probe, where its word was not read, or where no paint was changed
(the look is not laid in this launch: both settings are one picture).

What the price holds: the work the paint does only where its number asks for it. What it cannot hold: work the chip's
program does whatever the number says (a compiler may work out both sides of a small choice and pick one), which is in
every frame with the look and without; and what the look lays into the fields' map as the battle opens.

With a second log, the same launch without the look: under each eye the two launches' own pictures side by side. Two
launches differ by the Mac's heat and by which whole refreshes of the screen a frame fell on: under some 2 ms of the
chip that says nothing, and it is printed as that.

Run with python3 -I. Standard library only.
"""
import importlib.util
import os
import re
import statistics as st
import sys

LAID = re.compile(r'Speed probe: tc\.Speed\.ProbePaint "([^"]*)":(.*)$')
MADE = re.compile(r"(\w+) made \(([-\d., ]+)\) on (\d+) paints, the first of which had \(([-\d., ]+)\), and (\d+) more are left as they are")
NONE = re.compile(r"(\w+) changed on no paint \((\d+) were told it and are left as they are(?:, the first with \(([-\d., ]+)\))?")
UNREAD = re.compile(r'Speed probe: tc\.Speed\.ProbePaint "([^"]*)" is not read \(([^)]*)\)')
BACK = re.compile(r"Speed probe: (\d+) of (\d+) paints have their numbers back as the game told them \((\d+) laid after the first walk, (\d+) laid again; (\d+) the game told anew")


def beside(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(os.path.dirname(os.path.abspath(__file__)), name + ".py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def probe(path):
    """The probe's own lines in a log: each time it laid its word, what it found; the words not read; the paints the game told anew."""
    laid, unread, anew, later = [], [], 0, 0
    for line in open(path, errors="replace"):
        if "Speed probe:" not in line:
            continue
        m = UNREAD.search(line)
        if m:
            unread.append((m[1], m[2]))
            continue
        m = BACK.search(line)
        if m:
            later += int(m[3])
            anew += int(m[5])
            continue
        m = LAID.search(line)
        if m:
            made = [dict(name=x[0], to=x[1], paints=int(x[2]), had=x[3], so=int(x[4])) for x in MADE.findall(m[2])]
            none = [dict(name=x[0], so=int(x[1]), has=x[2]) for x in NONE.findall(m[2])]
            laid.append(dict(word=m[1], made=made, none=none))
    return dict(laid=laid, unread=unread, anew=anew, later=later)


def name_of(path):
    return path.rsplit("/", 1)[-1]


def tell(et, path):
    """Prints one log's reading. Returns (its eyes' own pictures by number, its costs by number, whether the look was turned)."""
    run, p = et.read(path), probe(path)
    row = f" with {run['row']}" if run["row"] else ", the game as built"
    print(f"== {name_of(path)}{row}: {len(run['eyes'])} placed eyes, {run['windows']} timed windows in the whole run (settled {run['settle']:g} s, measured {run['measure']:g} s); asked: {run['asked'] or 'nothing'}")
    changed = [l for l in p["laid"] if any(m["paints"] > 0 for m in l["made"])]
    turned = bool(changed)
    why = ""
    if p["unread"]:
        why = f'the probe did not read its word "{p["unread"][0][0]}" ({p["unread"][0][1]})'
    elif not p["laid"]:
        why = "the log has no 'Speed probe: tc.Speed.ProbePaint' line: a game without the probe, or a launch that never set it"
    elif not changed:
        last = p["laid"][-1]
        so = "; ".join((f"{n['so']} paints were told {n['name']} and have ({n['has']})" if n["so"] else f"no paint here was told {n['name']}") for n in last["none"]) or "its line says nothing of a number"
        why = f"the probe changed no paint in {len(p['laid'])} tries ({so}): the look is not laid in this launch, both settings are one picture"
    else:
        last = changed[-1]
        m = last["made"][0]
        print(f"   the probe laid \"{last['word']}\" {len(changed)} times; the last: {m['name']} made ({m['to']}) on {m['paints']} paints, the first of which had ({m['had']})"
              + (f"; {p['later']} more paints laid after a first walk" if p["later"] else "") + (f"; THE GAME TOLD {p['anew']} PAINTS THEIR NUMBER ANEW meanwhile" if p["anew"] else ""))
        if len(changed) < len(p["laid"]):
            print(f"   ({len(p['laid']) - len(changed)} of its {len(p['laid'])} tries changed no paint)")
    own, costs = {}, {}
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
        base, found = et.cost(e)
        # (where nothing was turned, every window is the launch's own picture)
        mine = wins if not turned else [w for w in wins if w["name"] == base]
        if mine:
            own[e["n"]] = dict(chip=st.mean(w["chip"] for w in mine), fps=st.mean(w["fps"] for w in mine), n=len(mine), heat="/".join(heats))
            print(f"      {'as it is' if not turned else base:<10} {len(mine):>2} windows: {own[e['n']]['fps']:>5.1f} frames a second, graphics chip {own[e['n']]['chip']:>5.2f} ms (game {st.mean(w['game'] for w in mine):.1f}, draw {st.mean(w['draw'] for w in mine):.1f})")
        if not turned:
            continue
        for f in found:
            w = f["wins"]
            line = f"      {f['name']:<10} {len(w):>2} windows: {st.mean(x['fps'] for x in w):>5.1f} frames a second, graphics chip {st.mean(x['chip'] for x in w):>5.2f} ms"
            line += f"; the base beside it is {f['mean']:+.2f} ms over it (each: {' '.join(f'{d:+.1f}' for d in f['chip'])})" if f["chip"] else "; no base window beside it"
            print(line)
            if f["chip"]:
                give = f", give or take {f['err']:.2f}" if f["err"] == f["err"] else " (one pair: no error to give)"
                fgive = f", give or take {f['ferr']:.1f}" if f["ferr"] == f["ferr"] else ""
                print(f"      SO the paint's work for this look costs {f['mean']:+.2f} ms of the chip a frame in this view{give} ({len(f['chip'])} pairs; {st.mean(f['fps']):+.1f} frames a second without it{fgive})")
                costs.setdefault(e["n"], f)
    if why:
        print(f"== NO READING of the paint's work: {why}")
    elif not costs:
        print("== NO READING of the paint's work: no window with the number turned lies whole inside a placed eye beside a base window")
    else:
        dear = max(costs, key=lambda n: costs[n]["mean"])
        f = costs[dear]
        each = ", ".join(f"eye {n:02d} {costs[n]['mean']:+.2f}" + (f" (give or take {costs[n]['err']:.2f})" if costs[n]["err"] == costs[n]["err"] else "") for n in sorted(costs))
        under = sum(1 for n in costs if costs[n]["err"] == costs[n]["err"] and abs(costs[n]["mean"]) <= 2 * costs[n]["err"])
        print(f"== SO the look's paint work costs the chip, ms a frame: {each}; the dearest view runs {st.mean(f['fps']):+.1f} frames a second without it"
              + (f"; in {under} of {len(costs)} views it is under twice its own error: no price to be told from nothing there" if under else ""))
        print("   (in the price: what the paint works out only where its number asks. Not in it: work the chip's program does whatever the number says, which both settings pay, and what the look lays into the fields' map as the battle opens)")
    return own, costs, turned


def main():
    logs = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not logs:
        print(__doc__)
        return 2
    et = beside("eyeturns")
    told = [tell(et, p) for p in logs[:2]]
    if len(told) == 2:
        (a, _, with_a), (b, _, with_b) = told
        both = sorted(set(a) & set(b))
        if with_a == with_b:
            print(f"== TWO LAUNCHES: not set side by side: the look was {'turned in both' if with_a else 'laid in neither'}, so they are the same launch twice")
        elif not both:
            print("== TWO LAUNCHES: not to be set side by side, they share no placed eye with a timed window")
        else:
            first, second = (logs[0], logs[1]) if with_a else (logs[1], logs[0])
            x, y = (a, b) if with_a else (b, a)
            for n in both:
                print(f"== TWO LAUNCHES under eye {n:02d}: graphics chip {x[n]['chip']:.2f} ms a frame with the look ({name_of(first)}, heat {x[n]['heat']} of 4) and {y[n]['chip']:.2f} without it ({name_of(second)}, heat {y[n]['heat']} of 4): {x[n]['chip'] - y[n]['chip']:+.2f} ms")
            print("   (two launches differ by the Mac's heat and by which whole refreshes of the screen a frame fell on: under some 2 ms this says nothing. The turns above are the price; this is the check that nothing large hides outside them)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
