#!/bin/bash
# The sea battle he commands, by its two doors, as a player takes them: the page for a battle of his own, and the card at
# a month's end. Played on the game's own bundle (Content/Rules/campaign-rules.js) in a bare JavaScript with nothing of
# node's, every call made in JSON as FCampaignSession makes it. Checks what the C++ reads. About half a minute.
# "words" after it prints the offers, cards and lines as he would read them.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
[ -d "$REPO/unreal/.tools/node/bin" ] && export PATH="$REPO/unreal/.tools/node/bin:$PATH"
exec node "$HERE/play.mjs" "$HERE/../../Content/Rules/campaign-rules.js" "$@"
