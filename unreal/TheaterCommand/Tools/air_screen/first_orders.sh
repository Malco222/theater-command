#!/bin/bash
# The cloud test of the orders before the formations meet (release 2, row flyFirstOrders): builds Battle/AirFirstOrders
# (the game's own code, no engine) and holds when a climb is called in time, when too late, whom the opening film asks and
# who is sent up on his word, and when (air_first_orders_test.cpp says each); then that the scene carries the word out
# after every step of the show, the hidden ones too. No battle is flown: a few seconds.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${AIR_SCREEN_OUT:-${TMPDIR:-/tmp}/air_screen}"
mkdir -p "$OUT"
FILES=("$HERE/air_first_orders_test.cpp" "$SRC/Battle/AirFirstOrders.cpp")
FLAGS="-std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I$SRC"
# (clang where it is here, with the Mac's -Wunreachable-code-aggressive)
if command -v clang++ >/dev/null 2>&1; then CXX=clang++; FLAGS="$FLAGS -Wunreachable-code-aggressive"; fi
mkdir -p "$OUT/first"
export CXX="${CXX:-g++}" FLAGS OUT
printf '%s\n' "${FILES[@]}" | xargs -P 4 -I{} bash -c '$CXX $FLAGS -c "{}" -o "$OUT/first/$(basename "{}" .cpp).o"'
"$CXX" "$OUT"/first/*.o -o "$OUT/air_first_orders_test"
"$OUT/air_first_orders_test"
# (each step of the show is followed by the word's: Tick's own, after the hidden flight, and each of the hidden flight's)
python3 - "$SRC/Battle" <<'PY'
import re, sys
tick, hud = (re.sub(r'//[^\n]*', '', open(f'{sys.argv[1]}/{n}').read()) for n in ('AirBattle.cpp', 'AirBattleHud.cpp'))
flat = lambda s: re.sub(r'\s+', ' ', s)
# (other rows' own steps may stand between the two, as flyGrandTrails' TrailsFly does once the trees are joined: calls
# without arguments only, so that nothing which moves the show on can slip in between)
ok = len(re.findall(r'StraightOn\(\);(?: \w+\(\);)* FirstWordStep\(\);', flat(tick))) == 1 and flat(tick).count('FirstWordStep();') == 1 and flat(hud).count('S.Show.Advance(S.BattleT); FirstWordStep();') == 1
print('the word is carried out after every step of the show' if ok else 'FAIL: a step of the show without the word')
sys.exit(0 if ok else 1)
PY
