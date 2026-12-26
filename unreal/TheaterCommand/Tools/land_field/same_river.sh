#!/bin/bash
# Whether the paint of a land battle's water (Battle/LandRiverInk.inl: rivers, and the flooded plots of rice country) still answers
# what an older text of it did, over made-up country with trees, houses, bridges and banks, near and far, summer and winter, and how
# many sums and pictures a point costs (same_river.cpp). For a change that is meant to move nothing. Usage:
# Tools/land_field/same_river.sh [the older text: a commit, or a file] [points in each view, 6000]
# A few seconds. Without a commit: the one before the text was last changed.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
INK=Source/TheaterCommand/Battle/LandRiverInk.inl
OUT="${SAME_RIVER_OUT:-${TMPDIR:-/tmp}/same_river}"
mkdir -p "$OUT"
FROM="${1:-$(git -C "$ROOT" log -1 --format=%H -- "$INK")~1}"
if [ -f "$FROM" ]; then cp "$FROM" "$OUT/older.inl"; else git -C "$ROOT" show "$FROM:./$INK" > "$OUT/older.inl"; fi
${CXX:-g++} -std=c++20 -O2 -w -I"$SRC" -DOLDER="\"$OUT/older.inl\"" -DNEWER="\"$ROOT/$INK\"" "$HERE/same_river.cpp" "$SRC/Battle/LandRiver.cpp" -o "$OUT/same_river"
"$OUT/same_river" "${2:-6000}"
