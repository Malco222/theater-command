#!/bin/bash
# The air battle's screen drawn in the cloud by its own code (air_screen_look.cpp), at the size of the window on the
# MacBook Air: run.sh <out folder> <name> <battle.json or a recording's key> key=value ... (air_screen_look.cpp lists
# them). Builds once and again only where a source is newer. AIR_SCREEN_SCALE: the picture's pixels a screen unit (1.25
# as the window's points, 2.5 as the Mac's pixels).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
LAND="$ROOT/Tools/land_screen"
OUT="$1"; NAME="$2"; BATTLE="$3"; shift 3
[ -f "$BATTLE" ] || BATTLE="$ROOT/Content/Data/AirBattles/$BATTLE.json"
mkdir -p "$OUT/build"
[ -s "$OUT/build/widths.txt" ] || { python3 "$LAND/widths.py" "$ROOT/Content/Fonts" "$OUT/build/widths.new" && mv "$OUT/build/widths.new" "$OUT/build/widths.txt"; }
CORES="Battle/AirBattleScreen Battle/AirSkyMap Battle/AirFirstOrders Battle/AirHand Battle/AirHudWords Battle/AirMoments Battle/AirNextTime Battle/AirWings Battle/AirShow Battle/AirShowTroops Battle/AirMarks Battle/ShipGuns Battle/AirSky Battle/AirFeed Battle/AirDesk Battle/AirGround Battle/AirShipStay Battle/FreeEye Effects/TheaterFxCore ${AIR_SCREEN_MORE:-}"
FLAGS="-std=c++20 -O1 -ffunction-sections -fdata-sections -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I$HERE/shim -I$LAND/shim -I$SRC"
export HERE LAND SRC OUT FLAGS
one() { local c="$1" o="$OUT/build/$(basename "$1" .cpp).o"; if [ ! -f "$o" ] || [ -n "$(find "$c" "$SRC/Battle" "$HERE/shim" -name "*.h" -newer "$o" -type f | head -1)$(find "$c" -newer "$o")" ]; then clang++ $FLAGS -c "$c" -o "$o"; fi; }
export -f one
{ echo "$HERE/air_screen_look.cpp"; for c in $CORES; do [ -f "$SRC/$c.cpp" ] && echo "$SRC/$c.cpp"; done; } | xargs -P 4 -I{} bash -c 'one {}'
if [ ! -f "$OUT/build/look" ] || [ -n "$(find "$OUT/build" -name '*.o' -newer "$OUT/build/look" | head -1)" ]; then
	rm -f "$OUT/build/cores.a"
	ar rcs "$OUT/build/cores.a" $(for c in $CORES; do o="$OUT/build/$(basename "$c").o"; [ -f "$o" ] && echo "$o"; done)
	clang++ "$OUT/build/air_screen_look.o" -Wl,--start-group "$OUT/build/cores.a" -Wl,--end-group -Wl,--gc-sections -o "$OUT/build/look"
fi
THEATER_ROOT="$ROOT" "$OUT/build/look" "$BATTLE" "$OUT/build/widths.txt" "$OUT/$NAME.txt" "$@"
python3 "$HERE/picture.py" "$OUT/$NAME.txt" "$OUT/$NAME.png" "${AIR_SCREEN_SCALE:-1.25}"
