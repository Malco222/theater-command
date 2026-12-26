#!/bin/bash
# How tanks roll in a live land battle, the blend of their way worked out quickly (as the game has it since 26 December)
# and as before, every pair of steps for itself: builds Battle/LandKit both ways (the game's own code, no engine), plays
# each battle with both and lays them side by side (land_roll_test.cpp): every event the same to the bit, every vehicle's
# place, facing, gun and dust within a thousandth of a millimetre.
# Usage: Tools/land_roll/run.sh [folder with header.json and deltas.jsonl ...]
#   default: the three battles Tools/land_live/run.sh fights (it is run first where they are not there yet).
# LAND_ROLL_SECONDS=<battle seconds played> (default all). CONTENT=<folder> for a Content folder elsewhere.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_ROLL_OUT:-${TMPDIR:-/tmp}/land_roll}"
LIVE="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
CONTENT="${CONTENT:-$ROOT/Content}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I$SRC"
SOURCES="$HERE/land_roll_test.cpp $SRC/Battle/LandKit.cpp $SRC/Battle/LandJson.cpp $SRC/Battle/Fates.cpp"
# (each file its own compiler, side by side)
build() {
  local CC="$1" TAG="$2" EXTRA="${3:-}" OBJECTS="" JOBS=""
  for S in $SOURCES; do
    local O="$OUT/$(basename "$S" .cpp)$TAG.o"
    OBJECTS="$OBJECTS $O"
    if [ "$O" -nt "$S" ] && [ -z "$(find "$SRC/Battle" -name '*.h' -newer "$O" -print -quit)" ]; then continue; fi
    $CC $FLAGS $EXTRA -c "$S" -o "$O" & JOBS="$JOBS $!"
  done
  for J in $JOBS; do wait "$J"; done
  $CC $OBJECTS -pthread -o "$OUT/land_roll_test$TAG"
}
TAGS="_gcc"
build "${CXX:-g++}" _gcc
build "${CXX:-g++}" _gcc_pairs -DLAND_KIT_BELL_BY_PAIRS
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then
  build clang++ _clang -Wunreachable-code-aggressive
  build clang++ _clang_pairs "-Wunreachable-code-aggressive -DLAND_KIT_BELL_BY_PAIRS"
  TAGS="$TAGS _clang"
fi
if [ "$#" -eq 0 ]; then
  if [ ! -f "$LIVE/normandy/deltas.jsonl" ] || [ ! -f "$LIVE/normandy-film/deltas.jsonl" ] || [ ! -f "$LIVE/normandy-def/deltas.jsonl" ]; then
    "$ROOT/Tools/land_live/run.sh" > "$OUT/land_live.log" 2>&1 || { cat "$OUT/land_live.log"; echo "Tools/land_live/run.sh did not pass: its battles are this test's"; exit 1; }
  fi
  set -- "$LIVE/normandy" "$LIVE/normandy-film" "$LIVE/normandy-def"
fi
# (g++'s build in all three ways, the three side by side; clang's beside the news only)
compare() {
  local F="$1" TAG="$2" MODE="$3" SAID="" OK=0
  SAID="$("$OUT/land_roll_test_gcc" compare \
    <("$OUT/land_roll_test$TAG" play "$CONTENT" "$F" "$MODE" "${LAND_ROLL_SECONDS:-1000000}") \
    <("$OUT/land_roll_test${TAG}_pairs" play "$CONTENT" "$F" "$MODE" "${LAND_ROLL_SECONDS:-1000000}"))" || OK=1
  echo "$(basename "$F") $MODE ${TAG#_}: $SAID"
  return $OK
}
STATUS=0
for F in "$@"; do
  JOBS=""
  for TAG in $TAGS; do
    for MODE in near far jumps; do
      if [ "$TAG" != _gcc ] && [ "$MODE" != near ]; then continue; fi
      compare "$F" "$TAG" "$MODE" & JOBS="$JOBS $!"
    done
  done
  for J in $JOBS; do wait "$J" || STATUS=1; done
done
exit $STATUS
