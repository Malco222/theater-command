#!/bin/bash
# Room on the MacBook Air (25 December 2026; Brian's Mac has 1 to 2 GB free): the game's model and data files are text, some
# 1.5 GB of it on the disk, and macOS can keep a file squeezed without anything that reads it noticing: the same name,
# the same bytes when read, a fifth to a third of the room (the way Apple keeps its own apps). By a count in the cloud
# (zlib in the 64 KB pieces macOS uses): Content/Models 1,398 MB of .json, .hull and .skin to about 310, Content/Data's 92
# to 17, Tools' 82 to 9.
#
# Each file is copied squeezed beside itself (ditto --hfsCompression, on every Mac), read back and compared byte for byte
# (cmp), and only then put in the old one's place, in one step (mv): stopped at any moment, every file is whole. Nothing
# is deleted, nothing changes for git but the date it last looked. A file that git or a tool writes again is plain again,
# so this is run after an update; files squeezed already are passed over. Not while the game runs or a build does.
#
# Usage: Tools/mac_squeeze.sh [--look] [folder ...]     (default: Content/Models Content/Data Tools)
#   --look   says what it would do and changes nothing
# Ends 0 when every file it touched is the same to the byte; 1 (and says which) when one was not: that one is left as it was.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="${SQUEEZE_ROOT:-$(cd "$HERE/.." && pwd)}"
LEAST=65536        # (smaller files take a block or two anyhow)
LOOK=0
FOLDERS=()
for A in "$@"; do
  case "$A" in
    --look) LOOK=1 ;;
    -*) echo "mac_squeeze: unknown word $A"; exit 2 ;;
    *) FOLDERS+=("$A") ;;
  esac
done
if [ ${#FOLDERS[@]} -eq 0 ]; then FOLDERS=(Content/Models Content/Data Tools); fi
if [ "$(uname)" != "Darwin" ] && [ -z "${SQUEEZE_REHEARSE:-}" ]; then echo "mac_squeeze: only macOS squeezes files this way"; exit 2; fi
if pgrep -f "UnrealEditor|UnrealBuildTool|TheaterCommand.app" > /dev/null 2>&1; then
  echo "mac_squeeze: the game or a build is running; run this when it has ended"; exit 2
fi
cd "$ROOT" || exit 2

# (on the disk, in 512 byte blocks, and the flag macOS sets on a squeezed file)
blocks() { stat -f %b "$1"; }
squeezed() { [ $(( $(stat -f %f "$1") & 32 )) -ne 0 ]; }

BEFORE=0; AFTER=0; DONE=0; ALREADY=0; WORSE=0; BAD=0; TRIED=0
LEFT="" # the copy in hand, taken away if this is stopped
trap '[ -n "$LEFT" ] && rm -f "$LEFT"; exit 130' INT TERM
while IFS= read -r -d '' F; do
  if squeezed "$F"; then ALREADY=$((ALREADY + 1)); continue; fi
  WAS=$(blocks "$F")
  if [ $LOOK -eq 1 ]; then BEFORE=$((BEFORE + WAS)); TRIED=$((TRIED + 1)); continue; fi
  LEFT="$F.squeeze$$"
  if ! ditto --hfsCompression "$F" "$LEFT" || ! cmp -s "$F" "$LEFT"; then
    echo "  FAIL $F: its squeezed copy is not the same; left as it was"; BAD=$((BAD + 1)); rm -f "$LEFT"; LEFT=""; continue
  fi
  TRIED=$((TRIED + 1))
  NOW=$(blocks "$LEFT")
  if ! squeezed "$LEFT" || [ "$NOW" -ge "$WAS" ]; then
    WORSE=$((WORSE + 1)); rm -f "$LEFT"; LEFT=""
    if [ $DONE -eq 0 ] && [ $WORSE -ge 12 ]; then echo "mac_squeeze: this disk keeps them plain (12 files tried, none squeezed); nothing changed"; exit 1; fi
    continue
  fi
  mv -f "$LEFT" "$F"; LEFT=""
  BEFORE=$((BEFORE + WAS)); AFTER=$((AFTER + NOW)); DONE=$((DONE + 1))
done < <(find "${FOLDERS[@]}" -type f \( -name '*.json' -o -name '*.hull' -o -name '*.skin' \) -size +"$LEAST"c -print0)

MB() { echo $(( $1 / 2048 )); }
if [ $LOOK -eq 1 ]; then
  echo "mac_squeeze: $TRIED files, $(MB $BEFORE) MB on the disk, would be squeezed; $ALREADY are already"
else
  echo "mac_squeeze: $DONE files, $(MB $BEFORE) MB to $(MB $AFTER) MB on the disk; $ALREADY squeezed before, $WORSE kept plain (no gain), $BAD not the same and left"
  # (git looks at each once more, so that its next status is quick)
  git update-index -q --refresh > /dev/null 2>&1 || true
fi
[ $BAD -eq 0 ]
