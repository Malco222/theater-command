#!/bin/bash
# The launch trim's own check (25 December 2026): trimwords.py and trimread.py held against launches made up on the
# spot, in the shape the MacBook Air's Unreal 5.8.4 writes its logs. It needs no Unreal and no Mac, and takes seconds.
# What it cannot show is the trial itself: whether this engine takes the word, what a launch then saves, and that the
# pictures stay the same. That is flown on the Mac (trimwords.py says how to judge it).
#   Tools/launch_trim/run.sh
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
python3 -I "$HERE/selfcheck.py" || { echo "launch_trim: FAIL"; exit 1; }
echo "launch_trim: PASS"
