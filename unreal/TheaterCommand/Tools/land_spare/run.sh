#!/bin/bash
# The men's spared work (the speed switch tc.Speed.SpareMen: LandMen::Crowd::SetSpare): builds Battle/LandMen (the
# game's own code, no engine) and plays a recorded battle with a crowd as before and a sparing one side by side, over
# sloping ground torn as it goes: every man must be the same to the bit.
# Usage: Tools/land_spare/run.sh [recording.json ...]  (default: Normandy and Prokhorovka)
# LAND_SPARE_SECONDS=<battle seconds played> (default 45), LAND_SPARE_FROM=<the battle second it starts at> (default 100:
# the dead lie on both fields by then).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_SPARE_OUT:-${TMPDIR:-/tmp}/land_spare}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I$SRC"
SOURCES="$HERE/land_spare_test.cpp $SRC/Battle/LandMen.cpp"
# (each file its own compiler, side by side)
build() {
  local CC="$1" TAG="$2" EXTRA="${3:-}" OBJECTS="" JOBS=""
  for S in $SOURCES; do
    local O="$OUT/$(basename "$S" .cpp)$TAG.o"
    OBJECTS="$OBJECTS $O"
    if [ "$O" -nt "$S" ] && [ "$O" -nt "$SRC/Battle/LandMen.h" ]; then continue; fi
    $CC $FLAGS $EXTRA -c "$S" -o "$O" & JOBS="$JOBS $!"
  done
  for J in $JOBS; do wait "$J"; done
  $CC $OBJECTS -pthread -o "$OUT/land_spare_test$TAG"
}
build "${CXX:-g++}" ""
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then build clang++ _clang -Wunreachable-code-aggressive; fi
if [ "$#" -eq 0 ]; then set -- "$ROOT/Content/Data/LandBattles/normandy-1944.json" "$ROOT/Content/Data/LandBattles/prokhorovka-1943.json"; fi
STATUS=0
RUNS=""
for F in "$@"; do
  N="$(basename "$F" .json)"
  "$OUT/land_spare_test" "$ROOT/Content/Models/Soldiers" "$ROOT/Content/Data/LandBattles/armies.json" "$F" "${LAND_SPARE_SECONDS:-45}" "${LAND_SPARE_FROM:-100}" > "$OUT/$N.log" 2>&1 & RUNS="$RUNS $!:$N"
done
for R in $RUNS; do
  wait "${R%%:*}" || STATUS=1
  cat "$OUT/${R##*:}.log"
done
exit $STATUS
