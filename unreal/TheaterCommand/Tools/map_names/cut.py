"""Cuts what names_test.cpp compiles out of the game's own files: cut.py CampaignMapActor.h CampaignMapActor.cpp
CampaignTrueArmies.cpp <out>"""
import sys

head, code, armies, out = open(sys.argv[1]).read(), open(sys.argv[2]).read(), open(sys.argv[3]).read(), sys.argv[4]


def part(text, first, last):
    start = text.index(first)
    return text[start:text.index(last, start)]


for name, first in (("big_works", "\t// ---- (release 2, the great works:"), ("true_seats", "\t// ---- (release 2, the true seats:")):
    open(f"{out}/{name}_members.inc", "w").write(part(head, first, "\t// ---- (end release 2)"))
words = part(code, "void ACampaignMapActor::BuildWords()\n{", "\t// Seas: across the middle of each") + "}\n"
log = part(words, "\tif (NamesMoved > 0 || NamesOffShore > 0", "\n\t}\n") + "\n\t}\n"
words = words.replace(log, "\tMovedNames = NamesMoved + NamesOffShore;\n")
# (the engine's text is a plain string here, and every town that has a plate has a name of its own on it)
words = words.replace("Region.Name.Len()", "static_cast<int32>(Region.Name.size())").replace("Laid.Text.Len()", "static_cast<int32>(Laid.Text.size())")
words = words.replace("\tFString NamesOnWater, NamesOverRoofs;\n", "\tstd::string NamesOnWater, NamesOverRoofs;\n").replace(".IsEmpty()", ".empty()")
named = part(words, "\t\tconst bool bTownNamed = ", ";\n") + ";\n"
words = words.replace(named, "\t\tconst bool bTownNamed = true;\n")
spot = part(code, "FVector ACampaignMapActor::ArmySpot(", "\nAArmyPiece* ACampaignMapActor::FindPiece(")
field = part(armies, "bool ACampaignMapActor::IsInField(", "\ndouble ACampaignMapActor::GroundOfTroops(")
first = part(code, "\tdouble FirstTownRadius(const FCampaignRegion& Region)", "\n\t}\n") + "\n\t}\n"
open(f"{out}/map_names.inc", "w").write("namespace\n{\n\tint32 MovedNames = 0;\n" + first + "}\n\n" + words + "\n" + field + "\n" + spot)
