#!/bin/bash
# The snow line east of the Urals on the whole-world map, its cloud test (the front door's mends, 15 December 2026,
# the Pacific read's item 4-1): builds Campaign/SnowLine.h (the game's own code, no engine) with the strictest warnings
# and checks it. The far line meets Europe's at the Urals and at the seam; in the deepest winter snow reaches about
# 35 N on the Asian mainland and about 37 N in Japan; none ever lies south of 30 N east of the Urals, so none on
# Midway, Wake or Hawaii and none between the tropics, whatever the ragged edge does; a harder winter brings it
# farther south, never less. And SnowLying still lays Europe's line with the arithmetic it always had.
# Usage: Tools/snow_line/run.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SNOWLINE_OUT:-${TMPDIR:-/tmp}/snow_line}"
mkdir -p "$OUT"
CXX="${CXX:-g++}"
$CXX ${SNOWLINE_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Werror -I"$SRC" \
  "$HERE/snow_line_test.cpp" -o "$OUT/snow_line_test"
# (Europe's line in the game, word for word as before the mend: the far line is asked only beside it.)
grep -qF 'const double Line = FMath::Lerp(120.0, 800.0, static_cast<double>(Hard)) + 0.22 * (P.X - 600.0);' "$SRC/Campaign/CampaignMapActor.cpp" \
  || { echo "FAULT: SnowLying's Europe line is not the one it always was"; exit 1; }
grep -qF 'return 1.0f - static_cast<float>(FMath::SmoothStep(Line - 170.0, Line + 60.0, P.Y + Ragged));' "$SRC/Campaign/CampaignMapActor.cpp" \
  || { echo "FAULT: SnowLying's Europe edge is not the one it always was"; exit 1; }
# (The looks' mend, 22 December 2026: the month's snow is painted on the ground beyond Europe too, by SnowLine.h's
# MaskSnow, on the coarse sheet and on every fine sheet, on the whole world's map alone; and Europe's own paint of it is
# word for word as before.)
ACTOR="$SRC/Campaign/CampaignMapActor.cpp"
need() { grep -qF "$1" "$ACTOR" || { echo "FAULT: $2"; exit 1; }; }
need 'const float Plain = 0.15f * FMath::Sqrt(Hard) * Lying;' "Europe's dusting is not the one it always was"
need 'const float High = 0.9f * FMath::SmoothStep(5.0f - 1.5f * Hard, 6.6f - 1.7f * Hard, H);' "Europe's mountain snow is not the one it always was"
need 'TheaterSnowLine::MaskSnow(Mask.G / 255.0, Mask.R / 255.0, Shape.Height[Idx], P.X, P.Y, Lying, Hard, SouthHard)' "the snow beyond Europe is not painted by MaskSnow"
need 'const bool bSnowOwed = LaySnowBeyond();' "nothing lays the month's snow beyond Europe"
need 'CampaignTextures::Update(WorldSnowPicture, Pixels);' "the coarse sheet is not sent its snow"
need 'CampaignTextures::Update(Sheet.SnowPicture, Pixels);' "the fine sheets are not sent their snow"
need 'Hard = Data.bFar ? WinterHard : 0.0f;' "the snow beyond Europe is not held to the whole world's map"
# (tc.Map.TrueSnow, 24 December 2026: the drifts lie over the dusting on both kinds of sheet, by the same patches, which
# meet themselves where the whole world's sheets begin and end; and the test above reads the numbers the game ships.)
need 'SnowLook::Drift(SnowLook::Patch(P), Lying, P.Y > TheaterSnowLine::EquatorY ? SouthHard : Hard, Mask.R / 255.0)' "no drifts beyond Europe"
need 'SnowLook::Drift(SnowLook::Patch(P), Lying, Hard, Rock)' "no drifts in Europe"
LOOK="$SRC/Campaign/CampaignSnowLook.h"
for number in 'Cover = 0.38f' 'Spread = 0.3f' 'Edge = 2.6f' 'Thaw = 2.2f' 'Rock = 0.45f'; do
  grep -qF "$number" "$LOOK" || { echo "FAULT: the drifts' numbers are not the ones tested here: $number"; exit 1; }
done
WEST="$(sed -n 's/.*SheetsWest = \(-[0-9]*\)\.0;.*/\1/p' "$SRC/Campaign/SnowLine.h")"
WORLD="$ROOT/../../src/generated/world-whole.json"
if [ -f "$WORLD" ]; then
  head -c 200 "$WORLD" | grep -qF "\"x0\":$WEST," || { echo "FAULT: the whole world's sheets do not begin at $WEST"; exit 1; }
fi
"$OUT/snow_line_test" "$@"
