"""The plainer forms of the battles' sea give M_StageSea's numbers exactly (build_content.py, build_stage_sea's "sky", "shored"
and "caps", 26 December 2026; tc.Speed.PlainSea, Battle/PlainSea.h; Brian: "i dont want to compromise the graphics but finding
ways to make it run smoother").

M_StageSea works out for every point of the water a mirrored sky, whitecaps, a surf, a reef and a harbour, some 580 sums and
14 pictures read, wherever the water is. In an air battle the mirrored sky is told to do nothing; past the whitecaps' fade no
whitecap is left; and a sea with no land in it has no shore. This test builds every form through graph_pin.py's stand-in
engine and works each out beside the whole one on made-up points of water, where the game lays it:
- each output the same to one part in a million million (a picture read is a repeatable function of its name and the place it
  is read at, so the two read the same ones), with the numbers the game sets (AirStage.cpp, AirCaps.h, AirShine.h, SeaCaps.h)
  and with every number at chance; the glow a form does not wire is the whole one's at nothing;
- the materials' own settings are the same, and a form has no number that the whole one lacks, nor another as it is made;
- the test can tell: outside the place a form is made for, each part left out changes the whole one's picture;
- what each form saves: the sums and pictures of each.
Usage (from the project, TheaterCommand): python3 -I -B Tools/plain_sea/paint_test.py
"""

import importlib.util
import os
import sys

import numpy as np

sys.dont_write_bytecode = True

HERE = os.path.dirname(os.path.abspath(__file__))
WAVES = os.path.join(os.path.dirname(HERE), "sea_waves")
SAME = 1e-12
WHOLE = "M_StageSea"
# (form, the sky it mirrors told to do nothing, a sea with no land in it, water wholly past the whitecaps' fade)
FORMS = [
    ("M_PlainSeaAir", True, False, False),
    ("M_PlainSeaAirFar", True, False, True),
    ("M_PlainSeaAirOpen", True, True, False),
    ("M_PlainSeaAirOpenFar", True, True, True),
    ("M_PlainSeaFleet", False, True, False),
]
UNWIRED = {"MP_EMISSIVE_COLOR": (0.0, 0.0, 0.0)}


