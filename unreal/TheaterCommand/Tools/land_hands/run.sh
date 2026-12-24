#!/bin/bash
# Crews whose hands do the work (release 2, the trial word "crewhands"): the rules fight two battles with guns and gun
# teams (Tools/land_live/deltas.ts), and the game's own code (Battle/LandHands with LandMen, LandKit and LandFeed, no
# engine) plays their crews at the work (land_hands_test.cpp); then their first 90 seconds twice more with every other
# army's machine guns and mortars in the teams' hands, so that each of the sixteen kinds is served.
# Usage: Tools/land_hands/run.sh
# LAND_HANDS_FIGHT=1 fights the battles again (else those in the out folder are used where they are there).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_HANDS_OUT:-${TMPDIR:-/tmp}/land_hands}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$SRC"
STRICT="-Wconversion -Wno-sign-conversion"
FIELD="LandField LandHouse LandTree LandGrass LandTrench LandRiver LandSteppe LandScape LandDesert LandMed LandTropic LandFarm LandSnow LandDry LandAsia LandAmerica LandPlain LandCity LandJson"
SOURCES="LandHands LandCrewEye LandMen LandMenCrouch LandFeed LandKit Fates LandCrater LandTeamGun $FIELD"
# (each file its own compiler, four side by side; only what changed)
build() {
  local CC="$1" TAG="$2" EXTRA="${3:-}"
  local NEWEST; NEWEST="$(ls -t "$SRC"/Battle/*.h)"; NEWEST="${NEWEST%%$'\n'*}"
  { for S in $SOURCES; do echo "$SRC/Battle/$S.cpp"; done; echo "$HERE/land_hands_test.cpp"; } | while read -r S; do
    local O="$OUT/$(basename "$S" .cpp)$TAG.o" HARD=""
    if [ "$O" -nt "$S" ] && [ "$O" -nt "$NEWEST" ]; then continue; fi
    case "$S" in */LandHands.cpp|*/LandCrewEye.cpp|*/LandMen.cpp) HARD="$STRICT";; esac
    echo "$CC $FLAGS $EXTRA $HARD -c $S -o $O"
  done | xargs -r -P 4 -I{} sh -c '{}'
  local OBJECTS=""
  for S in $SOURCES land_hands_test; do OBJECTS="$OBJECTS $OUT/$S$TAG.o"; done
  $CC $OBJECTS -pthread -o "$OUT/land_hands_test$TAG"
}
build "${CXX:-g++}" ""
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then build clang++ _clang -Wunreachable-code-aggressive; fi
"$REPO/node_modules/.bin/esbuild" "$ROOT/Tools/land_live/deltas.ts" --bundle --platform=node --format=esm --outfile="$OUT/deltas.mjs" --log-level=warning
export LAND_LIVE_SWITCHES="fallen,blast,teams,atguns,facing,stand,escort,mech,spg,td,cars,aa,light,life,tankmind,tankmg,pierce,runs,longshot,exits,teamwork,trucks,sight,ownkit,crossing"
export LAND_LIVE_CAMPAIGN=1
JOBS=""
one() {
  if [ ! -f "$OUT/$1/whole.json" ] || [ -n "${LAND_HANDS_FIGHT:-}" ]; then node "$OUT/deltas.mjs" "$OUT/$1" "$1" "$2" none 1.7; fi
  "$OUT/land_hands_test" "$ROOT/Content" "$OUT/$1" || return 1
  local N
  for N in $3; do
    echo "$1, every kind of weapon from number $N on:"
    "$OUT/land_hands_test" "$ROOT/Content" "$OUT/$1" --every "$N" --to 90 || return 1
  done
}
STATUS=0
one normandy-1944 11 "0" > "$OUT/normandy.log" 2>&1 & JOBS="$JOBS $!:normandy"
one prokhorovka-1943 3 "3" > "$OUT/prokhorovka.log" 2>&1 & JOBS="$JOBS $!:prokhorovka"
for J in $JOBS; do
  wait "${J%%:*}" || STATUS=1
  cat "$OUT/${J##*:}.log"
done
exit $STATUS
