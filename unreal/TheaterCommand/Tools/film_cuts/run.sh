#!/bin/bash
# The filmed fire, smoke, water, bursts and debris cut to what their pictures show (Battle::SetTightFilm,
# tc.Speed.TightFilm): the table fits the sheets, the cut pieces lie on the whole ones, and nothing that showed is lost.
# The kit's own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the strict flags.
#
#     Tools/film_cuts/run.sh [out folder]          (default ${TMPDIR:-/tmp}/film_cuts)
#
# After a sheet is painted anew: Tools/film_cuts/make_cuts.py, then this. FILM_CUTS_ONE=g++ builds with one compiler only.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/film_cuts}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Werror"
STATUS=0
python3 -I "$HERE/make_cuts.py" --check || STATUS=1
for CC in ${FILM_CUTS_ONE:-g++ clang++}; do
  if ! command -v "$CC" > /dev/null 2>&1; then
    echo "no $CC here: skipped"
    continue
  fi
  TAG=gcc
  EXTRA=""
  if [ "$CC" = "clang++" ]; then TAG=clang; EXTRA="-Wunreachable-code-aggressive -Wno-sign-conversion"; fi
  JOBS=()
  nice -n 10 $CC $FLAGS $EXTRA -I"$SRC" -c "$SRC/Effects/TheaterFxCore.cpp" -o "$OUT/core_$TAG.o" & JOBS+=($!)
  nice -n 10 $CC $FLAGS $EXTRA -I"$SRC" -c "$SRC/Battle/LandJson.cpp" -o "$OUT/json_$TAG.o" & JOBS+=($!)
  # (the made battles are the brisk test's, whose own fights are not fought here)
  nice -n 10 $CC $FLAGS $EXTRA -Wno-unused-function -I"$SRC" -c "$HERE/film_cuts_test.cpp" -o "$OUT/test_$TAG.o" & JOBS+=($!)
  for J in "${JOBS[@]}"; do wait "$J"; done
  $CC "$OUT/test_$TAG.o" "$OUT/core_$TAG.o" "$OUT/json_$TAG.o" -o "$OUT/film_cuts_test_$TAG"
  JOBS=()
  for BATTLE in land air sea; do
    nice -n 10 "$OUT/film_cuts_test_$TAG" "$ROOT/Content/Effects/battle-fx.json" "$ROOT/Content/Effects" "$BATTLE" "$OUT/$BATTLE-$TAG.list" > "$OUT/$BATTLE-$TAG.txt" 2>&1 & JOBS+=($!)
  done
  for J in "${JOBS[@]}"; do wait "$J" || STATUS=1; done
  echo "== film_cuts_test, $CC"
  cat "$OUT/land-$TAG.txt" "$OUT/air-$TAG.txt" "$OUT/sea-$TAG.txt"
  python3 -I "$HERE/check_cuts.py" "$OUT/land-$TAG.list" "$OUT/air-$TAG.list" "$OUT/sea-$TAG.list" || STATUS=1
done
if [ "$STATUS" -eq 0 ]; then echo "film_cuts: all passed, in $OUT"; else echo "film_cuts: FAILED, in $OUT"; fi
exit $STATUS
