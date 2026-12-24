#!/bin/bash
# Snow lying on a field: the rules' reckoning (src/battle/land/snow.ts, release 2's snowquiet) held to the 3D game's own
# (Battle/LandScape.cpp), over the whole world, and the battlefields of "a battle of your own" laid both ways (snow_test.cpp).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}/snow"
mkdir -p "$OUT"
"$REPO/node_modules/.bin/esbuild" "$HERE/snow-cases.ts" --bundle --platform=node --format=esm --outfile="$OUT/snow-cases.mjs" --log-level=warning --loader:.json=json
# (the looks his game has on: the ship list's own)
LOOKS="$(grep -oE 'EKind::TrialWord, .*' "$SRC/Release2Ship.cpp" | grep -oE 'TEXT\("[a-z0-9]*"\), true, TEXT' | sed -E 's/TEXT\("([a-z0-9]*)"\).*/\1/' | paste -sd, -)"
echo "the looks on in his game: $LOOKS"
node "$OUT/snow-cases.mjs" "$OUT" ${LOOKS:+"$LOOKS"}
# (each core on its own, four at a time; one that has not changed since is not built again)
mkdir -p "$OUT/obj"
export CXX="${CXX:-g++}" SRC OUT
CORES="LandJson LandFeed LandField LandTree LandGrass LandTrench LandRiver LandHouse LandSteppe LandScape LandDesert LandMed LandTropic LandFarm LandSnow LandDry LandAsia LandAmerica LandPlain LandCity LandSight LandWalkPan LandNight LandCrater LandPlay"
one() {
  if [ -f "$OUT/obj/$1.o" ] && [ -z "$(find "$SRC/Battle" -name '*.h' -newer "$OUT/obj/$1.o" -print -quit)" ] && [ ! "$SRC/Battle/$1.cpp" -nt "$OUT/obj/$1.o" ]; then return 0; fi
  "$CXX" -std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I"$SRC" -c "$SRC/Battle/$1.cpp" -o "$OUT/obj/$1.o"
}
export -f one
echo $CORES | tr ' ' '\n' | xargs -P "${JOBS:-4}" -I{} bash -c 'one {}'
OBJ=""
for N in $CORES; do OBJ="$OBJ $OUT/obj/$N.o"; done
"$CXX" -std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/snow_test.cpp" $OBJ -o "$OUT/snow_test"
"$OUT/snow_test" "$OUT"
