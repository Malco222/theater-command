#!/usr/bin/env python3
"""Cuts the laying of the map's rivers, bridges and railways out of the game's own sources, for land_proof.cpp to build and
run without the engine: cut.py <TheaterCommand folder> <out folder> <the stand-in headers>. The headers are copied into the out
folder with the few things added that this code asks for beyond the painter's. A piece that is not found, or found twice, is a fault;
the pieces of tc.Speed.LandOnce and tc.Speed.LandQuick are left out where the sources do not have them yet (HAS_LAND)."""
import os
import shutil
import sys

root, out, shim = sys.argv[1] + "/Source/TheaterCommand/Campaign/", sys.argv[2], sys.argv[3]
read = lambda name: open(root + name).read()
header, source, bridges, view = read("CampaignMapActor.h"), read("CampaignMapActor.cpp"), read("CampaignBridges.cpp"), read("CampaignView.h")


def between(text, start, end):
    if text.count(start) != 1:
        sys.exit(f"cut.py: {text.count(start)} times, not once: {start}")
    a = text.index(start)
    return text[a:text.index(end, a + len(start)) + len(end)]


def function(head, text=source):
    return between(text, head, "\n}\n")


has_land = "tc.Speed.LandQuick" in source
# (release 2, tc.Map.RiverMouths, 25 December 2026: off here, as the courses were before, so that the layings can be held against the
# sources from before; Tools/river_mouths tries it on)
mouths = root + "CampaignRiverMouths.cpp"
carried = open(mouths).read() if os.path.exists(mouths) else ""
if carried:
    carried = carried[carried.index("namespace\n{"):]
    assert carried.count('TEXT("tc.Map.RiverMouths"), 1,') == 1
    carried = carried.replace('TEXT("tc.Map.RiverMouths"), 1,', 'TEXT("tc.Map.RiverMouths"), 0,')
write = lambda name, *parts: open(f"{out}/{name}", "w").write("\n".join(parts) + "\n")
write("land_structs.inc", "#define HAS_LAND" if has_land else "",
      between(view, "struct FLandRiver\n", "\n};\n"), between(view, "struct FLandCrossing\n", "\n};\n"),
      between(view, "struct FLandRail\n", "\n};\n"), between(view, "struct FLandFeatures\n", "\n};\n"))
write("land_members.inc", between(header, "\tstruct FRiverCut\n", "\n\t};\n"), between(header, "\tstruct FDrawnBridge\n", "\n\t};\n"),
      between(header, "\tstruct FTownKeepOff\n", "\n\t};\n"))
write("land_buffers.inc", between(source, "struct FCampaignMeshBuffers\n", "\n};\n"))
write("land_functions.inc",
      between(source, "\tFLinearColor FromHex(const TCHAR* Hex)\n", "\n\t}\n"),
      *([between(source, "\tTAutoConsoleVariable<int32> CVarLandOnce(", ";\n"), between(source, "\tTAutoConsoleVariable<int32> CVarLandQuick(", ";\n"),
         between(source, "\tbool SameLand(const FLandFeatures& One", "\n\t}\n")] if has_land else []),
      *(["#define HAS_MOUTHS", carried] if carried else []),
      function("FVector ACampaignMapActor::MapToWorld("),
      function("double ACampaignMapActor::WrapX("),
      function("float ACampaignMapActor::GroundAt(double"),
      function("float ACampaignMapActor::GroundBeyond("),
      function("const ACampaignMapActor::FFineSheet* ACampaignMapActor::FineSheetAt("),
      function("FVector ACampaignMapActor::SurfacePointOver("),
      between(source, "\tFVector HazeOnRivers(bool bNight)\n", "\n\t}\n"),
      between(source, "\tFLinearColor RiverDayTint()\n", "\n\t}\n"),
      function("float ACampaignMapActor::SnowLying("),
      function("float ACampaignMapActor::RiverFrozen("),
      function("void ACampaignMapActor::RiverCutInks("),
      function("bool ACampaignMapActor::TurnRivers()"),
      *([function("bool ACampaignMapActor::KeepRivers()")] if has_land else []),
      function("void ACampaignMapActor::BuildWaterways()"),
      function("bool ACampaignMapActor::RecolourRivers()"),
      # (tc.Speed.RestSpread, 26 December 2026: TurnRivers paints them by way of this, at once where no month is laid in parts)
      *([function("bool ACampaignMapActor::RecolourRiversOrOwe()")] if "RecolourRiversOrOwe" in source else []),
      function("void ACampaignMapActor::BuildRailways()"),
      between(source, "\tdouble FirstTownRadius(const FCampaignRegion& Region)\n", "\n\t}\n"),
      function("double ACampaignMapActor::TownSpread("),
      function("double ACampaignMapActor::TownRadius("),
      function("void ACampaignMapActor::SetLand("),
      function("void ACampaignMapActor::SeatBridges(", bridges))

