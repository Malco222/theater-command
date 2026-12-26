#!/bin/bash
# The general's battle screen drawn in the cloud by its own code (land_screen_look.cpp), at the size of the window on
# the MacBook Air: run.sh <out folder> <name> <battle folder> key=value ... (land_screen_look.cpp lists them). The battle
# folder is one Tools/land_live wrote (header.json, deltas.jsonl). Builds once and again only where a source is newer.
# clash.py <out folder>/<name>.txt then names any words written over other words.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="$1"; NAME="$2"; BATTLE="$3"; shift 3
mkdir -p "$OUT/build"
[ -s "$OUT/build/widths.txt" ] || { python3 "$HERE/widths.py" "$ROOT/Content/Fonts" "$OUT/build/widths.new" && mv "$OUT/build/widths.new" "$OUT/build/widths.txt"; }
CORES="LandBattleScreen ${LAND_SCREEN_MORE:-} FieldNotes LandAir LandBail LandBurn LandCommand LandCrater LandDesk LandEye LandEyeGrand LandFares LandFeed LandField LandFieldMap LandFold LandGeneralEye LandHudWords LandHulk LandJson LandKeepUp LandKit LandMen LandMoments LandNight LandOdds LandOpening LandPlay LandReplay LandSight LandSound LandTags LandTopple LandWalkPan LandWeather StaffWhisper"
FLAGS="-std=c++20 -O1 -ffunction-sections -fdata-sections -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I$HERE/shim -I$SRC"
export HERE SRC OUT FLAGS
one() { local c="$1" o="$OUT/build/$(basename "$1" .cpp).o"; if [ ! -f "$o" ] || [ -n "$(find "$c" "$SRC/Battle" "$HERE/shim" -name "*.h" -newer "$o" -type f | head -1)$(find "$c" -newer "$o")" ]; then g++ $FLAGS -c "$c" -o "$o"; fi; }
export -f one
{ echo "$HERE/land_screen_look.cpp"; for c in $CORES; do [ -f "$SRC/Battle/$c.cpp" ] && echo "$SRC/Battle/$c.cpp"; done; } | xargs -P 4 -I{} bash -c 'one {}'
if [ ! -f "$OUT/build/look" ] || [ -n "$(find "$OUT/build" -name '*.o' -newer "$OUT/build/look" | head -1)" ]; then
	rm -f "$OUT/build/cores.a"
	ar rcs "$OUT/build/cores.a" $(for c in $CORES; do [ -f "$OUT/build/$c.o" ] && echo "$OUT/build/$c.o"; done)
	g++ "$OUT/build/land_screen_look.o" -Wl,--start-group "$OUT/build/cores.a" -Wl,--end-group -Wl,--gc-sections -o "$OUT/build/look"
fi
THEATER_ROOT="$ROOT" "$OUT/build/look" "$BATTLE" "$OUT/build/widths.txt" "$OUT/$NAME.txt" "$@"
python3 "$HERE/picture.py" "$OUT/$NAME.txt" "$BATTLE" "$OUT/$NAME.png" "${LAND_SCREEN_SCALE:-1}"
