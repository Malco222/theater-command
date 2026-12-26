#!/usr/bin/env python3
"""Paints the admiral's screen (draw.cpp's list) as a picture, over a sea with the ships where the desk was told they are.

  picture.py widths <out.txt>                        the letters' widths, for draw.cpp to lay out by
  picture.py paint <list> <out.png> [day|bright|night|<picture>]

Each thing is painted as Slate would paint it: straight colours blended as they are seen, in the list's own order. The
letters are Liberation Sans (Arial's widths, a hair wider than the game's Roboto): what fits here fits there.
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

FACE = {0: '/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf', 1: '/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf'}
OVER = 4  # painted this many times larger, then brought down: no jagged edges
FONTS, BIG, WIDE = {}, {}, {}


def font(bold, px):
    key = (bold, round(px * 4))
    if key not in FONTS:
        FONTS[key] = ImageFont.truetype(FACE[bold], max(1.0, round(px * 4) / 4), layout_engine=ImageFont.Layout.BASIC)
    return FONTS[key]


def advance(bold, c):
    """A letter's width, in shares of its size."""
    if (bold, c) not in WIDE:
        if bold not in BIG:
            BIG[bold] = ImageFont.truetype(FACE[bold], 1000, layout_engine=ImageFont.Layout.BASIC)
        WIDE[bold, c] = BIG[bold].getlength(c) / 1000
    return WIDE[bold, c]


def widths(path):
    with open(path, 'w') as f:
        for bold in (0, 1):
            for code in list(range(32, 127)) + [0xB7, 0xD7, 0x2019, 0x2026] + list(range(0xC0, 0x180)):
                f.write(f'{bold} {code} {advance(bold, chr(code)):.5f}\n')


def rgb(n):
    return (n >> 16 & 255, n >> 8 & 255, n & 255)


def last(at, x0, y0, x1, y1):
    """The last pixel of a box that is painted; a box thinner than one still has it."""
    a, b = at(x0, y0), at(x1, y1)
    return (max(a[0], b[0] - 1), max(a[1], b[1] - 1))


class Canvas:
    def __init__(self, base):
        self.im = base.convert('RGB')

    def shape(self, box, colour, alpha, paint):
        """Lays one colour through a mask painted OVER times too large."""
        x0, y0 = math.floor(box[0]) - 2, math.floor(box[1]) - 2
        x1, y1 = math.ceil(box[2]) + 2, math.ceil(box[3]) + 2
        cx0, cy0, cx1, cy1 = max(0, x0), max(0, y0), min(self.im.width, x1), min(self.im.height, y1)
        if cx1 <= cx0 or cy1 <= cy0 or alpha <= 0.002:
            return
        mask = Image.new('L', ((cx1 - cx0) * OVER, (cy1 - cy0) * OVER), 0)
        paint(ImageDraw.Draw(mask), lambda x, y: ((x - cx0) * OVER, (y - cy0) * OVER))
        mask = mask.resize((cx1 - cx0, cy1 - cy0), Image.BOX).point(lambda v: round(v * min(1.0, alpha)))
        self.im.paste(Image.new('RGB', mask.size, colour), (cx0, cy0), mask)

    def words(self, x, y, text, bold, px, colour, alpha):
        # (set four times too large and brought down, so that no letter is pushed to a whole pixel: the game's own widths)
        f = font(bold, px * OVER)
        # The line's top is Slate's: Roboto stands 0.928 of its size over its foot.
        foot = y + 0.928 * px
        w = math.ceil(sum(advance(bold, c) for c in text) * px) + 6
        h = math.ceil(px * 1.5) + 4
        fx, fy = math.floor(x) - 2, math.floor(y) - 2
        mask = Image.new('L', (w * OVER, h * OVER), 0)
        pen, at = ImageDraw.Draw(mask), x - fx
        for c in text:
            pen.text((at * OVER, (foot - fy) * OVER), c, font=f, fill=255, anchor='ls')
            at += advance(bold, c) * px
        # (a letter's edge is drawn a little firmer than its mere share of the pixel, as a font's own drawing does)
        mask = mask.resize((w, h), Image.BOX).point(lambda v: round(min(255, 255 * (v / 255) ** 0.8) * min(1.0, alpha)))
        self.im.paste(Image.new('RGB', mask.size, colour), (fx, fy), mask)


