#!/usr/bin/env python3
"""The battles' lens on a picture the Mac took, and another lens in its place.

The game's camera turns light into colour in two steps: the grade (BattleLook::Grade: colour kept, contrast, gain) and the
engine's film curve. Both are written out here as the engine does them, so a picture can be taken back to the light it was
made of and developed again with other numbers: what a new grade would do to a scene, before any Mac builds it. What it cannot
do: bring back what the old lens burnt out to 255, or change the light itself, the bloom or the words over the picture.

  film_lens.py picture.jpg out.jpg --new "stops=-0.8 contrast=1.2 ..." [--old "..."] [--keep x0,y0,x1,y1 ...]
  film_lens.py --check
"""
import argparse
import pathlib
import re
import sys

import numpy as np

SRGB_XYZ = np.array([[0.4123907993, 0.3575843394, 0.1804807884], [0.2126390059, 0.7151686788, 0.0721923154], [0.0193308187, 0.1191947798, 0.9505321522]])
D65_D60 = np.array([[1.01303, 0.00610531, -0.014971], [0.00769823, 0.998165, -0.00503203], [-0.00284131, 0.00468516, 0.924507]])
XYZ_AP1 = np.array([[1.6410233797, -0.3248032942, -0.2364246952], [-0.6636628587, 1.6153315917, 0.0167563477], [0.0117218943, -0.0082844420, 0.9883948585]])
AP1_XYZ = np.linalg.inv(XYZ_AP1)
AP1_AP0 = np.array([[0.6954522414, 0.1406786965, 0.1638690622], [0.0447945634, 0.8596711185, 0.0955343182], [-0.0055258826, 0.0040252103, 1.0015006723]])
AP0_AP1 = np.linalg.inv(AP1_AP0)
SRGB_AP1 = XYZ_AP1 @ D65_D60 @ SRGB_XYZ
AP1_SRGB = np.linalg.inv(SRGB_AP1)
AP1_Y = np.array([0.2722287168, 0.6740817658, 0.0536895174])
WIDE_XYZ = np.array([[0.5441691, 0.2395926, 0.1666943], [0.2394656, 0.7021530, 0.0583814], [-0.0023439, 0.0361834, 1.0552183]])
WIDE_AP1 = XYZ_AP1 @ WIDE_XYZ
BLUE = np.array([[0.9404372683, -0.0183068787, 0.0778696104], [0.0083786969, 0.8286599939, 0.1629613092], [0.0005471261, -0.0008833746, 1.0003362486]])
BLUE_AP1 = AP0_AP1 @ BLUE @ AP1_AP0
BLUE_BACK = np.linalg.inv(BLUE_AP1)

# (BattleLook::Grade's own numbers; "shoulder" and "toe" the engine's)
BATTLE = dict(stops=0.0, contrast=1.42, darks=0.55, middles=0.72, brights=1.0, red=1.08, green=1.0, blue=0.87, slope=0.88, toe=0.55, shoulder=0.26, black=0.0, white=0.04,
              darkcontrast=1.0, darkgain=1.0, brightcontrast=1.0, brightgain=1.0, darkmax=0.09, brightmin=0.5, brightmax=1.0)


def mul(m, c):
    return c @ m.T


def luma(c):
    return (c @ AP1_Y)[..., None]


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def grade(c, g):
    y = luma(c)

    def one(keep, contrast=1.0, gain=1.0):
        w = np.maximum(0, y + (c - y) * keep)
        return (w / 0.18) ** (g["contrast"] * contrast) * 0.18 * np.array([g["red"], g["green"], g["blue"]]) * gain

    low, high = 1 - smooth(0, g["darkmax"], y), smooth(g["brightmin"], g["brightmax"], y)
    return one(g["darks"], g["darkcontrast"], g["darkgain"]) * low + one(g["brights"], g["brightcontrast"], g["brightgain"]) * high + one(g["middles"]) * (1 - low - high)


