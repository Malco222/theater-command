#!/bin/bash
# The cloud tests of tc.Speed.PlainSea (waste, 26 December 2026): the battles' sea without the paint that never shows. No engine:
#   paint_test.py: the five plainer forms Tools/build_content.py makes, each worked out beside M_StageSea itself on made-up points
#     of water where the game lays it: the same numbers (needs numpy);
#   plain_sea_test.cpp: Battle/PlainSea.h alone, the sea cut into blocks and which of them take the far form (both compilers, line
#     for line alike);
#   sea_laid_test.cpp: the game's own BuildSea and DressSea, cut out of Battle/AirStage.cpp (sea_cut.py) and laid on stand-ins for
#     the engine (sea_stand_in.h), under the address checker: the same water in blocks as in one sheet, each in the right paint.
# Each tells at its top what it holds. Under half a minute.
# Usage: Tools/plain_sea/run.sh [eyes]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${PLAIN_SEA_OUT:-${TMPDIR:-/tmp}/plain_sea}"
mkdir -p "$OUT"
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"

blocks() {
  "$1" -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I"$SRC" "$HERE/plain_sea_test.cpp" -o "$OUT/plain_sea_$2" && "$OUT/plain_sea_$2" "${3:-4000}" > "$OUT/plain_sea_$2.txt"
}
laid() {
  python3 -I -B "$HERE/sea_cut.py" "$SRC" "$OUT/cut" && "${CXX:-g++}" -std=c++20 -O1 -g -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -fsanitize=address,undefined -fno-sanitize-recover=undefined \
    -I"$OUT/cut" -I"$HERE" -I"$SRC" "$HERE/sea_laid_test.cpp" -o "$OUT/sea_laid" && "$OUT/sea_laid"
}

Failed=0
python3 -I -B "$HERE/paint_test.py" > "$OUT/paint.txt" & Paint=$!
laid > "$OUT/laid.txt" & Laid=$!
if [ -z "${CXX:-}" ] && [ -n "$CLANG" ]; then
  blocks "$CLANG" clang "$@" & Second=$!
fi
blocks "${CXX:-g++}" gcc "$@" || Failed=1
wait "$Paint" || Failed=1
wait "$Laid" || Failed=1
if [ -n "${Second:-}" ]; then wait "$Second" || Failed=1; fi
cat "$OUT/paint.txt" "$OUT/plain_sea_gcc.txt" "$OUT/laid.txt"
if [ -n "${Second:-}" ]; then
  cmp "$OUT/plain_sea_gcc.txt" "$OUT/plain_sea_clang.txt" && echo "clang++ says the same as g++, line for line" || Failed=1
fi
exit "$Failed"
