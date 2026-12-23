#!/bin/bash
# Makes the game's sound effects and brings them into the game.
# The effects are synthesised by make_sounds.mjs (it needs Node.js); Unreal then imports them.
# The real recordings in Sounds/Real (see Sounds/Real/CREDITS.md) are imported beside them, to
# /Game/Campaign/Sounds/Real: the game plays a recording wherever it has one for the moment, and the
# synthesised stand-in otherwise (Source/TheaterCommand/Campaign/CampaignSounds.cpp).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
PROJECT="$(cd "$HERE/.." && pwd)"
REPO="$(cd "$PROJECT/../.." && pwd)"
ENGINE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
# What the sounds are made from, as one stamp: the synthesiser's script, every real recording in Sounds/Real and every
# crew radio line in Sounds/Radio (release 2: a new line or a new voice makes them again).
# ("build_sounds.sh --stamp" prints it and does nothing else: the launcher asks, to know when to make them again.)
# (LC_ALL=C: the order of the files, and so the stamp, is the same in every shell and from every window)
STAMP="$( (export LC_ALL=C; cat "$HERE/make_sounds.mjs"; cat "$PROJECT"/Sounds/Real/*.wav 2> /dev/null || true; cat "$PROJECT"/Sounds/Radio/*.wav 2> /dev/null || true) | shasum | cut -d' ' -f1)"
if [ "${1:-}" = "--stamp" ]; then
  echo "$STAMP"
  exit 0
fi
[ -d "$REPO/unreal/.tools/node/bin" ] && export PATH="$REPO/unreal/.tools/node/bin:$PATH"
if ! command -v node > /dev/null; then
  echo "Node.js was not found. The sound effects cannot be made without it." >&2
  exit 1
fi
mkdir -p "$PROJECT/Saved/Sounds"
node "$HERE/make_sounds.mjs" "$PROJECT/Saved/Sounds"
# The crew radio's takes (8 kHz in the repository) brought to 24 kHz with macOS's best sample-rate converter, so that the
# game never stretches them linearly from 8 kHz (that leaves a faint metallic fizz above the voice; build_sounds.py
# imports these when every take is here). 24 kHz is as clean as 48 (measured: -53 dB of fizz against -28 at 8 kHz) at
# half the room. The copies (about 440 MB) are cleared once the import has them all.
if command -v afconvert > /dev/null && [ -d "$PROJECT/Sounds/Radio" ]; then
  mkdir -p "$PROJECT/Saved/Sounds/Radio24"
  (cd "$PROJECT/Sounds/Radio" && for f in *.wav; do
     [ "$PROJECT/Saved/Sounds/Radio24/$f" -nt "$f" ] || echo "$f"
   done) | xargs -P 4 -I{} afconvert -f WAVE -d LEI16@24000 --src-complexity bats -r 127 \
       "$PROJECT/Sounds/Radio/{}" "$PROJECT/Saved/Sounds/Radio24/{}" \
    || echo "Theater Command: some crew radio takes could not be converted; the 8 kHz takes are imported as they are"
  # a take removed from the repository goes from the copies too
  (cd "$PROJECT/Saved/Sounds/Radio24" && for f in *.wav; do [ -f "$PROJECT/Sounds/Radio/$f" ] || rm -f "$f"; done)
  echo "Theater Command: $(ls "$PROJECT/Saved/Sounds/Radio24" | grep -c '\.wav$') crew radio takes at 24 kHz"
fi
"$ENGINE/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PROJECT/TheaterCommand.uproject" -run=pythonscript -script="$HERE/build_sounds.py" -unattended -nosplash -nullrhi -stdout 2>&1 | grep -E "Theater Command:|Error|error:|Traceback" | tee "$PROJECT/Saved/Sounds/import.txt" || true
# Every sound imported ("N of N"): the crew radio's converted copies have done their work.
if sed -n 's/.*Theater Command: \([0-9]*\) of \([0-9]*\) sound effects imported.*/\1 \2/p' "$PROJECT/Saved/Sounds/import.txt" \
  | awk '$1 > 0 && $1 == $2 { all = 1 } END { exit !all }'; then
  rm -rf "$PROJECT/Saved/Sounds/Radio24"
fi
ls "$PROJECT/Content/Campaign/Sounds/" 2> /dev/null | wc -l | xargs echo "sounds in the game:" || { echo "The sounds were not imported." >&2; exit 1; }
# Note which version of the effects this was made from, so the launcher knows when to make them again.
echo "$STAMP" > "$PROJECT/Saved/Sounds/made-from.txt"
