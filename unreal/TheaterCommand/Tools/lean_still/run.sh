#!/bin/bash
# tc.Speed.LeanStill (Waste, 25 December 2026), its cloud test: builds the game's own Campaign/TheaterStillMesh.cpp with
# no engine, on the stand-ins of shim/, with the warnings the Mac turns into errors and under the address checker, and
# plays the map's models with the switch off, on and flipped: the same picture in every frame (lean_test.cpp tells it whole).
# Usage: Tools/lean_still/run.sh [lives] [frames a life]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${LEANSTILL_OUT:-${TMPDIR:-/tmp}/lean_still}"
mkdir -p "$OUT"
${CXX:-g++} -std=c++20 -O1 -g -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -fsanitize=address,undefined -fno-sanitize-recover=undefined \
  -I"$HERE/shim" "$HERE/lean_test.cpp" "$SRC/Campaign/TheaterStillMesh.cpp" -idirafter "$SRC" -o "$OUT/lean_test"
"$OUT/lean_test" "$@"
