#!/bin/bash
# The meshes cut from the new B-17 (a dead engine's soot, her torn parts, the paint cut for a wreck: Battle/AirHull.cpp, item
# 123 of AIR-SCENE.md), checked in the cloud with the game's own file over a small stand-in for Unreal (hull_stub.h): filled on
# threads with the points that are the same laid once, against the same with a point of its own for every corner; and when she
# may be drawn torn (Battle/AirBattleHull.inl). With g++ and clang++, and once under the thread sanitizer.
#   bash Tools/air_hull_mesh/run.sh   (a minute or two; "quick": one compiler, no sanitizer)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT
# (the engine's headers, and the painters' threads, all in the one stand-in)
for head in CoreMinimal.h Async/Async.h Async/Future.h Async/ParallelFor.h Battle/AirBands.h Engine/StaticMesh.h HAL/IConsoleManager.h HAL/PlatformTime.h Materials/MaterialInterface.h MeshDescription.h Misc/FileHelper.h Misc/Paths.h PhysicsEngine/BodySetup.h RenderUtils.h StaticMeshAttributes.h StaticMeshResources.h UObject/UObjectGlobals.h; do
  mkdir -p "$OUT/engine/$(dirname $head)"; printf '#pragma once\n#include "hull_stub.h"\n' > "$OUT/engine/$head"; done
# (the tearing's lines, as they stand)
python3 -I - "$SRC/Battle" "$OUT/engine" <<'PY'
import sys
def cut(name, first, last):
    text = open(sys.argv[1] + "/" + name, encoding="utf8").read()
    assert text.count(first) == 1 and text.count(last) == 1, (name, first, last)
    return text[text.index(first):text.index(last)]
open(sys.argv[2] + "/cut_tears.h", "w").write(cut("AirBattle.h", "\tstruct FHullTear\n", "\tdouble HullCutMs = 0.0;\n") + "\tdouble HullCutMs = 0.0;\n")
open(sys.argv[2] + "/cut_tears.inl", "w").write(cut("AirBattleHull.inl", "bool AAirBattle::HullCutReady(", "UStaticMesh* AAirBattle::HullSootOf("))
PY
MORE="$SRC/Battle/AirLooks.cpp $SRC/Battle/AirGrit.cpp $SRC/Battle/AirScrew.cpp"
make_it() { # <compiler> <out> <flags>
  local cxx="$1" to="$2"; shift 2
  # (g++ takes a member's name in a lambda's own list for a shadow, and minds a file that is included; the game's compiler does neither)
  local warn="-Wall -Wextra -Wshadow -Werror"; [ "$cxx" = g++ ] && warn="-Wall -Wextra -Werror -Wno-subobject-linkage"
  $cxx -std=c++20 $warn "$@" -I"$OUT/engine" -I"$HERE" -I"$SRC" -pthread "$HERE/hull_mesh_test.cpp" $MORE -o "$OUT/$to" && "$OUT/$to" "$ROOT/Content"; }
# (side by side, each one's words kept until all are done)
NAMES=(); JOBS=()
start() { local name="$1"; shift; make_it "$@" > "$OUT/$name.txt" 2>&1 & JOBS+=($!); NAMES+=("$name"); }
command -v clang++ > /dev/null && start "clang++" clang++ clang -O2
if [ "${1:-}" != quick ] || [ ${#JOBS[@]} = 0 ]; then command -v g++ > /dev/null && start "g++" g++ gcc -O2; fi
if [ "${1:-}" != quick ] && command -v g++ > /dev/null; then start "g++ with the thread sanitizer" g++ tsan -O1 -fsanitize=thread; fi
[ ${#JOBS[@]} != 0 ] || { echo "FAIL: no compiler"; exit 1; }
STATUS=0
for K in "${!JOBS[@]}"; do
  wait "${JOBS[$K]}" || STATUS=1
  echo "${NAMES[$K]}"; cat "$OUT/${NAMES[$K]}.txt"
done
exit $STATUS
