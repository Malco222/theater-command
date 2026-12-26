#!/bin/bash
# The cloud test of the paddy's single blades only near the eye (tc.Speed.BladesNear, Battle/LandBladesNear.h): the game's
# own LandField, LandGrass, LandCarpet and LandBladesNear, no engine. Rice country in five places and months and six
# other lands are built, the patch of rice is made lean, and a carpet with the line is walked beside one without it;
# what it holds stands at the top of land_blades_near_test.cpp.
# Usage: Tools/land_blades_near/run.sh [normandy recording.json [steppe recording.json]]
# The lands' rows are those of the update of 26 December 2026 unless LAND_FIELD_TRIAL says other.
# About two minutes to build and a minute to run; with clang++ about, once more.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_BLADES_NEAR_OUT:-${TMPDIR:-/tmp}/land_blades_near}"
mkdir -p "$OUT"
CORES="LandJson LandFeed LandPlay LandCrater LandField LandHouse LandTree LandGrass LandTrench LandRiver LandSteppe LandScape LandDesert LandMed LandTropic LandFarm LandSnow LandDry LandAsia LandAmerica LandPlain LandCity LandSight"
build() {
  # (each core to its own object, four at a time: the field's file alone takes a minute)
  local Cxx="$1" To="$2"
  mkdir -p "$To"
  printf '%s\n' $CORES | xargs -P 4 -I{} "$Cxx" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -c "$SRC/Battle/{}.cpp" -o "$To/{}.o"
  "$Cxx" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -c "$HERE/land_blades_near_test.cpp" -o "$To/test.o"
  "$Cxx" -O2 "$To"/*.o -o "$To/land_blades_near_test"
}
if [ "$#" -eq 0 ]; then
  set -- "$ROOT/Content/Data/LandBattles/normandy-1944.json" "$ROOT/Content/Data/LandBattles/prokhorovka-1943.json"
fi
build "${CXX:-g++}" "$OUT/gcc"
"$OUT/gcc/land_blades_near_test" "$@" | tee "$OUT/first.txt"
# (The Mac builds with clang, which reads a shadowed name and an unused one more strictly: built with it too where it is
# here, and it must say the same, line for line.)
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
if [ -z "${CXX:-}" ] && [ -n "$CLANG" ]; then
  build "$CLANG" "$OUT/clang"
  "$OUT/clang/land_blades_near_test" "$@" > "$OUT/clang.txt"
  tail -1 "$OUT/clang.txt"
  cmp "$OUT/first.txt" "$OUT/clang.txt" && echo "clang++ says the same as g++, line for line"
fi
