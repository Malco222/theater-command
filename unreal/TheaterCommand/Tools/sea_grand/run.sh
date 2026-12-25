#!/bin/bash
# The sea battle filmed grand (the row "seagrand"; Battle/SEA-GRAND.md): the cloud test of Battle/SeaGrand, the camera's
# shaking and the battle's hour, and of the lines of the scene that use them. Its shots: Tools/sea_director/run.sh.
#
#     Tools/sea_grand/run.sh [out folder]      (default ${TMPDIR:-/tmp}/sea_grand_run; a few seconds)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/sea_grand_run}"
mkdir -p "$OUT"
"${CXX:-g++}" -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I"$SRC" \
  "$HERE/grand_test.cpp" "$SRC/Battle/SeaGrand.cpp" "$SRC/Battle/SeaDayCore.cpp" -o "$OUT/grand_test"
"$OUT/grand_test" "$SRC"
