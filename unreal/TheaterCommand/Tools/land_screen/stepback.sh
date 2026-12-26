#!/bin/bash
# A battle's screen that steps aside while he only watches (release 2, rows stepback and keepup): ALandBattle's part run over
# a recorded battle frame by frame (land_watch_test.cpp), then the land screen, and the air screen where a recorded raid is
# given, drawn as ever, gone, and back by the pointer, a click and a key: stepback.sh <out folder> <battle folder> [raid.json].
# The battle folder is one Tools/land_live wrote, the raid one tools/air-record wrote. About a minute, more where all must build.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="$1"; BATTLE="$2"; RAID="${3:-}"; BAD=0
export LAND_SCREEN_SCALE=0.5 AIR_SCREEN_SCALE=0.5
WINDOW="w=1393 h=863 scale=2.07"
LAND=fieldmap,drawup,groups,freeview,pursue,clearhud,nextmoment,odds
AIR=flyClearHud,flyNextMoment,flyOrderWords
fail() { echo "  FAIL $1"; BAD=1; }
# has <what is checked> <pattern> <text>
has() { if grep -q -- "$2" <<<"$3"; then echo "  ok   $1"; else fail "$1"; fi; }

echo "On land, on the screen:"
land() { local name="$1" rows="$2"; shift 2; bash "$HERE/run.sh" "$OUT/land" "$name" "$BATTLE" $WINDOW at=60 hand=1 paints=2 "rules=$rows" "$@"; }
land ever "$LAND" >/dev/null || fail "the land screen did not draw"
land off "$LAND" rest=12 >/dev/null
if cmp -s "$OUT/land/ever.txt" "$OUT/land/off.txt"; then echo "  ok   without the row it stands however long he watches"; else fail "without the row the screen changed"; fi
has "gone after twelve seconds, the pointer with it" "stepped aside: 1.00, the pointer gone" "$(land gone "$LAND,stepback" rest=12)"
has "back with the pointer" "stepped aside: 0.00, the pointer there" "$(land pointer "$LAND,stepback" rest=12 x=600 y=400 paints=9)"
SAID="$(land click "$LAND,stepback" rest=12 click=700,400 paints=9)"
has "back with a click" "stepped aside: 0.00, the pointer there" "$SAID"
if grep -q "^does: " <<<"$SAID"; then fail "that click did something else: $(grep '^does: ' <<<"$SAID" | paste -sd' ')"; else echo "  ok   that click does nothing else"; fi
has "back with a key" "stepped aside: 0.00, the pointer there" "$(land key "$LAND,stepback" rest=12 press=space paints=9)"

echo "On land, in the battle:"
B="$OUT/watch"; mkdir -p "$B"
FLAGS="-std=c++20 -O1 -ffunction-sections -fdata-sections -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -I$HERE/watch -I$HERE/shim -I$SRC"
g++ $FLAGS -c "$HERE/land_watch_test.cpp" -o "$B/land_watch_test.o" & A=$!
g++ $FLAGS -c "$SRC/Battle/LandBattleWatch.cpp" -o "$B/LandBattleWatch.o" || fail "LandBattleWatch.cpp did not build"
wait $A || fail "land_watch_test.cpp did not build"
rm -f "$B/cores.a"
ar rcs "$B/cores.a" $(ls "$OUT"/land/build/*.o | grep -v -e land_screen_look -e LandBattleScreen)
g++ "$B/land_watch_test.o" "$B/LandBattleWatch.o" -Wl,--start-group "$B/cores.a" -Wl,--end-group -Wl,--gc-sections -o "$B/land_watch_test" && "$B/land_watch_test" "$BATTLE" || fail "land_watch_test"

if [ -n "$RAID" ]; then
	echo "In the air, on the screen:"
	air() { local name="$1" rows="$2"; shift 2; bash "$ROOT/Tools/air_screen/run.sh" "$OUT/air" "$name" "$RAID" $WINDOW live hand=1 at=300 "rows=$rows" "$@"; }
	air ever "$AIR" >/dev/null || fail "the air screen did not draw"
	air still "$AIR,stepback" >/dev/null
	if cmp -s "$OUT/air/ever.txt" "$OUT/air/still.txt"; then echo "  ok   with the row it opens as ever"; else fail "with the row the screen opens otherwise"; fi
	has "gone after ten seconds, the pointer with it" "the pointer: gone" "$(air gone "$AIR,stepback" rest=10)"
	has "back with the pointer" "the pointer: there" "$(air pointer "$AIR,stepback" rest=10 x=600 y=400 then=0.3)"
	has "back with a click" "the pointer: there" "$(air click "$AIR,stepback" rest=10 click=600,400 then=0.3)"
	has "back with a key" "the pointer: there" "$(air key "$AIR,stepback" rest=10 press=minus then=0.3)"
fi

echo "What is left of the screens:"
python3 -I - "$OUT" "$RAID" <<'P' || BAD=1
import sys
out, raid = sys.argv[1], sys.argv[2]
def read(path):
    rows = []
    for line in open(path, encoding="utf-8", errors="replace"):
        part = line.rstrip("\n").split(" ")
        if part[0] in ("b", "t", "l"):
            rows.append((part[0], float(part[5]), " ".join(part[6:])))
    return rows
bad = 0
def check(good, words):
    global bad
    bad += not good
    print(("  ok   " if good else "  FAIL ") + words)
def seen(rows): return [r for r in rows if r[1] > 0.004]
def words(rows): return " | ".join(r[2] for r in rows if r[0] == "t")
for name in ["land"] + (["air"] if raid else []):
    ever, gone = seen(read(f"{out}/{name}/ever.txt")), seen(read(f"{out}/{name}/gone.txt"))
    check(len(ever) > 100 and len(gone) < 14, f"{name}: {len(ever)} pieces as ever, {len(gone)} while he watches: {words(gone)[:200]}")
    check("BRING YOUR SCREEN BACK" in words(gone), f"{name}: a line at the foot says how to have it back")
    for back in ("pointer", "click", "key"):
        n = len(seen(read(f"{out}/{name}/{back}.txt")))
        check(n > 0.8 * len(ever), f"{name}: {n} pieces again after a {back}" if back != "pointer" else f"{name}: {n} pieces again once the pointer moves")
sys.exit(1 if bad else 0)
P
[ "$BAD" = 0 ] && echo "the screen that steps aside: every check passed" || echo "the screen that steps aside: FAILED"
exit "$BAD"
