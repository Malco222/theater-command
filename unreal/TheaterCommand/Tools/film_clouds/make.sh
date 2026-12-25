#!/bin/bash
# Works out the air battles' sheet of real-looking clouds (film_clouds.cpp) and packs it (pack.py) into
# Content/Effects/air-clouds-4x4.png, which the game reads as an air battle opens: no material to be built again. Two or
# three minutes on four cores. Usage: Tools/film_clouds/make.sh
# "make.sh check" draws nothing: it checks that the sheet is there and holds what the painter counts on (film_clouds_test).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SOURCE="$ROOT/Source/TheaterCommand"
OUT="${FILM_CLOUDS_OUT:-${TMPDIR:-/tmp}/film_clouds}"
CXX="${CXX:-g++}"
SHEET="$ROOT/Content/Effects/air-clouds-4x4.png"
GAME=("$SOURCE/Battle/AirSky.cpp" "$SOURCE/Effects/TheaterFxCore.cpp")
mkdir -p "$OUT"
if [ "${1:-}" = check ]; then
  python3 "$HERE/pack.py" unpack "$SHEET" "$OUT/sheet.raw"
  $CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SOURCE" "$HERE/film_clouds_test.cpp" "${GAME[@]}" -o "$OUT/film_clouds_test"
  "$OUT/film_clouds_test" "$OUT/sheet.raw" "$SOURCE"
  rm -f "$OUT/sheet.raw"
  exit 0
fi
# (the game's own files built as the game's tests build them, without the short cuts in sums that the tool may take)
$CXX -std=c++20 -O3 -march=native -ffast-math -Wall -Wextra -Wshadow -Werror -I"$SOURCE" -c "$HERE/film_clouds.cpp" -o "$OUT/film_clouds.o"
$CXX -std=c++20 -O2 -pthread -I"$SOURCE" "$OUT/film_clouds.o" "${GAME[@]}" -o "$OUT/film_clouds"
"$OUT/film_clouds" "$OUT/sheet.raw" 512
python3 "$HERE/pack.py" "$OUT/sheet.raw" "$SHEET"
rm -f "$OUT/sheet.raw"