def band(half):
    """The two diagonal bands of Britain's flag, corner to corner, as shapes with six corners."""
    return [(0, 0, half, 0, 1, 1 - half, 1, 1, 1 - half, 1, 0, half), (1, 0, 1, half, half, 1, 0, 1, 0, 1 - half, 1 - half, 0)]


# (four numbers: a box from corner to corner; more: a shape's corners one after the other. Without Britain's diagonals it was Iceland's flag)
FLAGS = {
    'UK': [((0, 0, 1, 1), 0x2A3B6E)] + [(q, 0xE8E2D4) for q in band(0.13)] + [(q, 0xA8322B) for q in band(0.05)] + [((0.40, 0, 0.60, 1), 0xE8E2D4), ((0, 0.36, 1, 0.64), 0xE8E2D4), ((0.44, 0, 0.56, 1), 0xA8322B), ((0, 0.42, 1, 0.58), 0xA8322B)],
    'GER': [((0, 0, 1, 0.334), 0x1B1B1B), ((0, 0.334, 1, 0.667), 0xE8E2D4), ((0, 0.667, 1, 1), 0xA8322B)],
    'ITA': [((0, 0, 0.334, 1), 0x2F6B3C), ((0.334, 0, 0.667, 1), 0xE8E2D4), ((0.667, 0, 1, 1), 0xA8322B)],
    'USA': [((0, i / 7, 1, (i + 1) / 7), 0xA8322B if i % 2 == 0 else 0xE8E2D4) for i in range(7)] + [((0, 0, 0.45, 0.57), 0x2A3B6E)],
    'JAP': [((0, 0, 1, 1), 0xE8E2D4), ((0.34, 0.26, 0.66, 0.74), 0xA8322B)],
    'SOV': [((0, 0, 1, 1), 0xA8322B)],
    'FRA': [((0, 0, 0.334, 1), 0x2A3B6E), ((0.334, 0, 0.667, 1), 0xE8E2D4), ((0.667, 0, 1, 1), 0xA8322B)],
}


