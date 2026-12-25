#!/bin/bash
# The plainer battle screen's words' cloud test (release 2, row clearhud): builds Battle/LandHudWords (the game's own
# code, no engine) and holds the aim's line, the gathered dispatches and that every button has its sentence
# (land_hud_words_test.cpp says each). No battle is fought: seconds.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
# (LandFeed and LandDesk for one small function or two of their own: the linker drops the rest of it, and what that would need)
FILES=("$HERE/land_hud_words_test.cpp" "$SRC/Battle/LandHudWords.cpp" "$SRC/Battle/LandDesk.cpp" "$SRC/Battle/LandFeed.cpp")
FLAGS="-std=c++20 -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections -Wall -Wextra -Wshadow -Werror -I$SRC"
"${CXX:-g++}" $FLAGS "${FILES[@]}" -o "$OUT/land_hud_words_test" & GCC=$!
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive "${FILES[@]}" -o "$OUT/land_hud_words_test_clang"
  "$OUT/land_hud_words_test_clang" "$SRC/Battle/LandBattleScreen.cpp" > /dev/null || { wait $GCC; echo "FAIL (the clang build)"; "$OUT/land_hud_words_test" "$SRC/Battle/LandBattleScreen.cpp" || true; exit 1; }
fi
wait $GCC
"$OUT/land_hud_words_test" "$SRC/Battle/LandBattleScreen.cpp"
