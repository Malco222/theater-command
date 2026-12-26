#!/bin/bash
# A film of a recorded land battle, painted in the cloud with the game's own code (no engine, no graphics chip): the
# field, every man, vehicle and gun of the recording at the battle's time, their shadows, and the fight's own smoke, fire,
# dust and shot, along a camera path of one's own.
#
#   Tools/land_film/run.sh <recording.json | its name> <shots.txt> --out film.mp4 [options]      a film
#   Tools/land_film/run.sh prokhorovka-1943 shots.txt --still 0,48 --out /tmp/look               pictures look-0.jpg, ...
#   Tools/land_film/run.sh prokhorovka-1943 shots.txt --quick --out path.mp4                     the camera path, fast
#   Tools/land_film/run.sh prokhorovka-1943 shots.txt --still 0 --where                          who is where
#   Tools/land_film/run.sh prokhorovka-1943 - --what                                             the fight's time table
# (all options: run it with no arguments, or land_film.cpp's Usage)
#
# The shot file (film_base.h, Shots): "lens across" or "lens upright" says what the angles are of; "heights field" (z is
# the field's own) or "heights ground" (z is over the ground under the point); then a line a frame
#     T ex ey ez lx ly lz fov [roll]
# or keys that the frames between run smoothly through
#     key N T ex ey ez lx ly lz fov [roll [haze]]
# and "cut" between two shots. T is the battle's time: real speed is 1/48 of it a frame at 24 a second.
#
# LAND_FILM_FIELD=<header.json>: the field as laid before the battle (found by itself beside a live battle's whole.json; empty: off).
# CLOSE=0: smoke and bursts close to the lens without the row nearsmoke's fine wisps (the game has it on).
# HOOKS=my.cpp: one's own see-through cards and haze (film_cards.h). LAND_FIELD_HOUR=19 another hour of the day.
# LAND_FILM_ROOT: another project folder to read Content and Tools from (a checkout without the pictures).
# LAND_FILM_NO_WAYS=1: the field without the ways its men took, so that a town keeps every house, as in a live fight.
# WORDS="..." other looks on trial (LAND_FIELD_TRIAL). LAND_FILM_OUT: where it builds and unpacks (/tmp/land_film; 200 MB).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
export LAND_FILM_OUT="${LAND_FILM_OUT:-/tmp/land_film}"
OBJ="$LAND_FILM_OUT/obj"
mkdir -p "$OBJ" "$LAND_FILM_OUT/raw"

# ---- the build: an object a file, made again when a file it reads has changed
. "$ROOT/Tools/land_field/field_files.sh"
B="$SRC/Battle"
HOOKS="$(realpath "${HOOKS:-$HERE/film_hooks.cpp}")"
FILES="$HERE/land_film.cpp $HOOKS $LAND_FIELD_FILES $B/LandWeather.cpp $B/LandDay.cpp $B/LandDome.cpp $B/LandJson.cpp $B/LandCrater.cpp $B/LandMen.cpp $B/LandMenCrouch.cpp $B/LandMenTrench.cpp $B/LandFeed.cpp $B/LandKit.cpp $B/Fates.cpp $B/LandTeamGun.cpp $B/LandHands.cpp $B/LandSight.cpp $B/LandPlay.cpp $B/LandBurn.cpp $B/LandFront.cpp $B/LandPall.cpp $B/LandGrassFire.cpp $B/LandVeil.cpp $B/LandArmourSkin.cpp $B/LandGear.cpp $SRC/Effects/TheaterFxCore.cpp $SRC/Effects/WeatherFallCore.cpp $ROOT/Tools/land_weather/weather_fall_picture.cpp"
one() {
  f="$1"; o="$OBJ/$(echo "$f" | md5sum | cut -c1-8)-$(basename "$f" .cpp).o"
  if [ ! -f "$o" ] || ! sha1sum --status -c "$o.sum" 2>/dev/null; then
    echo "  compiling $(basename "$f")"
    g++ -std=c++20 -O3 -march=native -MMD -MF "$o.d" -I"$SRC" -I"$HERE" -I"$ROOT/Tools/land_field" -I"$ROOT/Tools/land_weather" -I"$ROOT/Tools/land_show" -I"$ROOT/Tools" -c "$f" -o "$o" || { rm -f "$o"; exit 1; }
    sed -e 's/^[^:]*://' -e 's/\\$//' "$o.d" | tr ' ' '\n' | grep -v '^$' | grep -v '^/usr' | xargs sha1sum > "$o.sum"
  fi
}
export -f one; export OBJ SRC HERE ROOT
printf '%s\n' $FILES | xargs -P"${JOBS:-4}" -I{} bash -c 'one {}'
OBJS=""; for f in $FILES; do OBJS="$OBJS $OBJ/$(echo "$f" | md5sum | cut -c1-8)-$(basename "$f" .cpp).o"; done
EXE="$LAND_FILM_OUT/land_film-$(echo "$HOOKS$HERE" | md5sum | cut -c1-6)"
NEW=0; for o in $OBJS; do [ "$o" -nt "$EXE" ] && NEW=1; done
if [ ! -f "$EXE" ] || [ $NEW = 1 ]; then g++ $OBJS -pthread -o "$EXE.new"; mv "$EXE.new" "$EXE"; fi
[ "$#" -eq 0 ] && { "$EXE" || true; exit 0; }

# ---- the looks: the game's own lamps, sky, haze, grade and ground, and the words of the updates of 24 and 26 December
export LAND_FILM_ROOT="${LAND_FILM_ROOT:-$ROOT}" LAND_FILM_UNPACK="$REPO/tools/battle-fx/preview/unpack.py"
export LAND_FIELD_LAMPS=1 LAND_FIELD_SURFACE=1 LAND_FIELD_GAME=1 LAND_FIELD_HOLES="" LAND_FIELD_CLOUD_SHADE="${LAND_FIELD_CLOUD_SHADE:-0.2}"
. "$HERE/words.sh"
export LAND_FIELD_TRIAL="${WORDS:-$LAND_FILM_WORDS}"
REC="$1"; shift
[ -f "$REC" ] || REC="$ROOT/Content/Data/LandBattles/$REC.json"
# (a live battle's folder, as Tools/land_live writes it: its field is laid from its header, as the game lays it)
if [ -z "${LAND_FILM_FIELD+set}" ] && [ "$(basename "$REC")" = whole.json ] && [ -f "$(dirname "$REC")/header.json" ]; then export LAND_FILM_FIELD="$(dirname "$REC")/header.json"; fi
exec "$EXE" "$REC" "$@"
