#!/usr/bin/env python3
"""M_LandTracks' text (Battle/LandTrackInk.inl and its glue) compiled as the shader it becomes, no Unreal needed: the function of
Tools/build_content.py that makes it is taken out, its text wrapped as the engine wraps a Custom node's, and a shader
compiler asked: glslang's (Ubuntu's glslang-tools) or Microsoft's own, dxc.

    python3 Tools/land_field/track_chip_check.py [glslangValidator or the dxc program]     (from unreal/TheaterCommand)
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
exec(taken["_land_track_text"], room)
text = room["_land_track_text"]()

# (what build_land_surface wires to it: read from its own text, so that a pin forgotten there fails here)
glue = taken["build_land_surface"]
glue = glue[glue.index("pictures = {"):glue.index("custom(m, -4200, -800")]
pictures = re.findall(r'\("(\w+)", "T_\w+"\)', glue)
pins = re.findall(r'"(\w+)": (?:\(?colour|paint|plain_metres|eye_relative|\(?vector|node)', glue)
kinds = {"LtWhere": "float2", "LtEye": "float3", "LtUv": "float2", "LtCode": "float", "LtGround": "float3", "TrackHow": "float4"}
assert pins == list(kinds) and pictures == ["Prints", "Torn"], f"build_land_surface's pins are not where this looks for them: {pins} {pictures}"
outs = re.findall(r'\("(Lt\w+)", O\.CMOT_(FLOAT\d)\)', taken["build_land_surface"])
assert outs == [("LtLean", "FLOAT2"), ("LtKeep", "FLOAT1")], outs
args = ", ".join(f"{k} {n}" for n, k in kinds.items()) + ", " + ", ".join(f"Texture2D {n}, SamplerState {n}Sampler" for n in pictures) + ", inout float2 LtLean, inout float LtKeep"
call = "Where, Eye, Uv, Paint.w, Paint.xyz, GHow, " + ", ".join(f"T{n}, S{n}" for n in pictures) + ", Lean, Keep"
shader = "struct FView { float MaterialTextureMipBias; };\ncbuffer Given : register(b0) { FView View; float4 GHow; }\n"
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
float4 main(float4 Place : SV_Position, float2 Where : TEXCOORD0, float2 Uv : TEXCOORD1, float3 Eye : TEXCOORD2, float4 Paint : COLOR0) : SV_Target0
{{
	float2 Lean = 0.0f;
	float Keep = 0.0f;
	float3 Own = Custom({call});
	clip(Keep - 0.12f);
	return float4(Own, Lean.x + Lean.y);
}}
"""

with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "tracks.hlsl")
    open(path, "w").write(shader)
    if "dxc" in os.path.basename(compiler):
        asked = [compiler, "-T", "ps_6_0", "-E", "main", "-HV", "2021", "-WX", path, "-Fc", path + ".txt"]
    else:
        asked = [compiler, "-D", "-V", "-S", "frag", "-e", "main", "-H", "-o", path + ".spv", path]
    ran = subprocess.run(asked, capture_output=True, text=True)
    said = ran.stdout + ran.stderr
    if ran.returncode:
        print("M_LandTracks: NOT compiled\n" + said[:4000])
        sys.exit(1)
    made = open(path + ".txt").read() if os.path.isfile(path + ".txt") else said
    print(f"M_LandTracks compiled: {len(re.findall(r'ImageSample|dx.op.sample', made))} picture reads")
