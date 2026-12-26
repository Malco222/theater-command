"""
Paints the three pictures of how a field lies (release 2, the row "fieldrows"), which M_LandFields (Tools/build_content.py,
build_land_surface) lays over the fields' vertex colours. Everything here is made from numbers with a fixed seed: nothing
is fetched and nothing copied.

    python3 Tools/land_look/make_field_textures.py        (numpy and Pillow; about half a minute)

writes, beside this script:

T_LandLie.png      1024 px, about 40 m a repeat: T_LandPatch's own four numbers (make_ground_textures.py) painted again
                   with something to see in them from the general's height: tufts at three sizes, each a little dome dark
                   at its foot, ragged patches of dry seedheads and of clover, rank clumps, hoof-worn places. From 250 m
                   up a pixel is some 20 cm of ground, where T_LandPatch holds only soft shapes a metre wide and more.
                   R  value (0.5 as painted)   G  warmth: + dry and yellow, - lush and blue-green
                   B  wear: where the grass is trodden or grazed to the soil (0 none)
                   A  tussocks: the rank clumps the cattle leave (0 none)
T_LandRows.png     1024 px, 24 m across the rows (u) by 64 m along them (v): a brightness, 0.5 "as painted".
                   R  corn standing in its drill rows (18 cm), an open seam between two passes of the drill (2.7 m)
                   G  stubble or mown hay: the cutter's swaths (1.6 m), straw along their middles, the wheels' lines
                   B  ploughed land: the slices (28 cm) broken into clods, dark between them, an open furrow every 8 m
                   A  beet, potatoes, beans, maize: plants in rows (65 cm), here and there one missing
T_LandSward.png    1024 px, 32 m square: rank grass seen from above, blade by blade, a brightness, 0.5 "as painted".
                   R  the steppe in summer: feather grass laid over by the wind, bare ground between
                   G  a hay meadow: tall mixed grass, closer and finer
                   B  a grazed pasture: a short nap, and the darker clumps the cattle leave
                   A  how much of what is seen there is pale tops (0 none)

Every picture repeats without a seam. Alpha is never 0, because Unreal's PNG import fills the colour of fully clear pixels.
"""
import os
import numpy as np
from PIL import Image, ImageDraw
from make_ground_textures import coarse, save

HERE = os.path.dirname(os.path.abspath(__file__))
SEED = 19440


def centred(x, spread):
    """Numbers round a half, spread so (their standard deviation), kept within 0 and 1."""
    return np.clip(0.5 + (x - x.mean()) / x.std() * spread, 0.0, 1.0)


def normalised(x):
    return ((x - x.mean()) / x.std()).astype(np.float32)


# ------------------------------------------------------------------------------------------------ the lie of a field

LIE = 2048        # (painted at twice its size and made smaller at the end)
LIE_METRES = 40.0


def noise(rng, low, high, power=1.0):
    """Noise that repeats, its waves between LIE/high and LIE/low pixels long, their strength falling as 1/f**power."""
    fx, fy = np.fft.rfftfreq(LIE) * LIE, np.fft.fftfreq(LIE) * LIE
    f = np.hypot(fy[:, None], fx[None, :])
    strength = np.where((f >= low) & (f <= high), 1.0 / np.maximum(f, 1.0) ** power, 0.0)
    waves = np.fft.rfft2(rng.standard_normal((LIE, LIE)).astype(np.float32)) * strength
    return normalised(np.fft.irfft2(waves, s=(LIE, LIE)))


