#!/bin/bash
# A live land battle's pieces read both ways (the speed switch tc.Speed.PlainPiece: LandFeed::AppendDelta's bQuick):
# builds Battle/LandFeed and Battle/LandJson (the game's own code, no engine) and grows each battle piece by piece
# through the tree, as before, and through the quick reader side by side; the two must be the same in every field after
# every piece, and pieces made wrong by hand must be refused by both in the same words (land_piece_test.cpp).
# Usage: Tools/land_piece/run.sh [folder with header.json and deltas.jsonl ...]
#   default: the three battles Tools/land_live/run.sh fights (it is run first where they are not there yet).
# LAND_PIECE_EVERY=n compares the whole battle every n pieces only (what each piece added is compared every piece):
# for a battle of thousands of men, where comparing every kept point after every piece takes minutes.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_PIECE_OUT:-${TMPDIR:-/tmp}/land_piece}"
LIVE="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I$SRC"
SOURCES="$HERE/land_piece_test.cpp $SRC/Battle/LandFeed.cpp $SRC/Battle/LandJson.cpp"
# (each file its own compiler, side by side)
build() {
  local CC="$1" TAG="$2" EXTRA="${3:-}" OBJECTS="" JOBS=""
  for S in $SOURCES; do
    local O="$OUT/$(basename "$S" .cpp)$TAG.o"
    OBJECTS="$OBJECTS $O"
    if [ "$O" -nt "$S" ] && [ "$O" -nt "$SRC/Battle/LandFeed.h" ] && [ "$O" -nt "$SRC/Battle/LandJson.h" ]; then continue; fi
    $CC $FLAGS $EXTRA -c "$S" -o "$O" & JOBS="$JOBS $!"
  done
  for J in $JOBS; do wait "$J"; done
  $CC $OBJECTS -o "$OUT/land_piece_test$TAG"
}
build "${CXX:-g++}" ""
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here, and run that one.
BIN="$OUT/land_piece_test"
if command -v clang++ >/dev/null 2>&1; then build clang++ _clang -Wunreachable-code-aggressive; fi
if [ "$#" -eq 0 ]; then
  if [ ! -f "$LIVE/normandy/deltas.jsonl" ] || [ ! -f "$LIVE/normandy-film/deltas.jsonl" ] || [ ! -f "$LIVE/normandy-def/deltas.jsonl" ]; then
    "$ROOT/Tools/land_live/run.sh" > "$OUT/land_live.log" 2>&1 || { cat "$OUT/land_live.log"; echo "Tools/land_live/run.sh did not pass: its battles are this test's"; exit 1; }
  fi
  set -- "$LIVE/normandy" "$LIVE/normandy-film" "$LIVE/normandy-def"
fi
STATUS=0
for F in "$@"; do
  "$BIN" "$F" "${LAND_PIECE_EVERY:-1}" || STATUS=1
  if [ -x "${BIN}_clang" ]; then "${BIN}_clang" "$F" "${LAND_PIECE_EVERY:-1}" > "$OUT/clang.log" 2>&1 || { STATUS=1; echo "built by clang:"; cat "$OUT/clang.log"; }; fi
done
exit $STATUS
