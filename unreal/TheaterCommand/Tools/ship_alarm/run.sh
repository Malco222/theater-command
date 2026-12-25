#!/bin/bash
# The ships' alarms' cloud test (the ship list's row "shipalarm"; Battle/ShipAlarm.h, no engine): who sounds one, when and
# what; a sound of its own for each danger, one at a time; a small hit, a ship that blows up, one out of hearing, two
# struck together; and the game's own file,
# Content/Data/Sound/mix-alarm.json, laid over mix.json and over the deep mix as the game lays it.
# Usage: Tools/ship_alarm/run.sh            the test
#        Tools/ship_alarm/run.sh --takes    the test, then each take mix-alarm.json names that Sounds/Real has not
#        Tools/ship_alarm/run.sh --battles  and the recorded sea battles, played through the game's own show and heard from
#                                           beside several ships of each: how often each alarm sounds (about a minute and a half)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SHIP_ALARM_OUT:-${TMPDIR:-/tmp}/ship_alarm}"
mkdir -p "$OUT"
CXX="${CXX:-g++}"
$CXX -std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/ship_alarm_test.cpp" "$SRC/Battle/LandJson.cpp" -o "$OUT/ship_alarm_test"
BATTLES=""
if [ "${1:-}" = "--battles" ]; then BATTLES=1; shift; fi
"$OUT/ship_alarm_test" "$ROOT" "$@"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
if [ -n "$CLANG" ]; then
  "$CLANG" -std=c++20 -O1 -Wall -Wextra -Wshadow -Wunreachable-code-aggressive -Werror -I"$SRC" "$HERE/ship_alarm_test.cpp" "$SRC/Battle/LandJson.cpp" -o "$OUT/ship_alarm_test_clang"
  "$OUT/ship_alarm_test_clang" "$ROOT" > "$OUT/clang.txt" || { cat "$OUT/clang.txt"; exit 1; }
  echo "(built and passed with clang too)"
fi
if [ -n "$BATTLES" ]; then
  mkdir -p "$OUT/o"
  JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu)"
  for F in Battle/SeaShow Battle/ShipGuns Battle/SeaFeed Battle/AirFeed Battle/AirShow Battle/AirShowTroops Battle/AirMarks Battle/AirSky Effects/TheaterFxCore Battle/LandJson; do echo "$F"; done |
    xargs -P "$JOBS" -I{} sh -c '"$0" -std=c++20 -O2 -I"$1" -c "$1/$3.cpp" -o "$2/o/$(basename "$3").o"' "$CXX" "$SRC" "$OUT" {}
  $CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/sea_alarm_test.cpp" "$OUT"/o/*.o -o "$OUT/sea_alarm_test"
  # (a battle a process, side by side; each leaves its own page, read out in order after; four that sound as another does
  # are left out)
  rm -f "$OUT"/battle-*.txt
  STATUS=0
  ls "$ROOT"/Content/Data/SeaBattles/*.json "$HERE"/../sea_show/stand-ins/*.json "$HERE"/../sea_show/recordings/*.json "$HERE"/../sea_show/recordings/own-water-r2/*.json |
    grep -v "own-water-samar.json\|wolf-pack-abeam\|wolf-pack-surrender\|destroyer-column-blocked" |
    xargs -P "$JOBS" -I{} sh -c '"$0" "$1" "$3" > "$2/battle-$(basename "$3" .json).txt"' "$OUT/sea_alarm_test" "$ROOT" "$OUT" {} || STATUS=1
  cat "$OUT"/battle-*.txt | grep -v "^over all\|, 0 failed" || true
  [ "$STATUS" -eq 0 ] && echo "sea battles' alarms: every battle passed" || { echo "sea battles' alarms: FAILED"; exit 1; }
fi
