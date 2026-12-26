#!/bin/bash
# Draws the land battle's five film skies (film_sky.cpp) and packs them (pack.py) into Tools/land_look, where
# Tools/build_content.py brings them in for M_LandFilmSky (TC_REBUILD=M_LandFilmSky). A minute or three a picture on four
# cores. Usage: Tools/film_sky/make.sh [Fair Towers Low Deck Dry] (default: all five).
# "make.sh check" draws none: it builds the tool and Battle/LandDome and checks that the game's dome lays the picture out
# the way the tool drew it, and that the five pictures are there and hold what they should.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${FILM_SKY_OUT:-${TMPDIR:-/tmp}/film_sky}"
CXX="${CXX:-g++}"
mkdir -p "$OUT"
if [ "${1:-}" = check ]; then
  $CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$ROOT/Source/TheaterCommand" "$HERE/film_sky_test.cpp" "$ROOT/Source/TheaterCommand/Battle/LandDome.cpp" -o "$OUT/film_sky_test"
  "$OUT/film_sky_test"
  exec python3 "$HERE/check_pictures.py"
fi
$CXX -std=c++20 -O3 -march=native -ffast-math -Wall -Wextra -Wshadow -Werror -pthread "$HERE/film_sky.cpp" -o "$OUT/film_sky"
if [ "$#" -eq 0 ]; then set -- Fair Towers Low Deck Dry; fi
for SKY in "$@"; do
  # (wide, high, kind, the sun's height, seed; the deck has nothing fine in it)
  case "$SKY" in
    Fair) SET=(8192 1024 0 40 5) ;;
    Towers) SET=(8192 1024 1 40 11) ;;
    Low) SET=(8192 1024 1 15 23) ;;
    Deck) SET=(4096 512 2 40 5) ;;
    Dry) SET=(8192 1024 3 30 19) ;;
    *) echo "no such sky: $SKY" >&2; exit 2 ;;
  esac
  "$OUT/film_sky" "$OUT/$SKY.raw" "${SET[@]}"
  python3 "$HERE/pack.py" "$OUT/$SKY.raw" "${SET[0]}" "${SET[1]}" "$ROOT/Tools/land_look/T_LandSky$SKY.png"
  rm -f "$OUT/$SKY.raw"
done
