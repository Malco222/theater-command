"""
Paints the two pictures of a vehicle's marks on the ground (release 2, the row "trackprints"; Brian, 24 December 2026:
"Make it look great"), which M_LandTracks (Tools/build_content.py, build_land_surface with tracks) lays along the strips
that Battle/LandCrater's Ruts lays behind every tank, lorry and gun; Battle/LandTrackInk.inl says how they are read.
Everything here is made from numbers with a fixed seed: nothing is fetched and nothing copied.

    python3 Tools/land_look/make_track_textures.py        (numpy and Pillow; about half a minute)

writes, beside this script:

T_LandTracks.png   1024 px: four prints side by side (u), each a whole track or tyre and a little ground at its sides
                   (EDGE half widths from its middle), sixteen links or lugs of it down the picture (v), without a seam
                   there. From the left: a flat plate with one grouser bar across it (the German tracks), a waffle of
                   small ribs (the Soviet), rubber chevrons with the end connectors beside them (the American), and the
                   lugs of a cross-country tyre.
                   R, G  how the ground leans there: across to the right, and along the way she drove (0.5 level)
                   B     how high it stands: 0 the bottom of a bar's slot, 1 the earth squeezed up between two links
                   A     how open it is to the sky: dark down in a slot, 1 on top
T_LandTorn.png     1024 px, 1.6 m a repeat both ways:
                   R, G  how torn earth leans: to the picture's right, and down it (0.5 level)
                   B     its height: clods of three sizes and crumbs (its mean a half)
                   A     stalks and blades pressed flat, most of them along the picture's v: their brightness (its mean a half)
"""
import os
import numpy as np
from PIL import Image, ImageDraw
import make_field_textures as field
from make_ground_textures import save as saved

HERE = os.path.dirname(os.path.abspath(__file__))
SEED = 19441
SIDE = 1024
LINKS = 16
EDGE = 1.14
W, H = 512, 2048  # (one print, painted at twice its size)


def save(name, channels):
    # (alpha is never 0: Unreal's import fills the colour of a fully clear pixel)
    bytes_ = [np.clip(np.rint(c * 255.0), 1 if n == 3 else 0, 255).astype(np.uint8) for n, c in enumerate(channels)]
    saved(os.path.join(HERE, name + ".png"), bytes_)


def noise(rng, shape, low, high, power=1.0):
    """Noise that repeats, its waves from shape/low down to shape/high pixels long, their strength as 1/f**power."""
    fx, fy = np.fft.rfftfreq(shape[1]) * shape[0], np.fft.fftfreq(shape[0]) * shape[0]  # (as long either way)
    f = np.hypot(fy[:, None], fx[None, :])
    strength = np.where((f >= low) & (f <= high), 1.0 / np.maximum(f, 1.0) ** power, 0.0)
    n = np.fft.irfft2(np.fft.rfft2(rng.standard_normal(shape)) * strength, s=shape)
    return (n - n.mean()) / n.std()


def blurred(x, sigma):
    fx, fy = np.fft.rfftfreq(x.shape[1]), np.fft.fftfreq(x.shape[0])
    return np.fft.irfft2(np.fft.rfft2(x) * np.exp(-2.0 * (np.pi * sigma) ** 2 * (fy[:, None] ** 2 + fx[None, :] ** 2)), s=x.shape)


def bar(x, half, soft):
    """1 within half of the middle, 0 outside it, soft wide between."""
    return np.clip((half - np.abs(x)) / soft + 0.5, 0.0, 1.0)


def leans(h, rise, across, along):
    """Which way a height field looks: the sine of its slope, right and down, a pixel being so many metres."""
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * rise / across
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * rise / along
    long = np.sqrt(1.0 + dx * dx + dy * dy)
    return -dx / long, -dy / long


def halved(x):
    return (x[::2, ::2] + x[1::2, ::2] + x[::2, 1::2] + x[1::2, 1::2]) / 4.0


