#!/bin/bash
# tools/land-lines/run.sh <piece's key | ticket.json> <seed> <me|none> <seconds after contact> [words]
# How many of a battle's drawn shots go through a hill, a house or a closed hedge bank (measure.ts says how it looks). The 3D
# field comes from tools/land-luck/hedges.sh's small program (FIELD=<it>, else built here, some minutes, once a work folder).
set -euo pipefail
cd "$(dirname "$0")/../.."
W="${WORK:-/tmp/land-lines}"; mkdir -p "$W"
if [ -z "${FIELD:-}" ]; then FIELD="$W/writer"; [ -x "$FIELD" ] || nice -n 10 tools/land-luck/hedges.sh "$FIELD"; fi
export FIELD FIELD_DIR="${FIELD_DIR:-$W/fields}"
[ -n "${BUNDLE:-}" ] || { BUNDLE="$W/measure.mjs"; node_modules/.bin/esbuild tools/land-lines/measure.ts --bundle --platform=node --format=esm --outfile="$BUNDLE" --log-level=warning; }
node "$BUNDLE" "$@"
