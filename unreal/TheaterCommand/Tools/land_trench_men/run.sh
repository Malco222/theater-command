#!/bin/bash
# Men in a trench (release 2, the trial word "trenches"): builds Battle/LandMenTrench and LandMen (the game's own code, no
# engine), checks the pose at the front wall on every soldier file, then plays a recorded battle whose field works are
# taken for trenches, with the poses and without.
# Usage: Tools/land_trench_men/run.sh [recording.json ...]  (default: Normandy and Prokhorovka)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_TRENCH_MEN_OUT:-${TMPDIR:-/tmp}/land_trench_men}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I$SRC"
SOURCES="$HERE/land_trench_men_test.cpp $SRC/Battle/LandMenTrench.cpp $SRC/Battle/LandMen.cpp"
# (each file its own compiler, side by side)
build() {
  local CC="$1" TAG="$2" EXTRA="${3:-}" OBJECTS="" JOBS=""
  for S in $SOURCES; do
    local O="$OUT/$(basename "$S" .cpp)$TAG.o"
    OBJECTS="$OBJECTS $O"
    if [ "$O" -nt "$S" ] && [ "$O" -nt "$SRC/Battle/LandMen.h" ] && [ "$O" -nt "$SRC/Battle/LandMenTrench.h" ]; then continue; fi
    $CC $FLAGS $EXTRA -c "$S" -o "$O" & JOBS="$JOBS $!"
  done
  for J in $JOBS; do wait "$J"; done
  $CC $OBJECTS -pthread -o "$OUT/land_trench_men_test$TAG"
}
build "${CXX:-g++}" ""
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then build clang++ _clang -Wunreachable-code-aggressive; fi
if [ "$#" -eq 0 ]; then set -- "$ROOT/Content/Data/LandBattles/normandy-1944.json" "$ROOT/Content/Data/LandBattles/prokhorovka-1943.json"; fi
STATUS=0
RUNS=""
for F in "$@"; do
  N="$(basename "$F" .json)"
  "$OUT/land_trench_men_test" "$ROOT/Content/Models/Soldiers" "$ROOT/Content/Data/LandBattles/armies.json" "$F" > "$OUT/$N.log" 2>&1 & RUNS="$RUNS $!:$N"
done
for R in $RUNS; do
  wait "${R%%:*}" || STATUS=1
  cat "$OUT/${R##*:}.log"
done
exit $STATUS
