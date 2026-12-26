#!/usr/bin/env python3
"""AAirStage's own sea, cut out of Battle/AirStage.cpp and .h for sea_laid_test.cpp: how it is laid (BuildSea), dressed (DressSea and
what it stands on) and shown. Tools/sea_waves/marks_extract.py does the cutting: each piece found exactly once, with a #line back to
the game's file. Three files are written into OUT: sea_parts.inc (StageParts'), sea_members.inc (AAirStage's members) and
sea_bodies.inc (its functions).

Usage: python3 -I -B Tools/plain_sea/sea_cut.py SRC OUT   (SRC: Source/TheaterCommand)
"""

import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sea_waves"))
import marks_extract  # noqa: E402

PART_LINES = ["static const FColor SeaPaint = "]
PART_FUNCTIONS = ["static FColor SeaPaintUnder(double SunElevationDegrees)"]
MEMBERS = [
    "TArray<FSeaSheet> SeaSheets;", "bool bSeaInBlocks = false;", "FVector SeaMiddle = ", "TArray<TWeakObjectPtr<UTheaterStillMesh>> SeaShallows;",
    "int32 SeaPlainNow = 0;", "bool bSeaInkTold = true;", "double SeaFadeEnd = 0.0;", "TObjectPtr<UMaterialInstanceDynamic> SeaPlainInk;",
    "TObjectPtr<UMaterialInstanceDynamic> SeaPlainFarInk;", "TObjectPtr<UMaterialInstanceDynamic> SeaInk;", "bool bSeaEye = false;", "FVector SeaEyeAt = ",
    "double SeaEyeLens = ", "void DressSea();", "void CopySeaInk();", "bool SeaMoves() const;", "bool SeaMirrors() const;", "void BuildSea();", "void ShowSea(bool bShown);",
    "void TearCaps(UTexture2D* Lace);", "void SeaSeenFrom(", "FVector2D ShoreAt(double East, double North) const;", "FVector2D BoardToStage(const FVector2D& Board) const;",
    "FVector BoardToLocal(const FVector2D& Board, double ZMetres) const;", "double HeadingToYaw(double BoardHeading) const;",
]
BODIES = [
    "FVector2D AAirStage::BoardToStage(const FVector2D& Board) const", "FVector AAirStage::BoardToLocal(const FVector2D& Board, double ZMetres) const",
    "double AAirStage::HeadingToYaw(double BoardHeading) const", "FVector2D AAirStage::ShoreAt(double East, double North) const", "void AAirStage::BuildSea()",
    "void AAirStage::ShowSea(bool bShown)", "bool AAirStage::SeaMoves() const", "bool AAirStage::SeaMirrors() const", "void AAirStage::SeaSeenFrom(", "void AAirStage::CopySeaInk()",
    "void AAirStage::DressSea()", "void AAirStage::TearCaps(UTexture2D* Lace)",
]


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    folder, out = os.path.join(sys.argv[1], "Battle"), sys.argv[2]
    os.makedirs(out, exist_ok=True)
    cpp_path, h_path = (os.path.abspath(os.path.join(folder, name)) for name in ("AirStage.cpp", "AirStage.h"))
    cpp, h = (open(path, encoding="utf-8").read() for path in (cpp_path, h_path))
    try:
        parts = [marks_extract.single(cpp, head, "AirStage.cpp") for head in PART_LINES] + [marks_extract.block(cpp, head, "AirStage.cpp") for head in PART_FUNCTIONS]
        members = [marks_extract.block(h, "struct FSeaSheet", "AirStage.h", ";")] + [marks_extract.single(h, head, "AirStage.h") for head in MEMBERS]
        bodies = [marks_extract.block(cpp, head, "AirStage.cpp") for head in BODIES]
    except marks_extract.Missing as e:
        print("sea_cut: the game's source no longer reads as this cuts it: %s" % e)
        return 1
    marks_extract.write(os.path.join(out, "sea_parts.inc"), parts, cpp_path)
    marks_extract.write(os.path.join(out, "sea_members.inc"), members, h_path)
    marks_extract.write(os.path.join(out, "sea_bodies.inc"), bodies, cpp_path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
