#!/bin/bash
# The cloud's test of the sea and the ships heard from close by (the ship list's row "seaclose"; Battle/SeaClose.h and
# SeaCloseHeard.h, no engine): a wave on a hull by how hard it strikes, the water of a miss coming down again, a ship filling
# and going under, boots and steel doors, never too many at once; and the game's own file, Content/Data/Sound/mix-sea-close.json,
# laid over mix.json as the game lays it. Whose recordings they are: SOURCES.md.
# Usage: Tools/sea_close/run.sh            the test
#        Tools/sea_close/run.sh --takes    the test, then each take the file names that Sounds/Real has not
#        Tools/sea_close/run.sh --battles  and the recorded sea battles, their ships carried by the waves, heard from beside a
#                                          ship that changes every 20 seconds: how often each kind is heard (about a minute)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SEA_CLOSE_OUT:-${TMPDIR:-/tmp}/sea_close}"
CXX="${CXX:-g++}"
mkdir -p "$OUT/o"
BATTLES=""
if [ "${1:-}" = "--battles" ]; then BATTLES=1; shift; fi
"$CXX" -std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/sea_close_test.cpp" "$SRC/Battle/LandJson.cpp" -o "$OUT/sea_close_test"
"$OUT/sea_close_test" "$ROOT" "$@"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
if [ -n "$CLANG" ]; then
  "$CLANG" -std=c++20 -O1 -Wall -Wextra -Wshadow -Wunreachable-code-aggressive -Werror -I"$SRC" "$HERE/sea_close_test.cpp" "$SRC/Battle/LandJson.cpp" -o "$OUT/sea_close_test_clang"
  "$OUT/sea_close_test_clang" "$ROOT" > "$OUT/clang.txt" || { cat "$OUT/clang.txt"; exit 1; }
  "$CLANG" -std=c++20 -Wall -Wextra -Wshadow -Wunreachable-code-aggressive -Werror -I"$SRC" -fsyntax-only "$HERE/sea_close_battles.cpp"
  echo "(built and passed with clang too)"
fi
if [ -n "$BATTLES" ]; then
  JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu)"
  for F in HullSea HullSeaRide HullWash FleetSpray FleetWake FleetSwell ShipDecks SeaShow ShipGuns SeaFeed AirFeed AirShow AirSky AirShowTroops AirMarks LandJson TheaterFxCore; do
    for D in Battle Effects; do if [ -f "$SRC/$D/$F.cpp" ]; then echo "$SRC/$D/$F.cpp"; fi; done
  done | { cat; echo "$HERE/sea_close_battles.cpp"; } | xargs -P "$JOBS" -I{} sh -c '"$0" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$1" -c "$3" -o "$2/o/$(basename "$3" .cpp).o"' "$CXX" "$SRC" "$OUT" {}
  "$CXX" "$OUT"/o/*.o -o "$OUT/sea_close_battles"
  rm -f "$OUT"/battle-*.txt
  STATUS=0
  ls "$ROOT"/Content/Data/SeaBattles/*.json "$HERE"/../sea_show/stand-ins/*.json "$HERE"/../sea_show/recordings/*.json |
    xargs -P "$JOBS" -I{} sh -c '"$0" "$1" "$3" > "$2/battle-$(basename "$3" .json).txt"' "$OUT/sea_close_battles" "$ROOT" "$OUT" {} || STATUS=1
  cat "$OUT"/battle-*.txt
  [ "$STATUS" -eq 0 ] && echo "the recorded battles: every one passed" || { echo "the recorded battles: FAILED"; exit 1; }
fi
