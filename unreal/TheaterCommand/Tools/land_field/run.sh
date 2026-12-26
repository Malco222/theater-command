#!/bin/bash
# The land battle's ground in the cloud: builds Battle/LandField (no engine) with the test beside it, lays the ground of
# each recorded land battle, times it, counts it and checks it. Usage: Tools/land_field/run.sh [recording.json ...]
# (default: every recording in Content/Data/LandBattles).
# LAND_FIELD_PICTURES=<folder> also paints each ground: a soldier's eye toward the village, 30 m up over the bocage,
# and the whole field from above (PNG, 1600 pixels wide; ImageMagick's convert writes them). LAND_FIELD_EYE="x y
# angle [height]" puts the soldier's eye at a place of one's own (metres from the field's south-west corner; the angle
# in degrees from east, counter-clockwise: 90 looks north; the height over the ground in metres, 1.7 by default. A place
# inside a building is moved to the nearest open ground. The test prints it back as degrees from north).
# LAND_FIELD_FALL="rain,0.8" (or "snow,0.5", or "word": the campaign's word and the recording's sky, as the game's
# -TheaterLandFalling) paints rain or snow falling over the eye's pictures, the day grey and the field wet for it
# (release 2's G10; Tools/land_weather draws the drops with the graphics chip's own arithmetic).
# LAND_FIELD_SURFACE=1 paints the ground as the game's own surface has it (land_surface_picture.h: M_LandSurface, or
# M_LandFields with the word "fieldrows"), not in its bare vertex colours; LAND_SURFACE_<number>=... tries another number.
# LAND_FIELD_LAMPS=1 lights it with the game's own lamps, film sky and grade (Battle/LandDay); LAND_FIELD_HOUR=19 at another hour.
# LAND_FIELD_LEAVES_NEAR=1 paints a beet field as the game's tc.Speed.LeavesNear lays it (Battle/LandLeavesNear.h: each
# leaf flat past the squares within 20 m of the eye) and prints how many rows are whole and flat.
# LAND_FIELD_BLADES_NEAR=1 paints rice country's patches of rice, and the corn's bundles, as the game's tc.Speed.BladesNear
# lays them (Battle/LandBladesNear.h: lean past the squares within 25 m of the eye) and prints how many of each are whole
# and lean in the picture.
# LAND_FIELD_GAPS=1 lists every run of hedgerow 8 m or longer that a man's eye sees over (what is near it, and why).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_FIELD_OUT:-${TMPDIR:-/tmp}/land_field}"
mkdir -p "$OUT"
CXX="${CXX:-g++}"
$CXX ${LAND_FIELD_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -I"$HERE" -I"$ROOT/Tools/land_weather" \
  "$HERE/land_field_test.cpp" "$HERE/land_field_picture.cpp" "$ROOT/Tools/land_weather/weather_fall_picture.cpp" "$SRC/Battle/LandWeather.cpp" "$SRC/Battle/LandDay.cpp" "$SRC/Battle/LandDome.cpp" "$SRC/Effects/WeatherFallCore.cpp" "$SRC/Battle/LandField.cpp" "$SRC/Battle/LandHouse.cpp" "$SRC/Battle/LandTree.cpp" "$SRC/Battle/LandGrass.cpp" "$SRC/Battle/LandTrench.cpp" "$SRC/Battle/LandRiver.cpp" "$SRC/Battle/LandSteppe.cpp" "$SRC/Battle/LandScape.cpp" "$SRC/Battle/LandDesert.cpp" "$SRC/Battle/LandMed.cpp" "$SRC/Battle/LandTropic.cpp" "$SRC/Battle/LandFarm.cpp" "$SRC/Battle/LandSnow.cpp" "$SRC/Battle/LandDry.cpp" "$SRC/Battle/LandAsia.cpp" "$SRC/Battle/LandAmerica.cpp" "$SRC/Battle/LandPlain.cpp" "$SRC/Battle/LandCity.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Battle/LandCrater.cpp" \
  -pthread -o "$OUT/land_field_test"
if [ "$#" -eq 0 ]; then set -- "$ROOT"/Content/Data/LandBattles/*.json; fi
STATUS=0
for F in "$@"; do
  case "$F" in *armies.json) continue ;; esac
  if [ -n "${LAND_FIELD_PICTURES:-}" ]; then
    mkdir -p "$LAND_FIELD_PICTURES"
    "$OUT/land_field_test" "$F" "$LAND_FIELD_PICTURES" || STATUS=1
  else
    "$OUT/land_field_test" "$F" || STATUS=1
  fi
done
exit $STATUS
