#!/bin/bash
# The plainer air battle screen's words' cloud test (release 2, row flyClearHud): builds Battle/AirHudWords (the game's
# own code, no engine) and holds the aim's line, how the raid stands, the turning of the bar, the gathered dispatches and
# that every button has its sentence (air_hud_words_test.cpp says each). No battle is flown: seconds.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${AIR_SCREEN_OUT:-${TMPDIR:-/tmp}/air_screen}"
mkdir -p "$OUT"
FILES=("$HERE/air_hud_words_test.cpp" "$SRC/Battle/AirHudWords.cpp")
FLAGS="-std=c++20 -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections -Wall -Wextra -Wshadow -Werror -I$SRC"
"${CXX:-g++}" $FLAGS "${FILES[@]}" -o "$OUT/air_hud_words_test" & GCC=$!
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive "${FILES[@]}" -o "$OUT/air_hud_words_test_clang"
  "$OUT/air_hud_words_test_clang" "$SRC/Battle/AirBattleScreen.cpp" > /dev/null || { wait $GCC; echo "FAIL (the clang build)"; "$OUT/air_hud_words_test" "$SRC/Battle/AirBattleScreen.cpp" || true; exit 1; }
fi
wait $GCC
"$OUT/air_hud_words_test" "$SRC/Battle/AirBattleScreen.cpp"
