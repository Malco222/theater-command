#!/bin/bash
# The far vehicles' coarse shadow shapes (Battle/FarShade.h, tc.Speed.FarShade): builds the game's own model reader and
# far-piece cut with the shapes' code, and checks three known shapes and every model of Content/Models/Battle at each of
# the switch's levels (see far_shade_test.cpp's head). About two minutes, nearly all of it the build.
# Usage: Tools/far_shade/run.sh [level]   (no level: 1, 2 and 9 in turn)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${FAR_SHADE_OUT:-${TMPDIR:-/tmp}/far_shade}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$SRC"
# (LandKit links the field's own code, as Tools/land_kit/run.sh has it)
FIELD="$SRC/Battle/LandField.cpp $SRC/Battle/LandHouse.cpp $SRC/Battle/LandTree.cpp $SRC/Battle/LandGrass.cpp $SRC/Battle/LandTrench.cpp $SRC/Battle/LandRiver.cpp $SRC/Battle/LandSteppe.cpp $SRC/Battle/LandScape.cpp $SRC/Battle/LandDesert.cpp $SRC/Battle/LandMed.cpp $SRC/Battle/LandTropic.cpp $SRC/Battle/LandFarm.cpp $SRC/Battle/LandSnow.cpp $SRC/Battle/LandDry.cpp $SRC/Battle/LandAsia.cpp $SRC/Battle/LandAmerica.cpp $SRC/Battle/LandPlain.cpp $SRC/Battle/LandCity.cpp $SRC/Battle/LandJson.cpp"
CXX="${CXX:-g++}"
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -fsyntax-only "$HERE/far_shade_test.cpp"
fi
$CXX $FLAGS "$HERE/far_shade_test.cpp" "$SRC/Battle/LandKit.cpp" "$SRC/Battle/Fates.cpp" "$SRC/Battle/LandCrater.cpp" "$SRC/Battle/LandTeamGun.cpp" $FIELD -o "$OUT/far_shade_test"
"$OUT/far_shade_test" "$ROOT/Content" "$@"
