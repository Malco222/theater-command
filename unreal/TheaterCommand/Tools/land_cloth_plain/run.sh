#!/bin/bash
# The cloud test of the far dressed men's plainer body (tc.Speed.PlainMen, Battle/LandClothPlain.h): the game's own LandMen
# and LandClothPlain, no engine. Every soldier file's body is made and looked at beside its farthest size in fourteen poses,
# from sixteen sides, at five heights. What it holds stands at the top of land_cloth_plain_test.cpp.
# Usage: Tools/land_cloth_plain/run.sh [a folder for pictures]   (with one: strips of both bodies, plain-men-*.ppm, in the
# armies' own colours). About half a minute to build and half a minute to run; with clang++ about, once more.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_CLOTH_PLAIN_OUT:-${TMPDIR:-/tmp}/land_cloth_plain}"
mkdir -p "$OUT"
build() {
  "$1" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -pthread "$HERE/land_cloth_plain_test.cpp" "$SRC/Battle/LandMen.cpp" -o "$2"
}
build "${CXX:-g++}" "$OUT/land_cloth_plain_test"
if [ "$#" -gt 0 ]; then
  mkdir -p "$1"
  "$OUT/land_cloth_plain_test" "$ROOT/Content/Models/Soldiers" "$1" "$ROOT/Content/Data/LandBattles/armies.json" | tee "$OUT/first.txt"
else
  "$OUT/land_cloth_plain_test" "$ROOT/Content/Models/Soldiers" | tee "$OUT/first.txt"
fi
# (The Mac builds with clang, which reads a shadowed name and an unused one more strictly: built with it too where it is
# here, and the bodies it makes must come to the same points and triangles.)
if [ -z "${CXX:-}" ] && command -v clang++ >/dev/null 2>&1; then
  build clang++ "$OUT/land_cloth_plain_test_clang"
  "$OUT/land_cloth_plain_test_clang" "$ROOT/Content/Models/Soldiers" > "$OUT/clang.txt"
  tail -1 "$OUT/clang.txt"
  cmp <(grep "bodies made" "$OUT/first.txt") <(grep "bodies made" "$OUT/clang.txt") && echo "clang++ makes the same bodies as g++"
fi
