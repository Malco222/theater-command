#!/bin/bash
# tc.Speed.RestSpread (waste, 26 December 2026), its cloud proof: the controller's own ShowWar and everything that lays the
# rest of the table after a month's end or an order, cut out of the game's sources (cut.py) and built with no engine on a
# table that remembers what it was told and a clock moved by hand (proof.cpp).
#
# Proved here: the same wars, played with the switch at 0, 1, 2 and turned, with stops of the month's tour, months' ends and
# pages that come while the table is still being laid, stand on the same table whenever nothing is owed, and that table is the war as it stands;
# the parts are laid in the order they were, none twice; the war is kept only once all of it is laid; the rivers are
# painted once and not twice; the borders, drawn three frames after the ground changed hands, have that frame to themselves; an order that changes next to nothing takes no frame more; a run that takes pictures is
# owed nothing; and a list dropped on the way leaves nothing unpainted.
# Not proved here: what each part takes on the Mac (the clock's figures are the Mac's of 24 December), and how the
# fraction of a second looks in which the haze and the mud are still the month before's.
#
# Usage: Tools/rest_spread/run.sh [wars]     (as it comes 24, a third of a minute)
#        BREAK=1 Tools/rest_spread/run.sh    (the same, then with each of the breakages below in the game's text: each must be found)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$(cd "$HERE/../.." && pwd)/Source/TheaterCommand"
OUT="${REST_SPREAD_OUT:-${TMPDIR:-/tmp}/rest_spread}"
mkdir -p "$OUT"
build() {
  "${CXX:-g++}" -std=c++20 -O2 -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror -fsanitize=address,undefined -fno-sanitize-recover=undefined \
    -I"$1" "$HERE/proof.cpp" -o "$1/proof"
}
rm -rf "$OUT/cut"
python3 "$HERE/cut.py" "$SRC" "$OUT/cut"
build "$OUT/cut"
"$OUT/cut/proof" "${1:-24}"
[ -n "${BREAK:-}" ] || exit 0

Found=0 All=0
broken() { # what | file | the words | what stands in their place
  All=$((All + 1))
  rm -rf "$OUT/broken"; cp -r "$OUT/cut" "$OUT/broken"; rm -f "$OUT/broken/proof"
  python3 - "$OUT/broken/$2" "$3" "$4" <<'PY'
import sys
name, was, now = sys.argv[1:]
text = open(name, encoding='utf-8').read()
if text.count(was) != 1:
    sys.exit('run.sh: "%s" stands %d times in %s' % (was, text.count(was), name))
open(name, 'w', encoding='utf-8').write(text.replace(was, now))
PY
  build "$OUT/broken"
  if "$OUT/broken/proof" 6 > "$OUT/broken/told.txt" 2>&1; then echo "NOT FOUND  $1"; else Found=$((Found + 1)); echo "found      $1: $(grep -m1 '^FAULT' "$OUT/broken/told.txt" | cut -c8-150)"; fi
}
broken "what is left goes to the end of the list" rest.inc 'Afterwards.Insert(TFunction<void()>([this, Laying]() { ShowRestStep(Laying); }), 0); }' 'Afterwards.Add(TFunction<void()>([this, Laying]() { ShowRestStep(Laying); })); }'
broken "a new picture goes on where the last one was" show_war.inc 'RestNext = 0;' ';'
broken "a page's picture leaves the older step its parts" rest.inc 'if (Laying != RestLaying)' 'if (false)'
broken "a stop lays the war as it stands now" stop.inc 'RestStop = bRestLater ? WatchIndex - 1 : INDEX_NONE;' ';'
broken "the month's end lays the last stop" show_war.inc 'RestStop = INDEX_NONE;' ';'
broken "one part is left out" rest.inc 'while (RestNext < RestParts)' 'while (RestNext < RestParts - 1)'
broken "a part is told twice" rest.inc 'const int32 Part = RestNext++;' 'static bool bAgain = false; const int32 Part = RestNext; bAgain = Part == 1 && !bAgain; if (!bAgain) { ++RestNext; }'
broken "a run of pictures is spread too" rest.inc '!bScripted && ' ''
broken "no frame's end is looked for" rest.inc '>= RestFrame' '>= 1000.0 * RestFrame'
broken "a frame for every part" rest.inc '>= RestFrame' '>= 0.0'
broken "the paints owed are forgotten" map.inc 'if (bRiverInksOwed && !RecolourRivers())' 'if (false && !RecolourRivers())'
broken "the paints are owed for ever" tick_rivers.inc 'if (bRiverInksOwed && GFrameCounter > InPartsUntil)' 'if (false)'
broken "the paints are never put off" show_war.inc 'Map->LayInParts(bPictureFirst && SpreadsRest());' 'Map->LayInParts(false);'
broken "the factories are tended between two parts" tick_works.inc 'GFrameCounter > InPartsUntil && ' ''
broken "a month is told at every frame" rest.inc 'if (Afterwards.Num() == 0)' 'if (true)'
broken "a part is laid beside the borders" rest.inc 'RestWaited != GFrameCounter' 'false'
broken "the borders' frame is left more than once" rest.inc 'RestWaited = GFrameCounter;' ';'
broken "the borders are not told" camera.inc 'if (bBordersNow)' 'if (bBordersNow && false)'
echo "$Found of $All breakages found"
[ "$Found" = "$All" ]
