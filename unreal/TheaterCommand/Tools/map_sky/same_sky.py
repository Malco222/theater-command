#!/usr/bin/env python3
"""The weather over the campaign map, worked out only where there is weather (Campaign/MapSkyInk.inl, build_content.py's sky_over),
laid beside the nodes it took the place of (sky_in_nodes): every material that wears the sky is made both ways by build_content.py, and
both graphs are worked out at the same made-up points: under a clear sky, in cloud, under a closed one, at the zones' soft edges, in the
sky view, by the numbers as made and by any others, near and far. The new node's text is compiled as it goes to the engine
(same_sky.cpp), pins and slopes and all; a shader compiler is asked too, where there is one. Then what a point costs.

    python3 -I -B Tools/map_sky/same_sky.py [points at a time, 4096]      (a few seconds; needs numpy and g++)
"""
import ctypes
import importlib.util
import os
import runpy
import shutil
import subprocess
import sys
import tempfile

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)


def load(name, *folder):
    spec = importlib.util.spec_from_file_location(name, os.path.join(TOOLS, *folder, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


land = load("paint_test", "plain_land")
fields = land.fields
PIXELS = int(sys.argv[1]) if len(sys.argv) > 1 else 4096
land.PIXELS = fields.PIXELS = PIXELS
# How far a colour may lie from the nodes', which are worked out here in twice the places of the chip's: where in the picture the
# drifting cloud is read has seven places on the chip (there as here), a hundredth of one of its points. A step of the screen is 4e-3.
SAME = 2e-4
# (the worn ones are the battles', which hold the whole surface and never say "SkyOn")
WEARING = ("M_Land", "M_PlainLandHome", "M_PlainLandPlots", "M_PlainLandWide", "M_Sea", "M_SeaSurf", "M_SeaTrue", "M_MapWoods", "M_MapTown", "M_MapShroud", "M_MapSurface",
           "M_LandWorn", "M_LandManWorn", "M_LandCrowdWorn")
SKIES = ("a clear sky", "in cloud", "a closed sky", "the zones' edges", "the sky view: clear", "the sky view: cloud", "the sky view: closed")


def waves(uv, across, down):
    """same_sky.cpp's picture of shapes."""
    def wave(a, b, c):
        far = np.abs(a * across[:, 0] + b * across[:, 1]) + 2.0 * np.abs(a * down[:, 0] + b * down[:, 1])
        return 0.5 + 0.5 * np.sin(2.0 * np.pi * (a * uv[:, 0] + b * uv[:, 1]) + c) / (1.0 + 20.0 * far)
    return np.stack([wave(1, 1, 0.3), wave(2, -1, 1.1), wave(1, 3, 2.2), wave(3, 2, 4.0)], 1)


class Point:
    """Where the points lie on the table and on the screen, and the next ones across and down."""

    def __init__(self, rng):
        self.world = np.stack([rng.uniform(-28000.0, 28000.0, PIXELS), rng.uniform(-95000.0, 95000.0, PIXELS), rng.uniform(0.0, 400.0, PIXELS)], 1)
        self.eye = self.world + rng.uniform(-3000.0, 3000.0, (PIXELS, 3))
        wide = 0.4 * 60.0 ** rng.uniform(0.0, 1.0, (PIXELS, 1))
        self.steps = [np.zeros((PIXELS, 3)), wide * rng.uniform(-1.0, 1.0, (PIXELS, 3)), wide * rng.uniform(-1.0, 1.0, (PIXELS, 3))]
        self.screen = rng.uniform(0.0, 1.0, (PIXELS, 2))
        self.one = np.array([1.0 / 1441.0, 1.0 / 878.0])
        self.moved = [np.zeros(2), self.one * [1.0, 0.0], self.one * [0.0, 1.0]]


class Map(land.Land):
    """A material's graph at the points (step 0), or at the next ones across (1) and down (2)."""

    def __init__(self, data, chip=None, step=0, next_ones=()):
        super().__init__(data)
        self.data, self.chip, self.step, self.next_ones = data, chip, step, next_ones

    def at(self, point, sky, bias):
        self.point, self.sky, self.bias, self.cost = point, sky, bias, None
        for one in self.next_ones:
            one.at(point, sky, bias)
        return self

    def work_out(self, given):
        for one in self.next_ones:
            one.given, one.known = given, {}
        return super().work_out(given)

    def work(self, n):
        kind, props, wires = n["kind"].replace("MaterialExpression", ""), n["props"], n["inputs"]
        if kind == "WorldPosition":
            here = self.point.world + self.point.steps[self.step]
            return here - self.point.eye if "CAMERA_RELATIVE" in str(props) else here
        if kind == "ScreenPosition":
            return self.point.screen + self.point.moved[self.step]
        if kind == "TextureSampleParameter2D" and props["parameter_name"] == "Sky":
            self.sky_read_at = self.read((wires["UVs"]["from"], wires["UVs"]["out"]))
            return self.sky
        if kind == "TextureSampleParameter2D" and props["parameter_name"] == "Weather":
            wire = (wires["UVs"]["from"], wires["UVs"]["out"])
            here = self.read(wire)
            across, down = ((one.read(wire) - here) * 2.0 ** self.bias for one in self.next_ones)
            return waves(here, across, down)
        if kind == "Custom" and props["description"] == "MapSky":
            given = {pin: self.read((w["from"], w["out"])) for pin, w in wires.items() if "TextureObject" not in self.nodes[w["from"]]["kind"]}
            given["SkyEye"] = np.concatenate([given["SkyEye"]] + [s for s in self.point.steps[1:]], 1)
            made, self.cost = self.chip(given, self.bias, self.point.one)
            return {"": made}
        return super().work(n)


class Chip:
    """The text of a MapSky node compiled as C++."""

    def __init__(self, node, folder):
        self.pins = [i["props"]["input_name"] for i in node["props"]["inputs"]]
        self.text, self.folder, self.made = node["props"]["code"], folder, None

    def build(self, given):
        self.widths = {p: 3 if p == "SkyEye" else v.shape[1] for p, v in given.items()}
        lines, args, calls, at = [], [], [], 0
        for pin in self.pins:
            if pin == "Weather":
                args += ["Texture2D Weather", "SamplerState WeatherSampler"]
                calls += ["Texture2D()", "SamplerState()"]
                continue
            wide = 3 if pin == "SkyEye" else given[pin].shape[1]
            kind = "float" if wide == 1 else f"float{wide}"
            lines.append(f"{kind} {pin}" + " = " + kind + "(" + ", ".join(f"In[{at + k}]" for k in range(wide)) + ");")
            if pin == "SkyEye":
                lines += [f"SkyEye.{c}.{way} = In[{at + 3 * (1 + s) + k}];" for s, way in enumerate(("Across", "Down")) for k, c in enumerate("xyz")]
            args.append(f"{kind} {pin}")
            calls.append(pin)
            at += given[pin].shape[1]
        body = self.text.replace("[branch] ", "")
        path = os.path.join(self.folder, "text.inl")
        with open(path, "w", encoding="utf-8") as f:
            f.write(f"static float3 Custom({', '.join(args)})\n{{\n{body}\n}}\nstatic float3 Node(const double* In)\n{{\n\t" + "\n\t".join(lines) +
                    f"\n\treturn Custom({', '.join(calls)});\n}}\n")
        library = os.path.join(self.folder, "same_sky.so")
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++20", "-O2", "-w", "-shared", "-fPIC", f'-DTEXT_FILE="{path}"', os.path.join(HERE, "same_sky.cpp"), "-o", library], check=True)
        self.made, self.wide = ctypes.CDLL(library), at

    def __call__(self, given, bias, one):
        if self.made is None:
            self.build(given)
        rows = np.ascontiguousarray(np.concatenate([given[p] for p in self.pins if p != "Weather"], 1))
        assert rows.shape[1] == self.wide
        self.made.Told(ctypes.c_double(bias), ctypes.c_double(one[0]), ctypes.c_double(one[1]))
        out, asked = np.zeros((PIXELS, 3)), np.zeros(2, np.int64)
        self.made.Points(PIXELS, self.wide, rows.ctypes.data_as(ctypes.c_void_p), out.ctypes.data_as(ctypes.c_void_p), asked.ctypes.data_as(ctypes.c_void_p))
        return out, asked / PIXELS


def skies(rng, which):
    """What the picture of the zones holds at the points (cloud, closed, and two parts nobody reads)."""
    none, some = np.zeros(PIXELS), rng.integers(1, 256, PIXELS) / 255.0
    whole = np.where(rng.integers(0, 4, PIXELS) > 0, 1.0, some)
    edge = rng.integers(0, 3, PIXELS)
    two = {"a clear sky": (none, none), "in cloud": (whole, none), "a closed sky": (none, whole),
           "the zones' edges": (np.where(edge == 0, 0.0, some), np.where(edge == 1, 0.0, 1.0 - some))}
    two = two.get(which) or {"clear": (none, none), "cloud": (whole, none), "closed": (none, whole)}[which.rsplit(" ", 1)[1]]
    return np.stack([two[0], two[1], none, none + 1.0], 1)


def graphs(pin, as_nodes):
    """Every material of build_content.py, with the sky as nodes or as its text."""
    os.environ.pop("TC_SKY_NODES", None)
    if as_nodes:
        os.environ["TC_SKY_NODES"] = "1"
    fake = pin.load_fake("sky_nodes" if as_nodes else "sky")
    sys.modules["unreal"] = fake
    os.environ["TC_REBUILD"] = "all"
    runpy.run_path(pin.BUILD, run_name="__main__")
    made = {a._asset[0]: a for a in fake.ASSETS}
    return {name: pin.canonical(fake, made[name]) for name in WEARING if name in made}


def shader_compiles(node, widths, folder):
    """Whether a shader compiler takes the node's text as the engine wraps it (None: there is none here)."""
    compiler = shutil.which("glslangValidator")
    if compiler is None:
        return None
    pins = [i["props"]["input_name"] for i in node["props"]["inputs"]]
    kind = lambda p: "float" if widths[p] == 1 else f"float{widths[p]}"
    # (glslang takes the calls after a struct made inside a function for the struct's own: for it the struct stands before the function)
    before, text = node["props"]["code"].split("// (the glue:", 1)
    args = ", ".join("Texture2D Weather, SamplerState WeatherSampler" if p == "Weather" else f"{kind(p)} {p}" for p in pins)
    held = [p for p in pins if p not in ("Weather", "SkyEye")]
    shader = "struct FView { float MaterialTextureMipBias; float4 ViewSizeAndInvSize; };\ncbuffer Given : register(b0) { FView View; " + \
        " ".join(f"{kind(p)} G{p};" for p in held) + " }\nTexture2D TWeather : register(t0); SamplerState SWeather : register(s0);\n" + \
        f"{before}\nfloat3 Custom({args})\n{{\n// {text}\n}}\nfloat4 main(float4 Place : SV_Position, float3 Eye : TEXCOORD0) : SV_Target0\n{{\n\treturn float4(Custom(" + \
        ", ".join("TWeather, SWeather" if p == "Weather" else "Eye" if p == "SkyEye" else f"G{p}" for p in pins) + "), 1.0f);\n}\n"
    path = os.path.join(folder, "sky.hlsl")
    with open(path, "w", encoding="utf-8") as f:
        f.write(shader)
    ran = subprocess.run([compiler, "-D", "-V", "-S", "frag", "-e", "main", "-o", path + ".spv", path], capture_output=True, text=True)
    if ran.returncode:
        print((ran.stdout + ran.stderr)[:3000])
    return ran.returncode == 0


def main():
    pin = land.load("graph_pin", land.WAVES)
    checks = pin.Checks()
    before, after = graphs(pin, True), graphs(pin, False)
    checks.check(set(before) == set(after) == set(WEARING), "build_content.py makes every material that wears the sky" + str(set(WEARING) - set(after)))
    texts, costs = {}, {}
    named = lambda data: {n["props"]["parameter_name"] for n in data["nodes"] if "parameter_name" in n["props"]}
    with tempfile.TemporaryDirectory() as folder:
        for name in WEARING:
            was, now = before[name], after[name]
            mine = [n for n in now["nodes"] if n["kind"].endswith("Custom") and n["props"]["description"] == "MapSky"]
            checks.check(len(mine) == 1 and not any(n["props"].get("description") == "MapSky" for n in was["nodes"]), f"{name}: one node of weather, none before")
            checks.check(named(was) == named(now), f"{name}: every number and picture the game sets by name is still there" + str(named(was) ^ named(now)))
            text = mine[0]["props"]["code"]
            if text not in texts:
                own = os.path.join(folder, str(len(texts)))
                os.mkdir(own)
                texts[text] = Chip(mine[0], own)
            one = Map(was, next_ones=(Map(was, step=1), Map(was, step=2)))
            other = Map(now, chip=texts[text])
            # (what the rest of the paint is told moves in step in both; the weather is asked for by every sky in turn)
            rng = np.random.default_rng(1942)
            made, worst, moved = land.as_made(one), 0.0, 0.0
            for go in range(14):
                which = SKIES[go % len(SKIES)]
                given = land.numbers_at(rng, made, go // len(SKIES))
                sky_of = land.numbers_at(rng, {k: v for k, v in made.items() if k.startswith(("Sky", "Rain"))}, go // len(SKIES))
                given.update(sky_of, SkyOn=1.0 if go < 10 else 0.6, SkyView=0.0 if "view" not in which else 1.0 if go < 10 else 0.4, SkyTravel=float(rng.uniform(0.0, 327600.0)),
                             SkyFrame=(1e-5, 0.4, 2e-5, 0.5), Paper=0.0)
                given = {k: v for k, v in given.items() if k in made}
                point, sky, bias = Point(rng), skies(rng, which), float(rng.uniform(-1.0, 0.0))
                a, b = one.at(point, sky, bias).lay(given, {}), other.at(point, sky, bias).lay(given, {})
                worst = max(worst, max(float(np.abs(a[o] - b[o]).max()) for o in a))
                checks.check(set(a) == set(b), f"{name}: the same outputs")
                checks.check(float(np.abs(one.sky_read_at - other.sky_read_at).max()) == 0.0, f"{name}: the zones read at the same place")
                if which != "a clear sky" and "clear" not in which:
                    dry = other.at(point, skies(rng, "a clear sky"), bias).lay(given, {})
                    moved = max(moved, float(np.abs(dry["MP_BASE_COLOR"] - b["MP_BASE_COLOR"]).max()))
                    other.at(point, sky, bias).lay(given, {})
                if go < len(SKIES):
                    costs.setdefault("ground and sea" if "SkyRain" in made else "woods and towns", {})[which] = other.cost
            checks.check(worst <= SAME, f"{name}: the same picture at {14 * PIXELS} points (at most {worst:.1e} apart)")
            checks.check(moved > 0.05, f"{name}: and the weather shows in it ({moved:.2f})")
            print(f"  {name:17s} at most {worst:.1e} apart from the nodes")
        for text, chip in texts.items():
            node = next(n for name in WEARING for n in after[name]["nodes"] if n["props"].get("code") == text)
            took = shader_compiles(node, chip.widths, chip.folder)
            if took is not None:
                checks.check(took, "a shader compiler takes the text")
    print("  what the weather asks of the chip at a point, beside the picture of the zones (as nodes: 95 sums and 4 pictures on ground and sea, 73 and 2 on woods and towns):")
    for where, rows in costs.items():
        for which, (sums, reads) in rows.items():
            print(f"    {where:16s} {which:22s} {sums:5.1f} sums {reads:4.2f} pictures")
    print(f"same_sky: {checks.count} checks, {len(checks.failed)} failed")
    return 1 if checks.failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
