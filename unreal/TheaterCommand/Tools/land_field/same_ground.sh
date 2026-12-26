#!/bin/bash
# Whether the paint of a land battle's ground (Battle/LandRowsChip.inl) still answers what an older text of it did, on every kind of
# ground, near and far, dry and in the rain, and how many sums a point costs in each (same_ground.cpp). For a change that is meant to
# move nothing. Usage: Tools/land_field/same_ground.sh [the older text: a commit, or a file] [points on each ground, 40000]
# A few seconds. Without a commit: the one before the text was last changed.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
INK=Source/TheaterCommand/Battle/LandRowsChip.inl
OUT="${SAME_GROUND_OUT:-${TMPDIR:-/tmp}/same_ground}"
mkdir -p "$OUT"
FROM="${1:-$(git -C "$ROOT" log -1 --format=%H -- "$INK")~1}"
if [ -f "$FROM" ]; then cp "$FROM" "$OUT/older.inl"; else git -C "$ROOT" show "$FROM:./$INK" > "$OUT/older.inl"; fi
${CXX:-g++} -std=c++20 -O2 -w -DOLDER="\"$OUT/older.inl\"" -DNEWER="\"$ROOT/$INK\"" "$HERE/same_ground.cpp" -o "$OUT/same_ground"
"$OUT/same_ground" "${2:-40000}"
