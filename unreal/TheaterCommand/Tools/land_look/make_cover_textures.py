"""
Paints what lies over a land (release 2, the row "fieldrows"), which M_LandFields (Tools/build_content.py, build_land_surface;
Battle/LandRowsChip.inl, Laid) lays over the ground: snow the wind has worked, the desert's sand on its gravel, scrub and tall
grass on open ground. Everything here is made from numbers with a fixed seed: nothing is fetched and nothing copied.

    python3 Tools/land_look/make_cover_textures.py        (numpy and Pillow; about a minute)

writes, beside this script, each 2048 px and 64 m square, the wind blowing along +u:

T_LandDrift.png    snow
T_LandSand.png     sand over gravel, with its thorn bushes (the darkest of its alpha: 0.04 to 0.24, by which of them come first
                   where few grow)
T_LandScrub.png    bushes, and the stones between (the lightest of its alpha, over 0.86)
T_LandTall.png     grass as high as a man, blade by blade
                   R  how steeply it rises along the wind (0.5 level; 0 and 1: half a metre in a metre)
                   G  the same across the wind
                   B  how high it lies, each height as often as the next: what shows between is what lies lowest
                      (T_LandScrub: how far a place is from a bush's middle, so more of the land makes more and bigger bushes)
                   A  its own light and dark, 0.5 as painted

and Battle/LandSandBushes.inl and its like: where the pictures' bushes stand, so that round the eye they stand there in the round
(LandField's Clutter).

Every picture repeats without a seam. Alpha is never 0, because Unreal's PNG import fills the colour of fully clear pixels.
"""
import os
import sys
import numpy as np
from make_ground_textures import coarse, save

HERE = os.path.dirname(os.path.abspath(__file__))
BATTLE = os.path.join(HERE, "..", "..", "Source", "TheaterCommand", "Battle")
SEED = 19441
N, METRES = 2048, 64.0
PIXEL = N / METRES  # pixels to a metre


def normalised(x):
    return ((x - x.mean()) / x.std()).astype(np.float32)


class Maker:
    """Numbers over the square that repeat, from one seed."""

    def __init__(self, seed):
        self.rng = np.random.default_rng(seed)
        self.fx, self.fy = np.fft.rfftfreq(N) * PIXEL, np.fft.fftfreq(N) * PIXEL

    def shaped(self, strength):
        waves = np.fft.rfft2(self.rng.standard_normal((N, N)).astype(np.float32))
        return normalised(np.fft.irfft2(waves * strength, s=(N, N)))

    def noise(self, size, power=1.0, stretch=1.0):
        """No wave shorter than so many metres (stretch times that along the wind)."""
        r = np.hypot(self.fy[:, None], self.fx[None, :] * stretch) * size
        return self.shaped(np.where((r <= 1.0) & (r > 0.0), np.maximum(r, 1e-3) ** -power, 0.0))

    def band(self, size, wide, stretch=1.0):
        """Waves of about so many metres, and few others."""
        r = np.hypot(self.fy[:, None], self.fx[None, :] * stretch) * size
        strength = np.exp(-(np.log(np.maximum(r, 1e-6)) / wide) ** 2)
        strength[0, 0] = 0.0
        return self.shaped(strength)

    def blurred(self, h, size):
        return np.fft.irfft2(np.fft.rfft2(h) * np.exp(-2.0 * (np.pi * size) ** 2 * (self.fx[None, :] ** 2 + self.fy[:, None] ** 2)), s=(N, N)).astype(np.float32)


def tail(h, slope):
    """What the wind leaves behind a height: every place as high as the highest upwind of it, less so much for each metre."""
    out, k = h.copy(), 1
    while k < N // 2:
        out = np.maximum(out, np.roll(out, k, 1) - slope * k / PIXEL)
        k *= 2
    return out


def moved(h, du, dv):
    """Every place read so many metres away, between the pixels."""
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    x, y = (x + du * PIXEL) % N, (y + dv * PIXEL) % N
    x0, y0 = np.floor(x).astype(np.int32), np.floor(y).astype(np.int32)
    fx, fy = x - x0, y - y0
    x0, y0 = x0 % N, y0 % N
    x1, y1 = (x0 + 1) % N, (y0 + 1) % N
    return (h[y0, x0] * (1 - fx) + h[y0, x1] * fx) * (1 - fy) + (h[y1, x0] * (1 - fx) + h[y1, x1] * fx) * fy