def cells(rng, k, wander_x, wander_y):
    """k by k seeds, one to a square, jittered: each pixel's nearest one, and its distance to that and to the next (in
    squares), every place first moved by the wander."""
    ys, xs = np.mgrid[0:LIE, 0:LIE].astype(np.float32)
    size = LIE / k
    seed = rng.uniform(0.05, 0.95, (k, k, 2)).astype(np.float32) * size
    y, x = ys + wander_y, xs + wander_x
    row, column = np.floor(y / size).astype(np.int32), np.floor(x / size).astype(np.int32)
    first = np.full((LIE, LIE), 1e9, np.float32)
    second, near = first.copy(), np.zeros((LIE, LIE), np.int32)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            ny, nx = row + dy, column + dx
            wy, wx = ny % k, nx % k
            d = np.hypot(y - (ny * size + seed[wy, wx, 0]), x - (nx * size + seed[wy, wx, 1]))
            closer = d < first
            second = np.where(closer, first, np.minimum(second, d))
            near = np.where(closer, wy * k + wx, near)
            first = np.where(closer, d, first)
    return near, first / size, second / size


def lie(rng):
    """T_LandLie's four numbers."""
    def wander(k, by):
        return noise(rng, k, 6 * k, 0.8) * by, noise(rng, k, 6 * k, 0.8) * by

    value, warmth = np.zeros((LIE, LIE), np.float32), np.zeros((LIE, LIE), np.float32)
    rank = noise(rng, 3, 40, 1.0)  # where it stands rank, and where it is grazed short
    # the sward's tufts at three sizes: each a little dome of its own tone, dark where it meets the next
    for metres, tone, rim, hue in ((0.16, 0.55, 0.5, 0.35), (0.34, 0.75, 0.8, 0.5), (0.8, 0.55, 0.55, 0.45)):
        k = int(round(LIE_METRES / metres))
        near, first, second = cells(rng, k, *wander(k, LIE / k * 0.28))
        its_tone, its_hue = (rng.normal(0, 1, k * k).astype(np.float32) for _ in range(2))
        dome = np.clip(1.0 - 2.0 * first / (first + second), 0.0, 1.0)
        value += tone * its_tone[near] * np.clip(dome * 2.2, 0, 1) + rim * (np.sqrt(dome) - 0.55)
        warmth += hue * its_hue[near]
    # the blades, strongest where it is rank
    blade = noise(rng, 220, 1000, 0.35)
    value += blade * (0.55 + 0.12 * rank)
    # patches with ragged edges: dry seedheads, pale; clover, low and dark
    ragged = noise(rng, 30, 400, 0.9)
    dry = 1.0 / (1.0 + np.exp(-(noise(rng, 4, 60, 1.15) + 0.22 * ragged - 0.75) * 7.0))
    low = 1.0 / (1.0 + np.exp(-(noise(rng, 5, 70, 1.1) + 0.22 * ragged - 0.95) * 7.0))
    value += 1.1 * dry - 1.0 * low + 0.28 * noise(rng, 2, 14, 0.8)
    warmth += 1.5 * dry - 0.9 * low + 0.35 * noise(rng, 2, 14, 0.8)
    # the rank clumps the cattle leave, gathered in some places
    k = 70
    near, first, _ = cells(rng, k, *wander(k, LIE / k * 0.22))
    gathered = np.clip(0.35 + 0.6 * noise(rng, 2, 12, 0.9), 0, 1.4)
    chance, reach = rng.random(k * k).astype(np.float32), 0.16 + 0.22 * rng.random(k * k).astype(np.float32)
    clump = np.clip((reach[near] * (0.75 + 0.15 * ragged.clip(-1.5, 1.5)) - first) / 0.05, 0, 1) * (chance[near] < gathered * 0.42)
    clump *= 0.65 + 0.35 * np.clip(1.0 - first / np.maximum(reach[near], 1e-3), 0, 1)
    # the bare places, small and ragged, where hooves have poached it
    wear = np.clip((noise(rng, 4, 40, 1.1) + 0.3 * ragged - 1.55) / 0.35, 0, 1) * (0.75 + 0.25 * np.clip(blade + 0.5, 0, 1))
    return centred(value, 0.19), centred(warmth + 0.8 * wear, 0.17), np.clip(wear, 0, 1), np.clip(clump * (1.0 - wear), 0, 1)


def halved(x):
    return (x[::2, ::2] + x[1::2, ::2] + x[::2, 1::2] + x[1::2, 1::2]) / 4.0


