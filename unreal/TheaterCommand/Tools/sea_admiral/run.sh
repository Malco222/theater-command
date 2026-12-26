#!/bin/bash
# The admiral's desk and its screen (release 2, the row "seacommand"; Battle/SEA-LIVE.md): builds Battle/SeaAdmiral and
# Battle/SeaAdmiralPaint (the game's own code, no engine) with their test, by g++ and clang, and runs: every key and click
# on a made battle, the recorded actions at five window sizes, broken views, and whole battles against the rules themselves
# (live.ts) by an admiral who only clicks and presses keys and by hands that do anything, those under the address and
# undefined behaviour checkers. Some two minutes. Usage: Tools/sea_admiral/run.sh
# ESBUILD=<path> where this checkout has no node_modules. SEA_ADMIRAL_LONG=1: more battles of each kind.
# SEA_ADMIRAL_PICTURES=<folder>: only draws the screen's moments there, as the game will show them.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${SEA_ADMIRAL_OUT:-${TMPDIR:-/tmp}/sea_admiral_run}"
mkdir -p "$OUT/asan"
"${ESBUILD:-$REPO/node_modules/.bin/esbuild}" "$HERE/live.ts" --bundle --platform=node --format=esm --outfile="$OUT/live.mjs" --log-level=warning
FLAGS="-std=c++20 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -I$SRC -I$HERE"
# (AirFeed.cpp holds the reader of JSON and the air battle's feed: only the reader is wanted, the rest is left out at the link)
LINK="-Wl,--gc-sections"
UNITS="SeaAdmiral SeaAdmiralPaint LandTags AirFeed"
objects() { local to="$1"; shift; local pids=(); for u in $UNITS; do "$@" -c "$SRC/Battle/$u.cpp" -o "$to/$u.o" & pids+=($!); if [ ${#pids[@]} -eq 2 ]; then for p in "${pids[@]}"; do wait "$p"; done; pids=(); fi; done; for p in ${pids[@]+"${pids[@]}"}; do wait "$p"; done; }
all() { echo "$1/SeaAdmiral.o $1/SeaAdmiralPaint.o $1/LandTags.o $1/AirFeed.o"; }
objects "$OUT" ${CXX:-g++} $FLAGS -O2 -ffunction-sections

if [ -n "${SEA_ADMIRAL_PICTURES:-}" ]; then
  mkdir -p "$SEA_ADMIRAL_PICTURES"
  ${CXX:-g++} $FLAGS -Wno-conversion -O1 "$HERE/draw.cpp" $(all "$OUT") $LINK -o "$OUT/draw"
  python3 "$HERE/picture.py" widths "$OUT/widths.txt"
  while read -r name moment wide high ground; do
    "$OUT/draw" "$OUT/live.mjs" "$OUT/widths.txt" "$moment" "$wide" "$high" "$OUT/$name.list"
    python3 "$HERE/picture.py" paint "$OUT/$name.list" "$SEA_ADMIRAL_PICTURES/$name.png" "$ground"
  done <<'MOMENTS'
01-setup setup 1440 900 day
02-first-order first-order 1440 900 day
03-engage engage 1440 900 day
04-fight fight 1440 900 day
05-plot plot 1440 900 day
06-film film 1440 900 day
07-ask ask 1440 900 day
08-after after 1440 900 day
09-calm calm 1440 900 day
10-torpedo torpedo 1440 900 day
11-first-few first-few 1440 900 day
11-engage-few engage-few 1440 900 day
12-fight-720 fight 1280 720 day
13-film-moved-night film-moved 1440 900 night
14-box-2560 box 2560 1664 bright
15-ride ride 1440 900 bright
16-ask-staff-night ask-staff 1440 900 night
17-tip tip 1440 900 day
18-failed failed 1440 900 day
19-after-lost after-lost 1280 720 night
20-fight-few-2560 fight-few 2560 1664 day
21-setup-720 setup 1280 720 bright
22-fight-18 fight-18 1920 1080 day
26-group-18 group-18+ 1920 1080 day
27-range-tip range-few-tips+ 1920 1080 day
28-torpedo-tip torpedo-few-tips+ 1920 1080 day
29-film-foot film-foot 1440 900 day
24-orders-few fight-few+ 1920 1080 day
30-closing closing 1440 900 day
31-skip skip 1440 900 day
25-torpedo-few torpedo-few+ 1920 1080 day
23-chase-few chase-few 1440 900 day
32-night-setup setup-few-moon* 1440 900 night
33-night-dark night-few-tips* 1440 900 night
34-night-sight night-few-sight* 1440 900 night
35-night-silent night-few-silent-moon-tips* 1440 900 night
36-night-guns night-few-guns* 1440 900 night
37-watching fight-few-rest+ 1440 900 day
38-watching-torpedo torpedo-few-rest+ 1440 900 day
39-watching-closing closing-rest 1440 900 day
40-after-next after-next-few+ 1440 900 day
41-group-named group-18-big+ 1920 1080 day
MOMENTS
  exit 0
fi

${CXX:-g++} $FLAGS -Wno-conversion -O1 "$HERE/sea_admiral_test.cpp" $(all "$OUT") $LINK -o "$OUT/test"
# The Mac builds with clang and its -Wunreachable-code-aggressive: build with it too where it is here.
if command -v clang++ >/dev/null 2>&1; then for u in SeaAdmiral SeaAdmiralPaint; do clang++ $FLAGS -Wunreachable-code-aggressive -fsyntax-only "$SRC/Battle/$u.cpp"; done; fi
"$OUT/test" hands "$REPO/data/battle/sea.json"
"$OUT/test" tapes "$ROOT/Content/Data/SeaBattles/"{samar,light-ships,two-lines}.json
"$OUT/test" clock "$OUT/live.mjs"

SAN="-fsanitize=address,undefined -fno-sanitize-recover=all -g"
objects "$OUT/asan" ${CXX:-g++} $FLAGS -O1 -ffunction-sections $SAN
${CXX:-g++} $FLAGS -Wno-conversion -O1 $SAN "$HERE/sea_admiral_test.cpp" $(all "$OUT/asan") $LINK -o "$OUT/asan/test"
"$OUT/asan/test" junk 400 "${SEA_ADMIRAL_SEED:-1}"
# Two battles at a time: practice, seed, his side. (A seed's remainder by four: 1 he breaks off, 2 he hands it over, else to the end.)
battles() { local kind="$1" with="$2"; shift 2; local pids=() ok=0; for b in "$@"; do $with "$kind" "$OUT/live.mjs" ${b//:/ } & pids+=($!); if [ ${#pids[@]} -eq 2 ]; then for p in "${pids[@]}"; do wait "$p" || ok=1; done; pids=(); fi; done; for p in ${pids[@]+"${pids[@]}"}; do wait "$p" || ok=1; done; return $ok; }
battles news "$OUT/test" 0:3:att:1 5:8:att:2 1:4:def:1 4:5:att:4
battles play "$OUT/test" 0:3:att 1:4:def 3:11:def 5:8:att 6:9:att 2:6:def 2:9:att:admiral 5:12:def:admiral 7:3:att:admiral 0:5:att:night 7:4:def:night ${SEA_ADMIRAL_LONG:+4:12:att 6:15:def 5:20:def 0:21:def 1:22:att 2:23:att 3:24:att 4:25:def}
battles fuzz "$OUT/asan/test" 0:31:att 2:22:def 1:13:att:admiral 0:6:def:night ${SEA_ADMIRAL_LONG:+1:9:att 3:23:def 6:26:def 5:13:att 4:36:att}
echo "sea_admiral: all well"
