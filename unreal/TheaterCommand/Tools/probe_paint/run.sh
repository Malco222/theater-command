#!/bin/bash
# The reading of tc.Speed.ProbePaint in the cloud: builds Campaign/ProbePaint.h (no engine) with its checks and runs them.
# Usage: Tools/probe_paint/run.sh   (PROBE_PAINT_OUT=<folder> for the program; a temporary folder by default)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${PROBE_PAINT_OUT:-${TMPDIR:-/tmp}/probe_paint}"
mkdir -p "$OUT"
"${CXX:-c++}" -std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/check.cpp" -o "$OUT/probe_paint_check"
"$OUT/probe_paint_check"
