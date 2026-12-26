#!/usr/bin/env python3
"""airsky.py <game log> [<gputurns.py's lines, all of them (-v)>]: what an air battle's two cloud cuts save the chip.

The thread "Improve graphics while cutting waste" (25 December 2026, cc3d4f215, Battle/AirBattleSkyLean.cpp) gave the air
battles the land's two cures for their clouds: tc.Speed.AirSkyOnce 1 paints every puff once at the strength of two coats
(one face in place of two, 288,000 triangles for 576,000) and tc.Speed.AirSkyTrim 1 makes the mesh in 15 pieces and
draws only those that hold puffs, none while no puff can stand in the picture. Both 0 as they come, both live.

night-speed.sh's airsky() flies a raid with the engine's bill running and the settings taking turns (once, trim, both,
the launch's own picture between every two) and gputurns.py sets each window's passes against the base windows beside
it. A raid that holds 60 a second says 14.0 ms for the chip in every window, so the price is read in the passes: the
clouds are see-through, their painting stands in GPU/Translucency.

This reader says, setting by setting: whether the game laid the mesh that way at all (its own line "Air battle sky:
every puff painted ..."), whether the Mac's M_CloudTurned is too old for the single coat (the game's Warning: then
"once" changed nothing and its figure is no price), what the see-through pass and all the chip's passes together
saved, and which other pass moved by 0.05 ms or more. A GAIN where the saving is 0.05 ms or more and over twice its
error, A LOSS where it is as far below nothing, else NOT TO BE TOLD. Whether the pictures are the same is not told
here: the held stills beside the flight are for the eye.

With the log alone: a raid flown with both cuts on from the launch (night-speed.sh's airskywhole(), asked for by the
graphics thread). That is the one flight in which the lean mesh is laid as the battle opens, and the one long enough
for the game's own count every 30 s: how many of the 15 pieces were drawn, and in how many frames no cloud at all.
The battle's first laying must be the lean one, else NO READING.

Run with python3 -I. Standard library only.
"""
import re
import sys

LAID = re.compile(r"Air battle sky: every puff painted (once|twice)[^(]*\(tc\.Speed\.AirSkyOnce\); the clouds' mesh made in (\d+) pieces?, (\d+) triangles \(tc\.Speed\.AirSkyTrim (on|off)")
OLD = "this M_CloudTurned was made before it"
TRIM = re.compile(r"Air battle sky, \d+ s \(tc\.Speed\.AirSkyTrim\): (\d+) of the mesh's (\d+) pieces drawn, (\d+) puffs laid of (\d+) puffs' room; none drawn in (\d+) frames of (\d+)")
HEAD = re.compile(r"^== (.+?): (\d+) windows")
ROW = re.compile(r"^   (\S+)\s+(-?[\d.]+) ->\s+(-?[\d.]+)\s+saved\s+([+-][\d.]+) give or take ([\d.]+)")
ALL = re.compile(r"^   ALL PASSES \(without Unaccounted\)\s+saved\s+([+-][\d.]+) give or take ([\d.]+)")
HELD = re.compile(r"Whole look timing: view (\d+), (.+?): still ")
SETS = {"once": (True, False), "trim": (False, True), "both": (True, True)}  # (a setting's name: one face, pieces)
LEAST = 0.05


def game(path):
    """What the game says of its sky: each laying (one face, pieces), the old paint's warning, the trim's counts, the stills."""
    laid, old, trims, held = [], False, [], {}
    for line in open(path, errors="replace"):
        m = LAID.search(line)
        if m:
            laid.append((m[1] == "once", m[4] == "on", int(m[2]), int(m[3])))
        elif OLD in line:
            old = True
        else:
            m = TRIM.search(line)
            if m:
                trims.append(tuple(int(x) for x in m.groups()))
            m = HELD.search(line)
            if m:
                held.setdefault(int(m[1]), []).append(m[2])
    return laid, old, trims, held


def turns(path):
    """gputurns.py's lines by setting: its windows, every column's (base, setting, saved, error), and all passes together."""
    found, name = {}, None
    for line in open(path, errors="replace"):
        h = HEAD.match(line)
        if h:
            name = h[1]
            found[name] = dict(windows=int(h[2]), rows={}, all=None)
            continue
        if name is None:
            continue
        a = ALL.match(line)
        if a:
            found[name]["all"] = (float(a[1]), float(a[2]))
            continue
        r = ROW.match(line)
        if r:
            found[name]["rows"][r[1]] = tuple(float(x) for x in r.groups()[1:])
    return found


def word(saved, err, windows):
    if windows < 2:
        return "ONE WINDOW: a hint"
    if saved >= LEAST and saved > 2 * err:
        return "A GAIN"
    if saved <= -LEAST and -saved > 2 * err:
        return "A LOSS"
    return "NOT TO BE TOLD" if abs(saved) >= LEAST else "nothing to be seen"


def counted(trims):
    bare, frames = sum(x[4] for x in trims), sum(x[5] for x in trims)
    return (f"the trim by the game's own count ({len(trims)} lines of 30 s): {min(x[0] for x in trims)} to {max(x[0] for x in trims)} of the mesh's {trims[-1][1]} pieces drawn, "
            f"{trims[-1][2]} puffs laid of {trims[-1][3]}; no cloud drawn at all in {bare} frames of {frames}" + (f" ({100 * bare / frames:.0f} %)" if frames else ""))