def load(name, folder):
    spec = importlib.util.spec_from_file_location(name, os.path.join(folder, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


fields = load("field_paint_test", WAVES)  # (its Paint works a graph out; the sea's own nodes are added below)
PIXELS = fields.PIXELS


class Water(fields.Paint):
    """A form of the sea, worked out on points of water at given depths in the picture."""

    def pour(self, given, depth, place, open_sea):
        self.depth, self.place, self.open_sea = depth, place, open_sea
        return self.work_out(given)

    def work(self, n):
        kind, props, wires = n["kind"].replace("MaterialExpression", ""), n["props"], n["inputs"]
        if kind == "PixelDepth":
            return self.depth
        if kind == "WorldPosition":
            return self.place
        if kind == "Frac":
            one = self.read((wires[""]["from"], wires[""]["out"]))
            return one - np.floor(one)
        if kind == "SquareRoot":
            return np.sqrt(np.maximum(self.read((wires[""]["from"], wires[""]["out"])), 0.0))
        if kind == "TextureSampleParameter2D" and props["parameter_name"] == "Shore" and self.open_sea:
            return np.tile(np.array([1.0, 1.0, 1.0, 0.0]), (PIXELS, 1))  # (SeaFace::Shore as made, one point of open sea)
        if kind == "Custom":
            # (SeaFoamInk.inl's Capped: as they are where How comes to nothing with how much of them there is; else torn by the
            # lace, some function of all that goes in)
            what = {p: self.read((w["from"], w["out"])) for p, w in wires.items()
                    if self.nodes[w["from"]]["kind"] != "MaterialExpressionTextureObjectParameter"}
            whole = np.concatenate([what["CapHead"], what["CapTail"]], 1)
            torn = what["CapHow"] * whole.sum(1, keepdims=True) > 0.001
            return np.where(torn, fields.chance("torn", [what[p] for p in sorted(what)], 2), whole)
        return super().work(n)


def bill(data):
    """How many sums and how many pictures a graph asks for at a point."""
    free = ("Constant", "Constant2Vector", "Constant3Vector", "ScalarParameter", "VectorParameter", "ComponentMask", "AppendVector", "TextureObjectParameter",
            "TextureCoordinate", "PixelDepth", "WorldPosition", "Time", "VertexColor", "VertexNormalWS", "CameraVectorWS")
    kinds = [n["kind"].replace("MaterialExpression", "") for n in data["nodes"]]
    reads = sum(k.startswith("TextureSample") for k in kinds)
    return sum(k not in free and not k.startswith("TextureSample") for k in kinds), reads


def game_numbers(rng, whole, air, metre):
    """The numbers a battle's sea is told (AAirStage::MovingSea and AirWaves, AirShine or RaiseSea, RoughCaps), metre world units
    to a metre; what is not named here is as the material is made."""
    given = {}
    for name, node in whole.numbers().items():
        value = node["props"].get("default_value", 0.0)
        given[name] = tuple(value["args"]) if isinstance(value, dict) else value
    base = rng.uniform(0.0, 2.0 * np.pi)

    def slid(name, length, off, speed, amount):
        way = base + np.radians(off)
        given[name] = (np.cos(way) / (length * metre), np.sin(way) / (length * metre), speed / length, amount)

    for name, length, off, speed, lean in (("SwellA", 320, 0, 8.4, 0.10), ("SwellB", 410, 14, 9.5, 0.08), ("ChopA", 64, 25, 3.8, 0.11), ("ChopB", 80, -18, 4.2, 0.09),
                                           ("RippleA", 13, -40, 1.7, 0.08), ("RippleB", 17, 55, 1.9, 0.07), ("Gusts", 9600, 0, 7.5, 1.0), ("GustFingers", 600, 0, 7.5, 0.6),
                                           ("FoamA", 160, 0, 0.8, 1.0), ("FoamB", 190, 5, 1.0, 1.0), ("FoamShift", 640, 30, 0.3, 4.0), ("SurfRead", 520, 0, 2.0, 0.9), ("CoralRead", 900, 0, 0.0, 1.0)):
        slid(name, length, off, speed, lean)
    given["GustsAcross"] = (-np.sin(base) / (2400.0 * metre), np.cos(base) / (2400.0 * metre), 0.0, 0.0)
    given.update(FarDepth=6000.0 * metre, FoamNear=500.0 * metre, FoamSpan=2800.0 * metre, FoamFadeFrom=4000.0 * metre, FoamFadeSpan=6000.0 * metre, LaceUnits=metre)
    if air:
        given.update(FarCount=0.4, FarShare=0.35, HeadFade=1.8, TailLife=2.0, CapLace=0.25, CapNearKeep=1.0, CapShare=1.5, TailShare=1.0, SkyReflect=0.0,
                     Roughness=0.16, RoughFar=0.33, FarDepth=2500.0 * metre, FarLean=0.6, SlickRough=0.75, GustRough=1.15, SlickSpecular=0.22, GustSpecular=0.20)
    else:
        wind = rng.uniform(3.0, 13.0)
        caps = 1000.0 + 800.0 * np.clip(0.8 + (wind - 4.4) * (2.2 / 7.9), 0.8, 3.0)
        given.update(SkyReflect=1.0, SkyColour=(0.57, 0.62, 0.71, 1.0), SkyHigh=(0.097, 0.124, 0.163, 1.0), SkyTilt=0.12, HazeReach=5000.0 * metre, HazeTop=0.6,
                     TailShare=0.4, FarDepth=3500.0 * metre, FarLean=0.2, FoamFadeFrom=caps * metre, FoamFadeSpan=2500.0 * metre, FarCount=0.2, FarShare=0.6,
                     CapLace=0.5, CapCrisp=1.0, CapNearFrom=30.0 * metre, CapNearSpan=60.0 * metre, CapNearKeep=1.0, Tint=(0.92, 0.95, 1.12, 1.0))
    return given


def number(given, name):
    return float(np.atleast_1d(given[name])[0])


def main():
    pin = fields.load_pin()
    checks = pin.Checks()
    fake = pin.run_build("plain")
    made = {a._asset[0]: pin.canonical(fake, a) for a in fake.ASSETS}
    whole = Water(made[WHOLE])
    sums, reads = bill(made[WHOLE])
    print(f"  {WHOLE:22s} {sums:3d} sums, {reads:2d} pictures")
    for name, no_sky, no_land, far in FORMS:
        checks.check(name in made, f"{name} is made by build_content.py")
        if name not in made:
            continue
        form = Water(made[name])
        checks.check(made[name]["properties"] == made[WHOLE]["properties"], f"{name}: its own settings are {WHOLE}'s")
        kept, all_of_them = form.numbers(), whole.numbers()
        checks.check(set(kept) <= set(all_of_them) and all(kept[k]["props"] == all_of_them[k]["props"] for k in kept),
                     f"{name}: every number is one of {WHOLE}'s, as it is made there")
        asked = {n["props"]["parameter_name"] for n in made[name]["nodes"] if "Texture" in n["kind"] and "parameter_name" in n["props"]}
        asked_whole = {n["props"]["parameter_name"] for n in made[WHOLE]["nodes"] if "Texture" in n["kind"] and "parameter_name" in n["props"]}
        checks.check(asked <= asked_whole, f"{name}: every picture is one of {WHOLE}'s")
        rng = np.random.default_rng(1944)
        worst, foam_seen = 0.0, 0.0
        turned = {"sky": 0.0, "land": 0.0, "near": 0.0}
        for go in range(12):
            metre = (1.0, 100.0)[go % 2]
            given = game_numbers(rng, whole, no_sky, metre)
            if go >= 6:  # (every number at chance about what the game tells it; a fade nowhere of nothing)
                for number_name in given:
                    value = np.atleast_1d(np.array(given[number_name], float))
                    given[number_name] = tuple(value * rng.uniform(0.3, 2.0, value.shape)) if value.size > 1 else float(value[0] * rng.uniform(0.3, 2.0))
                if no_sky:
                    given["SkyReflect"] = 0.0
            # (Battle/PlainSea.h, FadeEnd: where neither the fade nor the near eye's own form of the whitecaps has any left)
            end = max(number(given, "FoamFadeFrom") + number(given, "FoamFadeSpan"), number(given, "FoamNear") + number(given, "FoamSpan"))
            depth = end * (1.0 + rng.exponential(0.8, (PIXELS, 1))) if far else np.exp(rng.uniform(np.log(5.0 * metre), np.log(40000.0 * metre), (PIXELS, 1)))
            if far:
                depth[:64] = end * (1.0 + 1e-12)
            place = rng.uniform(-30000.0 * metre, 30000.0 * metre, (PIXELS, 3))
            was, now = whole.pour(given, depth, place, no_land), form.pour(given, depth, place, no_land)
            checks.check(set(now) <= set(was) and set(was) - set(now) <= set(UNWIRED), f"{name}: only the glow may stand unwired")
            for output, value in was.items():
                other = now.get(output, np.tile(np.array(UNWIRED.get(output, (0.0,))), (PIXELS, 1)))
                worst = max(worst, float(np.abs(value - other).max()))
            # (what each part left out does where it is not nothing)
            def differs(other_given, other_depth, other_land):
                other = whole.pour(other_given, other_depth, place, other_land)
                same = form.pour(other_given, other_depth, place, other_land)
                return max(float(np.abs(other[o] - same.get(o, np.zeros((PIXELS, 1)))).max()) for o in other)
            if no_sky:
                turned["sky"] = max(turned["sky"], differs({**given, "SkyReflect": 0.4}, depth, no_land))
            if no_land:
                turned["land"] = max(turned["land"], differs(given, depth, False))
            if far:
                turned["near"] = max(turned["near"], differs(given, depth * 0.6, no_land))
        checks.check(worst <= SAME, f"{name}: the same picture on {PIXELS} points of water, twelve times over (at most {worst:.1e} apart)")
        for part, asked_of in (("sky", no_sky), ("land", no_land), ("near", far)):
            checks.check(not asked_of or turned[part] > 1e-2, f"{name}: the test can tell where the {part} is not nothing ({turned[part]:.2g})")
        form_sums, form_reads = bill(made[name])
        print(f"  {name:22s} {form_sums:3d} sums, {form_reads:2d} pictures, at most {worst:.1e} apart")
    print(f"plain_sea paint: {checks.count} checks, {len(checks.failed)} failed")
    return 1 if checks.failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
