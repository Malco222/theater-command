#!/bin/bash
# The cloud test of the far shell holes without their loose soil (tc.Speed.FarHolesBare, Battle/LandCraterFar.h): the game's
# own LandCrater, LandCraterFar, LandFeed, LandPlay and LandField, no engine. Both recordings are played and every piece of
# the holes is looked at every 30 s of battle; what it holds stands at the top of land_crater_far_test.cpp.
# Usage: Tools/land_crater_far/run.sh [recording.json ...]   (default: Normandy and Prokhorovka)
# The field's looks are the recording's own unless LAND_FIELD_TRIAL (and LAND_FIELD_LOOK, LAND_FIELD_SNOW, ...) say more.
# About two minutes to build and a quarter of a minute to run; with clang++ about, once more.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_CRATER_FAR_OUT:-${TMPDIR:-/tmp}/land_crater_far}"
mkdir -p "$OUT"
CORES="LandJson LandFeed LandPlay LandCrater LandField LandHouse LandTree LandGrass LandTrench LandRiver LandSteppe LandScape LandDesert LandMed LandTropic LandFarm LandSnow LandDry LandAsia LandAmerica LandPlain LandCity LandSight"
build() {
  # (each core to its own object, four at a time: the field's file alone takes a minute)
  local Cxx="$1" To="$2"
  mkdir -p "$To"
  printf '%s\n' $CORES | xargs -P 4 -I{} "$Cxx" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -c "$SRC/Battle/{}.cpp" -o "$To/{}.o"
  "$Cxx" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -c "$HERE/land_crater_far_test.cpp" -o "$To/test.o"
  "$Cxx" -O2 "$To"/*.o -o "$To/land_crater_far_test"
}
if [ "$#" -eq 0 ]; then
  set -- "$ROOT/Content/Data/LandBattles/normandy-1944.json" "$ROOT/Content/Data/LandBattles/prokhorovka-1943.json"
fi
build "${CXX:-g++}" "$OUT/gcc"
"$OUT/gcc/land_crater_far_test" "$@" | tee "$OUT/first.txt"
# (The Mac builds with clang, which reads a shadowed name and an unused one more strictly: built with it too where it is
# here, and it must find the same holes, the same loose soil and the same bare levels. Counts only: the two compilers lay
# a hole's middle and its lumps' tops up to 3 cm apart, see the test's "(lengths)" line.)
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
if [ -z "${CXX:-}" ] && [ -n "$CLANG" ]; then
  build "$CLANG" "$OUT/clang"
  "$OUT/clang/land_crater_far_test" "$@" > "$OUT/clang.txt"
  tail -1 "$OUT/clang.txt"
  cmp <(grep -v "checks\|(lengths)" "$OUT/first.txt") <(grep -v "checks\|(lengths)" "$OUT/clang.txt") && echo "clang++ finds the same holes and the same bare levels as g++"
fi
