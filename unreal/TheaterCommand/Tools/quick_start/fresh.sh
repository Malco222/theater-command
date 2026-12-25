#!/bin/bash
# Quick start (25 December 2026): has anything the Play icon's checks look at changed since they last ran clean?
#
# Before the game starts, the Play icon does four things, every time: it asks Unreal's build tool whether the game's
# code is built (some three seconds on the MacBook Air to hear "up to date"), bundles the campaign rules again, and
# works out what the music and the sound effects were made from (the sounds' stamp reads every recording, 300 MB).
# On a Mac where nothing has changed since the last start all four end as they began. This script can tell that
# without doing them: it keeps a short note of what they last ran on, and compares.
#
#   fresh.sh check         exit 0 and "fresh: ..." when nothing has changed since the note; otherwise exit 1 and why
#   fresh.sh mark [M] [S]  after the four ran clean: write the note. M and S are the music's and the sounds' stamps
#                          where the caller has them already (the Play icon does); without them they are asked for
#   fresh.sh why           what check says, and the note against what is here now, line by line
#   fresh.sh key           the note as it would be written now
#   fresh.sh forget        take the note away: the next start is a full one
#
# "Nothing has changed" is said only when all of this holds, and a full start is the answer to every doubt:
#   - the checkout's commit holds the same folders the four are made from (the code, the project file, the rules
#     with src and data, the tools, the recordings, the score, the Play icon itself, the bundler's version);
#   - not one file in those folders differs from the commit, and none has been added;
#   - Unreal is the same Unreal (its version file and its editor program, by size and time);
#   - the built code is the file the note was written for, and the build tool's record names it;
#   - the rules' bundle is that same file, the music and the sound effects are in place and made from the same;
#   - no build is running now.
# Off without touching anything: TC_FULL_START=1 in the environment, or an empty file Saved/QuickStart/off.
#
# It writes one file, Saved/QuickStart/made-from.txt, and reads the rest. The Mac's own bash (3.2) runs it.
# (TC_QUICK_BUILDING: for the kit's own check, which runs a copy of it in a made-up game.)
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
PROJECT="$(cd "$HERE/../.." && pwd)"
ENGINE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
KEPT="$PROJECT/Saved/QuickStart/made-from.txt"
OFF="$PROJECT/Saved/QuickStart/off"
BIN="$PROJECT/Binaries/Mac"
REASON=""
TAB="$(printf '\t')"
DARWIN=0
[ "$(uname)" = "Darwin" ] && DARWIN=1

# A file's size and time, or "none".
ident() {
  if [ ! -e "$1" ]; then
    echo "none"
  elif [ "$DARWIN" = 1 ]; then
    stat -f '%z %m' "$1"
  else
    stat -c '%s %Y' "$1"
  fi
}

# Is Unreal's build tool at work on this Mac? (The Play icon's own build waits for it; a quick start must not pass it.)
building() {
  if [ -n "${TC_QUICK_BUILDING:-}" ]; then
    [ "$TC_QUICK_BUILDING" = 1 ]
    return
  fi
  pgrep -f 'UnrealBuildTool' > /dev/null 2>&1
}

