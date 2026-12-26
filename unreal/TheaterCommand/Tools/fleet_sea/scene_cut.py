#!/usr/bin/env python3
"""The sea battle's own GatherWakes, LayFoam, LayOil, TakeSeaScars, LayRealSea and LightRealSea, cut out of Battle/SeaBattle.cpp for scene_test.cpp.

Tools/sea_waves/marks_extract.py does the cutting (each piece found exactly once, with a #line back to the game's file);
this asks it for the real water's pieces beside the ones they stand on.

Usage: python3 -I -B Tools/fleet_sea/scene_cut.py SRC OUT   (SRC: Source/TheaterCommand)
"""

import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sea_waves"))
import marks_extract  # noqa: E402

marks_extract.PART_LINES = [
    "static constexpr double WakeLife = ",
    "static constexpr int32 FireIds = ",
    "static constexpr int32 MostFoamRings = ",
]
marks_extract.PART_FUNCTIONS = [
    "static FVector2D Ahead(double HeadingDegrees)",
    "static double Hash01(double X)",
]
marks_extract.STRUCTS = ["struct FTrackLine", "struct FWakePoint", "struct FBreakUp", "struct FSeaFire"]
marks_extract.BODIES = [
    "FVector ASeaBattle::World(double X, double Y, double Z) const",
    "FVector ASeaBattle::BoardOf(const FVector& WorldAt) const",
    "void ASeaBattle::LayWakes()",
    "void ASeaBattle::SeeMenLand()",
    "void ASeaBattle::GatherWakes(",
    "SeaOil::Wind ASeaBattle::OilWind() const",
    "void ASeaBattle::LayOil()",
    "void ASeaBattle::LayFoam(",
    "void ASeaBattle::TakeSeaScars(",
    "void ASeaBattle::LayRealSea()",
    "void ASeaBattle::LightRealSea()",
]

if __name__ == "__main__":
    sys.exit(marks_extract.main())
