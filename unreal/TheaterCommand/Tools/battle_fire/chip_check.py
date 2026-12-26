#!/usr/bin/env python3
"""The text of M_LandFire and M_AirFire compiled as the shader it becomes (no Unreal needed): BATTLE_FIRE_LOOK_HLSL taken out
of Tools/build_content.py, wrapped as the engine wraps a Custom node's with the pins build_battle_fire gives it, and a
shader compiler asked. With "sea": the same for M_SeaFilm, SEA_FILM_LOOK_HLSL and build_sea_film. With "burst": for
M_LandFilm, LAND_FILM_LOOK_HLSL and the pins build_battle_fire gives it besides. With "veil": for M_LandVeil,
LAND_VEIL_LOOK_HLSL and build_land_veil. With "touch": for SEA_TOUCH_HLSL and sea_touch, how the sea battle's filmed
pieces soften where they meet a ship.

    python3 Tools/battle_fire/chip_check.py [sea|burst|veil|touch] [the compiler]   (from unreal/TheaterCommand; glslangValidator, Ubuntu's
                                                                     glslang-tools, when none is named, or Microsoft's dxc)
"""
import ast
import os
import re
import subprocess
import sys
import tempfile

sea, burst, veil, touch = "sea" in sys.argv[1:], "burst" in sys.argv[1:], "veil" in sys.argv[1:], "touch" in sys.argv[1:]
look, builder, called = ("LAND_VEIL_LOOK_HLSL", "build_land_veil", "land veil's") if veil else ("SEA_TOUCH_HLSL", "sea_touch", "sea film's touch") if touch else ("SEA_FILM_LOOK_HLSL", "build_sea_film", "sea film's") if sea else ("BATTLE_FIRE_LOOK_HLSL", "build_battle_fire", "land film's" if burst else "battle fire's")
compiler = next((a for a in sys.argv[1:] if a not in ("sea", "burst", "veil", "touch")), "glslangValidator")
here = os.path.dirname(os.path.abspath(__file__))
source = open(os.path.join(here, "..", "build_content.py"), encoding="utf-8").read()
tree = ast.parse(source).body
text = next(n.value.value for n in tree if isinstance(n, ast.Assign) and n.targets[0].id == look)
if burst:
    # (M_LandFilm's is made of two texts, as build_content.py itself does it)
    know = {n.targets[0].id: n for n in tree if isinstance(n, ast.Assign) and getattr(n.targets[0], "id", "") in ("BATTLE_FIRE_LOOK_HLSL", "LAND_FILM_BURST_HLSL", "LAND_FILM_LOOK_HLSL")}
    made = {}
    exec(compile(ast.Module([know[k] for k in ("BATTLE_FIRE_LOOK_HLSL", "LAND_FILM_BURST_HLSL", "LAND_FILM_LOOK_HLSL")], []), "build_content.py", "exec"), made)
    text = made["LAND_FILM_LOOK_HLSL"]
    assert text.count("Shows.x > 5.5") == 1 and text.index("if (Shows.x > 5.5)") < text.index("if (Shows.x > 0.5)"), "the burst's branch is not before the others"
glue = next(ast.get_source_segment(source, n) for n in tree if isinstance(n, ast.FunctionDef) and n.name == builder)

# (what its builder wires to it, read from its own text, so that a pin forgotten there fails here)
pins = re.search(look + r",\s*(?:own \| )?\{(.*?)\},\s*" + (r"\(\)," if touch else r"\(\(\"Seen\""), glue, re.S).group(1)
names = re.findall(r'"(\w+)": (?:\(|\w)', pins)
if burst:
    names = re.findall(r'"(\w+)": (?:\(|\w)', re.search(r"own = \{(\"Burst.*?)\}\n", glue, re.S).group(1)) + names
kinds = {"Sheet": "Texture2D", "Smoke": "Texture2D", "Fire": "Texture2D", "Water": "Texture2D", "Burst": "Texture2D", "Wreck": "Texture2D", "Fling": "Texture2D", "Shot": "Texture2D", "Plume": "Texture2D", "Spot": "float2", "Shows": "float2", "Light": "float2", "Wear": "float2",
         "World": "float3", "Paint": "float3", "Tint": "float3", "UnderGlow": "float3", "WaterShade": "float3", "BurstShade": "float3", "Haze": "float3"}
kind = {n: kinds.get(n, "float") for n in names}
images = [n for n in names if kind[n] == "Texture2D"]
numbers = [n for n in names if n not in images]
assert len(images) == (0 if touch else 4 if burst or sea else 3 if veil else 2) and len(set(names)) == len(names), names

body = "#define Texture2DSampleGrad(Tex, How, UV, DDX, DDY) Tex.SampleGrad(How, UV, DDX, DDY)\n"
body += "".join(f"Texture2D T{n} : register(t{k}); SamplerState S{n} : register(s{k});\n" for k, n in enumerate(images))
args = [f"Texture2D {n}, SamplerState {n}Sampler" if n in images else f"{kind[n]} {n}" for n in names] + ([] if touch else ["inout float Seen", "inout float Quick"] if veil else ["inout float Seen"])
body += ("float" if touch else "float3") + " Custom(" + ", ".join(args) + ")\n{\n" + text + "\n}\n"
given = [f"nointerpolation {kind[n]} G{n} : TEXCOORD{k}" if n in ("Shows", "Light", "Wear") else f"{kind[n]} G{n} : TEXCOORD{k}" for k, n in enumerate(numbers)]
call = ", ".join(f"T{n}, S{n}" if n in images else "G" + n for n in names)
body += "float4 main(float4 Place : SV_Position, " + ", ".join(given) + ") : SV_Target0\n" + ("{ return Custom(" + call + "); }\n" if touch else "{ float Seen = 0; float Quick = 1; float3 Is = Custom(" + call + (", Seen, Quick" if veil else ", Seen") + "); return float4(Is, Seen * saturate(Quick)); }\n")
with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "look.frag")
    open(path, "w").write(body)
    how = [compiler, "-T", "ps_6_0", "-E", "main", "-WX", path, "-Fc", path + ".txt"] if "dxc" in os.path.basename(compiler) else [compiler, "-D", "-V", "-e", "main", "-S", "frag", path, "-o", path + ".spv"]
    ran = subprocess.run(how, capture_output=True, text=True)
    said = (ran.stdout + ran.stderr).replace(path, "").strip()
    print(f"{called} shader", "FAILED\n" + said[:3000] if ran.returncode else f"compiled ({os.path.basename(compiler)}), pins: " + " ".join(names))
sys.exit(1 if ran.returncode else 0)
