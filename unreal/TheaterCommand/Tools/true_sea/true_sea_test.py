#!/usr/bin/env python3
"""The campaign map's true sea (release 2, tc.Map.TrueSea), its cloud test. No engine: python3 with numpy and Pillow.

M_SeaTrue is a material graph, written in Tools/build_content.py (build_sea_true) as calls that make nodes in Unreal's
editor on the Mac. This test runs the REAL build_sea_true against the stand-in for the editor that Tools/sea_surf keeps,
which only writes down each node and each wire, and works the graph out as numbers over whole squares of sea, with the two
pictures the Mac imports:

  1. The game drives it: every number CampaignMapActor.cpp sets on it is there, and the day's colours the game mixes for the
     moonlight are the material's own.
  2. It reads no more pictures than M_Sea, and only its own two besides those M_Sea reads.
  3. The paper map is M_Sea's paper map, to the last decimals: flat, and not shining.
  4. The surf breaks where the wind blows in and is quiet in the lee, whichever way the eye is turned; none in a bay's still
     water to speak of, and none at a shore where the game puts it out.
  5. The open sea has some whitecaps and not many, and does not pulse as it moves.
  6. On the whole world's map the pattern meets itself where the world comes round.
  7. The pictures repeat without a seam.

Usage: Tools/true_sea/run.sh"""
import math
import os
import re
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, "..")
CONTENT = os.path.join(TOOLS, "build_content.py")
CAMPAIGN = os.path.join(TOOLS, "..", "Source", "TheaterCommand", "Campaign")
sys.path.insert(0, os.path.join(TOOLS, "sea_surf"))
sys.argv = sys.argv[:1]
import sea_surf_test as editor  # noqa: E402  (the stand-in for Unreal's editor)

F = np.float64
CHECKS = FAULTS = 0


def check(held, said):
    global CHECKS, FAULTS
    CHECKS += 1
    if not held:
        FAULTS += 1
    print(("  " if held else "FAULT ") + said)


class Picture:
    """A picture that repeats, read between its dots."""

    def __init__(self, name):
        self.dots = np.asarray(Image.open(os.path.join(HERE, name + ".png")).convert("RGBA"), F) / 255.0

    def __call__(self, u, v):
        n = self.dots.shape[0]
        x, y = u * n - 0.5, v * n - 0.5
        i, j = np.floor(x).astype(int), np.floor(y).astype(int)
        s, t = (x - i)[..., None], (y - j)[..., None]
        d = self.dots
        return (d[j % n, i % n] * (1 - s) + d[j % n, (i + 1) % n] * s) * (1 - t) + (d[(j + 1) % n, i % n] * (1 - s) + d[(j + 1) % n, (i + 1) % n] * s) * t


