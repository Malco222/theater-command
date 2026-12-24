#!/usr/bin/env python3
"""pairs.py: side-by-side crops of the night's held stills, for the speed thread's question to Brian.

    python3 pairs.py <folder of held-N-<setting>.png> <folder for the pairs> [crop width 900] [crop height 560]

For every held view N and every setting but "base" it finds the part of the picture where the two stills differ most
(the sum of the differences inside a window of the crop's size), cuts that same part out of both at the stills' own
size, nothing resampled, and lays them side by side with a plain label over each: pair-N-<setting>.png. It also writes
whole-N-<setting>.jpg, the two whole pictures side by side at half size, and prints how much of the picture differs.
A still shows one frame: shimmer and crawl between frames cannot be seen in it."""
import os
import re
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

LABELS = {
    "base": "Today",
    "halfsmoke": "Smoke at half size",
    "plainupscale": "Plainer sharpening",
    "size85": "Picture at 85 percent",
    "size50": "Picture at half size",
    "both": "85 percent and lighter battle picture",
    "coarse0": "Lighter shadow drawing",
    "bias0": "Shadows a little less fine",
    "radius03": "Smallest shadows left out",
    "lean": "Lighter battle picture",
}


def font(size):
    try:
        return ImageFont.load_default(size=size)
    except TypeError:
        return ImageFont.load_default()


def label(picture, words):
    draw = ImageDraw.Draw(picture)
    f = font(max(18, picture.height // 22))
    box = draw.textbbox((0, 0), words, font=f)
    w, h = box[2] - box[0] + 24, box[3] - box[1] + 20
    draw.rectangle([0, 0, w, h], fill=(0, 0, 0))
    draw.text((12, 8 - box[1]), words, fill=(255, 255, 255), font=f)


def side_by_side(left, right, gap=8):
    out = Image.new("RGB", (left.width + gap + right.width, left.height), (255, 255, 255))
    out.paste(left, (0, 0))
    out.paste(right, (left.width + gap, 0))
    return out


def most_different(a, b, cw, ch):
    """Top-left corner of the cw x ch window where a and b differ most, and the difference picture's figures."""
    d = np.abs(a.astype(np.int16) - b.astype(np.int16)).max(axis=2).astype(np.uint8)
    q = 4  # (searched at a quarter of the size: the window is hundreds of pixels wide)
    h, w = d.shape[0] // q * q, d.shape[1] // q * q
    small = d[:h, :w].reshape(h // q, q, w // q, q).astype(np.uint32).sum(axis=(1, 3))
    table = np.zeros((small.shape[0] + 1, small.shape[1] + 1), dtype=np.uint64)
    table[1:, 1:] = small.cumsum(axis=0).cumsum(axis=1)
    wh, ww = min(ch // q, small.shape[0]), min(cw // q, small.shape[1])
    sums = table[wh:, ww:] - table[:-wh, ww:] - table[wh:, :-ww] + table[:-wh, :-ww]
    y, x = np.unravel_index(int(sums.argmax()), sums.shape)
    return int(x) * q, int(y) * q, float(d.mean()), float((d > 8).mean()), float((d > 24).mean())


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    src, dst = sys.argv[1], sys.argv[2]
    cw = int(sys.argv[3]) if len(sys.argv) > 3 else 900
    ch = int(sys.argv[4]) if len(sys.argv) > 4 else 560
    os.makedirs(dst, exist_ok=True)
    views = {}
    for name in sorted(os.listdir(src)):
        m = re.match(r"held-(\d+)-([A-Za-z0-9]+)\.png$", name)
        if m:
            views.setdefault(int(m.group(1)), {})[m.group(2)] = os.path.join(src, name)
    if not views:
        print("no held-N-<setting>.png in", src)
        return 1
    for n, stills in sorted(views.items()):
        if "base" not in stills:
            print(f"view {n}: no base still; skipped")
            continue
        base = Image.open(stills["base"]).convert("RGB")
        a = np.asarray(base)
        for setting, path in sorted(stills.items()):
            if setting == "base":
                continue
            other = Image.open(path).convert("RGB")
            if other.size != base.size:
                print(f"view {n} {setting}: {other.size} against the base's {base.size}; skipped")
                continue
            b = np.asarray(other)
            x, y, mean, over8, over24 = most_different(a, b, min(cw, base.width), min(ch, base.height))
            box = (x, y, min(base.width, x + cw), min(base.height, y + ch))
            left, right = base.crop(box), other.crop(box)
            label(left, LABELS["base"])
            label(right, LABELS.get(setting, setting))
            side_by_side(left, right).save(os.path.join(dst, f"pair-{n}-{setting}.png"))
            half = (base.width // 2, base.height // 2)
            wl, wr = base.resize(half, Image.LANCZOS), other.resize(half, Image.LANCZOS)
            label(wl, LABELS["base"])
            label(wr, LABELS.get(setting, setting))
            side_by_side(wl, wr).save(os.path.join(dst, f"whole-{n}-{setting}.jpg"), quality=90)
            print(f"view {n} {setting}: mean difference {mean:.2f} of 255; {100 * over8:.1f}% of the picture differs by more than 8, "
                  f"{100 * over24:.1f}% by more than 24; the crop is at {x},{y} ({box[2] - box[0]} x {box[3] - box[1]})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