def one_print(rng, kind):
    """A print's four numbers."""
    u = np.broadcast_to(((np.arange(W) + 0.5) / W * 2.0 - 1.0) * EDGE, (H, W))
    v = np.broadcast_to(((np.arange(H) + 0.5) / H * LINKS)[:, None], (H, W))
    # (no edge in mud is ruled: every place wanders a little, coarse and fine)
    u = u + 0.012 * noise(rng, (H, W), 60, 300, 1.0) + 0.006 * noise(rng, (H, W), 300, 900, 0.6)
    v = v + 0.03 * noise(rng, (H, W), 30, 200, 1.0) + 0.02 * noise(rng, (H, W), 200, 900, 0.6)
    link = np.floor(v).astype(int) % LINKS
    f = v - np.floor(v)
    pressed = (0.62 + 0.38 * rng.random(LINKS))[link]  # (how hard each link bit)
    inside = bar(u, 0.985, 0.03)
    a = np.abs(u)
    ridge = np.clip(1.0 - np.minimum(f, 1.0 - f) / 0.06, 0.0, 1.0)  # (the earth squeezed up between two links)
    if kind == "bars":
        deep = 0.36 + 0.10 * bar(f - 0.27, 0.13, 0.04) + 0.10 * bar(f - 0.73, 0.13, 0.04)
        for middle, half in ((0.27, 0.10), (0.58, 0.12)):  # (the hollows of the plate leave lumps)
            deep = deep - 0.24 * bar(a - middle, half, 0.03) * np.maximum(bar(f - 0.23, 0.12, 0.05), bar(f - 0.79, 0.10, 0.05))
        slot = bar(f - 0.5, 0.085, 0.05) * bar(u, 0.95, 0.03) * (1.0 - 0.7 * bar(a - 0.425, 0.022, 0.02))
        cleat = bar(a - 0.86, 0.065, 0.03) * bar(f - 0.5, 0.33, 0.05)
        deep = np.maximum(np.maximum(deep, slot), 0.78 * cleat)
        deep = deep * (1.0 - bar(u, 0.075, 0.03) * bar(f - 0.27, 0.15, 0.05) * 0.8) - 0.42 * ridge
    elif kind == "waffle":
        rib = np.maximum(bar((f * 3.0 + 0.5) % 1.0 - 0.5, 0.14, 0.12), bar((u * 4.5 + 0.5) % 1.0 - 0.5, 0.13, 0.11))
        slant = bar((f * 1.5 + a * 2.2) % 1.0 - 0.5, 0.05, 0.06)
        deep = 0.22 + 0.72 * np.maximum(rib, 0.6 * slant)
        guide = bar(u, 0.17, 0.03) * (link % 2 == 0)  # (every other plate carries the guide tooth: flat under it)
        deep = deep * (1.0 - guide) + 0.5 * guide - 0.45 * ridge
    elif kind == "chevrons":
        leg = (f + 0.40 * a) % 1.0
        deep = 0.26 + 0.70 * bar(leg - 0.5, 0.15, 0.05) * bar(u, 0.82, 0.03)
        ends = bar(a - 0.925, 0.055, 0.03) * bar(f - 0.02, 0.24, 0.05) + bar(a - 0.925, 0.055, 0.03) * bar(f - 1.02, 0.24, 0.05)
        deep = np.maximum(deep, 0.8 * ends) - 0.30 * ridge * bar(u, 0.84, 0.04)
    else:  # (a tyre's lugs, left and right in turn, a ragged seam between them)
        side = u > 0.0
        lug = (f + np.where(side, 0.0, 0.5) + 0.20 * a) % 1.0
        deep = 0.14 + 0.78 * bar(lug - 0.5, 0.235, 0.07) * bar(a - 0.51, 0.45, 0.05)
        deep = np.maximum(deep, 0.6 * bar(a - 0.03, 0.02, 0.02))
    crumbs = 0.055 * noise(rng, (H, W), 40, 260, 0.7) + 0.045 * noise(rng, (H, W), 260, 1000, 0.3)
    # (here and there the mud fell back in, or stuck to the plates and came away with them)
    fallen = np.clip(noise(rng, (H, W), 3, 34, 1.0) - 0.75, 0.0, 1.0)
    h = 1.0 - 0.92 * np.clip(deep, 0.0, 1.05) * pressed
    h = h * (1.0 - 0.8 * fallen) + (0.52 + 2.4 * crumbs) * 0.8 * fallen + crumbs
    h = h * inside + (0.66 + 1.6 * crumbs) * (1.0 - inside)
    h = np.clip(blurred(h, 2.0), 0.0, 1.0)
    right, down = leans(h, 0.016, 2.0 * EDGE * 0.25 / W, 0.15 * LINKS / H)
    open_ = np.clip(0.86 + (blurred(h, 3.0) - blurred(h, 22.0)) * 1.5 + 0.18 * (h - 0.5), 0.0, 1.0)
    return [halved(x) for x in (right * 0.5 + 0.5, down * 0.5 + 0.5, h, open_)]


