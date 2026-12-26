#!/usr/bin/env python3
"""Source/TheaterCommand/Effects/TheaterFxCuts.inl: how far each picture of the filmed smoke, fire, water, bursts and debris
reaches, so that the effects kit can cut a piece to what it shows (TheaterFx::Battle::SetTightFilm, tc.Speed.TightFilm).

A film's picture is a square or an upright oblong, and the smoke in it is a ragged ball: a quarter of it shows nothing, and
half and more once the smoke is eaten away from its edges in (the material's Wear.x). The graphics chip works out every spot
of a piece all the same, layer over layer. So for each picture, and for some depths of eating, this writes how far what is
left reaches from the picture's middle in twelve directions, the border and MARGIN of the picture beyond it (for the
neighbouring dots a spot is mixed from, for its smaller copies in the distance, and for the shake M_LandFire gives smoke right
before the lens). The kit makes a corner between each two neighbouring directions, twelve in all, which is as many as a
piece's rim has (game.puff_sides of battle-fx.json).

    python3 -I Tools/film_cuts/make_cuts.py            writes it again (after any sheet is painted anew)
    python3 -I Tools/film_cuts/make_cuts.py --check    says whether it fits the sheets that are here

Needs numpy and Pillow. No engine, no network.
"""
import math
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
OUT = os.path.join(os.path.dirname(TOOLS), "Source", "TheaterCommand", "Effects", "TheaterFxCuts.inl")
WAYS = 12
MARGIN = 0.0235  # of the picture's width and height (six dots of 256)
STEPS = 4094  # (the numbers from 1 on, for -0.75 to 0.75 of a picture; 0: nothing is left to see)

# name, what a piece says it is (Battle::Films, its first number), sheet, the part of the sheet (left, top, right, bottom, of 1),
# pictures across and down in that part, and the depths of eating
FILMS = (
    ("SeaFlames", 1, "sea_fire/T_SeaFire.png", (0.0, 0.0, 1.0, 0.5), 16, 4, (0.0,)),
    ("Smoke", 2, "sea_fire/T_SeaFire.png", (0.0, 0.5, 1.0, 1.0), 16, 8, (0.0, 0.15, 0.3, 0.45, 0.6, 0.75)),
    ("LandFlames", 3, "battle_fire/T_LandFire.png", (0.0, 0.0, 1.0, 1.0), 8, 8, (0.0,)),
    ("AirFlames", 4, "battle_fire/T_AirFire.png", (0.0, 0.0, 1.0, 1.0), 4, 16, (0.0,)),
    ("Water", 5, "sea_splash/T_SeaSplash.png", (0.0, 0.0, 1.0, 1.0), 16, 8, (0.0, 0.12)),
    ("Bursts", 6, "land_burst/T_LandBurst.png", (0.0, 0.0, 1.0, 1.0), 16, 8, (0.0, 0.2, 0.4)),
    ("Debris", 7, "ship_debris/T_ShipDebris.png", (0.0, 0.0, 1.0, 0.875), 8, 7, (0.0,)),
    ("Pieces", 8, "ship_debris/T_ShipDebris.png", (0.0, 0.875, 1.0, 1.0), 32, 4, (0.0,)),
    ("Fling", 9, "sea_splash/T_SeaFling.png", (0.0, 0.0, 1.0, 1.0), 8, 8, (0.0, 0.12)),
)


def reach(seen):
    """How far what is seen (a picture's dots, true where it shows) reaches from its middle, one number a way."""
    high, wide = seen.shape
    rows = np.flatnonzero(seen.any(axis=1))
    if rows.size == 0:
        return None
    # (the first and last dot of each row are enough for any way out)
    left = seen[rows].argmax(axis=1)
    right = wide - seen[rows][:, ::-1].argmax(axis=1)
    across = np.concatenate((left, right, left, right)) / wide
    down = np.concatenate((rows, rows, rows + 1, rows + 1)) / high
    aside = np.where(np.arange(across.size) // rows.size % 2 == 0, -MARGIN, MARGIN)
    along = np.where(np.arange(across.size) < 2 * rows.size, -MARGIN, MARGIN)
    u = np.clip(across + aside, 0.0, 1.0) - 0.5
    v = np.clip(down + along, 0.0, 1.0) - 0.5
    turns = 2.0 * math.pi * np.arange(WAYS) / WAYS
    return (u[:, None] * np.cos(turns) + v[:, None] * np.sin(turns)).max(axis=0)


def written():
    sheets = {}
    lines = ["// How far each picture of the filmed smoke, fire, water, bursts and debris reaches from its middle, twelve ways round",
             "// from the right on by way of the foot, three hexadecimal digits a way: 1 to 4095 for -0.75 to 0.75 of a picture, 0 where",
             "// nothing is left to see. Written by Tools/film_cuts/make_cuts.py out of the sheets; not by hand. Part of TheaterFxCore.cpp",
             "// (Battle::SetTightFilm); not a file of its own to build.", ""]
    for name, kind, sheet, part, across, down, eaten in FILMS:
        if sheet not in sheets:
            sheets[sheet] = np.asarray(Image.open(os.path.join(TOOLS, sheet)))[:, :, 3]
        high, wide = sheets[sheet].shape
        cover = sheets[sheet][round(part[1] * high):round(part[3] * high), round(part[0] * wide):round(part[2] * wide)]
        tall, broad = cover.shape[0] // down, cover.shape[1] // across
        lines.append(f"constexpr double Eaten{name}[] = {{ {', '.join(f'{at:g}' if at else '0.0' for at in eaten)} }};")
        lines.append(f"constexpr const char* Cuts{name}[] = {{ // {across * down} pictures, each eaten away so far, one after another")
        for of in range(across * down):
            top, left = of // across * tall, of % across * broad
            picture = cover[top:top + tall, left:left + broad]
            row = []
            for at in eaten:
                far = reach(picture > at * 255.0)
                row.append("000" * WAYS if far is None else "".join(f"{1 + min(STEPS, max(0, math.ceil((one + 0.75) / 1.5 * STEPS - 1e-9))):03x}" for one in far))
            lines.append("\t" + ", ".join(f'"{one}"' for one in row) + ",")
        lines.append("};")
    return "\n".join(lines) + "\n"


def main():
    text = written()
    if "--check" in sys.argv[1:]:
        with open(OUT, encoding="utf-8") as file:
            same = file.read() == text
        print("film_cuts: the table fits the sheets" if same else "film_cuts: a sheet was painted anew: run Tools/film_cuts/make_cuts.py")
        return 0 if same else 1
    with open(OUT, "w", encoding="utf-8", newline="\n") as file:
        file.write(text)
    print(f"film_cuts: wrote {OUT} ({len(text)} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
