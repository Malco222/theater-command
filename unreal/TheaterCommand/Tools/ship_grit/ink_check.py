#!/usr/bin/env python3
"""M_ShipSteel's text as the material gets it, compiled in the cloud: the function of Tools/build_content.py that makes it is
taken out of it, its text put in a C++ function of the pins that build_ship_steel wires, and built with stand-ins for the
shader's words (chip.h). It says that no name is missing, misspelled or handed the wrong thing; not that a shader compiler
takes every word of it, which the Unreal build says.

    python3 -B Tools/ship_grit/ink_check.py <a folder to build in> [the compiler, g++ by itself]     (from anywhere)
"""
import ast
import os
import re
import subprocess
import sys

here = os.path.dirname(os.path.abspath(__file__))
source = open(os.path.join(here, "..", "build_content.py"), encoding="utf-8").read()
taken = {n.name: ast.get_source_segment(source, n) for n in ast.parse(source).body if isinstance(n, ast.FunctionDef)}
battle = os.path.join(here, "..", "..", "Source", "TheaterCommand", "Battle")
scars = int(re.search(r"^SHIP_SCARS = (\d+)", source, re.M).group(1))
most = int(re.search(r"Most = (\d+);", open(os.path.join(battle, "ShipScarCore.h"), encoding="utf-8").read()).group(1))
assert scars == most, f"the material takes {scars} marks and Battle/ShipScarCore.h hands it {most}"
room = {"_battle_text": lambda name: open(os.path.join(battle, name), encoding="utf-8").read(), "SHIP_SCARS": scars}
exec(taken["_ship_steel_text"], room)
text = room["_ship_steel_text"]()

# (what each pin is handed: read from build_ship_steel's own words, so that one forgotten there fails here)
build = taken["build_ship_steel"]
kinds = {"SgMesh": "float4", "SgPlace": "float3", "SgFacing": "float3", "SgWhere": "float3", "SgMark": "float2", "SgHer": "float", "SgStrong": "float", "SgUnits": "float", "SgPlates": "float4", "SgStrakes": "float4",
         "SgSeaSun": "float3", "SgSeaLong": "float", "SgNow": "float", "SgSeaLight": "float4", "SgSeaGlow": "float4"}
wired = set(re.findall(r'"(Sg\w+)":', build))
assert 'f"SgScar{k}": (vector(m, f"Scar_{k}", (0.0, 0.0, 0.0, -1.0)' in build and '"RGBA") for k in range(SHIP_SCARS)' in build, "build_ship_steel wires no marks, or none that are off by themselves"
handed = re.findall(r'\("(Steel\w+)", O\.CMOT_FLOAT3\)', build)
assert wired == set(kinds), f"build_ship_steel wires {sorted(wired)}, and this looks for {sorted(kinds)}"
kinds.update({f"SgScar{k}": "float4" for k in range(scars)})
assert sorted(handed) == ["SteelFacing", "SteelFinish", "SteelGlow"], f"build_ship_steel hands back {handed}"

program = f"""
#define SHIP_GRIT_WORDS_ONLY
#include "chip.h"
namespace Chip
{{
	#define out
	float3 Custom({", ".join(f"{t} {n}" for n, t in kinds.items())}, float3& SteelFacing, float3& SteelFinish, float3& SteelGlow)
	{{
{text}
	}}
	#undef out
}}
int main() {{ Chip::float3 A, B, C; return Chip::Custom({{}}, {{}}, {{}}, {{}}, {{}}, 0.0f, 1.0f, 100.0f, {{}}, {{}}, {{}}, 0.0f, 0.0f, {{}}, {{}}, {"{}, " * scars}A, B, C).x < 0.0f; }}
"""
folder = sys.argv[1]
os.makedirs(folder, exist_ok=True)
path = os.path.join(folder, "ink_check.cpp")
open(path, "w", encoding="utf-8").write(program)
ran = subprocess.run([sys.argv[2] if len(sys.argv) > 2 else "g++", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-Wno-unused-but-set-parameter", "-I" + here, "-I" + os.path.join(battle, ".."), path, "-o", os.path.join(folder, "ink_check")], capture_output=True, text=True)
print((ran.stdout + ran.stderr)[:4000] or "M_ShipSteel's text compiles with the pins it is given")
sys.exit(ran.returncode)
