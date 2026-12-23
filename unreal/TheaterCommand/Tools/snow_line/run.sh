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
"$OUT/snow_line_test" "$@"
