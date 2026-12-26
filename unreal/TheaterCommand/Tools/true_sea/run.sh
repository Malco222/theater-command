#!/bin/bash
# The campaign map's true sea, its cloud test (release 2, tc.Map.TrueSea): runs the real build_sea_true out of
# Tools/build_content.py against a stand-in for Unreal's editor and works the graph out as numbers over whole squares of
# sea, with the two pictures the Mac imports. What it checks stands at the top of true_sea_test.py. Under a minute.
# Needs python3 with numpy and Pillow. Usage: Tools/true_sea/run.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
"${PYTHON:-python3}" "$HERE/true_sea_test.py"
