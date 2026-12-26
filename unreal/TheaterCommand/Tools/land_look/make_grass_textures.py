"""
Paints the ground battle's GRASS AND CORN: the pictures that M_LandGrass (Tools/build_content.py) lays on the standing
cards of the meadow, the steppe and the ripe corn (Battle/LandGrass.cpp's Card; release 2, the trial "thickgrass";
Brian, 24 December: "improving the graphics", "like I'm watching a World War II movie"). Until it, a tuft was fourteen
strips in a bunch as wide as a hand, so a meadow was a lawn with pot plants on it, and an ear of wheat one flat blade
three centimetres across. Here each card is a slab of the field a metre across: a hundred blades, or forty stalks of
wheat, each with its own ear.

    python3 Tools/land_look/make_grass_textures.py [--only corn,tall] [--out folder]      (numpy and Pillow; a minute)

writes, beside this script:

T_LandGrass.png    2048 by 2048 px. Each cell is a card's whole picture, its roots along the bottom; CELLS below says
                   where each lies and how many metres it is across and high (LandGrass.cpp's cells: keep the two
                   alike). From the top:
                       corn a, corn b                  ripe wheat to 1.0 m: stalks, dry leaves, nodding ears
                       tall a, tall b, steppe, weeds   the hay meadow and its seed heads; feather grass; a fallow's weeds
                       short a, short b                pasture, to 0.4 m
                       sward a over sward b, flowers   grazed turf, to 0.14 m; daisies, buttercups and clover in leaf
                   RGB  linear numbers, not colours: 0.5 is the card's paint as it is. Every cell has the same mean over
                        its blades (LEVEL; the corn's CORN_LEVEL), so a card is as bright as its paint. "flowers"
                        carries its own colours, for a card painted FLOWER_PAINT.
                   A    the blades (1); between them 0, written as 1/255 (as T_LandLeaves). The top PAD px of a cell are
                        empty, so the roots of the cell above do not bleed into its smaller pictures.

Everything is drawn from numbers with a fixed seed: nothing is fetched and nothing copied.

The cloud's painter (Tools/land_field/land_field_picture.cpp) reads the same picture.
"""
import argparse
import math
import os

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
SIDE = 2048
SS = 3  # drawn at three times the size, then brought down: soft edges
SEED = 19441224
LEVEL = 0.47  # every cell's mean over its blades
CORN_LEVEL = 0.33  # (the corn's: dark at its foot and bright in the ear, more than the rest can hold at LEVEL)
PAD = 20

# name: left, top, width, height (px), metres across (its height in metres follows: the pixels are square)
CELLS = {
    "corn_a": (0, 0, 1024, 768, 1.40),
    "corn_b": (1024, 0, 1024, 768, 1.40),
    "tall_a": (0, 768, 512, 512, 1.00),
    "tall_b": (512, 768, 512, 512, 1.00),
    "steppe": (1024, 768, 512, 512, 0.90),
    "weeds": (1536, 768, 512, 512, 1.00),
    "short_a": (0, 1280, 1024, 384, 1.15),
    "short_b": (1024, 1280, 1024, 384, 1.15),
    "sward_a": (0, 1664, 1024, 192, 0.85),
    "sward_b": (0, 1856, 1024, 192, 0.85),
    "flowers": (1024, 1664, 1024, 384, 1.15),
}

FLOWER_PAINT = (186, 186, 186)  # (sRGB: a card of flowers is painted this, and its picture holds the colours)


def lin(c):
    """An sRGB byte colour as linear numbers, the way M_LandGrass makes a card's paint linear (a power of 2.2)."""
    return np.power(np.asarray(c, dtype=np.float64) / 255.0, 2.2)


