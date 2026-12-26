#!/bin/bash
# The battle's layered music and its air, off the Mac: builds the game's own cores (Battle/BattleScore and
# Battle/BattleAtmosphere, no engine) and runs their checks: that the conductor changes only on the bar, that Brian's
# recording comes in once when the battle turns and hands back at bar 33, that nothing goes over the ceiling, leaves a
# hole or costs the sound thread too much; and that each loop of the air is heard where it should be and nowhere else.
# Usage: Tools/battle_score/run.sh [folder of the .ogg files]   (default: the game's own, Content/Data/Score)
# score_play and air_play also play any battle's course to a .wav (see the head of each).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${BATTLE_SCORE_OUT:-${TMPDIR:-/tmp}/battle_score}"
mkdir -p "$OUT"
CORES="$SRC/Battle/BattleScore.cpp $SRC/Battle/BattleAtmosphere.cpp $SRC/Battle/LoopMixer.cpp $SRC/Battle/BattleScoreOgg.cpp $SRC/Battle/LandJson.cpp"
CXX="${CXX:-g++}"
# The Mac builds with clang and warns of more: build with it too where it is here.
CLANG="$(command -v clang++ || true)"
BUILDS=()
for TOOL in score_play air_play; do
  "$CXX" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/$TOOL.cpp" $CORES -o "$OUT/$TOOL" &
  BUILDS+=($!)
  if [ -n "$CLANG" ]; then
    "$CLANG" -std=c++20 -O2 -Wall -Wextra -Wshadow -Wunreachable-code-aggressive -Werror -I"$SRC" "$HERE/$TOOL.cpp" $CORES -o "$OUT/${TOOL}_clang" &
    BUILDS+=($!)
  fi
done
for B in "${BUILDS[@]}"; do wait "$B"; done
PACK="${1:-$ROOT/Content/Data/Score}"
STATUS=0
"$OUT/score_play" --test "$PACK" || STATUS=1
"$OUT/air_play" --test "$PACK" || STATUS=1
exit $STATUS
