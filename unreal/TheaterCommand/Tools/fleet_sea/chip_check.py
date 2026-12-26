#!/usr/bin/env python3
"""M_FleetSea's two texts, M_SeaFoam's, M_SeaOil's, M_HullWash's and that of M_StageSea's torn whitecaps compiled as the shaders they become (no Unreal needed): the functions of Tools/build_content.py that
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
for name in ("_sea_ink", "_fleet_sea_texts", "_sea_foam_texts", "_sea_oil_text", "_hull_wash_text"):
    exec(taken[name], room)
points, pixels = room["_fleet_sea_texts"]()
foam, caps = room["_sea_foam_texts"]()
oil = room["_sea_oil_text"]()
wash = room["_hull_wash_text"]()

# (what build_fleet_sea wires to each: read from its own text, so that a pin forgotten there fails here)
glue = taken["build_fleet_sea"]
wired = re.findall(r"pins\.update\(\{n: (number|given)\(n\) for n in \(([^)]*)\)\}\)", glue)
assert len(wired) == 4, "build_fleet_sea's pins are not where this looks for them"
names = [[n.strip().strip('"') for n in found.split(",")] for _, found in wired]


def shader(kind, text, numbers, textures, more_in, more_out, entry, back="float3"):
    args = [f"{t} {n}" for t, n in more_in] + [f"float4 {n}" for n in numbers] + [f"Texture2D {n}, SamplerState {n}Sampler" for n in textures] + [f"inout {t} {n}" for t, n in more_out]
    body = "cbuffer Given : register(b0) { " + " ".join(f"float4 G{n};" for n in numbers) + " }\n"
    body += "".join(f"Texture2D T{n} : register(t{k}); SamplerState S{n} : register(s{k});\n" for k, n in enumerate(textures))
    body += f"{back} Custom(" + ", ".join(args) + ")\n{\n" + text + "\n}\n"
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
# (the ships' foam, their oil, the water on their plating and the torn whitecaps: every pin named in the text's glue is wired, and nothing else)
for maker, text, pins in (("build_sea_foam", foam, ("FoamPlace", "FoamAside", "FoamMark", "FoamMuch", "FoamTold", "FoamWhite", "FoamSky", "FoamDeep", "Lace")),
                          ("build_sea_oil", oil, ("OilPlace", "OilMark", "OilMuch", "OilEye", "OilSun", "OilWind", "OilNow", "OilSky", "OilHigh", "OilGlare", "OilUnits", "OilSkyTilt", "OilBend", "OilFar", "OilSwellA", "OilSwellB", "OilChopA", "OilChopB", "OilRippleA", "OilRippleB", "Lace", "Ripples")),
                          ("build_hull_wash", wash, ("WashFlow", "WashPlate", "WashRan", "WashMark", "WashMuch", "WashTold", "WashWhite", "WashSky", "WashDeep", "Lace")), ("build_stage_sea", caps, ("CapPlace", "CapHead", "CapTail", "CapHow", "CapCrisp", "Lace"))):
    for pin in pins:
        assert f'"{pin}": ' in taken[maker] and pin in text, f"{maker} does not wire {pin}"
foam = shader("ps", foam, [], ["Lace"], [("float2", "FoamPlace"), ("float2", "FoamAside"), ("float3", "FoamMark"), ("float", "FoamMuch"), ("float2", "FoamTold"), ("float3", "FoamWhite"), ("float3", "FoamSky"), ("float3", "FoamDeep")], [("float", "FoamHid")], lambda call: f"""
void main(float4 Place : SV_Position, float2 FoamPlace : TEXCOORD0, float2 FoamTold : TEXCOORD1, float3 FoamWhite : TEXCOORD2, float3 FoamSky : TEXCOORD3, float3 FoamDeep : TEXCOORD4, float3 FoamMark : TEXCOORD5, float FoamMuch : TEXCOORD6, float2 FoamAside : TEXCOORD7, out float4 A : SV_Target0)
{{ float FoamHid = 0; float3 Light = {call}; A = float4(Light, FoamHid); }}
""")
oil = shader("ps", oil, ["OilSwellA", "OilSwellB", "OilChopA", "OilChopB", "OilRippleA", "OilRippleB"], ["Lace", "Ripples"], [("float2", "OilPlace"), ("float3", "OilMark"), ("float", "OilMuch"), ("float3", "OilEye"), ("float3", "OilSun"), ("float3", "OilWind"), ("float", "OilNow"), ("float3", "OilSky"), ("float3", "OilHigh"), ("float3", "OilGlare"), ("float", "OilUnits"), ("float2", "OilSkyTilt"), ("float2", "OilBend"), ("float2", "OilFar")], [("float", "OilHid")], lambda call: f"""
void main(float4 Place : SV_Position, float2 OilPlace : TEXCOORD0, float3 OilMark : TEXCOORD1, float OilMuch : TEXCOORD2, float3 OilEye : TEXCOORD3, float3 OilSun : TEXCOORD4, float3 OilWind : TEXCOORD5, float OilNow : TEXCOORD6, float3 OilSky : TEXCOORD7, float3 OilHigh : TEXCOORD8, float3 OilGlare : TEXCOORD9, float OilUnits : TEXCOORD10, float2 OilSkyTilt : TEXCOORD11, float2 OilBend : TEXCOORD12, float2 OilFar : TEXCOORD13, out float4 A : SV_Target0)
{{ float OilHid = 0; float3 Light = {call}; A = float4(Light, OilHid); }}
""")
wash = shader("ps", wash, [], ["Lace"], [("float2", "WashFlow"), ("float2", "WashPlate"), ("float", "WashRan"), ("float3", "WashMark"), ("float", "WashMuch"), ("float2", "WashTold"), ("float3", "WashWhite"), ("float3", "WashSky"), ("float3", "WashDeep")], [("float", "WashHid")], lambda call: f"""
void main(float4 Place : SV_Position, float2 WashFlow : TEXCOORD0, float2 WashTold : TEXCOORD1, float2 WashPlate : TEXCOORD2, float WashRan : TEXCOORD3, float3 WashMark : TEXCOORD4, float WashMuch : TEXCOORD5, float3 WashWhite : TEXCOORD6, float3 WashSky : TEXCOORD7, float3 WashDeep : TEXCOORD8, out float4 A : SV_Target0)
{{ float WashHid = 0; float3 Light = {call}; A = float4(Light, WashHid); }}
""")
caps = shader("ps", caps, [], ["Lace"], [("float2", "CapPlace"), ("float", "CapHead"), ("float", "CapTail"), ("float", "CapHow"), ("float", "CapCrisp")], [], lambda call: f"""
void main(float4 Place : SV_Position, float2 CapPlace : TEXCOORD0, float CapHead : TEXCOORD1, float CapTail : TEXCOORD2, float CapHow : TEXCOORD3, float CapCrisp : TEXCOORD4, out float4 A : SV_Target0)
{{ A = float4({call}, 0, 0); }}
""", "float2")
bad = 0
with tempfile.TemporaryDirectory() as folder:
    for name, kind, text in (("the sea's points", "vs_6_0", vertex), ("the sea's picture", "ps_6_0", pixel), ("the ships' foam", "ps_6_0", foam), ("the ships' oil", "ps_6_0", oil), ("the water on their plating", "ps_6_0", wash), ("the torn whitecaps", "ps_6_0", caps)):
        path = os.path.join(folder, name.replace(" ", "-").replace("'", "") + ".hlsl")
        open(path, "w").write(text)
        ran = subprocess.run([sys.argv[1], "-T", kind, "-E", "main", "-HV", "2021", "-WX", path, "-Fc", path + ".txt"], capture_output=True, text=True)
        said = (ran.stdout + ran.stderr).strip()
        print(name + ":", "FAILED" if ran.returncode else "compiled", said[:3000])
        bad += ran.returncode != 0
        if not ran.returncode:
            made = open(path + ".txt").read()
            print("  texture reads:", len(re.findall(r"call %dx\.types\.ResRet\.f32 @dx\.op\.sample", made)), " instructions:", len(re.findall(r"^  ", made, re.M)))
sys.exit(1 if bad else 0)
