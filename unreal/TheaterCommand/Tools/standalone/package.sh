#!/bin/bash
# package.sh: builds the game as a program of its own on this Mac (Unreal: "packaged", "cooked"), BESIDE the Play
# icon's game and without touching it. A trial (25 December 2026): README.md beside this says why and how to judge it.
#
#   Tools/standalone/package.sh --compile-only   the first step alone: does the game's code compile as a game at all?
#                                                (minutes, about 1 GB; every Mac build so far was the editor's)
#   Tools/standalone/package.sh                  compile, cook, stage, lay the loose files, check: the whole pack
#   Tools/standalone/package.sh --from-stage     stage and lay again from the cook that is there (after a mend)
#   Tools/standalone/package.sh --clean          take this kit's own folders away again (and only those)
#   options: --out <folder> (or TC_STANDALONE_OUT; as it comes: theater-command-standalone beside the repository,
#            so on its disk, where the 2 GB of loose files can be cloned instead of copied)
#            --need-mb <N> (as it comes 6000: what must be free before a pack begins) --copy (real copies, no clones)
#            --anyway (pack although the game or the editor is running: it takes every core for many minutes)
#
# What it writes: <out>/ (the stage, its logs, manifest.txt), and what Unreal's own tools write for any build:
# Binaries/Mac and Intermediate/Build (the game target's files, beside the editor's) and Saved/Cooked. It changes no
# file the Play icon uses, no file in the repository, and starts nothing. Written for the Mac's /bin/bash (3.2).
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$PROJECT_DIR/../.." && pwd)"
UPROJECT="$PROJECT_DIR/TheaterCommand.uproject"
ENGINE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
OUT="${TC_STANDALONE_OUT:-$(dirname "$REPO")/theater-command-standalone}"
NEED_MB="${TC_STANDALONE_NEED_MB:-6000}"
COMPILE_NEED_MB="${TC_STANDALONE_COMPILE_MB:-1500}"
TESTING="${TC_STANDALONE_TEST:-0}"          # (the kit's own check: a stand-in engine, any machine)
MODE=all
COPY=""
ANYWAY=0

usage() { sed -n '2,17p' "$0" | sed 's/^# \{0,1\}//'; }
while [ $# -gt 0 ]; do
  case "$1" in
    --compile-only) MODE=compile ;;
    --from-stage) MODE=stage ;;
    --clean) MODE=clean ;;
    --out) shift; OUT="${1:-}" ;;
    --need-mb) shift; NEED_MB="${1:-}" ;;
    --copy) COPY="--copy" ;;
    --anyway) ANYWAY=1 ;;
    *) usage; exit 2 ;;
  esac
  shift
done

say() { echo "package.sh: $*"; }
free_mb() { df -Pk "$1" 2> /dev/null | awk 'NR==2 { printf "%d", $4 / 1024 }'; }
size_mb() { if [ -e "$1" ]; then du -sk "$1" 2> /dev/null | awk '{ printf "%d", $1 / 1024 }'; else printf 0; fi; }
note() { echo "$*" >> "$OUT/manifest.txt"; }
stop() { say "STOPPED: $*"; [ -d "$OUT" ] && [ -f "$OUT/standalone-kit.txt" ] && note "STOPPED: $*"; exit 1; }

