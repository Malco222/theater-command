#!/bin/bash
# The cloud test of a beet field's folded leaves only near the eye (tc.Speed.LeavesNear, Battle/LandLeavesNear.h): the
# game's own LandField, LandCarpet and LandLeavesNear, no engine. What it holds stands at the top of
# land_leaves_near_test.cpp.
# Usage: Tools/land_leaves_near/run.sh [normandy recording.json]
# The lands' rows are those of the update of 26 December 2026 unless LAND_FIELD_TRIAL says other.
# About two minutes to build and one to run; with clang++ about, once more. LAND_LEAVES_NEAR_CORES=folder: objects of the
# cores built before (folder/gcc and folder/clang, as Tools/land_blades_near leaves them) are taken as they are.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LEAVES_NEAR_OUT:-${TMPDIR:-/tmp}/land_leaves_near}"
mkdir -p "$OUT"
CORES="LandJson LandFeed LandPlay LandCrater LandField LandHouse LandTree LandGrass LandTrench LandRiver LandSteppe LandScape LandDesert LandMed LandTropic LandFarm LandSnow LandDry LandAsia LandAmerica LandPlain LandCity LandSight"
build() {
  # (each core to its own object, four at a time: the field's file alone takes a minute)
  local Cxx="$1" To="$2"
  mkdir -p "$To"
  if [ -n "${LAND_LEAVES_NEAR_CORES:-}" ]; then
    for C in $CORES; do cp "$LAND_LEAVES_NEAR_CORES/$(basename "$To")/$C.o" "$To/$C.o"; done
  else
    printf '%s\n' $CORES | xargs -P 4 -I{} "$Cxx" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -c "$SRC/Battle/{}.cpp" -o "$To/{}.o"
  fi
  "$Cxx" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -c "$HERE/land_leaves_near_test.cpp" -o "$To/test.o"
  "$Cxx" -O2 "$To"/*.o -o "$To/land_leaves_near_test"
}
if [ "$#" -eq 0 ]; then
  set -- "$ROOT/Content/Data/LandBattles/normandy-1944.json"
fi
build "${CXX:-g++}" "$OUT/gcc"
"$OUT/gcc/land_leaves_near_test" "$@" | tee "$OUT/first.txt"
# (The Mac builds with clang, which reads a shadowed name and an unused one more strictly: built with it too where it is
# here, and it must say the same, line for line.)
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
if [ -z "${CXX:-}" ] && [ -n "$CLANG" ]; then
  build "$CLANG" "$OUT/clang"
  "$OUT/clang/land_leaves_near_test" "$@" > "$OUT/clang.txt"
  tail -1 "$OUT/clang.txt"
  cmp "$OUT/first.txt" "$OUT/clang.txt" && echo "clang++ says the same as g++, line for line"
fi
