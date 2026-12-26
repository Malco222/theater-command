#!/bin/bash
# The opening his chief of staff points out (release 2, row opening): builds Battle/LandOpening (the game's own code, no
# engine), holds what it reads, says, orders and how long it stands (land_opening_test.cpp), then plays battles on the
# game's own rules bundle and gives every order he points out (opening-rules.mjs; run Tools/build_land_rules.sh first if
# the rules have changed). A minute or two. What he may know and that he changes nothing: tests/land-counsel.test.ts.
# Whether his advice wins battles: opening-worth.ts beside this. Usage: opening.sh [battle att|def ...]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
FILES=("$HERE/land_opening_test.cpp" "$SRC/Battle/LandOpening.cpp")
FLAGS="-std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I$SRC"
"${CXX:-g++}" $FLAGS "${FILES[@]}" -o "$OUT/land_opening_test"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive "${FILES[@]}" -o "$OUT/land_opening_test_clang"
  "$OUT/land_opening_test_clang" > /dev/null || { echo "FAIL (the clang build)"; "$OUT/land_opening_test_clang" || true; exit 1; }
fi
"$OUT/land_opening_test"
[ $# -gt 0 ] || set -- normandy-1944 att prokhorovka-1943 def
STATUS=0
while [ $# -ge 2 ]; do
  node "$HERE/opening-rules.mjs" "${LAND_RULES:-$ROOT/Content/Rules/land-rules.js}" "$OUT/land_opening_test" "$1" "$2" 260 || STATUS=1
  shift 2
done
exit $STATUS
