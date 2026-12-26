"""Cuts out of CampaignMapActor.cpp how a raid is sent out and flown, and how a town's works and its guns are laid: cut.py <Source/TheaterCommand> <out file>

(What true_armies/cut.py cuts, a town's place and its ground, is compiled beside it, and CampaignRaids.cpp whole.)
"""
import pathlib
import re
import sys

source, out = sys.argv[1], sys.argv[2]

HEADERS = ("Campaign/CampaignMapActor.h", "Campaign/CampaignEnvironment.h", "Campaign/ArmyPiece.h", "Campaign/CampaignMiniatures.h", "Campaign/CampaignRaids.h", "Campaign/CampaignFlakPits.h", "Campaign/TheaterSpeed.h",
           "HAL/IConsoleManager.h", "Misc/CommandLine.h", "Misc/Parse.h")
MEMBERS = ("ShowBuildings", "FlySortie", "UpdateSorties", "RaidEnds", "SortieStart", "FleetPlace", "AirfieldSpot", "LaidX", "OverSeam", "NearX", "AppendRibbon", "UpdateSearchlights")


def body(text, pattern):
    """From where the pattern stands to the brace that closes what it opens."""
    found = re.search(pattern, text, re.M)
    if not found:
        raise SystemExit("cut.py: not found any more: " + pattern)
    depth, at = 0, text.index("{", found.start())
    while True:
        depth += {"{": 1, "}": -1}.get(text[at], 0)
        at += 1
        if depth == 0:
            return text[found.start():at]


actor = pathlib.Path(source, "Campaign/CampaignMapActor.cpp").read_text()
cut = "".join(f'#include "{name}"\n' for name in HEADERS)
cut += "\n" + body(actor, r"^struct FCampaignMeshBuffers\n") + ";\n\nnamespace\n{\n"
for asked in ("CVarNightRaid", "CVarOverSeam", "CVarFlakRing"):
    cut += re.search(r"^\tTAutoConsoleVariable<\w+> " + asked + r"\(.*?\);\n", actor, re.M | re.S).group(0)
cut += body(actor, r"^\tbool FlakRingAsked\(\)") + "\n"
cut += "}\n"
for name in MEMBERS:
    cut += "\n" + body(actor, r"^[A-Za-z_][A-Za-z0-9_<>:,&\* ]* \*?&?ACampaignMapActor::" + name + r"\(") + "\n"
old = pathlib.Path(out)
if not old.exists() or old.read_text() != cut:
    old.write_text(cut)
