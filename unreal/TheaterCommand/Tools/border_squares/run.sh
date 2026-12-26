#!/bin/bash
# tc.Speed.BordersSquares (waste, 26 December 2026), its cloud test: the campaign map's own border functions, cut out of
# Campaign/CampaignMapActor.cpp (cut.py), and the game's own Campaign/TheaterStillMesh.cpp, built with no engine on
# table.h and the stand-ins of Tools/lean_still/shim, on the game's own chart (chart.py). The same war is played with the
# switch off, on and turned: the same lines in every picture (border_test.cpp tells it whole). A minute and a half on
# four cores.
# Usage: Tools/border_squares/run.sh [layings on the whole world] [lives of the small round world, in each of three parts] [frames a life]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${BORDER_SQUARES_OUT:-${TMPDIR:-/tmp}/border_squares}"
mkdir -p "$OUT"
python3 "$HERE/cut.py" "$SRC" "$OUT/cut"
python3 "$HERE/chart.py" "$ROOT" world "$OUT/world.txt"
python3 "$HERE/chart.py" "$ROOT" europe "$OUT/europe.txt"

build() {
  "${CXX:-g++}" -std=c++20 -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror "${@:2}" \
    -I"$HERE/../lean_still/shim" -I"$OUT/cut" -I"$HERE" -I"$HERE/../map_runs" \
    "$HERE/border_test.cpp" "$HERE/map_side.cpp" "$SRC/Campaign/TheaterStillMesh.cpp" -idirafter "$SRC" -o "$OUT/$1"
}
build fast -O2 & Fast=$!
build safe -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined & Safe=$!
wait "$Fast"
wait "$Safe"

Lives="${2:-4}" Frames="${3:-100}" Failed=0 Parts=()
"$OUT/fast" world "$OUT/world.txt" "${1:-100}" > "$OUT/world_told.txt" & Parts+=($!)
for Part in 0 1 2; do
  "$OUT/safe" rounds "$OUT/europe.txt" $((Part * Lives + 1)) "$Lives" "$Frames" > "$OUT/rounds_$Part.txt" 2>&1 & Parts+=($!)
done
for Part in "${Parts[@]}"; do wait "$Part" || Failed=1; done
cat "$OUT/world_told.txt" "$OUT/rounds_0.txt" "$OUT/rounds_1.txt" "$OUT/rounds_2.txt"
exit "$Failed"