def sea(w, h, eye, ships, mood):
    """A plain sea under a plain sky, with the ships as dark shapes where they are: enough to judge the screen by."""
    import numpy as np
    ex, ey, ez, head, pitch, fov = eye
    t = math.tan(math.radians(fov) / 2)
    hd, p = math.radians(head), math.radians(pitch)
    f = (math.sin(hd) * math.cos(p), math.cos(hd) * math.cos(p), math.sin(p))
    r = (math.cos(hd), -math.sin(hd), 0.0)
    u = (-math.sin(hd) * math.sin(p), -math.cos(hd) * math.sin(p), math.cos(p))
    vs = (np.arange(h) + 0.5) / h
    us = (np.arange(w) + 0.5) / w
    a = (2 * us - 1)[None, :] * t
    b = (1 - 2 * vs)[:, None] * t * h / w
    dx, dy, dz = f[0] + r[0] * a + u[0] * b, f[1] + r[1] * a + u[1] * b, f[2] + u[2] * b + 0 * a
    long = np.sqrt(dx * dx + dy * dy + dz * dz)
    el = dz / long
    top, low, water, far, glint = {'day': ((92, 112, 132), (186, 194, 196), (38, 58, 70), (120, 138, 148), 0.35), 'bright': ((150, 178, 205), (236, 232, 222), (74, 104, 118), (196, 206, 208), 0.9),
                                   'night': ((10, 13, 22), (30, 36, 48), (8, 13, 20), (24, 30, 40), 0.12)}[mood]
    top, low, water, far = (np.array(c, float) for c in (top, low, water, far))
    out = np.zeros((h, w, 3))
    k = np.clip(el / 0.35, 0, 1)[..., None] ** 0.6
    sky = low * (1 - k) + top * k
    az = np.arctan2(dx, dy)
    cloud = (np.sin(az * 23 + el * 60) + np.sin(az * 41 - el * 130 + 1.3) + np.sin(az * 9 + el * 210 + 4)) / 3
    sky = sky + (cloud * np.clip(el * 8, 0, 1) * (16 if mood != 'night' else 5))[..., None]
    d = np.where(el < -1e-4, ez / np.maximum(1e-4, -el), 1e7)
    px, py = ex + dx / long * d, ey + dy / long * d
    fade = np.exp(-d / 9000.0)[..., None]
    wave = np.zeros((h, w))
    for i, (l, dirn) in enumerate([(210, 0.4), (130, 1.1), (71, 0.1), (43, 0.9), (27, 1.7), (17, 0.6), (11, 1.4), (7, 0.2)]):
        cx, cy = math.sin(dirn), math.cos(dirn)
        wave += np.sin((px * cx + py * cy) * 2 * math.pi / l + i * 1.7 + 0.6 * np.sin(px / 97 + py / 143)) * np.exp(-d / (l * 60)) * 0.4
    ink = water * fade + far * (1 - fade) + (np.clip(wave, -1, 1) * 16 * (0.6 + glint))[..., None] + (np.clip(wave - 0.75, 0, 1) * 260 * glint)[..., None]
    out = np.where((el < -1e-4)[..., None], ink, sky)
    im = Image.fromarray(np.clip(out, 0, 255).astype('uint8'), 'RGB')

    def on(x, y, z):
        q = (x - ex, y - ey, z - ez)
        deep = sum(q[i] * f[i] for i in range(3))
        if deep < 5:
            return None
        return (0.5 + 0.5 * (q[0] * r[0] + q[1] * r[1]) / (deep * t)) * w, (0.5 - 0.5 * sum(q[i] * u[i] for i in range(3)) / (deep * t * h / w)) * h, deep

    size = {'bb': (240, 30, 9, 38), 'cv': (240, 30, 16, 30), 'ca': (180, 20, 7, 28), 'dd': (110, 11, 5, 18)}
    hulls = []
    for cls, x, y, face, n, firing, strength in ships:
        l, beam, deck, mast = size[cls]
        s, c = math.sin(math.radians(face)), math.cos(math.radians(face))
        for i in range(n):
            qx, qy = x - s * 3 * l * i, y - c * 3 * l * i
            hulls.append((math.hypot(qx - ex, qy - ey), cls, qx, qy, s, c, firing, strength))
    canvas = Canvas(im)
    for dist, cls, x, y, s, c, firing, strength in sorted(hulls, reverse=True):
        l, beam, deck, mast = size[cls]
        haze = math.exp(-dist / 14000.0)
        tone = tuple(round(a * haze + b * (1 - haze)) for a, b in zip((52, 56, 60) if mood != 'night' else (16, 18, 22), low))

        def solid(a0, a1, half, z0, z1, col):
            pts = [on(x + s * a + c * b, y + c * a - s * b, z) for a in (a0, a1) for b in (-half, half) for z in (z0, z1)]
            if any(q is None for q in pts):
                return
            hull = outline([(q[0], q[1]) for q in pts])
            canvas.shape((min(q[0] for q in hull), min(q[1] for q in hull), max(q[0] for q in hull), max(q[1] for q in hull)), col, 1.0, lambda dr, at: dr.polygon([at(*q) for q in hull], fill=255))

        wake = [on(x - s * a, y - c * a, 0) for a in (l * 0.45, l * 2.2)]
        if None not in wake:
            canvas.shape((min(q[0] for q in wake) - 4, min(q[1] for q in wake) - 4, max(q[0] for q in wake) + 4, max(q[1] for q in wake) + 4), (205, 214, 216) if mood != 'night' else (60, 70, 80), 0.35 * haze,
                         lambda dr, at: dr.line([at(wake[0][0], wake[0][1]), at(wake[1][0], wake[1][1])], fill=255, width=max(2, round(beam * w / (2 * t * max(60, dist)) * OVER * 0.8))))
        solid(-l / 2, l / 2, beam / 2, 0, deck, tone)
        dark = tuple(round(v * 0.86) for v in tone)
        if cls == 'cv':
            solid(l * 0.02, l * 0.16, beam / 5, deck, mast, dark)
        else:
            solid(l * 0.02, l * 0.16, beam / 4, deck, mast, dark)
            solid(-l * 0.16, -l * 0.08, beam / 5, deck, mast * 0.8, dark)
            solid(l * 0.24, l * 0.34, beam / 3.4, deck, deck + 6, dark)
            solid(-l * 0.34, -l * 0.25, beam / 3.4, deck, deck + 6, dark)
        q = on(x + s * l * 0.3, y + c * l * 0.3, deck + 8)
        if firing and q and dist < 9000 and hash((round(x), round(y))) % 3 == 0:
            rr = max(2.0, 26 * w / (2 * t * q[2]))
            for k, col, al in ((2.4, (232, 150, 60), 0.35), (1.2, (255, 214, 140), 0.8)):
                canvas.shape((q[0] - rr * k, q[1] - rr * k, q[0] + rr * k, q[1] + rr * k), col, al, lambda dr, at: dr.ellipse([at(q[0] - rr * k, q[1] - rr * k * 0.6), at(q[0] + rr * k, q[1] + rr * k * 0.6)], fill=255))
        if strength < 0.72 and q:
            for j in range(9):
                z = on(x - s * j * 16, y - c * j * 16, deck + 14 + j * 17)
                if z:
                    rr = (10 + j * 9) * w / (2 * t * z[2])
                    canvas.shape((z[0] - rr, z[1] - rr, z[0] + rr, z[1] + rr), (28, 26, 24), 0.4 * haze, lambda dr, at: dr.ellipse([at(z[0] - rr, z[1] - rr), at(z[0] + rr, z[1] + rr)], fill=255))
    return canvas.im


