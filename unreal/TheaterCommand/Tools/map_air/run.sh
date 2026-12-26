#!/bin/bash
# The air of the campaign map, off the Mac: builds the game's own core (Campaign/MapAir and Battle/LoopMixer, no engine)
# and runs its checks: that the sea is heard over the sea and surf only along a coast, that nothing is heard of ground
# under the haze but the wind, that at most the few loudest loops play at once, that a camera swept over the map makes
# nothing leap or click, that it stays under the map's music and costs the sound thread next to nothing.
# Usage: Tools/map_air/run.sh [folder of the .ogg files]   (default: the game's own, Content/Data/Score)
# map_play also plays any flight over the map to a .wav (see its head).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${MAP_AIR_OUT:-${TMPDIR:-/tmp}/map_air}"
mkdir -p "$OUT"
CORES="$SRC/Campaign/MapAir.cpp $SRC/Battle/LoopMixer.cpp $SRC/Battle/BattleScoreOgg.cpp $SRC/Battle/LandJson.cpp"
CXX="${CXX:-g++}"
# The Mac builds with clang and warns of more: build with it too where it is here.
CLANG="$(command -v clang++ || true)"
BUILDS=()
"$CXX" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/map_play.cpp" $CORES -o "$OUT/map_play" &
BUILDS+=($!)
if [ -n "$CLANG" ]; then
  "$CLANG" -std=c++20 -O2 -Wall -Wextra -Wshadow -Wunreachable-code-aggressive -Werror -I"$SRC" "$HERE/map_play.cpp" $CORES -o "$OUT/map_play_clang" &
  BUILDS+=($!)
fi
for B in "${BUILDS[@]}"; do wait "$B"; done
"$OUT/map_play" --test "${1:-$ROOT/Content/Data/Score}" "$ROOT/Content/Data/Sound/score.json"