def whole(path):
    """A raid with both cuts on from the launch: how its sky was laid as it opened, and the trim's own count."""
    name = path.rsplit("/", 1)[-1]
    laid, old, trims, _ = game(path)
    if not laid:
        print(f"== {name}: NO READING: the game has no line \"Air battle sky: every puff painted\" (a game without the two switches, no air battle, or the switches were not on)")
        return 0
    once, pieces, n, faces = laid[0]
    if not (once and pieces):
        print(f"== {name}: NO READING OF THE OPENING: the battle's first laying is not the lean one (painted {'once' if once else 'twice'}, {n} piece{'s' if n != 1 else ''}, {faces} triangles, the trim {'on' if pieces else 'off'}): the switches did not hold as it opened")
    else:
        print(f"== {name}: THE RAID OPENED WITH BOTH CLOUD CUTS: its first laying is the lean one (painted once, {n} pieces, {faces} triangles), laid {len(laid)} time{'s' if len(laid) != 1 else ''} in all"
              + (" (MORE THAN ONCE: something turned a switch in the raid)" if len(laid) > 1 else ""))
    if old:
        print("   THE MAC'S M_CloudTurned IS OLDER THAN THE SINGLE COAT (the game's own Warning): every puff was still painted twice. Make it again (Tools/build_content.sh with TC_REBUILD=M_CloudTurned) and fly once more")
    print("   " + (counted(trims) if trims else "NO LINE OF THE TRIM'S COUNT (the game writes one every 30 s while the trim is on: a raid under 30 s, or the trim was off)"))
    print("   The raid's first still must show its clouds: this is the one flight in which the battle itself never made the old mesh")
    return 0


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not args:
        print(__doc__)
        return 2
    if len(args) == 1:
        return whole(args[0])
    name = args[0].rsplit("/", 1)[-1]
    laid, old, trims, held = game(args[0])
    told = turns(args[1])
    if not laid:
        print(f"== {name}: NO READING: the game has no line \"Air battle sky: every puff painted\" (a game without the two switches, no air battle, or neither switch was ever turned)")
        return 0
    if not told:
        print(f"== {name}: NO READING: no setting's windows in the bill (the turns never began, or the CSV holds none of them)")
        return 0
    print(f"== WHAT THE AIR BATTLE'S CLOUD CUTS SAVE, ms of the graphics chip a frame, pass by pass ({name}; the game laid its cloud mesh anew {len(laid)} times)")
    if old:
        print("   THE MAC'S M_CloudTurned IS OLDER THAN THE SINGLE COAT (the game's own Warning): with tc.Speed.AirSkyOnce every puff was still painted twice. Make it again (Tools/build_content.sh with TC_REBUILD=M_CloudTurned) and fly once more; \"once\" below is no price")
    gains = []
    for turn, t in told.items():
        face, pieces = SETS.get(turn, (None, None))
        if face is None:
            acted, how = True, ""
        else:
            ways = [x for x in laid if x[0] == face and x[1] == pieces]
            acted = bool(ways)
            how = (f"; the game laid it so {len(ways)} times, {ways[-1][2]} piece{'s' if ways[-1][2] != 1 else ''}, {ways[-1][3]} triangles" if acted
                   else "; THE GAME NEVER LAID IT SO: the setting did not act, its figures are no price")
        print(f"   {turn}: {t['windows']} windows{how}")
        see = t["rows"].get("GPU/Translucency")
        if see:
            said = word(see[2], see[3], t["windows"]) if acted and not (old and face) else "no price"
            print(f"      the see-through pass (GPU/Translucency)  {see[0]:6.2f} -> {see[1]:6.2f}   saved {see[2]:+.2f} give or take {see[3]:.2f}   {said}")
            if said == "A GAIN":
                gains.append(f"{turn} {see[2]:.2f}")
        else:
            print("      the see-through pass (GPU/Translucency)  NOT IN THE BILL (gputurns.py was not run with -v, or the engine names the pass otherwise)")
        if t["all"]:
            print(f"      all the chip's passes together                             saved {t['all'][0]:+.2f} give or take {t['all'][1]:.2f}   {word(t['all'][0], t['all'][1], t['windows']) if acted else 'no price'}")
        moved = sorted(((k, v) for k, v in t["rows"].items() if k.startswith("GPU/") and k not in ("GPU/Translucency", "GPU/Unaccounted") and abs(v[2]) >= LEAST and abs(v[2]) > 2 * v[3]), key=lambda kv: -abs(kv[1][2]))
        if moved:
            print("      other passes that moved: " + ", ".join(f"{k[4:]} {v[2]:+.2f}" for k, v in moved[:6]))
    if trims:
        print("   " + counted(trims))
    if held:
        print("   held views for the eye: " + "; ".join(f"view {n} under {', '.join(names)}" for n, names in sorted(held.items())) + ". The stills of one view must be the same picture")
    print("== " + (f"A GAIN in the see-through pass: {', '.join(gains)} ms. " if gains else "NO GAIN TOLD in the see-through pass. ") + "Look at the held stills before either switch goes to 1: a cloud a shade thinner, or one missing at the picture's edge, is the graphics thread's to hear")
    return 0


if __name__ == "__main__":
    sys.exit(main())
