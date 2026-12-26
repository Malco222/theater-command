#!/bin/bash
# The knock-down's cloud test (release 2, the "knockdown" look): builds Battle/LandTopple (the game's own code, no
# engine) and this test with the Mac's strict warnings on both compilers where they are here, the field, feed, sight,
# shell-hole and vehicle cores it reads with their own tests' flags, and drives each recording's vehicles over its field
# laid blind, as a battle played by hand lays it. See land_topple_test.cpp for what is checked.
# LAND_TOPPLE_SHOT="x y t bearing distance up" paints that place before, during and after, LAND_TOPPLE_ONLY=K one of them.
# Usage: Tools/land_topple/run.sh [recording.json ...]   (default: every recording)
# LAND_TOPPLE_BIG=1: with the look "bigtrees" (young trees in the woods, the trees too thick for a vehicle stand).
# LAND_TOPPLE_TRUNKS=<folder>: writes the field's trunks there, for Tools/land_record (LAND_RECORD_TRUNKS).
# LAND_TOPPLE_OUT: the out folder; LAND_TOPPLE_CLANG=0: g++ alone.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_TOPPLE_OUT:-${TMPDIR:-/tmp}/land_topple}"
mkdir -p "$OUT/obj"
STRICT="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I$SRC"
CORE_FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$SRC"
CORES="LandJson LandFeed LandPlay LandSight LandCrater LandKit Fates LandField LandTree LandGrass LandTrench LandRiver LandDay LandDome LandHouse LandSteppe LandScape LandDesert LandMed LandTropic LandFarm LandSnow LandDry LandAsia LandAmerica LandPlain LandCity"
# (a core is compiled again only when it or a header is newer than its object)
# (sed reads the whole list: head would close the pipe early, and with pipefail that ends the script now and then)
NEWEST="$(ls -t "$SRC"/Battle/Land*.h "$SRC"/Battle/Fates.h | sed -n 1p)"
build() {
  local CXX="$1" TAG="$2" EXTRA="$3" OBJS=() JOBS=()
  for C in $CORES; do
    local O="$OUT/obj/$C.$TAG.o" S="$SRC/Battle/$C.cpp"
    OBJS+=("$O")
    if [ ! -f "$O" ] || [ "$S" -nt "$O" ] || { [ "$NEWEST" -nt "$O" ] && [ -z "${LAND_TOPPLE_QUICK:-}" ]; }; then
      JOBS+=("$CXX $CORE_FLAGS $EXTRA -c $S -o $O")
    fi
  done
  JOBS+=("$CXX $STRICT $EXTRA -c $SRC/Battle/LandTopple.cpp -o $OUT/obj/LandTopple.$TAG.o")
  JOBS+=("$CXX $CORE_FLAGS $EXTRA -c $HERE/land_topple_test.cpp -o $OUT/obj/land_topple_test.$TAG.o")
  JOBS+=("$CXX -std=c++20 -O2 -Wall -Wextra -Werror -Wno-unused-function $EXTRA -I$SRC -c $HERE/land_topple_picture.cpp -o $OUT/obj/land_topple_picture.$TAG.o")
  printf '%s\n' "${JOBS[@]}" | xargs -P "$(nproc)" -I{} sh -c '{}' || { echo "FAIL: a compile failed ($TAG)"; exit 1; }
  $CXX "$OUT/obj/land_topple_test.$TAG.o" "$OUT/obj/land_topple_picture.$TAG.o" "$OUT/obj/LandTopple.$TAG.o" "${OBJS[@]}" -pthread -o "$OUT/land_topple_test_$TAG"
}
build "${CXX:-g++}" gcc ""
CLANG="$(command -v clang++ || true)"
[ "${LAND_TOPPLE_CLANG:-1}" = 0 ] && CLANG=""
if [ -n "$CLANG" ]; then
  build "$CLANG" clang "-Wunreachable-code-aggressive"
fi
if [ "$#" -eq 0 ]; then
  set -- "$ROOT/Content/Data/LandBattles/normandy-1944.json" "$ROOT/Content/Data/LandBattles/prokhorovka-1943.json"
fi
STATUS=0
"$OUT/land_topple_test_gcc" "$ROOT/Content" "$OUT" "$@" | tee "$OUT/gcc.log" || STATUS=1
if [ -n "$CLANG" ]; then
  LAND_TOPPLE_SHOT= "$OUT/land_topple_test_clang" "$ROOT/Content" "$OUT" "$@" > "$OUT/clang.log" || STATUS=1
  echo "clang: $(tail -n 1 "$OUT/clang.log")"
fi
exit $STATUS
