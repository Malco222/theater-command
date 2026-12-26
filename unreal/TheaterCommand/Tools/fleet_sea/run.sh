#!/bin/bash
# The real water's cloud test (row "realsea"; Battle/FleetSea and its parts). No Unreal and no graphics chip:
#   - scene_test: the sea battle's own LayRealSea and LightRealSea, cut out of Battle/SeaBattle.cpp as they stand
#     (scene_cut.py), played over each recorded battle and held to their rules, and what they lay drawn every 11 seconds;
#     and the flat sea's torn foam (row "seafoam", Battle/SeaFoam) and the oil on it (row "seaoil", Battle/SeaOil), laid by the
#     game's own LayFoam and LayOil at the same moments; one battle more with the ships carried by the waves (row "hullsea",
#     Battle/HULL-SEA.md, whose own test is Tools/hull_sea);
#   - wake_test: a ship's own waves have no steps in them, her bow wave is torn foam down its outer side too, and the kept pictures of the wakes astern hold through pauses,
#     haste and cuts;
#   - caps_test: the sea battle's breaking waves (Battle/SeaCaps.h) are torn and of many sizes, not ovals, and are laid as told;
#   - look: the picture maker built (the waves, the wakes and the shader's own text, compiled as C++, with the effects
#     kit's flames and smoke), and one moment of Samar drawn with it into OUT/samar.ppm, to be looked at;
#   - chip_check: the shaders' texts as the materials get them (the sea's two, the torn foam's, the oil's, the water's on the ships' plating and the torn whitecaps'),
#     through Microsoft's compiler, where DXC names it (a release of github.com/microsoft/DirectXShaderCompiler; not kept
#     here).
# Usage: Tools/fleet_sea/run.sh     (FLEET_SEA_OUT: where to build, /tmp/fleet_sea by itself)
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${FLEET_SEA_OUT:-${TMPDIR:-/tmp}/fleet_sea}"
CXX="${CXX:-g++}"
mkdir -p "$OUT/cut"
STATUS=0
step() {
  local NAME="$1"
  shift
  echo "== $NAME"
  if "$@"; then echo "== $NAME: passed"; else echo "== $NAME: FAILED"; STATUS=1; fi
}
# build NAME FLAGS... -- SOURCES...: OUT/NAME, its files compiled as many at a time as there are cores.
build() {
  local NAME="$1" FLAGS=()
  shift
  while [ "$1" != "--" ]; do FLAGS+=("$1"); shift; done
  shift
  rm -rf "$OUT/o-$NAME"
  mkdir -p "$OUT/o-$NAME"
  printf '%s\n' "$@" | O="$OUT/o-$NAME" xargs -P "$(nproc)" -I{} bash -c 'F="$1"; shift; "$@" -c "$F" -o "$O/$(basename "$F" .cpp).o"' _ {} "$CXX" "${FLAGS[@]}" || return 1
  "$CXX" "${FLAGS[@]}" "$OUT/o-$NAME"/*.o -lz -lpthread -o "$OUT/$NAME"
}
PARTS=("$SRC/Battle/SeaShow.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/SeaFeed.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Effects/TheaterFxCore.cpp")
for AIR_PART in AirShowTroops.cpp AirMarks.cpp; do
  if [ -f "$SRC/Battle/$AIR_PART" ]; then PARTS+=("$SRC/Battle/$AIR_PART"); fi
done
rm -f "$OUT/scene_test" "$OUT/look" "$OUT/wake_test" "$OUT/caps_test"
step "scene_cut" python3 -I -B "$HERE/scene_cut.py" "$SRC" "$OUT/cut"
step "scene_test (build)" build scene_test -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -I"$OUT/cut" -I"$ROOT/Tools/sea_waves" -- "$HERE/scene_test.cpp" "${PARTS[@]}" "$SRC/Battle/FleetWake.cpp" "$SRC/Battle/FleetSwell.cpp" "$SRC/Battle/FleetSeaCore.cpp" "$SRC/Battle/SeaFoam.cpp" "$SRC/Battle/SeaOil.cpp" "$SRC/Battle/HullSea.cpp" "$SRC/Battle/HullSeaRide.cpp" "$SRC/Battle/LandJson.cpp"
if [ -x "$OUT/scene_test" ]; then
  # (as many battles at a time as there are cores, each battle's words kept whole)
  BATTLES=("$ROOT"/Content/Data/SeaBattles/*.json "$ROOT"/Tools/sea_show/stand-ins/*.json "$ROOT"/Tools/sea_show/stand-ins/sub-air-mediterranean-1942.json:hull=1)
  rm -f "$OUT"/battle-*.txt
  printf '%s\n' "${BATTLES[@]}" | OUT="$OUT" xargs -P "$(nproc)" -I{} bash -c 'F="${1%%:*}"; WITH="${1#"$F"}"; WITH="${WITH#:}"; N=$(basename "$F" .json)$WITH; "$OUT/scene_test" "$F" $WITH > "$OUT/battle-$N.part" 2>&1; echo "exit $?" >> "$OUT/battle-$N.part"; mv "$OUT/battle-$N.part" "$OUT/battle-$N.txt"' _ {}
  fought() { cat "$1" && [ "$(tail -1 "$1")" = "exit 0" ]; }
  for F in "${BATTLES[@]}"; do N=$(basename "$F"); N="${N/.json/}"; step "scene_test ${N/:/ }" fought "$OUT/battle-${N/:/}.txt"; done
fi
step "wake_test (build)" build wake_test -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -- "$HERE/wake_test.cpp" "$SRC/Battle/FleetWake.cpp" "$SRC/Battle/FleetSwell.cpp" "$SRC/Battle/FleetSeaCore.cpp"
if [ -x "$OUT/wake_test" ]; then step "wake_test" "$OUT/wake_test"; fi
step "caps_test (build)" build caps_test -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -- "$HERE/caps_test.cpp" "$SRC/Battle/SeaCaps.cpp" "$SRC/Battle/SeaFace.cpp"
if [ -x "$OUT/caps_test" ]; then
  step "caps_test" "$OUT/caps_test" "$OUT/caps.pgm"
  step "caps_test (the game's source)" "$OUT/caps_test" --source "$SRC"
fi
step "look (build)" build look -std=c++20 -O3 -march=native -Wall -Wextra -I"$SRC" -I"$HERE" -- "$HERE/look.cpp" "$HERE/scar_ink.cpp" "$SRC/Battle/ShipDecks.cpp" "$SRC/Battle/ShipGunMounts.cpp" "$SRC/Battle/ShipOpenings.cpp" "$SRC/Battle/SeaFoam.cpp" "$SRC/Battle/SeaOil.cpp" "$SRC/Battle/SeaFace.cpp" "$SRC/Battle/SeaCaps.cpp" "$SRC/Battle/FleetSwell.cpp" "$SRC/Battle/FleetSeaCore.cpp" "$SRC/Battle/FleetWake.cpp" "$SRC/Battle/HullSea.cpp" "$SRC/Battle/HullWash.cpp" "$SRC/Battle/SeaClosing.cpp" "$SRC/Battle/SeaDayCore.cpp" \
  "$SRC/Battle/ShipFineCore.cpp" "$SRC/Battle/ShipPaintCore.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Battle/LandDome.cpp" "$SRC/Battle/SeaFilmSky.cpp" "$SRC/Effects/TheaterFxCore.cpp"
if [ -x "$OUT/look" ] && [ -x "$OUT/scene_test" ]; then
  "$OUT/scene_test" "$ROOT/Content/Data/SeaBattles/samar.json" at=300 ship=1088 away=260 round=130 up=13 out="$OUT/samar.txt" > /dev/null
  cd "$HERE" && step "look (Samar, 300 s)" "$OUT/look" scene="$OUT/samar.txt" out="$OUT/samar.ppm" wide=960 high=540
fi
if [ -n "${DXC:-}" ]; then step "chip_check" python3 -B "$HERE/chip_check.py" "$DXC"; else echo "== chip_check: not run (DXC names no compiler)"; fi
[ $STATUS -eq 0 ] && echo "ALL CHECKS PASSED" || echo "SOME CHECKS FAILED"
exit $STATUS
