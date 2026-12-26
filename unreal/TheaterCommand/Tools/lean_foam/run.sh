#!/bin/bash
# tc.Speed.LeanFoam (26 December 2026), its cloud test: the sea battle's foam sent straight to the chip's buffers, and worked out
# over the cores, against the way it always went, over every recorded sea battle and stand-in (lean_foam_test.cpp tells it whole).
# No Unreal: the game's own code on the stand-ins of shim/, with the warnings the Mac turns into errors.
# Usage: Tools/lean_foam/run.sh [recording.json ...] [from=SECONDS] [till=SECONDS]
#   LEAN_FOAM_OUT: where to build, /tmp/lean_foam by itself; LEAN_FOAM_FLAGS: more for the compiler ("-fsanitize=address,undefined",
#   "-fsanitize=thread -Wno-error=tsan"), JOBS: battles at a time, half as many as there are cores by itself (each uses four for its share of the work)
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LEAN_FOAM_OUT:-${TMPDIR:-/tmp}/lean_foam}"
mkdir -p "$OUT/cut" "$OUT/o"
rm -f "$OUT"/o/*.o "$OUT/lean_foam_test" "$OUT"/battle-*
python3 -I -B "$HERE/lean_cut.py" "$SRC" "$OUT/cut" > "$OUT/cut.txt" || { cat "$OUT/cut.txt"; exit 1; }
FILES=("$HERE/lean_foam_test.cpp" "$SRC/Battle/SeaFoamMesh.cpp" "$SRC/Battle/SeaFoam.cpp" "$SRC/Battle/SeaOil.cpp" "$SRC/Battle/HullSea.cpp" "$SRC/Battle/HullSeaRide.cpp" "$SRC/Battle/FleetWake.cpp" "$SRC/Battle/FleetSwell.cpp" "$SRC/Battle/FleetSeaCore.cpp"
  "$SRC/Battle/LandJson.cpp" "$SRC/Battle/SeaShow.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/SeaFeed.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Effects/TheaterFxCore.cpp")
for PART in AirShowTroops.cpp AirMarks.cpp; do
  if [ -f "$SRC/Battle/$PART" ]; then FILES+=("$SRC/Battle/$PART"); fi
done
FLAGS="-std=c++20 -O2 -g1 ${LEAN_FOAM_FLAGS:-} -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I$HERE -I$HERE/shim -I$OUT/cut -I$ROOT/Tools/sea_waves -I$SRC"
printf '%s\n' "${FILES[@]}" | FLAGS="$FLAGS" O="$OUT/o" xargs -P "$(nproc)" -I{} bash -c '${CXX:-g++} $FLAGS -c "$1" -o "$O/$(basename "$1" .cpp).o"' _ {} || exit 1
${CXX:-g++} $FLAGS "$OUT"/o/*.o -lz -lpthread -o "$OUT/lean_foam_test" || exit 1
BATTLES=() WORDS=()
for WORD in "$@"; do case "$WORD" in *.json) BATTLES+=("$WORD") ;; *) WORDS+=("$WORD") ;; esac; done
if [ ${#BATTLES[@]} -eq 0 ]; then BATTLES=("$ROOT"/Content/Data/SeaBattles/*.json "$ROOT"/Tools/sea_show/stand-ins/*.json); fi
printf '%s\n' "${BATTLES[@]}" | OUT="$OUT" WORDS="${WORDS[*]:-}" xargs -P "${JOBS:-$(( ($(nproc) + 1) / 2 ))}" -I{} bash -c '"$OUT/lean_foam_test" "$1" $WORDS > "$OUT/battle-$(basename "$1" .json).txt" 2>&1; echo "exit $?" >> "$OUT/battle-$(basename "$1" .json).txt"' _ {}
STATUS=0
for F in "${BATTLES[@]}"; do
  LOG="$OUT/battle-$(basename "$F" .json).txt"
  cat "$LOG"
  if [ "$(tail -1 "$LOG")" != "exit 0" ]; then STATUS=1; fi
done
[ $STATUS -eq 0 ] && echo "ALL CHECKS PASSED (${#BATTLES[@]} battles)" || echo "SOME CHECKS FAILED"
exit $STATUS