def slopes(h):
    """How steeply heights in metres rise along the wind and across it, as the picture keeps them."""
    along = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * PIXEL / 2.0
    across = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * PIXEL / 2.0
    return np.clip(0.5 + along, 0, 1), np.clip(0.5 + across, 0, 1)


def evened(x):
    """Each number as often as the next, 0 to 1, in the same order."""
    order = np.sort(x[::4, ::4].ravel())
    return np.interp(x.ravel(), order, np.linspace(0.0, 1.0, order.size)).reshape(x.shape).astype(np.float32)


def drift(m):
    """Snow the wind has worked: crests cut steep on the side it comes from and drawn out long behind (sastrugi), small ones
    riding on the big, thick in some places and smooth in others."""
    def crests(size, wide, stretch, over, high, slope):
        return tail(np.maximum(m.band(size, wide, stretch), over) * high, slope)

    big, mid, low = crests(5.0, 0.45, 1.6, 0.2, 0.16, 0.035), crests(2.0, 0.4, 1.5, 0.35, 0.075, 0.03), crests(0.8, 0.4, 1.3, 0.4, 0.028, 0.03)
    gate = np.clip(0.5 + 0.5 * m.noise(12.0, 1.0, 1.4), 0.0, 1.3)
    h = big + mid * gate + low * (0.4 + 0.6 * gate)
    h = m.blurred(moved(h, 0.6 * m.noise(6.0, 1.2), 0.5 * m.noise(7.0, 1.2, 1.5)), 0.04) + 0.003 * m.noise(0.12, 0.3, 2.0)
    own = 0.5 + 0.10 * m.noise(0.06, 0.25, 2.2) + 0.06 * m.noise(0.5, 0.8, 2.5)
    return (*slopes(h), evened(h + 0.03 * m.noise(9.0, 1.0)), np.clip(own, 0.0, 1.0))


def spots(m, many, small, big, where):
    """So many round things strewn over the square, more of them where the map of `where` (0 to 1) says, small ones oftener than
    big: along, across and radius in metres."""
    out = []
    while len(out) < many:
        x, y, u, r = m.rng.random(4)
        if u > where[int(y * N) % N, int(x * N) % N]:
            continue
        out.append((x * METRES, y * METRES, small + (big - small) * r ** 2.2))
    return out


def stamped(things, reach, shape, over=np.maximum, start=0.0):
    """Each of the things drawn within so many times its radius, across the seams too: shape(along, across, radius)."""
    out = np.full((N, N), start, np.float32)
    for x, y, r in things:
        k = int(reach * r * PIXEL) + 2
        i, j = int(x * PIXEL), int(y * PIXEL)
        us, vs = np.arange(i - k, i + k + 1), np.arange(j - k, j + k + 1)
        d = shape(((us + 0.5) / PIXEL - x)[None, :], ((vs + 0.5) / PIXEL - y)[:, None], r).astype(np.float32)
        at = np.ix_(vs % N, us % N)
        out[at] = over(out[at], d)
    return out


LISTS = {}


def listed(name, things):
    """Where a picture's things stand, for the C++: centimetres along the wind and across, radius in centimetres, and which come
    first where few grow (0 to 255)."""
    LISTS[name] = [(round(x * 100), round(y * 100), round(r * 100), round(first * 255)) for x, y, r, first in things]


def ragged(m, h, much, size):
    """A shape's outline broken up, as leaves and stones break it."""
    return moved(h, much * m.noise(size, 0.8), much * m.noise(size, 0.8))


