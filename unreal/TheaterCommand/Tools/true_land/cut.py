#!/usr/bin/env python3
"""Cuts the map's fourth look out of the game's own CampaignMapActor.h and .cpp, for land_test.cpp to build and run without
the engine: cut.py <CampaignMapActor.h> <CampaignMapActor.cpp> <CampaignTrueSeats.cpp> <out folder>. A line that is not found is a fault."""
import sys

header, source, seats, out = open(sys.argv[1]).read(), open(sys.argv[2]).read(), open(sys.argv[3]).read(), sys.argv[4]


def between(text, start, end, whole=False):
    if text.count(start) != 1:
        sys.exit(f"cut.py: {text.count(start)} times, not once: {start}")
    a = text.index(start)
    b = text.index(end, a + len(start))
    return text[a:b + (len(end) if whole else 0)]


def write(name, *parts):
    open(f"{out}/{name}", "w").write("\n".join(parts) + "\n")


write("true_land_members.inc",
      between(header, "\t// ---- (release 2, the land as it lies, tc.Map.TrueWoods:", "\t// ---- (end release 2)"),
      between(header, "\t// (Release 2, tc.Map.TrueSmoke; Campaign/MapSmoke.h.)", "\tbool TakeBillows();", True),
      between(header, "\tstruct FRiverCut\n", "\tbool TurnRivers();"))
write("true_land_functions.inc",
      between(source, "bool ACampaignMapActor::TakeBillows()\n", "\n}\n", True),
      between(source, "float ACampaignMapActor::RiverFrozen(", "\n}\n", True),
      between(source, "void ACampaignMapActor::RiverCutInks(", "\n}\n", True))
write("true_seat_ground.inc", between(header, "\tstruct FSeatGround\n", "\n\t};\n", True))
write("true_seat_functions.inc",
      between(seats, "double ACampaignMapActor::FSeatGround::Off(", "\n}\n", True),
      between(seats, "TArray<ACampaignMapActor::FSeatGround> ACampaignMapActor::SeatGroundsNear(", "\n}\n", True))
write("true_rivers.inc", between(source, "\t\tif (!bRiverBeyond && TrueLand::Rivers())\n", "\n\t\t}\n", True))
write("true_smoke_tint.inc", between(source, "\tauto AtThisHour = [&]", "\n\t};\n", True))
write("true_smoke.inc",
      between(source, "\t// Chimneys: a thin grey plume from each, leaning with the wind.", "\t\t// And a pall hangs over every town that is besieged.").split("\t\t// By night the guns are seen along every front")[0] + "\t}\n\t{\n\t\tconst FLinearColor Oily(0.13f, 0.12f, 0.115f);\n",
      between(source, "\t\t// And a pall hangs over every town that is besieged.", "\t\t\t// (Release 2, columns.ts) Where a supply column") + "\t\t}\n\t}\n",
      between(source, "\t// (release 2, tc.Map.TrueSmoke: the chimneys in reach,", "\tfor (int32 K = 0; K < TownChimneys.Num(); ++K)"),
      "\tfor (int32 K = 0; K < TestChimneys.Num(); ++K) { Chimney(TestChimneys[K], K); }",
      between(source, "\t{\n\t\tconst int32 MostChimneys", "\n\t}\n", True),
      between(source, "\t// Battles: for a few seconds the guns flash,", "\t// (Brian's ask of 16 November 2026; the art director's brief.) Black smoke over every place"))
write("true_smoke_laid.inc", between(source, "\t// ---- (release 2, tc.Map.TrueSmoke) The billows gathered above are laid,", "\t// The puffs not used this time are folded away to nothing."))
