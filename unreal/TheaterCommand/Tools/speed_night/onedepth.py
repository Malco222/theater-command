#!/usr/bin/env python3
"""onedepth.py <folder> <name>=built|once ...: what drawing every solid shape once saves the chip, eye by eye.

As built the engine draws the field twice: once for depth and movement (GPU/Prepass, GPU/RenderVelocities), "Forced by Nanite" as its own
lists of passes say, and again to paint it (GPU/Basepass). Apple's chips find hidden points themselves, so for solid shapes the first drawing
buys nothing; for cut-out leaves and grass it does. night-speed.sh's speed-onedepth-nor flies one battle four times under the same held eyes,
as built and with the engine's words that leave the first drawing out ("once"), the engine's bill running. This reads <folder>/<name>.csv and
.log of each. A launch counts only if it is what its name says: "once" must have next to none of the two passes, "built" must have them, the
sun's shadows must be drawn as before, and no shaders may be made under the eyes. The launches of a kind are averaged, and how far they lie
apart is the "give or take" (the Mac's heat is in it: hence as built, once, once, as built). Run with python3 -I. Standard library only.
"""
import csv, re, sys, statistics as st
csv.field_size_limit(1 << 30)
FIRST, PAINT = ("GPU/Prepass", "GPU/RenderVelocities"), "GPU/Basepass"
OWN = (("GPUTime", "the chip's whole frame"), ("RenderThreadTime", "the draw thread"), ("RHIThreadTime", "the thread that writes for the chip"), ("FrameTime", "the frame"))
SETTLE = 2500.0     # ms of each eye left out: the picture gathers itself after a cut
LONG = 100.0        # ms: a frame with a still or a list of passes in it is no reading
TAG = re.compile(r"^\[[^\]]+\]\[\s*(\d+)\]")
EYE = re.compile(r"Land battle: placed eye (\d+) (from|done)")
def table(path):
    """(the columns' names, the frames' rows) of one of the engine's tables, whose names stand at its end."""
    rows = list(csv.reader(open(path, newline="", errors="replace")))
    last = max((i for i, r in enumerate(rows) if r and r[0] == "EVENTS"), default=-1)
    return (rows[last], rows[1:last]) if last > 0 else ([], [])
def told(path):
    """({eye: [first frame, end frame or None]}, frames at which shaders were being made, the lists' names of the first pass, memory lines)."""
    turn = was = 0; eyes, making, passes = {}, [], []
    for line in open(path, errors="replace"):
        t = TAG.match(line)
        if t:
            n = int(t[1])
            if n - was > 500 and turn: at = (turn - 1) * 1000 + n       # a line written late, of the thousand before
            else:
                if n < was - 500: turn += 1
                was = n; at = turn * 1000 + n
            e = EYE.search(line)
            if e and e[2] == "from": eyes[int(e[1])] = [at, None]
            elif e and int(e[1]) in eyes: eyes[int(e[1])][1] = at
            if "Speed: shader jobs under way" in line: making.append(at)
        p = re.search(r"┃\s+(PrePass \S+(?: \([^)]*\))?)", line)
        if p and p[1] not in passes: passes.append(p[1])
    return eyes, making, passes
def number(row, c):
    try: return float(row[c])
    except (ValueError, IndexError): return 0.0
def read(folder, name):
    """{eye: {column: its mean}}, and what is to be said of the launch."""
    try: names, rows = table(f"{folder}/{name}.csv"); eyes, making, passes = told(f"{folder}/{name}.log")
    except OSError: return None, ["no table or no log"]
    if not rows: return None, ["its table has no names (cut short)"]
    if not eyes: return None, ["no placed eye in its log"]
    frame = names.index("FrameTime"); cols = {n: i for i, n in enumerate(names) if n.startswith("GPU/") and n != "GPU/Unaccounted" or n in dict(OWN) or n == "PhysicalUsedMB"}
    out, why = {}, []
    for eye, (first, end) in sorted(eyes.items()):
        spent, held = 0.0, []
        for r in rows[first:end if end else len(rows)]:
            ms = number(r, frame); spent += ms
            if spent > SETTLE and 0 < ms <= LONG: held.append(r)
        if len(held) < 100: continue                                    # (under three seconds: nothing to go by)
        out[eye] = {n: st.fmean(number(r, c) for r in held) for n, c in cols.items()}
        out[eye]["frames"] = len(held)
    first = min(e[0] for e in eyes.values())
    late = [m for m in making if m >= first]
    if late: why.append(f"shaders were made {len(late)} times under its eyes")
    if not out: why.append("no eye was held long enough")
    if passes: why.append("the engine's list says: " + "; ".join(passes[:2]))
    return (out or None), why