def sand(m):
    """Sand on a gravel plain: thin sheets drawn out along the wind, low swells across it with ripples on them, and thorn
    bushes, each on the hummock it has caught and with its tail of sand behind it."""
    rills = np.abs(m.noise(11.0, 1.3))  # (where water ran once: the bushes keep to it)
    where = np.clip(0.25 + 0.9 * np.exp(-(rills / 0.16) ** 2) + 0.18 * m.noise(9.0), 0.04, 1.0)
    bushes = spots(m, 210, 0.18, 0.8, where)
    mound = stamped(bushes, 4.0, lambda u, v, r: 0.42 * r * np.exp(-(u ** 2 + v ** 2) / (1.5 * r) ** 2))
    behind = m.blurred(tail(ragged(m, mound, 0.25, 1.2), 0.045), 0.07)
    swells = 0.05 * m.band(8.0, 0.4, 0.7)
    lies = 0.9 * m.noise(2.5, 1.1, 4.0) + 0.55 * m.noise(0.5, 0.9, 3.0) + 7.0 * behind + 5.0 * swells
    sheet = np.clip(0.5 + 0.4 * lies, 0.0, 1.0)
    ripples = 0.0035 * m.band(0.32, 0.22, 0.4) * sheet
    stones = 0.004 * m.noise(0.12, 0.2) * (1.0 - sheet)
    h = behind + swells + 0.02 * m.noise(1.5, 1.0, 2.0) + ripples + stones
    crown = ragged(m, stamped(bushes, 2.0, lambda u, v, r: 1.0 - np.hypot(u, v) / r, start=-1.0), 0.12, 0.25)
    foot = ragged(m, stamped(bushes, 3.0, lambda u, v, r: 1.0 - np.hypot(u, v) / (1.5 * r), start=-1.0), 0.12, 0.4)
    own = 0.53 + 0.055 * m.noise(0.07, 0.15) + 0.03 * m.noise(0.6, 0.8, 2.0)
    own = np.maximum(own - 0.08 * np.clip(foot * 3.0, 0.0, 1.0), 0.36)
    leaves = np.clip(crown * 5.0 + 0.35 * m.noise(0.08, 0.2) + 0.2, 0.0, 1.0) * (crown > -0.1)
    first = {b[:2]: k / len(bushes) for k, b in enumerate(sorted(bushes, key=lambda b: (b[0] * 7.31 + b[1] * 3.77) % 1.0))}
    order = stamped(bushes, 2.0, lambda u, v, r: np.zeros((v + u).shape), over=lambda a, b: b, start=0.5)
    for x, y, r in bushes:
        k = int(1.4 * r * PIXEL) + 2
        at = np.ix_(np.arange(int(y * PIXEL) - k, int(y * PIXEL) + k + 1) % N, np.arange(int(x * PIXEL) - k, int(x * PIXEL) + k + 1) % N)
        order[at] = first[(x, y)]
    own = own * (1.0 - leaves) + leaves * (0.04 + 0.2 * order)
    listed("SandBushes", [(x, y, r, first[(x, y)]) for x, y, r in bushes])
    return (*slopes(h), evened(lies + 0.12 * m.noise(0.15, 0.3)), np.clip(own, 0.0, 1.0))


def scrub(m):
    """Low bushes on open ground, from knee-high cushions to thickets a few metres across, standing in companies with bare
    places between; each comes up at its own share of the land and spreads from its middle as that grows, until they close.
    On the ground between them, stones."""
    where = np.clip(0.45 + 0.35 * m.noise(9.0, 1.2), 0.06, 1.0)
    bushes = spots(m, 2600, 0.25, 1.25, where)
    comes = {b[:2]: m.rng.random() for b in bushes}
    grows, dome = np.full((N, N), -1.0, np.float32), np.zeros((N, N), np.float32)
    for x, y, r in bushes:
        k = int(1.5 * r * PIXEL) + 2
        i, j = int(x * PIXEL), int(y * PIXEL)
        us, vs = np.arange(i - k, i + k + 1), np.arange(j - k, j + k + 1)
        d = np.hypot(((us + 0.5) / PIXEL - x)[None, :], ((vs + 0.5) / PIXEL - y)[:, None]).astype(np.float32) / r
        at = np.ix_(vs % N, us % N)
        grows[at] = np.maximum(grows[at], comes[(x, y)] + 0.6 - 1.2 * d)
        dome[at] = np.maximum(dome[at], (0.5 + 0.25 * r) * np.sqrt(np.clip(1.0 - d * d, 0.0, 1.0)))
    leaves = m.band(0.28, 0.35)
    grows = ragged(m, grows, 0.12, 0.35) + 0.12 * m.noise(0.2, 0.4) + 0.12 * m.noise(3.0, 1.0)
    crown = ragged(m, dome, 0.12, 0.35)
    h = 0.8 * crown + 0.035 * leaves * np.clip(crown * 4.0, 0.0, 1.0)
    stones = stamped(spots(m, 2600, 0.06, 0.34, np.clip(0.4 + 0.4 * m.noise(5.0), 0.03, 1.0)), 1.5, lambda u, v, r: 1.0 - np.hypot(u, v) / r, start=-1.0)
    stones = ragged(m, stones, 0.05, 0.2)
    own = 0.24 + 0.42 * np.clip(crown / 0.7, 0.0, 1.0) ** 0.7 + 0.06 * leaves + 0.05 * m.noise(0.09, 0.2) + 0.05 * m.noise(2.0, 0.8)
    own = np.clip(own, 0.05, 0.84)
    own = np.where(stones > 0.0, 0.9 + 0.1 * np.clip(stones * 2.0, 0.0, 1.0), own)
    return (*slopes(m.blurred(h, 0.05)), evened(-grows), own.astype(np.float32))


