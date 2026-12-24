#!/usr/bin/env python3
"""Packs the sheet of clouds that film_clouds worked out (four bytes a dot, a square) into the picture the game reads, and
unpacks it again for the test. The numbers are shares of light and of cloud, not colours: they go in as they are, with
nothing said in the file about colour or gamma, and what lies under clear dots is kept.
Usage: pack.py <sheet.raw> <out.png>, or pack.py unpack <sheet.png> <out.raw> (needs numpy and Pillow)"""
import math
import sys

import numpy as np
from PIL import Image


def main():
    if sys.argv[1] == "unpack":
        with Image.open(sys.argv[2]) as picture:
            if picture.mode != "RGBA" or "gamma" in picture.info or "srgb" in picture.info or "icc_profile" in picture.info:
                sys.exit(f"{sys.argv[2]}: not a plain sheet of four numbers a dot ({picture.mode}, {sorted(picture.info)})")
            np.asarray(picture).tofile(sys.argv[3])
        return
    sheet = np.fromfile(sys.argv[1], np.uint8)
    side = math.isqrt(sheet.size // 4)
    sheet = sheet.reshape(side, side, 4)
    Image.fromarray(sheet).save(sys.argv[2], optimize=True)
    print(f"{sys.argv[2]}: {side} x {side}, {(sheet[..., 3] > 8).mean() * 100:.0f}% of it cloud")


if __name__ == "__main__":
    main()
