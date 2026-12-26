"""The battles' own form of the painted surface gives M_MapSurface's numbers exactly (build_content.py, build_map_surface's
"field", 25 December 2026; Brian: "removing waste", "i dont want to compromise the graphics but finding ways to make it run
smoother").

A battle draws its houses, grass, far tanks, far men, ships and aircraft on the surface made for the campaign's map, with
the map's own parts told to do nothing: the fog of war, the weather's sky over a town, the greying by moonlight, a figure's
rim, the paper's tooth. The chip still worked each of them out for every pixel. The field form leaves them out. This test
builds both forms through graph_pin.py's stand-in engine and works both out on 4,096 made-up pixels, with every number the
battle leaves off at the value the battle gives it and every other number at chance, five times over:
- each output the same to one part in a thousand million (a picture, a point's colour, a node of the engine's own is a
  repeatable function of what goes into it, so the two forms read the same ones); an output the field form does not wire is
  the full form's at the engine's own value for an unwired pin (no metal, no glow, the mesh's facing);
- the test can tell: each number left out, turned on, changes the full form's picture;
- no battle sets a number that its form lacks: the C++ of Battle/ and Look/ names none of them, but for the pilot's silk
  (LandBattleAir.cpp), which is made on M_MapSurface itself.
Usage (from the project, TheaterCommand): python3 -I -B Tools/sea_waves/field_paint_test.py
"""

import hashlib
import importlib.util
import json
import os
import re
import runpy
import sys

import numpy as np

sys.dont_write_bytecode = True

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
PIXELS = 4096
SAME = 1e-9

# What a battle tells the surface: nothing of the map's own parts (the material's defaults, but for the tooth, which every
# battle ink sets to 0).
OFF = {"Drawn": 0.0, "SkyOn": 0.0, "Grey": 0.0, "Tooth": 0.0, "FigureFill": 0.0, "FigureSun": (0.0, 0.0, 1.0, 0.0),
       "WakeTone": (1.0, 1.0, 1.0, 1.0)}
# (material, how the full form is asked for, what else its battle leaves off)
FORMS = [
    ("M_FieldSurface", {}, {"Wear": 0.0}),
    ("M_FieldSteel", {}, {"Grain": 0.0}),
    ("M_LandBlades", {"sway": True}, {"Wear": 0.0}),
    ("M_LandWall", {"walls": True}, {"Wear": 0.0}),
    ("M_LandSteel", {"soot": True}, {"Wear": 0.0, "Grain": 0.0}),
    ("M_LandCrowd", {"crowd": True}, {"Wear": 0.0, "Grain": 0.0}),
    ("M_AirPaint", {"air": True}, {"Grain": 0.0}),
]
# An unwired pin's own value in the engine.
UNWIRED = {"MP_METALLIC": (0.0,), "MP_EMISSIVE_COLOR": (0.0, 0.0, 0.0), "MP_NORMAL": (0.0, 0.0, 1.0)}
# What the full form worked out and never showed: a house and a posed man lean by their own facing, not the tooth's, and
# nothing of a house is marked as water.
NEVER_SEEN = {"M_LandWall": ("Tooth", "WakeTone"), "M_LandCrowd": ("Tooth",)}
# What turns each left-out number on, to see that the test can tell.
ON = {"Drawn": 0.7, "SkyOn": 0.8, "Grey": 0.5, "Tooth": 0.35, "FigureFill": 0.4, "FigureSun": (0.3, 0.5, 0.8, 0.6),
      "WakeTone": (0.85, 0.64, 0.66, 1.0), "Wear": 1.0, "Grain": 0.14}


