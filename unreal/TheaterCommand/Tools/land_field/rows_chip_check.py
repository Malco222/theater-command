#!/usr/bin/env python3
"""M_LandFields' text (Battle/LandRowsChip.inl and its glue) compiled as the shader it becomes, no Unreal needed: the function of
Tools/build_content.py that makes it is taken out, its text wrapped as the engine wraps a Custom node's, and a shader
compiler asked: glslang's (Ubuntu's glslang-tools) or Microsoft's own, dxc.

    python3 Tools/land_field/rows_chip_check.py [glslangValidator or the dxc program]     (from unreal/TheaterCommand)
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
exec(taken["_land_rows_text"], room)
text = room["_land_rows_text"]()

# (what build_land_surface wires to it: read from its own text, so that a pin forgotten there fails here)
glue = taken["build_land_surface"]
pins = re.findall(r'"(Lr\w+)": (\w+)\(?', glue[glue.index("pins = {"):glue.index('custom(m, -1500, 2500')])
kinds = {"plain": "float2", "mask": "float", "level": "float", "vector": "float3", "scalar": "float", "depth": "float", "wear": "float", "node": "Texture2D"}
assert len(pins) == 13, f"build_land_surface's pins are not where this looks for them: {pins}"
given = [(name, kinds[of]) for name, of in pins]
args = ", ".join(f"Texture2D {n}, SamplerState {n}Sampler" if k == "Texture2D" else f"{k} {n}" for n, k in given)
call = ", ".join(f"T{n}, S{n}" if k == "Texture2D" else f"G{n}" if n != "LrWhere" else "Where" for n, k in given)
shader = "struct FView { float MaterialTextureMipBias; };\ncbuffer Given : register(b0) { FView View; " + " ".join(f"{k} G{n};" for n, k in given if k != "Texture2D") + " }\n"
shader += "".join(f"Texture2D T{n} : register(t{i}); SamplerState S{n} : register(s{i});\n" for i, (n, k) in enumerate(given) if k == "Texture2D")
compiler = sys.argv[1] if len(sys.argv) > 1 else "glslangValidator"
# (glslang takes the calls after a struct made inside a function for calls by the struct's own last function, and finds it
# calls itself: for it the struct stands before the function. dxc, which the engine asks, has it where the engine puts it)
before, text = ("", text) if "dxc" in os.path.basename(compiler) else text.split("// (the glue:", 1)
shader += f"{before}\nfloat3 Custom({args})\n{{\n// {text}\n}}\nfloat4 main(float4 Place : SV_Position, float2 Where : TEXCOORD0) : SV_Target0 {{ return float4(Custom({call}), 1.0f); }}\n"

with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "rows.hlsl")
    open(path, "w").write(shader)
    if "dxc" in os.path.basename(compiler):
        asked = [compiler, "-T", "ps_6_0", "-E", "main", "-HV", "2021", "-WX", path, "-Fc", path + ".txt"]
    else:
        asked = [compiler, "-D", "-V", "-S", "frag", "-e", "main", "-H", "-o", path + ".spv", path]
    ran = subprocess.run(asked, capture_output=True, text=True)
    said = ran.stdout + ran.stderr
    if ran.returncode:
        print("M_LandFields' rows: NOT compiled\n" + said[:4000])
        sys.exit(1)
    made = open(path + ".txt").read() if os.path.isfile(path + ".txt") else said
    reads, loads = len(re.findall(r"ImageSample|dx\.op\.sample", made)), len(re.findall(r"ImageFetch|dx\.op\.textureLoad", made))
    print(f"M_LandFields' rows compiled: {reads} picture read{'s' if reads != 1 else ''}, {loads} points of the map")
