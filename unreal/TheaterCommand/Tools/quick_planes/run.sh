#!/bin/bash
# tc.Speed.QuickPlanes, checked in the cloud: every mesh of an air battle's aircraft made through Unreal's editing format and
# straight into the drawing buffers, the two held against each other to the bit (quick_planes_test.cpp says how). The game's
# own files over the stand-in of Tools/air_hull_mesh. With g++ and clang++, and once under the thread sanitizer.
#   bash Tools/quick_planes/run.sh   (some minutes; "quick": one compiler, three aircraft, no sanitizer; "threads": the sanitizer alone)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
STUB="$ROOT/Tools/air_hull_mesh"
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT
python3 -I - "$SRC/Battle" "$OUT/engine" <<'PY'
import os, re, sys
src, out = sys.argv[1:]
# (every header of the engine's that the files ask for is the stand-in)
for name in ('AirHull.cpp', 'AirHull.h', 'StraightMesh.cpp', 'StraightMesh.h'):
    for head in re.findall(r'#include "([^"]+)"', open(f'{src}/{name}', encoding='utf8').read()) + ['Battle/AirBands.h']:
        if head.startswith('Battle/') and head != 'Battle/AirBands.h':
            continue
        os.makedirs(os.path.dirname(f'{out}/{head}') or '.', exist_ok=True)
        open(f'{out}/{head}', 'w').write('#pragma once\n#include "hull_stub.h"\n')
# (the copies' meshes, as they stand)
text = open(f'{src}/AirBattle.cpp', encoding='utf8').read()
first, last = "\t/** A far shape's airscrews, each an even haze at its hub, as a section", '\n}\n\n/** The row "flyBombLook" as the battle has it'
assert text.count(first) == 1 and text.count(last) == 1
open(f'{out}/cut_stills.inl', 'w', encoding='utf8').write(text[text.index(first):text.index(last)] + '\n')
PY
MORE="$SRC/Battle/AirLooks.cpp $SRC/Battle/AirGrit.cpp $SRC/Battle/AirScrew.cpp"
KINDS=(); for F in "$ROOT"/Content/Models/Hull/*.hull; do KINDS+=("$(basename "$F" .hull)"); done
FEW=(quick He111Fine Fw190)
make_it() { # <compiler> <out> <flags> -- <words>
  local cxx="$1" to="$2" flags=(); shift 2
  while [ "$1" != -- ]; do flags+=("$1"); shift; done; shift
  # (g++ takes a member's name in a lambda's own list for a shadow, and minds a file that is included; the game's compiler does neither)
  local warn="-Wall -Wextra -Wshadow -Werror"; [ "$cxx" = g++ ] && warn="-Wall -Wextra -Werror -Wno-subobject-linkage"
  $cxx -std=c++20 $warn "${flags[@]}" -I"$OUT/engine" -I"$STUB" -I"$SRC" -pthread "$HERE/quick_planes_test.cpp" $MORE -o "$OUT/$to" && "$OUT/$to" "$ROOT/Content" "$@"; }
NAMES=(); JOBS=()
start() { local name="$1"; shift; make_it "$@" > "$OUT/$name.txt" 2>&1 & JOBS+=($!); NAMES+=("$name"); }
if [ "${1:-}" = quick ]; then
  start "clang++" clang++ clang -O2 -- "${FEW[@]}"
elif [ "${1:-}" != threads ]; then
  start "clang++" clang++ clang -O2 -- "${KINDS[@]}"
  start "g++" g++ gcc -O2 -- "${FEW[@]}"
fi
if [ "${1:-}" != quick ]; then
  # (under the sanitizer g++ takes the copy of a list of one number for a write past its end)
  start "g++ with the thread sanitizer" g++ tsan -O1 -fsanitize=thread -Wno-array-bounds -Wno-stringop-overflow -- "${FEW[@]}"
fi
STATUS=0
for K in "${!JOBS[@]}"; do
  wait "${JOBS[$K]}" || STATUS=1
  echo "${NAMES[$K]}"; cat "$OUT/${NAMES[$K]}.txt"
done
exit $STATUS
