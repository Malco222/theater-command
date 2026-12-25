#!/bin/bash
# tc.Speed.QuickField, checked in the cloud with the game's own files: the ground laid by four hands against the same ground
# laid by one, to the bit (ground_hands_test.cpp), over the looks and trials the game ships, with g++ and clang++ and once
# under the thread sanitizer.   bash Tools/quick_field/run.sh   (some minutes; "quick": Normandy alone, g++, no sanitizer)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT
. "$ROOT/Tools/land_field/field_files.sh"
FILES="$HERE/ground_hands_test.cpp $LAND_FIELD_FILES $SRC/Battle/LandJson.cpp $SRC/Battle/LandCrater.cpp $SRC/Battle/LandFeed.cpp $SRC/Battle/LandSight.cpp $SRC/Battle/LandPlay.cpp"
# (the looks on trial that the ship list has on)
TRIAL=$(python3 -I -c 'import re, sys; print(",".join(re.findall(r"\{ TEXT\(\"\w+\"\), EKind::TrialWord, (?:TEXT\(\"(?:[^\"\\]|\\.)*\"\), ){2}TEXT\(\"(\w+)\"\), true,", open(sys.argv[1], encoding="utf8").read())))' "$SRC/Release2Ship.cpp")
# <recording>=look,lat,lon,snow,month,terrain,weather
ALL=(normandy-1944)
[ "${1:-}" = quick ] || ALL+=(prokhorovka-1943 "prokhorovka-1943=farmland,50,36,0.8,1,plains," "normandy-1944=farmland,51,20,,10,,mud" "normandy-1944=med,41.5,14,,10,hills," "normandy-1944=desert,31,26,,11,desert," "normandy-1944=jungle,8,148,,2,jungle," "normandy-1944=island,-9.4,160,,8,jungle," "normandy-1944=bocage,49,-1,0.6,12,,")
make_it() { # <compiler> <out> <flags>: the files side by side
  local cxx="$1" to="$2"; shift 2; mkdir -p "$OUT/$to"
  for f in $FILES; do echo "$f"; done | xargs -P"$(nproc)" -I{} sh -c "$cxx -std=c++20 -Wall -Wextra -Wshadow -Werror -I$SRC -pthread $* -c {} -o $OUT/$to/\$(basename {} .cpp).o"
  $cxx "$@" "$OUT/$to"/*.o -pthread -o "$OUT/$to/test"; }
for CXX in g++ clang++; do
  command -v $CXX >/dev/null || continue
  [ "${1:-}" = quick ] && [ $CXX = clang++ ] && continue
  make_it $CXX "$CXX" -O2; echo "$CXX:"; "$OUT/$CXX/test" "$ROOT/Content" "$TRIAL" "${ALL[@]}"
done
[ "${1:-}" = quick ] && exit 0
make_it g++ tsan -O1 -g -fsanitize=thread; echo "thread sanitizer:"; TSAN_OPTIONS=halt_on_error=1 "$OUT/tsan/test" "$ROOT/Content" "$TRIAL" "${ALL[@]:0:3}"
