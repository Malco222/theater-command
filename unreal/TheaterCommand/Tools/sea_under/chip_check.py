#!/usr/bin/env python3
"""M_SeaUnder's text (Battle/SeaUnderInk.inl) compiled as the shader it becomes, no Unreal needed, as Tools/fleet_sea/chip_check.py
does for the sea's face: the functions of Tools/build_content.py that make the text are taken out of it, the text is wrapped as the
engine wraps a Custom node's, and Microsoft's own compiler asked. It also holds build_sea_under's pins to the names the text uses.

    python3 Tools/sea_under/chip_check.py <the dxc program>     (from unreal/TheaterCommand; dxc's Linux build is on its GitHub page)
"""
import ast
import os
import re
import subprocess
import sys
import tempfile

here = os.path.dirname(os.path.abspath(__file__))
source = open(os.path.join(here, "..", "build_content.py"), encoding="utf-8").read()
tree = ast.parse(source).body
taken = {n.name: ast.get_source_segment(source, n) for n in tree if isinstance(n, ast.FunctionDef)}
room = {"_battle_text": lambda name: open(os.path.join(here, "..", "..", "Source", "TheaterCommand", "Battle", name), encoding="utf-8").read()}
for n in tree:
    if isinstance(n, ast.Assign) and getattr(n.targets[0], "id", "").startswith("SEA_UNDER_"):
        exec(ast.get_source_segment(source, n), room)
for name in ("_sea_ink", "_sea_under_text"):
    exec(taken[name], room)
text = room["_sea_under_text"]()
glue = text[text.index("(the glue"):]
numbers, pictures = room["SEA_UNDER_NUMBERS"], room["SEA_UNDER_PICTURES"]
more = [("float3", "ToEye"), ("float4", "SeaDepth"), ("float4", "SeaPaint"), ("float4", "SeaFacing"), ("float4", "SeaRough")]
maker = taken["build_sea_under"]
for name in [n for _, n in more] + list(numbers) + list(pictures):
    assert re.search(rf"\b{name}\b", glue), f"the glue never uses {name}"
for _, name in more:
    assert f'"{name}"' in maker, f"build_sea_under does not wire {name}"
# (the numbers that the game sets are these, by name: Battle/SeaUnderLook.cpp)
look = room["_battle_text"]("SeaUnderLook.cpp")
for name in list(numbers) + list(pictures):
    plain = re.sub(r"\d[ab]?$", "", name)
    assert f'TEXT("{name}")' in look or f'TEXT("{plain}%d' in look, f"SeaUnderLook.cpp never sets {name}"

body = "struct FPoint { float4 SvPosition; };\ncbuffer Given : register(b0) { " + " ".join(f"float4 G{n};" for n in numbers) + " }\n"
body += "".join(f"Texture2D T{n} : register(t{k}); SamplerState S{n} : register(s{k});\n" for k, n in enumerate(pictures))
args = ["FPoint Parameters"] + [f"{t} {n}" for t, n in more] + [f"float4 {n}" for n in numbers] + [f"Texture2D {n}, SamplerState {n}Sampler" for n in pictures]
body += "float3 Custom(" + ", ".join(args) + ")\n{\n" + text + "\n}\n"
body += "void main(float4 Place : SV_Position, float3 ToEye : TEXCOORD0, float4 SeaDepth : TEXCOORD1, float4 SeaPaint : TEXCOORD2, float4 SeaFacing : TEXCOORD3, float4 SeaRough : TEXCOORD4, out float4 A : SV_Target0)\n"
body += "{ FPoint P; P.SvPosition = Place; A = float4(Custom(P, " + ", ".join([n for _, n in more] + ["G" + n for n in numbers] + [f"T{n}, S{n}" for n in pictures]) + "), 1); }\n"
with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "sea-under.hlsl")
    open(path, "w").write(body)
    ran = subprocess.run([sys.argv[1], "-T", "ps_6_0", "-E", "main", "-HV", "2021", "-WX", path, "-Fc", path + ".txt"], capture_output=True, text=True)
    print("the water from below:", "FAILED" if ran.returncode else "compiled", (ran.stdout + ran.stderr).strip()[:4000])
    if not ran.returncode:
        made = open(path + ".txt").read()
        print("  texture reads in the text:", len(re.findall(r"call %dx\.types\.ResRet\.f32 @dx\.op\.sample", made)), " instructions:", len(re.findall(r"^  ", made, re.M)))
sys.exit(1 if ran.returncode else 0)
