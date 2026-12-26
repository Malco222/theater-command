#!/bin/bash
# The land and air battles' fires as moving pictures: the cloud test (the owner, 24 December 2026: "Can we have that same
# fire in air and land battles?"). The effects kit's own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the strict
# flags and -ffp-contract=off (the Mac's Unreal toolchain passes it), run with the game's recipe.
#
#     Tools/battle_fire/run.sh [out folder]          (default ${TMPDIR:-/tmp}/battle_fire)
#
# What it checks: battle_fire_test.cpp's head. BATTLE_FIRE_ONE=g++ builds with one compiler only. BATTLE_FIRE_BEFORE=<folder with
# an older kit's Effects/ and Battle/LandJson.*>: prints that kit's sum beside, instead of the one in golden-film-off.txt.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
RECIPE="$ROOT/Content/Effects/battle-fx.json"
GOLDEN="$HERE/golden-film-off.txt"
OUT="${1:-${TMPDIR:-/tmp}/battle_fire}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"

# One compiler: build <compiler> <the kit's source folder> <name> [extra flags], then run it into <name>.txt.
Build() {
  local CC="$1" FROM="$2" NAME="$3"
  shift 3
  # (nothing of the run before: a test that no longer compiles must fail, not run its old binary)
  rm -f "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" "$OUT/battle_fire_$NAME"
  # (each file by itself, at once: the kit is the long one)
  nice -n 10 $CC $FLAGS "$@" -I"$FROM" -c "$FROM/Effects/TheaterFxCore.cpp" -o "$OUT/core_$NAME.o" &
  local CORE=$!
  nice -n 10 $CC $FLAGS "$@" -I"$FROM" -c "$FROM/Battle/LandJson.cpp" -o "$OUT/json_$NAME.o"
  nice -n 10 $CC $FLAGS "$@" -I"$FROM" -c "$HERE/battle_fire_test.cpp" -o "$OUT/test_$NAME.o"
  wait "$CORE"
  $CC "$OUT/core_$NAME.o" "$OUT/json_$NAME.o" "$OUT/test_$NAME.o" -o "$OUT/battle_fire_$NAME"
}

One() {
  local CC="$1" NAME="$2"
  shift 2
  rm -f "$OUT/$NAME.txt" "$OUT/$NAME.ok"
  Build "$CC" "$SRC" "$NAME" "$@"
  if nice -n 10 "$OUT/battle_fire_$NAME" "$RECIPE" > "$OUT/$NAME.txt"; then touch "$OUT/$NAME.ok"; fi
}

NAMES=()
JOBS=()
for CC in ${BATTLE_FIRE_ONE:-g++ clang++}; do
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
if [ -n "${BATTLE_FIRE_BEFORE:-}" ]; then
  Build "${BATTLE_FIRE_ONE:-g++}" "$BATTLE_FIRE_BEFORE" before -DBATTLE_FIRE_BEFORE
  "$OUT/battle_fire_before" "$RECIPE" > "$OUT/before.txt"
  GOLDEN="$OUT/before.txt"
fi
for NAME in "${NAMES[@]}"; do
  echo "== battle_fire_test, $NAME"
  cat "$OUT/$NAME.txt" || true
  [ -e "$OUT/$NAME.ok" ] || STATUS=1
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
# (the materials' text, by a shader compiler where there is one: Ubuntu's glslang-tools)
if command -v glslangValidator > /dev/null 2>&1; then
  python3 "$HERE/chip_check.py" || STATUS=1
else
  echo "no glslangValidator here: the shader is not compiled"
fi
if [ "$STATUS" -eq 0 ]; then echo "battle_fire: all passed, in $OUT"; else echo "battle_fire: FAILED, in $OUT"; fi
exit $STATUS
