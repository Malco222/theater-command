#!/bin/bash
# Where the battle's lens puts a place on the picture in a window that is not 16 to 9 (land_lens_test.cpp): a second.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
"${CXX:-g++}" -std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I"$ROOT/Source/TheaterCommand" "$HERE/land_lens_test.cpp" -o "$OUT/land_lens_test"
"$OUT/land_lens_test"
