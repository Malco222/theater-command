#!/usr/bin/env python3
"""M_ShipSteel's text through a real shader compiler, without Unreal and without a Mac: glslang takes HLSL and says what a
shader compiler would say of it (Ubuntu's own packages: apt-get install glslang-tools spirv-tools). Then, where spirv-opt is
there too, how many sums each way of drawing a ship holds at the most: plain, plated, worn, scarred, lit by the sea. It is the whole text of
each, all branches together; a point of the picture far off or on no wall takes the short way out.

    python3 -B Tools/ship_plate/chip_check.py <a folder to build in>     (from anywhere)
"""
import ast
import os
import re
import shutil
import subprocess
import sys

here = os.path.dirname(os.path.abspath(__file__))
source = open(os.path.join(here, "..", "build_content.py"), encoding="utf-8").read()
taken = {n.name: ast.get_source_segment(source, n) for n in ast.parse(source).body if isinstance(n, ast.FunctionDef)}
battle = os.path.join(here, "..", "..", "Source", "TheaterCommand", "Battle")
scars = int(re.search(r"^SHIP_SCARS = (\d+)", source, re.M).group(1))
room = {"_battle_text": lambda name: open(os.path.join(battle, name), encoding="utf-8").read(), "SHIP_SCARS": scars}
exec(taken["_ship_steel_text"], room)
text = room["_ship_steel_text"]()
# (glslang takes a call after a struct that is declared inside a function for that struct calling itself, "recursion": the
# structs stand before the function here. Unreal's compilers take them inside it, as its Custom nodes always have them)
cut = text.index("// (the glue:")
structs, glue = text[:cut], text[cut:]
folder = sys.argv[1]
os.makedirs(folder, exist_ok=True)


def build(name, strong, plated, scarred, sealit=False):
    held = "".join(f"float4 S{k};" for k in range(scars))
    given = ",".join(f"Pa.S{k}" if scarred else "float4(0,0,0,-1)" for k in range(scars))
    program = f"""
struct In {{ float4 Pos:SV_POSITION; float4 Colour:COLOR0; float3 Place:TEXCOORD0; float3 Facing:TEXCOORD1; float3 Where:TEXCOORD2; float2 Mark:TEXCOORD3; }};
struct Pack {{ {held} float4 Plates; float4 Strakes; float4 SeaSun; float4 SeaLight; float4 SeaGlow; float Her; float Units; float SeaLong; float Now; }};
cbuffer Hers:register(b0) {{ Pack Pa; }};
{structs}
float3 Custom(float4 SgMesh,float3 SgPlace,float3 SgFacing,float3 SgWhere,float2 SgMark,float SgHer,float SgStrong,float SgUnits,float4 SgPlates,float4 SgStrakes,float3 SgSeaSun,float SgSeaLong,float SgNow,float4 SgSeaLight,float4 SgSeaGlow,{",".join(f"float4 SgScar{k}" for k in range(scars))},out float3 SteelFacing,out float3 SteelFinish,out float3 SteelGlow)
{{
{glue}
}}
struct Out {{ float4 A:SV_TARGET0; float4 B:SV_TARGET1; float4 C:SV_TARGET2; float4 D:SV_TARGET3; }};
Out main(In I)
{{
	float3 F; float3 E; float3 G; Out O;
	float4 Plates = Pa.Plates;
	{"" if plated else "Plates.x = 0.0;"}
	float3 C = Custom(I.Colour,I.Place,I.Facing,I.Where,I.Mark,Pa.Her,{strong},Pa.Units,Plates,Pa.Strakes,Pa.SeaSun.xyz,{"Pa.SeaLong" if sealit else "0.0"},Pa.Now,Pa.SeaLight,Pa.SeaGlow,{given},F,E,G);
	O.A=float4(C,1); O.B=float4(F,1); O.C=float4(E,1); O.D=float4(G,1); return O;
}}
"""
    path = os.path.join(folder, name)
    open(path + ".hlsl", "w", encoding="utf-8").write(program)
    ran = subprocess.run(["glslangValidator", "-D", "-V", "-S", "frag", "-e", "main", "-o", path + ".spv", path + ".hlsl"], capture_output=True, text=True)
    if ran.returncode:
        print(f"{name}: the shader compiler does not take it\n{ran.stdout[-3000:]}")
        sys.exit(1)
    if not (shutil.which("spirv-opt") and shutil.which("spirv-dis")):
        return None
    subprocess.run(["spirv-opt", "-O", "--loop-unroll", "-O", path + ".spv", "-o", path + ".o.spv"], check=True)
    said = subprocess.run(["spirv-dis", path + ".o.spv"], capture_output=True, text=True, check=True).stdout
    return len(re.findall(r"= Op(?:F(?!unction)\w+|ExtInst|Dot|VectorTimesScalar|DPd\w+|Select|I(?!mage)\w+|ConvertSToF)\b", said[said.index("OpFunction "):]))


counted = {name: build(name, *how) for name, how in {"plain": ("0.0", False, False), "plated": ("0.0", True, False), "worn": ("1.0", False, False), "scarred": ("0.0", False, True), "plated and scarred": ("0.0", True, True), "lit by the sea": ("0.0", False, False, True), "plated and lit by the sea": ("0.0", True, False, True)}.items()}
print("a shader compiler takes M_ShipSteel's text" + ("" if None in counted.values() else "; its sums: " + ", ".join(f"{name} {sums}" for name, sums in counted.items())))
if None not in counted.values() and counted["plated"] > 1400:
    print("the plating has grown past 1,400 sums")
    sys.exit(1)
if None not in counted.values() and counted["lit by the sea"] - counted["plain"] > 900:
    print("the sea's light has grown past 900 sums")
    sys.exit(1)