def load_pin():
    spec = importlib.util.spec_from_file_location("graph_pin", os.path.join(HERE, "graph_pin.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def chance(key, inputs, width):
    """A repeatable function of its inputs, 0 to 1, different for every key: what the test cannot work out itself."""
    rng = np.random.default_rng(int(hashlib.md5(key.encode()).hexdigest()[:8], 16))
    total = np.zeros((PIXELS, width))
    for value in inputs:
        total = total + value @ rng.uniform(-3.0, 3.0, (value.shape[1], width))
    if not inputs:
        total = rng.uniform(0.0, 6.0, (PIXELS, width))
    return np.modf(np.abs(np.sin(total + rng.uniform(0.0, 6.0, (1, width))) * 43758.5453))[0]


class Paint:
    """One material's graph, worked out on the made-up pixels."""

    def __init__(self, data):
        self.nodes = {n["id"]: n for n in data["nodes"]}
        self.outputs = {k.split(".")[-1]: (w["from"], w["out"]) for k, w in data["outputs"].items()}

    def numbers(self):
        return {n["props"]["parameter_name"]: n for n in self.nodes.values() if n["kind"] in ("MaterialExpressionScalarParameter", "MaterialExpressionVectorParameter")}

    def work_out(self, given):
        self.given, self.known = given, {}
        return {pin: self.read(wire) for pin, wire in self.outputs.items()}

    def read(self, wire):
        source, out = wire
        value = self.node(source)
        if isinstance(value, dict):  # (a node of the shader's own text, with several outputs)
            return value[out]
        if out in ("R", "G", "B", "A") and value.shape[1] >= 3:
            return value[:, ["RGBA".index(out)]]
        if out in ("", "RGB") and value.shape[1] == 4:
            return value[:, :3]
        return value

    def node(self, name):
        if name not in self.known:
            self.known[name] = self.work(self.nodes[name])
        return self.known[name]

    def work(self, n):
        kind, props, wires = n["kind"].replace("MaterialExpression", ""), n["props"], n["inputs"]

        def flat(numbers):
            return np.tile(np.array(numbers, float), (PIXELS, 1))

        def pin(p, unwired=None):
            if p in wires:
                return self.read((wires[p]["from"], wires[p]["out"]))
            return flat([float(props.get("const_" + p.lower(), unwired))])

        def two(a, b):
            if a.shape[1] != b.shape[1] and 1 not in (a.shape[1], b.shape[1]):
                raise ValueError(f"{kind}: {a.shape[1]} numbers against {b.shape[1]}")
            return a, b

        if kind == "Constant":
            return flat([props.get("r", 0.0)])
        if kind == "Constant2Vector":
            return flat([props.get("r", 0.0), props.get("g", 0.0)])
        if kind == "Constant3Vector":
            return flat(props["constant"]["args"][:3])
        if kind in ("ScalarParameter", "VectorParameter"):
            return flat(np.atleast_1d(self.given[props["parameter_name"]]))
        if kind in ("Multiply", "Add", "Subtract", "Max", "Min", "DotProduct"):
            a, b = two(pin("A", 0.0), pin("B", 1.0))
            if kind == "DotProduct":
                return (a * b).sum(1, keepdims=True)
            return {"Multiply": np.multiply, "Add": np.add, "Subtract": np.subtract, "Max": np.maximum, "Min": np.minimum}[kind](a, b)
        if kind == "Divide":
            a, b = two(pin("A", 1.0), pin("B", 2.0))
            return a / np.where(b == 0.0, 1e-30, b)
        if kind == "LinearInterpolate":
            a, b = two(pin("A", 0.0), pin("B", 1.0))
            return a + pin("Alpha", 0.5) * (b - a)
        if kind == "Power":
            return np.power(np.maximum(pin("Base"), 0.0), pin("Exponent") if "Exponent" in wires else props.get("const_exponent", 2.0))
        if kind == "AppendVector":
            return np.concatenate([pin("A"), pin("B")], 1)
        one = self.read((wires[""]["from"], wires[""]["out"])) if "" in wires else None
        if one is not None:
            if kind == "Saturate":
                return np.clip(one, 0.0, 1.0)
            if kind == "OneMinus":
                return 1.0 - one
            if kind == "Abs":
                return np.abs(one)
            if kind == "ComponentMask":
                return one[:, [k for k, c in enumerate("rgba") if props.get(c)]]
            if kind == "Normalize":
                return one / np.maximum(np.linalg.norm(one, axis=1, keepdims=True), 1e-9)
            if kind == "VertexInterpolator":
                return one
        # Everything else (a picture, a point's own data, the engine's own sums, the shader's own text): one function of
        # what goes in, the same in both forms.
        key = kind + json.dumps({k: v for k, v in props.items()}, sort_keys=True)
        inputs = [self.read((wires[p]["from"], wires[p]["out"])) for p in sorted(wires) if self.nodes[wires[p]["from"]]["kind"] not in
                  ("MaterialExpressionTextureObject", "MaterialExpressionTextureObjectParameter")]
        if kind == "Custom":
            def width_of(kept):
                return int(re.search(r"FLOAT(\d)", json.dumps(kept)).group(1))
            answers = {"": chance(key, inputs, width_of(props.get("output_type", "FLOAT1")))}
            for extra in props.get("additional_outputs", []):
                name = extra["props"]["output_name"]
                answers[name] = chance(key + name, inputs, width_of(extra["props"]["output_type"]))
            return answers
        width = {"TextureSample": 4, "TextureSampleParameter2D": 4, "VertexColor": 4, "TextureCoordinate": 2, "WorldPosition": 3, "VertexNormalWS": 3, "PixelNormalWS": 3,
                 "CameraVectorWS": 3, "TransformPosition": 3, "Transform": 3, "PerInstanceCustomData": 1, "Time": 1, "PixelDepth": 1, "PreSkinnedPosition": 3, "PreSkinnedNormal": 3,
                 "CameraPositionWS": 3, "ObjectPositionWS": 3, "PerInstanceRandom": 1}.get(kind)
        if width is None:
            width = max([v.shape[1] for v in inputs] or [1])
        value = chance(key, inputs, width)
        if kind in ("VertexNormalWS", "PixelNormalWS", "CameraVectorWS"):
            value = value * 2.0 - 1.0
            value = value / np.linalg.norm(value, axis=1, keepdims=True)
        return value


def main():
    pin = load_pin()
    checks = pin.Checks()
    fake = pin.load_fake("field")
    sys.modules["unreal"] = fake
    os.environ["TC_REBUILD"] = "all"
    os.environ["TC_SKY_NODES"] = "1"  # (the weather as nodes, which can be worked out here; that its text gives the same is Tools/map_sky's to say)
    built = runpy.run_path(pin.BUILD, run_name="__main__")
    for name, form, _ in FORMS:
        built["build_map_surface"](name + "_Full", **form)
    made = {a._asset[0]: a for a in fake.ASSETS}
    lacking = None
    for name, _, own in FORMS:
        full = Paint(pin.canonical(fake, made[name + "_Full"]))
        field = Paint(pin.canonical(fake, made[name]))
        off = {**OFF, **own}
        kept, lost = field.numbers(), set(full.numbers()) - set(field.numbers())
        checks.check(set(kept) <= set(full.numbers()), f"{name}: every number of the field form is one of the full form's")
        checks.check({n for n in off if n in full.numbers()} <= lost, f"{name}: the numbers its battle leaves off are not in it ({len(lost)} left out)")
        lacking = lost if lacking is None else lacking & lost
        worst = 0.0
        rng = np.random.default_rng(1944)
        for _ in range(5):
            given = {n: rng.uniform(0.0, 1.5, 4 if node["kind"].endswith("VectorParameter") else 1) for n, node in full.numbers().items()}
            given.update(off)
            was, now = full.work_out(given), field.work_out(given)
            checks.check(set(now) <= set(was) and set(was) - set(now) <= set(UNWIRED), f"{name}: only metal, glow and lean may stand unwired")
            for output, value in was.items():
                other = now.get(output)
                if other is None:
                    other = np.tile(np.array(UNWIRED[output]), (PIXELS, 1))
                worst = max(worst, float(np.abs(value - other).max()))
        checks.check(worst <= SAME, f"{name}: the same picture on {PIXELS} pixels, five times over (at most {worst:.1e} apart)")
        blind = []
        for number in off:
            if number not in full.numbers():
                continue
            turned = full.work_out({**given, number: ON[number]})
            if max(float(np.abs(turned[o] - was[o]).max()) for o in was) < 1e-3:
                blind.append(number)
        blind = [b for b in blind if b not in NEVER_SEEN.get(name, ())]
        checks.check(not blind, f"{name}: each number left out shows when it is turned on" + (f"; not {', '.join(blind)}" if blind else ""))
        print(f"  {name:15s} {len(full.nodes):4d} nodes to {len(field.nodes):3d}, at most {worst:.1e} apart")
    # The battles' C++ tells no ink a number that no field form has.
    told = []
    source = os.path.join(ROOT, "Source", "TheaterCommand")
    for folder in ("Battle", "Look"):
        for file in sorted(os.listdir(os.path.join(source, folder))):
            if not file.endswith((".cpp", ".h", ".inl")):
                continue
            with open(os.path.join(source, folder, file), encoding="utf-8") as f:
                for at, line in enumerate(f, 1):
                    for number in re.findall(r"Set(?:Scalar|Vector|Texture)ParameterValue\(TEXT\(\"(\w+)\"\)", line):
                        if number in lacking and not (number == "Tooth" and "0.0f)" in line) and "SilkInk->" not in line:
                            told.append(f"{file}:{at} sets {number}")
    checks.check(not told, "no battle sets a number that the field forms lack" + (": " + "; ".join(told) if told else ""))
    print(f"field_paint: {checks.count} checks, {len(checks.failed)} failed")
    return 1 if checks.failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
