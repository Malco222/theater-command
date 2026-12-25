"""Writes a map's coasts, provinces, lakes, rivers, towns and railways as lines for mouths_test (see run.sh): rivers.py out whole.json rivers.json rails.json [Europe's three]"""
import json
import sys


def line(kind, points):
    return kind + " " + " ".join(f"{p[0]} {p[1]}" for p in points) + "\n"


with open(sys.argv[1], "w") as out:
    maps = [sys.argv[k:k + 3] for k in range(2, len(sys.argv), 3)]
    for chart, _, _ in reversed(maps):
        chart = json.load(open(chart))
        for poly in chart["land"]:
            out.write(line("C", poly[0] if isinstance(poly[0][0], list) else poly))
        for r in chart["regions"]:
            out.write(f"T {r['x']} {r['y']} {r['name']}\n")
            for poly in r["polys"]:
                out.write(line("R", poly[0]))
        for lake in chart.get("lakes", []):
            out.write(line("L", lake["outline"]))
    for _, rivers, rails in reversed(maps):
        for river in json.load(open(rivers))["rivers"]:
            out.write(f"N {river['name']}|{river.get('into', '')}\n" + line("V", river["pts"]))
