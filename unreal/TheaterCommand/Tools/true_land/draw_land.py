#!/usr/bin/env python3
"""A picture of the trees, their shade and the rivers that land_test planted and laid in its own country, drawn as the
graphics chip draws them, to look at them without the engine: land_test land out.txt && draw_land.py out.txt land.png
[map x] [map y] [distance]. The rivers, tracks and bridges round a place of Europe, without trees: land_test bridges
rivers.txt net.txt <x> <y> out.txt && draw_land.py out.txt bridges.png 120 120 500. Needs numpy and Pillow."""
import sys

import numpy as np
from PIL import Image

WIDE, HIGH, FOCAL, PITCH = 1600, 1000, 1500.0, 0.75
x, y, far = [float(value) for value in (sys.argv[3:6] or (70, 135, 1500))]
right, up = np.array([0.0, 1.0, 0.0]), np.array([np.sin(PITCH), 0.0, np.cos(PITCH)])
ahead = np.array([np.cos(PITCH), 0.0, -np.sin(PITCH)])
focus = np.array([(120 - y) * 10, (x - 120) * 10, 15.0])
eye = focus - ahead * far
lamp = -np.array([np.cos(np.radians(34)) * np.cos(np.radians(69)), np.cos(np.radians(34)) * np.sin(np.radians(69)), -np.sin(np.radians(34))])
picture, depth = np.zeros((HIGH, WIDE, 3), np.float32), np.full((HIGH, WIDE), 1e9, np.float32)


def seen(points):
    away = points - eye
    deep = away @ ahead
    return np.stack([WIDE / 2 + FOCAL * (away @ right) / deep, HIGH / 2 - FOCAL * (away @ up) / deep, deep], -1)


faces, trees = {"ground": [], "dark": [], "water": []}, []
for line in open(sys.argv[1]):
    word, rest = line.split(" ", 1)
    (trees if word == "tree" else faces[word]).append(np.fromstring(rest, sep=" "))
for what in ("ground", "dark", "water"):
    corners = np.array(faces[what]).reshape(-1, 3, 7)
    on = seen(corners[..., :3])
    keep = (on[..., 2] > 10).all(1) & (on[..., 0].max(1) > 0) & (on[..., 0].min(1) < WIDE) & (on[..., 1].max(1) > 0) & (on[..., 1].min(1) < HIGH)
    for (a, b, c), corner in zip(on[keep], corners[keep]):
        x0, x1 = max(int(min(a[0], b[0], c[0])), 0), min(int(max(a[0], b[0], c[0])) + 1, WIDE)
        y0, y1 = max(int(min(a[1], b[1], c[1])), 0), min(int(max(a[1], b[1], c[1])) + 1, HIGH)
        area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if x1 <= x0 or y1 <= y0 or abs(area) < 1e-6:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
        v = ((gx - a[0]) * (c[1] - a[1]) - (gy - a[1]) * (c[0] - a[0])) / area
        w = ((b[0] - a[0]) * (gy - a[1]) - (b[1] - a[1]) * (gx - a[0])) / area
        deep = a[2] + (b[2] - a[2]) * v + (c[2] - a[2]) * w
        within = (v >= 0) & (w >= 0) & (v + w < 1) & (deep < depth[y0:y1, x0:x1] + (0.01 if what != "ground" else 0))
        ink = corner[0, 3:] + (corner[1, 3:] - corner[0, 3:]) * v[..., None] + (corner[2, 3:] - corner[0, 3:]) * w[..., None]
        part = picture[y0:y1, x0:x1]
        if what == "dark":
            part *= 1 - within[..., None] * ink[..., 3:] / 255
            continue
        colour = (ink[..., :3] / 255) ** 2.2
        if what == "water":
            colour = colour * np.array([0.42, 0.62, 0.78])  # (land_test's RiverDayTint)
        else:
            n = np.cross(corner[1, :3] - corner[0, :3], corner[2, :3] - corner[0, :3])
            n = n / np.linalg.norm(n) * (1 if n[2] > 0 else -1)
            colour = colour * (0.45 + 1.1 * max(0.0, float(n @ lamp)))
            depth[y0:y1, x0:x1][within] = deep[within]
        part[within] = colour[within]
def save():
    Image.fromarray((np.clip(picture * 1.6, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)).save(sys.argv[2])


if not trees:
    save()
    sys.exit()
side = 2048 if len(open(sys.argv[1] + ".sheet", "rb").read()) == 2048 * 2048 * 4 else 1024
sheet = np.fromfile(sys.argv[1] + ".sheet", np.uint8).reshape(side, side, 4).astype(np.float32) / 255
trees = np.array(trees)
on = seen(trees[:, :3] - ahead * 3.0)
order = [k for k in np.argsort(-on[:, 2]) if -40 < on[k, 0] < WIDE + 40 and -40 < on[k, 1] < HIGH + 40 and on[k, 2] > 10]
for k in order:
    (sx, sy, deep), (_, _, _, hw, hh, u0, v0, u1, v1, r, g, b) = on[k], trees[k]
    w, h = hw * FOCAL / deep, hh * FOCAL / deep
    x0, x1, y0, y1 = max(int(sx - w), 0), min(int(sx + w) + 1, WIDE), max(int(sy - h), 0), min(int(sy + h) + 1, HIGH)
    if x1 <= x0 or y1 <= y0:
        continue
    s, t = (np.arange(x0, x1) + 0.5 - (sx - w)) / (2 * w), (np.arange(y0, y1) + 0.5 - (sy - h)) / (2 * h)
    dots = np.zeros((len(t), len(s), 4), np.float32)
    for dt in (-0.3, 0, 0.3):
        for ds in (-0.3, 0, 0.3):
            rows = np.clip(((v0 + (v1 - v0) * (t + dt / (2 * h))) * side).astype(int), 0, side - 1)
            columns = np.clip(((u0 + (u1 - u0) * (s + ds / (2 * w))) * side).astype(int), 0, side - 1)
            dots += sheet[np.ix_(rows, columns)] / 9
    nx, ny = dots[..., 0] * 2 - 1, dots[..., 1] * 2 - 1
    nz = np.sqrt(np.clip(1 - nx * nx - ny * ny, 0, 1))
    lit = np.clip(nx * (right @ lamp) + ny * (up @ lamp) - nz * (ahead @ lamp), 0, 1)
    colour = (np.array([r, g, b]) / 255) ** 2.2 * dots[..., 2:3] * (0.45 + 1.1 * lit[..., None])
    within = (dots[..., 3] > 0.45) & (depth[y0:y1, x0:x1] > deep)
    picture[y0:y1, x0:x1][within] = colour[within]
save()