[ -n "$OUT" ] || { usage; exit 2; }
case "$OUT/" in
  "$REPO"/*) say "STOPPED: the out folder ($OUT) lies inside the repository; it must lie beside it"; exit 1 ;;
esac

# ---- taking the kit's own folders away -------------------------------------------------------------------------------
if [ "$MODE" = clean ]; then
  if [ -f "$OUT/standalone-kit.txt" ]; then
    say "taking away $OUT ($(size_mb "$OUT") MB)"
    rm -rf "${OUT:?}"
  else
    say "no folder of this kit's at $OUT (it would carry standalone-kit.txt): nothing taken away there"
  fi
  if [ -f "$PROJECT_DIR/Saved/Cooked/standalone-kit.txt" ]; then
    say "taking away the cook this kit made, Saved/Cooked ($(size_mb "$PROJECT_DIR/Saved/Cooked") MB)"
    rm -rf "${PROJECT_DIR:?}/Saved/Cooked"
  elif [ -d "$PROJECT_DIR/Saved/Cooked" ]; then
    say "Saved/Cooked ($(size_mb "$PROJECT_DIR/Saved/Cooked") MB) was there before this kit's first cook: left"
  fi
  say "left as they are, the game target's own build files (Unreal's, beside the editor's): Binaries/Mac $(size_mb "$PROJECT_DIR/Binaries/Mac") MB, Intermediate/Build $(size_mb "$PROJECT_DIR/Intermediate/Build") MB in all"
  exit 0
fi

# ---- before anything is built ----------------------------------------------------------------------------------------
if [ "$TESTING" != 1 ] && [ "$(uname -s)" != Darwin ]; then
  say "STOPPED: this packs the game on the Mac; here is $(uname -s). (reaches.py and check.sh run anywhere.)"; exit 1
fi
BUILD="$ENGINE/Engine/Build/BatchFiles/Mac/Build.sh"
UAT="$ENGINE/Engine/Build/BatchFiles/RunUAT.sh"
[ -f "$BUILD" ] && [ -f "$UAT" ] || { say "STOPPED: Unreal's build tools were not found under $ENGINE (UE_ROOT names another place)"; exit 1; }
if [ -e "$OUT" ] && [ ! -f "$OUT/standalone-kit.txt" ]; then
  say "STOPPED: $OUT is there and is not this kit's (no standalone-kit.txt in it): name another with --out"; exit 1
fi
mkdir -p "$OUT/logs" || { say "STOPPED: could not make $OUT"; exit 1; }
[ -f "$OUT/standalone-kit.txt" ] || echo "Made by Tools/standalone/package.sh of the game's repository: a stand-alone trial build. Safe to delete (package.sh --clean)." > "$OUT/standalone-kit.txt"
LOGS="$OUT/logs"
note ""
note "==== $(date '+%Y-%m-%d %H:%M:%S') package.sh $MODE; the tree $(git -C "$REPO" rev-parse --short HEAD 2> /dev/null || echo unknown); engine $ENGINE"
note "free before: $(free_mb "$OUT") MB"

if [ "$TESTING" != 1 ] && [ "$ANYWAY" != 1 ] && pgrep -x UnrealEditor > /dev/null 2>&1; then
  stop "the game or Unreal's editor is running. A pack takes every core for many minutes: run it when nothing else does (or say --anyway)"
fi
python3 -I "$HERE/reaches.py" --check > "$LOGS/reaches.txt" 2>&1 || { grep -E '^(NEW|NOT|TWO) ' "$LOGS/reaches.txt"; stop "the code reaches for something this kit does not carry (the lines above; $LOGS/reaches.txt)"; }
say "$(tail -n 1 "$LOGS/reaches.txt")"

WANT="$NEED_MB"
[ "$MODE" = compile ] && WANT="$COMPILE_NEED_MB"
FREE="$(free_mb "$OUT")"
if [ "${FREE:-0}" -lt "$WANT" ]; then
  stop "$FREE MB free on this disk and $WANT wanted before this begins (a pack: the game target's build, the cook, the stage and the shaders' cache; --need-mb says otherwise)"
fi

# ---- 1. the game's code as a game ------------------------------------------------------------------------------------
if [ "$MODE" != stage ]; then
  say "1. compiling the game target (TheaterCommand, Development)... log: $LOGS/compile.log"
  B0="$(size_mb "$PROJECT_DIR/Binaries")"; I0="$(size_mb "$PROJECT_DIR/Intermediate")"; T0="$(date +%s)"
  if ! "$BUILD" TheaterCommand Mac Development -project="$UPROJECT" -waitmutex > "$LOGS/compile.log" 2>&1; then
    python3 -I "$HERE/packread.py" compile "$LOGS/compile.log"
    stop "the game target did not compile (above; the whole of it in $LOGS/compile.log). Nothing else was begun."
  fi
  T1="$(date +%s)"
  note "compiled in $((T1 - T0)) s; Binaries grew by $(( $(size_mb "$PROJECT_DIR/Binaries") - B0 )) MB, Intermediate by $(( $(size_mb "$PROJECT_DIR/Intermediate") - I0 )) MB; free now $(free_mb "$OUT") MB"
  say "   compiled in $((T1 - T0)) s"
  if [ "$MODE" = compile ]; then
    python3 -I "$HERE/packread.py" compile "$LOGS/compile.log"
    say "COMPILES AS A GAME. Nothing was cooked or staged (--compile-only)."
    exit 0
  fi
fi

# ---- 2. cook and stage -----------------------------------------------------------------------------------------------
python3 -I "$HERE/reaches.py" --disk "$ENGINE" > "$LOGS/on-disk.txt" 2>&1 || { cat "$LOGS/on-disk.txt"; stop "assets the code names are not on this disk: start the game once with the Play icon (it makes them), then pack"; }
MAPS="/Game/Campaign/Maps/CampaignMap"
for A in $(python3 -I "$HERE/reaches.py" --engine-assets); do MAPS="$MAPS+$A"; done
COOKED_OURS=0
[ -e "$PROJECT_DIR/Saved/Cooked" ] || COOKED_OURS=1
T0="$(date +%s)"
if [ "$MODE" = stage ]; then
  say "2. staging again from the cook that is there... log: $LOGS/pack.log"
  "$UAT" BuildCookRun -project="$UPROJECT" -noP4 -utf8output -unattended -nocompileeditor -platform=Mac \
    -clientconfig=Development -target=TheaterCommand -skipcook -pak -stage -stagingdirectory="$OUT/stage" -NoDebugInfo \
    > "$LOGS/pack.log" 2>&1
else
  say "2. cooking all of the game's assets and staging (many minutes the first time)... log: $LOGS/pack.log"
  "$UAT" BuildCookRun -project="$UPROJECT" -noP4 -utf8output -unattended -nocompileeditor -platform=Mac \
    -clientconfig=Development -target=TheaterCommand -build -cook -CookAll -map="$MAPS" -pak -stage \
    -stagingdirectory="$OUT/stage" -NoDebugInfo > "$LOGS/pack.log" 2>&1
fi
PACKED=$?
[ "$COOKED_OURS" = 1 ] && [ -d "$PROJECT_DIR/Saved/Cooked" ] && echo "Made by Tools/standalone/package.sh (there was no Saved/Cooked before). package.sh --clean takes it away." > "$PROJECT_DIR/Saved/Cooked/standalone-kit.txt"
T1="$(date +%s)"
note "cook and stage: $((T1 - T0)) s, Unreal's tool said $PACKED; Saved/Cooked $(size_mb "$PROJECT_DIR/Saved/Cooked") MB, the stage $(size_mb "$OUT/stage") MB; free now $(free_mb "$OUT") MB"
python3 -I "$HERE/packread.py" pack "$LOGS/pack.log"
[ "$PACKED" = 0 ] || stop "Unreal's packing tool failed (above; the whole of it in $LOGS/pack.log)"

# ---- 3. where the game's own folder is inside the app ----------------------------------------------------------------
APP="$(find "$OUT/stage" -maxdepth 4 -type d -name '*.app' 2> /dev/null | head -n 1)"
PAKS="$(find "$OUT/stage" -type d -name Paks 2> /dev/null | head -n 1)"
INTO=""
[ -n "$PAKS" ] && INTO="$(dirname "$(dirname "$PAKS")")"
[ -n "$INTO" ] || INTO="$(dirname "$(find "$OUT/stage" -type d -path '*/TheaterCommand/Content' 2> /dev/null | head -n 1)" 2> /dev/null)"
if [ -z "$APP" ] || [ -z "$INTO" ] || [ ! -d "$INTO" ]; then
  find "$OUT/stage" -maxdepth 5 | head -n 40
  stop "the stage has no app with a Content/Paks folder where this looks (its first folders above): say where, and mend package.sh and run.sh"
