#!/usr/bin/env python3
"""plainland.py <game log> <gputurns.py's lines, all of them (-v)>: what the campaign map's land costs without the paint that never shows.

The thread "Continue cutting waste from the graphics" (26 December 2026, 84caeb780, Campaign/PlainLand.h): M_Land is one
paint for all the land of the campaign map and the heaviest of the game, 801 sums and 28 pictures at every point. Over
Europe the squares of the New World, the rivers painted into the land beyond, the canopies of the tropics and the north
come to nothing, and the chip works them out all the same. tc.Speed.PlainLand (0 as it comes, live) lays each sheet of
the land in the leanest of three forms that fits it: 251 sums over Europe, 563 or 690 beyond.

night-speed.sh's mapbill() launches the map at 1, so that the new paints are read while it loads, and bills it with the
settings taking turns, today's paint (0) between every two: plain (1), noland (the land hidden: the most any paint could
give), big (the map at its window's full size, where the chip has no time to spare) and bigplain (1 there).
gputurns.py sets each window's passes against today's beside it.

This reader says in which paint the game laid Europe's sheet, what all the chip's passes together saved at 1, as played
and at the full size (big's own difference taken off bigplain's), which passes moved, and what share of the land's whole
price that is. IT PAYS from 0.3 ms on (the graphics thread's bar) and over twice its error; NO GAIN TOLD where the error
hides it. Whether the pictures are the same is not told here: the stills time-base and time-plain, time-big and
time-bigplain are for the eye.

Run with python3 -I. Standard library only.
"""
import importlib.util
import os
import re
import sys

LAID = re.compile(r"Land: its paint without the parts that never show \(tc\.Speed\.PlainLand (-?\d+)\): Europe's sheet in (\w+)( \(not in M_PlainLandHome: .+?\))?(?:, the world's in (\w+))?, (\d+) fine sheets each in its own form")
GONE = re.compile(r"Land: tc\.Speed\.PlainLand is on, but (\w+) is missing")
HID = re.compile(r'Speed probe: tc\.Speed\.ProbeHide "Terrain\+LandTile[^"]*" hid (\d+) parts')
PAYS = 0.3


