#!/bin/bash
# The deep sound's cloud test (the ship list's row "deepsound"; Battle/DeepSound.h, Battle/LandSound, no engine): which
# recording plays, near and far, never one just heard; how one mix is laid over the other; the dip of the beds; which fires
# are heard; the trees; the ground battle's mixer with the deep mix over it and without; and the game's own two files,
# Content/Data/Sound/mix.json and mix-deep.json, read as the game reads them.
# Usage: Tools/deep_sound/run.sh            the test
#        Tools/deep_sound/run.sh --takes    the test, then each take mix-deep.json names that Sounds/Real has not
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${DEEP_SOUND_OUT:-${TMPDIR:-/tmp}/deep_sound}"
mkdir -p "$OUT"
CORES="$SRC/Battle/LandJson.cpp $SRC/Battle/LandFeed.cpp $SRC/Battle/LandPlay.cpp $SRC/Battle/LandSound.cpp"
CXX="${CXX:-g++}"
$CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/deep_sound_test.cpp" $CORES -o "$OUT/deep_sound_test"
"$OUT/deep_sound_test" "$ROOT" "$@"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
if [ -n "$CLANG" ]; then
  "$CLANG" -std=c++20 -O2 -Wall -Wextra -Wshadow -Wunreachable-code-aggressive -Werror -I"$SRC" "$HERE/deep_sound_test.cpp" $CORES -o "$OUT/deep_sound_test_clang"
  "$OUT/deep_sound_test_clang" "$ROOT" > "$OUT/clang.txt" || { cat "$OUT/clang.txt"; exit 1; }
  echo "(built and passed with clang too)"
fi
