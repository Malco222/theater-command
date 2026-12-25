#!/usr/bin/env python3
"""eyetrio.py <with-1 log> <without log> <with-2 log>: what a row costs under a placed eye, read from three launches.

For a row that is laid with the field and has no live switch: nothing of it can be turned or hidden inside a launch.
Two launches' frames a second differ by the Mac's heat as much as by a small row (the night of 24 December's pair for
the film trees read 59.1 against 58.3 cool and 50.9 against 52.3 warm). So night-speed.sh's fartrio() flies three
launches straight after one another under the same placed eye: the row on by its trial word, off by it, on again.
Each has two settings that change nothing ("base" and "same") in turns, so the game times windows of 2 s all through.

This reader takes the windows that lie whole inside each placed eye (the log's own "placed eye NN from" and "placed
eye NN done" lines) and says, eye for eye by its number:
  - each launch's frames a second and the chip's ms a frame, with the error of the mean of its windows;
  - how far "same" stands from the "base" beside it in each launch: two windows that differ by nothing;
  - the DRIFT between the two launches WITH the row: the heat's share, which no row made;
  - the row's price: the launch without against the mean of the two with, the three errors taken together.
A price under the drift is no price: the three then only bound it.
The far crowns say in the log that they were laid; for any other row (the city's far blocks, "cityfar") the ship list's
own line "... is held back for this run" must stand in the middle launch alone.

Run with python3 -I. Standard library only.
"""
import re, sys, statistics as st
from datetime import datetime
T = re.compile(r"^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]")
W = re.compile(r"Whole look timing: window (\d+), (.+?): ([\d.]+) frames a second \(game ([\d.]+) ms, draw ([\d.]+) ms, graphics chip ([\d.]+) ms\), (\d+) frames timed, (\d+) longer")
FROM = re.compile(r"Land battle: placed eye (\d+) from ([\d.]+) s for (\d+) s: at ([\d.-]+), ([\d.-]+), ([\d.]+) m up, looking at ([\d.-]+), ([\d.-]+)")
DONE = re.compile(r"Land battle: placed eye (\d+) done at ([\d.]+) s")
HEAT = re.compile(r"Speed: the machine: heat (\w+) \((\d) of 4\)")
SETTLE = re.compile(r"-TheaterLookTimeSettle=([\d.]+)")
MEASURE = re.compile(r"-TheaterLookTimeMeasure=([\d.]+)")
WITH = re.compile(r"-TheaterR2With=([\w,]+)")
WITHOUT = re.compile(r"-TheaterR2Without=([\w,]+)")
CROWNS = re.compile(r"Land battle: (\d+) trees stand on past ([\d.]+) m, to ([\d.]+) m")
HELD = re.compile(r"Release 2 ship list: (.+?) is held back for this run")


def when(m):
    return datetime(int(m[1]), int(m[2]), int(m[3]), int(m[4]), int(m[5]), int(m[6]), int(m[7]) * 1000).timestamp()


def read(path):
    """The log's placed eyes, each with the timed windows that lie whole inside it."""
    eyes, wins, heat, last = [], [], "?", 0.0
    settle, measure, row, off, crowns, asked = 0.5, 2.0, "", "", "", False
    held = set()
    for line in open(path, errors="replace"):
        m = HELD.search(line)
        if m:
            held.add(m[1])
        if not asked and "TheaterLookTime=" in line:
            asked = True
            m = SETTLE.search(line)
            settle = float(m[1]) if m else settle
            m = MEASURE.search(line)
            measure = float(m[1]) if m else measure
            m = WITH.search(line)
            row = m[1] if m else ""
            m = WITHOUT.search(line)
            off = m[1] if m else ""
        t = T.match(line)
        if not t:
            continue
        last = when(t)
        m = HEAT.search(line)
        if m:
            heat = m[2]
            continue
        m = CROWNS.search(line)
        if m:
            crowns = f"{m[1]} trees stand on from {float(m[2]):.0f} m to {float(m[3]):.0f} m"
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
            wins.append(dict(s=last, name=m[2], fps=float(m[3]), game=float(m[4]), draw=float(m[5]), chip=float(m[6]), heat=heat))
    for e in eyes:
        end = e["ended"] if e["ended"] is not None else last
        # (a window's line is written as its measure ends; its setting was laid a settle and a measure before)
        e["wins"] = [w for w in wins if w["s"] - settle - measure >= e["began"] - 0.05 and w["s"] <= end + 0.05]
        e["cut"] = e["ended"] is None
    return dict(path=path, name=path.rsplit("/", 1)[-1], eyes={e["n"]: e for e in eyes}, row=row, off=off, crowns=crowns, held=held)


def sem(values):
    return st.stdev(values) / len(values) ** 0.5 if len(values) > 1 else float("nan")


def null(wins):
    """Each "same" window against the "base" windows beside it: what two windows differ by when nothing was changed (frames a second)."""
    d = []
    for i, w in enumerate(wins):
        if w["name"] == "base":
            continue
        near = [x for x in (wins[i - 1] if i > 0 else None, wins[i + 1] if i + 1 < len(wins) else None) if x and x["name"] == "base"]
        if near:
            d.append(w["fps"] - st.mean(x["fps"] for x in near))
    return d


