#!/usr/bin/env python3
"""M_LandRiver's text (Battle/LandRiverInk.inl and its glue) compiled as the shader it becomes, no Unreal needed: the function of
Tools/build_content.py that makes it is taken out, its text wrapped as the engine wraps a Custom node's, and a shader
compiler asked: glslang's (Ubuntu's glslang-tools) or Microsoft's own, dxc.

    python3 Tools/land_field/river_chip_check.py [glslangValidator or the dxc program]     (from unreal/TheaterCommand)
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
exec(taken["_land_river_text"], room)
text = room["_land_river_text"]()

# (what build_land_river wires to it: read from its own text, so that a pin forgotten there fails here)
glue = taken["build_land_river"]
numbers = re.findall(r'"(\w+)": \((?:-?[\d.]+, ){3}-?[\d.]+\)', glue)
pictures = re.findall(r'"(\w+)"', re.search(r'for k, name in enumerate\(\(((?:"\w+"(?:, )?)+)\)\)', glue).group(1))
assert len(numbers) == 12 and len(pictures) == 4, f"build_land_river's pins are not where this looks for them: {numbers} {pictures}"
outs = re.findall(r'\("(Rv\w+)", O\.CMOT_FLOAT3\)', glue)
assert outs == ["RvLight", "RvNormal", "RvRest"], outs
args = "float2 RvWhere, float3 RvEye, float4 RvSheet, float RvTime, float RvFar, " + ", ".join(f"float4 {n}" for n in numbers) + ", " + ", ".join(f"Texture2D {n}, SamplerState {n}Sampler" for n in pictures)
args += ", " + ", ".join(f"inout float3 {n}" for n in outs)
call = "Where, Eye, Sheet, GTime, Place.w * 0.01f, " + ", ".join(f"G{n}" for n in numbers) + ", " + ", ".join(f"T{n}, S{n}" for n in pictures) + ", A, B, C"
shader = "cbuffer Given : register(b0) { float GTime; " + " ".join(f"float4 G{n};" for n in numbers) + " }\n"
shader += "".join(f"Texture2D T{n} : register(t{i}); SamplerState S{n} : register(s{i});\n" for i, n in enumerate(pictures))
compiler = sys.argv[1] if len(sys.argv) > 1 else "glslangValidator"
# (glslang takes the calls after a struct made inside a function for calls by the struct's own last function, and finds it
# calls itself: for it the struct stands before the function. dxc, which the engine asks, has it where the engine puts it)
before, text = ("", text) if "dxc" in os.path.basename(compiler) else text.split("// (the glue:", 1)
shader += f"""{before}
float3 Custom({args})
{{
// {text}
}}
float4 main(float4 Place : SV_Position, float2 Where : TEXCOORD0, float3 Eye : TEXCOORD1, float4 Sheet : TEXCOORD2) : SV_Target0
{{
	float3 A = 0.0f, B = 0.0f, C = 0.0f;
	float3 Own = Custom({call});
	return float4(Own + A + B * 0.01f + C * 0.01f, 1.0f);
}}
"""

with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "river.hlsl")
    open(path, "w").write(shader)
    if "dxc" in os.path.basename(compiler):
        asked = [compiler, "-T", "ps_6_0", "-E", "main", "-HV", "2021", "-WX", path, "-Fc", path + ".txt"]
    else:
        asked = [compiler, "-D", "-V", "-S", "frag", "-e", "main", "-H", "-o", path + ".spv", path]
    ran = subprocess.run(asked, capture_output=True, text=True)
    said = ran.stdout + ran.stderr
    if ran.returncode:
        print("M_LandRiver: NOT compiled\n" + said[:4000])
        sys.exit(1)
    made = open(path + ".txt").read() if os.path.isfile(path + ".txt") else said
    reads = len(re.findall(r"ImageSample|dx\.op\.sample", made))
    print(f"M_LandRiver compiled: {reads} picture reads written down (the bank's 18 steps count as they stand in the text)")
