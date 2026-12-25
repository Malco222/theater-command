#!/bin/bash
# tc.Speed.QuickField, checked in the cloud with the game's own files, each of its three parts against the way before it:
#   ground_hands_test.cpp  (2) the ground laid by four hands against the same ground laid by one, to the bit
#   laid_test.cpp          (4) the ground's and the things' meshes worked out over the cores against the same made one after
#                              another through the editing format: ALandBattle's LayField and LayThings as they stand
#   soldiers_test.cpp      (1) the soldiers' files read on other threads against the same read one after another
# over the looks and trials the game ships, with g++ and clang++ and once under the thread sanitizer. The last two stand on a
# small stand-in for Unreal (Tools/straight_cloth/stub.h).
#   bash Tools/quick_field/run.sh   (some ten minutes; "quick": Normandy alone, one compiler, no sanitizer: two)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
B="$SRC/Battle"
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT
. "$ROOT/Tools/land_field/field_files.sh"
GROUND="$LAND_FIELD_FILES $B/LandJson.cpp $B/LandCrater.cpp $B/LandFeed.cpp $B/LandSight.cpp $B/LandPlay.cpp"
MORE="$B/LandTopple.cpp $B/LandHulk.cpp $B/LandKit.cpp $B/Fates.cpp"
MEN="$B/LandMen.cpp $B/LandMenCrouch.cpp $B/LandMenTrench.cpp"
python3 -I "$HERE/laid_cut.py" "$SRC" "$OUT"
for head in CoreMinimal.h HAL/FileManager.h HAL/PlatformTime.h Misc/FileHelper.h Misc/Paths.h Tasks/Task.h; do
  mkdir -p "$OUT/men/$(dirname $head)"; printf '#pragma once\n#include "soldiers_stub.h"\n' > "$OUT/men/$head"; done
# (the looks on trial that the ship list has on)
TRIAL=$(python3 -I -c 'import re, sys; print(",".join(re.findall(r"\{ TEXT\(\"\w+\"\), EKind::TrialWord, (?:TEXT\(\"(?:[^\"\\]|\\.)*\"\), ){2}TEXT\(\"(\w+)\"\), true,", open(sys.argv[1], encoding="utf8").read())))' "$SRC/Release2Ship.cpp")
# <recording>=look,lat,lon,snow,month,terrain,weather
ALL=(normandy-1944)
[ "${1:-}" = quick ] || ALL+=(prokhorovka-1943 "prokhorovka-1943=farmland,50,36,0.8,1,plains," "normandy-1944=farmland,51,20,,10,,mud" "normandy-1944=med,41.5,14,,10,hills," "normandy-1944=desert,31,26,,11,desert," "normandy-1944=jungle,8,148,,2,jungle," "normandy-1944=island,-9.4,160,,8,jungle," "normandy-1944=bocage,49,-1,0.6,12,,")
# <recording>=attacker,defender,date,lat,lon
ARMIES=(normandy-1944)
[ "${1:-}" = quick ] || ARMIES+=("prokhorovka-1943=SOV,GER,January 1943" "normandy-1944=UK,ITA,October 1942,31,26" "normandy-1944=JAP,CHN,June 1944,28,112" "normandy-1944=ROM,GRE")
make_it() { # <compiler> <out> <flags>: the files side by side
  local cxx="$1" to="$2"; shift 2; mkdir -p "$OUT/$to/o"
  local warn="-Wall -Wextra -Wshadow -Werror"
  for f in $GROUND $MORE $MEN "$HERE/ground_hands_test.cpp"; do echo "$f"; done | sort -u | xargs -P"$(nproc)" -I{} sh -c "$cxx -std=c++20 $warn -I$SRC -pthread $* -c {} -o $OUT/$to/o/\$(basename {} .cpp).o"
  # (g++ takes a lambda's own word for a shadow of the class's, and minds a file that is included; the game's compiler does neither)
  local own="$warn"; [ "$cxx" = g++ ] && own="-Wall -Wextra -Werror -Wno-subobject-linkage"
  $cxx -std=c++20 $own -I"$OUT/cut" -I"$OUT/engine" -I"$HERE" -I"$SRC" -pthread "$@" -c "$HERE/laid_test.cpp" -o "$OUT/$to/laid.o" &
  local laid=$!
  $cxx -std=c++20 $own -I"$OUT/men" -I"$HERE" -I"$SRC" -pthread "$@" -c "$HERE/soldiers_test.cpp" -o "$OUT/$to/soldiers.o"
  wait $laid
  local -a field=(); for f in $GROUND; do field+=("$OUT/$to/o/$(basename "$f" .cpp).o"); done
  local -a things=(); for f in $MORE; do things+=("$OUT/$to/o/$(basename "$f" .cpp).o"); done
  local -a men=(); for f in $MEN $B/LandFeed.cpp $B/LandJson.cpp; do men+=("$OUT/$to/o/$(basename "$f" .cpp).o"); done
  $cxx "$@" "$OUT/$to/o/ground_hands_test.o" "${field[@]}" -pthread -o "$OUT/$to/ground"
  $cxx "$@" "$OUT/$to/laid.o" "${field[@]}" "${things[@]}" -pthread -o "$OUT/$to/laid"
  $cxx "$@" "$OUT/$to/soldiers.o" "${men[@]}" -pthread -o "$OUT/$to/soldiers"; }
play() { # <out> <fields> <armies>
  "$OUT/$1/ground" "$ROOT/Content" "$TRIAL" "${ALL[@]:0:$2}"
  "$OUT/$1/laid" "$ROOT/Content" "$TRIAL" "${ALL[@]:0:$2}"
  "$OUT/$1/soldiers" "$ROOT/Content" "${ARMIES[@]:0:$3}"; }
DONE=
for CXX in clang++ g++; do
  command -v $CXX >/dev/null || continue
  [ "${1:-}" = quick ] && [ -n "$DONE" ] && continue
  DONE=yes
  make_it $CXX "$CXX" -O2; echo "$CXX:"; play "$CXX" "${#ALL[@]}" "${#ARMIES[@]}"
done
[ "${1:-}" = quick ] && exit 0
make_it g++ tsan -O1 -g -fsanitize=thread; echo "thread sanitizer:"; TSAN_OPTIONS=halt_on_error=1 play tsan 3 2
