#!/bin/bash
# The cloud tests of tc.Speed.MapRuns (waste, 26 December 2026): the campaign map's whole-map models sent to the graphics
# chip only as far as they are in the picture. Two of them, side by side, no engine:
#   map_runs_test.cpp: Campaign/MapRuns.h alone, a list cut into runs and the stretches picked (both compilers, line for
#     line alike);
#   still_runs_test.cpp: the game's own Campaign/TheaterStillMesh.cpp on the stand-ins of Tools/lean_still/shim, played
#     with the switch at 0, 1, 2 and turned between, under the address checker: the same triangles in every picture.
# Each tells at its top what it holds. Under a minute on four cores.
# Usage: Tools/map_runs/run.sh [lives in each of three parts] [frames a life]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${MAP_RUNS_OUT:-${TMPDIR:-/tmp}/map_runs}"
mkdir -p "$OUT"
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"

runs() {
  "$1" -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Werror -I"$SRC" -I"$HERE" "$HERE/map_runs_test.cpp" -o "$OUT/map_runs_$2" && "$OUT/map_runs_$2" > "$OUT/map_runs_$2.txt"
}
still() {
  "${CXX:-g++}" -std=c++20 -O1 -g -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -fsanitize=address,undefined -fno-sanitize-recover=undefined \
    -I"$HERE/../lean_still/shim" -I"$HERE" "$HERE/still_runs_test.cpp" "$SRC/Campaign/TheaterStillMesh.cpp" -idirafter "$SRC" -o "$OUT/still_runs" || return 1
  # (three parts side by side, each its own lives)
  local Lives="${1:-4}" Frames="${2:-60}" Part Bad=0 Parts=()
  for Part in 0 1 2; do
    "$OUT/still_runs" "$Lives" "$Frames" $((Part * Lives + 1)) > "$OUT/still_runs_$Part.txt" & Parts+=($!)
  done
  for Part in "${Parts[@]}"; do wait "$Part" || Bad=1; done
  return "$Bad"
}

Failed=0
runs "${CXX:-g++}" gcc & First=$!
still "$@" & Still=$!
if [ -z "${CXX:-}" ] && [ -n "$CLANG" ]; then
  runs "$CLANG" clang & Second=$!
  wait "$Second" || Failed=1
fi
wait "$First" || Failed=1
wait "$Still" || Failed=1
cat "$OUT/map_runs_gcc.txt" "$OUT/still_runs_0.txt"
for Part in 1 2; do
  if grep -q '^PASS' "$OUT/still_runs_$Part.txt"; then head -1 "$OUT/still_runs_$Part.txt"; tail -1 "$OUT/still_runs_$Part.txt"; else cat "$OUT/still_runs_$Part.txt"; fi
done
if [ -z "${CXX:-}" ] && [ -n "$CLANG" ]; then
  cmp "$OUT/map_runs_gcc.txt" "$OUT/map_runs_clang.txt" && echo "clang++ says the same as g++ of the runs, line for line" || Failed=1
fi
exit "$Failed"