# ------------------------------------------------------------------------------------------------ the rows of a field

ROWS = 1024
ACROSS, ALONG = 24.0, 64.0  # metres (Battle/LandRowsChip.inl, Turned)


def rows(rng):
    """T_LandRows' corn, swaths and plants: across the rows is axis 1, along them axis 0."""
    def drift(across, along, power=1.0):
        """Noise that repeats, no wave of it shorter than so many metres across the rows and along them."""
        fx, fy = np.fft.rfftfreq(ROWS) * ROWS / ACROSS, np.fft.fftfreq(ROWS) * ROWS / ALONG
        r = np.hypot(fy[:, None] * along, fx[None, :] * across)
        strength = np.where((r <= 1.0) & (r > 0.0), np.maximum(r, 1e-3) ** -power, 0.0)
        return normalised(np.fft.irfft2(np.fft.rfft2(rng.standard_normal((ROWS, ROWS))) * strength, s=(ROWS, ROWS)))

    u, v = np.meshgrid((np.arange(ROWS) + 0.5) / ROWS * ACROSS, (np.arange(ROWS) + 0.5) / ROWS * ALONG)

    def cut(count, wander):
        """The width cut into so many rows that wander by so many metres: how far across its own each pixel is (0 to 1),
        and which one it is."""
        p = (u + wander) / ACROSS * count
        k = np.floor(p).astype(int)
        return p - k, k % count

    def each(count):
        """A number of its own for each row."""
        return rng.normal(0.0, 1.0, count)

    fine, ears = drift(0.03, 0.13, 0.2), drift(0.06, 0.2, 0.5)

    # standing corn
    wander = 0.05 * drift(4, 9)
    f, k = cut(132, wander)
    pass_f, pass_k = cut(9, wander)
    seam = np.exp(-(np.minimum(pass_f, 1 - pass_f) * ACROSS / 9 / 0.12) ** 2)
    # (from the air a ripe field is one even nap with its drill lines running unbroken from end to end: every line here goes
    # the whole length, and what is broken up is as broad as it is long. Short smears along the rows read as brushed straw,
    # the Mac's stills of 24 December; the passes' own tones are the chip's, LandRowsChip.inl's Pass, so they never repeat)
    ears_even = drift(0.07, 0.07, 0.35)
    corn = (0.55 * np.cos(2 * np.pi * (f - 0.5)) + 0.42 * each(132)[k] - 2.0 * seam * (0.85 + 0.15 * drift(0.8, 5, 0.6).clip(-1, 1.5))
            + 0.62 * ears_even + 0.3 * fine + 0.3 * drift(0.9, 0.9, 0.9))

    # stubble and mown hay
    wander = 0.10 * drift(4, 11)
    f, k = cut(15, wander)
    straw = np.exp(-((f - 0.5 + 0.05 * drift(0.6, 1.5, 0.7)) / 0.16) ** 2)
    wheels = np.exp(-((f - 0.06) / 0.035) ** 2) + 0.6 * np.exp(-((f - 0.90) / 0.03) ** 2)
    stalks, _ = cut(132, wander)
    swath = (1.9 * straw * (0.8 + 0.45 * drift(0.3, 0.9, 0.5)) - 1.2 * wheels + 0.5 * each(15)[k] + 0.3 * np.cos(2 * np.pi * stalks)
             + 0.75 * drift(0.035, 0.3, 0.25) * (0.6 + 0.7 * straw) + 0.45 * fine)

    # (what the ploughed land drew here until 26 December, thrown away: the plants below stay as they were)
    for _ in range(2):
        rng.standard_normal((ROWS, ROWS))
    each(86)
    for _ in range(3):
        rng.standard_normal((ROWS, ROWS))

    # plants in rows
    f, k = cut(37, 0.04 * drift(4, 9))
    step = 0.32
    count = int(ALONG / step)
    place = (v + rng.uniform(0, step, 37)[k]) / step
    which = np.floor(place).astype(int) % count
    tone, grows = rng.normal(0, 1, (37, count))[k, which], rng.random((37, count))[k, which] > 0.06
    leaf = np.exp(-((f - 0.5) / (0.17 + 0.03 * tone.clip(-1, 1))) ** 2) * (0.75 + 0.25 * np.cos(2 * np.pi * (place - np.floor(place) - 0.5))) * grows
    plant = 3.0 * leaf * (1.0 + 0.18 * tone) + 0.6 * drift(0.06, 0.1, 0.3) * (0.5 + leaf) + 0.35 * fine

    return centred(corn, 0.16), centred(swath, 0.17), centred(plant, 0.2)


