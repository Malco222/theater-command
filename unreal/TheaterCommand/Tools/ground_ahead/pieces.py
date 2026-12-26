#!/usr/bin/env python3
"""Cuts out of a tree's CampaignMapActor.cpp the lines the table's ground is made by, word for word, for ahead_proof.cpp to compile.

    pieces.py <a tree's TheaterCommand folder> <folder to write in>

table.inc   BuildMap, from the data's loading to PaintGround
ground.inc  PaintGround, from its start to the picture of occupied ground
world.inc   BuildWorld, from the coarse sheet's shape to the last of its pictures
seam.inc    the seam's function, where it still stands in the actor's file (empty where it is in CampaignWorldJoin.h)
"""
import pathlib
import sys

tree, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
text = (tree / "Source/TheaterCommand/Campaign/CampaignMapActor.cpp").read_text(encoding="utf-8")


def cut(name, begin_at, first, last, tail=""):
    """The lines from the one that holds `first` to the one that holds `last`, both in, after `begin_at`."""
    at = text.index(begin_at)
    a = text.index(first, at)
    a = text.rindex("\n", 0, a) + 1
    b = text.index(last, a)
    b = text.index("\n", b) + 1
    (out / name).write_text(text[a:b] + tail, encoding="utf-8")
    print(f"{name}: {text[a:b].count(chr(10))} lines")


out.mkdir(parents=True, exist_ok=True)
at = "bool ACampaignMapActor::BuildMap()\n"
if "GroundAhead::Open(" in text:
    # (the block round the Open call, from its own brace)
    a = text.index("\tSkyAside.Reset();\n", text.index(at)) + len("\tSkyAside.Reset();\n")
    b = text.index("\tPaintGround();\n", a) + len("\tPaintGround();\n")
    (out / "table.inc").write_text(text[a:b], encoding="utf-8")
    print(f"table.inc: {text[a:b].count(chr(10))} lines")
else:
    cut("table.inc", at, "\tFString Error;", "\tPaintGround();")
cut("ground.inc", "void ACampaignMapActor::PaintGround()\n", "const double StartTime", 'LandMaterial->SetTextureParameterValue(TEXT("Occupied"), OccupiedPicture);', "\t}\n")
cut("world.inc", "void ACampaignMapActor::BuildWorld()\n", "// The land beyond today's map, on one coarse sheet", 'WorldSeaMaterial->SetTextureParameterValue(TEXT("Shore")')
seam = ""
if "void MeetAtSeam(" in text:
    a = text.rindex("namespace\n{\n", 0, text.index("void MeetAtSeam("))
    b = text.index("void ACampaignMapActor::BuildWorld()\n", a)
    seam = text[a:b]
(out / "seam.inc").write_text(seam, encoding="utf-8")
print(f"seam.inc: {seam.count(chr(10))} lines")
