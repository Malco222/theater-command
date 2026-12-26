#!/bin/bash
# Whether the sea's light on the ships and the wet along their waterlines (Battle/ShipSeaInk.inl) still answer what an older text of it
# did, at every finer ship's own points, and how many sums a point costs in each (same_sea.cpp). For a change that is meant to move
# nothing. Usage: Tools/ship_plate/same_sea.sh [the older text: a commit, or a file]     A few seconds. Without: the one before its last change.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
INK=Source/TheaterCommand/Battle/ShipSeaInk.inl
OUT="${SAME_SEA_OUT:-${TMPDIR:-/tmp}/same_sea}"
mkdir -p "$OUT"
FROM="${1:-$(git -C "$ROOT" log -1 --format=%H -- "$INK")~1}"
if [ -f "$FROM" ]; then cp "$FROM" "$OUT/older.inl"; else git -C "$ROOT" show "$FROM:./$INK" > "$OUT/older.inl"; fi
${CXX:-g++} -std=c++20 -O2 -w "-I$SRC" -DOLDER="\"$OUT/older.inl\"" -DNEWER="\"$ROOT/$INK\"" "$HERE/same_sea.cpp" "$SRC/Battle/ShipOpenings.cpp" "$SRC/Battle/ShipFineCore.cpp" "$SRC/Battle/ShipPaintCore.cpp" "$SRC/Battle/LandJson.cpp" -lz -o "$OUT/same_sea"
"$OUT/same_sea" "$ROOT/Content/Models/Ships/Fine"
