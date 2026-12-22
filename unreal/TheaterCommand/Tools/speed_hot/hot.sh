#!/bin/bash
# The hot speed test, for Brian's own MacBook Air: is the game fast enough once the Mac has grown hot, and do the speed
# trims that are still off (tc.Speed.Pace, LeanLand, Size, HighMap) help enough to be switched on? Runs by itself, about
# 50 minutes, and quits every game it opened. Nothing of his is touched: a battle played from a recording, and the
# photographer's own war for the map (never his).
#
#   Tools/speed_hot/hot.sh [OUT]        (default: ~/Claude Game/speed-hot/<date-time>)
#   HOT_LEGS="warm normandy prokhorovka map"   which legs, in this order (each by itself works too)
#   HOT_SHORT=1                         one pair each (A B) in place of A B B A: about 30 minutes
#   HOT_PROJECT=".../TheaterCommand.uproject"   the game to test, where this script stands outside its folder
#
# - It starts only on Malcos-MacBook-Air, with the charger in and no copy of the game open, and takes the Mac builder's
#   lock (~/TC-mac-work/joblock); it gives the lock back at the end. An open game is never closed: it stands down.
# - First Prokhorovka once, not counted, to bring the Mac to heat; then no rests, so that every leg is hot. Each scene is
#   played as it stands (A) and with the trims (B) in the order A B B A, so that the heat's drift falls on both alike.
# - A battle's seconds are counted from its first line in the log, so a slow load costs no reading.
# - OUT gets one log a leg and runs.tsv (leg, arm, log, how it ended, start, heat before and after, charger).
#   Read them with Tools/speed_hot/read_hot.py OUT. Nothing is sent anywhere.
set -uo pipefail
export LC_ALL=C
HERE="$(cd "$(dirname "$0")" && pwd)"
PROJECT="${HOT_PROJECT:-$(cd "$HERE/../.." && pwd)/TheaterCommand.uproject}"
GAME_BIN="${HOT_GAME:-/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor}"
OUT="${1:-$HOME/Claude Game/speed-hot/$(date +%Y-%m-%d-%H%M)}"
LOCK="$HOME/TC-mac-work/joblock"
LEGS="${HOT_LEGS:-warm normandy prokhorovka map}"
ORDER="A B B A"; [ "${HOT_SHORT:-0}" = 1 ] && ORDER="A B"
OPEN_LIMIT="${HOT_OPEN_LIMIT:-240}"   # seconds a battle may take to open
MAP_LIMIT="${HOT_MAP_LIMIT:-900}"     # seconds the map's leg may take in all
GAME=""

refuse() { echo "hot.sh: $*; nothing run." >&2; exit 2; }
if [ "${HOT_ANY_MACHINE:-0}" != 1 ]; then
  [ "$(scutil --get LocalHostName 2> /dev/null)" = "Malcos-MacBook-Air" ] || refuse "this is not Brian's own MacBook Air"
fi
[ -x "$GAME_BIN" ] || refuse "no game at $GAME_BIN"
[ -f "$PROJECT" ] || refuse "no project at $PROJECT (say it with HOT_PROJECT)"
charger() { pmset -g batt 2> /dev/null | head -1 | grep -q "AC Power" && echo yes || echo no; }
[ "${HOT_ON_BATTERY:-0}" = 1 ] || [ "$(charger)" = yes ] || refuse "the charger is not in: on battery the Mac halves its graphics chip"
pgrep -x UnrealEditor > /dev/null && refuse "a copy of the game is open"
mkdir -p "$(dirname "$LOCK")"
mkdir "$LOCK" 2> /dev/null || refuse "the Mac's job lock is held ($LOCK)"

# Only the game this script opened is ever stopped, by its own number.
stop_game() {
  [ -n "$GAME" ] && kill -0 "$GAME" 2> /dev/null || return 0
  kill "$GAME" 2> /dev/null
  local T
  for T in $(seq 1 20); do kill -0 "$GAME" 2> /dev/null || return 0; sleep 1; done
  kill -9 "$GAME" 2> /dev/null
}
leave() { stop_game; rmdir "$LOCK" 2> /dev/null; }
trap leave EXIT
trap 'exit 130' INT TERM

