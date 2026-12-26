"""Cuts out of CampaignMapActor.cpp how a war's armies and fleets are laid on the table: cut.py <Source/TheaterCommand> <out file>

(What true_armies/cut.py cuts, an army's place and its ground, is compiled beside it.)
"""
import re
import sys
import pathlib

source, out = sys.argv[1], sys.argv[2]
sys.argv[1:] = []

HEADERS = ("Algo/Reverse.h", "Campaign/CampaignMapActor.h", "Campaign/ArmyPiece.h", "Campaign/CampaignUnitTable.h", "Campaign/FleetBerths.h",
           "Campaign/FleetHeading.h", "Campaign/ShipWay.h", "Campaign/SnowLine.h", "Campaign/CampaignClimate.h", "Campaign/TheaterSpeed.h",
           "HAL/IConsoleManager.h", "Misc/CommandLine.h", "Misc/Parse.h")
MEMBERS = ("ShowArmies", "ShowFleets", "ApplyCrowds", "FindPiece", "FindPieceOfCorps", "FindFleetPiece", "WaterWay", "CoverAt", "LaidX", "OverSeam", "NearX", "BesideEye",
           "RoundPiece", "SnowLying", "WarmModels")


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
cut += "\nnamespace\n{\n"
for asked in sorted(set(re.findall(r"CVar(?:Ship|Fleet)\w+", body(actor, r"^void ACampaignMapActor::ShowFleets\(")))) + ["CVarOverSeam"]:
    cut += re.search(r"^\tTAutoConsoleVariable<\w+> " + asked + r"\(.*?\);\n", actor, re.M | re.S).group(0)
cut += "}\n\n" + body(actor, r"^static float WinterHardInMonth\(") + "\n"
for name in MEMBERS:
    cut += "\n" + body(actor, r"^[A-Za-z_][A-Za-z0-9_<>:,&\* ]* \*?&?ACampaignMapActor::" + name + r"\(") + "\n"
old = pathlib.Path(out)
if not old.exists() or old.read_text() != cut:
    old.write_text(cut)