def beside(name):
    """Another reader of this folder, whose reading of gputurns.py's lines is used here too."""
    spec = importlib.util.spec_from_file_location(name, os.path.join(os.path.dirname(os.path.abspath(__file__)), name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


A = beside("airsky")


def game(path):
    """What the game says of its land: every laying (the switch, Europe's paint, why not the leanest, the world's, fine sheets), a missing paint, how much the probe hid."""
    laid, missing, hid = [], None, 0
    for line in open(path, errors="replace"):
        m = LAID.search(line)
        if m:
            laid.append((int(m[1]), m[2], (m[3] or "").strip(" ()"), m[4], int(m[5])))
        m = GONE.search(line)
        if m:
            missing = m[1]
        m = HID.search(line)
        if m:
            hid = max(hid, int(m[1]))
    return laid, missing, hid


def between(less, more):
    """What a setting saved beside another one, both told against the base: (saved, error), and the same for every pass that moved."""
    saved = less["all"][0] - more["all"][0], (less["all"][1] ** 2 + more["all"][1] ** 2) ** 0.5
    rows = {k: (more["rows"][k][1], v[1], v[2] - more["rows"][k][2], (v[3] ** 2 + more["rows"][k][3] ** 2) ** 0.5) for k, v in less["rows"].items() if k in more["rows"]}
    return saved, rows


def moved(rows):
    """The passes that moved by a twentieth of a millisecond and over twice their error, the most first."""
    told = sorted(((k, v) for k, v in rows.items() if k.startswith("GPU/") and k != "GPU/Unaccounted" and abs(v[2]) >= A.LEAST and abs(v[2]) > 2 * v[3]), key=lambda kv: -abs(kv[1][2]))
    return ", ".join(f"{k[4:]} {v[0]:.2f} -> {v[1]:.2f}" for k, v in told[:6])


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) != 2:
        print(__doc__)
        return 2
    name = args[0].rsplit("/", 1)[-1]
    laid, missing, hid = game(args[0])
    told = A.turns(args[1])
    head = f"== THE LAND WITHOUT THE PAINT THAT NEVER SHOWS (tc.Speed.PlainLand; {name})"
    on = [x for x in laid if x[0] > 0]
    if missing:
        print(head + f": NO READING: {missing} not made on this Mac, so the land kept its whole paint. Tools/build_content.sh makes each that is missing; then fly once more")
        return 0
    if not on or not any(x[0] <= 0 for x in laid):
        print(head + f": NO READING: the game never said it laid its land {'in the leaner paint' if not on else 'in the whole paint again'} (a game without the switch, or the turns did not hold)")
        return 0
    if not told.get("plain", {}).get("all"):
        print(head + ": NO READING: no window of the leaner paint in the bill (the turns never began, or the CSV holds none of them)")
        return 0
    _, home, why, world, fine = on[-1]
    print(head + f": Europe's sheet in {home}{', the world in ' + world if world else ''}, {fine} fine sheets")
    if home != "M_PlainLandHome":
        print(f"   EUROPE'S SHEET IS NOT IN ITS LEANEST PAINT ({why or 'the game does not say why'}): what is told below is not what it can give over Europe. Tell the graphics thread")
    whole = told.get("noland", {}).get("all") if hid else None
    plain = told["plain"]
    ways = [("as it is played", plain["all"], plain["rows"], plain["windows"])]
    if all(told.get(k, {}).get("all") for k in ("big", "bigplain")):
        saved, rows = between(told["bigplain"], told["big"])
        ways.append(("at the window's full size", saved, rows, min(told[k]["windows"] for k in ("big", "bigplain"))))
    pays = {}
    for where, (saved, err), rows, windows in ways:
        share = f", {100 * saved / whole[0]:.0f} % of the land's whole price" if where.startswith("as") and whole and whole[0] > 2 * whole[1] and saved > 0 else ""
        print(f"   {where}: {windows} windows, all the chip's passes saved {saved:+.2f} ms a frame, give or take {err:.2f}{share}   {A.word(saved, err, windows)}")
        if moved(rows):
            print("      by pass: " + moved(rows))
        chip = rows.get("GPUTime")
        if chip:
            print(f"      the chip's whole frame {chip[0]:.2f} -> {chip[1]:.2f} ms (a chip with time to spare runs slower: go by the passes)")
        if windows >= 2 and saved > 2 * err:
            pays[where] = saved
    if whole:
        print(f"   the land not drawn at all: {told['noland']['windows']} windows, {whole[0]:+.2f} ms, give or take {whole[1]:.2f}: the most any paint could give")
    else:
        print("   what the whole land costs is not told (no window with it hidden)")
    best = pays.get(ways[0][0]), pays.get(ways[-1][0])
    if best[0] and best[0] >= PAYS:
        print(f"== IT PAYS: {best[0]:.2f} ms a frame as it is played (the bar is {PAYS:g}). Look at time-base beside time-plain and time-big beside time-bigplain for a sheet of land in another color than its neighbor, woods or fields gone on one side of a straight line, gray squares; then it is the graphics thread's to turn on")
    elif best[1] and best[1] >= PAYS:
        print(f"== IT PAYS AT THE WINDOW'S FULL SIZE ONLY: {best[1]:.2f} ms a frame there, {'less than the bar of ' + format(PAYS, 'g') if best[0] else 'nothing to be told'} as it is played, where the chip may have had time to spare. Give the graphics thread both")
    elif any(best):
        print(f"== LESS THAN THE BAR of {PAYS:g} ms: {max(x for x in best if x):.2f} ms a frame at the most")
    else:
        print("== NO GAIN TOLD: what it may save is hidden in how much the windows swing")
    return 0


if __name__ == "__main__":
    sys.exit(main())
