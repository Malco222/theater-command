#!/usr/bin/env python3
"""The two pictures of the campaign map's true sea (release 2, tc.Map.TrueSea; M_SeaTrue in Tools/build_content.py).

  T_MapSea.png    the sea's own surface, one square that repeats: red and green how it leans (along the wind, across it), blue
                  how high it stands, alpha where it folds over and breaks.
  T_MapFoam.png   what lies on it: red foam torn into lace, green the wind's gusts and the slicks between them (long, down the
                  wind), blue the broken edge of a surf (short runs along a shore), alpha a slow unevenness.

The waves are the ones a wind raises: a spectrum of the North Sea's shape (JONSWAP), most of it down the wind, laid out with
an inverse Fourier transform, so the square repeats without a seam. All ours: numbers, no photograph. python3 with numpy and
Pillow. Usage: make_sea_pictures.py [folder]"""
import os
import sys

import numpy as np
from PIL import Image

N = 1024


def raised(size, peak, spread, seed, short=1.0, gamma=3.3):
    """A square of sea: its heights and how far the water is pushed along x and y as it stands up. peak: how many of the
    longest waves fit in the square; spread: how closely they follow the wind (the power of the cosine)."""
    k = np.fft.fftfreq(size, 1.0 / size)
    kx, ky = np.meshgrid(k, k)
    r = np.hypot(kx, ky)
    r[0, 0] = 1.0
    w = np.sqrt(r / peak)  # (deep water: the frequency goes with the root of the wave's number)
    sharp = np.exp(-((w - 1.0) ** 2) / (2.0 * np.where(w < 1.0, 0.07, 0.09) ** 2))
    power = r ** -4.0 * np.exp(-1.25 * (peak / r) ** 2) * gamma ** sharp
    along = kx / r
    # (short waves run every way, long ones down the wind)
    turn = spread / (1.0 + 0.12 * np.maximum(r / peak - 1.0, 0.0))
    power = power * np.where(along > 0.0, along, 0.0) ** turn + power * 0.015
    power *= np.exp(-((r / (size * 0.31 * short)) ** 4))
    power[0, 0] = 0.0
    rng = np.random.default_rng(seed)
    spread_out = (rng.normal(size=(size, size)) + 1j * rng.normal(size=(size, size))) * np.sqrt(power)
    h = np.fft.ifft2(spread_out).real
    f = np.fft.fft2(h)
    scale = 1.0 / h.std()
    lean_x = np.fft.ifft2(1j * kx * f).real * scale
    lean_y = np.fft.ifft2(1j * ky * f).real * scale
    push = [np.fft.ifft2(-1j * q / r * f).real * scale for q in (kx, ky)]
    return h * scale, lean_x, lean_y, push


def smooth(size, low, high, seed, stretch=1.0, slope=1.6):
    """A soft unevenness that repeats: noise of the sizes between `low` and `high` to the square, stretched along x."""
    k = np.fft.fftfreq(size, 1.0 / size)
    kx, ky = np.meshgrid(k, k)
    r = np.hypot(kx * stretch, ky)
    r[0, 0] = 1.0
    amount = np.where((r >= low) & (r <= high), r ** -slope, 0.0)
    amount[0, 0] = 0.0
    rng = np.random.default_rng(seed)
    a = np.fft.ifft2((rng.normal(size=(size, size)) + 1j * rng.normal(size=(size, size))) * amount).real
    return a / a.std()


def ranked(a):
    """The same picture with its numbers spread evenly from nothing to one: a threshold of a fifth is a fifth of the sea."""
    order = np.empty(a.size)
    order[np.argsort(a, axis=None)] = np.linspace(0.0, 1.0, a.size)
    return order.reshape(a.shape)


def lace(size, seed):
    """Foam as it lies on water: a net of holes, big ones with small ones between, thin at the holes' rims. The distance to
    the nearest of a few thousand scattered points, at three sizes."""
    rng = np.random.default_rng(seed)
    out = np.zeros((size, size))
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32)
    warp = [smooth(size, 3, 40, seed + 5 + q) * 5.0 for q in range(2)]
    xx, yy = xx + warp[0], yy + warp[1]
    for cells, part in ((30, 0.5), (64, 0.32), (128, 0.18)):
        step = size / cells
        at = rng.random((cells, cells, 2))
        cx, cy = np.floor(xx / step).astype(int), np.floor(yy / step).astype(int)
        first, second = np.full((size, size), 1e9), np.full((size, size), 1e9)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                px, py = at[(cy + dy) % cells, (cx + dx) % cells].transpose(2, 0, 1)
                d = np.hypot((cx + dx + px) * step - xx, (cy + dy + py) * step - yy)
                second = np.where(d < first, first, np.minimum(second, d))
                first = np.minimum(first, d)
        out += part * np.clip(1.0 - (second - first) / (step * 0.55), 0.0, 1.0)
    return out


def whole(a, low=None, high=None):
    low, high = a.min() if low is None else low, a.max() if high is None else high
    return (np.clip((a - low) / (high - low), 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)


def sea():
    h, lx, ly, push = raised(N, 13.0, 5.0, 1939)
    much = 0.62 / np.hypot(lx, ly).std()
    # Where the surface folds: the water's sideways push squeezed (the determinant of its stretch).
    kx = np.fft.fftfreq(N, 1.0 / N)
    dx = lambda a: np.fft.ifft(1j * kx * np.fft.fft(a, axis=1), axis=1).real
    dy = lambda a: np.fft.ifft(1j * kx[:, None] * np.fft.fft(a, axis=0), axis=0).real
    g = 0.85 * much
    fold = (1.0 - g * dx(push[0])) * (1.0 - g * dy(push[1])) - g * g * dy(push[0]) * dx(push[1])
    breaks = ranked(-fold)
    # (red and green: a half is level, the whole range is a lean of 1.6 either way; blue: heights, a half is the still sea)
    return np.dstack([whole(lx * much, -1.6, 1.6), whole(ly * much, -1.6, 1.6), whole(h, -3.2, 3.2), whole(breaks, 0.0, 1.0)])


def foam():
    net = lace(N, 41)
    net = ranked(net * 0.75 + 0.25 * ranked(smooth(N, 6, 160, 43, slope=1.0)))
    gusts = ranked(smooth(N, 2, 60, 47, stretch=3.4, slope=1.5) + 0.35 * smooth(N, 10, 200, 48, stretch=6.0, slope=1.1))
    broken = ranked(smooth(N, 5, 120, 51, slope=1.15))
    slow = ranked(smooth(N, 1, 9, 53, slope=1.3))
    return np.dstack([whole(net, 0.0, 1.0), whole(gusts, 0.0, 1.0), whole(broken, 0.0, 1.0), whole(slow, 0.0, 1.0)])


if __name__ == "__main__":
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
    for name, a in (("T_MapSea", sea()), ("T_MapFoam", foam())):
        Image.fromarray(a, "RGBA").save(os.path.join(folder, name + ".png"), compress_level=9)
        print(name, os.path.getsize(os.path.join(folder, name + ".png")), "bytes, means", [round(float(a[..., i].mean()), 1) for i in range(4)])
