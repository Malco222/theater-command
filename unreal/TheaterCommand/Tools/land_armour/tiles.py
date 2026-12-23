#!/usr/bin/env python3
"""The two pictures that repeat over every vehicle's skin (release 2, the row "armourskin"; Battle/LandArmourSkin.inl
says what each channel is): T_ArmourSteel.png and T_ArmourMud.png, 1024 by 1024, made of noise alone. Needs numpy, Pillow.
Usage: tiles.py [folder]    (default: this folder)"""
import os
import sys

import numpy as np
from PIL import Image

N = 1024


def noise(seed, low, high, power=1.0, wide=1.0, tall=1.0):
    """Even noise that repeats without a seam: waves of low to high rounds a picture, weaker the finer by power; wide and
    tall stretch it."""
    rng = np.random.default_rng(seed)
    fy = np.fft.fftfreq(N, 1.0 / N)[:, None] * tall
    fx = np.fft.rfftfreq(N, 1.0 / N)[None, :] * wide
    f = np.sqrt(fx * fx + fy * fy)
    keep = np.where((f >= low) & (f <= high), 1.0 / np.maximum(f, 1.0) ** power, 0.0)
    waves = keep * np.exp(2j * np.pi * rng.random(f.shape)) * rng.rayleigh(1.0, f.shape)
    a = np.fft.irfft2(waves, s=(N, N))
    return (a - a.mean()) / a.std()


def ranked(a):
    out = np.empty(N * N, dtype=np.float32)
    out[np.argsort(a, axis=None, kind="stable")] = (np.arange(N * N) + 0.5) / (N * N)
    return out.reshape(N, N)


def soften(a, r):
    """A round blur of r spots, seamless."""
    fy, fx = np.fft.fftfreq(N)[:, None], np.fft.rfftfreq(N)[None, :]
    return np.fft.irfft2(np.fft.rfft2(a) * np.exp(-2.0 * (np.pi * r) ** 2 * (fx * fx + fy * fy)), s=(N, N))


def slope(height, most):
    """The slope of a height each way, most the steepest kept (its byte's end)."""
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / 2
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) / 2
    k = most / np.percentile(np.hypot(dx, dy), 99.5)
    return np.clip(dx * k, -1, 1) * 0.5 + 0.5, np.clip(dy * k, -1, 1) * 0.5 + 0.5


def save(folder, name, channels):
    a = np.stack([np.clip(np.rint(c * 255.0), 0, 255) for c in channels], axis=-1).astype(np.uint8)
    Image.fromarray(a, "RGBA").save(os.path.join(folder, name))


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
    # Steel: the roll's fine tooth, a scatter of dents, brush marks both ways.
    tooth = noise(1, 60, 420, 0.7) + 0.6 * noise(2, 14, 60, 1.0) + 0.45 * noise(3, 4, 300, 1.1, wide=0.12) + 0.45 * noise(4, 4, 300, 1.1, tall=0.12)
    dents = ranked(noise(5, 6, 40, 1.3))
    tooth = tooth - 3.0 * soften((dents > 0.985).astype(float), 3)
    # Where paint goes first: ragged flakes in crowds, and long scratches.
    flakes = noise(6, 10, 90, 1.15) + 0.55 * noise(7, 60, 330, 0.8) + 0.8 * noise(8, 2, 9, 0.8)
    rng = np.random.default_rng(9)
    scratch = np.zeros((N, N))
    for _ in range(90):
        x, y, turn, length = rng.random() * N, rng.random() * N, rng.normal(0.0, 0.5) + (np.pi / 2 if rng.random() < 0.3 else 0.0), rng.uniform(30, 230)
        t = np.arange(0.0, length, 0.5)
        bend = rng.normal(0.0, 0.0012)
        px = (x + np.cos(turn + bend * t) * t).astype(int) % N
        py = (y + np.sin(turn + bend * t) * t).astype(int) % N
        scratch[py, px] = np.maximum(scratch[py, px], rng.uniform(0.5, 1.0) * np.sin(np.pi * t / length))
    flakes = flakes + 5.0 * soften(scratch, 0.8)
    broad = noise(10, 1, 14, 1.25) + 0.25 * noise(11, 14, 120, 1.0)
    sx, sy = slope(tooth, 0.8)
    save(folder, "T_ArmourSteel.png", (sx, sy, ranked(flakes), ranked(broad)))
    # Mud: clods and drips, cracked where thick.
    clods = noise(21, 5, 40, 1.2) + 0.5 * noise(22, 40, 160, 1.0)
    ridged = -np.abs(noise(23, 8, 60, 1.1))
    height = np.maximum(clods, -0.3) + 0.7 * ridged + 0.12 * noise(24, 160, 480, 0.6)
    lands = noise(25, 2, 12, 1.1) + 0.75 * clods / clods.std() + 0.5 * noise(26, 60, 300, 0.7)
    # (splashes: drops thrown clear of the rest, most of them small)
    drops = np.zeros((N, N))
    yy, xx = np.mgrid[-24:25, -24:25]
    for _ in range(1500):
        r = 1.2 + 9.0 * rng.random() ** 5
        x, y = rng.integers(0, N, 2)
        lump = np.clip(1.4 - np.hypot(xx, yy * rng.uniform(0.6, 1.0)) / r, 0, 1)
        iy, ix = (y + yy) % N, (x + xx) % N
        drops[iy, ix] = np.maximum(drops[iy, ix], lump * rng.uniform(0.6, 1.0))
    lands = lands + 2.6 * drops
    # Streaks: narrow columns that start and stop, wandering a little.
    run = noise(27, 6, 260, 0.75, tall=9.0) + 0.6 * noise(28, 3, 60, 0.9, tall=14.0)
    sx, sy = slope(height, 0.95)
    save(folder, "T_ArmourMud.png", (sx, sy, ranked(lands), ranked(run)))


if __name__ == "__main__":
    main()
