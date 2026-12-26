#!/bin/bash
# Whether the look of buildings, garden walls and bridges (Battle/LandWallInk.inl) still answers what an older text of it did, for every
# kind of stuff they are made of, near and far, dry and in the rain, and how many sums and pictures a point costs in each
# (same_wall.cpp). For a change that is meant to move nothing. Its pictures are made-up ones, the same for both texts.
# Usage: Tools/land_field/same_wall.sh [the older text: a commit, or a file] [points of each kind, 40000]
# A few seconds. Without a commit: the one before the text was last changed.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
INK=Source/TheaterCommand/Battle/LandWallInk.inl
OUT="${SAME_WALL_OUT:-${TMPDIR:-/tmp}/same_wall}"
mkdir -p "$OUT"
FROM="${1:-$(git -C "$ROOT" log -1 --format=%H -- "$INK")~1}"
if [ -f "$FROM" ]; then cp "$FROM" "$OUT/older.inl"; else git -C "$ROOT" show "$FROM:./$INK" > "$OUT/older.inl"; fi
${CXX:-g++} -std=c++20 -O2 -w -DOLDER="\"$OUT/older.inl\"" -DNEWER="\"$ROOT/$INK\"" "$HERE/same_wall.cpp" -o "$OUT/same_wall"
"$OUT/same_wall" "${2:-40000}"
