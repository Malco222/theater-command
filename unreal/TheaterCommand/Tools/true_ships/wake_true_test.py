#!/usr/bin/env python3
"""The torn foam of the campaign map's true ships (release 2, tc.Map.TrueShips), its cloud test. No engine: python3 with numpy
and Pillow.

M_WakeTrue is a material graph, written in Tools/build_content.py (build_wake_true) as calls that make nodes in Unreal's editor
on the Mac. As Tools/true_sea does for the sea, this runs the REAL build_wake_true against the stand-in for the editor and works
the graph out as numbers over a strip of wake, with the picture the Mac imports:

  1. It is the foam the pictures for Brian were drawn with, written out here a second time.
  2. It takes every number of M_Wake's that the game sets on a wake, and has none the game would have to know of.
  3. Carried astern by twelve beams it is the same foam, so the game may count what she has run within twelve.
  4. The less whole a point says the foam is, the less of it lies there; by the stern nearly all, at the tail a scrap.
  5. Seen from high up, where the picture is one grey, there is about as much of it as from close by.
  6. None where the mesh says none, nor beyond the west edge of the map.

Usage: Tools/true_ships/run.sh"""
import os
import re
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "true_sea"))
import true_sea_test as sea  # noqa: E402  (the graph worked out as numbers)

editor, check = sea.editor, sea.check


class Strip(sea.Square):
    """A strip of wake as the eye has it: where each dot of the screen reads the foam, and what the mesh says there."""

    def __init__(self, u, v, red=1.0, whole=0.5, band=0.0, much=1.0, t=0.0, numbers=None, east=0.0, coarse=1):
        super().__init__(u, np.full_like(u, east), np.zeros_like(u), t=t, numbers=numbers)
        self.uv = [u, v]
        self.colour = {k: np.broadcast_to(np.asarray(c, float), u.shape) for k, c in zip("RGBA", (red, whole, band, much))}
        dots = sea.SHEETS["MapFoam"].dots
        n = dots.shape[0] // coarse
        self.sheet = sea.Picture.__new__(sea.Picture)
        self.sheet.dots = dots.reshape(n, coarse, n, coarse, 4).mean((1, 3))  # (one of the picture's small copies)

    def wire(self, wire):
        node, output = wire
        if node.kind == "VertexColor":
            return [self.colour[output]]
        return super().wire(wire)

    def work(self, node):
        if node.index not in self.memo:
            if node.kind == "TextureCoordinate":
                self.memo[node.index] = self.uv
            elif node.kind == "TextureSampleParameter2D":
                a = self.sheet(*np.broadcast_arrays(*self.wire(node.inputs["UVs"])))
                self.memo[node.index] = [a[..., i] for i in range(4)]
        return super().work(node)


def judged(u, v, red, whole, band, much, t):
    """The foam as the pictures have it, close by."""
    foam = sea.SHEETS["MapFoam"]
    u = u - 0.06 * t
    fine, broad, patches = foam(u / 4, v / 4 + 0.5)[..., 0], foam(u / 12 + 0.31, v / 3 + 0.13)[..., 0], foam(u / 12, v / 6)[..., 2]
    height = (broad + (fine - broad) * (0.35 + 0.4 * np.minimum(1.0, whole * 1.1)) - 0.5) * 1.3 + 0.5
    edge = 1.0 - (whole * 1.12 + (patches - 0.5) * 0.42 * (1.0 - 0.55 * whole))
    s = np.clip((height - edge + 0.10) / 0.32, 0.0, 1.0)
    if band:
        return np.array([0.13, 0.30, 0.31]) * (0.75 + 0.5 * patches)[..., None], much * np.clip(0.35 + 1.1 * patches, 0.0, 1.0)
    return np.array([0.54, 0.60, 0.62]) * (1.12 * (0.60 + 0.5 * height) * red)[..., None], much * s * s * (3.0 - 2.0 * s)