# The system's own word on its heat: 0 nominal, 1 moderate, 2 heavy, 3 trapping, 4 sleeping; -1 where it is not told.
heat_now() {
  local LEVEL
  LEVEL="$(notifyutil -g com.apple.system.thermalpressurelevel 2> /dev/null | awk '{print $NF}')"
  case "$LEVEL" in ''|*[!0-9]*) echo -1 ;; *) echo "$LEVEL" ;; esac
}

mkdir -p "$OUT/map" || exit 1
# (the folders' paths have spaces: the game is handed them through a link that has none)
LINK="/tmp/tc-speed-hot"
ln -sfn "$OUT" "$LINK"
# (the screen must not sleep or lock while a leg is timed; this ends with the script)
caffeinate -d -i -w $$ > /dev/null 2>&1 &
printf '# leg\tarm\tlog\tended\tstarted\theat before\theat after\tcharger\n' > "$OUT/runs.tsv"
COUNT=0

# play LEG ARM SECONDS words...: SECONDS of a battle after its first line, or until it quits by itself where SECONDS is 0.
play() {
  local LEG="$1" ARM="$2" FOR="$3" BEFORE STARTED ENDED="played" LOG WAITED=0 SEEN=0 LEFT
  shift 3
  COUNT=$((COUNT + 1))
  LOG="$(printf '%02d-%s-%s.log' "$COUNT" "$LEG" "$ARM")"
  BEFORE="$(heat_now)"; STARTED="$(date +%H:%M:%S)"
  "$GAME_BIN" "$PROJECT" -game -windowed -TheaterWorld -TheaterSpeedLog -nosound -abslog="$LINK/$LOG" "$@" > /dev/null 2>&1 &
  GAME=$!
  LEFT="$OPEN_LIMIT"; [ "$FOR" = 0 ] && LEFT="$MAP_LIMIT"
  while kill -0 "$GAME" 2> /dev/null; do
    sleep 1; WAITED=$((WAITED + 1))
    if [ "$FOR" != 0 ] && [ "$SEEN" = 0 ] && grep -q "s of battle, " "$OUT/$LOG" 2> /dev/null; then
      SEEN=1; WAITED=0; LEFT="$FOR"
    fi
    [ "$WAITED" -lt "$LEFT" ] && continue
    if [ "$FOR" = 0 ]; then ENDED="overran"; elif [ "$SEEN" = 0 ]; then ENDED="never opened"; fi
    stop_game
    break
  done
  wait "$GAME" 2> /dev/null
  [ "$FOR" != 0 ] && [ "$WAITED" -lt "$LEFT" ] && ENDED="quit early"
  GAME=""
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$LEG" "$ARM" "$LOG" "$ENDED" "$STARTED" "$BEFORE" "$(heat_now)" "$(charger)" | tee -a "$OUT/runs.tsv"
}

for LEG in $LEGS; do
  case "$LEG" in
    warm) play warm - 200 -TheaterLandBattle=prokhorovka-1943 -TheaterLandNoFocus ;;
    normandy|prokhorovka)
      if [ "$LEG" = normandy ]; then SCENE=normandy-1944 SECONDS_=250 TRIMS=tc.Speed.Size=2,tc.Speed.LeanLand=1
      else SCENE=prokhorovka-1943 SECONDS_=200 TRIMS=tc.Speed.Pace=1,tc.Speed.Size=2; fi
      for ARM in $ORDER; do
        if [ "$ARM" = A ]; then play "$LEG" A "$SECONDS_" -TheaterLandBattle="$SCENE" -TheaterLandNoFocus
        else play "$LEG" B "$SECONDS_" -TheaterLandBattle="$SCENE" -TheaterLandNoFocus -TheaterSet="$TRIMS"; fi
      done ;;
    map) play map - 0 -TheaterShots="$LINK/map" -TheaterOnly=01-whole-map -TheaterTimeRounds=8 \
      "-TheaterTime=base|baseb|high1:tc.Speed.HighMap=1|high2:tc.Speed.HighMap=2|size85:size=64|size85B:size=64|high2B:tc.Speed.HighMap=2|high1B:tc.Speed.HighMap=1|base2|base2b" ;;
    *) echo "hot.sh: no such leg: $LEG" >&2 ;;
  esac
done
echo "done: $OUT"
