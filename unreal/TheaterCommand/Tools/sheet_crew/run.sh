#!/bin/bash
# A fine sheet's own helpers (tc.Speed.QuietModel 5, tc.Speed.SheetHands), checked in the cloud with real threads, plain and
# under the thread sanitizer. The parts of Campaign/TheaterSpeed.h and .cpp that hand the loops out are cut from the files
# as they stand, so a change there is a change here.   bash Tools/sheet_crew/run.sh   (about 20 s; -v shows the commands)
set -e
[ "$1" = "-v" ] && set -x
cd "$(dirname "$0")/../.."
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT
SPEED=Source/TheaterCommand/Campaign/TheaterSpeed
python3 -I - "$SPEED" "$OUT" <<'PY'
import sys
speed, out = sys.argv[1:]
def cut(text, first, last, name):
    a = text.index(first)
    part = text[a:text.index(last, a)]
    open(out + '/' + name, 'w').write(part)
head, body = open(speed + '.h', encoding='utf8').read(), open(speed + '.cpp', encoding='utf8').read()
cut(head, '\tstruct FQuietModelling\n', '\t/**\n\t * What was made in a frame', 'cut_speed_h.inl')
cut(body, '\tthread_local int32 QuietHere', '\n\t// (What was made', 'cut_speed_locals.inl')
cut(body, '\tFQuietModelling::FQuietModelling(', '\tvoid NoteMade(', 'cut_speed_cpp.inl')
PY
FLAGS="-std=c++20 -Wall -Wextra -Wshadow -Werror -DPLATFORM_MAC=0 -I$OUT -ITools/sheet_crew -ISource/TheaterCommand -pthread"
said() { local what="$1" words; shift; words=$(timeout 100 "$@" 2>&1) && echo "$what: $words" || { echo "$what: $words" | tail -40; exit 1; }; }
for CXX in g++ clang++; do
  command -v $CXX >/dev/null || continue
  WORDS="$FLAGS"; [ $CXX = clang++ ] && WORDS="$FLAGS -Wshadow-field -Wno-unused-lambda-capture" # (ModelAside's How is read on a Mac alone)
  $CXX $WORDS -O2 Tools/sheet_crew/sheet_crew_test.cpp -o "$OUT/test"
  for turn in 1 2 3; do said "$CXX" "$OUT/test"; done
  if $CXX $WORDS -O1 -g -fsanitize=thread Tools/sheet_crew/sheet_crew_test.cpp -o "$OUT/tsan" 2>/dev/null; then said "$CXX, thread sanitizer" "$OUT/tsan"; fi
done
