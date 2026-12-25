#!/usr/bin/env python3
"""The shapes the ships are built of (Face, Quad, Rod, Limb, Pillar, Ball, Stack, Disc), cut out of the game's own
Campaign/CampaignMiniatures.cpp for built_ships.cpp, each from its first line to its closing brace. What lays a town's
house on its sheet (`if (bTrim) { ... }`) is left out: no ship has it. Each must be found once, or the cut fails.

Usage: python3 -I -B cut_shapes.py <CampaignMiniatures.cpp> <out file>
"""

import re
import sys


def whole(text, start):
    """The index just past the brace that closes the first block opened at or after start."""
    depth = 0
    for at in range(text.index("{", start), len(text)):
        depth += (text[at] == "{") - (text[at] == "}")
        if depth == 0:
            return at + 1
    raise SystemExit("cut_shapes: a block does not close")


def main():
    with open(sys.argv[1], encoding="utf-8") as source:
        text = source.read()
    out = []
    for name in ("Face", "Quad", "Rod", "Limb", "Pillar", "Ball", "Stack", "Disc"):
        found = [m.start() for m in re.finditer(r"^void FMiniatureMesh::%s\(" % name, text, re.M)]
        if len(found) != 1:
            raise SystemExit("cut_shapes: %s found %d times" % (name, len(found)))
        shape = text[found[0]:whole(text, found[0])]
        while True:
            trim = re.search(r"^\t+if \(bTrim\)\n", shape, re.M)
            if not trim:
                break
            shape = shape[:trim.start()] + shape[whole(shape, trim.end()):].lstrip("\n")
        out.append(shape)
    with open(sys.argv[2], "w", encoding="utf-8") as cut:
        cut.write("\n\n".join(out) + "\n")


main()
