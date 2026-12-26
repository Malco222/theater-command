#!/bin/bash
# Ripe corn and dry grass that catch fire (Battle/LandGrassFire, the row "fieldfires"), with no engine, by g++ and (where
# it is here) clang++; land_grass_fire_test.cpp says what is held. Two minutes on 4 cores the first time.
#
#   Tools/land_grass_fire/run.sh [recording.json ...]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_GRASS_FIRE_OUT:-${TMPDIR:-/tmp}/land_grass_fire}"
. "$ROOT/Tools/land_field/field_files.sh"
. "$ROOT/Tools/land_film/words.sh"
export LAND_FIELD_TRIAL="$LAND_FILM_WORDS"
B="$SRC/Battle"
CORES="$LAND_FIELD_FILES $B/LandJson.cpp $B/LandFeed.cpp $B/LandPlay.cpp $B/LandSight.cpp $B/LandCrater.cpp $B/LandFront.cpp $B/LandPall.cpp $B/LandVeil.cpp $B/LandGrassFire.cpp"
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
one() {
  CC="$1"; F="$2"; O="$OUT/o-$(basename "$CC")"; mkdir -p "$O"
  MORE=""
  case "$CC" in *clang*) MORE="-Wshadow-field -Wunreachable-code-aggressive";; esac
  I="$O/$(basename "$F" .cpp).o"
  # (built again only where a file it reads is newer than it, or where another copy of the tree left it here)
  if [ -f "$I" ] && [ -f "$I.d" ] && grep -qF " $F" "$I.d" && ! sed 's/^[^:]*://; s/\\$//' "$I.d" | tr ' ' '\n' | grep -v '^$' | while read -r D; do [ "$D" -nt "$I" ] && echo newer; done | grep -q newer; then return 0; fi
  "$CC" -MMD -MF "$I.d" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror $MORE -I"$SRC" -c "$F" -o "$I"
}
export -f one; export OUT SRC
for CC in g++ ${CLANG:+"$CLANG"}; do
  printf '%s\n' "$HERE/land_grass_fire_test.cpp" $CORES | xargs -P"${JOBS:-4}" -I{} bash -c 'one "$0" {}' "$CC"
  O="$OUT/o-$(basename "$CC")"; ALL=""; for F in $CORES; do ALL="$ALL $O/$(basename "$F" .cpp).o"; done
  "$CC" "$O/land_grass_fire_test.o" $ALL -o "$O/test"
done
if [ "$#" -eq 0 ]; then set -- "$ROOT/Content/Data/LandBattles/prokhorovka-1943.json" "$ROOT/Content/Data/LandBattles/normandy-1944.json"; fi
STATUS=0
for CC in g++ ${CLANG:+"$CLANG"}; do
  echo "== $(basename "$CC")"
  "$OUT/o-$(basename "$CC")/test" "$@" || STATUS=1
done
exit $STATUS
