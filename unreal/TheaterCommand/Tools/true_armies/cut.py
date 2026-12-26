"""Cuts out of the game's own files what armies_test.cpp cannot compile whole: cut.py <Source/TheaterCommand> <out folder>

cut_actor.cpp  the functions of CampaignMapActor.cpp that an army's place and its ground come from
plan.inc       FTheaterTroopPlan and FTheaterTroopWalk, which CampaignTrueArmies.cpp keeps to itself (empty before that file was written)
"""
import os
import re
import sys

source, out = sys.argv[1], sys.argv[2]

HEADERS = ("CampaignMapActor", "ArmyPiece", "TheaterStillMesh", "TheaterSpeed", "CampaignUnitTable")
MEMBERS = ("MapToWorld", "WorldToMap", "WrapX", "GroundAt", "GroundBeyond", "FineSheetAt", "SurfacePoint", "SurfacePointOver", "CivicInside",
           "CivicNear", "CivicTurn", "TownSpread", "TownRadius", "ArmySpot")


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


actor = open(f"{source}/Campaign/CampaignMapActor.cpp").read()
with open(f"{out}/cut_actor.cpp", "w") as cut:
    cut.write("".join(f'#include "Campaign/{name}.h"\n' for name in HEADERS))
    cut.write('#include "Misc/CommandLine.h"\n#include "Misc/Parse.h"\n\n')
    cut.write("namespace\n{\n" + body(actor, r"^\tdouble FirstTownRadius\(") + "\n}\n")
    for name in MEMBERS:
        cut.write("\n" + body(actor, r"^[A-Za-z_][A-Za-z0-9_<>:,&\* ]* \*?&?ACampaignMapActor::" + name + r"\(") + "\n")

armies = f"{source}/Campaign/CampaignTrueArmies.cpp"
with open(f"{out}/plan.inc", "w") as plan:
    for name in ("Plan", "Walk") if os.path.exists(armies) else ():
        plan.write(body(open(armies).read(), rf"^struct FTheaterTroop{name}$") + ";\n")
