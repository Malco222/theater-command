"""The cloth's weave as one small picture that repeats: a coarse twill's threads as a normal (r, g; b is up, a is 1),
laid 34 times over a man's cloth picture where that picture's blue says cloth. Our own, made from sines and a seed.
Usage: python3 weave.py OUT.png"""

import sys, numpy as np
from PIL import Image

N, WARP, WEFT, SEED = 512, 40, 48, 7


def smooth_noise(cells, seed):
    """noise that repeats at the picture's edges, about `cells` bumps across, -1 to 1"""
    r = np.random.default_rng(seed)
    f = np.fft.fft2(r.normal(size=(N, N)))
    k = np.hypot(*np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N))
    a = np.fft.ifft2(f * np.exp(-(((k - cells) / (cells * 0.45 + 1)) ** 2))).real
    return a / (np.abs(a).max() + 1e-9)


def main(out):
    y, x = np.meshgrid(np.arange(N) / N, np.arange(N) / N, indexing='ij')
    u = x * WARP + 0.55 * smooth_noise(3, SEED) + 0.12 * smooth_noise(24, SEED + 1)
    v = y * WEFT + 0.55 * smooth_noise(3, SEED + 2) + 0.12 * smooth_noise(24, SEED + 3)
    cu, cv = np.floor(u), np.floor(v)
    # (a two over, two under twill: which thread is on top steps by one a row)
    warp_up = ((cu + cv) % 4) < 2
    fu, fv = u - cu - 0.5, v - cv - 0.5
    along = np.where(warp_up, fv, fu)
    across = np.where(warp_up, fu, fv)
    h = np.sqrt(np.clip(1 - (across * 1.9) ** 2, 0, 1)) * (1 - 0.35 * (along * 2) ** 2) + np.where(warp_up, 0.10, 0.0)
    h += 0.10 * smooth_noise(90, SEED + 4) + 0.12 * smooth_noise(10, SEED + 5)
    k = np.exp(-((np.fft.fftfreq(N) * N / 110.0) ** 2))
    h = np.fft.ifft2(np.fft.fft2(h) * k[:, None] * k[None, :]).real
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 1.5
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 1.5
    n = np.dstack([-gx, -gy, np.ones_like(h)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    # (the slopes' spread as the first weave's, so the strength in the material holds)
    n[..., :2] *= 0.23 / n[..., :2].std()
    n[..., 2] = np.sqrt(np.clip(1 - (n[..., :2] ** 2).sum(2), 0.05, 1))
    Image.fromarray(np.round((n * 0.5 + 0.5) * 255).clip(0, 255).astype(np.uint8)).save(out, compress_level=9)


if __name__ == '__main__':
    main(sys.argv[1])
