#!/usr/bin/env python3
"""M_LandWall's text (Battle/LandWallInk.inl and its glue) compiled as the shader it becomes, no Unreal needed: as
track_chip_check.py does M_LandTracks'. The functions of Tools/build_content.py that make it are taken out, their text wrapped
as the engine wraps a Custom node's, and a shader compiler asked: glslang's (Ubuntu's glslang-tools) or Microsoft's, dxc.

    python3 Tools/land_field/wall_chip_check.py [glslangValidator or the dxc program]     (from unreal/TheaterCommand)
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
exec(taken["_shader_words"], room)
exec(taken["_land_wall_text"], room)
text = room["_land_wall_text"]()

# (what wall_work wires to it: read from its own text, so that a pin forgotten there fails here)
glue = taken["wall_work"]
glue = glue[glue.index("wires = {"):glue.index("made = custom(")]
pins = re.findall(r'"(\w+)": (?:\(?colour|plain_metres|eye_relative|outward|\(?vector)', glue)
pictures = re.findall(r'\("(\w+)", land_texture\("T_\w+"\)\)', glue)
kinds = {"LwWhere": "float3", "LwEye": "float3", "LwFacing": "float3", "LwCode": "float", "LwOwn": "float3", "WallHow": "float4"}
assert pins == list(kinds) and pictures == ["Stone", "Daub"], f"wall_work's pins are not where this looks for them: {pins} {pictures}"
outs = re.findall(r'\("(Lw\w+)", O\.CMOT_(FLOAT\d)\)', taken["wall_work"])
assert outs == [("LwLean", "FLOAT3"), ("LwDull", "FLOAT1")], outs
args = ", ".join(f"{k} {n}" for n, k in kinds.items()) + ", " + ", ".join(f"Texture2D {n}, SamplerState {n}Sampler" for n in pictures) + ", inout float3 LwLean, inout float LwDull"
call = "Where, Eye, Facing, Paint.w, Paint.xyz, GHow, " + ", ".join(f"T{n}, S{n}" for n in pictures) + ", Lean, Dull"
shader = "struct FView { float MaterialTextureMipBias; };\ncbuffer Given : register(b0) { FView View; float4 GHow; }\n"
shader += "".join(f"Texture2D T{n} : register(t{i}); SamplerState S{n} : register(s{i});\n" for i, n in enumerate(pictures))
compiler = sys.argv[1] if len(sys.argv) > 1 else "glslangValidator"
# (for glslang the struct stands before the function: see track_chip_check.py)
before, text = ("", text) if "dxc" in os.path.basename(compiler) else text.split("// (the glue:", 1)
shader += f"""{before}
float3 Custom({args})
{{
// {text}
}}
float4 main(float4 Place : SV_Position, float3 Where : TEXCOORD0, float3 Eye : TEXCOORD1, float3 Facing : TEXCOORD2, float4 Paint : COLOR0) : SV_Target0
{{
	float3 Lean = 0.0f;
	float Dull = 0.0f;
	float3 Own = Custom({call});
	return float4(Own, Lean.x + Lean.y + Lean.z + Dull);
}}
"""

with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "walls.hlsl")
    open(path, "w").write(shader)
    if "dxc" in os.path.basename(compiler):
        asked = [compiler, "-T", "ps_6_0", "-E", "main", "-HV", "2021", "-WX", path, "-Fc", path + ".txt"]
    else:
        asked = [compiler, "-D", "-V", "-S", "frag", "-e", "main", "-H", "-o", path + ".spv", path]
    ran = subprocess.run(asked, capture_output=True, text=True)
    said = ran.stdout + ran.stderr
    if ran.returncode:
        print("M_LandWall: NOT compiled\n" + said[:4000])
        sys.exit(1)
    made = open(path + ".txt").read() if os.path.isfile(path + ".txt") else said
    print(f"M_LandWall compiled: {len(re.findall(r'ImageSample|dx.op.sample', made))} picture reads")
