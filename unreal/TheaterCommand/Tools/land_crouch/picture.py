#!/usr/bin/env python3
"""Paint the poses land_crouch_test writes (each soldier a row: the old pose, crouched, ducking, flat), seen from his left.
Usage: picture.py <poses.txt> <out.png>"""
import sys

import numpy as np
from PIL import Image, ImageDraw

CELL = 420
GROUND = (226, 222, 212)
CLOTH = [(122, 116, 88), (92, 96, 70), (110, 104, 84), (70, 62, 50), (200, 168, 140), (84, 90, 72), (60, 58, 54), (126, 98, 66)]


def read(path):
    with open(path) as f:
        while True:
            head = f.readline().split()
            if not head:
                return
            name, pose, points, triangles = head[0], head[1], int(head[2]), int(head[3])
            at = np.array([f.readline().split() for _ in range(points)], float)
            tri = np.array([f.readline().split() for _ in range(triangles)], int)
            yield name, pose, at, tri


def main():
    figures = list(read(sys.argv[1]))
    rows = (len(figures) + 3) // 4
    picture = Image.new('RGB', (4 * CELL, rows * (CELL + 18)), GROUND)
    pen = ImageDraw.Draw(picture)
    light = np.array((0.45, -0.6, 0.66))
    light /= np.linalg.norm(light)
    turn = np.radians(40)
    spin = np.array(((np.cos(turn), -np.sin(turn), 0), (np.sin(turn), np.cos(turn), 0), (0, 0, 1)))
    scale = CELL / 1.95
    for k, (name, pose, at, tri) in enumerate(figures):
        x0, y0 = (k % 4) * CELL, (k // 4) * (CELL + 18)
        v = at[:, :3] @ spin.T
        x, y = x0 + CELL * 0.5 + v[:, 0] * scale, y0 + CELL - 14 - v[:, 2] * scale
        n = np.cross(v[tri[:, 1]] - v[tri[:, 0]], v[tri[:, 2]] - v[tri[:, 0]])
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        lit = 0.45 + 0.55 * np.abs(n @ light)
        for t in np.argsort(v[tri].mean(1)[:, 1]):
            ink = CLOTH[int(at[tri[t, 0], 3]) % len(CLOTH)]
            pen.polygon([(float(x[j]), float(y[j])) for j in tri[t]], fill=tuple(int(c * lit[t]) for c in ink))
        pen.line((x0, y0 + CELL - 14, x0 + CELL, y0 + CELL - 14), fill=(120, 110, 100))
        pen.text((x0 + 6, y0 + CELL), f'{name}: {pose}, {v[:, 2].max():.2f} m high', fill=(40, 30, 20))
    picture.save(sys.argv[2])


main()
