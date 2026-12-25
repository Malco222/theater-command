#!/bin/bash
# The film camera of a live sea battle (Battle/SeaDirector): the cloud test. It films whole battles, fought by the game's own
# rules, from the first minute to the last, and the film is held to what a film owes: she is in the picture, the guns fire while
# they are looked at, no jolt, no shot too short or too long, nothing seen from inside a ship. Each battle twice: as it was, and
# with the grand shots (the row "seagrand", Battle/SEA-GRAND.md); and one of them with N pressed in the filmed quiet before the
# first gun.
#
#     Tools/sea_director/run.sh [out folder]      (default ${TMPDIR:-/tmp}/sea_director_run; about 3 minutes on three cores)
#     SEA_DIRECTOR_WORDS=1 ...                    (every shot of every battle, a line each, in the out folder's .txt files)
#
# frames-*.txt in the out folder hold each shot's picture, two and a half seconds into it: the eye and every ship.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/sea_director_run}"
mkdir -p "$OUT/obj"
UNITS=(Battle/SeaDirector Battle/SeaGrand Battle/SeaDayCore Battle/SeaLive Battle/SeaLiveEye Battle/SeaAdmiral Battle/SeaAdmiralPaint Battle/LandTags Battle/SeaShow Battle/ShipGuns
  Battle/SeaFeed Battle/AirFeed Battle/FreeEye Battle/SeaFreeEyeGlue Battle/ConvoyLooksCore Battle/Fates Effects/TheaterFxCore)
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"
printf '%s\n' "${UNITS[@]}" | xargs -P3 -I{} sh -c "nice -n 10 ${CXX:-g++} $FLAGS -ffunction-sections -I'$SRC' -c '$SRC/{}.cpp' -o '$OUT/obj/'\$(basename {}).o"
nice -n 10 "${CXX:-g++}" $FLAGS -I"$SRC" "$HERE/film_test.cpp" "$OUT/obj"/*.o -Wl,--gc-sections -o "$OUT/film_test"
film() { # film PLACE SIZE SIDE SEED HIS THEIRS PACE [grand [skip]]
  local NAME; NAME="$(echo "$*" | tr ' ' '-')"
  if "$OUT/film_test" "$ROOT/Tools/sea_live/serve.mjs" "$ROOT/Content/Rules/campaign-rules.js" "${@:1:7}" "$OUT/frames-$NAME.txt" "${@:8}" > "$OUT/$NAME.txt" 2>&1; then
    grep " shots of " "$OUT/$NAME.txt"
  else
    echo "FAILED $*"; cat "$OUT/$NAME.txt"; return 1
  fi
}
export -f film; export OUT ROOT
BATTLES=("0 0 att 7 UK GER 1" "2 1 att 3 USA JAP 1" "1 2 def 5 UK ITA 2" "4 0 att 11 JAP USA 1" "6 3 def 14 GER UK 1" "3 1 att 8 ITA UK 0" \
  "5 2 att 21 USA JAP 2" "0 3 def 33 UK GER 4")
printf '%s\n' "${BATTLES[@]}" "${BATTLES[@]/%/ grand}" "0 0 att 7 UK GER 1 grand skip" | xargs -P3 -I{} bash -c 'film {}' || { echo "sea_director: FAILED"; exit 1; }
echo "sea_director: all passed"
