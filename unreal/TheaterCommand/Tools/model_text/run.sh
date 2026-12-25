#!/bin/bash
# Battle/ModelText (Waste, 25 December 2026), its cloud tests.
#  1. model_text_test: one field of a model file found in the text without building the whole tree, tried against
#     the whole tree of every model file in the build.
#  2. bay_test: the air battle's own lines that use it (Battle/AirBattle.cpp, from CVarAirFileOnce to the end of
#     BayOf, cut out here), built on hand-written stand-ins (bay_shim.h, no engine text) and tried with the switch
#     tc.Speed.AirFileOnce off and on over every model file and a row of made-up ones.
#  3. raw_test: a model's own read (Campaign/CampaignMiniatures.cpp, SchemeMonth and from FRaw to the end of
#     ReadModelFile, cut out here), built on stand-ins (raw_shim.h) beside the same lines as they stood before the
#     switch tc.Speed.ModelFlat (raw_before.inl): every model file and a row of made-up ones read the old way, with
#     the whole text in the tree, and with the long lists lifted out of the text, must be the very same model.
#     Some minutes: it reads every file a dozen times. MODELTEXT_ONLY=Betty tries one model alone.
# Usage: Tools/model_text/run.sh        (from anywhere; -O2 so that the times it prints mean something)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
GAME="$(cd "$HERE/../.." && pwd)"
SRC="$GAME/Source/TheaterCommand"
OUT="${MODELTEXT_OUT:-${TMPDIR:-/tmp}/model_text}"
mkdir -p "$OUT/slice" "$OUT/scratch"
FLAGS="-std=c++20 -O2 -g -Wall -Wextra -Wshadow -Werror"
${CXX:-g++} $FLAGS -I"$SRC" \
  "$HERE/model_text_test.cpp" "$SRC/Battle/ModelText.cpp" "$SRC/Battle/LandJson.cpp" -o "$OUT/model_text_test"
"$OUT/model_text_test" "$GAME/Content/Models"

# The air battle's lines: from the switch to the closing brace of BayOf.
awk '/static TAutoConsoleVariable<int32> CVarAirFileOnce\(/ { on = 1 }
     on { print }
     on && /static bool BayOf\(/ { bay = 1 }
     bay && /^\t}$/ { done = 1; exit }
     END { if (!done) { print "the air battle'"'"'s lines were not found" > "/dev/stderr"; exit 1 } }' \
  "$SRC/Battle/AirBattle.cpp" > "$OUT/slice/bay_slice.inl"
${CXX:-g++} $FLAGS -I"$SRC" -I"$HERE" -I"$OUT/slice" \
  "$HERE/bay_test.cpp" "$SRC/Battle/ModelText.cpp" "$SRC/Battle/LandJson.cpp" -o "$OUT/bay_test"
"$OUT/bay_test" "$GAME/Content" "$OUT/scratch"


# A model's own read: SchemeMonth, and from FRaw to the closing brace of ReadModelFile.
awk '/^\tint32 SchemeMonth\(const FString& From\)$/ { a = 1 }
     /^\tstruct FRaw$/ { b = 1 }
     a || b { print }
     a && /^\t}$/ { a = 0; first = 1 }
     b && /^\tvoid ReadModelFile\(/ { last = 1 }
     b && last && /^\t}$/ { done = 1; exit }
     END { if (!first || !done) { print "the model reader'"'"'s lines were not found" > "/dev/stderr"; exit 1 } }' \
  "$SRC/Campaign/CampaignMiniatures.cpp" > "$OUT/slice/raw_slice.inl"
${CXX:-g++} $FLAGS -I"$SRC" -I"$HERE" -I"$OUT/slice" \
  "$HERE/raw_test.cpp" "$SRC/Battle/ModelText.cpp" "$SRC/Battle/AirGrit.cpp" -o "$OUT/raw_test"
"$OUT/raw_test" "$GAME/Content" "$OUT/scratch/raw" ${MODELTEXT_ONLY:-}
