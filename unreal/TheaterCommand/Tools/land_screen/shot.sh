#!/bin/bash
# His screen away while the battle's first shot is filmed (FLandBattleState::ScreenAway, bScreenTaken): what is left of it,
# and what ends the shot: shot.sh <out folder> <battle folder> (one Tools/land_live wrote, past its setup). A minute.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT="$1"; BATTLE="$2"; BAD=0
ROWS=rules=fieldmap,drawup,groups,freeview,pursue,clearhud,nextmoment,odds
# try <name> <what it must reach, joined by +> <taken: yes or no> key=value ...
try() {
	local name="$1" want="$2" taken="$3"; shift 3
	local said; said="$(bash "$HERE/run.sh" "$OUT" "shot-$name" "$BATTLE" at=12 "$ROWS" "$@")" || { echo "  FAIL $name: it did not draw"; BAD=1; return; }
	local did; did="$(sed -n 's/^does: //p' <<<"$said" | paste -sd+)"
	if [ "$did" = "$want" ] && grep -q "the shot taken: $taken, the wheel's notches 0, .* at the edge 0 0$" <<<"$said"; then echo "  ok   $name"; else echo "  FAIL $name: it reached \"$did\"; $(grep 'the shot taken' <<<"$said")"; BAD=1; fi
}
try still "" no away=1 x=0 y=300
try space takeview yes away=1 press=space
try enter takeview yes away=1 press=enter
try escape takeview yes away=1 press=esc
try held-and-shift "" no away=1 press=held:w,shift
try top-view takeview+topview yes away=1 press=o
try group takeview+group:1 yes away=1 press=1
try walk takeview yes away=1 press=w
try next-moment takeview+moment yes away=1 press=n
try click-on-the-field takeview yes away=1 click=700,400
try click-on-pause takeview+speed:0.000000 yes away=1 click=1020,47
try click-once-taken press+release yes away=1 taken click=700,400
try wheel-too-early "" no away=0.6 wheel=2
try wheel "" yes away=1 wheel=2
# What is drawn: with the screen all away nothing but the top bar and the line at the foot; and coming back, every ink of
# the field's less by as much, in the same places.
bash "$HERE/run.sh" "$OUT" shot-as-ever "$BATTLE" at=12 "$ROWS" hand=2 paints=1 >/dev/null
bash "$HERE/run.sh" "$OUT" shot-half "$BATTLE" at=12 "$ROWS" hand=2 paints=1 away=0.5 >/dev/null
bash "$HERE/run.sh" "$OUT" shot-away "$BATTLE" at=12 "$ROWS" hand=2 paints=1 away=1 >/dev/null
python3 -I - "$OUT" <<'P' || BAD=1
import sys
def read(name):
    rows = []
    for line in open(f"{sys.argv[1]}/shot-{name}.txt", encoding="utf-8"):
        kind = line.split(" ", 1)[0]
        if kind in ("b", "t", "l"):
            part = line.rstrip("\n").split(" ")
            rows.append((kind, int(part[1]), tuple(part[2:5]), float(part[5]), " ".join(part[6:])))
    return rows
ever, half, away = read("as-ever"), read("half"), read("away")
bad = 0
def check(good, words):
    global bad
    bad += not good
    print(("  ok   " if good else "  FAIL ") + words)
foot = [r for r in away if r[0] != "l" and float(r[4].split()[1]) > 67.0]
check(len(foot) == 2 and "PRESS ANY KEY TO TAKE COMMAND" in foot[1][4], f"all away: below the top bar only the line at the foot ({len(foot)} pieces)")
line = [r for r in half if "PRESS ANY KEY" in r[4]]
check(not line or line[0][3] == 0.0, "half away: the line at the foot is not up yet")
kept = [r for r in half if r[3] > 0.0 or r not in line]
rest = {(r[0], r[1], r[2], r[4]): r[3] for r in kept}
less = same = gone = 0
for r in ever:
    now = rest.get((r[0], r[1], r[2], r[4]))
    if now is None: gone += 1
    elif abs(now - 0.5 * r[3]) < 1e-3 and r[3] > 0.0: less += 1
    elif abs(now - r[3]) < 1e-3: same += 1
    else: gone += 1
check(gone == 0 and less > 300 and same < 60, f"half away: {less} pieces at half their ink, {same} as ever (the top bar), {gone} of neither")
sys.exit(1 if bad else 0)
P
[ "$BAD" = 0 ] && echo "the battle's first shot with his screen away: every check passed" || echo "the battle's first shot with his screen away: FAILED"
exit "$BAD"