def ploughed(rng):
    """T_LandRows' ploughed land. A plough lays slices over, and they break into clods: each slice a crest with a dark furrow
    behind it, clods as broad as they are long on the crests, great and small, their feet dark. It was the slices with noise
    drawn out along them, and from a tank's side the grain of a plank (the cloud's film of an Italian evening, 26 December).
    Painted finer than it is kept, for a point of the picture is 2 cm by 6."""
    wide, long = 2 * ROWS, 4 * ROWS
    u, v = (x.astype(np.float32) for x in np.meshgrid((np.arange(wide) + 0.5) / wide * ACROSS, (np.arange(long) + 0.5) / long * ALONG))

    def drift(across, along, power=1.0):
        """Noise that repeats, no wave of it shorter than so many metres across the rows and along them."""
        fx, fy = np.fft.rfftfreq(wide) * wide / ACROSS, np.fft.fftfreq(long) * long / ALONG
        r = np.hypot(fy[:, None] * along, fx[None, :] * across)
        strength = np.where((r <= 1.0) & (r > 0.0), np.maximum(r, 1e-3) ** -power, 0.0)
        return normalised(np.fft.irfft2(np.fft.rfft2(rng.standard_normal((long, wide))) * strength, s=(long, wide)))

    def clods(size, move_u, move_v):
        """One seed to each square of so many metres: how far each pixel is from the nearest and from the next (in squares),
        and which one it is."""
        nx, ny = int(round(ACROSS / size)), int(round(ALONG / size))
        seed_x, seed_y = (rng.uniform(0.1, 0.9, (ny, nx)).astype(np.float32) for _ in range(2))
        x, y = (u + move_u) / ACROSS * nx, (v + move_v) / ALONG * ny
        column, row = np.floor(x).astype(np.int32), np.floor(y).astype(np.int32)
        first = np.full(x.shape, 9.0, np.float32)
        second, which = first.copy(), np.zeros(x.shape, np.int32)
        for down in (-1, 0, 1):
            for over in (-1, 0, 1):
                a, b = (column + over) % nx, (row + down) % ny
                far = np.hypot(column + over + seed_x[b, a] - x, row + down + seed_y[b, a] - y)
                nearer = far < first
                second = np.where(nearer, first, np.minimum(second, far))
                which = np.where(nearer, b * nx + a, which)
                first = np.where(nearer, far, first)
        return first, second, which, nx * ny

    wander, count = 0.05 * drift(3, 8), 86
    p = (u + wander + 0.03 * drift(0.25, 0.5, 0.5)) / ACROSS * count
    k = np.floor(p).astype(int)
    crest = (0.5 + 0.5 * np.cos(2 * np.pi * (p - k - 0.42))) ** 0.8
    each = rng.normal(0.0, 1.0, count)[k % count]
    # the furrow left open between two lands of the plough
    q = (u + wander) / ACROSS * 3
    opened = np.exp(-(np.abs(q - np.floor(q + 0.5)) * ACROSS / 3 / 0.28) ** 2)
    lumps = np.zeros_like(u)
    for size, many, strong in ((0.24, 0.42, 1.0), (0.13, 0.75, 0.75)):
        first, second, which, n = clods(size, 0.03 * drift(0.1, 0.1, 0.6), 0.03 * drift(0.1, 0.1, 0.6))
        tone, chance = rng.normal(0, 1, n)[which], rng.random(n)[which]
        dome = np.clip((second - first) * 1.6, 0, 1) ** 0.6
        lies = np.clip((many * (0.55 + 0.7 * crest) - chance) / 0.08, 0, 1)
        lumps += strong * lies * (dome * (1.15 + 0.35 * tone) - 0.45)
    # (hardly anything broader than a land: from the general's height it lay over the field as smears)
    plough = (1.15 * (crest - 0.5) * (1 + 0.25 * each) + 0.95 * lumps + 0.3 * drift(0.04, 0.04, 0.2)
              - 0.85 * opened * (0.85 + 0.15 * drift(0.8, 5, 0.6).clip(-1, 1.5)) + 0.16 * drift(1.0, 3, 0.9))
    return centred(plough.reshape(ROWS, 4, ROWS, 2).mean((1, 3)), 0.16)


