#!/bin/bash
# The arms' cloud test (the ship list's row "armsound"; Battle/ArmsSound.h, Battle/LandSound, no engine): the game's own
# Content/Data/Sound/mix-arms.json laid over mix.json, with mix-deep.json between them and without; every army's rifles,
# machine guns and submachine guns, every tank's and support team's gun and every aircraft's gun has takes of its own; each
# machine gun has a take that outlasts the longest burst asked of it, and a burst is cut to its rounds; the aircraft's
# takes come in turn, two aircraft that collide are heard once, and a gun that stops rings out, a few at a time; with the
# row off nothing of it is reached.
# Usage: Tools/arms_sound/run.sh            the test
#        Tools/arms_sound/run.sh --takes    the test, then each take mix-arms.json names that Sounds/Real has not
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${ARMS_SOUND_OUT:-${TMPDIR:-/tmp}/arms_sound}"
mkdir -p "$OUT"
CORES="$SRC/Battle/LandJson.cpp $SRC/Battle/LandFeed.cpp $SRC/Battle/LandPlay.cpp $SRC/Battle/LandSound.cpp"
CXX="${CXX:-g++}"
$CXX -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/arms_sound_test.cpp" $CORES -o "$OUT/arms_sound_test"
"$OUT/arms_sound_test" "$ROOT" "$@"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
if [ -n "$CLANG" ]; then
  "$CLANG" -std=c++20 -O2 -Wall -Wextra -Wshadow -Wunreachable-code-aggressive -Werror -I"$SRC" "$HERE/arms_sound_test.cpp" $CORES -o "$OUT/arms_sound_test_clang"
  "$OUT/arms_sound_test_clang" "$ROOT" > "$OUT/clang.txt" || { cat "$OUT/clang.txt"; exit 1; }
  echo "(built and passed with clang too)"
fi