def tall(m):
    """Grass as high as a man, from above: clumps shoulder to shoulder, each a sheaf of blades that rise from its foot and
    droop outward, most of them the way the wind blows; dark between, where one looks down to the thatch."""
    where = np.clip(0.6 + 0.3 * m.noise(4.0, 1.0), 0.15, 1.0)
    clumps = np.array(spots(m, 7000, 0.3, 0.95, where), np.float32)
    sheaves, steps = 30, 26
    x, y, r = (np.repeat(clumps[:, k], sheaves) for k in range(3))
    of = np.repeat(np.arange(len(clumps)), sheaves)
    many = len(x)
    way = m.rng.normal(0.0, 1.0, many) * 0.55 + np.where(m.rng.random(many) < 0.45, m.rng.random(many) * 2.0 * np.pi, 0.0)
    long = r * m.rng.uniform(0.8, 1.7, many)
    high = (0.7 + 0.8 * r) * m.rng.uniform(0.7, 1.1, many)
    tone = 0.06 * m.rng.standard_normal(len(clumps))[of] + 0.07 * m.rng.standard_normal(many)
    foot = 0.35 * r * np.sqrt(m.rng.random(many))
    x, y = x + foot * np.cos(way), y + foot * np.sin(way)
    t = np.linspace(0.05, 1.0, steps)[None, :]
    bend = m.rng.normal(0.0, 0.25, many)[:, None] * t * t
    u = x[:, None] + long[:, None] * t * np.cos(way[:, None] + bend)
    v = y[:, None] + long[:, None] * t * np.sin(way[:, None] + bend)
    h = high[:, None] * (1.0 - (1.6 * t - 0.75) ** 2)
    own = 0.5 + tone[:, None] + 0.12 * (t - 0.4)
    points = [(u, v, h, own), (u, v + 1.0 / PIXEL, h - 0.03, own - 0.05)]
    u, v, h, own = (np.concatenate([p[k].ravel() for p in points]) for k in range(4))
    at = (np.floor(v * PIXEL).astype(np.int64) % N) * N + np.floor(u * PIXEL).astype(np.int64) % N
    order = np.argsort(h, kind="stable")  # (the highest last, so it is what is seen)
    stands, light = np.zeros(N * N, np.float32), np.full(N * N, 0.42, np.float32)
    stands[at[order]], light[at[order]] = h[order], own[order]
    stands, light = stands.reshape(N, N), light.reshape(N, N)
    # (a blade low among others stands in their shade)
    deep = m.blurred(stands, 0.35)
    light = light - 0.16 * np.clip((deep - stands) / 0.5, 0.0, 1.0) + 0.05 * np.clip((stands - deep) / 0.4, 0.0, 1.0) + 0.02 * m.noise(3.0, 1.0, 2.0)
    broad = m.blurred(stands, 0.3)
    return (*slopes(0.22 * m.blurred(stands, 0.05)), evened(normalised(broad) + 0.35 * normalised(m.blurred(stands, 0.06)) + 0.5 * m.noise(1.2, 0.8, 1.8) + 0.5 * m.noise(6.0, 1.0, 2.0)), np.clip(light, 0.36, 0.84).astype(np.float32))


MAKERS = {"T_LandDrift": (drift, 0), "T_LandSand": (sand, 1), "T_LandScrub": (scrub, 2), "T_LandTall": (tall, 3)}


def main():
    asked = sys.argv[1:] or list(MAKERS)
    for name in asked:
        make, seed = MAKERS[name]
        r, g, b, a = make(Maker(SEED + seed))
        save(os.path.join(HERE, name + ".png"), [coarse(r, 7), coarse(g, 7), coarse(b, 6), coarse(a, 5, 1)])
    for name, things in LISTS.items():
        rows = [", ".join("{ %d, %d, %d, %d }" % t for t in things[k:k + 6]) for k in range(0, len(things), 6)]
        with open(os.path.join(BATTLE, "Land" + name + ".inl"), "w", newline="\n") as f:
            f.write("// Written by Tools/land_look/make_cover_textures.py, with its picture: change it there.\n")
            f.write("// Centimetres along the wind and across it (0 to 6400), radius, and which come first where few grow (0 to 255).\n")
            f.write("static constexpr uint16_t " + name + "[][4] = {\n\t" + ",\n\t".join(rows) + ",\n};\n")


if __name__ == "__main__":
    main()
