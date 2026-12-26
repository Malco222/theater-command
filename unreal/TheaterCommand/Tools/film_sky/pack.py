#!/usr/bin/env python3
"""Packs a sky that film_sky drew (four floats a dot) into the picture M_LandFilmSky reads:
R  the square root of a quarter of the sun's share (0 to 4: a rim against the sun is four times a lit side)
G  the square root of the sky's share
B  e to the minus how far off it is over 15 km: the clear air left
A  how much cloud there is
Where there is no cloud the first three are filled in from the clouds about, so that a cloud's edge, smoothed between two
dots, never takes the colour of nothing.
A small hole low down in a closed wall of cloud shows the dark sky behind it as a dark lump that hangs in the air like a
balloon: such holes are closed with the cloud beside them.
Low over the horizon a cloud's rim against the sun is held back: there clouds lie one behind the other, thin as slabs, and
rims eight times as bright as the clouds joined up into the glowing joints of a paved wall.
Usage: pack.py <sky.raw> <wide> <high> <out.png> (needs numpy and Pillow)
       pack.py --holes <sky.png>...   closes the holes in pictures already packed, and holds their low rims"""
import sys

import numpy as np
from PIL import Image


def filled(value, weight):
    """value where weight says so, elsewhere the mean of what lies about it, from ever coarser pictures of it."""
    levels = [(value * weight, weight)]
    while min(levels[-1][0].shape) > 1:
        levels.append(tuple(part.reshape(part.shape[0] // 2, 2, part.shape[1] // 2, 2).sum((1, 3)) for part in levels[-1]))
    out = levels[-1][0] / np.maximum(levels[-1][1], 1e-6)
    for total, held in reversed(levels[:-1]):
        out = np.repeat(np.repeat(out, total.shape[0] // out.shape[0], 0), total.shape[1] // out.shape[1], 1)
        sure = np.clip(held * 8.0, 0.0, 1.0)
        out = out * (1.0 - sure) + sure * total / np.maximum(held, 1e-6)
    return out


LOW = 0.75  # (from here down, some 14 degrees over the horizon)
SMALL = 1500  # (dots: a hole a degree and a half across)
CLOSED = 0.9  # (so much of what lies about it is cloud)


def soft(value, by):
    """value smoothed over 2 by + 1 dots each way."""
    for axis in (0, 1):
        ends = [(by, by) if k == axis else (0, 0) for k in range(value.ndim)]
        wide = np.pad(value, ends, "edge")
        value = sum(np.take(wide, range(k, k + value.shape[axis]), axis) for k in range(2 * by + 1)) / (2 * by + 1)
    return value


def close_holes(picture):
    """The picture (four parts, 0 to 1) with every small hole low down in closed cloud covered by the cloud beside it;
    and how many there were."""
    high, wide = picture.shape[:2]
    open_ = picture[..., 3] < 0.6
    open_[: int(LOW * high)] = False
    open_[int(0.985 * high):] = False  # (the haze at the horizon itself)
    seen = np.zeros_like(open_)
    out, closed = picture.copy(), 0
    for y, x in zip(*np.nonzero(open_)):
        if seen[y, x]:
            continue
        seen[y, x] = True
        dots, at = [(y, x)], 0
        while at < len(dots):
            down, across = dots[at]
            at += 1
            for v, u in ((down - 1, across), (down + 1, across), (down, (across - 1) % wide), (down, (across + 1) % wide)):
                if 0 <= v < high and open_[v, u] and not seen[v, u]:
                    seen[v, u] = True
                    dots.append((v, u))
        rows = np.array([d[0] for d in dots])
        columns = (np.array([d[1] for d in dots]) - x + wide // 2) % wide + x - wide // 2  # (over the seam)
        if not 12 <= len(dots) <= SMALL or rows.min() <= LOW * high:
            continue
        edge = 8
        top, foot, left, right = max(0, rows.min() - edge), min(high, rows.max() + edge + 1), columns.min() - edge, columns.max() + edge + 1
        tall, across = foot - top, right - left
        about = np.take(picture[max(0, top - 30):min(high, foot + 30), :, 3], range(left - 60, right + 60), 1, mode="wrap")
        if about.mean() < CLOSED:
            continue
        # (the nearest stretch beside it that is cloud all over and as far off)
        near = np.take(picture[top:foot], range(left, right), 1, mode="wrap")
        rim = near[..., 3] > 0.95
        best = None
        for step in range(across - edge, 6 * across):
            for way in (step, -step):
                other = np.take(picture[top:foot], range(left + way, right + way), 1, mode="wrap")
                if other[..., 3].min() < 0.95:
                    continue
                off = np.abs(other - near)[rim][:, :3].mean() + 0.0004 * step
                if best is None or off < best[0]:
                    best = (off, other)
        if best is None:
            continue
        mask = np.zeros((tall, across))
        mask[rows - top, columns - left] = 1.0
        share = np.clip(3.0 * soft(soft(mask, 2), 2), 0.0, 1.0)[..., None]
        out[top:foot, np.arange(left, right) % wide] = near * (1.0 - share) + best[1] * share
        closed += 1
    return out, closed


LOW_RIM, HIGH_RIM = (6.0, 1.4), (20.0, 6.0)  # (degrees over the horizon, and the brightest a rim is there: 1 a lit side)
KNEE = 0.6  # (from this share of that on it is pressed together, not cut off)


def hold_rims(picture):
    """The picture with the sun's share held to what it may be at each row's height, in what M_LandFilmSky makes of it (its
    "Depth": the power 1.5 of the share). Once held it stays as it is."""
    high = picture.shape[0]
    up = 1.0 - (np.arange(high) + 0.5) / high
    height = 45.0 / 4.0 * ((2.0 * up + 1.0) ** 2 - 1.0)
    most = np.interp(height, (LOW_RIM[0], HIGH_RIM[0]), (LOW_RIM[1], HIGH_RIM[1]))[:, None]
    ink = (4.0 * picture[..., 0] ** 2) ** 1.5
    if (ink <= most + 0.02).all():
        return picture
    knee, room = KNEE * most, (1.0 - KNEE) * most
    held = np.where(ink > knee, knee + room * (1.0 - np.exp(-np.maximum(ink - knee, 0.0) / room)), ink)
    out = picture.copy()
    out[..., 0] = np.sqrt(held ** (2.0 / 3.0) / 4.0)
    return out


def keep(picture, name):
    closed = 0
    while True:  # (again, for a hole beside one that has just been closed)
        picture, more = close_holes(picture)
        closed += more
        if not more:
            break
    picture = hold_rims(picture)
    Image.fromarray((np.clip(picture, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)).save(name)
    high, wide = picture.shape[:2]
    print(f"{name}: {wide} x {high}, {picture[..., 3].mean() * 100:.0f}% of it cloud, {closed} small holes closed")


def main():
    if sys.argv[1] == "--holes":
        for name in sys.argv[2:]:
            keep(np.asarray(Image.open(name)).astype(np.float64) / 255.0, name)
        return
    raw, wide, high, name = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
    sky = np.fromfile(raw, np.float32).reshape(high, wide, 4)
    cover = np.clip(sky[..., 3], 0.0, 1.0)
    weight = np.where(cover > 0.02, cover, 0.0)
    parts = (np.sqrt(np.clip(sky[..., 0] / 4.0, 0.0, 1.0)), np.sqrt(np.clip(sky[..., 1], 0.0, 1.0)), np.exp(-sky[..., 2] / 15000.0))
    picture = np.stack([filled(part, weight) for part in parts] + [cover], -1)
    keep(picture, name)


if __name__ == "__main__":
    main()
