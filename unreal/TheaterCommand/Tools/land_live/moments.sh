#!/bin/bash
# The land battle's moments and the way past its quiet stretches (release 2, row nextmoment): builds Battle/LandMoments
# (the game's own code, no engine) and holds it by hand and over live battles (land_moments_test.cpp says each), their
# deltas those Tools/land_live/run.sh wrote: moments.sh [battle folder ...]; with none, the by-hand part alone. Seconds.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_live}"
mkdir -p "$OUT"
FILES=("$HERE/land_moments_test.cpp" "$SRC/Battle/LandMoments.cpp" "$SRC/Battle/LandFeed.cpp" "$SRC/Battle/LandJson.cpp")
FLAGS="-std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I$SRC"
"${CXX:-g++}" $FLAGS "${FILES[@]}" -o "$OUT/land_moments_test" & GCC=$!
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then
  clang++ $FLAGS -Wunreachable-code-aggressive "${FILES[@]}" -o "$OUT/land_moments_test_clang"
fi
wait $GCC
"$OUT/land_moments_test" "$@"
