#!/usr/bin/env python3
"""plainsea.py <game log> <gputurns.py's lines, all of them (-v)>: what a battle's sea costs without the paint that never shows.

The thread "Continue cutting waste from the graphics" (26 December 2026, 4c43fb387, Battle/PlainSea.h): on the Mac's
logs of 24 December Pearl Harbor is the least smooth air battle, some 16 ms on the graphics chip against 13 to 14.9
over land, and what differs is the water. M_StageSea is one paint for every battle, and the chip works out all of it at
every point: a mirrored sky that air battles tell to do nothing, a shore where there is none, whitecaps their own fade
leaves none of past 10 km. tc.Speed.PlainSea (0 as it comes, live) gives the sea a form of the paint without the parts
that come to nothing there: 1 one form for all of it, 2 also the far form for each of 196 blocks that lie past the fade.

night-speed.sh's plainsea() launches a raid at 2, so that its sea lies in blocks, and bills it with the settings taking
turns, today's paint (0) between every two: far (2), near (1), and nosea, the whole sea hidden, which is the most that
any paint could give. gputurns.py sets each window's passes against today's beside it.

This reader says whether the game wore those paints at all (its own line "Stage: the sea without the paint that never
shows"), what all the chip's passes together saved by each, which passes moved, and what share of the sea's whole price
that is. IT PAYS from 0.3 ms on (the graphics thread's bar) and over twice its error; NOT TO BE TOLD where the error
hides it. Whether the pictures are the same is not told here: the held stills are for the eye.

Run with python3 -I. Standard library only.
"""
import importlib.util
import os
import re
import sys

WORN = re.compile(r"Stage: the sea without the paint that never shows \(tc\.Speed\.PlainSea (-?\d+)\): (.+?) near, (.+?) where no whitecap is left, past ([\d.]+) km; (\d+) sheets?\.")
GONE = re.compile(r"Stage: /Game/Campaign/Materials/(M_PlainSea\w*) is missing")
HID = re.compile(r'Speed probe: tc\.Speed\.ProbeHide "StageSea" hid (\d+) parts')
HELD = re.compile(r"Whole look timing: view (\d+), (.+?): still ")
SETS = (("far", "2, the plainer paint and the far form past the whitecaps' fade"), ("near", "1, the plainer paint alone"))
PAYS = 0.3


def beside(name):
    """Another reader of this folder, whose reading of gputurns.py's lines is used here too."""
    spec = importlib.util.spec_from_file_location(name, os.path.join(os.path.dirname(os.path.abspath(__file__)), name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


A = beside("airsky")


def game(path):
    """What the game says of its sea: the paints it wore, those missing, how much the probe hid, the held stills."""
    worn, missing, hid, held = [], [], 0, {}
    for line in open(path, errors="replace"):
        m = WORN.search(line)
        if m:
            worn.append((int(m[1]), m[2], m[3], float(m[4]), int(m[5])))
        m = GONE.search(line)
        if m and m[1] not in missing:
            missing.append(m[1])
        m = HID.search(line)
        if m:
            hid = max(hid, int(m[1]))
        m = HELD.search(line)
        if m:
            held.setdefault(int(m[1]), []).append(m[2])
    return worn, missing, hid, held


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) != 2:
        print(__doc__)
        return 2
    name = args[0].rsplit("/", 1)[-1]
    worn, missing, hid, held = game(args[0])
    told = A.turns(args[1])
    head = f"== THE SEA WITHOUT THE PAINT THAT NEVER SHOWS (tc.Speed.PlainSea; {name})"
    if not worn:
        print(head + ": NO READING: the game never said it wore a plainer sea (a game without the switch, or the switch did not hold)")
        return 0
    if missing:
        print(head + f": NO READING: {', '.join(missing)} not made on this Mac, so the sea kept its whole paint. Tools/build_content.sh makes each that is missing; then fly once more")
        return 0
    if not told:
        print(head + ": NO READING: no setting's windows in the bill (the turns never began, or the CSV holds none of them)")
        return 0
    _, near, far, km, sheets = worn[-1]
    print(head + f": {near} near, {far} past {km:.1f} km, the sea in {sheets} sheet{'' if sheets == 1 else 's'}")
    if sheets == 1:
        print("   THE SEA LIES IN ONE SHEET: the launch did not begin at 2, or this battle's sea is never cut: \"far\" below is \"near\" once more")
    whole = told.get("nosea", {}).get("all") if hid else None
    if not hid:
        print("   the probe hid no part named StageSea: what the whole sea costs is not told")
    best = None
    for turn, what in SETS + (("nosea", "the sea not drawn at all: the most any paint could give"),):
        t = told.get(turn)
        if not t or not t["all"] or (turn == "nosea" and not hid):
            if turn != "nosea":
                print(f"   {turn} ({what}): not in the bill")
            continue
        saved, err = t["all"]
        share = f", {100 * saved / whole[0]:.0f} % of the sea's whole price" if turn != "nosea" and whole and whole[0] > 2 * whole[1] and saved > 0 else ""
        print(f"   {turn} ({what}): {t['windows']} windows, all the chip's passes saved {saved:+.2f} ms a frame, give or take {err:.2f}{share}   {A.word(saved, err, t['windows'])}")
        moved = sorted(((k, v) for k, v in t["rows"].items() if k.startswith("GPU/") and k != "GPU/Unaccounted" and abs(v[2]) >= A.LEAST and abs(v[2]) > 2 * v[3]), key=lambda kv: -abs(kv[1][2]))
        if moved:
            print("      by pass: " + ", ".join(f"{k[4:]} {v[0]:.2f} -> {v[1]:.2f}" for k, v in moved[:6]))
        if turn != "nosea" and t["windows"] >= 2 and saved > 2 * err and (best is None or saved > best[1]):
            best = (turn, saved)
    if held:
        print("   held views for the eye: " + "; ".join(f"view {n} under {', '.join(names)}" for n, names in sorted(held.items())) + ". But for nosea the stills of one view must be the same picture")
    if best and best[1] >= PAYS:
        print(f"== IT PAYS: {best[1]:.2f} ms a frame at {dict(far=2, near=1)[best[0]]} (the bar is {PAYS:g}). Look at the stills for a straight edge in the water, whitecaps that end in a line, or a square of another blue; then it is the graphics thread's to turn on")
    elif best:
        print(f"== LESS THAN THE BAR of {PAYS:g} ms: {best[1]:.2f} ms a frame at {dict(far=2, near=1)[best[0]]}")
    else:
        print("== NO GAIN TOLD: what it may save is hidden in how much the windows swing")
    return 0


if __name__ == "__main__":
    sys.exit(main())
