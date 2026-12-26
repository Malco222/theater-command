#!/bin/bash
# The proof for the campaign map's tiles of ground (ACampaignMapActor::LandTileHasLand's kept answers, 26 December 2026).
# The game's own code is cut out of CampaignMapActor.cpp and run over the map's real ground, Europe's sheet, the world's
# coarse one and every fine sheet beyond Europe: every tile's answer against a plain reading of its points, then a tour
# of the whole world. With BEFORE, a checkout of the TheaterCommand folder from before a change, the same tour is flown
# by the code as it stood, and both must have made, moved and put away the same tiles in the same order.
#
#   [BEFORE=/path/to/older/unreal/TheaterCommand] [TIME=1] Tools/land_tiles/run.sh
#
# TIME is the seconds each of nine places is timed for, 0 for no timing. SHIM is the folder of stand-in headers the
# ground's own code is built against: those of the campaign map's cloud preview, which are kept outside the repository
# (/mnt/project-files/campaign-map-film/preview-tool/shim). OUT is where the programs go, CXX the compiler. Some 40
# seconds in the cloud. Needs no Mac and no Unreal.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
AFTER="$(cd "$HERE/../.." && pwd)"
SHIM="${SHIM:-/mnt/project-files/campaign-map-film/preview-tool/shim}"
OUT="${OUT:-/tmp/land_tiles}"
CXX="${CXX:-g++}"
mkdir -p "$OUT/obj"

S="$AFTER/Source/TheaterCommand"
Built=()
for File in "$SHIM/shim.cpp" "$HERE/sheets.cpp" "$S/Campaign/CampaignTerrain.cpp" "$S/Campaign/CampaignMapData.cpp" "$S/Campaign/CampaignClimate.cpp" "$S/Campaign/CampaignWorldRivers.cpp"; do
	Built+=("$OUT/obj/$(basename "$File" .cpp).o")
	"$CXX" -std=c++20 -O2 -w -fpermissive -I"$SHIM" -I"$S" -c "$File" -o "${Built[-1]}" 2> "$OUT/obj/err.txt" || { echo "DID NOT BUILD: $File"; grep error "$OUT/obj/err.txt" | head -5; exit 1; }
done
"$CXX" "${Built[@]}" -o "$OUT/sheets" -lpthread || exit 1
"$OUT/sheets" "$AFTER" -TheaterWorld -TheaterFar > "$OUT/sheets.bin" 2> "$OUT/sheets.txt" || { tail -3 "$OUT/sheets.txt"; exit 1; }

build() { # <tree> <name>
	mkdir -p "$OUT/$2"
	python3 -I "$HERE/cut.py" "$1/Source/TheaterCommand/Campaign/CampaignMapActor.h" "$1/Source/TheaterCommand/Campaign/CampaignMapActor.cpp" "$OUT/$2" || return 1
	"$CXX" -std=c++20 -O2 -Wall -Wextra -Wshadow -I"$OUT/$2" "$HERE/land_tiles_test.cpp" -o "$OUT/$2/test"
}
build "$AFTER" after || exit 1
"$OUT/after/test" "$OUT/sheets.bin" | tee "$OUT/after.txt"
[ "${PIPESTATUS[0]}" = 0 ] || { echo "WRONG: a tile's answer is not what its points say"; exit 1; }
if [ -n "${BEFORE:-}" ]; then
	build "$BEFORE" before || exit 1
	"$OUT/before/test" "$OUT/sheets.bin" > "$OUT/before.txt"
	cmp "$OUT/before.txt" "$OUT/after.txt" || { cat "$OUT/before.txt"; echo "DIFFERENT from the code as it stood"; exit 1; }
	echo "the same as the code as it stood, tile for tile"
fi
[ "${TIME:-1}" = 0 ] && exit 0
[ -n "${BEFORE:-}" ] && { echo "as it stood:"; "$OUT/before/test" "$OUT/sheets.bin" "${TIME:-1}"; }
echo "as it stands:"; "$OUT/after/test" "$OUT/sheets.bin" "${TIME:-1}"