MORE = {
    "struct FString\n{\n": "\tbool Equals(const FString& O) const { return S == O.S; }\n",
    "struct FMath\n{\n": """\tstatic double FloorToDouble(double V) { return std::floor(V); }
	static int32 DivideAndRoundUp(int32 A, int32 B) { return (A + B - 1) / B; }
	static FVector ClosestPointOnSegment(const FVector& P, const FVector& A, const FVector& B) { const FVector Way = B - A, To = P - A; const double D1 = To | Way; if (D1 <= 0) return A; const double D2 = Way | Way; if (D2 <= D1) return B; return A + Way * (D1 / D2); }
	static double PointDistToSegment(const FVector& P, const FVector& A, const FVector& B) { return (P - ClosestPointOnSegment(P, A, B)).Size(); }
""",
    "	bool operator==(const TArray& O) const { return D == O.D; }\n": """	void RemoveAtSwap(int32 I) { if (I != Num() - 1) D[I] = std::move(D.back()); D.pop_back(); }
	template <class P> int32 RemoveAll(const P& Gone) { const size_t Was = D.size(); D.erase(std::remove_if(D.begin(), D.end(), Gone), D.end()); return (int32)(Was - D.size()); }
""",
    "template <class K> struct TSet\n{\n": "\tbool Includes(const TSet& O) const { for (const K& V : O.D) if (!D.count(V)) return false; return true; }\n",
    "TVec3(R A, R B, R C) : X(A), Y(B), Z(C) {}": " TVec3(const TVec2<double>& A, R C) : X((R)A.X), Y((R)A.Y), Z(C) {} TVec3 operator^(const TVec3& O) const { return CrossProduct(*this, O); } TVec3 GetSafeNormal2D() const { R L = std::sqrt(X * X + Y * Y); return L > 1e-4 ? TVec3(X / L, Y / L, 0) : TVec3(0, 0, 0); }",
    "#define UE_DOUBLE_PI 3.14159265358979323846\n": "#define UE_DOUBLE_TWO_PI 6.283185307179586476925286766559\n#define ECVF_Default 0\n",
    "inline uint32 GetTypeHash(int32 V) { return (uint32)V; }": " inline uint32 GetTypeHash(const FString& V) { uint32 H = 2166136261u; for (char C : V.S) H = (H ^ (uint32)tolower(C)) * 16777619u; return H; }",
}
shutil.copytree(shim, out + "/shim", dirs_exist_ok=True)
core = open(out + "/shim/CoreMinimal.h").read()
for at, more in MORE.items():
    if core.count(at) != 1:
        sys.exit(f"cut.py: the stand-in has {core.count(at)} times, not once: {at}")
    core = core.replace(at, at + more)
open(out + "/shim/CoreMinimal.h", "w").write(core)
variable = open(out + "/shim/HAL/IConsoleManager.h").read()
open(out + "/shim/HAL/IConsoleManager.h", "w").write(variable.replace("const TCHAR*) : V(D)", "const TCHAR*, int = 0) : V(D)"))