class Sheet:
    """One cell being drawn: metres across from its middle, metres up from its roots, further things first."""

    def __init__(self, name):
        _, _, self.w, self.h, self.across = CELLS[name]
        self.ppm = self.w / self.across  # px a metre
        self.high = (self.h - PAD) / self.ppm
        self.im = Image.new("RGBA", (self.w * SS, self.h * SS), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)

    def at(self, p):
        return ((p[0] + self.across / 2) * self.ppm * SS, (self.h - p[1] * self.ppm) * SS)

    def ink(self, c):
        return tuple(int(v) for v in np.clip(np.asarray(c) * 255.0, 1, 255)) + (255,)

    def poly(self, pts, c):
        self.d.polygon([self.at(p) for p in pts], fill=self.ink(c))

    def ribbon(self, spine, half, shade, fold=0.10):
        """A blade or a stem along spine, half wide (metres) at each point; shade(t) its colour from foot to tip; its two
        halves apart by fold (a blade is creased down its middle, and one half faces the light)."""
        n = len(spine)
        side = []
        for k in range(n):
            a, b = spine[max(0, k - 1)], spine[min(n - 1, k + 1)]
            dx, dy = b[0] - a[0], b[1] - a[1]
            ln = math.hypot(dx, dy) or 1.0
            side.append((-dy / ln, dx / ln))
        least = 0.42 / self.ppm  # (nothing thinner than eight tenths of a pixel: the clip would drop it)
        for k in range(n - 1):
            c = np.asarray(shade((k + 0.5) / (n - 1)))
            p, q = spine[k], spine[k + 1]
            hp, hq = max(half[k], least), max(half[k + 1], least * 0.6)
            for s, f in ((1.0, 1.0 + fold), (-1.0, 1.0 - fold)):
                self.poly([p, (p[0] + s * side[k][0] * hp, p[1] + s * side[k][1] * hp), (q[0] + s * side[k + 1][0] * hq, q[1] + s * side[k + 1][1] * hq), q], c * f)

    def blob(self, c, rx, ry, turn, col):
        ca, sa = math.cos(turn), math.sin(turn)
        self.poly([(c[0] + rx * math.cos(t) * ca - ry * math.sin(t) * sa, c[1] + rx * math.cos(t) * sa + ry * math.sin(t) * ca) for t in np.linspace(0, 2 * math.pi, 10, endpoint=False)], col)

    def done(self, level=LEVEL):
        """Brought down to size, its colours spread into the gaps (so no dark edge bleeds in), its mean made level."""
        a = np.asarray(self.im, dtype=np.float64) / 255.0
        a = a.reshape(self.h, SS, self.w, SS, 4)
        cover = a[..., 3].mean(axis=(1, 3))
        rgb = (a[..., :3] * a[..., 3:4]).sum(axis=(1, 3)) / np.maximum(a[..., 3:4].sum(axis=(1, 3)), 1e-9)
        solid = cover >= 0.5
        if level:
            rgb = rgb * (level / rgb[solid].mean())
        # (the gaps: the colours of the nearest blades, from ever smaller pictures of it)
        fill, weight = rgb * cover[..., None], cover.copy()
        levels = [(fill, weight)]
        while min(levels[-1][1].shape) >= 4:
            f, w = levels[-1]
            hh, ww = f.shape[0] // 2 * 2, f.shape[1] // 2 * 2
            levels.append((f[:hh, :ww].reshape(hh // 2, 2, ww // 2, 2, 3).sum(axis=(1, 3)), w[:hh, :ww].reshape(hh // 2, 2, ww // 2, 2).sum(axis=(1, 3))))
        base = levels[-1][0].sum(axis=(0, 1)) / max(levels[-1][1].sum(), 1e-9)
        out = np.tile(base, levels[-1][1].shape + (1,))
        for f, w in reversed(levels[:-1]):
            up = np.repeat(np.repeat(out, 2, axis=0), 2, axis=1)
            up = np.pad(up, ((0, max(0, f.shape[0] - up.shape[0])), (0, max(0, f.shape[1] - up.shape[1])), (0, 0)), mode="edge")[: f.shape[0], : f.shape[1]]
            share = np.clip(w, 0, 1)[..., None]
            out = up * (1 - share) + f / np.maximum(w, 1e-9)[..., None] * share
        rgb = np.where(cover[..., None] > 0.02, rgb, out)
        return np.dstack([np.clip(rgb, 0, 1), np.where(cover < 1.0 / 255.0, 1.0 / 255.0, cover)])


def envelope(x, across, r, fall=0.75, late=3.0):
    """How high the grass stands at x of a card: full in its middle, ragged and lower to its ends (by fall at its very
    end, the later the greater late), so a card is a clump and not a length of fence."""
    u = abs(x) / (0.5 * across)
    return max(0.0, 1.0 - fall * u ** late) * (0.86 + 0.14 * r.random())


# (the grasses' cards are rounded off much sooner than the corn's, which stands shoulder to shoulder in its field: a clump
# alone on bare ground, with a side as straight as a box's, was a box)
ROUNDED = {"fall": 0.88, "late": 1.9}


def arc(foot, lean, high, droop, n=7):
    """A blade's line: up from foot, bending over to lean metres aside at its tip, which droops."""
    return [(foot + lean * (k / n) ** 1.8, high * (k / n) * (1.0 - droop * (k / n) ** 3)) for k in range(n + 1)]


def blade_half(w, n=7):
    return [w * v for v in np.interp(np.linspace(0, 1, n + 1), [0, 0.12, 0.35, 0.75, 1.0], [0.4, 0.8, 1.0, 0.6, 0.0])]


def rooted(s, r, q, deep):
    """Where a blade of the row q (0 the furthest, 1 the nearest) has its root: along the card, and up the picture. A
    clump is a round patch of ground deep metres high in the picture, looked at a little from above: the furthest rows
    stand up the card, the nearest at its foot, both short; the longest lies between them. So its lower edge is a ragged
    bow. With every root on one line the card's own foot showed, as a ruler's edge laid across the field (two of them
    a corner of a paving slab)."""
    row = min(1.0, max(0.0, q + r.normal(0.0, 0.09)))
    wide = (1.0 - abs(2.0 * row - 1.0) ** 2.4) ** (1.0 / 2.4)
    # (thinner toward the card's ends: a clump fades out, a length of fence stops)
    along = 2.0 * r.random() - 1.0 if r.random() < 0.45 else r.random() + r.random() - 1.0
    return 0.47 * s.across * along * max(0.12, wide), deep * (1.0 - row) ** 0.8


def grass(s, r, count, low, tall, width, depth_from=0.45, dry=0.12, lean=0.35, warm=(1.35, 1.05, 0.95), roots=0.34, deep=0.12):
    """count blades, the furthest first and darkest; each dark in the press at its foot and light at its tip."""
    order = np.linspace(0.0, 1.0, count)
    for q in order:
        x, foot = rooted(s, r, q, deep)
        top = envelope(x, s.across, r, **ROUNDED) * s.high
        high = min(top, (low + (tall - low) * r.random() ** 1.2) * (0.2 + 0.8 * envelope(x, s.across, r, **ROUNDED)))
        way = r.normal(0.0, lean) * high
        way = np.clip(way, -s.across / 2 - x + 0.01, s.across / 2 - x - 0.01)
        value = (depth_from + (1.0 - depth_from) * q) * r.uniform(0.82, 1.18)
        hue = np.array([r.uniform(0.9, 1.14), 1.0, r.uniform(0.85, 1.1)])
        if r.random() < dry:
            hue = np.array(warm) * r.uniform(0.95, 1.15)
        w = width * r.uniform(0.7, 1.25)
        high = min(high, s.high - foot - 0.004)

        def shade(t, value=value, hue=hue, high=high):
            up = t * high / s.high  # (dark by its height over the roots, not along itself)
            return hue * value * (roots + (1.0 - roots) * min(1.0, up * 2.2) ** 0.8) * (0.9 + 0.22 * t) * 0.62
        s.ribbon([(a, b + foot) for a, b in arc(x, way, high, r.uniform(0.0, 0.32))], blade_half(w), shade, fold=r.uniform(0.04, 0.2))


def head(s, r, neck, way, kind, col, size=1.0):
    """A grass's seed head from its neck on along way (a unit vector): 0 an open panicle, 1 a dense spike, 2 a spike of
    spikelets set alternately, 3 a drooping one-sided spray."""
    ax = np.array(way)
    out = np.array([-ax[1], ax[0]])
    neck = np.array(neck)
    if kind == 0:
        long = 0.10 * size
        for k in range(8):
            t = k / 8.0
            root = neck + ax * long * t
            for sg in (-1, 1):
                if r.random() < 0.25:
                    continue
                br = (0.024 * (1 - t) + 0.005) * r.uniform(0.4, 1.4) * size
                tip = root + ax * br * r.uniform(0.7, 1.5) + out * sg * br
                s.ribbon([tuple(root), tuple(tip)], [0.0005, 0.0005], lambda t, c=col: np.asarray(c) * 0.8, 0.0)
                s.blob(tip, 0.0022 * size, 0.0040 * size, math.atan2(ax[1], ax[0]) - math.pi / 2 + sg * 0.6, np.asarray(col) * r.uniform(0.85, 1.2))
    elif kind == 1:
        long = 0.075 * size
        for k in range(14):
            t = k / 13.0
            w = 0.0040 * math.sin(math.pi * min(1.0, 0.18 + 0.82 * t)) ** 0.5 * size
            c = neck + ax * long * t
            s.blob(c, max(w, 0.0014), 0.0046 * size, math.atan2(ax[1], ax[0]) - math.pi / 2, np.asarray(col) * r.uniform(0.85, 1.15) * (0.88 + 0.12 * (k % 2)))
    elif kind == 2:
        long = 0.11 * size
        for k in range(9):
            t = k / 8.0
            sg = 1 if k % 2 else -1
            c = neck + ax * long * t + out * sg * 0.0030
            s.blob(c, 0.0021 * size, 0.0068 * size, math.atan2(ax[1], ax[0]) - math.pi / 2 - sg * 0.35, np.asarray(col) * r.uniform(0.85, 1.15))
    else:
        long = 0.12 * size
        for k in range(12):
            t = k / 11.0
            c = neck + ax * long * t
            for j in range(2):
                d = c + np.array([math.copysign(0.012, ax[0]) * r.uniform(0.2, 1.2), -0.014 * r.uniform(0.4, 1.2)]) * (1 - 0.5 * t) * size
                s.ribbon([tuple(c), tuple(d)], [0.0004, 0.0004], lambda t, cc=col: np.asarray(cc) * 0.85, 0.0)
                s.blob(d, 0.0019 * size, 0.0036 * size, 0.3, np.asarray(col) * r.uniform(0.85, 1.2))


def culms(s, r, count, low, tall, kinds, cols, size=1.0, deep=0.12):
    """count flowering stems among the blades, each nodding its head."""
    for q in range(count):
        x = (r.random() - 0.5) * s.across * 0.84
        high = min(s.high * 0.88, (low + (tall - low) * r.random())) * (0.35 + 0.65 * envelope(x, s.across, r, **ROUNDED))
        lean = r.normal(0.0, 0.10) * high
        nod = r.uniform(0.15, 0.75) * (1 if lean >= 0 else -1)
        up = deep * r.uniform(0.15, 0.85)
        spine = [(x + lean * (k / 6) ** 1.6, min(up, 0.3 * high) + (high - min(up, 0.3 * high)) * k / 6) for k in range(7)]
        value = r.uniform(0.8, 1.15)
        s.ribbon(spine, [0.0013] * 7, lambda t, v=value: np.array([1.05, 1.0, 0.85]) * v * (0.32 + 0.4 * t) * 0.8, 0.05)
        k = kinds[int(r.integers(len(kinds)))]
        head(s, r, spine[-1], (math.sin(nod), math.cos(nod)), k, np.asarray(cols[int(r.integers(len(cols)))]) * value, size)


def corn(name, r):
    """Ripe wheat: the furthest stalks dark in the crop's shade, the nearest lit; dry leaves hanging at half its height;
    each ear bowed over by its own weight, two rows of spikelets and the short beards between."""
    s = Sheet(name)
    straw, gold = np.array([1.0, 1.0, 1.0]), np.array([1.12, 1.06, 0.92])
    count = 118
    for i in range(count):
        q = i / (count - 1.0)
        x = (r.random() - 0.5) * s.across * 0.88
        edge = envelope(x, s.across, r)
        high = r.uniform(0.80, 0.97) * (0.55 + 0.45 * edge)
        wind = r.normal(0.045, 0.035)
        value = (0.36 + 0.64 * q ** 1.3) * r.uniform(0.84, 1.16)
        green = r.random() * 0.25
        tone = straw * (1 - green) + np.array([0.72, 0.92, 0.75]) * green

        def shade(t, value=value, tone=tone, high=high):
            return tone * value * (0.16 + 0.62 * min(1.0, (t * high / 0.78)) ** 1.7) * 0.92
        spine = [(x + wind * (k / 8) ** 2, high * k / 8) for k in range(9)]
        # (its leaves first: they hang behind it)
        for _ in range(1 if r.random() < 0.5 else 2):
            node = r.uniform(0.18, 0.74)
            foot = (x + wind * node ** 2, high * node)
            sg = -1 if r.random() < 0.5 else 1
            if abs(foot[0]) > 0.5 * s.across - 0.17:
                sg = -1 if foot[0] > 0 else 1  # (none cut off at the card's edge)
            long = r.uniform(0.10, 0.20)
            # (up from its node and over, the way it goes turning ever faster: withered, no two alike)
            lf, a, px, py = [foot], r.uniform(0.9, 1.35), foot[0], foot[1]
            hang = r.uniform(1.9, 3.0)
            for k in range(9):
                px += sg * math.cos(a) * long / 7.0
                py += math.sin(a) * long / 7.0
                lf.append((px, py))
                a = max(-1.5, a - hang / 9.0 * (0.6 + 0.9 * k / 8.0))
            w = r.uniform(0.0024, 0.0040)
            dull = value * (0.16 + 0.46 * node) * r.uniform(0.8, 1.15)
            s.ribbon(lf, [0.5 * w, 0.8 * w, w, w, w, 0.9 * w, 0.75 * w, 0.55 * w, 0.3 * w, 0.0], lambda t, d=dull, tn=tone: tn * np.array([1.0, 0.94, 0.8]) * d, 0.14)
        s.ribbon(spine, [0.0019, 0.0019, 0.0018, 0.0018, 0.0017, 0.0017, 0.0016, 0.0015, 0.0014], shade, 0.18)
        # (its ear, bowed over: the neck bends on through the ear)
        nod = math.copysign(r.uniform(0.35, 1.5), wind + 0.02)
        a0 = math.atan2(wind * 2, high) + 0.25 * nod
        long = r.uniform(0.075, 0.10)
        n = 9
        p = np.array(spine[-1])
        for k in range(n):
            t = k / (n - 1.0)
            a = a0 + nod * 0.75 * t
            ax = np.array([math.sin(a), math.cos(a)])
            ot = np.array([ax[1], -ax[0]])
            girth = 1.0 if 0.12 < t < 0.75 else 0.72
            turn = -a
            for sg in (-1, 1):
                lit = 1.12 if sg * ot[1] >= 0 else 0.84
                c = p + ot * sg * 0.0033 * girth + ax * (0.0025 if sg > 0 else 0.0)
                if k >= 3 and r.random() < 0.55:
                    beard = c + ax * r.uniform(0.014, 0.026) + ot * sg * r.uniform(0.003, 0.009)
                    s.ribbon([tuple(c), tuple(beard)], [0.0005, 0.0004], lambda t, v=value: gold * v * 0.66, 0.0)
                s.blob(c, 0.0032 * girth, 0.0074, turn - sg * 0.30, gold * value * lit * r.uniform(0.9, 1.1) * 0.80)
            p = p + ax * long / n
    return s.done(level=CORN_LEVEL)


def tall(name, r):
    s = Sheet(name)
    grass(s, r, 118, 0.30, 0.86, 0.0030, dry=0.16)
    # (heads against a green paint: buff, straw, purple-grey, silver-green, as numbers about it)
    culms(s, r, 15, 0.66, 0.86, (0, 1, 2, 3), ((0.86, 0.66, 0.62), (0.92, 0.72, 0.66), (0.62, 0.52, 0.66), (0.70, 0.70, 0.64)))
    grass(s, r, 44, 0.18, 0.52, 0.0031, depth_from=0.9, dry=0.1)
    return s.done()


def steppe(name, r):
    """The July steppe: fine tussock blades going to straw, and feather grass, its long silver awns all blown one way."""
    s = Sheet(name)
    grass(s, r, 160, 0.20, 0.62, 0.0020, dry=0.45, lean=0.3, warm=(1.4, 1.12, 0.95))
    for q in range(17):
        x = (r.random() - 0.62) * s.across * 0.7
        high = r.uniform(0.42, 0.66)
        lean = r.uniform(0.02, 0.10)
        up = r.uniform(0.02, 0.10)
        spine = [(x + lean * (k / 5) ** 2, up + (high - up) * k / 5) for k in range(6)]
        v = r.uniform(0.8, 1.15)
        s.ribbon(spine, [0.0011] * 6, lambda t, v=v: np.array([1.15, 1.0, 0.85]) * v * (0.3 + 0.3 * t), 0.0)
        for j in range(4):
            long = r.uniform(0.16, 0.27)
            up = r.uniform(0.5, 1.15)
            pl = []
            px, py = spine[-1]
            for k in range(8):
                a = up - 1.35 * (k / 7.0)
                pl.append((px, py))
                px += math.cos(a) * long / 7
                py += math.sin(a) * long / 7
            pl = [(min(a, s.across / 2 - 0.004), b) for a, b in pl]
            s.ribbon(pl, [0.0006, 0.0011, 0.0016, 0.0019, 0.0019, 0.0016, 0.0011, 0.0], lambda t, v=v: np.array([0.98, 0.94, 1.0]) * v * (0.72 + 0.2 * t), 0.08)
    grass(s, r, 34, 0.12, 0.34, 0.0020, depth_from=0.9, dry=0.4, warm=(1.4, 1.12, 0.95))
    return s.done()


def weeds(name, r):
    """A fallow's weeds: mugwort and thistle, branched and leafy, an umbel gone brown, grass about their feet."""
    s = Sheet(name)
    grass(s, r, 80, 0.18, 0.62, 0.0031, dry=0.2)
    for q in range(8):
        x = (r.random() - 0.5) * s.across * 0.74
        high = r.uniform(0.5, 0.88) * (0.75 + 0.25 * envelope(x, s.across, r))
        lean = r.normal(0.0, 0.06)
        kind = q % 3
        v = r.uniform(0.75, 1.15)
        up = r.uniform(0.02, 0.10)
        spine = [(x + lean * (k / 6) ** 1.5, up + (high - up) * k / 6) for k in range(7)]
        s.ribbon(spine, [0.0026, 0.0025, 0.0023, 0.0021, 0.0018, 0.0015, 0.0012], lambda t, v=v: np.array([1.0, 0.86, 0.8]) * v * (0.28 + 0.24 * t), 0.15)
        if kind < 2:
            for k in range(15):
                t = 0.16 + 0.8 * k / 14.0
                sg = 1 if k % 2 else -1
                foot = (x + lean * t ** 1.5, high * t)
                long = (0.095 if kind == 0 else 0.08) * (1.1 - 0.7 * t) * r.uniform(0.7, 1.2)
                tip = (foot[0] + sg * long, foot[1] + long * r.uniform(0.0, 0.7))
                mid = ((foot[0] + tip[0]) / 2, (foot[1] + tip[1]) / 2 + 0.12 * long)
                s.ribbon([foot, mid, tip], [0.002, 0.0075 * (1.15 - 0.7 * t), 0.0], lambda u, v=v, t=t: np.array([0.86, 0.96, 0.92]) * v * (0.3 + 0.34 * t), 0.16)
            if kind == 1:
                for j in range(3):
                    s.blob((spine[-1][0] + r.normal(0, 0.012), spine[-1][1] + r.uniform(-0.01, 0.012)), 0.0065, 0.0085, 0.0, np.array([0.95, 0.5, 0.95]) * v * 0.9)
            else:
                for j in range(22):
                    t = r.uniform(0.72, 1.0)
                    s.blob((x + lean * t + r.normal(0, 0.018 * (1.25 - t) * 4), high * t), 0.0022, 0.0034, 0.0, np.array([0.95, 0.88, 0.8]) * v * 0.72)
        else:
            for j in range(13):
                a = math.radians(-58 + 116 * j / 12.0)
                tip = (spine[-1][0] + 0.046 * r.uniform(0.7, 1.1) * math.sin(a), spine[-1][1] + 0.040 * r.uniform(0.75, 1.1) * math.cos(a) - 0.006)
                s.ribbon([spine[-1], tip], [0.0006, 0.0006], lambda t, v=v: np.array([1.2, 0.95, 0.8]) * v * 0.5, 0.0)
                s.blob(tip, 0.0046 * r.uniform(0.7, 1.2), 0.0030, 0.0, np.array([1.3, 0.98, 0.85]) * v * r.uniform(0.45, 0.65))
    grass(s, r, 22, 0.12, 0.36, 0.0032, depth_from=0.9)
    return s.done()


def short(name, r):
    s = Sheet(name)
    grass(s, r, 270, 0.10, 0.385, 0.0024, dry=0.12)
    culms(s, r, 7, 0.27, 0.35, (1, 1, 2), ((0.80, 0.68, 0.62), (0.66, 0.62, 0.62)), size=0.6)
    # (clover and plantain at its foot)
    for k in range(46):
        x, y = rooted(s, r, k / 45.0, 0.12)
        y += r.uniform(0.008, 0.05)
        v = r.uniform(0.34, 0.6)
        for j in range(3):
            a = r.uniform(0, 6.28) + j * 2.1
            s.blob((x + 0.006 * math.cos(a), y + 0.004 * math.sin(a)), 0.0062, 0.0040, a, np.array([0.78, 1.0, 0.8]) * v)
    grass(s, r, 80, 0.05, 0.19, 0.0024, depth_from=0.85, dry=0.1)
    return s.done()


def sward(name, r):
    s = Sheet(name)
    grass(s, r, 330, 0.045, 0.135, 0.0019, dry=0.14, roots=0.42, deep=0.05)
    for k in range(40):
        x, y = rooted(s, r, k / 39.0, 0.05)
        y += r.uniform(0.004, 0.02)
        v = r.uniform(0.4, 0.66)
        for j in range(3):
            a = r.uniform(0, 6.28) + j * 2.1
            s.blob((x + 0.005 * math.cos(a), y + 0.0032 * math.sin(a)), 0.0052, 0.0034, a, np.array([0.8, 1.0, 0.8]) * v)
    grass(s, r, 150, 0.03, 0.085, 0.0019, depth_from=0.85, dry=0.12, roots=0.5, deep=0.05)
    return s.done()


def flowers(name, r):
    """Ox-eye daisies, buttercups and red clover over their own leaves, in their own colours (FLOWER_PAINT)."""
    s = Sheet(name)
    paint = lin(FLOWER_PAINT)
    num = lambda c: lin(c) / paint * 0.5
    green, straw, white, yellow, heart, pink = num((98, 118, 58)), num((132, 126, 74)), num((222, 220, 206)), num((214, 178, 34)), num((196, 146, 26)), num((150, 82, 104))

    def leafy(count, low, tall, from_):
        for q in np.linspace(from_, 1.0, count):
            x, foot = rooted(s, r, (q - from_) / (1.0 - from_), 0.10)
            high = (low + (tall - low) * r.random() ** 1.3) * (0.25 + 0.75 * envelope(x, s.across, r, **ROUNDED))
            way = np.clip(r.normal(0, 0.4) * high, -s.across / 2 - x + 0.01, s.across / 2 - x - 0.01)
            c = (straw if r.random() < 0.12 else green) * q * r.uniform(0.8, 1.25)
            s.ribbon([(a, b + foot) for a, b in arc(x, way, high, r.uniform(0, 0.3))], blade_half(r.uniform(0.002, 0.0038)), lambda t, c=c, high=high: c * (0.5 + 0.65 * min(1.0, 2.2 * t * high / s.high)), 0.14)
    leafy(110, 0.08, 0.30, 0.45)
    spots = []
    for q in range(26):
        kind = ("daisy", "butter", "butter", "clover", "daisy")[q % 5]
        for _ in range(12):
            x = (r.random() - 0.5) * s.across * 0.86
            top = {"daisy": r.uniform(0.24, 0.375), "butter": r.uniform(0.18, 0.33), "clover": r.uniform(0.11, 0.2)}[kind] * (0.78 + 0.22 * envelope(x, s.across, r))
            if all(math.hypot(x - a, top - b) > 0.032 for a, b in spots):
                break
        spots.append((x, top))
        foot = x + r.normal(0, 0.03)
        up = r.uniform(0.02, 0.08)
        spine = [(foot + (x - foot) * (k / 5) ** 1.4, up + (top - up) * k / 5) for k in range(6)]
        s.ribbon(spine, [0.0014] * 6, lambda t: green * (0.45 + 0.75 * t), 0.1)
        v = r.uniform(0.88, 1.1)
        if kind == "daisy":
            flat, turn = r.uniform(0.34, 0.8), r.normal(0, 0.25)
            for j in range(15):
                a = 2 * math.pi * j / 15 + r.normal(0, 0.06)
                rad = 0.0165 * r.uniform(0.88, 1.08)
                ex, ey = math.cos(a) * rad, math.sin(a) * rad * flat
                ct, st = math.cos(turn), math.sin(turn)
                tip = (x + ex * ct - ey * st, top + ex * st + ey * ct)
                mid = (x + (tip[0] - x) * 0.62, top + (tip[1] - top) * 0.62)
                s.ribbon([(x, top), mid, tip], [0.0012, 0.0031, 0.0016], lambda t, a=a: white * v * (0.86 + 0.14 * math.sin(a)), 0.06)
            s.blob((x, top + 0.0012), 0.0056, 0.0056 * max(0.55, flat), turn, heart * v)
        elif kind == "butter":
            for j in range(5):
                a = 2 * math.pi * j / 5 + r.uniform(-0.2, 0.2)
                s.blob((x + 0.0052 * math.cos(a), top + 0.0034 * math.sin(a)), 0.0050, 0.0044, a, yellow * v * (0.88 + 0.16 * math.sin(a)))
            s.blob((x, top), 0.0024, 0.0020, 0.0, heart * v * 0.8)
        else:
            for j in range(26):
                a, d = r.uniform(0, 6.28), r.random() ** 0.5
                s.blob((x + 0.0085 * d * math.cos(a), top + 0.0085 * d * math.sin(a)), 0.0016, 0.0034, -a + 1.57, pink * v * (0.75 + 0.45 * r.random()))
    leafy(56, 0.05, 0.17, 0.85)
    return s.done(level=None)


PAINT = {"corn_a": corn, "corn_b": corn, "tall_a": tall, "tall_b": tall, "steppe": steppe, "weeds": weeds, "short_a": short, "short_b": short,
         "sward_a": sward, "sward_b": sward, "flowers": flowers}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", default="")
    ap.add_argument("--out", default=HERE)
    args = ap.parse_args()
    path = os.path.join(args.out, "T_LandGrass.png")
    sheet = np.zeros((SIDE, SIDE, 4), dtype=np.uint8)
    only = [w for w in args.only.split(",") if w]
    if only and os.path.isfile(path):
        sheet = np.asarray(Image.open(path).convert("RGBA")).copy()
    for k, (name, (left, top, w, h, across)) in enumerate(CELLS.items()):
        if only and not any(name.startswith(o) for o in only):
            continue
        cell = PAINT[name](name, np.random.default_rng([SEED, k]))
        sheet[top : top + h, left : left + w] = np.clip(np.round(cell * 255.0), 0, 255).astype(np.uint8)
        share = (cell[..., 3] >= 0.5).mean()
        print(f"{name}: {across:.2f} m across, {h / (w / across):.2f} m high, {100 * share:.0f}% of it blades")
    Image.fromarray(sheet, "RGBA").save(path)
    print("wrote", path)


if __name__ == "__main__":
    main()