def first_of(e): return sum(e.get(n, 0.0) for n in FIRST)
def all_of(e): return sum(v for n, v in e.items() if n.startswith("GPU/"))
def main(folder, launches):
    kinds, notes = {"built": [], "once": []}, {}
    for name, kind in launches:
        out, why = read(folder, name); notes[name] = why
        dirty = any("shaders were made" in w for w in why)
        if out and kind == "once" and max(first_of(e) for e in out.values()) > 0.25: why.append("THE WORDS DID NOT HOLD: the first drawing is still there"); out = None
        if out and kind == "built" and min(first_of(e) for e in out.values()) < 0.25: why.append("the first drawing is missing in a launch as built"); out = None
        print(f"{name} ({'as built' if kind == 'built' else 'drawn once'}): " + (f"{len(out)} eyes read" if out and not dirty else "NOT COUNTED") + ("; " + "; ".join(why) if why else ""))
        if out and not dirty: kinds[kind].append(out)
    if not kinds["built"] or not kinds["once"]: print("NO READING: it wants at least one good launch of each kind"); return
    shared = sorted(set.intersection(*(set(o) for k in kinds.values() for o in k)))
    if not shared: print("NO READING: no eye was held in every launch that counts"); return
    def both(eye, take):
        """(as built, once, how far the launches of a kind lie apart at most)."""
        b, o = ([take(l[eye]) for l in kinds[k]] for k in ("built", "once"))
        return st.fmean(b), st.fmean(o), max(max(b) - min(b), max(o) - min(o)) / 2
    def said(title, t): print(f"   {title:<38} {t[0]:8.2f} -> {t[1]:8.2f}   saved {t[0] - t[1]:+6.2f} give or take {t[2]:.2f}")
    verdicts, shade = [], []
    for eye in shared:
        n = min(l[eye]["frames"] for k in kinds.values() for l in k)
        print(f"\n== eye {eye}: ms a frame as built -> drawn once ({n} frames or more in each launch)")
        said("drawing for depth and movement", both(eye, first_of)); said("painting (GPU/Basepass)", both(eye, lambda e: e.get(PAINT, 0.0)))
        said("the two together", both(eye, lambda e: first_of(e) + e.get(PAINT, 0.0)))
        s = both(eye, lambda e: e.get("GPU/ShadowDepths", 0.0)); said("the sun's shadow maps", s); shade.append(s)
        a = both(eye, all_of); said("ALL PASSES", a); verdicts.append((eye, a))
        for column, title in OWN:
            t = both(eye, lambda e: e.get(column, 0.0))
            if t[0] or t[1]: said(title, t)                             # (a table without the column has nothing to say)
        m = both(eye, lambda e: e.get("PhysicalUsedMB", 0.0)); print(f"   {'memory the game holds, MB':<38} {m[0]:8.0f} -> {m[1]:8.0f}   saved {m[0] - m[1]:+6.0f} give or take {m[2]:.0f}")
    print()
    if any(s[0] > 0.5 and s[1] < 0.3 * s[0] for s in shade): print("THE SUN'S SHADOWS ARE DRAWN IN ANOTHER WAY with the words (their maps cost next to nothing): the two are not the same picture, NO READING until that is cured"); return
    if len(kinds["built"]) < 2 or len(kinds["once"]) < 2: print("Only one good launch of a kind: how far two would lie apart is not known, so take the figures as a hint")
    wins = [e for e, a in verdicts if a[0] - a[1] >= 0.5 and a[0] - a[1] > a[2]]; loses = [e for e, a in verdicts if a[1] - a[0] >= 0.2 and a[1] - a[0] > a[2]]
    named = lambda es: ", ".join(f"eye {e}" for e in es)
    if loses and wins: print(f"MIXED: drawn once it is cheaper under {named(wins)} and dearer under {named(loses)}. Not to go into the game as it is")
    elif loses: print(f"DRAWING ONCE IS DEARER under {named(loses)}: the game stays as it is")
    elif len(wins) == len(verdicts): print(f"IT PAYS under every eye, {min(a[0] - a[1] for _, a in verdicts):.1f} to {max(a[0] - a[1] for _, a in verdicts):.1f} ms of the chip a frame. Next: the stills side by side, then the campaign map, the sea and the air, before anybody is asked")
    elif wins: print(f"It pays under {named(wins)} and makes no sure difference under the rest")
    else: print("NO SURE DIFFERENCE under any eye (0.5 ms is the bar): not worth making every shader again")
if __name__ == "__main__":
    if len(sys.argv) < 3 or any("=" not in a or a.split("=", 1)[1] not in ("built", "once") for a in sys.argv[2:]): sys.exit(__doc__)
    main(sys.argv[1], [tuple(a.split("=", 1)) for a in sys.argv[2:]])
