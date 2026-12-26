#!/usr/bin/env python3
"""Did a cut piece lose anything that showed? film_cuts_test writes out the filmed pieces it cut (which film, how far in it, how
far eaten away, and the twelve corners it was given); this lays each one's corners over the two pictures it blends and looks
for a dot that shows and lies outside them. It takes nothing from make_cuts.py or its table: only the sheets.

    python3 -I Tools/film_cuts/check_cuts.py list.txt [list.txt ...]

Needs numpy and Pillow.
"""
import os
import sys

import numpy as np
from PIL import Image

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# film: sheet, its part of the sheet (left, top, right, bottom), pictures across and down, what follows the last picture
FILMS = {
    1: ("sea_fire/T_SeaFire.png", (0.0, 0.0, 1.0, 0.5), 16, 4, "round"),
    2: ("sea_fire/T_SeaFire.png", (0.0, 0.5, 1.0, 1.0), 16, 8, "round"),
    3: ("battle_fire/T_LandFire.png", (0.0, 0.0, 1.0, 1.0), 8, 8, "round"),
    4: ("battle_fire/T_AirFire.png", (0.0, 0.0, 1.0, 1.0), 4, 16, "round"),
    5: ("sea_splash/T_SeaSplash.png", (0.0, 0.0, 1.0, 1.0), 16, 8, "round"),
    6: ("land_burst/T_LandBurst.png", (0.0, 0.0, 1.0, 1.0), 16, 8, "round"),
    7: ("ship_debris/T_ShipDebris.png", (0.0, 0.0, 1.0, 0.875), 8, 7, "stops"),
    8: ("ship_debris/T_ShipDebris.png", (0.0, 0.875, 1.0, 1.0), 32, 4, "row"),
    9: ("sea_splash/T_SeaFling.png", (0.0, 0.0, 1.0, 1.0), 8, 8, "round"),
}
MOST = 3000  # (pieces of a film looked at out of a list, evenly)
# (a dot this close to a corner's line, in parts of the picture, still counts as inside: half a dot of 256)
SLACK = 0.002


def main():
    sheets, covers = {}, {}
    looked = {}
    lost = 0
    for path in sys.argv[1:]:
        with open(path, encoding="ascii") as file:
            lines = file.read().splitlines()
        by_film = {}
        for line in lines:
            by_film.setdefault(line[0], []).append(line)
        for line in (one for many in by_film.values() for one in many[:: max(1, len(many) // MOST)]):
            told = [float(one) for one in line.split()]
            kind, frame, eaten = int(told[0]), told[1] + 0.01, told[2]
            sheet, part, across, down, ends = FILMS[kind]
            if kind not in covers:
                if sheet not in sheets:
                    sheets[sheet] = np.asarray(Image.open(os.path.join(TOOLS, sheet)))[:, :, 3]
                high, wide = sheets[sheet].shape
                covers[kind] = sheets[sheet][round(part[1] * high):round(part[3] * high), round(part[0] * wide):round(part[2] * wide)]
            cover, many = covers[kind], across * down
            tall, broad = cover.shape[0] // down, cover.shape[1] // across
            one = int(frame)
            if ends == "stops":
                pair = (min(one, many - 1), min(one + 1, many - 1))
            elif ends == "row":
                one = min(one, many - 1)
                pair = (one, one // across * across + (one % across + 1) % across)
            else:
                pair = (one % many, (one + 1) % many)
            corners = np.array(told[3:]).reshape(-1, 2)
            for of in pair:
                top, left = of // across * tall, of % across * broad
                rows, cols = np.nonzero(cover[top:top + tall, left:left + broad] > eaten * 255.0)
                if rows.size == 0:
                    continue
                if corners.size == 0:
                    lost += 1  # (folded away, and something was there)
                    continue
                u, v = (cols + 0.5) / broad, (rows + 0.5) / tall
                inside = np.ones(rows.size, dtype=bool)
                for at, to in zip(corners, np.roll(corners, -1, axis=0)):
                    run, rise = to - at
                    length = float(np.hypot(run, rise))
                    if length > 2.0 * SLACK:  # (a shorter side's way is only its corners' rounding, and its neighbours close it)
                        # (round by way of the foot to the right, up on the right: what is inside lies to the left)
                        inside &= ((v - at[1]) * run - (u - at[0]) * rise) / length <= SLACK
                lost += int(not inside.all())
            looked[kind] = looked.get(kind, 0) + 1
    told = ", ".join(f"film {kind}: {many}" for kind, many in sorted(looked.items()))
    print(f"check_cuts: {sum(looked.values())} pieces laid over their pictures ({told}): {lost} lost something that showed")
    return 1 if lost or not looked else 0


if __name__ == "__main__":
    sys.exit(main())
