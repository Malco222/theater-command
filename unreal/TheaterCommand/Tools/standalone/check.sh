#!/bin/bash
# The stand-alone kit's own check (25 December 2026): reaches.py, carry.py, package.sh, run.sh, packread.py and
# standread.py held against a made-up game, a stand-in for Unreal's tools and made-up logs, and reaches.py against the
# game's real sources. It needs no Unreal and no Mac, and takes seconds. What it cannot show is the trial itself:
# that Unreal 5.8.4 compiles, cooks and stages this game, and what the stand-alone game then saves (README.md).
#   Tools/standalone/check.sh
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
python3 -I "$HERE/selfcheck.py" || { echo "standalone: FAIL"; exit 1; }
echo "standalone: PASS"