class Square:
    """A square of the sea as the eye has it: where each dot of the screen lies on the table, how far offshore, how open."""

    def __init__(self, x, y, offshore, exposed=0.8, t=20.0, eye=(-2600.0, 0.0, 3000.0), numbers=None, chart=(0.03, 0.09, 0.13)):
        self.x, self.y, self.t, self.eye, self.numbers, self.memo = x, y, t, eye, dict(numbers or {}), {}
        full = np.ones_like(x)
        self.pictures = {"Water": np.stack([full * c for c in chart] + [np.clip(offshore, 0.0, 1.0)], -1), "Shore": np.stack([full * exposed, full * 0, full * 0, full], -1)}

    def wire(self, wire):
        node, output = wire
        v = self.work(node)
        if node.kind in ("TextureSampleParameter2D", "VectorParameter"):
            return v[:3] if output in ("", "RGB") else v if output == "RGBA" else [v["RGBA".index(output)]]
        return v

    def work(self, node):
        if node.index in self.memo:
            return self.memo[node.index]
        p, kind = node.props, node.kind

        def fed(pin, const=None):
            if pin in node.inputs:
                return self.wire(node.inputs[pin])
            if const is None or const not in p:
                raise KeyError("%s has nothing on its pin %r" % (node.get_name(), pin))
            return [p[const]]

        def each(f, *values):
            wide = max(len(v) for v in values)
            values = [list(v) * wide if len(v) == 1 else v for v in values]
            if any(len(v) != wide for v in values):
                raise ValueError("%s: a sum of values of different widths" % node.get_name())
            return [f(*column) for column in zip(*values)]

        two = {"Multiply": np.multiply, "Add": np.add, "Subtract": np.subtract, "Divide": np.divide, "Max": np.maximum, "Min": np.minimum}
        one = {"Saturate": lambda a: np.clip(a, 0.0, 1.0), "OneMinus": lambda a: 1.0 - a, "Abs": np.abs, "Floor": np.floor, "Frac": lambda a: a - np.floor(a),
               "SquareRoot": lambda a: np.sqrt(np.maximum(a, 0.0))}
        if kind == "TextureCoordinate":
            out = [np.full_like(self.x, 0.5)] * 2
        elif kind == "TextureSampleParameter2D":
            name = str(p["parameter_name"])
            if name in SHEETS:
                u, v = fed("UVs")
                a = SHEETS[name](*np.broadcast_arrays(u, v))
            else:
                a = self.pictures.get(name, np.zeros(self.x.shape + (4,)))  # (the weather's: no weather)
            out = [a[..., i] for i in range(4)]
        elif kind == "VectorParameter":
            out = list(self.numbers.get(str(p["parameter_name"]), p["default_value"]))
        elif kind == "ScalarParameter":
            out = [self.numbers.get(str(p["parameter_name"]), p["default_value"])]
        elif kind == "Constant":
            out = [p["r"]]
        elif kind == "Constant2Vector":
            out = [p["r"], p["g"]]
        elif kind == "Constant3Vector":
            out = list(p["constant"][:3])
        elif kind == "WorldPosition":
            out = [self.x, self.y, np.zeros_like(self.x)]
        elif kind == "CameraVectorWS":
            way = np.stack([self.eye[0] - self.x, self.eye[1] - self.y, np.full_like(self.x, self.eye[2])])
            out = list(way / np.sqrt((way ** 2).sum(0)))
        elif kind == "Time":
            out = [self.t]
        elif kind == "ComponentMask":
            v = fed("")
            out = [v[i] for i, key in enumerate("rgba") if p.get(key)]
        elif kind == "DotProduct":
            a, b = fed("A"), fed("B")
            if len(a) != len(b):
                raise ValueError("%s: a product of values of different widths" % node.get_name())
            out = [sum(s * t for s, t in zip(a, b))]
        elif kind == "AppendVector":
            out = fed("A") + fed("B")
        elif kind == "Panner":
            c = fed("Coordinate")
            out = [c[0] + self.t * p.get("speed_x", 0.0), c[1] + self.t * p.get("speed_y", 0.0)]
        elif kind == "LinearInterpolate":
            out = each(lambda a, b, t: a + (b - a) * t, fed("A", "const_a"), fed("B", "const_b"), fed("Alpha", "const_alpha"))
        elif kind in ("DDX", "DDY"):
            # (as a graphics chip has it: the next dot less this one, the same for each pair of dots)
            axis = 1 if kind == "DDX" else 0
            out = []
            for a in fed(""):
                a = np.broadcast_to(a, self.x.shape)
                step = np.take(a, range(1, a.shape[axis], 2), axis) - np.take(a, range(0, a.shape[axis], 2), axis)
                out.append(np.repeat(step, 2, axis))
        elif kind == "Normalize":
            v = fed("")
            long = np.sqrt(sum(np.square(a) for a in v))
            out = [a / long for a in v]
        elif kind == "Desaturation":
            v, much = fed(""), fed("Fraction")[0]
            grey = v[0] * 0.3 + v[1] * 0.59 + v[2] * 0.11
            out = [a + (grey - a) * much for a in v]
        elif kind == "Sine":
            out = each(lambda a: np.sin(2.0 * math.pi * a / p.get("period", 1.0)), fed(""))
        elif kind == "Power":
            out = each(lambda a, e: np.maximum(a, 0.0) ** e, fed("Base"), fed("Exponent", "const_exponent"))
        elif kind in two:
            out = each(two[kind], fed("A", "const_a"), fed("B", "const_b"))
        elif kind in one:
            out = each(one[kind], fed(""))
        else:
            raise KeyError("a kind of node the test cannot work out: " + kind)
        self.memo[node.index] = out
        return out

    def drawn(self, material, what):
        wire = next(w for prop, w in material.outs.items() if prop.endswith("." + what))
        return np.stack([np.broadcast_to(a, self.x.shape) for a in self.wire(wire)], -1)


