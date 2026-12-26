#!/usr/bin/env python3
"""Cuts the building of the campaign map's towns out of the game's own sources, for towns_proof.cpp and town_side.cpp to build
and run without the engine: cut.py <TheaterCommand folder> <out folder> <Tools/true_towns>.
A piece that is not found, or found twice, is a fault; the pieces of tc.Speed.TownsChanged are left out where the sources do not
have them yet (HAS_TOWNS). The towns' own half (Township and its houses) is cut by Tools/true_towns/cut.py; this adds the lines
town_test.cpp stands them on, and checks that a town's site has no field the wire between the halves does not carry.
Where the sources have the quays along the shore (tc.Map.TrueQuays: a site's Berths, bQuayLow, QuayBack and Sea), the
quay's own seating and what it asks of the chart are cut too (HAS_QUAYS), so that the kit builds on both kinds of tree."""
import re
import sys

root, out, towns = sys.argv[1] + "/Source/TheaterCommand/Campaign/", sys.argv[2], sys.argv[3]
read = lambda name: open(root + name).read()
header, source, works, models = read("CampaignMapActor.h"), read("CampaignMapActor.cpp"), read("CampaignBigWorks.cpp"), read("CampaignMiniatures.h")
quayed = "Site.Berths" in source # (the map graphics thread's quays along the shore, 25 December 2026)
test = open(towns + "/town_test.cpp").read()


def between(text, start, end, whole=True):
    if text.count(start) != 1:
        sys.exit(f"cut.py: {text.count(start)} times, not once: {start}")
    a = text.index(start)
    b = text.index(end, a + len(start))
    return text[a:b + (len(end) if whole else 0)]


def function(head, text=source):
    return between(text, head, "\n}\n")


def line(start, text=header):
    found = [each for each in text.split("\n") if each.startswith(start)]
    if len(found) != 1:
        sys.exit(f"cut.py: {len(found)} times, not once: {start}")
    return found[0]


has = "tc.Speed.TownsChanged" in source
write = lambda name, *parts: open(f"{out}/{name}", "w").write("\n".join(parts) + "\n")
site = between(models, "\tstruct FTownSite\n", "\n\t};\n")
# (every field of a site, by its name: the wire carries these and no others)
carried = ("Centre Radius Unit MapUnit Tier Factories Ruined Seed Look Landmark bQuay Quay SeaBearing Berths bQuayLow QuayBack bPlots PlotsNear PlotsTurn Ground Dry Sea"
           " bPacked Arms bFar bGrand bGrandFar").split()
if not quayed:
    carried = [each for each in carried if each not in ("Berths", "bQuayLow", "QuayBack", "Sea")]
fields = []
for each in site.split("\n")[2:-1]:
    code = re.sub(r"<.*>", "", each.split("//")[0]).strip()
    if code.endswith(";") and not code.startswith("}"):
        fields += [re.split(r"\s*=", part.strip())[0].split()[-1] for part in code.rstrip(";").split(",")]
if fields != carried:
    sys.exit(f"cut.py: a town's site is no longer what the wire carries (towns_wire.h, town_side.cpp, towns_proof.cpp): {fields}")
write("towns_has.inc", "#define HAS_QUAYS" if quayed else "") # (both halves read this one)
write("towns_site.inc", "#define HAS_TOWNS" if has else "", site)
quays, mouths = (read("CampaignQuays.cpp"), read("CampaignRiverMouths.cpp")) if quayed else ("", "")
write("towns_members.inc", between(header, "\tstruct FTownKeepOff\n", "\n\t};\n"), between(header, "\tstruct FTownGround\n", "\n\t};\n"),
      *([between(header, "\tstruct FSeatedQuay\n", "\n\t};\n")] if quayed else []),
      between(header, "\tstruct FBigWorksYard\n", "\n\t};\n"), line("\tstatic constexpr int32 VillageRim = "), line("\tstatic constexpr int32 GlowRim = "),
      line("\tstatic constexpr int32 GlowRings = "))
write("towns_functions.inc",
      *([between(source, "\tTAutoConsoleVariable<int32> CVarTownsChanged(", ";\n")] if has else []),
      function("FVector ACampaignMapActor::MapToWorld("),
      function("FVector2D ACampaignMapActor::WorldToMap("),
      function("double ACampaignMapActor::WrapX("),
      function("float ACampaignMapActor::GroundAt(double"),
      function("float ACampaignMapActor::GroundBeyond("),
      function("const ACampaignMapActor::FFineSheet* ACampaignMapActor::FineSheetAt("),
      function("FVector ACampaignMapActor::SurfacePoint("),
      between(source, "\tdouble FirstTownRadius(const FCampaignRegion& Region)\n", "\n\t}\n"),
      function("double ACampaignMapActor::TownSpread("),
      function("double ACampaignMapActor::TownRadius("),
      function("bool ACampaignMapActor::IsTownPacked("),
      function("void ACampaignMapActor::SetTownPlots("),
      function("bool ACampaignMapActor::CivicInside("),
      function("double ACampaignMapActor::CivicNear("),
      function("double ACampaignMapActor::CivicTurn("),
      function("double ACampaignMapActor::OffBigWorks(", works),
      function("bool ACampaignMapActor::BigWorksInTown(", works),
      function("uint32 ACampaignMapActor::BigWorksTownStamp(", works),
      *([between(mouths, "\tFBox2D BoxOf(const TArray<FVector2D>& Ring)\n", "\n\t}\n"),
         function("void ACampaignMapActor::BoxLands() const", mouths),
         function("bool ACampaignMapActor::ChartSeaAt(", mouths),
         function("bool ACampaignMapActor::SeatQuay(", quays)] if quayed else []),
      function("void ACampaignMapActor::FillTownSite("),
      function("void ACampaignMapActor::BuildTowns()"))
# ---- the towns' half: what town_test.cpp stands the cut Township on
write("town_prelude.inc", "std::string Words;", "bool bMaterialsMade = true;",
      between(test, "// ---- the rest of the engine's sums that the towns use\n", '\n#include "Campaign/GrandCity.h"', False),
      between(test, "struct FMiniatureMesh\n{\n", '\n};\n#include "town_functions.inc"', False) + "\n};")
