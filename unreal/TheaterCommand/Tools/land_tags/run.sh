#!/bin/bash
# The names on the general's screen (release 2, the trial word "tagroom"): builds Battle/LandTags (the game's own code,
# no engine) with its test and runs it. Usage: Tools/land_tags/run.sh
# LAND_TAGS_PICTURE=<file.png> also draws the scene of Brian's picture (Tula, 1:48) before and after, over that picture's
# own field when LAND_TAGS_FIELD=<file.jpg> names it.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_TAGS_OUT:-${TMPDIR:-/tmp}/land_tags}"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I$SRC"
${CXX:-g++} $FLAGS -I"$HERE" "$HERE/land_tags_test.cpp" "$SRC/Battle/LandTags.cpp" -o "$OUT/land_tags_test"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then clang++ $FLAGS -Wunreachable-code-aggressive -I"$HERE" "$HERE/land_tags_test.cpp" "$SRC/Battle/LandTags.cpp" -o "$OUT/land_tags_test_clang"; fi
"$OUT/land_tags_test" "$OUT/scene.txt"
if [ -n "${LAND_TAGS_PICTURE:-}" ]; then python3 "$HERE/picture.py" "$OUT/scene.txt" "$LAND_TAGS_PICTURE" "${LAND_TAGS_FIELD:-}"; fi
