#!/bin/bash
# The cloud test of the ground battle's worn vehicles (release 2, the row "armourskin"): the game's own LandKit,
# LandArmourSkin and LandGear with the text M_LandArmour runs on the graphics chip, built by clang and g++ with the Mac's
# strictest warnings, over every model that has a sheet (Content/Models/Battle/Skin). See land_armour_test.cpp.
# The sheets are made by unwrap.py (armour_bake.cpp does the looking), the two repeating pictures by tiles.py, and
# armour_picture.cpp paints pictures of a scene on the same code. The far shapes' own small sheets (the row "farworn",
# <Name>.far) are made by far.py (armour_far.cpp does the looking) and unpacked for the test by unpack.py.
# Usage: Tools/land_armour/run.sh [model name ...]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_ARMOUR_OUT:-${TMPDIR:-/tmp}/land_armour}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$SRC"
FILES="$HERE/land_armour_test.cpp $SRC/Battle/LandArmourSkin.cpp $SRC/Battle/LandGear.cpp $SRC/Battle/LandKit.cpp $SRC/Battle/Fates.cpp"
CLANG=""
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive $FILES -o "$OUT/land_armour_test_clang" &
  CLANG=$!
fi
"${CXX:-g++}" $FLAGS $FILES -o "$OUT/land_armour_test"
if [ -n "$CLANG" ]; then
  wait "$CLANG"
fi
rm -rf "$OUT/far"
python3 "$HERE/unpack.py" "$OUT/far" "$@"
"$OUT/land_armour_test" "--far=$OUT/far" "$ROOT/Content/Models/Battle" "$@"
