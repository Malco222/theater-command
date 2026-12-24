"""
Paints the two pictures of what buildings, walls and bridges are made of (release 2, the row "wallwork"; Brian, 24 December
2026: "Make it look great"), which M_LandWall (Tools/build_content.py, build_map_surface with walls) lays over the buildings
that LandField builds itself; Battle/LandWallInk.inl says how they are read. Everything here is made from numbers with a
fixed seed: nothing is fetched and nothing copied.

    python3 Tools/land_look/make_wall_textures.py        (numpy and Pillow; about ten seconds)

writes, beside this script (1024 px each, without a seam either way):

T_LandStone.png    2.4 m a repeat: a wall of rough stones laid in uneven courses, their joints filled with lime.
                   R, G  how it leans there: to the picture's right, and up it (0.5 level)
                   B     each stone's own tone, and its face's (its mean a half)
                   A     1 a stone's face, 0 the joint
T_LandDaub.png     3.2 m a repeat: a wall daubed or plastered by hand, limewashed over and over.
                   R, G  how it leans there, as above
                   B     its tone: clouds of damp, specks, hair cracks (its mean a half)
                   A     how soon the wash comes away there: the parts above a level the reader picks are bare (its values
                         spread evenly, so that a level of 0.9 bares a tenth)
"""
import os
import numpy as np
from make_track_textures import blurred, halved, leans, noise
from make_ground_textures import save as saved

HERE = os.path.dirname(os.path.abspath(__file__))
SEED = 19442
BIG = 2048  # (painted at twice its size)


def save(name, channels):
    # (alpha is never 0: Unreal's import fills the colour of a fully clear pixel)
    bytes_ = [np.clip(np.rint(halved(c) * 255.0), 1 if n == 3 else 0, 255).astype(np.uint8) for n, c in enumerate(channels)]
    saved(os.path.join(HERE, name + ".png"), bytes_)


def level(x, spread):
    return np.clip(0.5 + (x - x.mean()) / x.std() * spread, 0.0, 1.0)


def cuts(rng, least, most, jag=0.0):
    """Places round a circle of BIG pixels, least to most apart."""
    at = [0.0]
    while at[-1] < BIG - most:
        at.append(at[-1] + rng.uniform(least, most))
    return np.array(at) * (BIG / (at[-1] + 0.5 * (least + most)))


def stone(rng):
    metre = BIG / 2.4
    y, x = np.mgrid[0:BIG, 0:BIG].astype(np.float32)
    # (the joints wander: the place is bent a little before the stones are counted off)
    bend_x, bend_y = 0.016 * metre * noise(rng, (BIG, BIG), 4, 40, 1.1), 0.013 * metre * noise(rng, (BIG, BIG), 4, 40, 1.1)
    px, py = (x + bend_x) % BIG, (y + bend_y) % BIG
    rows = cuts(rng, 0.11 * metre, 0.25 * metre)
    row = np.searchsorted(rows, py, side="right") - 1
    low = rows[row]
    high = np.append(rows, BIG)[row + 1]
    face = np.zeros((BIG, BIG), np.float32)
    tone = np.zeros_like(face)
    tilt = np.zeros_like(face)
    out = np.zeros_like(face)
    for n in range(len(rows)):
        inside = row == n
        tall = np.append(rows, BIG)[n + 1] - rows[n]
        ends = cuts(rng, 0.8 * tall, 2.7 * tall)
        shift = rng.uniform(0, BIG)
        along = (px[inside] + shift) % BIG
        k = np.searchsorted(ends, along, side="right") - 1
        left, right = ends[k], np.append(ends, BIG)[k + 1]
        # How far inside its stone, its corners rounded.
        a, b = np.minimum(along - left, right - along), np.minimum(py[inside] - low[inside], high[inside] - py[inside])
        r = 0.035 * metre
        d = np.where((a < r) & (b < r), r - np.hypot(np.maximum(r - a, 0.0), np.maximum(r - b, 0.0)), np.minimum(a, b))
        out[inside] = d / metre
        tones, turns, prouds = rng.normal(0.0, 1.0, len(ends)), rng.normal(0.0, 1.0, (2, len(ends))), rng.uniform(0.4, 1.0, len(ends))
        tone[inside] = tones[k]
        tilt[inside] = prouds[k] + 0.22 * turns[0][k] * (along - 0.5 * (left + right)) / (right - left) + 0.22 * turns[1][k] * (py[inside] - 0.5 * (low[inside] + high[inside])) / tall
    rough = noise(rng, (BIG, BIG), 14, 500, 1.15)
    edge = out + 0.0035 * noise(rng, (BIG, BIG), 30, 300, 0.8)
    face = np.clip((edge - 0.009) / 0.010, 0.0, 1.0)
    rise = np.clip((edge - 0.006) / 0.034, 0.0, 1.0) ** 0.5
    h = 0.024 * rise * tilt + 0.0032 * rough * (0.5 + 0.5 * face)
    h = blurred(h, 1.6)
    right, down = leans(h, 1.0, 1.0 / metre, 1.0 / metre)
    fine = noise(rng, (BIG, BIG), 60, 700, 0.6)
    t = 0.72 * tone + 0.42 * rough + 0.25 * fine
    return [right * 0.5 + 0.5, -down * 0.5 + 0.5, level(np.where(face > 0.5, t, 0.3 * fine), 0.17), 0.02 + 0.98 * face]


def daub(rng):
    metre = BIG / 3.2
    hand = noise(rng, (BIG, BIG), 7, 60, 1.2)  # (the hand's and the float's passes)
    grit = noise(rng, (BIG, BIG), 120, 900, 0.5)
    # Cracks: where two clouds of noise cross their middle, only in places.
    lines = np.minimum(np.abs(noise(rng, (BIG, BIG), 5, 90, 1.3)), 1.4 * np.abs(noise(rng, (BIG, BIG), 7, 120, 1.3)))
    crack = np.clip(1.0 - lines / 0.022, 0.0, 1.0) * np.clip(noise(rng, (BIG, BIG), 2, 7, 1.0) * 0.9 + 0.1, 0.0, 1.0)
    crack = blurred(crack, 1.0)
    h = 0.0045 * hand + 0.00055 * grit - 0.004 * crack
    h = blurred(h, 1.5)
    right, down = leans(h, 1.0, 1.0 / metre, 1.0 / metre)
    cloud, specks = noise(rng, (BIG, BIG), 2, 40, 1.35), noise(rng, (BIG, BIG), 60, 500, 0.7)
    t = level(0.75 * cloud + 0.33 * specks + 0.25 * hand, 0.17) - 0.34 * crack
    # (the wash goes in ragged patches: broad clouds with small teeth; its values spread evenly by their rank)
    bare = noise(rng, (BIG, BIG), 3, 200, 1.35) + 0.22 * noise(rng, (BIG, BIG), 40, 400, 0.8) + 0.5 * crack
    small = bare[::4, ::4].ravel()
    order = np.sort(small)
    even = np.interp(bare, order, np.linspace(0.0, 1.0, order.size))
    return [right * 0.5 + 0.5, -down * 0.5 + 0.5, np.clip(t, 0.0, 1.0), even]


if __name__ == "__main__":
    save("T_LandStone", stone(np.random.default_rng(SEED)))
    save("T_LandDaub", daub(np.random.default_rng(SEED + 1)))