# The note as it would be written now, left in NOTE. Returns 1, with REASON set, where no note can be trusted.
NOTE=""
note() {
  local top pre here inputs trees changed first count current newest music sounds
  NOTE=""
  if ! top="$(git -C "$PROJECT" rev-parse --show-toplevel 2> /dev/null)" || [ -z "$top" ]; then
    REASON="the game's folder is not in a git checkout, so nothing says what has changed"
    return 1
  fi
  pre="$(git -C "$PROJECT" rev-parse --show-prefix 2> /dev/null)"
  pre="${pre%/}"
  here="$(cd "$PROJECT/../.." && pwd -P)"
  if [ "$(cd "$top" && pwd -P)" != "$here" ] || [ -z "$pre" ]; then
    REASON="the game's folder is not two folders down in its checkout, where the rules' bundler looks for src and data"
    return 1
  fi
  inputs=(
    "$pre/Source"
    "$pre/TheaterCommand.uproject"
    "$pre/Plugins"
    "$pre/Rules"
    "$pre/Tools"
    "$pre/Sounds"
    "$pre/Music"
    "$(dirname "$pre")/Play Theater Command.command"
    "src"
    "data"
    "package.json"
    "package-lock.json"
    "tsconfig.json"
  )
  if ! trees="$(git -C "$top" ls-tree HEAD -- "${inputs[@]}" 2> /dev/null)" || [ -z "$trees" ]; then
    REASON="git could not read the checkout's commit"
    return 1
  fi
  # (.DS_Store: the Finder leaves one in every folder it has shown, and only unreal/.gitignore names it)
  if ! changed="$(GIT_OPTIONAL_LOCKS=0 git -C "$top" status --porcelain --untracked-files=all -- "${inputs[@]}" ':(exclude,glob)**/.DS_Store' 2> /dev/null)"; then
    REASON="git could not say whether files have changed"
    return 1
  fi
  if [ -n "$changed" ]; then
    count="$(printf '%s\n' "$changed" | wc -l | tr -d ' ')"
    first="$(printf '%s\n' "$changed" | head -n 1 | cut -c4-)"
    REASON="$count file(s) differ from the checkout's commit or are new (the first: $first)"
    return 1
  fi
  if [ ! -f "$ENGINE/Engine/Build/Build.version" ] || [ ! -e "$ENGINE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" ]; then
    REASON="Unreal's editor was not found at $ENGINE"
    return 1
  fi
  current="$(sed -n 's/.*"TheaterCommand": "\(.*\)".*/\1/p' "$BIN/UnrealEditor.modules" 2> /dev/null)"
  newest="$(ls -t "$BIN"/libUnrealEditor-TheaterCommand*.dylib 2> /dev/null | head -n 1)"
  [ -n "$newest" ] && newest="$(basename "$newest")"
  if [ -z "$current" ] || [ -z "$newest" ]; then
    REASON="the game's code is not built yet"
    return 1
  fi
  if [ "$current" != "$newest" ]; then
    REASON="the newest build is $newest but the build tool's record names $current"
    return 1
  fi
  if [ ! -f "$PROJECT/Content/Rules/campaign-rules.js" ]; then
    REASON="the rules' bundle is not there"
    return 1
  fi
  if [ ! -f "$PROJECT/Content/Campaign/Music/Theme.uasset" ] || [ ! -f "$PROJECT/Content/Campaign/Music/Battle.uasset" ]; then
    REASON="the music is not made yet"
    return 1
  fi
  if [ ! -d "$PROJECT/Content/Campaign/Sounds" ]; then
    REASON="the sound effects are not made yet"
    return 1
  fi
  music="$(cat "$PROJECT/Saved/Music/made-from.txt" 2> /dev/null)"
  sounds="$(cat "$PROJECT/Saved/Sounds/made-from.txt" 2> /dev/null)"
  if [ -z "$music" ] || [ -z "$sounds" ]; then
    REASON="nothing says what the music or the sound effects were made from"
    return 1
  fi
  NOTE="quick start note 1
$(printf '%s\n' "$trees" | sed 's/^[0-9]* [a-z]* /made of /')
unreal $(ident "$ENGINE/Engine/Build/Build.version") / $(ident "$ENGINE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor")
code $current $(ident "$BIN/$current") / $(ident "$BIN/UnrealEditor.modules")
rules $(ident "$PROJECT/Content/Rules/campaign-rules.js")
music $music / $(ident "$PROJECT/Content/Campaign/Music/Theme.uasset") / $(ident "$PROJECT/Content/Campaign/Music/Battle.uasset")
sounds $sounds / $(ls "$PROJECT/Content/Campaign/Sounds" | wc -l | tr -d ' ') files"
}

