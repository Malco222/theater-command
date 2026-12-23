#!/usr/bin/env python3
"""M_FleetSea's two texts compiled as the shaders they become (no Unreal needed): the functions of Tools/build_content.py that
make them are taken out of it, their texts wrapped as the engine wraps a Custom node's, and Microsoft's own compiler asked.

    python3 Tools/fleet_sea/chip_check.py <the dxc program>     (from unreal/TheaterCommand; dxc's Linux build is on its GitHub page)
"""
import ast
import os
import re
import subprocess
import sys
import tempfile

here = os.path.dirname(os.path.abspath(__file__))
source = open(os.path.join(here, "..", "build_content.py"), encoding="utf-8").read()
taken = {n.name: ast.get_source_segment(source, n) for n in ast.parse(source).body if isinstance(n, ast.FunctionDef)}
room = {"_battle_text": lambda name: open(os.path.join(here, "..", "..", "Source", "TheaterCommand", "Battle", name), encoding="utf-8").read()}
exec(taken["_fleet_sea_texts"], room)
points, pixels = room["_fleet_sea_texts"]()

# (what build_fleet_sea wires to each: read from its own text, so that a pin forgotten there fails here)
glue = taken["build_fleet_sea"]
wired = re.findall(r"pins\.update\(\{n: (number|given)\(n\) for n in \(([^)]*)\)\}\)", glue)
assert len(wired) == 4, "build_fleet_sea's pins are not where this looks for them"
names = [[n.strip().strip('"') for n in found.split(",")] for _, found in wired]


def shader(kind, text, numbers, textures, more_in, more_out, entry):
    args = [f"{t} {n}" for t, n in more_in] + [f"float4 {n}" for n in numbers] + [f"Texture2D {n}, SamplerState {n}Sampler" for n in textures] + [f"inout {t} {n}" for t, n in more_out]
    body = "cbuffer Given : register(b0) { " + " ".join(f"float4 G{n};" for n in numbers) + " }\n"
    body += "".join(f"Texture2D T{n} : register(t{k}); SamplerState S{n} : register(s{k});\n" for k, n in enumerate(textures))
    body += f"float3 Custom(" + ", ".join(args) + ")\n{\n" + text + "\n}\n"
    call = "Custom(" + ", ".join([n for _, n in more_in] + ["G" + n for n in numbers] + [f"T{n}, S{n}" for n in textures] + [n for _, n in more_out]) + ")"
    return body + entry(call)


vertex = shader("vs", points, names[0], names[1], [("float2", "SeaRaw")], [("float4", "SeaPlaces"), ("float", "SeaUp")], lambda call: f"""
void main(float2 SeaRaw : TEXCOORD0, out float4 Place : SV_Position, out float4 SeaPlaces : TEXCOORD0, out float SeaUp : TEXCOORD1)
{{ SeaPlaces = 0; SeaUp = 0; Place = float4({call}, 1); }}
""")
pixel = shader("ps", pixels, names[2], names[3], [("float4", "SeaPlaces"), ("float", "SeaUp")], [("float3", "SeaLight"), ("float3", "SeaNormal"), ("float3", "SeaRest")], lambda call: f"""
void main(float4 Place : SV_Position, float4 SeaPlaces : TEXCOORD0, float SeaUp : TEXCOORD1, out float4 A : SV_Target0, out float4 B : SV_Target1, out float4 C : SV_Target2, out float4 D : SV_Target3)
{{ float3 SeaLight = 0, SeaNormal = 0, SeaRest = 0; A = float4({call}, 0); B = float4(SeaLight, 0); C = float4(SeaNormal, 0); D = float4(SeaRest, 0); }}
""")
bad = 0
with tempfile.TemporaryDirectory() as folder:
    for kind, text in (("vs_6_0", vertex), ("ps_6_0", pixel)):
        path = os.path.join(folder, kind + ".hlsl")
        open(path, "w").write(text)
        ran = subprocess.run([sys.argv[1], "-T", kind, "-E", "main", "-HV", "2021", "-WX", path, "-Fc", path + ".txt"], capture_output=True, text=True)
        said = (ran.stdout + ran.stderr).strip()
        print(kind, "FAILED" if ran.returncode else "compiled", said[:3000])
        bad += ran.returncode != 0
        if not ran.returncode:
            made = open(path + ".txt").read()
            print("  texture reads:", len(re.findall(r"call %dx\.types\.ResRet\.f32 @dx\.op\.sample", made)), " instructions:", len(re.findall(r"^  ", made, re.M)))
sys.exit(1 if bad else 0)
