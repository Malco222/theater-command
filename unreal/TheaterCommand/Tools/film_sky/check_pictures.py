#!/usr/bin/env python3
"""Checks the five film skies that Tools/film_sky/make.sh keeps in Tools/land_look: there, of the right size, going on
round the horizon without a seam, with the sun's own place clear, as much cloud as such a day has and no small hole low
down in closed cloud, which looks like a balloon, and no rim against a low sun that outshines its cloud many times over.
make.sh check."""
import os
import sys

import numpy as np
from PIL import Image

import pack

LOOK = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "land_look")
# (wide, the sun's height, the least and the most cloud over the whole picture)
SKIES = {"Fair": (8192, 40, 0.10, 0.75), "Towers": (8192, 40, 0.25, 0.85), "Low": (8192, 15, 0.25, 0.85), "Deck": (4096, None, 0.93, 1.0), "Dry": (8192, 30, 0.05, 0.45)}
faults = 0


def check(good, what):
    global faults
    print(("ok  " if good else "FAIL"), what)
    faults += not good


for name, (wide, sun, least, most) in SKIES.items():
    path = os.path.join(LOOK, f"T_LandSky{name}.png")
    if not os.path.isfile(path):
        check(False, f"{name}: {path} is missing (Tools/film_sky/make.sh {name})")
        continue
    sky = np.asarray(Image.open(path)).astype(np.float32) / 255.0
    high = wide // 8
    check(sky.shape == (high, wide, 4), f"{name}: {sky.shape[1]} x {sky.shape[0]}, four parts")
    cover = sky[..., 3]
    check(least <= cover.mean() <= most, f"{name}: {cover.mean() * 100:.0f}% of the picture is cloud")
    # (where there is cloud: the rest is filled in, and not seen)
    seam = (np.abs(sky[:, 0] - sky[:, -1]) * cover[:, :1]).mean()
    step = (np.abs(np.diff(sky[:, :40], axis=1)) * cover[:, 1:40, None]).mean()
    check(seam < 3 * step + 0.001, f"{name}: no seam where it meets itself ({seam:.4f} against {step:.4f} a dot)")
    # (a dry land's few clouds all lie low, where the rims are held)
    check(sky[..., 0][cover > 0.5].max() > (0.55 if name == "Dry" else 0.7) or name == "Deck", f"{name}: the sun lights some of it")
    holes = pack.close_holes(sky.astype(np.float64))[1]
    check(holes == 0, f"{name}: no small holes low in closed cloud ({holes}; pack.py --holes closes them)")
    row = int((1.0 - 0.5 * (np.sqrt(1 + 4 * 4 / 45) - 1)) * high)
    rim = ((4 * sky[row:, :, 0] ** 2) ** 1.5)[cover[row:] > 0.3].max(initial=0.0)
    check(rim < pack.LOW_RIM[1] + 0.1, f"{name}: under {pack.LOW_RIM[0]:.0f} degrees no rim is brighter than {rim:.1f} times a lit side")
    if sun is not None:
        for up in (sun, sun + 10, sun + 20):
            row = int((1.0 - 0.5 * (np.sqrt(1 + 4 * up / 45) - 1)) * high)
            about = max(2, wide // 180)
            place = np.concatenate([cover[row - 8:row + 8, -about:], cover[row - 8:row + 8, :about]], 1)
            check(place.mean() < 0.6, f"{name}: the sun shows at {up} degrees ({place.mean() * 100:.0f}% covered)")
sys.exit(1 if faults else 0)
