#!/bin/bash
# The cloud test of the key that goes to what matters in an air battle (release 2, row flyNextMoment): builds
# Battle/AirMoments (the game's own code, no engine) and holds what is told, in what order and how long, then flies recorded
# raids through the game's own flight core and says what the plate would tell over each (air_moments_test.cpp says each),
# and how much of it has nobody fighting and would be passed over with N, no fight ever within it (one of them a raid by
# night, where no fall of the green flares is passed over either); then that the scene reads the moments once a frame, and
# the rules' figures for the night. moments.sh [-v] [att:|def:]<battle.json> ...: other recordings, -v
# every telling. About half a minute, most of it the flight core's compile.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${AIR_SCREEN_OUT:-${TMPDIR:-/tmp}/air_screen}/moments"
mkdir -p "$OUT"
FLAGS="-std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I$SRC"
# (clang where it is here, with the Mac's -Wunreachable-code-aggressive)
if command -v clang++ >/dev/null 2>&1; then CXX=clang++; FLAGS="$FLAGS -Wunreachable-code-aggressive"; fi
export CXX="${CXX:-g++}" FLAGS OUT SRC
one() { local o="$OUT/$(basename "$1" .cpp).o"; if [ ! -f "$o" ] || [ -n "$(find "$1" "$SRC/Battle" -maxdepth 1 \( -path "$1" -o -name '*.h' \) -newer "$o" | head -1)" ]; then $CXX $FLAGS -c "$1" -o "$o"; fi; }
export -f one
{ echo "$HERE/air_moments_test.cpp"; for c in AirMoments AirShow AirShowTroops AirMarks AirSky AirFeed ShipGuns; do echo "$SRC/Battle/$c.cpp"; done; echo "$SRC/Effects/TheaterFxCore.cpp"; } | xargs -P 4 -I{} bash -c 'one {}'
"$CXX" "$OUT"/*.o -o "$OUT/air_moments_test"
DATA="$ROOT/Content/Data/AirBattles"
if [ $# -gt 0 ]; then "$OUT/air_moments_test" "$@"; else "$OUT/air_moments_test" "$DATA/bremen-b17.json" "def:$DATA/bremen-b17.json" "$DATA/oahu.json" "att:$ROOT/Tools/air_show/data/night-bremen.json"; fi
python3 - "$SRC/Battle/AirBattle.cpp" <<'PY'
import re, sys
tick = re.sub(r'\s+', ' ', re.sub(r'//[^\n]*', '', open(sys.argv[1]).read()))
ok = tick.count('PlaceTags(); ReadMoments();') == 1
print('the moments are read once a frame, after the tags' if ok else 'FAIL: the moments are not read once a frame')
sys.exit(0 if ok else 1)
PY
python3 - "$SRC/Battle/AirMoments.h" "$ROOT/../../data/battle/air-night.json" "$SRC/Battle/AirBattleHud.cpp" <<'PY'
import json, re, sys
head, law, hud = open(sys.argv[1]).read(), json.load(open(sys.argv[2])), re.sub(r'\s+', ' ', open(sys.argv[3]).read())
after, r = re.search(r'GreenAfter = ([\d.]+)', head), re.search(r'CircleM = 2\.0 \* 3\.14159\d* \* ([\d.]+)', head)
ok = after and r and float(after[1]) == law['flares']['next'] and float(r[1]) == law['round']['r'] and '(Head.Contact < 0.0 && !S.Desk.AtTheLights())' in hud and 'At.Flares = GreenFlaresIn(S);' in hud
print("the night's flares and circle are the rules' own, and the scene asks for them" if ok else "FAIL: the night's flares or circle are not the rules' own, or the scene does not ask for them")
films = re.search(r'const bool bFilm = ([^;]*); const bool bQuiet = bIdle && !bFilm && ', hud)
kept = films and all('S.' + f + '.On()' in films[1] for f in ('BailFilm', 'LookBack', 'ShipFilm', 'ClashFilm', 'CrashFilm')) and 'S.BailFilm.Waits(S.Show)' in films[1]
print("no quiet stretch passes by itself while one of the game's own shots is on" if kept else "FAIL: a quiet stretch can pass by itself over one of the game's own shots")
ok = ok and kept
sees = all(w in hud for w in ('S.ByItself.Breaks(Head.LostAtt + Head.LostDef)', 'S.ByItself.Counts(Head.LostAtt + Head.LostDef, S.Moments.OnlyFlak(), S.Board.Dark.bGiven)', 'S.QuietPass.Step(Real, bQuiet && bCounts, Wait, bTouched, !S.Moments.Quiet())', 'PassQuiet(); S.ByItself.Begins();'))
print("the key that presses itself lets nobody fall unseen" if sees else "FAIL: the key that presses itself can pass over aircraft being shot down")
ok = ok and sees
sys.exit(0 if ok else 1)
PY
