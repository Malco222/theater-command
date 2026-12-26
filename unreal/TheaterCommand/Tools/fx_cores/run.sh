#!/bin/bash
# The effects kit laid over several cores (Battle::SetRun, tc.Speed.PuffsCores) lays the same picture as the kit does on
# one, to the last bit: the kit's own code (Effects/TheaterFxCore), no engine, built with g++ and clang++ under the
# strict flags and -ffp-contract=off (the Mac's Unreal toolchain passes it), and the made battles of Tools/fx_brisk told
# to two kits side by side. Then the first part of the same battles under g++'s thread check: no two threads may write
# the same place, or one read what another is writing.
#
#     Tools/fx_cores/run.sh [out folder]          (default ${TMPDIR:-/tmp}/fx_cores)
#
# What it checks: fx_cores_test.cpp's head. FX_CORES_ONE=g++ (clang++, or threads for the thread check) does one of the
# three alone. The time lines are best read from one battle alone: the test's own words.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/fx_cores}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wshadow -Wconversion -Werror"
CLANG="-Wunreachable-code-aggressive -Wno-sign-conversion"
# (clang's -Wconversion takes in -Wsign-conversion, which the kit has never been held to; g++'s does not)
build() { # tag, compiler, flags
  local TAG="$1" CC="$2"
  shift 2
  nice -n 10 "$CC" "$@" -I"$SRC" -c "$SRC/Effects/TheaterFxCore.cpp" -o "$OUT/core_$TAG.o" & local A=$!
  nice -n 10 "$CC" "$@" -I"$SRC" -c "$SRC/Battle/LandJson.cpp" -o "$OUT/json_$TAG.o" & local B=$!
  nice -n 10 "$CC" "$@" -I"$SRC" -c "$HERE/fx_cores_test.cpp" -o "$OUT/test_$TAG.o" & local C=$!
  wait "$A" && wait "$B" && wait "$C" && "$CC" "$@" "$OUT/test_$TAG.o" "$OUT/core_$TAG.o" "$OUT/json_$TAG.o" -pthread -o "$OUT/fx_cores_test_$TAG"
}
TAGS=()
JOBS=()
for CC in ${FX_CORES_ONE:-g++ clang++ threads}; do
  RUN="$CC"
  if [ "$CC" = "threads" ]; then RUN=g++; fi
  if ! command -v "$RUN" > /dev/null 2>&1; then
    echo "no $RUN here: $CC skipped"
    continue
  fi
  case "$CC" in
    g++) build gcc g++ $FLAGS -pthread & ;;
    clang++) build clang clang++ $FLAGS $CLANG -pthread & ;;
    threads) build threads g++ -std=c++20 -O1 -g -ffp-contract=off -fsanitize=thread -pthread & ;;
  esac
  JOBS+=($!)
  TAGS+=("$CC")
done
for J in "${JOBS[@]}"; do wait "$J"; done
STATUS=0
for CC in "${TAGS[@]}"; do
  TAG="$CC"
  SHARE=1
  if [ "$CC" = "g++" ]; then TAG=gcc; elif [ "$CC" = "clang++" ]; then TAG=clang; else SHARE=0.3; fi
  JOBS=()
  for BATTLE in land air sea raid; do
    TSAN_OPTIONS="halt_on_error=1" nice -n 10 "$OUT/fx_cores_test_$TAG" "$ROOT/Content/Effects/battle-fx.json" "$ROOT/Content/Effects" "$BATTLE" "$SHARE" > "$OUT/$BATTLE-$TAG.txt" 2>&1 & JOBS+=($!)
  done
  for J in "${JOBS[@]}"; do wait "$J" || STATUS=1; done
  echo "== fx_cores_test, $CC"
  cat "$OUT/land-$TAG.txt" "$OUT/air-$TAG.txt" "$OUT/sea-$TAG.txt" "$OUT/raid-$TAG.txt"
done
if [ "$STATUS" -eq 0 ]; then echo "fx_cores: all passed, in $OUT"; else echo "fx_cores: FAILED, in $OUT"; fi
exit $STATUS
