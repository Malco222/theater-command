#!/usr/bin/env python3
"""A picture of the billows that land_test wrote out, laid as the graphics chip lays them, to look at the smoke's shapes
without the engine: land_test smoke out.txt 3.5 && draw_smoke.py out.txt smoke.png. Needs numpy and Pillow."""
import sys

import numpy as np
from PIL import Image

WIDE, HIGH, FOCAL = 1600, 1000, 1500.0
lines = [line.split() for line in open(sys.argv[1])]
eye, up = np.array(lines[0][1:4], float), np.array(lines[0][4:7], float)
right = np.array([0.0, 1.0, 0.0])
ahead = np.cross(right, up)  # (left-handed: the way the eye looks)
ahead = ahead if ahead[2] < 0 else -ahead
side = 4 * 256
sheet = np.fromfile(sys.argv[1] + ".sheet", np.uint8).reshape(-1, side, 4).astype(np.float32) / 255.0
sheet[..., :3] **= 2.2
picture = np.empty((HIGH, WIDE, 3), np.float32)
picture[:] = np.array([0.075, 0.082, 0.045])


def on_screen(points):
    away = points - eye
    deep = away @ ahead
    return np.stack([WIDE / 2 + FOCAL * (away @ right) / deep, HIGH / 2 - FOCAL * (away @ up) / deep], -1)


for line in lines[1:]:
    if line[0] == "disc":
        x, y, z, radius, r, g, b, a = map(float, line[1:])
        middle = on_screen(np.array([[x, y, z]]))[0]
        half = FOCAL * radius / np.linalg.norm(np.array([x, y, z]) - eye)
        ink, corners = np.array([r, g, b]), None
        low, high = middle - half, middle + half
    else:
        v = np.array(line[1:], float)
        corners = on_screen(v[:12].reshape(4, 3))
        u0, v0, ink, a = v[12], v[13], v[14:17] / 255.0, v[17] / 255.0
        low, high = corners.min(0), corners.max(0)
    x0, y0 = np.maximum(np.floor(low), 0).astype(int)
    x1, y1 = min(int(high[0]) + 1, WIDE), min(int(high[1]) + 1, HIGH)
    if x1 <= x0 or y1 <= y0:
        continue
    gx, gy = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
    part = picture[y0:y1, x0:x1]
    if corners is None:
        alpha = np.clip(1 - np.hypot(gx - middle[0], gy - middle[1]) / half, 0, 1)[..., None] * a
        part += (ink - part) * alpha
        continue
    e1, e2, d = corners[1] - corners[0], corners[3] - corners[0], np.stack([gx, gy], -1) - corners[0]
    det = e1[0] * e2[1] - e1[1] * e2[0]
    s, t = (d[..., 0] * e2[1] - d[..., 1] * e2[0]) / det, (d[..., 1] * e1[0] - d[..., 0] * e1[1]) / det
    within = (s >= 0) & (s < 1) & (t >= 0) & (t < 1)
    dots = sheet[np.clip(((v0 + t * 0.249) * side).astype(int), 0, side - 1), np.clip(((u0 + s * 0.249) * side).astype(int), 0, side - 1)]
    alpha = np.clip(dots[..., 3:] * a * 1.35, 0, 1) * within[..., None]  # (1.35: MapSmoke.h's Thicker, the material's Thick)
    part += (dots[..., :3] * ink - part) * alpha
Image.fromarray((np.clip(picture, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)).save(sys.argv[2])
