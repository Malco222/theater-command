#!/usr/bin/env python3
"""Puts air_tracer_picture's linear light through the game's road, roughly: the scene drawn at 1077 points across, bloom
(CampaignCameraPawn: intensity 0.4, over a threshold of 1.1), the upscale to the window, the film curve and grade
(tools/battle-fx/game_curve.py). A SKETCH, checked only against the Mac's pictures of 15 and 16 December 2026.

    python3 -I Tools/air_show/tracer_picture.py <in.f32> <out.png> [out width, 1441]
"""
import importlib.util
import pathlib
import sys

import numpy as np
from PIL import Image

HERE = pathlib.Path(__file__).resolve()
SPEC = importlib.util.spec_from_file_location("game_curve", HERE.parents[4] / "tools/battle-fx/game_curve.py")
CURVE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CURVE)
OVER = 3


def each(a, f):
    return np.stack([np.asarray(f(Image.fromarray(a[..., k].astype(np.float32), "F"))) for k in range(3)], -1)


def blur(a, r):
    # (Pillow blurs no float pictures: a gaussian by hand, each way in turn)
    n = int(3 * r) + 1
    k = np.exp(-0.5 * (np.arange(-n, n + 1) / r) ** 2)
    k /= k.sum()
    for way in (0, 1):
        pad = [(0, 0)] * 3
        pad[way] = (n, n)
        p = np.pad(a, pad, "edge")
        size = a.shape[way]
        a = sum(w * np.take(p, range(i, i + size), way) for i, w in enumerate(k))
    return a


def road(path, wide=1441):
    raw = np.fromfile(path, dtype=np.uint8)
    w, h = np.frombuffer(raw[:8].tobytes(), dtype=np.int32)
    a = np.frombuffer(raw[8:].tobytes(), dtype=np.float32).reshape(h, w, 3)
    a = a.reshape(h // OVER, OVER, w // OVER, OVER, 3).mean((1, 3))
    # (a moving, see-through piece keeps no history in the upscaler: it comes out about a drawn point softer)
    a = blur(a, 0.9)
    hot = np.maximum(a - 1.1, 0.0)
    a = a + 0.4 * (0.35 * blur(hot, 1.5) + 0.25 * blur(hot, 4.0) + 0.15 * blur(hot, 10.0))
    high = round(wide * a.shape[0] / a.shape[1])
    a = np.maximum(each(a, lambda i: i.resize((wide, high), Image.BICUBIC)), 0.0)
    out = CURVE.lands(a.reshape(-1, 3).astype(float)).reshape(high, wide, 3)
    return Image.fromarray(np.round(out).astype(np.uint8))


if __name__ == "__main__":
    road(sys.argv[1], int(sys.argv[3]) if len(sys.argv) > 3 else 1441).save(sys.argv[2])
