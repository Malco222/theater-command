#!/usr/bin/env python3
"""foliagebill.py <game log> [more logs]: what Unreal's own list of a frame's trees and hedges says.

night-speed.sh's two CSV launches (speed-gpu-vin, speed-gpu-tula) ask the engine four times in a fight for
"foliage.LogFoliageFrame": for one frame it writes a line for every level of detail of every hierarchically instanced
mesh it draws (the field's trees, hedge shrubs, houses and the like: LandThing_<shape>_<kind>_<shade>_Mesh), once for
the picture and once for every shadow view, with the copies and triangles sent. This sums them: by view, by level of
detail, by whether the level throws a shadow, and the heaviest shapes. What is sent into a shadow view is what the
processor hands over; the graphics chip then leaves out copies that touch no page to be drawn (the CSV's VSM counts say
how many it drew). A Development build of the game writes the lines; a log without any says so.

Run with python3 -I. Standard library only.
"""
import re
import sys
from collections import defaultdict

LINE = re.compile(
    r"^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]\[\s*(\d+)\].*?"
    r"lod:(\d+)/(\d+)\s+section:(\d+)/(\d+)\s+runs:\s*(\d+)\s+inst:\s*(\d+)\s+tris:\s*(\d+)\s+"
    r"cast shadow:(\d)\s+cull:\s*(\S+)\s+shadow:(\d)\s+(\S+)\s*(.*)$")


def shape_of(path):
    """LandThing_Oak_12_4_Mesh from a mesh's path, as its shape alone: Oak."""
    name = path.rsplit(".", 1)[-1].rsplit("/", 1)[-1]
    name = re.sub(r"_Mesh$", "", name)
    m = re.match(r"LandThing_(.+)_(\d+)_(\d+)$", name)
    return m.group(1) if m else name


def read(path):
    """The log's captures: lists of lines no more than a second apart."""
    captures, last = [], None
    with open(path, "r", errors="replace") as f:
        for raw in f:
            if "cast shadow:" not in raw:
                continue
            m = LINE.match(raw.rstrip("\n"))
            if not m:
                continue
            g = m.groups()
            at = int(g[3]) * 3600 + int(g[4]) * 60 + int(g[5]) + int(g[6]) / 1000.0
            row = {
                "at": at, "clock": f"{g[3]}:{g[4]}:{g[5]}", "lod": int(g[8]), "lods": int(g[9]), "section": int(g[10]),
                "copies": int(g[13]), "tris": int(g[14]), "casts": g[15] == "1", "shadow": g[17] == "1",
                "mesh": g[18], "paint": g[19].strip(),
            }
            if last is None or at - last > 1.0 or at < last:
                captures.append([])
            captures[-1].append(row)
            last = at
    return captures


def say(n):
    return f"{n / 1e6:.2f} M" if n >= 1e6 else f"{n / 1e3:.0f} k" if n >= 1e4 else str(n)


def bill(path):
    captures = read(path)
    print(f"== {path}: {len(captures)} frames listed")
    if not captures:
        print("   no line of the engine's list (was foliage.LogFoliageFrame asked for, and is the build a Development one?)")
        return
    for number, rows in enumerate(captures, 1):
        print(f"-- frame {number} at {rows[0]['clock']} (the log's clock), {len(rows)} lines")
        for shadow in (False, True):
            mine = [r for r in rows if r["shadow"] == shadow]
            if not mine:
                print(f"   {'into the shadows' if shadow else 'in the picture'}: nothing")
                continue
            # (a shadow view may be asked more than once a frame: the most lines one mesh's level and section has)
            seen = defaultdict(int)
            for r in mine:
                seen[(r["mesh"], r["lod"], r["section"])] += 1
            views = max(seen.values())
            tris = sum(r["tris"] for r in mine)
            thrown = sum(r["tris"] for r in mine if r["casts"])
            print(f"   {'into the shadows' if shadow else 'in the picture'}: {say(tris)} triangles sent in {len(mine)} draws"
                  f"{f' over {views} views' if views > 1 else ''}; of them {say(thrown)} from levels that throw a shadow")
            by = defaultdict(lambda: [0, 0, 0])
            for r in mine:
                b = by[r["lod"]]
                b[0] += r["copies"]
                b[1] += r["tris"]
                b[2] += r["tris"] if r["casts"] else 0
            for lod in sorted(by):
                copies, t, c = by[lod]
                print(f"      level {lod}: {say(copies)} copies, {say(t)} triangles ({say(c)} throwing a shadow)")
            shapes = defaultdict(lambda: [0, 0])
            for r in mine:
                if shadow and not r["casts"]:
                    continue
                s = shapes[(shape_of(r["mesh"]), r["lod"])]
                s[0] += r["copies"]
                s[1] += r["tris"]
            top = sorted(shapes.items(), key=lambda kv: -kv[1][1])[:8]
            print("      heaviest: " + "; ".join(f"{k[0]} level {k[1]} {say(v[1])} ({say(v[0])} copies)" for k, v in top))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    for one in sys.argv[1:]:
        bill(one)
