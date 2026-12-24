#!/bin/bash
# Tracers over the rises of the ground ("rollingground"): the effects kit's own code, no engine, built with g++ and
# clang++ under the strict flags and run with the game's recipe. What it checks: land_tracers_test.cpp's head.
#
#     Tools/land_tracers/run.sh [out folder]          (default ${TMPDIR:-/tmp}/land_tracers)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/land_tracers}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -ffp-contract=off"
Build() {
  $1 $FLAGS -I"$SRC" -c "$SRC/Effects/TheaterFxCore.cpp" -o "$OUT/core_$1.o"
  $1 $FLAGS -I"$SRC" -c "$SRC/Battle/LandJson.cpp" -o "$OUT/json_$1.o"
  $1 $FLAGS -I"$SRC" "$HERE/land_tracers_test.cpp" "$OUT/core_$1.o" "$OUT/json_$1.o" -o "$OUT/land_tracers_$1"
}
CCS=()
for CC in g++ clang++; do command -v "$CC" > /dev/null 2>&1 && CCS+=("$CC"); done
PIDS=()
for CC in "${CCS[@]}"; do Build "$CC" & PIDS+=($!); done
for P in "${PIDS[@]}"; do wait "$P"; done
STATUS=0
for CC in "${CCS[@]}"; do
  echo "== $CC"
  "$OUT/land_tracers_$CC" "$ROOT/Content/Effects/battle-fx.json" || STATUS=1
done
exit $STATUS
