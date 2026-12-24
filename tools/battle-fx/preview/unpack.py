#!/usr/bin/env python3
"""A filmed fire's sheet unpacked for fxpreview (FX_FILM_LAND, FX_FILM_AIR): python3 unpack.py T_LandFire.png land.bin"""
import sys

import numpy as np
from PIL import Image

sheet = Image.open(sys.argv[1]).convert("RGBA")
with open(sys.argv[2], "wb") as out:
    out.write(np.array(sheet.size, np.int32).tobytes() + sheet.tobytes())
