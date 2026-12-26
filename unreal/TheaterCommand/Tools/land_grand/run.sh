#!/bin/bash
# The two cameras that show how big a land battle is, tried on whole battles with no engine: his own battle's opening
# (Battle/LandReveal, the trial word "grandopen") and the film's grand shots (Battle/LandEyeGrand.cpp, "grandshots").
# land_grand_test.cpp says what is held. Then the film with "grandshots" off is held to the one it was: a digest of every
# pose of the whole film, beside the one kept here.
#
#   Tools/land_grand/run.sh                      two recordings, with g++ and (where it is here) clang++; 10 minutes on 4 cores
#   Tools/land_grand/run.sh <recording.json | folder of a live battle> ...   those (Tools/land_live writes such folders)
#   LAND_GRAND_ONE=1 Tools/land_grand/run.sh ... with g++ alone
#   LAND_GRAND_LOOKS=1 Tools/land_grand/run.sh ... on the field with all its looks on (Tools/land_film/words.sh), as the game lays it
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_GRAND_OUT:-${TMPDIR:-/tmp}/land_grand}"
. "$ROOT/Tools/land_field/field_files.sh"
B="$SRC/Battle"
CORES="$LAND_FIELD_FILES $B/LandJson.cpp $B/LandFeed.cpp $B/LandPlay.cpp $B/LandSight.cpp $B/LandCrater.cpp $B/LandEye.cpp $B/LandEyeGrand.cpp $B/LandGeneralEye.cpp $B/LandReveal.cpp $B/LandFront.cpp $B/LandPall.cpp $B/LandVeil.cpp $B/LandGrassFire.cpp"
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
[ -n "${LAND_GRAND_ONE:-}" ] && CLANG=""
one() {
  CC="$1"; F="$2"; O="$OUT/o-$(basename "$CC")"; mkdir -p "$O"
  MORE=""
  case "$F" in *LandReveal.cpp|*LandEyeGrand.cpp) MORE="-Wconversion -Wno-sign-conversion";; esac
  case "$CC" in *clang*) MORE="$MORE -Wshadow-field -Wunreachable-code-aggressive";; esac
  "$CC" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror $MORE -I"$SRC" -I"$HERE" -c "$F" -o "$O/$(basename "$F" .cpp).o"
}
export -f one; export OUT SRC HERE
unset LAND_FIELD_TRIAL
if [ -n "${LAND_GRAND_LOOKS:-}" ]; then . "$ROOT/Tools/land_film/words.sh"; export LAND_FIELD_TRIAL="$LAND_FILM_WORDS,fieldfires"; fi
for CC in g++ ${CLANG:+"$CLANG"}; do
  printf '%s\n' "$HERE/land_grand_test.cpp" "$HERE/land_grand_digest.cpp" $CORES | xargs -P"${JOBS:-4}" -I{} bash -c 'one "$0" {}' "$CC"
  O="$OUT/o-$(basename "$CC")"; ALL=""; for F in $CORES; do ALL="$ALL $O/$(basename "$F" .cpp).o"; done
  "$CC" "$O/land_grand_test.o" $ALL -o "$O/test"
  "$CC" "$O/land_grand_digest.o" $ALL -o "$O/digest"
done
if [ "$#" -eq 0 ]; then set -- "$ROOT/Content/Data/LandBattles/prokhorovka-1943.json" "$ROOT/Content/Data/LandBattles/normandy-1944.json"; fi
STATUS=0
for CC in g++ ${CLANG:+"$CLANG"}; do
  O="$OUT/o-$(basename "$CC")"; echo "== $(basename "$CC")"
  printf '%s\n' "$@" | xargs -P"${JOBS:-4}" -I{} bash -c '"$0/test" check "$1" > "$0/$(basename "$1" .json).txt" 2>&1 || echo "FAILED: $1"' "$O" {} | tee "$O/failed.txt"
  for F in "$@"; do grep -hE "FAIL|^The film|PASS|passed" "$O/$(basename "$F" .json).txt" | cut -c1-300 || true; done
  [ -s "$O/failed.txt" ] && STATUS=1
done
# (the film as it was: the digest of every pose with the row off; a change meant to move the film writes the file anew)
for F in "$@"; do
  KEPT="$HERE/digest-$(basename "$F" .json).txt"
  [ -f "$KEPT" ] || continue
  env -u LAND_FIELD_TRIAL "$OUT/o-g++/digest" "$F" > "$OUT/digest.txt"
  cmp -s "$OUT/digest.txt" "$KEPT" && echo "the film with the row off is the one it was: $(basename "$F" .json)" || { echo "FAILED: the film with the row off is not the one it was: $(basename "$F" .json)"; STATUS=1; }
done
exit $STATUS
