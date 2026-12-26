#!/bin/bash
# The sea battle's fires as moving pictures: the cloud test (the owner, 23 December 2026: "the fire in the water doesnt
# look real"). The effects kit's own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the strict
# flags and -ffp-contract=off (the Mac's Unreal toolchain passes it), run with the game's recipe.
#
#     Tools/sea_fire/run.sh [out folder]          (default ${TMPDIR:-/tmp}/sea_fire)
#
# What it checks: sea_fire_test.cpp's head, and sea_struck_test.cpp's (a hit on a ship, and a ship lost to fire that runs on:
# the row "seastruck"), and sea_rock_test.cpp's (a ship that is hit rocks, and wreckage flies off her: the rows "searock" and
# "seawreckage"), and sea_plume_test.cpp's (a funnel's smoke is whole behind a cut or a leap of the clock).
# SEA_FIRE_ONE=g++ builds with one compiler only. SEA_FIRE_BEFORE=<folder with
# an older kit's Effects/ and Battle/LandJson.*>: prints that kit's sum beside, instead of the one in golden-film-off.txt.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
RECIPE="$ROOT/Content/Effects/battle-fx.json"
GOLDEN="$HERE/golden-film-off.txt"
OUT="${1:-${TMPDIR:-/tmp}/sea_fire}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"

# One compiler: build <compiler> <the kit's source folder> <name> [extra flags], then run it into <name>.txt.
Build() {
  local CC="$1" FROM="$2" NAME="$3"
  shift 3
  # (nothing of the run before: a test that no longer compiles must fail, not run its old binary)
  rm -f "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" "$OUT/sea_fire_$NAME"
  # (each file by itself, at once: the kit is the long one)
  nice -n 10 $CC $FLAGS "$@" -I"$FROM" -c "$FROM/Effects/TheaterFxCore.cpp" -o "$OUT/core_$NAME.o" &
  local CORE=$!
  nice -n 10 $CC $FLAGS "$@" -I"$FROM" -c "$FROM/Battle/LandJson.cpp" -o "$OUT/json_$NAME.o"
  nice -n 10 $CC $FLAGS "$@" -I"$FROM" -c "$HERE/sea_fire_test.cpp" -o "$OUT/test_$NAME.o"
  wait "$CORE"
  $CC "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" -o "$OUT/sea_fire_$NAME"
}

# The other tests, with the same kit: more <struck, rock or plume> <compiler> <name> [extra flags].
More() {
  local TEST="$1" CC="$2" NAME="$3"
  shift 3
  rm -f "$OUT/${TEST}_$NAME.txt" "$OUT/${TEST}_$NAME.ok" "$OUT/${TEST}_$NAME.o" "$OUT/sea_${TEST}_$NAME"
  nice -n 10 $CC $FLAGS "$@" -I"$SRC" -c "$HERE/sea_${TEST}_test.cpp" -o "$OUT/${TEST}_$NAME.o"
  $CC "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/${TEST}_$NAME.o" -o "$OUT/sea_${TEST}_$NAME"
  if nice -n 10 "$OUT/sea_${TEST}_$NAME" "$ROOT" > "$OUT/${TEST}_$NAME.txt"; then touch "$OUT/${TEST}_$NAME.ok"; fi
}

One() {
  local CC="$1" NAME="$2"
  shift 2
  rm -f "$OUT/$NAME.txt" "$OUT/$NAME.ok"
  Build "$CC" "$SRC" "$NAME" "$@"
  if nice -n 10 "$OUT/sea_fire_$NAME" "$RECIPE" > "$OUT/$NAME.txt"; then touch "$OUT/$NAME.ok"; fi
  More struck "$CC" "$NAME" "$@"
  More rock "$CC" "$NAME" "$@"
  More plume "$CC" "$NAME" "$@"
}

NAMES=()
JOBS=()
for CC in ${SEA_FIRE_ONE:-g++ clang++}; do
  if ! command -v "$CC" > /dev/null 2>&1; then
    echo "no $CC here: skipped"
    continue
  fi
  if [ "$CC" = "clang++" ]; then
    One "$CC" clang -Wunreachable-code-aggressive &
    NAMES+=(clang)
  else
    One "$CC" gcc &
    NAMES+=(gcc)
  fi
  JOBS+=($!)
done
STATUS=0
for JOB in "${JOBS[@]}"; do wait "$JOB" || STATUS=1; done
if [ -n "${SEA_FIRE_BEFORE:-}" ]; then
  Build "${SEA_FIRE_ONE:-g++}" "$SEA_FIRE_BEFORE" before -DSEA_FIRE_BEFORE
  "$OUT/sea_fire_before" "$RECIPE" > "$OUT/before.txt"
  GOLDEN="$OUT/before.txt"
fi
for NAME in "${NAMES[@]}"; do
  echo "== sea_fire_test, $NAME"
  cat "$OUT/$NAME.txt" || true
  [ -e "$OUT/$NAME.ok" ] || STATUS=1
  echo "== sea_struck_test, $NAME"
  cat "$OUT/struck_$NAME.txt" || true
  [ -e "$OUT/struck_$NAME.ok" ] || STATUS=1
  echo "== sea_rock_test, $NAME"
  cat "$OUT/rock_$NAME.txt" || true
  [ -e "$OUT/rock_$NAME.ok" ] || STATUS=1
  echo "== sea_plume_test, $NAME"
  cat "$OUT/plume_$NAME.txt" || true
  [ -e "$OUT/plume_$NAME.ok" ] || STATUS=1
done
# (one compiler's sum only: the two lay a frame's last bits differently, as with every tool of the kit)
if [ -e "$OUT/gcc.txt" ]; then
  if diff <(head -1 "$GOLDEN") <(head -1 "$OUT/gcc.txt"); then
    echo "  ok   without filmed fires every frame is the same to the byte as before them"
  else
    echo "  FAIL without filmed fires the kit's frames are no longer those of $GOLDEN"
    STATUS=1
  fi
fi
if [ "$STATUS" -eq 0 ]; then echo "sea_fire: all passed, in $OUT"; else echo "sea_fire: FAILED, in $OUT"; fi
exit $STATUS