# ------------------------------------------------------------------------------------------------ rank grass from above

SWARD = 2048      # (painted at twice its size and made smaller at the end)
SWARD_METRES = 32.0


def sward(rng):
    """T_LandSward's four numbers. Each clump is drawn as it grows: the dark of its foot, then its blades from the root to
    the tip, the older ones under the younger, the tips paler and laid over by the wind (toward +u)."""
    pixel = SWARD / SWARD_METRES

    def drift(size, power=1.0, stretch=1.0):
        """Noise that repeats, no wave of it shorter than so many metres (stretch times that along the wind)."""
        fx, fy = np.fft.rfftfreq(SWARD) * pixel, np.fft.fftfreq(SWARD) * pixel
        r = np.hypot(fy[:, None], fx[None, :] * stretch) * size
        strength = np.where((r <= 1.0) & (r > 0.0), np.maximum(r, 1e-3) ** -power, 0.0)
        return normalised(np.fft.irfft2(np.fft.rfft2(rng.standard_normal((SWARD, SWARD))) * strength, s=(SWARD, SWARD)))

    def clumps(per_metre, gather, low, high):
        """Where clumps stand (pixels) and how wide they are (metres): thicker on the ground in some places than in others."""
        many = int(per_metre * SWARD_METRES ** 2)
        thick = drift(2.2, 1.2)
        at = rng.uniform(0, SWARD, (many * 6, 2))
        odds = 1.0 / (1.0 + np.exp(-gather * (thick[at[:, 1].astype(int), at[:, 0].astype(int)] - 0.3)))
        at = at[rng.random(len(at)) < odds][:many]
        return at, low + (high - low) * rng.random(len(at)) ** 2.2

    def grow(ground, pale, at, wide, blades, wind, foot, root, tip, awns):
        """The clumps drawn on the ground (a brightness) and on the picture of the pale tops."""
        shade, light, tops = Image.new("L", (SWARD, SWARD), 0), Image.fromarray(np.uint8(np.clip(ground, 0, 1) * 255)), Image.fromarray(np.uint8(np.clip(pale, 0, 1) * 255))
        dark = ImageDraw.Draw(shade)

        def wraps(x, y, reach):
            for dx in ((0, SWARD) if x < reach else (0, -SWARD) if x > SWARD - reach else (0,)):
                for dy in ((0, SWARD) if y < reach else (0, -SWARD) if y > SWARD - reach else (0,)):
                    yield dx, dy

        for (x, y), w in zip(at, wide):
            r = w * pixel
            for dx, dy in wraps(x, y, 3 * r):
                dark.ellipse((x + dx - 0.95 * r, y + dy - 0.8 * r, x + dx + 1.15 * r, y + dy + 0.9 * r), fill=int(255 * foot))
        soft = np.asarray(shade, np.float32) / 255.0
        for _ in range(3):
            for axis in (0, 1):
                soft = sum(np.roll(soft, k, axis) for k in range(-4, 5)) / 9.0
        light = Image.fromarray(np.uint8(np.asarray(light) * (1.0 - soft)))
        on, over = ImageDraw.Draw(light), ImageDraw.Draw(tops)
        for (x, y), w in zip(at, wide):
            r, own = w * pixel, rng.normal(0.0, 0.05)
            count = max(8, int(blades * w * w / 0.12))
            turn, out = rng.uniform(0, 2 * np.pi, count), np.sqrt(rng.random(count))
            rx, ry = x + 0.55 * r * out * np.cos(turn), y + 0.55 * r * out * np.sin(turn)
            long = r * rng.uniform(0.5, 1.15, count)
            tx = rx + long * (0.55 * np.cos(turn) * out + wind * rng.uniform(0.6, 1.2, count))
            ty = ry + long * (0.55 * np.sin(turn) * out + 0.30 * rng.normal(0, 1, count))
            lit = np.linspace(-0.09, 0.07, count) + rng.normal(0.0, 0.05, count) + own
            for k in range(count):
                mx, my = 0.5 * (rx[k] + tx[k]), 0.5 * (ry[k] + ty[k]) + 0.12 * (ry[k] - ty[k])
                a, b, c = root + lit[k], 0.5 * (root + tip) + lit[k], tip + 1.6 * lit[k]
                for dx, dy in wraps(x, y, 3 * r):
                    for x0, y0, x1, y1, v, thick in ((rx[k], ry[k], mx, my, 0.5 * (a + b), 2), (mx, my, tx[k], ty[k], 0.5 * (b + c), 1)):
                        on.line((x0 + dx, y0 + dy, x1 + dx, y1 + dy), fill=int(255 * min(1.0, max(0.0, v))), width=thick)
                    over.line((mx + dx, my + dy, tx[k] + dx, ty[k] + dy), fill=int(255 * awns), width=2)
        return np.asarray(light, np.float32) / 255.0, np.asarray(tops, np.float32) / 255.0

    fine, nap = drift(0.035, 0.2, 2.0), drift(0.10, 0.6, 1.6)
    nothing = np.zeros((SWARD, SWARD), np.float32)

    # the steppe: litter and short grass, then the feather grass
    steppe, pale = grow(0.40 + 0.035 * fine + 0.03 * nap + 0.02 * drift(0.8), nothing, *clumps(2.6, 1.2, 0.15, 0.55), 44, 0.6, 0.24, 0.36, 0.64, 0.9)
    # a hay meadow: two growths, one over the other
    meadow, _ = grow(0.38 + 0.04 * fine + 0.03 * nap, nothing, *clumps(3.6, 0.9, 0.15, 0.42), 30, 0.35, 0.30, 0.32, 0.54, 0.0)
    meadow, some = grow(meadow, nothing, *clumps(1.5, 1.4, 0.2, 0.5), 34, 0.6, 0.25, 0.36, 0.66, 0.7)
    # a pasture: the short nap, the clumps dark in it
    pasture, _ = grow(0.50 + 0.045 * fine + 0.045 * nap + 0.03 * drift(0.9), nothing, *clumps(0.75, 2.2, 0.16, 0.55), 52, 0.25, 0.36, 0.24, 0.47, 0.0)
    return [halved(x) for x in (centred(steppe, 0.155), centred(meadow, 0.13), centred(pasture, 0.105), np.clip(np.maximum(pale, 0.7 * some), 0.02, 1.0))]


def main():
    value, warmth, wear, clump = (halved(x) for x in lie(np.random.default_rng(SEED)))
    save(os.path.join(HERE, "T_LandLie.png"), [coarse(value, 6), coarse(warmth, 5), coarse(wear, 5), coarse(clump, 5, 1)])
    corn, swath, plant = rows(np.random.default_rng(SEED + 4))
    plough = ploughed(np.random.default_rng(SEED + 40))
    save(os.path.join(HERE, "T_LandRows.png"), [coarse(corn, 6), coarse(swath, 6), coarse(plough, 6), coarse(plant, 6, 1)])
    save(os.path.join(HERE, "T_LandSward.png"), [coarse(x, 6, 1 if k == 3 else 0) for k, x in enumerate(sward(np.random.default_rng(SEED + 9)))])


if __name__ == "__main__":
    main()
