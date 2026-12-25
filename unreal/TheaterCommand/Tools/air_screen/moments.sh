#!/bin/bash
# The cloud test of the key that goes to what matters in an air battle (release 2, row flyNextMoment): builds
# Battle/AirMoments (the game's own code, no engine) and holds what is told, in what order and how long, then flies recorded
# raids through the game's own flight core and says what the plate would tell over each (air_moments_test.cpp says each),
# and how much of it has nobody fighting and would be passed over with N, no fight ever within it; then that the scene
# reads the moments once a frame. moments.sh [-v] [att:|def:]<battle.json> ...: other recordings, -v
# every telling. About half a minute, most of it the flight core's compile.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${AIR_SCREEN_OUT:-${TMPDIR:-/tmp}/air_screen}/moments"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I$SRC"
# (clang where it is here, with the Mac's -Wunreachable-code-aggressive)
if command -v clang++ >/dev/null 2>&1; then CXX=clang++; FLAGS="$FLAGS -Wunreachable-code-aggressive"; fi
export CXX="${CXX:-g++}" FLAGS OUT SRC
one() { local o="$OUT/$(basename "$1" .cpp).o"; if [ ! -f "$o" ] || [ -n "$(find "$1" "$SRC/Battle" -maxdepth 1 \( -path "$1" -o -name '*.h' \) -newer "$o" | head -1)" ]; then $CXX $FLAGS -c "$1" -o "$o"; fi; }
export -f one
{ echo "$HERE/air_moments_test.cpp"; for c in AirMoments AirShow AirShowTroops AirMarks AirSky AirFeed ShipGuns; do echo "$SRC/Battle/$c.cpp"; done; echo "$SRC/Effects/TheaterFxCore.cpp"; } | xargs -P 4 -I{} bash -c 'one {}'
"$CXX" "$OUT"/*.o -o "$OUT/air_moments_test"
DATA="$ROOT/Content/Data/AirBattles"
if [ $# -gt 0 ]; then "$OUT/air_moments_test" "$@"; else "$OUT/air_moments_test" "$DATA/bremen-b17.json" "def:$DATA/bremen-b17.json" "$DATA/oahu.json"; fi
python3 - "$SRC/Battle/AirBattle.cpp" <<'PY'
import re, sys
tick = re.sub(r'\s+', ' ', re.sub(r'//[^\n]*', '', open(sys.argv[1]).read()))
ok = tick.count('PlaceTags(); ReadMoments();') == 1
print('the moments are read once a frame, after the tags' if ok else 'FAIL: the moments are not read once a frame')
sys.exit(0 if ok else 1)
PY
