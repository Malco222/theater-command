#!/bin/bash
# A convoy's night, live: the cloud test. The game's own code for the night's clock (Battle/SeaNightClock), the show and its
# leaps over the empty hours (SeaShow::Leap), the desk and the camera, built as strictly as the Mac builds it, plays whole
# nights against the game's own rules (the bundle in Content/Rules, run by ../sea_live/serve.mjs), and holds the picture to
# what it owes: nothing worth seeing is cut over, it is shown second for second, no ship jumps but at a cut, and after a cut
# every ship lies where the battle has her.
#
#     Tools/sea_night/run.sh [out folder]          (default ${TMPDIR:-/tmp}/sea_night_run; about 5 minutes on three cores)
#     SEA_NIGHT_SHORT=1 Tools/sea_night/run.sh     (the small checks and two nights)
#     SEA_NIGHT_WORDS=1 ...                        (every cut and every five seconds, a line each, in the out folder's .txt files)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/sea_night_run}"
mkdir -p "$OUT/obj"
UNITS=(Battle/SeaNightClock Battle/SeaLive Battle/ConvoyDesk Battle/SeaLiveEye Battle/SeaDeckEye Battle/SeaDirector Battle/SeaPlunge Battle/SeaSoak Battle/SeaRush Battle/FleetSpray Battle/SeaAdmiral Battle/SeaAdmiralPaint Battle/LandTags
  Battle/SeaShow Battle/ShipGuns Battle/SeaFeed Battle/AirFeed Battle/FreeEye Battle/SeaFreeEyeGlue Battle/ConvoyLooksCore Battle/Fates Effects/TheaterFxCore Battle/SeaUnderCore Battle/SeaUnderTale Battle/SeaUnderFilm Battle/SeaUnderLive)
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"
printf '%s\n' "${UNITS[@]}" | xargs -P3 -I{} sh -c "nice -n 10 ${CXX:-g++} $FLAGS -ffunction-sections -I'$SRC' -c '$SRC/{}.cpp' -o '$OUT/obj/'\$(basename {}).o"
nice -n 10 "${CXX:-g++}" $FLAGS -I"$SRC" "$HERE/night_test.cpp" "$OUT/obj"/*.o -Wl,--gc-sections -o "$OUT/night_test"
"$OUT/night_test" small
night() { # night ROLE NIGHT SEED [SPEED] [FRAMES A SECOND]
  local NAME; NAME="$(echo "$*" | tr ' ' '-')"
  if [ "$NAME" = att-first-pack-7 ]; then export SEA_NIGHT_HAND=1; fi # (he takes the camera in this one)
  if "$OUT/night_test" play "$HERE/../sea_live/serve.mjs" "$ROOT/Content/Rules/campaign-rules.js" "$@" > "$OUT/$NAME.txt" 2>&1; then
    grep "dawn to card\|seen as it happens" "$OUT/$NAME.txt"
  else
    echo "FAILED $*"; grep -v "^    \| s  battle " "$OUT/$NAME.txt" || true; return 1
  fi
}
export -f night; export OUT HERE ROOT
NIGHTS=("att first-pack 7" "att trained 6" "def hunted 5")
if [ -z "${SEA_NIGHT_SHORT:-}" ]; then
  NIGHTS+=("def first-pack 3" "att radar 11" "def radar 4" "att winter 2" "def winter 9" "def trained 8" "att hunted 12" "att first-pack 21 4" "def trained 22 2 60")
fi
printf '%s\n' "${NIGHTS[@]}" | xargs -P3 -I{} bash -c 'night {}' || { echo "sea_night: FAILED"; exit 1; }
echo "sea_night: all passed"
