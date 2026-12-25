#!/bin/bash
# The ships' alarms' cloud test (the ship list's row "shipalarm"; Battle/ShipAlarm.h, no engine): who sounds one, when and
# what; a small hit, a ship that blows up, one out of hearing, two struck together; and the game's own file,
# Content/Data/Sound/mix-alarm.json, laid over mix.json and over the deep mix as the game lays it.
# Usage: Tools/ship_alarm/run.sh            the test
#        Tools/ship_alarm/run.sh --takes    the test, then each take mix-alarm.json names that Sounds/Real has not
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SHIP_ALARM_OUT:-${TMPDIR:-/tmp}/ship_alarm}"
mkdir -p "$OUT"
CXX="${CXX:-g++}"
$CXX -std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/ship_alarm_test.cpp" "$SRC/Battle/LandJson.cpp" -o "$OUT/ship_alarm_test"
"$OUT/ship_alarm_test" "$ROOT" "$@"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
if [ -n "$CLANG" ]; then
  "$CLANG" -std=c++20 -O1 -Wall -Wextra -Wshadow -Wunreachable-code-aggressive -Werror -I"$SRC" "$HERE/ship_alarm_test.cpp" "$SRC/Battle/LandJson.cpp" -o "$OUT/ship_alarm_test_clang"
  "$OUT/ship_alarm_test_clang" "$ROOT" > "$OUT/clang.txt" || { cat "$OUT/clang.txt"; exit 1; }
  echo "(built and passed with clang too)"
fi
