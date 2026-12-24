#!/bin/bash
# A sea battle he fights himself (Battle/SeaLive, Battle/SeaLiveEye): the cloud test. The game's own code for the desk, the
# show and the camera, built as strictly as the Mac builds it, plays whole battles against the game's own rules (the bundle in
# Content/Rules, run by serve.mjs), with a player who gives orders and one who throws the camera about.
#
#     Tools/sea_live/run.sh [out folder]          (default ${TMPDIR:-/tmp}/sea_live_run; about 4 minutes on three cores)
#     SEA_LIVE_SHORT=1 Tools/sea_live/run.sh      (the small checks and three battles, one compiler)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${1:-${TMPDIR:-/tmp}/sea_live_run}"
mkdir -p "$OUT"
UNITS=(Battle/SeaLive Battle/SeaLiveEye Battle/SeaAdmiral Battle/SeaAdmiralPaint Battle/LandTags Battle/SeaShow Battle/ShipGuns
  Battle/SeaFeed Battle/AirFeed Battle/FreeEye Battle/SeaFreeEyeGlue Battle/ConvoyLooksCore Battle/Fates
  Effects/TheaterFxCore)
STRICT="-std=c++20 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror"

build() { # build NAME COMPILER FLAGS...
  local NAME="$1" CXX="$2"; shift 2
  mkdir -p "$OUT/$NAME"
  printf '%s\n' "${UNITS[@]}" | xargs -P3 -I{} sh -c "nice -n 10 $CXX $* -ffunction-sections -I'$SRC' -c '$SRC/{}.cpp' -o '$OUT/$NAME/'\$(basename {}).o"
  nice -n 10 $CXX $* -I"$SRC" -I"$HERE" "$HERE/live_test.cpp" "$OUT/$NAME"/*.o -Wl,--gc-sections -o "$OUT/$NAME/live_test"
}
play() { # play BUILD PLACE SIZE SIDE SEED HIS THEIRS MANNER
  local B="$1"; shift
  if "$OUT/$B/live_test" play "$HERE/serve.mjs" "$ROOT/Content/Rules/campaign-rules.js" "$@" > "$OUT/$B/$(echo "$*" | tr ' ' '-').txt" 2>&1; then
    grep "battle s in" "$OUT/$B/$(echo "$*" | tr ' ' '-').txt"
  else
    echo "FAILED $B $*"; grep -v "^  ok" "$OUT/$B/$(echo "$*" | tr ' ' '-').txt"; return 1
  fi
}
export -f play; export OUT HERE ROOT

build gcc "${CXX:-g++}" -O2 $STRICT
"$OUT/gcc/live_test" small
BATTLES=("gcc 0 0 att 7 UK GER fight" "gcc 5 2 def 9 GER UK look" "gcc 3 2 att 5 UK GER staff")
if [ -z "${SEA_LIVE_SHORT:-}" ]; then
  BATTLES+=("gcc 0 1 att 6 USA JAP broken" "gcc 1 0 def 2 GER UK hiccup" "gcc 6 1 att 10 GER FRA look" "gcc 2 0 att 4 USA JAP look"
    "gcc 3 3 def 21 UK GER look" "gcc 1 2 att 22 FRA ITA look" "gcc 0 2 att 26 ITA FRA look")
  if command -v clang++ > /dev/null; then
    for UNIT in Battle/SeaLive Battle/SeaLiveEye; do clang++ -fsyntax-only $STRICT -Wunreachable-code-aggressive -I"$SRC" "$SRC/$UNIT.cpp"; done
  fi
  # (and once with every address and every sum watched)
  build watched "${CXX:-g++}" -O1 -g1 -std=c++20 -fsanitize=address,undefined -fno-sanitize-recover=undefined
  "$OUT/watched/live_test" small
  BATTLES+=("watched 0 0 att 31 UK GER look")
fi
printf '%s\n' "${BATTLES[@]}" | xargs -P3 -I{} bash -c 'play {}' || { echo "sea_live: FAILED"; exit 1; }
echo "sea_live: all passed"