def outline(pts):
    pts = sorted(set(pts))
    if len(pts) < 3:
        return pts

    def half(p):
        o = []
        for q in p:
            while len(o) >= 2 and (o[-1][0] - o[-2][0]) * (q[1] - o[-2][1]) - (o[-1][1] - o[-2][1]) * (q[0] - o[-2][0]) <= 0:
                o.pop()
            o.append(q)
        return o[:-1]
    return half(pts) + half(pts[::-1])


def paint(listing, out, ground):
    ships, items, eye, w, h, scale = [], [], None, 0, 0, 1.0
    for line in open(listing, encoding='utf-8'):
        k, _, rest = line.rstrip('\n').partition(' ')
        if k == 'window':
            w, h, scale = rest.split()
            w, h, scale = int(float(w)), int(float(h)), float(scale)
        elif k == 'eye':
            eye = tuple(float(v) for v in rest.split())
        elif k == 'ship':
            v = rest.split()
            ships.append((v[0], float(v[1]), float(v[2]), float(v[3]), int(v[4]), v[5] == '1', float(v[6])))
        elif k == 'item':
            nums, _, word = rest.partition('|')
            items.append((nums.split(), word))
    if ground in ('day', 'bright', 'night'):
        base = sea(w, h, eye, ships, ground)
    else:
        base = Image.open(ground).convert('RGB')
        k = max(w / base.width, h / base.height)
        base = base.resize((math.ceil(base.width * k), math.ceil(base.height * k)), Image.LANCZOS).crop((0, 0, w, h))
    c = Canvas(base)
    for v, word in items:
        what = int(v[0])
        x, y, iw, ih, radius, thick = (float(a) * scale for a in v[2:8])
        fill, fa, edge, ea = rgb(int(v[8])), float(v[9]), rgb(int(v[10])), float(v[11])
        size, bold, picture, count = int(v[12]), int(v[13]), int(v[14]), int(v[15])
        pts = [(float(v[16 + 2 * i]) * scale, float(v[17 + 2 * i]) * scale) for i in range(count)]
        if what == 0:
            c.shape((x, y, x + iw, y + ih), fill, fa, lambda d, at: d.rectangle([at(x, y), last(at, x, y, x + iw, y + ih)], fill=255))
        elif what == 1:
            rr = min(radius, iw / 2, ih / 2)
            c.shape((x, y, x + iw, y + ih), fill, fa, lambda d, at: d.rounded_rectangle([at(x, y), last(at, x, y, x + iw, y + ih)], rr * OVER, fill=255))
            if thick > 0 and ea > 0:
                def ring(d, at):
                    d.rounded_rectangle([at(x, y), last(at, x, y, x + iw, y + ih)], rr * OVER, fill=255)
                    if iw > 2 * thick and ih > 2 * thick:
                        d.rounded_rectangle([at(x + thick, y + thick), tuple(q - 1 for q in at(x + iw - thick, y + ih - thick))], max(0, rr - thick) * OVER, fill=0)
                c.shape((x, y, x + iw, y + ih), edge, ea, ring)
        elif what == 2 and count > 1:
            half = max(thick, 0.75) / 2

            def stroke(d, at):
                for a, b in zip(pts, pts[1:]):
                    long = math.hypot(b[0] - a[0], b[1] - a[1])
                    if long < 1e-6:
                        continue
                    nx, ny = -(b[1] - a[1]) / long * half, (b[0] - a[0]) / long * half
                    d.polygon([at(a[0] + nx, a[1] + ny), at(b[0] + nx, b[1] + ny), at(b[0] - nx, b[1] - ny), at(a[0] - nx, a[1] - ny)], fill=255)
            xs, ys = [q[0] for q in pts], [q[1] for q in pts]
            c.shape((min(xs) - 2, min(ys) - 2, max(xs) + 2, max(ys) + 2), fill, fa, stroke)
        elif what == 3:
            xs, ys = [q[0] for q in pts], [q[1] for q in pts]
            c.shape((min(xs), min(ys), max(xs), max(ys)), fill, fa, lambda d, at: d.polygon([at(*q) for q in pts], fill=255))
        elif what == 4:
            for shape, col in FLAGS.get(word, [((0, 0, 1, 1), 0x555555)]):
                if len(shape) > 4:
                    ends = [(x + shape[k] * iw, y + shape[k + 1] * ih) for k in range(0, len(shape), 2)]
                    c.shape((x, y, x + iw, y + ih), rgb(col), fa, lambda d, at: d.polygon([at(*q) for q in ends], fill=255))
                    continue
                a0, b0, a1, b1 = shape
                box = (x + a0 * iw, y + b0 * ih, x + a1 * iw, y + b1 * ih)
                draw = 'ellipse' if word == 'JAP' and a0 > 0 else 'rectangle'
                c.shape(box, rgb(col), fa, lambda d, at: getattr(d, draw)([at(box[0], box[1]), tuple(q - 1 for q in at(box[2], box[3]))], fill=255))
        elif what == 5 and word:
            c.words(x, y, word, bold, size * 4 / 3 * scale, fill, fa)
    c.im.save(out)
    print(out, c.im.size, len(items))


if __name__ == '__main__':
    if len(sys.argv) >= 3 and sys.argv[1] == 'widths':
        widths(sys.argv[2])
    elif len(sys.argv) >= 4 and sys.argv[1] == 'paint':
        paint(sys.argv[2], sys.argv[3], sys.argv[4] if len(sys.argv) > 4 else 'day')
    else:
        sys.exit(__doc__)
