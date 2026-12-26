#!/usr/bin/env python3
"""The sea battle's own DrawMarks, LayFoam, LayFoamLean and SendFoam, cut out of Battle/SeaBattle.cpp for lean_foam_test.cpp.

Tools/sea_waves/marks_extract.py does the cutting (each piece found exactly once, with a #line back to the game's file), and
Tools/fleet_sea/scene_cut.py names what the foam and the oil stand on; this asks for DrawMarks and the lean way beside
them. A fourth file is written into OUT, lean_members.inc: the lean way's members as Battle/SeaBattle.h declares them.

Usage: python3 -I -B Tools/lean_foam/lean_cut.py SRC OUT   (SRC: Source/TheaterCommand)
"""

import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fleet_sea"))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sea_waves"))
import marks_extract  # noqa: E402

# (what DrawMarks calls and scene_cut leaves out: kept before scene_cut puts its own lists in their place)
FUNCTIONS, LINES = list(marks_extract.PART_FUNCTIONS), list(marks_extract.PART_LINES)
import scene_cut  # noqa: E402, F401

marks_extract.PART_FUNCTIONS += [each for each in FUNCTIONS if each not in marks_extract.PART_FUNCTIONS]
marks_extract.PART_LINES += [each for each in LINES if each not in marks_extract.PART_LINES]
marks_extract.BODIES += [
    "void ASeaBattle::DrawMarks()",
    "bool ASeaBattle::LayFoamLean(",
    "void ASeaBattle::SendFoam(",
]
MEMBERS = [
    "bool LayFoamLean(const SeaFoam::Look& By);",
    "void SendFoam(",
    "bool bFoamLean = false;",
    "SeaFoam::Pieces FoamPieces;",
    "SeaFoam::Pieces::Hands FoamHands;",
    "FSeaFoamCorners FoamCorners;",
    "std::vector<SeaFoam::Net> FoamNets;",
    "TArray<int32> FoamRest;",
    "TObjectPtr<USeaFoamMesh> Foam;",
]


def main():
    done = marks_extract.main()
    if done != 0:
        return done
    header = os.path.abspath(os.path.join(sys.argv[1], "Battle", "SeaBattle.h"))
    text = open(header, encoding="utf-8").read()
    try:
        members = [marks_extract.single(text, head, "SeaBattle.h") for head in MEMBERS]
    except marks_extract.Missing as e:
        print("lean_cut: the game's source no longer reads as this cuts it: %s" % e)
        return 1
    marks_extract.write(os.path.join(sys.argv[2], "lean_members.inc"), members, header)
    return 0


if __name__ == "__main__":
    sys.exit(main())
