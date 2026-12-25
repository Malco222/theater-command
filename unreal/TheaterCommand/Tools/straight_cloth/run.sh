#!/bin/bash
# tc.Speed.StraightCloth, checked in the cloud: the dressed men's meshes worked out over the cores and handed straight to the
# drawing buffers against the way before it, mesh by mesh to the bit (straight_cloth_test.cpp says how), with g++ and
# clang++ and once under the thread sanitizer. Battle/LandCloth.cpp and Battle/StraightMesh.cpp are the game's as they
# stand; only the engine is a stand-in (stub.h).   bash Tools/straight_cloth/run.sh   (a few minutes; "quick": one battle)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT
python3 -I - "$SRC" "$OUT" <<'PY'
import os, re, sys
src, out = sys.argv[1:]
cloth = open(f'{src}/Battle/LandCloth.cpp', encoding='utf8').read()
end = '\nbool FLandCloth::Place('
assert cloth.count(end) == 1
open(f'{out}/cut_cloth.inl', 'w', encoding='utf8').write(cloth[:cloth.index(end)])
# Every header of the engine's that the files ask for is the stand-in.
for name in ('Battle/LandCloth.cpp', 'Battle/LandCloth.h', 'Battle/StraightMesh.cpp', 'Battle/StraightMesh.h'):
    for head in re.findall(r'#include "([^"]+)"', open(f'{src}/{name}', encoding='utf8').read()):
        if head.startswith('Battle/'):
            continue
        os.makedirs(os.path.dirname(f'{out}/engine/{head}') or '.', exist_ok=True)
        open(f'{out}/engine/{head}', 'w').write('#pragma once\n#include "stub.h"\n')
PY
SOLDIERS="$ROOT/Content/Models/Soldiers"
BATTLES="$ROOT/Content/Data/LandBattles"
ALL=("$BATTLES/normandy-1944.json")
[ "${1:-}" = quick ] || ALL+=("$BATTLES/prokhorovka-1943.json" "$BATTLES/normandy-1944.json,USA=UK;GER=ITA" "$BATTLES/normandy-1944.json,USA=FRA;GER=JAP" "$BATTLES/normandy-1944.json,USA=POL;GER=CHN")
FLAGS="-std=c++20 -Wall -Wextra -Wshadow -Werror -I$OUT/engine -I$OUT -I$HERE -I$SRC -pthread"
for CXX in g++ clang++; do
  command -v $CXX >/dev/null || continue
  MORE="-Wno-subobject-linkage"; [ $CXX = clang++ ] && MORE="-Wunreachable-code-aggressive" # (the cut file is included, not compiled by itself)
  $CXX $FLAGS $MORE -O2 "$HERE/straight_cloth_test.cpp" "$SRC/Battle/LandMen.cpp" -o "$OUT/test_$CXX"
  echo "$CXX:"; "$OUT/test_$CXX" "$SOLDIERS" "$BATTLES/armies.json" "${ALL[@]}"
done
g++ $FLAGS -Wno-subobject-linkage -O1 -g -fsanitize=thread "$HERE/straight_cloth_test.cpp" "$SRC/Battle/LandMen.cpp" -o "$OUT/tsan"
echo "thread sanitizer:"; TSAN_OPTIONS=halt_on_error=1 "$OUT/tsan" "$SOLDIERS" "$BATTLES/armies.json" "${ALL[0]}"
