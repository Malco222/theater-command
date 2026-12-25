#!/bin/bash
# LOCK ON over a unit on the move, the general's view flown by its own code (land_lock_test.cpp says what is held).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
B="$ROOT/Source/TheaterCommand/Battle"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
"${CXX:-g++}" -std=c++20 -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections -Wall -Wextra -Wshadow -Werror -I"$ROOT/Source/TheaterCommand" \
  "$HERE/land_lock_test.cpp" "$B/LandGeneralEye.cpp" "$B/LandEye.cpp" "$B/LandEyeGrand.cpp" "$B/LandFeed.cpp" "$B/LandPlay.cpp" -o "$OUT/land_lock_test"
"$OUT/land_lock_test"
