#!/bin/sh
# The war table's screens without Unreal: lays them from the rules' answers, checks them, and draws them.
# Tools/war_table/run.sh <work folder> <map picture or -> <view.json>...
# Each view may have a line beside it, <view>.marks: where the plans' places stand on the screen ("x,y,fx,fy;x,y,...").
# WIDE and HIGH: the window (1920 by 1080). SCALE: the picture's pixels a window pixel (1). Needs g++ and Playwright's Chromium.
set -e
here=$(cd "$(dirname "$0")" && pwd); work=$1; map=$2; shift 2
fonts=$here/../../Content/Fonts; src=$here/../../Source/TheaterCommand
mkdir -p "$work"
[ -s "$work/advances.txt" ] || node "$here/draw.cjs" advances "$fonts" "$work/advances.txt"
g++ -std=c++20 -O1 -Wall -Wextra -Wshadow -Wno-missing-field-initializers -I "$src" "$here/look.cpp" "$src/Campaign/WarTableLook.cpp" -o "$work/look"
faults=0; list=
for view in "$@"; do
  name=$(basename "$view" .json); marks=; [ -f "${view%.json}.marks" ] && marks=$(cat "${view%.json}.marks")
  "$work/look" "$view" "$work/advances.txt" "${WIDE:-1920}" "${HIGH:-1080}" "$marks" "${POINTER:-}" > "$work/$name.draws.json" || faults=1
  list="$list $work/$name.draws.json $work/$name.jpg"
done
node "$here/draw.cjs" draw "$fonts" "$map" "${SCALE:-1}" $list
exit $faults
