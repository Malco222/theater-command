#!/bin/bash
# The general's view that keeps up with the battle (release 2, row keepup): builds Battle/LandKeepUp and the view itself
# (the game's own code, no engine), holds it by hand and flies it over recorded live battles beside a view left where the
# opening shot put it (land_keepup_test.cpp says each). The battles' folders are those Tools/land_live/run.sh wrote:
# keepup.sh [battle folder ...]; with none, the by-hand part alone. Seconds.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
B="$SRC/Battle"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
FILES=("$HERE/land_keepup_test.cpp" "$B/LandKeepUp.cpp" "$B/LandCommand.cpp" "$B/LandGeneralEye.cpp" "$B/LandEye.cpp" "$B/LandFeed.cpp" "$B/LandJson.cpp" "$B/LandPlay.cpp")
FLAGS="-std=c++20 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections -Wall -Wextra -Wshadow -Werror -I$SRC"
"${CXX:-g++}" $FLAGS "${FILES[@]}" -o "$OUT/land_keepup_test" & GCC=$!
# The Mac builds with clang and its -Wunreachable-code-aggressive: the new file with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then
  clang++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -Wunreachable-code-aggressive -I"$SRC" -c "$B/LandKeepUp.cpp" -o "$OUT/land_keepup_clang.o"
  clang++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -Wunreachable-code-aggressive -I"$SRC" -c "$HERE/land_keepup_test.cpp" -o "$OUT/land_keepup_test_clang.o"
fi
wait $GCC
"$OUT/land_keepup_test" "$@"
