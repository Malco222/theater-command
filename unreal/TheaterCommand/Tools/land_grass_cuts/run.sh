#!/bin/bash
# The cloud test of the grass's and the corn's cards drawn in to their blades (Battle/LandGrassCuts.h, LandGrass::DrawIn):
# the game's own LandGrass, no engine; what it holds stands at the top of land_grass_cuts_test.cpp. Then the outlines are
# laid on the picture itself: no blade lies outside (Tools/land_look/make_grass_cuts.py --check, where Python has numpy and
# Pillow). Usage: Tools/land_grass_cuts/run.sh   (some ten seconds; with clang++ about, once more)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_GRASS_CUTS_OUT:-${TMPDIR:-/tmp}/land_grass_cuts}"
mkdir -p "$OUT"
build() {
  "$1" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/land_grass_cuts_test.cpp" "$SRC/Battle/LandGrass.cpp" -o "$2"
}
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
build "${CXX:-g++}" "$OUT/gcc"
"$OUT/gcc"
if [ -z "${CXX:-}" ] && [ -n "$CLANG" ]; then
  build "$CLANG" "$OUT/clang"
  "$OUT/clang" | tail -1
fi
if python3 -c 'import numpy, PIL' 2>/dev/null; then
  python3 "$ROOT/Tools/land_look/make_grass_cuts.py" --check
else
  echo "(no numpy or Pillow here: the outlines were not laid on the picture; tests/waste-grass-cuts.test.ts does it too)"
fi