SHEETS = {"MapSea": Picture("T_MapSea"), "MapFoam": Picture("T_MapFoam")}


def named(material, kind=None):
    return {str(n.props["parameter_name"]): n for n in material.nodes if "parameter_name" in n.props and (kind is None or n.kind == kind)}


def foam_of(material):
    """Where the foam lies: what mixes the colour of the foam into the sea."""
    foam = named(material)["SeaFoam"]
    last = [n for n in material.nodes if n.kind == "LinearInterpolate" and n.inputs.get("B", (None,))[0] is foam]
    assert len(last) == 1
    return last[0].inputs["Alpha"]


def text(name):
    with open(os.path.join(CAMPAIGN, name), encoding="utf-8") as f:
        return f.read()


def main():
    os.environ["TC_SKY_NODES"] = "1"  # (the weather as nodes, which can be worked out here; that its text gives the same is Tools/map_sky's to say)
    names = editor.functions_of(CONTENT)
    names["sea_film_sheet"] = lambda name, *_: editor.Texture(name, editor.Token("TextureCompressionSettings.TC_BC7"), False)
    names["build_sea"]()
    old = editor.Assets.made[-1]
    names["build_sea_true"]()
    sea = editor.Assets.made[-1]
    used = editor.reached(sea)
    foam = foam_of(sea)

    # 1. The game drives it.
    actor, own = text("CampaignMapActor.cpp"), text("CampaignTrueSea.h")
    here = set(named(sea))
    asked = set(re.findall(r'Sea(?:Scalar|Vector)\(TEXT\("(\w+)"\)', actor))
    left = {"RippleTiling", "RippleTilingSecond", "Shallows", "Breakers"}  # (what M_Sea or M_SeaSurf has and this one does not)
    check(asked - left <= here, "every number the game sets on the sea is one of its own%s" % ("" if asked - left <= here else ": not %s" % sorted(asked - left - here)))
    check({"SeaSky", "SeaDeep", "SeaFoam", "SeaMilk", "SeaRough", "SeaShine", "Swell", "Chop", "Surf", "Grey", "Tint", "Lift", "GlintAt", "Paper"} <= asked, "and it sets all of those it has to")
    reads = re.findall(r'TEXT\("(Read\w+)"\)', own[own.index("Reads[] ="):own.index("};", own.index("Reads[] ="))])
    check(sorted(reads) == sorted(n for n in here if n.startswith("Read")), "the headings the game rounds to the world are the six it reads by")
    for name, said in re.findall(r"(\w+)ByDay\(([^)]*)\)", own):
        by_game, by_paint = [float(v.strip(" f")) for v in said.split(",")], named(sea)["Sea" + name].props["default_value"][:3]
        check(max(abs(a - b) for a, b in zip(by_game, by_paint)) < 1e-6, "Sea%s by day is the same in the game and in the paint" % name)
    weather = set(named(old)) - {"Ripples", "Waves"} - here
    plain = {"RippleTiling", "RippleTilingSecond", "RippleStrength", "Roughness", "Specular", "SurfColour"}
    check(all(n in plain or n in left or not re.search(r'"%s"' % n, actor.split("FineSheets", 1)[1]) for n in weather), "nothing the weather or the fog sets on M_Sea is missing here")
    check(sea.settings.get("tangent_space_normal") is False, "its lean is the world's own")

    # 2. What it costs.
    pictures = [str(n.props["parameter_name"]) for n in sea.nodes if n.kind == "TextureSampleParameter2D" and n.index in used]
    before = [str(n.props["parameter_name"]) for n in old.nodes if n.kind == "TextureSampleParameter2D"]
    check(len(pictures) <= len(before), "it reads a picture %d times, M_Sea %d times" % (len(pictures), len(before)))
    check(set(pictures) - set(before) == {"MapSea", "MapFoam"}, "and only its own two that M_Sea does not")

    # 3. The paper map.
    x, y = np.meshgrid(np.arange(64.0) * 40.0, np.arange(64.0) * 40.0)
    sheet = Square(x, y, x / 2000.0, numbers={"Paper": 1.0})
    for what, off in (("MP_BASE_COLOR", 1e-9), ("MP_ROUGHNESS", 1e-9), ("MP_SPECULAR", 1e-9)):
        check(np.abs(sheet.drawn(sea, what) - Square(x, y, x / 2000.0, numbers={"Paper": 1.0}).drawn(old, what)).max() < off, "the paper map is M_Sea's: %s" % what[3:].lower())
    check(np.abs(sheet.drawn(sea, "MP_NORMAL") - np.array([0.0, 0.0, 1.0])).max() < 1e-9, "and lies flat")

    # 4. The surf. An island two thousand units wide, looked at from above; the wind blows toward (0.25, 0.9) of (north, east), from the west.
    side = 640
    wind = math.atan2(0.9, 0.25)
    heading = (math.cos(wind), math.sin(wind))

    def island(turn=0.0, squeeze=1.0, flip=1.0, exposed=0.8, **more):
        i, j = np.meshgrid(np.arange(side) - side / 2 + 0.5, np.arange(side) - side / 2 + 0.5)
        a, b = i * 4.0 * flip, j * 4.0 * squeeze
        px, py = a * math.cos(turn) - b * math.sin(turn), a * math.sin(turn) + b * math.cos(turn)
        away = np.hypot(px, py) - 1000.0
        at = np.arctan2(py, px)
        faces = -(np.cos(at) * heading[0] + np.sin(at) * heading[1])  # (1: this shore looks into the wind)
        return Square(px, py, away / 60.0, exposed=exposed, **more), away, faces

    def surf(s, away, faces):
        white = s.wire(foam)[0]
        band = (away > 0.0) & (away < 40.0)
        return white[band & (faces > 0.6)].mean(), white[band & (faces < -0.6)].mean()

    into, lee = surf(*island())
    check(into > 0.08 and into > 3.0 * lee, "on a coast that faces the wind %.0f%% of the last forty units is white, in its lee %.1f%%" % (100 * into, 100 * lee))
    for turn, squeeze, flip, said in ((0.7, 1.0, 1.0, "turned"), (2.6, 0.6, 1.0, "turned right round and leaning"), (-1.2, 1.0, -1.0, "seen the other way round")):
        a, b = surf(*island(turn, squeeze, flip))
        check(abs(a - into) < 0.2 * into and b < a / 3.0, "the same with the eye %s: %.0f%% and %.1f%%" % (said, 100 * a, 100 * b))
    bay, bay_lee = surf(*island(exposed=0.1))
    check(bay < 0.35 * into, "a bay's shore keeps %.0f%% of it" % (100 * bay / into))
    s, away, faces = island(numbers={"Surf": 0.0})
    near = (away > 0.0) & (away < 9.0)
    check(s.wire(foam)[0][near].max() < 1e-9, "and with the game's measure at nothing there is none at the shore at all")
    drawn = island()[0].drawn(sea, "MP_BASE_COLOR")
    check(np.isfinite(drawn).all() and drawn.min() >= 0.0 and drawn.max() <= 1.0, "its colours are colours everywhere (%.3f to %.3f)" % (drawn.min(), drawn.max()))
    lean = island()[0].drawn(sea, "MP_NORMAL")
    check(np.isfinite(lean).all() and lean[..., 2].min() > 0.6, "and it never stands on end")

    # 5. The open sea.
    x, y = np.meshgrid(np.arange(600.0) * 6.0, np.arange(600.0) * 6.0)
    share, light = [], []
    for t in np.linspace(0.0, 900.0, 7):
        s = Square(x, y, np.ones_like(x) * 2.0, t=t)
        share.append((s.wire(foam)[0] > 0.3).mean())
        light.append(s.drawn(sea, "MP_BASE_COLOR").mean())
    check(0.001 < min(share) and max(share) < 0.03, "whitecaps lie on %.2f%% to %.2f%% of the open sea" % (100 * min(share), 100 * max(share)))
    check(np.std(light) / np.mean(light) < 0.03, "and it does not pulse: its light keeps within %.1f%%" % (100 * np.std(light) / np.mean(light)))
    still = Square(x, y, np.ones_like(x) * 2.0, numbers={"Swell": 0.0, "Chop": 0.0})
    check(np.abs(still.drawn(sea, "MP_NORMAL")[..., :2]).max() < 1e-9 and (still.wire(foam)[0]).max() < 1e-9, "from the top, where the game lays the waves, it is level and has no whitecaps")

    # 6. Round the world: the game's own rounding (TrueSea::RoundTheWorld), on a world as wide as the game's.
    wide = 10.0 * 8192.0
    rounded = {n: tuple(round(v * wide) / wide for v in named(sea)[n].props["default_value"][:2]) + tuple(named(sea)[n].props["default_value"][2:]) for n in reads}
    x, y = np.meshgrid(np.arange(200.0) * 7.0, np.arange(200.0) * 7.0)
    eye = (-2600.0, 0.0, 3000.0)
    a = Square(x, y, np.ones_like(x) * 2.0, numbers=rounded).drawn(sea, "MP_NORMAL")
    b = Square(x, y + wide, np.ones_like(x) * 2.0, numbers=rounded, eye=(eye[0], eye[1] + wide, eye[2])).drawn(sea, "MP_NORMAL")
    check(np.abs(a - b).max() < 1e-6, "once round the world it is the same sea")
    turned = max(abs(math.hypot(*rounded[n][:2]) / math.hypot(*named(sea)[n].props["default_value"][:2]) - 1.0) for n in reads)
    check(turned < 0.03, "and rounding it to the world changes no wave's length by more than %.1f%%" % (100 * turned))

    # 7. The pictures.
    for name, sheet in SHEETS.items():
        d = sheet.dots
        check(d.shape == (1024, 1024, 4), "%s is 1024 dots square" % name)
        inside = max(np.abs(np.diff(d, axis=0)).mean(), np.abs(np.diff(d, axis=1)).mean())
        seam = max(np.abs(d[0] - d[-1]).mean(), np.abs(d[:, 0] - d[:, -1]).mean())
        check(seam < 1.25 * inside, "%s repeats without a seam (%.4f across it, %.4f inside)" % (name, seam, inside))
    level = SHEETS["MapSea"].dots[..., :2].mean((0, 1))
    check(np.abs(level - 0.5).max() < 0.01, "the waves lean neither way in the mean")

    print("M_SeaTrue: %d nodes, %d picture reads. M_Sea: %d nodes, %d." % (len(sea.nodes), len(pictures), len(old.nodes), len(before)))
    print("%d checks, %d faults" % (CHECKS, FAULTS))
    return 1 if FAULTS else 0


if __name__ == "__main__":
    sys.exit(main())
