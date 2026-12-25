"""Writes a map's provinces, towns, rivers and railways as lines for seats_test (see run.sh): towns.py map.json rails.json rivers.json out"""
import json
import math
import sys

regions = json.load(open(sys.argv[1]))["regions"]
rails = json.load(open(sys.argv[2]))["links"]
rivers = json.load(open(sys.argv[3]))["rivers"]


def off(x, y, ring):
    """How far a point is from a ring's nearest side."""
    best = 1e9
    for (ax, ay), (bx, by) in zip(ring, ring[1:] + ring[:1]):
        dx, dy = bx - ax, by - ay
        t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / ((dx * dx + dy * dy) or 1.0)))
        best = min(best, math.hypot(x - ax - t * dx, y - ay - t * dy))
    return best


def inside(x, y, r):
    for poly in r["polys"]:
        held = False
        for ring in poly:
            for (ax, ay), (bx, by) in zip(ring, ring[1:] + ring[:1]):
                if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
                    held = not held
        if held:
            return True
    return False


def roofs(r):
    """How far a town's last roofs reach: ACampaignMapActor's FirstTownRadius times TownSpread, less only its rule for two towns that touch."""
    flags = r["flags"]
    big = flags.get("cap") or r["terrain"] == "urban" or r["vp"] >= 2 or r["fac"] >= 2
    if not (big or r["vp"] > 0 or r["fac"] > 0 or flags.get("oil") or flags.get("port")):
        return 3.0
    first, wanted = (10.1, 1.75) if flags.get("cap") else (8.5, 1.4) if r["terrain"] == "urban" else (6.4, 1.25) if big else (4.4, 1.2)
    room = min(off(r["x"], r["y"], ring) for poly in r["polys"] for ring in poly)
    if room * 0.95 < first * wanted:
        held = sum(inside(r["x"] + math.cos(k * math.tau / 24) * first * wanted * 0.75, r["y"] + math.sin(k * math.tau / 24) * first * wanted * 0.75, r) for k in range(24))
        if held * 100 < 24 * 58:
            wanted = min(max(room * 0.95 / first, 1.0), wanted)
    return first * wanted


with open(sys.argv[4], "w") as out:
    for r in regions:
        out.write(f"T {r['id']} {r['fac']} {int(bool(r['flags'].get('port')))} {r['x']} {r['y']} {roofs(r):.2f} {r['name']}\n")
        for poly in r["polys"]:
            out.write(f"R {r['id']} " + " ".join(f"{p[0]} {p[1]}" for p in poly[0]) + "\n")
    for river in rivers:
        for a, b in zip(river["pts"], river["pts"][1:]):
            out.write(f"V {a[0]} {a[1]} {b[0]} {b[1]}\n")
    at = {r["id"]: r for r in regions}
    for a, b, x, y in rails:
        for end in (a, b):
            if end in at:
                out.write(f"L {at[end]['x']} {at[end]['y']} {x} {y}\n")
