#!/usr/bin/env python3
"""Scenery models without their empty triangles (Content/Models/Asia, Med and East: the land battles' kit).

A leaf or a blade of grass that ends in a point was made as a four-cornered strip whose last two corners stand on the
same spot. Half of that last strip is a triangle of no area: it draws no pixel and throws no shadow, but the Mac's chip
works through its corners for every copy on the field all the same (a third of a coconut palm, a quarter of the
elephant grass). This drops them, and the points no other triangle uses.

Only a triangle with two corners on the very same spot goes. Both corners then lean alike in the wind (wind_sway in
build_content.py moves a point by where it stands and nothing else), so it has no area at any moment. One whose three
corners merely lie in a line is kept.

Run it again after a model of the kit is exported anew. A file with nothing to drop is not touched.
Usage: Tools/drop_empty_triangles.py [--check] [file or folder ...]      (--check: only says what it would do)
"""
import glob
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
MODELS = os.path.join(HERE, "..", "Content", "Models")
KITS = [os.path.join(MODELS, kit) for kit in ("Asia", "Med", "East")]
LEVELS = ("near", "mid", "far")
# numbers a point in each list a level may hold; a list not named here stops the run
WIDTH = {"points": 3, "facings": 3, "paints": 1, "sway": 1, "blend": 1, "soot": 1, "wear": 1, "part": 1}


def mend_level(level, where):
    """The level's triangles and points without the empty ones; returns how many triangles went."""
    points, triangles = level["points"], level["triangles"]
    count = len(points) // 3
    spot = [tuple(points[3 * v:3 * v + 3]) for v in range(count)]
    kept = []
    for t in range(0, len(triangles), 3):
        a, b, c = triangles[t:t + 3]
        if spot[a] != spot[b] and spot[b] != spot[c] and spot[c] != spot[a]:
            kept += [a, b, c]
    gone = (len(triangles) - len(kept)) // 3
    if gone == 0:
        return 0
    lists = {}
    for name, held in level.items():
        if name == "triangles" or not held:
            continue
        if name not in WIDTH or len(held) != WIDTH[name] * count:
            raise SystemExit(f"{where}: the list '{name}' ({len(held)} long, {count} points) is not one this tool knows; nothing was changed")
        lists[name] = held
    used = sorted(set(kept))
    to = {v: k for k, v in enumerate(used)}
    before = bounds(points)
    for name, held in lists.items():
        wide = WIDTH[name]
        level[name] = [number for v in used for number in held[wide * v:wide * v + wide]]
    level["triangles"] = [to[v] for v in kept]
    if bounds(level["points"]) != before:
        raise SystemExit(f"{where}: its size would change; nothing was changed")
    return gone


def bounds(points):
    return [(min(points[d::3]), max(points[d::3])) for d in range(3)]


def mend_file(path, check):
    with open(path, encoding="utf-8") as f:
        text = f.read()
    model = json.loads(text)
    # (a number must be written back exactly as it stood)
    tail = "\n" if text.endswith("\n") else ""
    style = next((s for s in ((",", ":"), (", ", ": ")) if json.dumps(model, separators=s, ensure_ascii=False) + tail == text), None)
    told = []
    for name in LEVELS:
        level = model.get(name)
        if not isinstance(level, dict) or not level.get("triangles"):
            continue
        was = len(level["triangles"]) // 3
        gone = mend_level(level, f"{os.path.basename(path)} {name}")
        if gone:
            told.append(f"{name} {was} to {was - gone}")
            if isinstance(model.get("triangles"), dict) and name in model["triangles"]:
                model["triangles"][name] = was - gone
    if not told:
        return False
    if style is None:
        raise SystemExit(f"{path}: this tool cannot write the file back as it was written; nothing was changed")
    out = json.dumps(model, separators=style, ensure_ascii=False) + tail
    print(f"{os.path.relpath(path, MODELS)}: {', '.join(told)} triangles; {len(text) - len(out):,} letters shorter")
    if not check:
        with open(path, "w", encoding="utf-8") as f:
            f.write(out)
    return True


def main(argv):
    check = "--check" in argv
    asked = [a for a in argv if a != "--check"] or KITS
    files = []
    for a in asked:
        files += sorted(glob.glob(os.path.join(a, "*.json"))) if os.path.isdir(a) else [a]
    done = sum(mend_file(path, check) for path in files)
    print(f"{done} of {len(files)} files {'would be' if check else 'were'} mended")


if __name__ == "__main__":
    main(sys.argv[1:])
