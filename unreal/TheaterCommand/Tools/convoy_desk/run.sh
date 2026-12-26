#!/bin/bash
# The convoy night's order desk (release 2; Battle/ConvoyDesk): builds it (the game's own code, no engine) with its test,
# by g++ and clang, and runs it against the game's own bridge (live.ts): every button and key on a real night as the wolf
# pack and as the escorts, whole nights fought by a hand that only clicks and presses keys, and, under the address and
# undefined behaviour checkers, hands that do anything and answers of the rules that are broken. Some six minutes.
# Usage: Tools/convoy_desk/run.sh
# It needs Node.js and the prototype's own dependencies (npm ci in the repository's top folder), as build_rules.sh.
# CONVOY_DESK_LONG=1: more nights of each kind.
# CONVOY_DESK_PICTURES=<folder>: only draws the desk's moments there, as the game will show them (the sea behind them is
# the admiral's desk's painter's plain one, Tools/sea_admiral/picture.py).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${CONVOY_DESK_OUT:-${TMPDIR:-/tmp}/convoy_desk_run}"
mkdir -p "$OUT/asan"
[ -d "$REPO/unreal/.tools/node/bin" ] && export PATH="$REPO/unreal/.tools/node/bin:$PATH"
# (the bridge in the game's own spelling, Tools/american: the words tried and drawn are those a player reads)
node "$HERE/bundle.mjs" "$OUT/live.mjs"
FLAGS="-std=c++20 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I$SRC -I$HERE"
# (the desk lays out the admiral's desk's kind of page, SeaAdmiralPaint's list and word book: its units are linked with it,
# and AirFeed.cpp for the reader of JSON; what is not wanted of them is left out at the link)
LINK="-Wl,--gc-sections"
UNITS="ConvoyDesk SeaAdmiral SeaAdmiralPaint LandTags AirFeed"
objects() { local to="$1"; shift; local pids=(); for u in $UNITS; do "$@" -c "$SRC/Battle/$u.cpp" -o "$to/$u.o" & pids+=($!); if [ ${#pids[@]} -eq 2 ]; then for p in "${pids[@]}"; do wait "$p"; done; pids=(); fi; done; for p in ${pids[@]+"${pids[@]}"}; do wait "$p"; done; }
all() { local o=""; for u in $UNITS; do o="$o $1/$u.o"; done; echo "$o"; }
objects "$OUT" ${CXX:-g++} $FLAGS -O2 -ffunction-sections

if [ -n "${CONVOY_DESK_PICTURES:-}" ]; then
  mkdir -p "$CONVOY_DESK_PICTURES"
  ${CXX:-g++} $FLAGS -Wno-conversion -O1 "$HERE/draw.cpp" $(all "$OUT") $LINK -o "$OUT/draw"
  python3 "$ROOT/Tools/sea_admiral/picture.py" widths "$OUT/widths.txt"
  while read -r name moment wide high; do
    "$OUT/draw" "$OUT/live.mjs" "$OUT/widths.txt" "$moment" "$wide" "$high" "$OUT/$name.list"
    python3 "$ROOT/Tools/sea_admiral/picture.py" paint "$OUT/$name.list" "$CONVOY_DESK_PICTURES/$name.png" night
  done <<'MOMENTS'
01-opening opening 1440 900
02-plan plan 1440 900
03-boat-in-hand boat-tip 1440 900
04-name-a-target aim 1440 900
05-torpedoes strike 1440 900
06-escorts escorts 1440 900
07-escorts-hunt escorts-hunt 1440 900
08-hand-over ask 1440 900
09-staff-counts count 1440 900
10-after after 1440 900
11-great-night great 1920 1080
12-boat-720 boat 1280 720
13-escorts-2560 escorts 2560 1664
MOMENTS
  exit 0
fi

${CXX:-g++} $FLAGS -Wno-conversion -O1 "$HERE/convoy_desk_test.cpp" $(all "$OUT") $LINK -o "$OUT/test"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then clang++ $FLAGS -Wunreachable-code-aggressive -fsyntax-only "$SRC/Battle/ConvoyDesk.cpp"; fi
"$OUT/test" hands "$OUT/live.mjs"

SAN="-fsanitize=address,undefined -fno-sanitize-recover=all -g"
objects "$OUT/asan" ${CXX:-g++} $FLAGS -O1 -ffunction-sections $SAN
${CXX:-g++} $FLAGS -Wno-conversion -O1 $SAN "$HERE/convoy_desk_test.cpp" $(all "$OUT/asan") $LINK -o "$OUT/asan/test"
"$OUT/asan/test" junk "$OUT/live.mjs" 300 "${CONVOY_DESK_SEED:-1}"
# Two nights at a time: night, seed, his side, and for a played one the window.
nights() { local kind="$1" with="$2"; shift 2; local pids=() ok=0; for b in "$@"; do $with "$kind" "$OUT/live.mjs" ${b//:/ } & pids+=($!); if [ ${#pids[@]} -eq 2 ]; then for p in "${pids[@]}"; do wait "$p" || ok=1; done; pids=(); fi; done; for p in ${pids[@]+"${pids[@]}"}; do wait "$p" || ok=1; done; return $ok; }
nights play "$OUT/test" 1:7:att:1440:900 2:11:def:1280:720 6:4:def:1920:1080 0:3:att:2560:1664 ${CONVOY_DESK_LONG:+3:5:att:1024:768 4:9:def:1440:900 5:2:att:1920:1080 4:6:att:1280:720}
nights fuzz "$OUT/asan/test" 0:31:att 3:22:def 6:8:att 1:13:def ${CONVOY_DESK_LONG:+2:9:att 4:23:def 5:26:def 6:13:def}
echo "convoy_desk: all well"
