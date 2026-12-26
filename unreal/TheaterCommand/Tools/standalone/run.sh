#!/bin/bash
# run.sh: starts the stand-alone trial build that package.sh made, with the Play icon's own launch words, and says
# afterwards what the launch showed. The Play icon and its game are not touched.
#
#   Tools/standalone/run.sh [--out <folder>] [--with-my-saves] [--log <file>] [--print] [-- more launch words]
#
#   --with-my-saves   before starting, give the trial a COPY of the player's saved wars and settings (the project's
#                     Saved/Campaign and its GameUserSettings.ini), where the trial has none yet. Never the other way:
#                     the trial keeps everything it writes in <out>/user and nothing of it reaches the player's own.
#   --print           start nothing: print the program on the first line and each launch word on a line after it,
#                     for a test flight's own script (the speed thread's night tools start the game themselves).
#   --log <file>      where the engine's log goes (as it comes: <out>/logs/standalone-<date>.log)
#
# Then read the launch against one of the Play icon's: python3 -I Tools/standalone/standread.py "in the editor"=<a
# log of the same sitting> "stand-alone"=<this log>. Written for the Mac's /bin/bash (3.2).
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$PROJECT_DIR/../.." && pwd)"
OUT="${TC_STANDALONE_OUT:-$(dirname "$REPO")/theater-command-standalone}"
SAVES=0
PRINT=0
LOG=""

usage() { sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'; }
while [ $# -gt 0 ]; do
  case "$1" in
    --out) shift; OUT="${1:-}" ;;
    --with-my-saves) SAVES=1 ;;
    --print) PRINT=1 ;;
    --log) shift; LOG="${1:-}" ;;
    --) shift; break ;;
    *) usage; exit 2 ;;
  esac
  shift
done

say() { echo "run.sh: $*"; }
[ -f "$OUT/standalone-kit.txt" ] || { say "there is no stand-alone build at $OUT (package.sh makes one; --out names another place)"; exit 1; }
APP="$(find "$OUT/stage" -maxdepth 4 -type d -name '*.app' 2> /dev/null | head -n 1)"
PAKS="$(find "$OUT/stage" -type d -name Paks 2> /dev/null | head -n 1)"
INTO=""
[ -n "$PAKS" ] && INTO="$(dirname "$(dirname "$PAKS")")"
BIN=""
[ -n "$APP" ] && BIN="$(find "$APP/Contents/MacOS" -maxdepth 1 -type f 2> /dev/null | head -n 1)"
[ -n "$BIN" ] && [ -n "$INTO" ] || { say "the build at $OUT is not whole (no program, or no Content/Paks): pack again"; exit 1; }

USERDIR="$OUT/user"
[ -n "$LOG" ] || LOG="$OUT/logs/standalone-$(date +%Y-%m-%d-%H%M%S).log"
# (the Play icon's words, without -game: this program is the game. -userdir: everything it keeps goes to the trial's
# own folder, wherever this engine would otherwise put it.)
WORDS=(-windowed -TheaterWorld -TheaterSpeedLog "-userdir=$USERDIR" "-abslog=$LOG")

if [ "$PRINT" = 1 ]; then
  echo "$BIN"
  for W in "${WORDS[@]}"; do echo "$W"; done
  exit 0
fi

mkdir -p "$USERDIR" "$(dirname "$LOG")" || { say "could not make $USERDIR"; exit 1; }
if [ "$SAVES" = 1 ]; then
  CP="cp -R"
  [ "$(uname -s)" = Darwin ] && CP="cp -cR"          # (clones where the disk can: no room taken)
  if [ -d "$PROJECT_DIR/Saved/Campaign" ] && [ ! -e "$USERDIR/Saved/Campaign" ]; then
    mkdir -p "$USERDIR/Saved" && $CP "$PROJECT_DIR/Saved/Campaign" "$USERDIR/Saved/Campaign" && say "gave the trial a copy of the saved wars and options (Saved/Campaign)"
  else
    say "saved wars: the trial has its own already, or the project has none: nothing copied"
  fi
  # (the editor's program keeps the player's settings under Config/MacEditor, a game of its own under Config/Mac)
  FROM="$PROJECT_DIR/Saved/Config/MacEditor/GameUserSettings.ini"
  if [ -f "$FROM" ] && [ ! -e "$USERDIR/Saved/Config/Mac/GameUserSettings.ini" ]; then
    mkdir -p "$USERDIR/Saved/Config/Mac" && cp "$FROM" "$USERDIR/Saved/Config/Mac/GameUserSettings.ini" && say "gave the trial a copy of the settings (what is switched on or off under OPTIONS)"
  fi
fi

say "starting $BIN"
say "its log: $LOG"
"$BIN" "${WORDS[@]}" "$@"
CODE=$?

say "the program ended (it said $CODE)"
if [ -f "$LOG" ] && grep -q "Engine is initialized" "$LOG"; then
  say "it started: $(grep -o '(Engine Initialization) Total time: [0-9.]* seconds' "$LOG" | head -n 1)"
else
  say "IT DID NOT START (its log never says 'Engine is initialized'): $LOG"
fi
if [ -d "$USERDIR/Saved" ]; then
  say "it kept its things in the trial's own folder: $USERDIR/Saved ($(ls "$USERDIR/Saved" 2> /dev/null | tr '\n' ' '))"
else
  say "NOTHING WAS KEPT IN $USERDIR: this engine did not take -userdir. Look where it wrote instead:"
fi
[ -d "$INTO/Saved" ] && say "  it wrote inside the app as well: $INTO/Saved ($(ls "$INTO/Saved" 2> /dev/null | tr '\n' ' '))"
DOOR="$(find "$OUT" -name doorway.js 2> /dev/null | head -n 1)"
if [ -n "$DOOR" ]; then
  say "the rules' helper file was written: $DOOR"
else
  say "the rules' helper file (doorway.js) was not written anywhere under $OUT: the rules ran inside the game, or wrote elsewhere (the log's line 'Rules: running ...' says)"
fi
grep -o "Rules: running[^(]*" "$LOG" 2> /dev/null | head -n 1 | sed 's/^/run.sh: /'
say "read it against a Play launch: python3 -I Tools/standalone/standread.py \"in the editor\"=<log> \"stand-alone\"=$LOG"
exit "$CODE"
