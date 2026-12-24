#!/bin/bash
# The painters' own threads in an air battle (Battle/AirHands.h; AIR-SCENE.md item 165), their cloud test: built with g++ and
# clang++ under the strict flags, then with the thread sanitizer and with the address sanitizer.
#
#     Tools/air_hands/run.sh [out folder]          (default ${TMPDIR:-/tmp}/air_hands)
#
# What it checks: air_hands_test.cpp's head. The engine's side of it (Battle/AirBands.cpp) only the game's own build compiles.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/air_hands}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -pthread -Wall -Wextra -Wshadow -Wconversion -Werror"
one() { # one NAME COMPILER MORE...
  local name="$1" cc="$2"
  shift 2
  if ! command -v "$cc" > /dev/null 2>&1; then
    echo "no $cc here: skipped"
    return
  fi
  $cc $FLAGS "$@" -I"$SRC" "$HERE/air_hands_test.cpp" -o "$OUT/air_hands_test_$name" && "$OUT/air_hands_test_$name"
}
# (the four builds side by side; the runs are mostly sleeps)
NAMES=(gcc clang threads address)
PIDS=()
one gcc g++ > "$OUT/gcc.txt" 2>&1 & PIDS+=($!)
one clang clang++ > "$OUT/clang.txt" 2>&1 & PIDS+=($!)
one threads g++ -g -fsanitize=thread > "$OUT/threads.txt" 2>&1 & PIDS+=($!)
one address g++ -g -fsanitize=address,undefined > "$OUT/address.txt" 2>&1 & PIDS+=($!)
STATUS=0
for K in "${!NAMES[@]}"; do
  wait "${PIDS[$K]}" || STATUS=1
  echo "== air_hands_test, ${NAMES[$K]}"
  cat "$OUT/${NAMES[$K]}.txt"
done
exit $STATUS
