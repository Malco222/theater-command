#!/bin/bash
# tc.Speed.SettleAhead, checked in the cloud with the game's own files: a recorded fight's torn ground settles into static
# meshes worked out on another core, and every piece of it is held against the same piece settled the old way (settle_test.cpp),
# with clang++ and g++ and once under the thread sanitizer and the address sanitizer. It stands on a small stand-in for Unreal
# (Tools/straight_cloth/stub.h and Tools/quick_field/laid_stub.h).
#   bash Tools/settle_ahead/run.sh   ("quick": one compiler, no sanitizer; "sane": the two sanitizers alone, over the fight's
#                                     first minutes)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
B="$SRC/Battle"
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT
. "$ROOT/Tools/land_field/field_files.sh"
FILES="$LAND_FIELD_FILES $B/LandJson.cpp $B/LandCrater.cpp $B/LandFeed.cpp $B/LandSight.cpp $B/LandPlay.cpp"
python3 -I "$ROOT/Tools/quick_field/laid_cut.py" "$SRC" "$OUT"
python3 -I "$HERE/settle_cut.py" "$SRC" "$OUT"
# (the looks on trial that the ship list has on)
TRIAL=$(python3 -I -c 'import re, sys; print(",".join(re.findall(r"\{ TEXT\(\"\w+\"\), EKind::TrialWord, (?:TEXT\(\"(?:[^\"\\]|\\.)*\"\), ){2}TEXT\(\"(\w+)\"\), true,", open(sys.argv[1], encoding="utf8").read())))' "$SRC/Release2Ship.cpp")
make_it() { # <compiler> <out> <flags>
  local cxx="$1" to="$2"; shift 2; mkdir -p "$OUT/$to"
  # (the cut brings the field's other mesh makers along, which nothing here asks for)
  local own="-Wall -Wextra -Wshadow -Werror -Wno-unused-function"; [ "$cxx" = g++ ] && own="-Wall -Wextra -Werror -Wno-unused-function -Wno-subobject-linkage"
  { echo "$HERE/settle_test.cpp"; for f in $FILES; do echo "$f"; done; } | sort -u | xargs -P"$(nproc)" -I{} sh -c \
    "case {} in *settle_test.cpp) set -- $own -I$OUT/cut -I$OUT/engine -I$ROOT/Tools/quick_field -I$HERE;; *) set -- -Wall -Wextra -Wshadow -Werror;; esac; $cxx -std=c++20 \"\$@\" -I$SRC -pthread $* -c {} -o $OUT/$to/\$(basename {} .cpp).o"
  "$cxx" "$@" "$OUT/$to"/*.o -pthread -o "$OUT/$to/settle"; }
DONE=
for CXX in clang++ g++; do
  [ "${1:-}" = sane ] && break
  command -v $CXX >/dev/null || continue
  [ "${1:-}" = quick ] && [ -n "$DONE" ] && continue
  DONE=yes
  make_it $CXX $CXX -O2; echo "$CXX:"; "$OUT/$CXX/settle" "$ROOT/Content" "$TRIAL" normandy-1944 prokhorovka-1943
done
[ "${1:-}" = quick ] && exit 0
make_it g++ tsan -O1 -g -fsanitize=thread
make_it g++ asan -O1 -g -fsanitize=address,undefined
export SETTLE_UNTIL=130 TSAN_OPTIONS=halt_on_error=1 ASAN_OPTIONS=detect_leaks=0
"$OUT/tsan/settle" "$ROOT/Content" "$TRIAL" normandy-1944 > "$OUT/tsan.txt" 2>&1 & TSAN=$!
echo "address sanitizer:"; "$OUT/asan/settle" "$ROOT/Content" "$TRIAL" normandy-1944
wait $TSAN && SANE=0 || SANE=$?
echo "thread sanitizer:"; cat "$OUT/tsan.txt"; exit $SANE
