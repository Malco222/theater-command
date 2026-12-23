#!/bin/bash
# Men under fire (release 2, the trial word "crouch"): builds Battle/LandMenCrouch and LandMen (the game's own code, no
# engine) and checks both poses on every soldier file, then a recorded battle with them and without.
# Usage: Tools/land_crouch/run.sh [recording.json ...]  (default: Normandy and Prokhorovka)
# LAND_CROUCH_PICTURE=<file.png> also paints the poses: the old one, crouched, ducking and flat.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_CROUCH_OUT:-${TMPDIR:-/tmp}/land_crouch}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I$SRC"
SOURCES="$HERE/land_crouch_test.cpp $SRC/Battle/LandMenCrouch.cpp $SRC/Battle/LandMen.cpp"
# (each file its own compiler, side by side)
build() {
  local CC="$1" TAG="$2" EXTRA="${3:-}" OBJECTS="" JOBS=""
  for S in $SOURCES; do
    local O="$OUT/$(basename "$S" .cpp)$TAG.o"
    OBJECTS="$OBJECTS $O"
    if [ "$O" -nt "$S" ] && [ "$O" -nt "$SRC/Battle/LandMen.h" ] && [ "$O" -nt "$SRC/Battle/LandMenCrouch.h" ]; then continue; fi
    $CC $FLAGS $EXTRA -c "$S" -o "$O" & JOBS="$JOBS $!"
  done
  for J in $JOBS; do wait "$J"; done
  $CC $OBJECTS -pthread -o "$OUT/land_crouch_test$TAG"
}
build "${CXX:-g++}" ""
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then build clang++ _clang -Wunreachable-code-aggressive; fi
if [ "$#" -eq 0 ]; then set -- "$ROOT/Content/Data/LandBattles/normandy-1944.json" "$ROOT/Content/Data/LandBattles/prokhorovka-1943.json"; fi
STATUS=0
RUNS=""
for F in "$@"; do
  N="$(basename "$F" .json)"
  "$OUT/land_crouch_test" "$ROOT/Content/Models/Soldiers" "$ROOT/Content/Data/LandBattles/armies.json" "$F" "$OUT/poses-$N.txt" > "$OUT/$N.log" 2>&1 & RUNS="$RUNS $!:$N"
done
for R in $RUNS; do
  wait "${R%%:*}" || STATUS=1
  cat "$OUT/${R##*:}.log"
done
if [ -n "${LAND_CROUCH_PICTURE:-}" ]; then python3 "$HERE/picture.py" "$OUT/poses-$(basename "$1" .json).txt" "$LAND_CROUCH_PICTURE" || STATUS=1; fi
exit $STATUS