fi
note "app: $APP"
note "the game's folder in it: $INTO"

# ---- 4. the loose files ----------------------------------------------------------------------------------------------
say "3. laying the loose files into $INTO"
# shellcheck disable=SC2086
python3 -I "$HERE/carry.py" --into "$INTO" $COPY --list "$OUT/carried.txt" > "$LOGS/carry.txt" 2>&1
CARRIED=$?
tail -n 3 "$LOGS/carry.txt"
note "$(tail -n 1 "$LOGS/carry.txt")"
[ "$CARRIED" = 0 ] || stop "the loose files were not all laid ($LOGS/carry.txt)"

# ---- 5. what came out ------------------------------------------------------------------------------------------------
HOLES=0
COOKED="$(find "$PROJECT_DIR/Saved/Cooked" -maxdepth 1 -mindepth 1 -type d 2> /dev/null | head -n 1)"
if [ -n "$COOKED" ]; then
  if ! python3 -I "$HERE/reaches.py" --cooked "$COOKED" > "$LOGS/cooked.txt" 2>&1; then
    HOLES=1
    cat "$LOGS/cooked.txt"
    say "THE COOK LEFT OUT assets the code asks for by name (above). The game will miss them. README.md, 'When the cook leaves something out'."
  fi
  note "$(tail -n 1 "$LOGS/cooked.txt")"
fi
BIN="$(find "$APP/Contents/MacOS" -maxdepth 1 -type f 2> /dev/null | head -n 1)"
ARCHS="$(lipo -archs "$BIN" 2> /dev/null || echo 'not read')"
note "program: $BIN ($(size_mb "$BIN") MB; built for: $ARCHS); the app $(size_mb "$APP") MB as the disk counts it (clones are counted whole)"
note "free at the end: $(free_mb "$OUT") MB"
say "the program: $BIN ($(size_mb "$BIN") MB, built for: $ARCHS)"
say "free now: $(free_mb "$OUT") MB. What each step took: $OUT/manifest.txt"
if [ "$HOLES" = 1 ]; then
  say "PACKED WITH HOLES: it can be started (Tools/standalone/run.sh), but read the list above first."
  exit 3
fi
say "PACKED. Start it with Tools/standalone/run.sh (its own saved wars; --with-my-saves gives it a copy of yours)."
