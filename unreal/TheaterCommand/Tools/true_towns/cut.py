#!/usr/bin/env python3
"""Cuts the campaign map's towns out of the game's own CampaignMiniatures.h and .cpp, for town_test.cpp to build them with no
engine: cut.py <CampaignMiniatures.h> <CampaignMiniatures.cpp> <out folder>. A line that is not found is a fault, but for
those of the towns' paint (tc.Map.TrueTowns), which an older version of the two files has not got."""
import sys

header, source, out = open(sys.argv[1]).read(), open(sys.argv[2]).read(), sys.argv[3]
parts = open(sys.argv[1].replace("CampaignMiniatures.h", "CampaignMiniatureParts.h")).read()
painted = "void FMiniatureMesh::TrimQuad(" in source


def upto(text, start, end, whole=True):
    if text.count(start) != 1:
        sys.exit(f"cut.py: {text.count(start)} times, not once: {start}")
    a = text.index(start)
    b = text.index(end, a + len(start))
    return text[a:b + (len(end) if whole else 0)]


def declared(name):
    found = [line for line in header.split("\n") if line.startswith(f"\t{name}(")]
    if len(found) != 1:
        sys.exit(f"cut.py: {len(found)} times, not once: {name}")
    return found[0]


kinds = {"int32": ["Add"], "void": ["Face", "Quad", "Box", "Rod", "Pillar", "Ball", "Disc", "Slab", "House", "Fir", "Broadleaf", "Civic", "Township"]}
if painted:
    kinds["void"].insert(3, "TrimQuad")
    kinds["FLinearColor"] = ["Weathered", "Sooted"]
hull = upto(source, "\t/** The plan of a ship's hull, a unit long", "\n\t}\n")
placing = upto(parts, "\tstruct FPlacing\n", "\n\t};\n")
planks = upto(source, "\tconst FLinearColor DeckPlanks = ", "\n")
with open(f"{out}/town_members.inc", "w") as to:
    to.write(upto(header, "\tstruct FTownSite\n", "\n\t};\n"))
    if painted:
        to.write(upto(header, "\tenum class ETrim", "\tTArray<FTrimTree> TrimTrees;\n"))
    to.write("\n".join(declared(f"{kind} {name}") for kind, names in kinds.items() for name in names) + "\n")
with open(f"{out}/town_functions.inc", "w") as to:
    to.write("namespace\n{\n" + placing + hull + planks + "}\n")
    to.write("\n".join(upto(source, f"\n{kind} FMiniatureMesh::{name}(", "\n}\n") for kind, names in kinds.items() for name in names))