def main():
    names = editor.functions_of(sea.CONTENT)
    names["sea_film_sheet"] = lambda name, *_: editor.Texture(name, editor.Token("TextureCompressionSettings.TC_BC7"), False)
    made = {}
    editor.ENGINE_TEXTURES["/Engine/MapTemplates/TilingNoise05"] = editor.Texture("TilingNoise05", editor.Token("TextureCompressionSettings.TC_DEFAULT"), True)
    for name in ("build_wake", "build_wake_true"):
        names[name]()
        made[name] = editor.Assets.made[-1]
    wake, old = made["build_wake_true"], made["build_wake"]

    def ink(strip):
        return strip.drawn(wake, "MP_EMISSIVE_COLOR"), strip.drawn(wake, "MP_OPACITY")[..., 0]

    # 1. The same foam. (Dots a hundredth of a beam apart: from close by.)
    u, v = np.meshgrid(np.arange(1200) * 0.01, np.arange(-128, 128) * 0.01)
    for band in (0.0, 1.0):
        for whole, red, much, t in ((1.0, 1.0, 1.0, 0.0), (0.55, 0.9, 0.8, 7.0), (0.3, 0.75, 0.5, 100.0)):
            (a, b), (c, d) = ink(Strip(u, v, red, whole, band, much, t)), judged(u, v, red, whole, band, much, t)
            check(np.abs(a - c).max() < 1e-9 and np.abs(b - d).max() < 1e-9, "%s, %.2f whole, is the foam of the pictures" % ("the band under it" if band else "the foam", whole))

    # 2. The game drives it.
    actor = sea.text("CampaignMapActor.cpp")
    asked = set(re.findall(r'WakeInk->Set(?:Scalar|Vector)ParameterValue\(TEXT\("(\w+)"\)', actor))
    noise = {"Sharp", "Centre", "Contrast"}
    here, there = set(sea.named(wake)) - {"MapFoam"}, set(sea.named(old))
    check(asked - noise <= here, "every number the game sets on a wake is one of its own")
    check(here == there - noise, "and it has none that M_Wake has not: %s" % ", ".join(sorted(here)))
    check(sum(n.kind.startswith("TextureSample") for n in wake.nodes) == 3, "it reads its picture three times (M_Wake its noise twice)")

    # 3. Twelve beams on, the same.
    for whole in (0.9, 0.4):
        a, b = ink(Strip(u, v, whole=whole)), ink(Strip(u - 12.0, v, whole=whole))
        check(np.abs(a[1] - b[1]).max() < 1e-9 and np.abs(a[0] - b[0]).max() < 1e-9, "twelve beams astern it comes round")
    a, b = ink(Strip(u, v))[1], ink(Strip(u - 4.0, v))[1]
    check(np.abs(a - b).mean() > 0.05, "and not sooner")

    # 4. How much is left.
    share = [ink(Strip(u, v, whole=w))[1].mean() for w in np.linspace(0.0, 1.0, 11)]
    check(all(x <= y + 1e-9 for x, y in zip(share, share[1:])), "the wholer the more: " + " ".join("%.2f" % s for s in share))
    check(share[10] > 0.95 and 0.35 < share[5] < 0.75 and share[2] < 0.25, "nearly all by her stern, a scrap at the tail")

    # 5. From high up: a dot of the screen as wide as a third of a beam, or a whole one, the picture as small as it is then.
    for wide, coarse in ((0.04, 8), (0.15, 32), (0.33, 128), (1.0, 512)):
        x, y = np.meshgrid(np.arange(160) * wide, (np.arange(32) - 16) * wide)
        for whole in (0.85, 0.6, 0.45, 0.3):
            near, far = ink(Strip(u, v, whole=whole)), ink(Strip(x, y, whole=whole, coarse=coarse))
            check(abs(near[1].mean() - far[1].mean()) < 0.13, "%.2f whole, a dot %.2f of a beam: %.2f of it close by, %.2f from there" % (whole, wide, near[1].mean(), far[1].mean()))

    # 6. None where there is none.
    check(ink(Strip(u, v, much=0.0))[1].max() == 0.0, "none where the mesh says none")
    edge = {"WestEdge": -500.0, "EdgeSoft": 1.0 / 30.0}
    check(ink(Strip(u, v, numbers=edge, east=-501.0))[1].max() == 0.0 and ink(Strip(u, v, numbers=edge, east=-400.0))[1].max() > 0.9, "none west of the map, and all of it on the map")
    a, b = ink(Strip(u, v))
    check(np.isfinite(a).all() and a.min() >= 0.0 and a.max() < 0.85 and 0.0 <= b.min() and b.max() <= 1.0, "and it is never brighter than foam in daylight (%.2f)" % a.max())

    print("M_WakeTrue: %d nodes. M_Wake: %d." % (len(wake.nodes), len(old.nodes)))
    print("%d checks, %d faults" % (sea.CHECKS, sea.FAULTS))
    return 1 if sea.FAULTS else 0


if __name__ == "__main__":
    sys.exit(main())
