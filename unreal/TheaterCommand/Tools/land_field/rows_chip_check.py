#!/usr/bin/env python3
"""M_LandFields' two texts and M_LandFieldsWet's third (Battle/LandRowsChip.inl and their glue; M_LandFieldTracks' first besides) compiled as the shaders they
become, no Unreal needed: the functions of Tools/build_content.py that make them are taken out, each text wrapped as the engine
wraps a Custom node's, and a shader compiler asked: glslang's (Ubuntu's glslang-tools) or Microsoft's own, dxc.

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
exec(taken["_land_ground_text"], room)
exec(taken["_land_rows_text"], room)
exec(taken["_land_wet_text"], room)
compiler = sys.argv[1] if len(sys.argv) > 1 else "glslangValidator"
microsofts = "dxc" in os.path.basename(compiler)

# (what build_land_surface wires to them: read from its own text, so that a pin forgotten there fails here)
glue = taken["build_land_surface"]
part = lambda start, end: glue[glue.index(start):glue.index(end)]
wired = {"grounds": re.findall(r'"(L[rg]\w+)": ', part("grounds = {", 'land = custom(m, ')), "pins": re.findall(r'"(Lr\w+)": ', part("pins = {", "custom(m, -1500, 2500"))}
given_back = re.findall(r'\("(Lg\w+)", O\.CMOT_FLOAT(\d)\)', part("land = custom(m, ", "paint = land"))
wired["waters"] = re.findall(r'"(L[rg]\w+|We\w+)": ', part("waters = {", "water = custom(m, "))
shone = re.findall(r'\("(We\w+)", O\.CMOT_FLOAT(\d)\)', part("water = custom(m, ", 'to_property(water, "", '))
assert len(wired["waters"]) == 18 and len(shone) == 3, f"the wet ground's pins are not where this looks for them: {wired['waters']}, {shone}"
assert len(wired["grounds"]) == 15 and len(wired["pins"]) == 14 and len(given_back) == 6, f"build_land_surface's pins are not where this looks for them: {wired}, {given_back}"
width = {"LrWhere": 2, "LgFine": 2, "LgLit": 2, "LgOwn": 3, "LrPlace": 3, "LrSize": 3, "LrHow": 3, "LgUnder": 4, "LgHow": 4, "WePaint": 3, "WeFacing": 3, "WeEye": 3, "WetHow": 4, "WetLow": 4, "WetHigh": 4, **{name: int(n) for name, n in given_back + shone}}
pictures = {"LrMap", "LrRows", "LrSward", "LgPaint", "LgOver"}


def kind_of(name):
    n = width.get(name, 1)
    return "Texture2D" if name in pictures else f"float{n}" if n > 1 else "float"


def compiled(what, text, pins, back):
    """The text as a Custom node's: its pins its inputs, back what it hands back besides its own value."""
    given = [(name, kind_of(name)) for name in pins]
    args = ", ".join([f"Texture2D {n}, SamplerState {n}Sampler" if k == "Texture2D" else f"{k} {n}" for n, k in given] + [f"out {kind_of(n)} {n}" for n in back])
    call = ", ".join([f"T{n}, S{n}" if k == "Texture2D" else f"G{n}" if n != "LrWhere" else "Where" for n, k in given] + [f"O{n}" for n in back])
    shader = "struct FView { float MaterialTextureMipBias; };\ncbuffer Given : register(b0) { FView View; " + " ".join(f"{k} G{n};" for n, k in given if k != "Texture2D") + " }\n"
    shader += "".join(f"Texture2D T{n} : register(t{i}); SamplerState S{n} : register(s{i});\n" for i, (n, k) in enumerate(given) if k == "Texture2D")
    # (glslang takes the calls after a struct made inside a function for calls by the struct's own last function, and finds it
    # calls itself: for it the struct stands before the function. dxc, which the engine asks, has it where the engine puts it)
    before, text = ("", text) if microsofts else text.split("// (the glue:", 1)
    kept = " ".join(f"{kind_of(n)} O{n};" for n in back)
    seen = " + ".join(["Own"] + [f"O{n}{'.xyz' if width.get(n, 1) > 3 else '.xyx' if width.get(n, 1) == 2 else ''}" for n in back])
    shader += f"{before}\nfloat3 Custom({args})\n{{\n// {text}\n}}\nfloat4 main(float4 Place : SV_Position, float2 Where : TEXCOORD0) : SV_Target0 {{ {kept} float3 Own = Custom({call}); return float4({seen}, 1.0f); }}\n"
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "rows.hlsl")
        open(path, "w").write(shader)
        if microsofts:
            asked = [compiler, "-T", "ps_6_0", "-E", "main", "-HV", "2021", "-WX", path, "-Fc", path + ".txt"]
        else:
            asked = [compiler, "-D", "-V", "-S", "frag", "-e", "main", "-H", "-o", path + ".spv", path]
        ran = subprocess.run(asked, capture_output=True, text=True)
        said = ran.stdout + ran.stderr
        if ran.returncode:
            print(f"{what}: NOT compiled\n" + said[:4000])
            sys.exit(1)
        made = open(path + ".txt").read() if os.path.isfile(path + ".txt") else said
        reads, loads = len(re.findall(r"ImageSample|dx\.op\.sample", made)), len(re.findall(r"ImageFetch|dx\.op\.textureLoad", made))
        print(f"{what} compiled: {reads} picture read{'s' if reads != 1 else ''}, {loads} points of the map")


for tracks in (False, True):
    compiled("M_LandFieldTracks' ground" if tracks else "M_LandFields' ground", room["_land_ground_text"](tracks), wired["grounds"], [name for name, _ in given_back])
compiled("M_LandFields' rows", room["_land_rows_text"](), wired["pins"], [])
compiled("M_LandFieldsWet's water", room["_land_wet_text"](), wired["waters"], [name for name, _ in shone])