# What a line of the note is about, in the Play icon's own words.
about() {
  local line="$1"
  if [ "${line#made of }" != "$line" ]; then
    line="${line#made of }"
    line="${line#*"$TAB"}"
    echo "the checkout has another \"$line\""
  elif [ "${line#unreal }" != "$line" ]; then
    echo "Unreal itself has changed"
  elif [ "${line#code }" != "$line" ]; then
    echo "the built code is not the file the note was written for"
  elif [ "${line#rules }" != "$line" ]; then
    echo "the rules' bundle is not the file the note was written for"
  elif [ "${line#music }" != "$line" ]; then
    echo "the music has been made again, or made from something else"
  elif [ "${line#sounds }" != "$line" ]; then
    echo "the sound effects have been made again, or made from something else"
  else
    echo "the note is of another kind"
  fi
}

# Exit 0 when a start may skip the four checks; otherwise REASON says why not.
fresh() {
  local kept line
  if [ -n "${TC_FULL_START:-}" ]; then
    REASON="TC_FULL_START is set"
    return 1
  fi
  if [ -e "$OFF" ]; then
    REASON="switched off by the file Saved/QuickStart/off"
    return 1
  fi
  if [ ! -s "$KEPT" ]; then
    REASON="no note yet: the four checks have not run clean since the quick start came (or the note was taken away)"
    return 1
  fi
  if building; then
    REASON="Unreal's build tool is at work on this Mac"
    return 1
  fi
  note || return 1
  kept="$(cat "$KEPT")"
  if [ "$NOTE" = "$kept" ]; then
    return 0
  fi
  # (the first line that is in one and not in the other says what changed)
  REASON="the note and the Mac no longer agree"
  while IFS= read -r line; do
    if ! printf '%s\n' "$kept" | grep -qxF -- "$line"; then
      REASON="$(about "$line")"
      break
    fi
  done <<EOF
$NOTE
EOF
  return 1
}

case "${1:-}" in
  check)
    if fresh; then
      echo "fresh: nothing the game is built from has changed since the last full start"
      exit 0
    fi
    echo "a full start: $REASON"
    exit 1
    ;;
  why)
    if fresh; then
      echo "fresh: nothing the game is built from has changed since the last full start"
      STATE=0
    else
      echo "a full start: $REASON"
      STATE=1
    fi
    echo
    echo "The note ($KEPT):"
    if [ -s "$KEPT" ]; then sed 's/^/  /' "$KEPT"; else echo "  none"; fi
    echo "What is here now:"
    if note; then
      printf '%s\n' "$NOTE" | sed 's/^/  /'
    else
      echo "  no note can be written: $REASON"
    fi
    exit "$STATE"
    ;;
  key)
    note || { echo "no note can be written: $REASON" >&2; exit 1; }
    printf '%s\n' "$NOTE"
    ;;
  mark)
    MUSIC="${2:-}"
    SOUNDS="${3:-}"
    [ -n "$MUSIC" ] || MUSIC="$("$PROJECT/Tools/build_music.sh" --stamp 2> /dev/null)"
    [ -n "$SOUNDS" ] || SOUNDS="$("$PROJECT/Tools/build_sounds.sh" --stamp 2> /dev/null)"
    WHY=""
    if [ -z "$MUSIC" ] || [ "$(cat "$PROJECT/Saved/Music/made-from.txt" 2> /dev/null)" != "$MUSIC" ]; then
      WHY="the music is not made from what is here now"
    elif [ -z "$SOUNDS" ] || [ "$(cat "$PROJECT/Saved/Sounds/made-from.txt" 2> /dev/null)" != "$SOUNDS" ]; then
      WHY="the sound effects are not made from what is here now"
    elif building; then
      WHY="Unreal's build tool is at work on this Mac"
    elif ! note; then
      WHY="$REASON"
    fi
    if [ -n "$WHY" ]; then
      # (no note is better than an old one: the next start is a full one)
      rm -f "${KEPT:?}"
      echo "no note written: $WHY"
      exit 1
    fi
    mkdir -p "$(dirname "$KEPT")" || exit 1
    printf '%s\n' "$NOTE" > "$KEPT.new" && mv -f "$KEPT.new" "$KEPT" || exit 1
    echo "noted: the next start skips the four checks while nothing changes"
    ;;
  forget)
    rm -f "${KEPT:?}"
    echo "the note is taken away: the next start is a full one"
    ;;
  *)
    sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'
    exit 2
    ;;
esac
