#!/bin/bash
# The cloud tests of tc.Speed.PlainLand (waste, 26 December 2026): the campaign map's land without the paint that never shows. No engine:
#   paint_test.py: the three leaner forms Tools/build_content.py makes, each worked out beside M_Land itself on made-up points of the
#     ground it is laid on: the same numbers, whatever the map's own numbers say (needs numpy);
#   fit_test.cpp: Campaign/PlainLand.h, which says what ground a form may be laid on, asked of the pictures the game's own painter
#     paints: Europe's sheet, the world's coarse sheet and every fine sheet beyond Europe, under the film look and without it;
#   laid_test.cpp: the game's own Campaign/CampaignPlainLand.cpp on stand-ins for the engine (land_stand_in.h), under the address
#     checker: which form each sheet is laid in, and that nothing the paint was told is lost, on, off and on again.
# Each tells at its top what it holds. A minute and a quarter on four cores.
# SHIM is the folder of stand-in headers: those of the campaign map's cloud preview, which are kept outside the repository
# (/mnt/project-files/campaign-map-film/preview-tool/shim). JOBS is how many fine sheets are painted side by side.
# Usage: Tools/plain_land/run.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
GAME="$(cd "$HERE/../.." && pwd)"
SRC="$GAME/Source/TheaterCommand"
OUT="${PLAIN_LAND_OUT:-${TMPDIR:-/tmp}/plain_land}"
SHIM="${SHIM:-/mnt/project-files/campaign-map-film/preview-tool/shim}"
CXX="${CXX:-g++}"
JOBS="${JOBS:-4}"
WORLD="-TheaterWorld -TheaterFar"
rm -rf "$OUT" && mkdir -p "$OUT/obj"

Making=()
for File in "$SHIM/shim.cpp" "$HERE/fit_test.cpp" "$SRC"/Campaign/Campaign{Ground,Terrain,MapData,Climate,WorldRivers,FilmLook,SnowLook}.cpp; do
  "$CXX" -std=c++20 -O2 -w -fpermissive -I"$SHIM" -I"$SRC" -c "$File" -o "$OUT/obj/$(basename "$File" .cpp).o" 2> "$OUT/obj/$(basename "$File" .cpp).err" & Making+=($!)
done
for One in "${Making[@]}"; do wait "$One" || { echo "did not build:"; grep -h error "$OUT"/obj/*.err | head -20; exit 1; }; done
"$CXX" "$OUT"/obj/*.o -o "$OUT/fit_test" -lpthread
# (the game's file as it is, with the lines it has in the actor's own header; the engine's headers it asks for are the stand-in)
mkdir -p "$OUT/stand/Campaign" "$OUT/stand/Materials"
sed -n '/^\tvoid LayPlainLand();$/,/bPlainLandMissingSaid = false;/p' "$SRC/Campaign/CampaignMapActor.h" > "$OUT/stand/plain_land_members.inl"
grep -q "bPlainLandMissingSaid" "$OUT/stand/plain_land_members.inl"
for Header in Campaign/CampaignMapActor.h Campaign/TheaterSpeed.h Materials/MaterialInstanceDynamic.h ProceduralMeshComponent.h; do echo '#include "land_stand_in.h"' > "$OUT/stand/$Header"; done
"$CXX" -std=c++20 -O1 -g -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -fsanitize=address,undefined -fno-sanitize-recover=undefined -I"$OUT/stand" -I"$HERE" -isystem "$SHIM" -I"$SRC" \
  "$SRC/Campaign/CampaignPlainLand.cpp" "$HERE/laid_test.cpp" $(ls "$OUT"/obj/*.o | grep -v fit_test) -o "$OUT/laid_test" -lpthread
# (PlainLand.h by itself, as strictly as it can be asked)
printf '#include "Campaign/PlainLand.h"\nstruct P { unsigned char R, G, B, A; };\nint main() { P One[1] = { { 255, 129, 0, 255 } }; return PlainLand::HasSquares(One, 1) || !PlainLand::HasEuropesCanopy(One, One, 1, 1) || !PlainLand::HasMark(One, 1); }\n' > "$OUT/alone.cpp"
"$CXX" -std=c++20 -Wall -Wextra -Wshadow -Wconversion -Werror -I"$SRC" "$OUT/alone.cpp" -o "$OUT/alone" && "$OUT/alone"

Failed=0
python3 -I -B "$HERE/paint_test.py" > "$OUT/paint.txt" & Paint=$!
fit() { # <log> <which> <part/of> <words...>: what the test says, without what the painter tells of its work
  local Log="$OUT/$1.txt"
  "$OUT/fit_test" "$GAME" "$2" "$3" ${4:-} ${5:-} ${6:-} > "$Log.all" 2>&1 || return 1
  grep -a "points squares\|checks,\|FAILED" "$Log.all" > "$Log"
}
export -f fit; export OUT GAME
fit rules rules 0/1 || Failed=1
for Film in 1 0; do "$OUT/laid_test" -TheaterFilmMap=$Film > "$OUT/laid-$Film.txt" 2> "$OUT/laid-$Film.log" || { Failed=1; tail -5 "$OUT/laid-$Film.log"; }; done
{
  echo "europe europe 0/1 $WORLD -TheaterFilmMap=1"
  echo "coarse coarse 0/1 $WORLD -TheaterFilmMap=1"
  echo "coarse-nofilm coarse 0/1 $WORLD -TheaterFilmMap=0"
  echo "chart-europe europe 0/1 -TheaterFilmMap=1"
  for Part in 0 1 2 3; do echo "fine-$Part fine $Part/4 $WORLD -TheaterFilmMap=1"; done
} | xargs -P "$JOBS" -L 1 bash -c 'fit "$@"' fit || Failed=1
wait "$Paint" || Failed=1
cat "$OUT/paint.txt"
for Log in rules laid-1 laid-0 europe chart-europe coarse coarse-nofilm; do echo "  -- $Log"; sed 's/^/  /' "$OUT/$Log.txt"; done
# (the fine sheets by form, and what their parts say)
echo "  -- the fine sheets beyond Europe"
grep -ah "^fine .* x " "$OUT"/fine-*.txt | awk '{ Form[$6]++ } END { for (F in Form) printf "  %s on %d\n", F, Form[F] }' | sort
grep -ah "checks,\|FAILED" "$OUT"/fine-*.txt | sed 's/^/  /'
grep -ahq "FAILED" "$OUT"/*.txt && Failed=1
# (without the film look the coarse sheet has its marks: the test can tell one)
grep -q "(a mark)" "$OUT/coarse-nofilm.txt" || { echo "FAILED: no mark is found where the painter lays some"; Failed=1; }
echo "plain_land: $([ "$Failed" = 0 ] && echo "all held" || echo "FAILED")"
exit "$Failed"
