"""Writes a map's provinces as lines for names_test (see run.sh): places.py map.json out"""
import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "true_seats"))


def area_middle(ring):
    twice, cx, cy = 0.0, 0.0, 0.0
    for (ax, ay), (bx, by) in zip(ring, ring[1:] + ring[:1]):
        cross = ax * by - bx * ay
        twice, cx, cy = twice + cross, cx + (ax + bx) * cross, cy + (ay + by) * cross
    return abs(twice) / 2, (cx / (3 * twice), cy / (3 * twice)) if twice else ring[0]


def roofs():
    """(the towns' reach is worked out where the seats' test works it out: its towns.py, less the lines that run it)"""
    text = open(os.path.join(sys.path[0], "towns.py")).read()
    space = {}
    exec("import math\n" + text[text.index("def off("):text.index("with open(sys.argv[4]")], space)
    return space["roofs"]


reach = roofs()
with open(sys.argv[2], "w") as out:
    for r in json.load(open(sys.argv[1]))["regions"]:
        flags = r["flags"]
        middle = max((area_middle(poly[0]) for poly in r["polys"]), key=lambda each: each[0])[1]
        out.write(f"T {r['id']} {r['fac']} {r['vp']} {int(bool(flags.get('port')))} {int(bool(flags.get('oil')))} {int('cap' in flags)} {int(r['terrain'] == 'urban')} {r['x']} {r['y']} {middle[0]} {middle[1]} {reach(r):.2f} {len(r['nb'])} {' '.join(map(str, r['nb']))} {r['owner']} {r['name']}\n")
        for poly in r["polys"]:
            out.write(f"R {r['id']} " + " ".join(f"{p[0]} {p[1]}" for p in poly[0]) + "\n")