def film(c, g):
    a = mul(AP1_AP0, c)
    mx, mn = a.max(-1), a.min(-1)
    sat = (np.maximum(mx, 1e-10) - np.maximum(mn, 1e-10)) / np.maximum(mx, 1e-2)
    r, gr, b = a[..., 0], a[..., 1], a[..., 2]
    chroma = np.sqrt(np.maximum(0, b * (b - gr) + gr * (gr - r) + r * (r - b)))
    yc = (b + gr + r + 1.75 * chroma) / 3
    t = np.maximum(1 - np.abs((sat - 0.4) / 0.2 / 2), 0)
    s = (1 + np.sign((sat - 0.4) / 0.2) * (1 - t * t)) / 2
    gain = 0.05 * s
    glow = np.where(yc <= 2 / 3 * 0.08, gain, np.where(yc >= 0.16, 0, gain * (0.08 / np.maximum(yc, 1e-9) - 0.5)))
    a = a * (1 + glow)[..., None]
    hue = np.degrees(np.arctan2(np.sqrt(3) * (a[..., 1] - a[..., 2]), 2 * a[..., 0] - a[..., 1] - a[..., 2]))
    w = smooth(0, 1, 1 - np.abs(2 * hue / 135)) ** 2
    a = a.copy()
    a[..., 0] += w * sat * (0.03 - a[..., 0]) * (1 - 0.82)
    c = np.maximum(0, mul(AP0_AP1, a))
    c = luma(c) + (c - luma(c)) * 0.96
    toe, sh, sl = 1 + g["black"] - g["toe"], 1 + g["white"] - g["shoulder"], g["slope"]
    if g["toe"] > 0.8:
        tm = (1 - g["toe"] - 0.18) / sl + np.log10(0.18)
    else:
        bt = (0.18 + g["black"]) / toe - 1
        tm = np.log10(0.18) - 0.5 * np.log((1 + bt) / (1 - bt)) * (toe / sl)
    straight = (1 - g["toe"]) / sl - tm
    sm = g["shoulder"] / sl - straight
    x = np.log10(np.maximum(c, 1e-10))
    line = sl * (x + straight)
    lo = -g["black"] + 2 * toe / (1 + np.exp(np.clip(-2 * sl / toe * (x - tm), -60, 60)))
    hi = 1 + g["white"] - 2 * sh / (1 + np.exp(np.clip(2 * sl / sh * (x - sm), -60, 60)))
    lo, hi = np.where(x < tm, lo, line), np.where(x > sm, hi, line)
    t = np.clip((x - tm) / (sm - tm), 0, 1)
    t = 1 - t if sm < tm else t
    c = lo + (hi - lo) * (3 - 2 * t) * t * t
    return np.maximum(0, luma(c) + (c - luma(c)) * 0.93)


def develop(light, g):
    """Light (linear, sRGB's colours, at no stops) to the picture's 0..1."""
    c = mul(SRGB_AP1, np.maximum(light, 0) * 2.0 ** g["stops"])
    y = luma(c)
    far = (((c / np.maximum(y, 1e-10)) - 1) ** 2).sum(-1, keepdims=True)
    c = c + (mul(WIDE_AP1 @ AP1_SRGB, c) - c) * (1 - np.exp2(-4 * far)) * (1 - np.exp2(-4 * y * y))
    c = np.maximum(0, grade(c, g))
    c = c + (mul(BLUE_AP1, c) - c) * 0.6
    c = film(np.maximum(0, c), g)
    c = c + (mul(BLUE_BACK, c) - c) * 0.6
    c = np.clip(mul(AP1_SRGB, c), 0, 1)
    return np.where(c < 0.0031308, 12.92 * c, 1.055 * np.maximum(c, 1e-9) ** (1 / 2.4) - 0.055)


def light_of(picture, g):
    """The light a picture was made of: develop() turned round, by Newton's steps on the light's logarithm."""
    want = np.clip(picture, 0.004, 0.992)
    x = np.log(np.maximum(((want + 0.055) / 1.055) ** 2.4, 1e-4))
    best, off = x.copy(), np.full(want.shape[:-1], 1e9)
    for _ in range(40):
        at = develop(np.exp(x), g)
        miss = np.abs(at - want).max(-1)
        better = miss < off
        best[better], off[better] = x[better], miss[better]
        if off.max() < 5e-4:
            break
        step = np.stack([(develop(np.exp(x + np.eye(3)[k] * 0.01), g) - at) / 0.01 for k in range(3)], -1)
        step = step + np.eye(3) * 2e-3
        x = np.clip(x + np.clip(np.linalg.solve(step, (want - at)[..., None])[..., 0], -0.7, 0.7), -11, 3.5)
    return np.exp(best), off


def table(old, new, size=33):
    """The picture's colours under the old lens to those under the new one, for PIL."""
    from PIL import ImageFilter

    ax = np.linspace(0, 1, size)
    b, g, r = np.meshgrid(ax, ax, ax, indexing="ij")
    light, _ = light_of(np.stack([r, g, b], -1).reshape(-1, 3), old)
    return ImageFilter.Color3DLUT(size, develop(light, new).astype(np.float32).ravel(), target_mode="RGB")


def words(text, base):
    out = dict(base)
    for w in (text or "").replace(",", " ").split():
        k, v = w.split("=")
        if k not in out:
            sys.exit(f"no such number: {k}")
        out[k] = float(v)
    return out