def tell(run, n):
    e = run["eyes"].get(n)
    if not e or not e["wins"]:
        print(f"      {run['name']}: no window whole inside eye {n:02d}" + ("; THE EYE WAS CUT SHORT" if e and e["cut"] else ""))
        return None
    w = e["wins"]
    fps, chip = [x["fps"] for x in w], [x["chip"] for x in w]
    heats = sorted(set(x["heat"] for x in w))
    d = null(w)
    what = f"with {run['row']}" if run["row"] else (f"without {run['off']}" if run["off"] else "as built")
    line = (f"      {run['name']} ({what}): {len(w)} windows, {st.mean(fps):5.1f} frames a second give or take {sem(fps):.1f}, graphics chip {st.mean(chip):5.2f} ms give or take {sem(chip):.2f}"
            f" (game {st.mean(x['game'] for x in w):.1f}, draw {st.mean(x['draw'] for x in w):.1f})")
    if heats and heats != ["?"]:
        line += f", heat {heats[0]}" + (f" to {heats[-1]}" if len(heats) > 1 else "") + " of 4"
    if len(d) > 1:
        line += f"; 'same' beside 'base' {st.mean(d):+.1f} frames a second give or take {sem(d):.1f}"
    if e["cut"]:
        line += "; THE EYE WAS CUT SHORT (no 'done' line)"
    print(line)
    return dict(fps=st.mean(fps), ferr=sem(fps), chip=st.mean(chip), cerr=sem(chip), n=len(w))


def main():
    logs = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(logs) != 3:
        print(__doc__)
        return 2
    one, two, three = (read(p) for p in logs)
    print(f"== {one['name']}, {two['name']}, {three['name']}: the row on, off and on again under the same placed eye")
    # (a row other than the far crowns, which say in the log that they were laid: the ship list's own line tells that the
    # middle launch held a row back that the two others had)
    of_crowns = any("farcrowns" in r["row"] or "farcrowns" in r["off"] or r["crowns"] for r in (one, two, three))
    if not of_crowns:
        only = two["held"] - one["held"] - three["held"]
        if not two["off"]:
            print(f"   {two['name']}: NO -TheaterR2Without= IN THE MIDDLE LAUNCH'S WORDS: the three say nothing of a row")
        elif not only:
            print(f"   {two['name']}: THE SHIP LIST HELD NOTHING BACK in the launch that should be without {two['off']} (no 'is held back for this run' line that the two others lack): the three say nothing of the row")
        else:
            print(f"   {two['name']}: held back in this launch alone: {'; '.join(sorted(only))}")
    for run, should in ((one, True), (two, False), (three, True)):
        if not of_crowns:
            break
        if should and not run["crowns"]:
            print(f"   {run['name']}: THE FAR CROWNS WERE NOT LAID in a launch that should have them: the three say nothing of the row")
        elif not should and run["crowns"]:
            print(f"   {run['name']}: THE FAR CROWNS WERE LAID in the launch that should have none: the three say nothing of the row")
        elif should:
            print(f"   {run['name']}: {run['crowns']}")
    numbers = sorted(set(one["eyes"]) | set(two["eyes"]) | set(three["eyes"]))
    if not numbers:
        print("   NO PLACED EYE in these logs: nothing to read (the launches need -TheaterLandEyes)")
    for n in numbers:
        e = next(r["eyes"][n] for r in (one, two, three) if n in r["eyes"])
        print(f"   eye {n:02d}, from {e['at']:.0f} s of battle for {e['secs']} s ({e['where']}):")
        a, b, c = tell(one, n), tell(two, n), tell(three, n)
        if not (a and b and c):
            print(f"      NO PRICE under eye {n:02d}: one of the three launches has no window inside it")
            continue
        drift, cdrift = c["fps"] - a["fps"], c["chip"] - a["chip"]
        gain = b["fps"] - (a["fps"] + c["fps"]) / 2
        saved = (a["chip"] + c["chip"]) / 2 - b["chip"]
        print(f"      the two launches WITH the row differ by {drift:+.1f} frames a second and {cdrift:+.2f} ms of the chip (the second less the first): the heat's share, no row made it")
        if all(x == x for x in (a["ferr"], b["ferr"], c["ferr"])):
            ferr = (b["ferr"] ** 2 + (a["ferr"] ** 2 + c["ferr"] ** 2) / 4) ** 0.5
            cerr = (b["cerr"] ** 2 + (a["cerr"] ** 2 + c["cerr"] ** 2) / 4) ** 0.5
            give, cgive = f", give or take {ferr:.1f}", f", give or take {cerr:.2f}"
        else:
            give = cgive = ""
        print(f"      SO WITHOUT THE ROW the Mac draws {gain:+.1f} frames a second{give}, and the chip takes {-saved:+.2f} ms a frame{cgive}, against the mean of the two launches with it")
        if abs(gain) <= abs(drift):
            print(f"      (under the drift of {abs(drift):.1f} it is no price: the three only say the row costs no more than about {abs(drift):.1f} frames a second in this view)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
