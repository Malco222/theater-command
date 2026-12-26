#!/bin/bash
# record.sh <out folder> <ticket file or set piece> [seed] [words] [seconds a tick]: a whole battle as he plays it, written
# for the film maker (record.ts says how). FIELD=<program> saves building the field's writer (tools/land-luck/hedges.sh).
#   Tools/land_live/record.sh /tmp/khw ticket.json && LAND_FILM_NO_WAYS=1 Tools/land_film/run.sh /tmp/khw/whole.json …
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$(cd "$HERE/../../../.." && pwd)"
W="${LAND_LIVE_OUT:-${TMPDIR:-/tmp}/land_record}"; mkdir -p "$W"
if [ -z "${FIELD:-}" ]; then FIELD="$W/writer"; [ -x "$FIELD" ] || nice -n 10 "$REPO/tools/land-luck/hedges.sh" "$FIELD"; fi
export FIELD SHIP="$REPO/unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp"
"$REPO/node_modules/.bin/esbuild" "$HERE/record.ts" --bundle --platform=node --format=esm --outfile="$W/record.mjs" --log-level=warning
node "$W/record.mjs" "$@"
