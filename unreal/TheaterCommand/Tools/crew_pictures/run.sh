#!/bin/bash
# The crews on the campaign's cards (release 2, Quick building): builds the game's own code for them (Battle/LandCrewPicture
# with LandHands, LandMen and LandKit; no engine), sets up every army's machine guns, mortars and anti-tank guns with their
# crews, checks them, and paints each as the studio's small picture frames it.
# Usage: Tools/crew_pictures/run.sh [army:weapon file:turn | man:soldier file:army:clip:seconds ...]   (default: every crew)
# CREW_PICTURES_CONTENT=<folder> takes the soldier and battle model files from there (a cloud copy without them);
# CREW_PICTURES_OUT=<folder> keeps the pictures (<army>-<weapon>.ppm) there.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${CREW_PICTURES_OUT:-${TMPDIR:-/tmp}/crew_pictures}"
CONTENT="${CREW_PICTURES_CONTENT:-$ROOT/Content}"
mkdir -p "$OUT/obj"
CC="${CXX:-clang++}"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$SRC"
SOURCES="LandCrewPicture LandHands LandCrewEye LandMen LandMenCrouch LandFeed LandKit Fates LandCrater LandTeamGun LandField LandRiver LandTrench LandGrass LandDay LandDome LandHouse LandTree LandSteppe LandScape LandDesert LandMed LandTropic LandFarm LandSnow LandDry LandAsia LandAmerica LandPlain LandCity LandJson"
NEWEST="$(ls -t "$SRC"/Battle/*.h)"; NEWEST="${NEWEST%%$'\n'*}"
{ for S in $SOURCES; do echo "$SRC/Battle/$S.cpp"; done; echo "$HERE/crew_pictures_test.cpp"; } | while read -r S; do
  O="$OUT/obj/$(basename "$S" .cpp).o"
  if [ "$O" -nt "$S" ] && [ "$O" -nt "$NEWEST" ]; then continue; fi
  echo "$CC $FLAGS -c $S -o $O"
done | xargs -r -P 4 -I{} sh -c '{}'
OBJECTS=""
for S in $SOURCES crew_pictures_test; do OBJECTS="$OBJECTS $OUT/obj/$S.o"; done
$CC $OBJECTS -pthread -o "$OUT/crew_pictures_test"
if [ $# -gt 0 ]; then exec "$OUT/crew_pictures_test" "$CONTENT" "$OUT" "$@"; fi
# (army : weapon : how far she is turned in her picture, as BattleStudio::TurnOf has it)
"$OUT/crew_pictures_test" "$CONTENT" "$OUT" \
  GER:HmgMG34:52 GER:HmgMG42:52 GER:MortarGER:45 GER:AntiTankGun:22 GER:Pak40:22 \
  USA:HmgM1919:52 USA:MortarUSA:45 USA:AntiTankGun:22 UK:HmgVickers:52 UK:MortarUK:45 UK:AntiTankGun:22 \
  SOV:HmgMaxim:52 SOV:MortarSOV:45 SOV:AntiTankGun:22 SOV:ZiS3:22 JAP:HmgType92:52 JAP:MortarJAP:45 JAP:AntiTankGun:22 \
  ITA:HmgBreda37:52 ITA:MortarITA:45 ITA:AntiTankGun:22 FRA:HmgHotchkiss:52 FRA:MortarFRA:45 FRA:AntiTankGun:22 \
  POL:HmgM1917:52 POL:MortarFRA:45 POL:AntiTankGun:22 CHN:HmgHotchkiss:52 CHN:MortarFRA:45 CHN:AntiTankGun:22
