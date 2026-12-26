"""Cuts out of the game's own code what a fight seen on the map needs beside itself: cut.py <Source/TheaterCommand> <out folder>

fight_actor.cpp: what it calls in CampaignMapActor.cpp; fight_sea.cpp: and in CampaignRiverMouths.cpp. (What true_armies/cut.py cuts, a town's place and its ground, is
compiled beside it, and CampaignFights.cpp whole.)
hold_controller.inc, hold_controller.cpp: what CampaignPlayerController keeps of a battle whose result waits, and the
functions that hold it, tell it and move the eye, for hold_test.cpp.
month_controller.cpp: its watch of the others' month, for month_test.cpp.
"""
import pathlib
import re
import sys

source, out = sys.argv[1], pathlib.Path(sys.argv[2])

HEADERS = ("Campaign/CampaignMapActor.h", "Campaign/ArmyPiece.h", "Campaign/TheaterSpeed.h", "HAL/IConsoleManager.h", "Misc/CommandLine.h", "Misc/Parse.h")
MEMBERS = ("FindPieceOfCorps", "FindFleetPiece", "LaidX", "OverSeam", "NearX", "BesideEye")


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
cut += "\nnamespace\n{\n" + re.search(r"^\tTAutoConsoleVariable<\w+> CVarOverSeam\(.*?\);\n", actor, re.M | re.S).group(0) + "}\n"
for name in MEMBERS:
    cut += "\n" + body(actor, r"^[A-Za-z_][A-Za-z0-9_<>:,&\* ]* \*?&?ACampaignMapActor::" + name + r"\(") + "\n"
mouths = pathlib.Path(source, "Campaign/CampaignRiverMouths.cpp").read_text()
sea = "".join(f'#include "{name}"\n' for name in HEADERS) + "\nnamespace\n{\n" + body(mouths, r"^\tFBox2D BoxOf\(") + "\n}\n"
sea += "".join("\n" + body(mouths, r"^(?:void|bool) ACampaignMapActor::" + name + r"\(") + "\n" for name in ("BoxLands", "ChartSeaAt"))


def lay(name, text):
    old = out / name
    if not old.exists() or old.read_text() != text:
        old.write_text(text)


lay("fight_actor.cpp", cut)
lay("fight_sea.cpp", sea)

header = pathlib.Path(source, "Campaign/CampaignPlayerController.h").read_text()
player = pathlib.Path(source, "Campaign/CampaignPlayerController.cpp").read_text()
lay("hold_controller.inc", "".join(body(header, r"^\tstruct " + name + r"$") + ";\n" for name in ("FRaidLook", "FFightHeld", "FWatchFight", "FWatchBack")))
cut = '#include "hold_controller.h"\n\n' + body(player, r"^namespace\n\{\n\t/\*\* How far the eye is wide of ground") + "\n"
for name in ("EndRaidLook", "EyeOnRaid", "HoldFight", "EyeToFight", "HoldsLandings", "ShareLost", "HoldLanding", "HoldSeaFight", "TickFightHeld", "TellHeldFight"):
    cut += "\n" + body(player, r"^(?:void|bool|double) ACampaignPlayerController::" + name + r"\(") + "\n"
lay("hold_controller.cpp", cut)

NAMESPACES = (r"^namespace\n\{\n\t// \(Release 2; Brian, 16 December 2026: \"i want the overall campaign game play", r"^namespace\n\{\n\t/\*\* \(Release 2, the enemy's month near you, round 2\) A stop's arrows",
              r"^namespace\n\{\n\t/\*\* How far the eye is wide of ground")
cut = '#include "hold_controller.h"\n#include "Campaign/CampaignSounds.h"\n'
for pattern in NAMESPACES:
    cut += "\n" + body(player, pattern) + "\n"
for name in ("IsSmoothMonthStyle", "IsNearStep", "IsShownNearStep", "NearStopRank", "NearStopPause", "PickNearStops", "ClearStepArrows", "WatchNextStep", "LayWatchedStep", "PlayWatchedAirAndSea",
             "WatchesFights", "IsSeenAttack", "WeightOfAttack", "HoldWatchedFight", "TickWatchedFight", "SkipWatching"):
    cut += "\n" + body(player, r"^(?:void|bool|int32|double) ACampaignPlayerController::" + name + r"\(") + "\n"
cut += "\nnamespace\n{\n" + body(actor, r"^\tbool StepArrowEnds\(") + "\n}\n\n" + body(actor, r"^bool ACampaignMapActor::FrameStepArrows\(") + "\n"
lay("month_controller.cpp", cut)
