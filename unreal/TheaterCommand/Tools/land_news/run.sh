#!/bin/bash
# A live land battle's news shared over the cores (the speed switch tc.Speed.NewsCores): builds Battle/LandFeed, LandPlay,
# LandMen and LandKit (the game's own code, no engine) and grows and plays each battle twice, one reader and one vehicle
# after another as before, and shared over threads as the scene shares them: the same to the bit (land_news_test.cpp).
# Usage: Tools/land_news/run.sh [folder with header.json and deltas.jsonl ...]
#   default: the three battles Tools/land_live/run.sh fights (it is run first where they are not there yet).
# LAND_NEWS_SECONDS=<battle seconds played> (default all). LAND_NEWS_RACES=1 builds with the compiler's race finder as well
# (-fsanitize=thread, some ten times slower): two threads that touch the same thing stop the test.
# CONTENT=<folder> for a Content folder elsewhere.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_NEWS_OUT:-${TMPDIR:-/tmp}/land_news}"
LIVE="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
CONTENT="${CONTENT:-$ROOT/Content}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I$SRC"
SOURCES="$HERE/land_news_test.cpp $SRC/Battle/LandFeed.cpp $SRC/Battle/LandJson.cpp $SRC/Battle/LandPlay.cpp $SRC/Battle/LandMen.cpp $SRC/Battle/LandKit.cpp $SRC/Battle/Fates.cpp"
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
  $CC $EXTRA $OBJECTS -pthread -o "$OUT/land_news_test$TAG"
}
build "${CXX:-g++}" ""
BINS="$OUT/land_news_test"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then build clang++ _clang -Wunreachable-code-aggressive; fi
if [ "${LAND_NEWS_RACES:-0}" = 1 ]; then build "${CXX:-g++}" _races "-fsanitize=thread -g"; BINS="$BINS $OUT/land_news_test_races"; fi
if [ "$#" -eq 0 ]; then
  if [ ! -f "$LIVE/normandy/deltas.jsonl" ] || [ ! -f "$LIVE/normandy-film/deltas.jsonl" ] || [ ! -f "$LIVE/normandy-def/deltas.jsonl" ]; then
    "$ROOT/Tools/land_live/run.sh" > "$OUT/land_live.log" 2>&1 || { cat "$OUT/land_live.log"; echo "Tools/land_live/run.sh did not pass: its battles are this test's"; exit 1; }
  fi
  set -- "$LIVE/normandy" "$LIVE/normandy-film" "$LIVE/normandy-def"
fi
STATUS=0
for F in "$@"; do
  for B in $BINS; do TSAN_OPTIONS="halt_on_error=1" "$B" "$CONTENT" "$F" "${LAND_NEWS_SECONDS:-1000000}" || STATUS=1; done
done
exit $STATUS