def torn(rng):
    """T_LandTorn's four numbers."""
    big = field.LIE
    h = np.zeros((big, big), np.float32)
    for across, rise, share in ((0.16, 1.0, 0.45), (0.075, 0.62, 0.6), (0.036, 0.34, 0.75)):
        k = int(round(1.6 / across))
        near, first, second = field.cells(rng, k, field.noise(rng, k, 4 * k, 1.0) * big / k * 0.10, field.noise(rng, k, 4 * k, 1.0) * big / k * 0.10)
        # (a broken clod: flat-topped, tilted its own way, steep at its sides)
        tall = np.where(rng.random(k * k) < share, 0.45 + 0.55 * rng.random(k * k), 0.12).astype(np.float32)
        dome = np.clip((second - first) * 2.2, 0.0, 1.0) ** 0.55
        h = np.maximum(h, rise * tall[near] * dome * (0.88 + 0.09 * field.noise(rng, k, 8 * k, 1.0).clip(-2, 2)))
    h = h + 0.028 * field.noise(rng, 60, 700, 0.7)
    h = blurred(h, 2.2)
    right, down = leans(h, 0.055, 1.6 / big, 1.6 / big)
    level = np.clip(0.5 + (h - h.mean()) / h.std() * 0.21, 0.0, 1.0)
    # The stalks: laid one over another, most of them the way she drove.
    canvas = Image.new("L", (big, big), 96)
    draw = ImageDraw.Draw(canvas)
    for n in range(15000):
        x, y = rng.uniform(0, big, 2)
        turn, reach = rng.normal(0.0, 0.17) if rng.random() < 0.86 else rng.uniform(-1.4, 1.4), rng.uniform(90, 330)
        dx, dy, wide = np.sin(turn) * reach, np.cos(turn) * reach, int(rng.integers(3, 8))
        tone = int(np.clip(rng.normal(40 + 175 * n / 15000, 42), 0, 255))
        for ox in ((0, big) if x < 400 else (0, -big) if x > big - 400 else (0,)):
            for oy in ((0, -big) if y > big - 400 else (0,)):
                draw.line([(x + ox, y + oy), (x + ox + dx, y + oy + dy)], fill=max(0, tone - 45), width=wide + 2)
                draw.line([(x + ox + 1, y + oy), (x + ox + dx + 1, y + oy + dy)], fill=tone, width=max(1, wide - 1))
    stalks = np.asarray(canvas, np.float32) / 255.0
    stalks = np.clip(0.5 + (stalks - stalks.mean()) / stalks.std() * 0.24, 0.02, 1.0)
    return [halved(x) for x in (right * 0.5 + 0.5, down * 0.5 + 0.5, level, stalks)]


if __name__ == "__main__":
    rng = np.random.default_rng(SEED)
    prints = [one_print(rng, kind) for kind in ("bars", "waffle", "chevrons", "tyre")]
    save("T_LandTracks", [np.concatenate([p[c] for p in prints], axis=1) for c in range(4)])
    save("T_LandTorn", torn(rng))
