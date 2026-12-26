#!/bin/bash
# The campaign's own screen (CampaignHUD.cpp over the real rules) drawn and pressed in the cloud, without Unreal and without
# the Mac:
#   run.sh OUT build                                   builds only (about a minute the first time, 40 s after CampaignHUD.cpp)
#   run.sh OUT SCRIPT [WxH] [-Theater... switches]     builds what is newer, then plays SCRIPT; pictures and words to OUT/<script's name>/
# SCRIPT is a text of steps, a line each: see README.md. WxH is the window in real pixels (2880x1756 is the MacBook Air's), and
# the switches are the game's own (-TheaterWorld is the map the Play icon lays). WAR=<folder> starts with that Saved folder.
# Needs g++ 13, node, freetype and libpng (libfreetype-dev, libpng-dev) and Pillow.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
mkdir -p "$1"; OUT="$(cd "$1" && pwd)"; DO="$2"; shift 2
B="$OUT/build"; mkdir -p "$B/gen" "$B/obj"
cd "$ROOT"

# What is compiled as it stands. Everything else the screen asks (the 3D table, the battles, the sounds) is answered by stand_ins.py.
OWN="Release2Ship"
for F in BargainCalls BargainFeed BargainLayer BargainLook BattleSchool CampaignCameraPawn CampaignCustomBattle CampaignFlags CampaignGameMode CampaignHUD \
	CampaignMapData CampaignMiniatures CampaignPlayerController CampaignSeaOffer CampaignSession CampaignStepPlayer CampaignTerrain CampaignTextures \
	CampaignUnitTable EdgeNews EdgeNewsLayer EdgeSeals EnemyMoves FactorySign LayoutWatch OwnMachines SlowedMac SteadyLayout TownSums WarTable \
	WarTableCalls WarTableLook; do OWN="$OWN Campaign/$F"; done
for F in FieldNotes FieldNotesStore LandCommand LandJson LandOdds LandOpening LandScape StaffWhisper; do OWN="$OWN Battle/$F"; done

# (Two runs at a time are fine: only one of them builds.)
exec 9> "$B/lock"; flock 9

export HERE SRC B
export INC="-I$HERE -I$HERE/shim -I$B/gen -I$SRC $(pkg-config --cflags freetype2)"
python3 "$HERE/gen.py" "$B/gen.new" > /dev/null || exit 1
mkdir -p "$B/gen.new"
( cd "$B/gen.new" && find . -type f | while read -r F; do mkdir -p "$B/gen/$(dirname "$F")"; cmp -s "$F" "$B/gen/$F" || cp "$F" "$B/gen/$F"; done ) # (only what changed: the rest keeps its date)
one()
{
	local C="$1" N; N="$(basename "$1" .cpp)"; local O="$B/obj/$N.o" New=0 D
	if [ -f "$O" ] && [ -f "$B/obj/$N.d" ]; then
		for D in $(sed 's/\\$//; s/^[^:]*://' "$B/obj/$N.d"); do [ "$D" -nt "$O" ] || [ ! -e "$D" ] && New=1 && break; done
		[ $New = 0 ] && return
	fi
	g++ -std=c++20 $([ "$N" = Painter ] && echo -O2 || echo -O0) -w -fpermissive -fmax-errors=20 -MMD $INC -c "$C" -o "$O" > "$B/obj/$N.err" 2>&1 || { rm -f "$O"; echo "== $N does not compile"; grep "error:" "$B/obj/$N.err" | head -5 | cut -c1-240; }
}
export -f one
Told="$({ for F in $OWN; do echo "$SRC/$F.cpp"; done; ls "$HERE"/*.cpp "$HERE"/shim/*.cpp; } | xargs -P "$(nproc)" -I{} bash -c 'one {}')"
if [ -n "$Told" ]; then echo "$Told"; exit 1; fi

# The answers of everything left out, until nothing is missing any more.
if [ ! -f "$B/screen" ] || [ -n "$(find "$B/obj" -name '*.o' -newer "$B/screen" | head -1)" ]; then
	touch "$B/asked.txt"
	for Round in 1 2 3 4 5; do
		nm -C --undefined-only "$B"/obj/*.o | grep " U " | sed 's/^ *U //' | sort -u > "$B/und.txt"
		nm -C --defined-only $(ls "$B"/obj/*.o | grep -v StandIns.o) | grep -E "^[0-9a-f]* [TWVBDRu] " | cut -c20- | sort -u > "$B/def.txt"
		comm -23 "$B/und.txt" "$B/def.txt" | grep "::\| for " | grep -v "^std::\|table for std\|^typeinfo for std\|cxxabi\|^operator\|__cxxabiv1" | sort -u - "$B/asked.txt" | comm -23 - "$B/def.txt" > "$B/miss.txt"
		if cmp -s "$B/miss.txt" "$B/asked.txt" && [ -f "$B/obj/StandIns.o" ] && [ $Round -gt 1 ]; then break; fi
		cp "$B/miss.txt" "$B/asked.txt"
		python3 "$HERE/stand_ins.py" "$SRC" "$B/StandIns.cpp" < "$B/miss.txt" > /dev/null
		g++ -std=c++20 -O0 -w -fpermissive $INC -c "$B/StandIns.cpp" -o "$B/obj/StandIns.o" > "$B/obj/StandIns.err" 2>&1 || { grep "error:" "$B/obj/StandIns.err" | head -10 | cut -c1-240; exit 1; }
	done
	rm -f "$B/screen"
	g++ -o "$B/screen" "$B"/obj/*.o $(pkg-config --libs freetype2) -lpng -lpthread -ldl > "$B/link.err" 2>&1 || { grep "undefined reference\|error" "$B/link.err" | cut -c1-240 | sort -u | head -20; exit 1; }
fi
exec 9>&-
[ "$DO" = build ] && exit 0

Size="2880x1756"
if [[ "${1:-}" =~ ^[0-9]+x[0-9]+$ ]]; then Size="$1"; shift; fi
Name="$(basename "$DO" .txt)"
rm -rf "${OUT:?}/$Name"; mkdir -p "$OUT/$Name"
[ -n "${WAR:-}" ] && cp -r "$WAR" "$OUT/$Name/Saved"
timeout "${MOST:-110}" "$B/screen" "$DO" "$OUT/$Name" "$Size" "$@" > "$OUT/$Name/log" 2>&1
Ended=$?
# (each picture once more at 1920 wide, to look at)
python3 - "$OUT/$Name" <<'P'
import glob
import sys
from PIL import Image
for path in sorted(glob.glob(sys.argv[1] + '/*.png')):
	picture = Image.open(path).convert('RGB')
	picture.resize((1920, round(1920 * picture.height / picture.width)), Image.LANCZOS).save(path[:-3] + 'jpg', quality=85)
P
grep "no such button\|NOTHING" "$OUT/$Name/log"
exit $Ended
