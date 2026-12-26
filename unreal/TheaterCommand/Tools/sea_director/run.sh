#!/bin/bash
# The film camera of a live sea battle (Battle/SeaDirector): the cloud test. It films whole battles, fought by the game's own
# rules, from the first minute to the last, and the film is held to what a film owes: she is in the picture, the guns fire while
# they are looked at, no jolt, no shot too short or too long, nothing seen from inside a ship. Each battle twice: as it was, and
# with the grand shots (the row "seagrand", Battle/SEA-GRAND.md); one of them with N pressed in the filmed quiet before the first
# gun; and six with the shots among the ships' men (the row "seaaboard", Battle/SeaAboard.h),
# as the light guns were built and again with guns that turn after the planes (the row "seagunsturn", Battle/ShipGunMounts.h);
# and all eight with a ship's last moments, the long glasses and the opening sweep (the row "seaepic"), and six with those and
# the shots among the men; and all eight with everything and the water over the bow and on deck (the row "seadrench"), one of them
# with that alone, and all eight once more with ships that the waves carry (the row "hullsea", Battle/HullSeaRide.h), and again
# with the hits and the hose parties filmed from the deck they are on (the row "seadamage", Battle/SeaDamage.h).
#
#     Tools/sea_director/run.sh [out folder]      (default ${TMPDIR:-/tmp}/sea_director_run; about 7 minutes on four cores)
#     SEA_DIRECTOR_WORDS=1 ...                    (every shot of every battle, a line each, in the out folder's .txt files)
#
# frames-*.txt in the out folder hold each shot's picture, two and a half seconds into it: the eye and every ship.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/sea_director_run}"
mkdir -p "$OUT/obj"
UNITS=(Battle/SeaDirector Battle/SeaGrand Battle/SeaDayCore Battle/SeaLive Battle/SeaLiveEye Battle/SeaDeckEye Battle/SeaAdmiral Battle/SeaAdmiralPaint Battle/LandTags Battle/SeaShow Battle/ShipGuns
  Battle/SeaFeed Battle/AirFeed Battle/FreeEye Battle/SeaFreeEyeGlue Battle/ConvoyLooksCore Battle/Fates Effects/TheaterFxCore Battle/SeaAboard Battle/SeaDamage Battle/SeaPlunge Battle/SeaSoak Battle/SeaRush)
# (what the ships' models and their crews are read with, built with fewer questions asked: their own tests ask them)
SHIPS=(Battle/ShipDecks Battle/ShipGunMounts Battle/ShipFineCore Battle/ShipPaintCore Battle/LandJson Battle/ShipCrewCore Battle/ShipCrewStations Battle/ShipCrewMen Battle/SeaSailors Battle/LandMen Battle/LandHands
  Battle/LandTeamGun Battle/LandKit Battle/LandFeed Battle/ShipCrewFleet Battle/FleetSpray
  Battle/HullSea Battle/HullSeaRide Battle/HullWash Battle/FleetWake)
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"
printf '%s\n' "${UNITS[@]}" | xargs -P4 -I{} sh -c "nice -n 10 ${CXX:-g++} $FLAGS -ffunction-sections -I'$SRC' -c '$SRC/{}.cpp' -o '$OUT/obj/'\$(basename {}).o"
printf '%s\n' "${SHIPS[@]}" | xargs -P4 -I{} sh -c "nice -n 10 ${CXX:-g++} -std=c++20 -O2 -ffunction-sections -I'$SRC' -c '$SRC/{}.cpp' -o '$OUT/obj/'\$(basename {}).o"
# (first how a ship goes down, which the stage lays her by and the camera films her by: a second)
"${CXX:-g++}" $FLAGS -I"$SRC" "$HERE/end_test.cpp" -o "$OUT/end_test" && "$OUT/end_test"
nice -n 10 "${CXX:-g++}" $FLAGS -I"$SRC" "$HERE/film_test.cpp" "$OUT/obj"/*.o -lz -Wl,--gc-sections -o "$OUT/film_test"
film() { # film PLACE SIZE SIDE SEED HIS THEIRS PACE [grand [skip|crew|guns|epic|all|wet|every|rides|struck]]
  local NAME; NAME="$(echo "$*" | tr ' ' '-')"
  if "$OUT/film_test" "$ROOT/Tools/sea_live/serve.mjs" "$ROOT/Content/Rules/campaign-rules.js" "${@:1:7}" "$OUT/frames-$NAME.txt" "${@:8}" "$ROOT/Content/Models/Ships" > "$OUT/$NAME.txt" 2>&1; then
    grep " shots of " "$OUT/$NAME.txt"
  else
    echo "FAILED $*"; cat "$OUT/$NAME.txt"; return 1
  fi
}
export -f film; export OUT ROOT
BATTLES=("0 0 att 7 UK GER 1" "2 1 att 3 USA JAP 1" "1 2 def 5 UK ITA 2" "4 0 att 11 JAP USA 1" "6 3 def 14 GER UK 1" "3 1 att 8 ITA UK 0" \
  "5 2 att 21 USA JAP 2" "0 3 def 33 UK GER 4")
WATER=("0 0 att 7 UK GER 1" "2 1 att 3 USA JAP 1" "1 2 def 5 UK ITA 1" "4 0 att 11 JAP USA 1" "6 3 def 14 GER UK 1" "5 2 att 21 USA JAP 1" "0 3 def 33 UK GER 1" "5 2 att 4 USA JAP 1")
CREWS=("1 2 def 5 UK ITA 1" "1 2 def 9 UK ITA 1" "5 2 att 21 USA JAP 1" "5 2 att 4 USA JAP 1" "6 3 def 14 GER UK 1" "0 0 att 7 UK GER 1")
printf '%s\n' "${BATTLES[@]}" "${BATTLES[@]/%/ grand}" "0 0 att 7 UK GER 1 grand skip" "${CREWS[@]/%/ grand crew}" "${CREWS[@]/%/ grand guns}" "${BATTLES[@]/%/ grand epic}" "${CREWS[@]/%/ grand all}" "${WATER[@]/%/ grand every}" "${WATER[@]/%/ grand rides}" "${WATER[@]/%/ grand struck}" "2 1 att 3 USA JAP 1 grand wet" | xargs -P4 -I{} bash -c 'film {}' || { echo "sea_director: FAILED"; exit 1; }
# (and no film like the one before it: all four ways of the first sweep, and among the openings of eight battles five that differ)
OPENS="$(cat "$OUT"/*-grand-epic.txt | grep "the opening: way")"
WAYS="$(cat "$OUT"/*-grand-epic.txt "$OUT"/*-grand-rides.txt | grep -o "the opening: way [0-3]" | sort -u | wc -l)"
if [ "$WAYS" -lt 4 ] || [ "$(sort -u <<< "$OPENS" | wc -l)" -lt 5 ]; then echo "FAILED the films begin alike:"; echo "$OPENS"; exit 1; fi
echo "sea_director: all passed"