def check():
    bad = 0

    def ok(yes, what):
        nonlocal bad
        bad += not yes
        print(("  ok   " if yes else "  FAIL ") + what)

    plain = dict(BATTLE, contrast=1.0, darks=1.0, middles=1.0, brights=1.0, red=1.0, blue=1.0)
    grey = develop(np.full((1, 3), 0.18), plain)[0]
    ok(np.ptp(grey) < 0.004 and abs(((grey[1] + 0.055) / 1.055) ** 2.4 - 0.18) < 0.02, f"the engine's own curve keeps mid grey ({grey.round(3)})")
    ramp = develop(np.exp(np.linspace(-8, 3, 60))[:, None] * np.ones(3), BATTLE)
    ok((np.diff(ramp, axis=0) >= -1e-9).all(), "more light is never darker")
    rng = np.random.default_rng(1)
    shown = rng.uniform(0.05, 0.93, (4000, 3))
    shown = shown.mean(-1, keepdims=True) + (shown - shown.mean(-1, keepdims=True)) * 0.35
    light, off = light_of(shown, BATTLE)
    ok(np.percentile(off, 99) < 0.004, f"a picture taken back to its light and developed again is the same picture (99 in 100 within {np.percentile(off, 99) * 255:.2f} of 255)")
    # ---- The air battle's film lens (Battle/AirFilmLook.h; AIR-SCENE.md item 144), as its header says of itself ----
    source = pathlib.Path(__file__).resolve().parents[2] / "Source/TheaterCommand"
    header = (source / "Battle/AirFilmLook.h").read_text()
    was = np.array([15, 24, 33, 60, 100, 150, 206, 221, 235, 245.0])
    for name, base in (("Land", dict(BATTLE, red=1.0, blue=1.0)), ("Sea", BATTLE)):
        lens = air_film(header, name)
        greys = light_of(was[:, None] / 255 * np.ones(3), base)[0]
        now = develop(greys, lens) @ [0.2126, 0.7152, 0.0722] * 255
        print(f"       {name}: " + ", ".join(f"{a:.0f} to {b:.0f}" for a, b in zip(was, now)))
        step = np.diff(develop(np.exp(np.linspace(-8, 3, 300))[:, None] * np.ones(3), lens)[:, 1])
        ok((step >= -1e-9).all(), f"{name}: more light is never darker")
        ok(now[1] >= 0.7 * was[1] and now[2] >= 0.7 * was[2], f"{name}: the darks stay readable")
        ok((now < was).all() and now[9] >= 200, f"{name}: all of it darker, and a cloud's lit top still the brightest thing")
        ok(now[9] - now[7] > (was[9] - was[7]) * 1.2, f"{name}: more between a pale sky and a lit cloud than before")
        if name == "Land":
            ok(130 <= now[6] and now[7] <= 170, "Land: a pale sky a middle grey")
        paint = light_of(np.array([[200, 40, 40], [70, 80, 50], [60, 90, 150.0]]) / 255, base)[0]
        red, olive, blue = develop(paint, lens) * 255
        ok(red[0] > 2 * red[1] and olive[1] > olive[2] + 4 and blue[2] > blue[0] + 20, f"{name}: a red disc is red, olive olive, the high sky blue")
    camera, scene = (source / "Battle/AirBattleCamera.cpp").read_text(), (source / "Battle/AirBattle.cpp").read_text()
    ok("return bNight ? nullptr : bOverLand ? &Land : &Sea;" in header and "AirFilmLook::Of(State->Board.bNight, bOverLand)" in camera, "by night the battles' own lens")
    ok(scene.count("FilmLook(Eye->GetCameraComponent()->PostProcessSettings);") == 1 and scene.index("BattleLook::Grade(Eye->") < scene.index("eased to red") < scene.index("FilmLook(Eye->"), "laid over the grade, after its warmth")
    ok(re.search(r'Into\[\] = \{ &L\.Stops, &L\.Contrast, &L\.DarkGain, &L\.DarkMost, &L\.Darks, &L\.Middles, &L\.Brights, &L\.Red, &L\.Blue \}', camera) is not None, "the numbers of -TheaterAirFilm in the header's order")
    rows = [(source / f).read_text() for f in ("Battle/LandLive.cpp", "Release2Ship.cpp")]
    ok(all(r.count('{ TEXT("flyFilmLook"), ') == 1 for r in rows) and camera.count('FLandLive::RuleNow(TEXT("flyFilmLook"))') == 1, "the row flyFilmLook, read once")
    print(f"{bad} failed")
    return bad


def air_film(header, name):
    """One of the air battle's own lenses, read from its header."""
    v = [float(n) for n in re.search(r"Lens " + name + r" = \{([^}]*)\}", header)[1].split(",")]
    keys = ("stops", "contrast", "darkgain", "darkmax", "darks", "middles", "brights", "red", "blue")
    return dict(BATTLE, **dict(zip(keys, v, strict=True)))


def main():
    p = argparse.ArgumentParser()
    p.add_argument("picture", nargs="?")
    p.add_argument("out", nargs="?")
    p.add_argument("--old", default="")
    p.add_argument("--new", default="")
    p.add_argument("--keep", nargs="*", default=[], help="boxes of the menus, left as they are: x0,y0,x1,y1")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    if a.check:
        sys.exit(1 if check() else 0)
    from PIL import Image

    was = Image.open(a.picture).convert("RGB")
    now = was.filter(table(words(a.old, BATTLE), words(a.new, BATTLE)))
    for box in a.keep:
        box = tuple(int(v) for v in box.split(","))
        now.paste(was.crop(box), box[:2])
    now.save(a.out, quality=92)


if __name__ == "__main__":
    main()
