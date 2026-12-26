#!/bin/bash
# The air show's cloud test: builds the show (the game's own Battle/AirShow and AirFeed, no engine) and plays a
# recorded air battle through it. Usage: Tools/air_show/run.sh [recording.json ...]  (default: every recording)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${AIR_SHOW_OUT:-${TMPDIR:-/tmp}/air_show}"
mkdir -p "$OUT"
CXX="${CXX:-g++}"
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_show_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_show_test"
if [ "$#" -eq 0 ]; then set -- "$ROOT"/Content/Data/AirBattles/*.json; fi
STATUS=0
for F in "$@"; do
  "$OUT/air_show_test" "$F" "$OUT" || STATUS=1
done
# Smooth flying (Battle/AirShow's SetSmooth; Brian, 24 November: "why is the plane shaking in the test video?"): a
# minute of a campaign raid with a view at every step of the rules, as the game feeds a live raid, played at 60 frames
# a second. No aircraft's tremor may be what a chase camera shows (air_smooth_probe.cpp; AIR_SMOOTH_OLD=1 reports how
# release 1.5 flew it: 74 of its 143 aircraft trembled).
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_smooth_probe.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_smooth_probe"
"$OUT/air_smooth_probe" "$HERE/data/raid-steps.json" 60 200 260 || STATUS=1
# The bombers and the strategy camera as a Mac plays them (air_smooth_probe --shake; Brian, 25 November 13:27Z: "the
# bomber is shaking in the video too like the fighter"): each bomber keeping her place in her box without weaving or
# rocking, by model and at x1, x4 and x10, the chase camera riding her, and the strategy camera's picture steady and its
# look never jumping, at 60 frames a second and at a Mac's uneven ones; the raid's minute (fed live, and late), its
# busiest forty seconds (data/raid-busy.json; at 30 frames a second too, at x10, and on other dice, where its boxes
# weaved and its strategy camera trailed off the picture before they kept their places) and the set pieces (at x10 too,
# where the strategy camera's look must be within 100 m of what it is after as often as the old camera's). Flown as
# release 1.5 flew it (AIR_SMOOTH_OLD=1), the report must be the release 2 build's before the check, to the byte
# (data/shake-old-30899121.txt). That build (30899121) flew the He 111s in weaves, banked to 20 degrees, about once a
# bomber's air minute, and the single-engined bombers banked to 61 to 75 degrees in their places, and its strategy
# camera's look jumped 14 to 18 times a real minute at x1 and 52 to 64 at x4 (410 in the busiest forty seconds at x4 on
# a Mac's frames).
for P in "60 1" "60 4" "60 10" "mac 1" "mac 4" "mac 10"; do
  "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" $P live 200 260 || STATUS=1
done
"$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" mac 1 late 200 260 || STATUS=1
for P in "60 1" "30 1" "60 4" "mac 4" "60 10" "30 10" "mac 10"; do
  "$OUT/air_smooth_probe" --shake "$HERE/data/raid-busy.json" $P live 290 330 || STATUS=1
done
"$OUT/air_smooth_probe" --shake "$HERE/data/raid-busy.json" mac 4 live 290 330 3 || STATUS=1
for R in bremen-b17 oahu midway-fleet; do
  for P in "60 1" "mac 4" "60 10"; do
    "$OUT/air_smooth_probe" --shake "$ROOT/Content/Data/AirBattles/$R.json" $P replay || STATUS=1
  done
done
if ! { AIR_SMOOTH_OLD=1 "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" 60 1 live 200 260;
       AIR_SMOOTH_OLD=1 "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" mac 4 live 200 260; } |
     cmp -s - "$HERE/data/shake-old-30899121.txt"; then
  echo "FAIL: flown as release 1.5 (AIR_SMOOTH_OLD=1), air_smooth_probe --shake's report is not data/shake-old-30899121.txt's"
  STATUS=1
fi
# The Battle rules card's "The raid camera holds steady" (flySteadyEye; Brian, 26 November 2026 04:11Z: "the bombing
# video camera is super choppy"), off until the Mac and the art director pass it: off, the scene's eye is the strategy
# camera as it was (AimEye's hard rings, 30899121's) and nothing else changes. With its row off (AIR_SMOOTH_EYE=0) the
# report must be, to the byte, what 2464374bb's own Battle files give with the scene's eye on the old camera
# (data/shake-eye-off-2464374bb.txt: the raid's minute at 60 frames x1 and on a Mac's frames x4, and Bremen's B-17s at
# 60 frames x1, replayed). Both cameras are measured either way; the game's own gates are in AimEye.
if ! { AIR_SMOOTH_EYE=0 "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" 60 1 live 200 260;
       AIR_SMOOTH_EYE=0 "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" mac 4 live 200 260;
       AIR_SMOOTH_EYE=0 "$OUT/air_smooth_probe" --shake "$ROOT/Content/Data/AirBattles/bremen-b17.json" 60 1 replay; } |
     cmp -s - "$HERE/data/shake-eye-off-2464374bb.txt"; then
  echo "FAIL: with the raid camera's row off (AIR_SMOOTH_EYE=0), air_smooth_probe --shake's report is not data/shake-eye-off-2464374bb.txt's"
  STATUS=1
fi
# The Battle rules card's "Each bomber keeps her place in her box" (flyBoxKeep; AirShow::Show::SetBoxKeep; Brian, 25
# November 13:27Z: "the bomber is shaking in the video too like the fighter"), off until the Mac and the art director
# pass it: off, the bombers fly as 30899121 flew them. The same three runs as above, to the byte:
#  - both rows off (AIR_SMOOTH_EYE=0 AIR_SMOOTH_BOX=0): data/shake-rows-off-30899121.txt, the report of this probe built
#    against 30899121's own Battle files (exported with git show; with only the two additions the probe needs to build
#    and measure, Check.SlotGap and AirDesk::Overview, which change no flying), AIR_PROBE_NO_BOX_ROW, Smooth on;
#  - the camera's row alone on (AIR_SMOOTH_BOX=0): data/shake-eye-only-30899121.txt, the same 30899121 build with the
#    scene's eye on AirDesk::Overview; (the bombers' row alone on is the check above, 2464374bb's flying)
#  - both on: data/shake-rows-on-2464374bb.txt, 2464374bb's own Battle files and probe.
# Both off, the He 111s weave (0.94 swings over 1 degree a bomber's air minute at x1, banked over 5 degrees 9.8% of the
# time) as 30899121's did; the bombers' row on, 0.00 and 0.0%.
if ! { AIR_SMOOTH_EYE=0 AIR_SMOOTH_BOX=0 "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" 60 1 live 200 260 || true;
       AIR_SMOOTH_EYE=0 AIR_SMOOTH_BOX=0 "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" mac 4 live 200 260 || true;
       AIR_SMOOTH_EYE=0 AIR_SMOOTH_BOX=0 "$OUT/air_smooth_probe" --shake "$ROOT/Content/Data/AirBattles/bremen-b17.json" 60 1 replay || true; } |
     cmp -s - "$HERE/data/shake-rows-off-30899121.txt"; then
  echo "FAIL: with both rows off (AIR_SMOOTH_EYE=0 AIR_SMOOTH_BOX=0), air_smooth_probe --shake's report is not data/shake-rows-off-30899121.txt's"
  STATUS=1
fi
if ! { AIR_SMOOTH_BOX=0 "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" 60 1 live 200 260 || true;
       AIR_SMOOTH_BOX=0 "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" mac 4 live 200 260 || true;
       AIR_SMOOTH_BOX=0 "$OUT/air_smooth_probe" --shake "$ROOT/Content/Data/AirBattles/bremen-b17.json" 60 1 replay || true; } |
     cmp -s - "$HERE/data/shake-eye-only-30899121.txt"; then
  echo "FAIL: with the bombers' row off (AIR_SMOOTH_BOX=0), air_smooth_probe --shake's report is not data/shake-eye-only-30899121.txt's"
  STATUS=1
fi
if ! { "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" 60 1 live 200 260;
       "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" mac 4 live 200 260;
       "$OUT/air_smooth_probe" --shake "$ROOT/Content/Data/AirBattles/bremen-b17.json" 60 1 replay; } |
     cmp -s - "$HERE/data/shake-rows-on-2464374bb.txt"; then
  echo "FAIL: with both rows on, air_smooth_probe --shake's report is not data/shake-rows-on-2464374bb.txt's"
  STATUS=1
fi
# The strategy camera as the player sees it over Bremen's B-17s at 60 frames x1 (air_eye_probe: AimEye's strategy
# camera frame by frame), each of its frames (<prefix>-over.csv, 3.4 MB, held by its cksum) to the byte with each row
# off and on: both off, 30899121's (its own Battle files; its look jumped 20 px and more 92.6 times a real minute through the
# battle, 106.6 in the fight); the camera's row alone on, 30899121's flying under 2464374bb's camera (0.4); the bombers' row alone on,
# 2464374bb's flying under the old camera (78.6); both on, 2464374bb's (0.0).
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -DROWS -DBOXROW -DMARKS -I"$SRC" \
  "$HERE/air_eye_probe.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_eye_probe"
for EB in "0 0 3481327893 3448371 30899121" "1 0 731922131 3597993 30899121-under-2464374bb's-camera" "0 1 4087172811 3451605 2464374bb-under-the-old-camera" "1 1 4260831152 3605140 2464374bb"; do
  read -r E1 B1 K1 K2 WHO <<< "$EB"
  if ! CAMROW_EYE=$E1 CAMROW_BOX=$B1 "$OUT/air_eye_probe" rec "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$OUT/eye-e${E1}b${B1}" x1 > "$OUT/eye-e${E1}b${B1}.txt"; then
    echo "FAIL: air_eye_probe did not run with CAMROW_EYE=$E1 CAMROW_BOX=$B1"
    STATUS=1
  elif [ "$(cksum < "$OUT/eye-e${E1}b${B1}-over.csv" | awk '{print $1, $2}')" != "$K1 $K2" ]; then
    echo "FAIL: with CAMROW_EYE=$E1 CAMROW_BOX=$B1, air_eye_probe's strategy camera is not $WHO's (cksum $(cksum < "$OUT/eye-e${E1}b${B1}-over.csv"), wanted $K1 $K2)"
    STATUS=1
  else
    echo "pass: with CAMROW_EYE=$E1 CAMROW_BOX=$B1, the strategy camera's every frame over Bremen is $WHO's"
  fi
done
# The player's zoom with the raid camera's row on (AAirBattle::Zoom, AimEye, AirDesk::Overview::ZoomEase): a notch of his
# wheel or trackpad glides there instead of landing whole in one frame (15% then); air_zoom_test.cpp says how it is judged.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_zoom_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_zoom_test"
"$OUT/air_zoom_test" || STATUS=1
# The tight combat box (Battle/AirShow's SetTightBox, the rules card's "Bombers fly a tight combat box", flyTightBox;
# Brian, 27 November 2026 01:22:39Z, with a picture of the Bremen raid: "why are all the bombers skattered like this? was
# this normal?"; air_tight_box_test.cpp says how it is judged). Every bomber model's box, tight, loose, broken and
# routing, never two within 50 ft of each other's height closer than 1.2 spans level (--slots); Bremen's B-17s and
# Oahu's level bombers with it on and "Each bomber keeps her place in her box" on: never two that close in the box,
# nor any two of it flying (a straggler going out and one joining too), the nearest at her height at the manual's wing
# position, the box no wider than 2,500 ft, the fighters still flying their passes; with it off, its report to the
# byte bd9c59553's (data/tight-box-off-bd9c59553.txt: Bremen with the place row off and on, Oahu with it on); and the
# show's own checks with it on over every recording given (AIR_SHOW_TIGHT_BOX=1, their reports and tracks in
# $OUT/tight-box).
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_tight_box_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_tight_box_test"
"$OUT/air_tight_box_test" --slots || STATUS=1
"$OUT/air_tight_box_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" 1 1 || STATUS=1
"$OUT/air_tight_box_test" "$ROOT/Content/Data/AirBattles/oahu.json" 1 1 || STATUS=1
if ! { "$OUT/air_tight_box_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" 0 0 && "$OUT/air_tight_box_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" 1 0 \
       && "$OUT/air_tight_box_test" "$ROOT/Content/Data/AirBattles/oahu.json" 1 0; } > "$OUT/tight-box-off.txt"; then
  echo "FAIL: air_tight_box_test did not run with the tight box off"
  STATUS=1
elif ! cmp -s "$OUT/tight-box-off.txt" "$HERE/data/tight-box-off-bd9c59553.txt"; then
  echo "FAIL: with the tight box off, air_tight_box_test's report is not data/tight-box-off-bd9c59553.txt's"
  STATUS=1
else
  echo "pass: with the tight box off, Bremen's and Oahu's boxes are bd9c59553's, to the byte"
fi
mkdir -p "$OUT/tight-box"
for F in "$@"; do
  if AIR_SHOW_TIGHT_BOX=1 "$OUT/air_show_test" "$F" "$OUT/tight-box" > "$OUT/tight-box/$(basename "$F" .json).txt"; then
    echo "pass: with the tight box on, every check of the show over $(basename "$F")"
  else
    echo "FAIL: with the tight box on, the show over $(basename "$F") ($OUT/tight-box/$(basename "$F" .json).txt):"
    grep "FAIL" "$OUT/tight-box/$(basename "$F" .json).txt" || true
    STATUS=1
  fi
done
# The formation rows (the air formation thread, 11 December 2026; Brian, 11 December, after a raid on his Play build:
# the bombers "stacked on top of each other and front and back", the box tightening "back up" when bombers are shot
# down, a bomber with an engine out slowing and losing her spot, easier to pick off, and the escorts "flying above the
# bombers ... not way out in advance"): the Battle rules card's "The box closes up after a loss" (flyBoxClose), "A
# bomber with an engine out loses her place" (flyStragFall) and "Escorts fly over their bombers" (flyEscortOver), all
# three shipped on (Release2Ship). Bremen's B-17s and Oahu's level bombers in the tight box, each bomber keeping her
# place, both box rows on (AIR_BOX_CLOSE=1 AIR_STRAG_FALL=1): the tight box's gates above, the box's lead's place never
# given to one joining it, and the box as many as the battle has (air_tight_box_test.cpp; the 30 show seeds of each,
# its sixth argument, pass too). Each recording given and data/bremen-b17-1944.json (Bremen's set piece of
# tools/air-record dated February 1944, when { year: 1944, month: 1 }, seed 388269: its American escort a free sweep,
# doctrine.ts, which the battle places 7 km ahead of its box) with the escorts' row on: each escort made at its station
# over its box, and through the approach above it and no more than 3 km ahead (air_escort_test.cpp). Then the show's
# own checks over every recording given with all four rows on, as the game ships them ($OUT/formation).
AIR_BOX_CLOSE=1 AIR_STRAG_FALL=1 "$OUT/air_tight_box_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" 1 1 || STATUS=1
AIR_BOX_CLOSE=1 AIR_STRAG_FALL=1 "$OUT/air_tight_box_test" "$ROOT/Content/Data/AirBattles/oahu.json" 1 1 || STATUS=1
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_escort_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_escort_test"
for F in "$@" "$HERE/data/bremen-b17-1944.json"; do
  "$OUT/air_escort_test" "$F" 1 || STATUS=1
done
mkdir -p "$OUT/formation"
for F in "$@"; do
  if AIR_SHOW_TIGHT_BOX=1 AIR_SHOW_BOX_CLOSE=1 AIR_SHOW_STRAG_FALL=1 AIR_SHOW_ESCORT_OVER=1 "$OUT/air_show_test" "$F" "$OUT/formation" > "$OUT/formation/$(basename "$F" .json).txt"; then
    echo "pass: with the formation rows on, every check of the show over $(basename "$F")"
  else
    echo "FAIL: with the formation rows on, the show over $(basename "$F") ($OUT/formation/$(basename "$F" .json).txt):"
    grep "FAIL" "$OUT/formation/$(basename "$F" .json).txt" || true
    STATUS=1
  fi
done
# A raid on troops (Battle/AirMarks, Battle/AirShowTroops; Brian, 24 November 2026: "if a bomber group is bombing troops
# instead of a factory or town and they get intercepted than i want that playable"): every hit on a piece of the column
# shown once as its bomb or rounds arrive, every other bomb clear of every piece, the strafing pass within the flight's
# limits, a piece that is out never changed again. A recording with no marks has nothing to check. Its dump,
# <key>-marks.csv, is drawn by Tools/air_show/marks_picture.py.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_marks_test.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_marks_test"
for F in "$@"; do
  "$OUT/air_marks_test" "$F" "$OUT" || STATUS=1
done
# The airscrews (Battle/AirScrew): every sculpted aircraft's found where its maker put them, each blade in one.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_screw_test.cpp" "$SRC/Battle/AirScrew.cpp" -o "$OUT/air_screw_test"
"$OUT/air_screw_test" "$ROOT"/Content/Models/*.json || STATUS=1
# The light shapes (Battle/AirLight, AS1): every aircraft's far part taken down for its copies past 1.5 km, held within
# half a pixel there of the far part, its size and its paints' shares kept.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_light_test.cpp" "$SRC/Battle/AirLight.cpp" -o "$OUT/air_light_test"
"$OUT/air_light_test" "$ROOT"/Content/Models/*.json || STATUS=1
# The tallies (Battle/AirTally): which mark goes in which slot of an ace's victories or a bomber's record, against the
# modeller's own layout (tallies.fill).
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_tally_test.cpp" "$SRC/Battle/AirTally.cpp" -o "$OUT/air_tally_test"
"$OUT/air_tally_test" "$ROOT/Content/Data/Tally/name-letters.json" || STATUS=1
# The bombers' nose art (Battle/AirNoseArt, release 2): the pack (Tools/pack_nose_art.py), the panel on the B-17 against
# her near shape (on her skin on both sides, facing out, reading from left to right), and which aircraft wears which
# painting: the recordings given played through the show, and two raids the rules made with their seats
# (nose_art_raid.json, tools/air-record/nose-art-raid.ts): one played through its first named losses, one whose
# ticket's order is not by corps.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_nose_art_test.cpp" "$SRC/Battle/AirNoseArt.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_nose_art_test"
"$OUT/air_nose_art_test" "$ROOT/Content/Data/NoseArt" "$ROOT/Content/Models" "$HERE/nose_art_raid.json" "$@" || STATUS=1
# Each aircraft's own figures (Battle/AirPerf and Content/Data/Air/performance.json; Brian, 24 November: "i want the
# planes flying with realistic capabilities and tactics"): every figure's source and mark, every model the files, the
# scene, the recordings and the rules (doctrine.ts, ships.ts, when the rules sit two folders up) name found, each type's
# limits inside their bounds, and the orderings the record is sure of.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_perf_test.cpp" "$SRC/Battle/AirPerf.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_perf_test"
RULES_AIR="$ROOT/../../src/battle/air"
if [ -d "$RULES_AIR" ]; then
  "$OUT/air_perf_test" "$ROOT/Content/Data/Air/performance.json" "$ROOT/Content/Models" "$RULES_AIR" "$@" || STATUS=1
else
  "$OUT/air_perf_test" "$ROOT/Content/Data/Air/performance.json" "$ROOT/Content/Models" "$@" || STATUS=1
fi
# The groups' earned colours (Battle/AirUnitColours, release 2): the art director's palette as the game carries it, every
# aircraft model's spinner, nose band and tail found and coloured at every step, and a hand-made raid's board read
# (unit_colours_raid.json: place.corpsMarks and its groups' corps).
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_unit_colours_test.cpp" "$SRC/Battle/AirGrit.cpp" "$SRC/Battle/AirUnitColours.cpp" "$SRC/Battle/AirScrew.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_unit_colours_test"
"$OUT/air_unit_colours_test" "$ROOT/Content/Data/Air/unit-colours.json" "$ROOT/Content/Models" "$HERE/unit_colours_raid.json" || STATUS=1
# The clouds turned on the graphics chip (Battle/AirSky's Chip and Battle/AirSkyChip.inl, the text the chip runs):
# every point the chip draws against the painter's, on the ground's two skies and every recording given.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_sky_chip_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_sky_chip_test"
"$OUT/air_sky_chip_test" "$@" || STATUS=1
# The sea's face (Battle/SeaFace): each stage's shore picture, as AAirStage makes it from the stage's land and reef,
# and the whitecaps' picture; both written to $OUT for the stand-in frames.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/sea_face_test.cpp" "$SRC/Battle/SeaFace.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/sea_face_test"
"$OUT/sea_face_test" "$ROOT/Content/Data/Stages" "$OUT" || STATUS=1
# The finer B-17 (the Battle rules card's "Finer B-17", row b17Fine; Brian, 25 November 2026: "why don't we have the new
# b-17 models in the game?"): Content/Models/B17Fine.json is in the folder the airscrews', light shapes', nose art's,
# figures' and earned colours' tests above read, so each has checked her already. Here: the row off reads what the game
# read before it (B17.json and panels.json the base's bytes, the flight core's B-17 the same numbers), the row on reads
# her everywhere (her file, her engines, her panel, her lines' colours, each airscrew on its own engine), and the B-17
# raid flown through the show with her engines.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_b17_fine_test.cpp" "$SRC/Battle/AirNoseArt.cpp" "$SRC/Battle/AirGrit.cpp" "$SRC/Battle/AirUnitColours.cpp" "$SRC/Battle/AirScrew.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_b17_fine_test"
"$OUT/air_b17_fine_test" "$ROOT/Content/Models" "$ROOT/Content/Data/NoseArt" "$SRC" || STATUS=1
# The bomb run (Battle/AirShow's Bays and DropOnLead; the rules card's "Bomb bay doors shut once the bay is clear",
# flyBombRun, Show::SetBombRun; Brian, 27 November 2026 01:18:42Z to 01:18:58Z: "how about opening bomb bay doors and
# dropping bombs?", "the lead plane should always be the one to drop first", "then they close the bomb bay doors";
# air_bomb_run_test.cpp says how it is judged). Bremen's B-17s and Oahu's level bombers, the row on: the lead's stick
# first, or in his place the one at the head of the box when he is down (Show::BoxHead), none before him; the box's
# doors open together and full open before her first bomb; the bombs leaving level and nosing down; her doors shutting
# StickSteady after her last bomb. With the row off its report is e75e34e85's (Brian's Play build) to the byte
# (data/bomb-run-off-e75e34e85.txt), its known fault and all: with box keep on (flyBoxKeep) both leads fall before the
# drop and the first in the dead lead's slot by number drops first, while another is at the head of the box, so the
# row-off report holds two FAILs and its exit is not the gate; and the show's own checks with it on over every
# recording given (AIR_SHOW_BOMB_RUN=1, their reports and tracks in $OUT/bomb-run).
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_bomb_run_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_bomb_run_test"
"$OUT/air_bomb_run_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" 1 || STATUS=1
"$OUT/air_bomb_run_test" "$ROOT/Content/Data/AirBattles/oahu.json" 1 || STATUS=1
{ "$OUT/air_bomb_run_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" 0 || true; "$OUT/air_bomb_run_test" "$ROOT/Content/Data/AirBattles/oahu.json" 0 || true; } > "$OUT/bomb-run-off.txt"
if ! cmp -s "$OUT/bomb-run-off.txt" "$HERE/data/bomb-run-off-e75e34e85.txt"; then
  echo "FAIL: with the bomb run's row off, air_bomb_run_test's report is not data/bomb-run-off-e75e34e85.txt's"
  STATUS=1
else
  echo "pass: with the bomb run's row off, Bremen's and Oahu's runs are e75e34e85's, to the byte"
fi
# (its Unreal side, from the source: the row on the card, off by default, read by the air battle and set on the Show as
# a recording's battle and a live one open; on its own, outside the byte-held report above)
"$OUT/air_bomb_run_test" --source "$SRC" || STATUS=1
mkdir -p "$OUT/bomb-run"
for F in "$@"; do
  if AIR_SHOW_BOMB_RUN=1 "$OUT/air_show_test" "$F" "$OUT/bomb-run" > "$OUT/bomb-run/$(basename "$F" .json).txt"; then
    echo "pass: with the bomb run's row on, every check of the show over $(basename "$F")"
  else
    echo "FAIL: with the bomb run's row on, the show over $(basename "$F") ($OUT/bomb-run/$(basename "$F" .json).txt):"
    grep "FAIL" "$OUT/bomb-run/$(basename "$F" .json).txt" || true
    STATUS=1
  fi
done
mkdir -p "$OUT/b17fine"
AIR_SHOW_B17_FINE=1 "$OUT/air_show_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$OUT/b17fine" || STATUS=1
# Flak that hits and Varied shoot-downs (the Battle rules card's flyFlakHits and flyFallLooks, AirShow::Show::SetFlakHits
# and SetFallLooks; Brian, 11 December 2026: "i never saw flak shoot down a plane or do any damage", "I don't want every
# air battle to be the same"). Off, the core is as it was (every run above). On: Bremen's raid with every second bomber
# lost given to flak (flak_kills_recording.py; the recordings carry next to none over land), each loss to flak drawn hit
# by its shell (the burst beside her, its splinters on her airframe) and its dispatch saying so, every fall carrying the
# battle's look and its bombs aboard; with the rest of the show's checks, as above. Laid out as Content is, so the
# recording finds the models and stages.
FK="$OUT/flak-kills/Content"
mkdir -p "$FK/Data/AirBattles"
ln -sfn "$ROOT/Content/Models" "$FK/Models"
for D in "$ROOT"/Content/Data/*; do [ "$(basename "$D")" = AirBattles ] || ln -sfn "$D" "$FK/Data/$(basename "$D")"; done
python3 "$HERE/flak_kills_recording.py" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$FK/Data/AirBattles/bremen-flak.json" || STATUS=1
AIR_SHOW_FLAK_HITS=1 AIR_SHOW_FALL_LOOKS=1 "$OUT/air_show_test" "$FK/Data/AirBattles/bremen-flak.json" "$OUT/flak-kills" || STATUS=1
# Turning airscrews (the Battle rules card's "Turning airscrews", row flyPropSpin; Brian, 26 November 2026 04:00Z: "the
# b-17 propellers didnt look like they were spinning"): every aircraft's far mesh, past 300 m the whole of the Overview,
# loses its standing blades and its solid blur disc and keeps everything else; each screw's blades kept apart for an
# engine feathered; the near disc's smear and the far haze drawn at the battle's real scale; the row off draws what it
# drew before (its source). Content/Models and Old. Then the light shapes made from those far shapes, held to them.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_prop_spin_test.cpp" "$SRC/Battle/AirScrew.cpp" -o "$OUT/air_prop_spin_test"
"$OUT/air_prop_spin_test" "$SRC" "$ROOT"/Content/Models/*.json "$ROOT"/Content/Models/Old/*.json || STATUS=1
# Far airscrews a faint blur (the Battle rules card's row flyPropBlur; Brian, 27 November 2026 01:23:16Z: "yeah the far
# propellers don't move and dont look good"): past 300 m the modeller's blur disc, drawn solid with its yellow rim, and
# the still blades give way to a faint grey disc, 3 to 10 levels off the sky with no yellow; close to, the blades'
# painted marks go with the blades (none left standing in a disc) and the tips' paint is a faint arc that turns; the
# row off draws what it drew before (its source). Content/Models and Old.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_prop_blur_test.cpp" "$SRC/Battle/AirScrew.cpp" -o "$OUT/air_prop_blur_test"
"$OUT/air_prop_blur_test" "$SRC" "$ROOT"/Content/Models/*.json "$ROOT"/Content/Models/Old/*.json || STATUS=1
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -DAIR_LIGHT_SCREWS -I"$SRC" \
  "$HERE/air_light_test.cpp" "$SRC/Battle/AirLight.cpp" "$SRC/Battle/AirScrew.cpp" -o "$OUT/air_light_screws_test"
"$OUT/air_light_screws_test" "$ROOT"/Content/Models/*.json "$ROOT"/Content/Models/Old/*.json || STATUS=1
# The light shapes of aircraft that carry their marks (AIR-SCENE.md item 108): the Fw 190 with her crosses and her
# number laid as the miniatures lay them is the far shape Brian's Mac logged (3,392 triangles, 848 asked) and will not
# come down whole; without her pieces under a pixel (AirLight::SpeckM) she does, within half a pixel of her far shape;
# a shape that came down whole before is what it was, to the bit.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_light_marks_test.cpp" "$SRC/Battle/AirLight.cpp" "$SRC/Battle/AirScrew.cpp" -o "$OUT/air_light_marks_test"
"$OUT/air_light_marks_test" "$ROOT/Content/Models/Fw190.json" || STATUS=1
# Gunners hold fire with a friend in the line (AirShow::Show::SetGunLine, AIR-SCENE.md item 82; Brian, 27 November 2026
# 01:17:18Z: "make sure the bomber gunners dont shoot at the other bombers when trying to hit a fighter"; a fault mended,
# on for everyone with no row, the design director 28 November 02:14Z): each recording given flown with the hold off (a
# test's SetGunLine(false), the gunners as they fired before it) and on, two plays each with the same dice, watched as the
# eye sees it. With it on: no gunner's stream frame with a friend within 3 m of her reach of its line, no gunner's round
# drawn through or within 3 m of a friend, no strike drawn on one, no gunners' kill the battle counted lost to the hold,
# as many seen struck first as with it off (less one in ten for the dice), as many falls (air_gun_line_test.cpp;
# AIR_GUN_LINE_PLAYS=N for more plays). Then the Bremen raid through the whole show with the hold off
# (AIR_SHOW_GUN_LINE=0; the show above flies it on): every check above holds either way.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_gun_line_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_gun_line_test"
AIR_GUN_LINE_SOURCE="$SRC" "$OUT/air_gun_line_test" "$@" || STATUS=1
# The Content recordings' battles count no gunners' kill, so there the kill checks above pass as 0 of 0. Their fixture: the
# typical Bremen join, whose battle counts three a play (data/bremen-b17-typical.json, md5 514174b8e75c705e8e1975e7ff91627a,
# the joins' bremen-b17-typical.json as it is), flown the same way with AIR_GUN_LINE_WANT_KILLS=1: it fails unless the
# battle counts gunners' kills there and, with the row on, a window was passed over for a friend in its line, a counted
# burst waited for one and one was handed back (GiveGunners, FireGuns). Each hand-back is timed by the core's marks: none
# sooner than GunLineWait after the later of the hold's first frame and the gunner's true aim, none without a friend
# holding him the frame before. Three plays, not two: only in the third (at 30 frames a second) is a burst handed back
# whose hold began before its gunner's true aim, so with two the true-aim half of that timing would go untried. Not the
# escorted join: there the seen-struck floor fails, 7 against 9 (AIR-SCENE.md item 82), for a person to decide.
# Flown twice (the air formation thread, 11 December 2026): as the test was first built, the boxes flown as before each
# bomber kept her place (AIR_GUN_LINE_BOXKEEP=0: 65 windows passed over, 5 bursts waited, 3 handed back, e28af7996's
# figures to the last); and as the game ships, each keeping her place in the tight combat box (AIR_GUN_LINE_TIGHT=1).
# Box keeping alone, as the game flew before the tight box, hands none back in these three plays: its box stays where it
# is and the friends cross the gunners' lines less (148 windows, 2 bursts, 0 handed back), so the hand-back's timing
# goes untried there; nothing is wrong in it.
AIR_GUN_LINE_BOXKEEP=0 AIR_GUN_LINE_PLAYS=3 AIR_GUN_LINE_WANT_KILLS=1 "$OUT/air_gun_line_test" "$HERE/data/bremen-b17-typical.json" || STATUS=1
AIR_GUN_LINE_TIGHT=1 AIR_GUN_LINE_PLAYS=3 AIR_GUN_LINE_WANT_KILLS=1 "$OUT/air_gun_line_test" "$HERE/data/bremen-b17-typical.json" || STATUS=1
mkdir -p "$OUT/gunline"
AIR_SHOW_GUN_LINE=0 "$OUT/air_show_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$OUT/gunline" || STATUS=1
# The raids' slower pace (the Battle rules card's "Raids fly at the slower, real pace", row airRealPace, AIR-SCENE.md item
# 84; Brian, 27 November 2026 01:19:53Z: "lets try making the 1/2 speed the normal speed of their flight"): the clock at
# every button and phase with the row off and on, the Unreal side's lines, and each recording given and the He 111 minute
# (data/raid-steps.json) flown at x1 off, x1/2 off and x1 on: the bombers' speed in the scene, the clouds and how fast they
# go past the box, x1 on the same as today's x1/2 frame for frame, and the counted results the same at every pace.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_real_pace_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_real_pace_test"
"$OUT/air_real_pace_test" "$SRC" "$@" "$HERE/data/raid-steps.json" || STATUS=1
# Long flights cut, not fast-forwarded (the Battle rules card's "Long flights are cut, not fast-forwarded", row flyTimeCut,
# AIR-SCENE.md item 116; Brian, 22 December 2026 17:08Z: "the bombers are still flying to fast past the clouds. i thought
# we fixed this"): the slower pace above left the clock's own x10 in view. The cut's law on a made clock, each recording
# given flown through the game's clock at x1 with the cut off and on (nothing in view past the player's pace, the same
# battle flown, how long each black stands), and the Unreal side's lines.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_time_cut_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_time_cut_test"
"$OUT/air_time_cut_test" "$SRC" "$@" || STATUS=1
# Straight into the fight (the Battle rules card's "Straight into the fight", row flyStraightIn; Brian, 25 December 2026
# 03:47Z: "i dont like the minute later count down before the battle", "it is just a waste of time"): that cut as a blink
# with no words, flown as fast as the machine can. Its law, each recording given from the opening film to its end with the
# row off and on, what a hidden step leaves for the frame to play, and the Unreal side's lines.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_straight_in_test.cpp" "$SRC/Battle/AirMoments.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_straight_in_test"
"$OUT/air_straight_in_test" "$SRC" "$@" || STATUS=1
# The bomb run watched, a break in the clouds over the target and the countdown to the target (the Battle rules card's
# "The camera watches the bomb run", "A break in the clouds over the target" and "Countdown to the target", rows
# flyBombEye, flyBombBreak and flyRaidClock, AIR-SCENE.md item 88; Brian, 11 December 2026: "When the bombers were over
# their target, I never saw them open the bomb bay doors or drop their bombs", and "it should have a countdown how long
# until they're over their target and dropping their bombs"): each recording given played at x1 with the slower pace,
# the bomb run's row on, as the scene plays it; the eye on the lead's doors and stick, then the fall and its bursts, seen
# through the deck where the break is laid; the countdown against when the rules truly reach the ring, drop and leave;
# and the rows' Unreal side from its source. Off, none of it runs (the show's and the sky's tests above hold that).
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_bomb_eye_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_bomb_eye_test"
for F in "$@"; do
  AIR_SHOW_OUT="$OUT" "$OUT/air_bomb_eye_test" "$F" 30 1 || STATUS=1
done
"$OUT/air_bomb_eye_test" --source "$SRC" || STATUS=1
# The bombs ridden down (AIR-SCENE.md item 163, AirDesk::BombEye::SetRide): each bomber raid played at x1 and at x4 as the
# scene plays it, the eye close beside the lead's own stick from the bays to the ground, then drawn off low over the town
# and kept there while it burns: how near a bomb it goes and how large the nearest is in the picture, never through one,
# never turning or moving faster than an eye can follow, the fall quickened and the clock let go of after it, the lens
# opened under a deck and only there, and without the row the eye as it was; then the Unreal side from its source.
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null || continue
  if ! "$C" ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_bomb_ride_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Battle/AirCityFire.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_bomb_ride_test" -pthread; then echo "FAIL: air_bomb_ride_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_bomb_ride_test" "$ROOT/Content/Data/AirGround/towns.json" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$HERE"/data/{bremen-b17-1944,bremen-b17-typical,lancaster-day,lancaster-1944,he111-1940,leo-1940}.json > "$OUT/air_bomb_ride_test.txt" \
    && "$OUT/air_bomb_ride_test" "$ROOT/Content/Data/AirGround/towns.json" --high "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$HERE/data/lancaster-day.json" >> "$OUT/air_bomb_ride_test.txt" \
    && "$OUT/air_bomb_ride_test" "$ROOT/Content/Data/AirGround/towns.json" --mixed "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$HERE/data/lancaster-day.json" >> "$OUT/air_bomb_ride_test.txt" \
    && "$OUT/air_bomb_ride_test" --source "$SRC" >> "$OUT/air_bomb_ride_test.txt"; then
    echo "the bombs ridden down ($C): passed"
  else
    echo "FAIL: the bombs ridden down ($C; $OUT/air_bomb_ride_test.txt):"
    grep "FAIL" "$OUT/air_bomb_ride_test.txt" || true
    STATUS=1
  fi
done
# The guns round a target on land, their filmed bursts and the bomb run with the lead's box behind her (AIR-SCENE.md items
# 169 and 170: AirFlakField.h, AirShow::Show::SetFlakField, AirDesk::BombEye::SetCrowd, battle-fx-air-flakfilm.json): the
# batteries alone; each raid with and without them, everything else in it the same; no burst in an aircraft, at the eye or
# in the ground, and none over a fleet; the pieces they take; and the Unreal side from its source.
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null || continue
  if ! "$C" ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_flak_field_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_flak_field_test"; then echo "FAIL: air_flak_field_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_flak_field_test" "$ROOT/Content/Effects" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$HERE"/data/{bremen-b17-typical,lancaster-day,he111-1940,leo-1940,fleet-us-1944}.json > "$OUT/air_flak_field_test.txt" \
    && "$OUT/air_flak_field_test" --source "$SRC" >> "$OUT/air_flak_field_test.txt"; then
    echo "the guns round a target on land ($C): passed"
  else
    echo "FAIL: the guns round a target on land ($C; $OUT/air_flak_field_test.txt):"
    grep "FAIL" "$OUT/air_flak_field_test.txt" || true
    STATUS=1
  fi
done
# The fighter pilots' rows (Brian, 11 December 2026: "the fighters fly around aimlessly ... They seem to just go around
# in circles", "When a fighter is out of ammo, or fuel they should leave the battle and go home", "there should be a
# notification that they're retreating back to refuel"): flyHitRun (AirShow::Show::SetHitRun), flyGoHome (SetGoHome)
# and flyHomeWords (AirDesk::Desk::SetHomeWords). Off in the flight core, so every check above flies them off, as
# before, to the byte. On: the pass probe (air_pass_probe.cpp) on Bremen and the raid's minute, gated: the fighters
# about a box on a pass at least 8% of the time, full circles in the gaps under 0.10 a fighter-minute, no fighter going
# home circling within 6 km of a box, none flown through another aircraft; and Bremen through air_show_test with all
# three on (AIR_SHOW_PILOTS=1), every check as with them off and the dispatch's words checked.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -DAIR_PASS_ROWS -I"$SRC" \
  "$HERE/air_pass_probe.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_pass_probe"
for R in "$ROOT/Content/Data/AirBattles/bremen-b17.json:bremen" "$HERE/data/raid-steps.json:steps"; do
  AIR_PASS_ROW=1 AIR_PASS_HOME=1 AIR_PASS_GATE=1 AIR_PASS_SHARE=0.08 AIR_PASS_CIRCLES=0.10 AIR_PASS_SILENT=1 \
    "$OUT/air_pass_probe" "${R%%:*}" 30 "$OUT/pilots-pass-${R##*:}.csv" || STATUS=1
done
mkdir -p "$OUT/pilots"
AIR_SHOW_PILOTS=1 "$OUT/air_show_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$OUT/pilots" || STATUS=1
# The aircraft's looks of 11 December 2026 (Brian's raid on his Play build: "propellers wouldn't spin", "didn't have nose
# art", "None of the planes also showed bullet holes", "the round logo on the british plane was bigger than the wing",
# "swedens wing logos are wrong"), each behind its row of the Battle rules card (flyPropSoft, flyNoseArtSkin, flyHitSkin,
# flyMarkFit; Sweden's crowns a plain fix): the arithmetic of Battle/AirLooks built as the game builds it, every model's
# marks laid on its skin, and the game's side read from its source. AIR_LOOKS_PICTURES=1 for the before and after sheets
# in $OUT/looks (Tools/air_show/air_looks_pictures.py, a painting from Content/Data/NoseArt/art-001.png; needs PIL).
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_looks_test.cpp" "$SRC/Battle/AirLooks.cpp" "$SRC/Battle/AirNoseArt.cpp" "$SRC/Battle/AirGrit.cpp" "$SRC/Battle/AirUnitColours.cpp" "$SRC/Battle/AirScrew.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_looks_test"
if [ "${AIR_LOOKS_PICTURES:-}" = "1" ]; then
  mkdir -p "$OUT/looks"
  python3 -c "import sys; from PIL import Image; im = Image.open(sys.argv[1]).convert('RGBA'); open(sys.argv[2], 'wb').write(im.tobytes()); print(im.width, im.height)" \
    "$ROOT/Content/Data/NoseArt/art-001.png" "$OUT/looks/art-001.rgba" > "$OUT/looks/art-001.size" || STATUS=1
  "$OUT/air_looks_test" "$SRC" "$ROOT/Content" "$OUT/looks" "$OUT/looks/art-001.rgba" $(cat "$OUT/looks/art-001.size") || STATUS=1
  python3 "$HERE/air_looks_pictures.py" "$OUT/looks" "$ROOT/Content/Data/Campaign/unit-table.json" || STATUS=1
else
  "$OUT/air_looks_test" "$SRC" "$ROOT/Content" || STATUS=1
fi
# ---- Close airscrews as film shows them (15 December 2026, release 2 pass 2 item 3: Brian's "close airscrews look
# frozen", bremen-b17-10-dead-engine; the Battle rules card's flyPropFilm, Battle/AirLooks.h). air_prop_film_test: every
# model's blades' cover, the film disc's veil, sweeps and tips, what is drawn each frame at 27, 30, 40 and 48 fps over
# the overcast, the blue sky and the sea, the feathered blades with their tips, and the game's side read from its source
# (off: every line of before, each once). AIR_PROP_FILM_PICTURES=1 for the frame sheets, the strobe chart and the finer
# B-17 before and after in $OUT/propfilm (Tools/air_show/air_prop_film_pictures.py; needs PIL). ----
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_prop_film_test.cpp" "$SRC/Battle/AirLooks.cpp" "$SRC/Battle/AirScrew.cpp" -o "$OUT/air_prop_film_test"
if [ "${AIR_PROP_FILM_PICTURES:-}" = "1" ]; then
  mkdir -p "$OUT/propfilm"
  "$OUT/air_prop_film_test" "$SRC" "$ROOT/Content" "$OUT/propfilm" || STATUS=1
  python3 "$HERE/air_prop_film_pictures.py" "$OUT/propfilm" || STATUS=1
else
  "$OUT/air_prop_film_test" "$SRC" "$ROOT/Content" || STATUS=1
fi
# ---- Running airscrews over bright cloud (15 December 2026, pass 3, branch air3/propcloud: AIR-SCENE item 99; the
# Battle rules card's flyPropOverCloud, Battle/AirLooks.h). air_prop_cloud_test paints the disc through the game's own
# chain (scene light, contrast, filmic curve, bloom) over the deck, the tops, the blue sky, the sea and the fields, checks
# it agrees with what the Mac showed for the film disc, and that the new veil reads over the deck without blacking the
# sky or the sea (off: the film and blur discs' bytes pinned). AIR_PROP_CLOUD_LAW=gain,most,floor,tipgain checks another
# law; AIR_PROP_CLOUD_PICTURES=1 for the sheet in $OUT/propcloud (Tools/air_show/air_prop_cloud_pictures.py; needs PIL). ----
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_prop_cloud_test.cpp" "$SRC/Battle/AirLooks.cpp" "$SRC/Battle/AirScrew.cpp" -o "$OUT/air_prop_cloud_test"
if [ "${AIR_PROP_CLOUD_PICTURES:-}" = "1" ]; then
  mkdir -p "$OUT/propcloud"
  "$OUT/air_prop_cloud_test" "$SRC" "$OUT/propcloud" || STATUS=1
  python3 "$HERE/air_prop_cloud_pictures.py" "$OUT/propcloud" || STATUS=1
else
  "$OUT/air_prop_cloud_test" "$SRC" || STATUS=1
fi
# ---- The camera's rows (11 December 2026, the camera helper, branch air/camera: Brian's items 13, 14, 15 and 25; the
# Battle rules card's flyPaceEase, flyNoStall, flyFollowKeep, flyClimbShot and flyLockOn, Battle/AirBattleCamera.cpp).
# air_camera_test flies their plain C++ (AirDesk's PaceEase, KeepRide, NearestSquadron, GoneWords, Flyover::BeginClimb,
# PlaneAt, ModelName, LockLabel, LockFov; the flight core's SetNoStall) on the raid's minute and every recording, each
# against the old way it replaces; then the smooth probe's checks with the two smoothing rows on (AIR_PACE_EASE=1 on
# the game's own clock, x10 to the player's pace at the meeting; AIR_NO_STALL=1). Off, the reports above are unchanged
# to the byte (their goldens). ----
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_camera_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_camera_test"
"$OUT/air_camera_test" --source "$SRC" "$HERE/data/raid-steps.json" "$ROOT"/Content/Data/AirBattles/*.json || STATUS=1
for P in "60 game" "mac game"; do
  AIR_PACE_EASE=1 AIR_NO_STALL=1 "$OUT/air_smooth_probe" --shake "$HERE/data/raid-steps.json" $P live 200 260 || STATUS=1
done
for R in bremen-b17 oahu midway-fleet; do
  AIR_NO_STALL=1 "$OUT/air_smooth_probe" --shake "$ROOT/Content/Data/AirBattles/$R.json" 60 1 replay || STATUS=1
done
# The sky's picture (the clouds as the scene lays and turns them, drawn by a small software painter): AIR_SKY_PICTURES=1.
if [ "${AIR_SKY_PICTURES:-}" = "1" ]; then
  $CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_sky_picture.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_sky_picture"
  for F in "$@"; do "$OUT/air_sky_picture" "$F" "$OUT" || STATUS=1; done
fi
# The ground's pictures under a raid with no stage (Battle/AirLand), looked at from the bomber: AIR_LAND_PICTURES=1.
# (Bremen's sun from its latitude at half past twelve, sun time; the north given here stands only for a recording from
# before place.ground.north, and Bremen's now carries its own. The ground is read as the scene reads it, through the
# anisotropic filter; AIR_LAND_ANISO=1 for plain trilinear, AIR_LAND_W and AIR_LAND_H for the picture's size, and
# AIR_LAND_CAM="eye east north up  look east north up  lens" in metres from the aim for one shot of one's own;
# AIR_LAND_AT="<lat>,<lon>" paints the board in the climate of that place, Battle/AirLandClimate: AIR_LAND_AT=-12.46,130.84
# is Bremen's board in Darwin's country, its season the south's.)
if [ "${AIR_LAND_PICTURES:-}" = "1" ]; then
  $CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_land_picture.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -pthread -o "$OUT/air_land_picture"
  for F in "$@"; do
    case "$F" in
      *bremen*) "$OUT/air_land_picture" "$F" "$ROOT/Content/Data/AirGround/towns.json" "$OUT" -0.730 -0.684 53.08 12.5 || STATUS=1 ;;
      *) "$OUT/air_land_picture" "$F" "$ROOT/Content/Data/AirGround/towns.json" "$OUT" || STATUS=1 ;;
    esac
  done
fi
# ---- (The air rules helper, release 2: Brian's list of 11 December 2026, item 22, row flyAces.) An ace's painted aircraft
# (a group's first) flies while the rules say he lives and goes down with the loss the rules say was his (air:lost
# extra.aceDown; AirShow PickToFall); the models each group loses are the same with an ace or without. No recording
# carries an ace, so the probe gives one to every fighter group of each recording it plays.
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_ace_fall_probe.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_ace_fall_probe"
"$OUT/air_ace_fall_probe" "$ROOT"/Content/Data/AirBattles/*.json || STATUS=1
# ---- (pass 2 of air-fix-1211, boxprops, branch air2/boxprops: Brian's Mac pictures of 11 December 2026, item 2,
# bombrun-08-t24s, on Bremen's bomb run "two B-17s drawn inside each other"; the Battle rules card's "Bombers never drawn
# through one another", row flyBoxApart, AirShow::Show::SetBoxApart, AIR-SCENE.md item 94.) air_box_apart_test flies each
# recording as the game does, every row as shipped and the bomb run's eye moving the show's eye, and every frame measures
# each two bombers' airframes skin to skin (their far meshes, at their attitudes): with the row on, none closer than 25
# feet (half the B-17 Pilot Training Manual's 50), flying or falling, on the recording's dice and others, at a Mac's
# uneven frames, at 30 and 60 frames a second and at x4. With it off (AIR_APART_ROW=0, as Brian's Play build flew) each
# recording must FAIL, or the gate no longer sees what it mends: Bremen a falling B-17 through the one ahead of her, Oahu
# Kates through each other in their line and turning for home, Midway Dauntlesses joining through each other and a
# glider through one flying. Then the row's Unreal side from its source; the tight box's gates with it on (the box as
# tight as it was: air_tight_box_test, AIR_BOX_APART=1); and the show's own checks over each recording given with it on
# and every row as shipped (AIR_SHOW_BOX_APART=1; reports and tracks in $OUT/box-apart). ----
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_box_apart_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_box_apart_test"
mkdir -p "$OUT/box-apart"
for R in bremen-b17 oahu midway-fleet; do
  for P in "mac 0" "mac 1" "mac 2" "mac 3" "mac 4" "30 5" "60 6" "mac 7 4"; do
    BA="$OUT/box-apart/$R-${P// /-}.txt"
    if "$OUT/air_box_apart_test" "$ROOT/Content/Data/AirBattles/$R.json" $P > "$BA"; then
      echo "pass: with flyBoxApart on, no two of $R's bombers' airframes within 25 ft of each other ($P)"
    else
      echo "FAIL: with flyBoxApart on, two of $R's bombers' airframes within 25 ft of each other ($P; $BA):"
      grep "FAIL" "$BA" || true
      STATUS=1
    fi
  done
  # (and Bremen's as a raid whose high squadrons fly over the rest, the row flyHighRaid, AIR-SCENE.md item 182)
  if [ "$R" = bremen-b17 ]; then
    for P in "mac 0" "mac 1" "30 5"; do
      BA="$OUT/box-apart/$R-mixed-${P// /-}.txt"
      if AIR_APART_LEVEL=mixed "$OUT/air_box_apart_test" "$ROOT/Content/Data/AirBattles/$R.json" $P > "$BA"; then
        echo "pass: the same with its high squadrons over the rest ($P)"
      else
        echo "FAIL: with its high squadrons over the rest, two of $R's bombers within 25 ft of each other ($P; $BA)"
        STATUS=1
      fi
    done
  fi
  BA="$OUT/box-apart/$R-row-off.txt"
  if AIR_APART_ROW=0 "$OUT/air_box_apart_test" "$ROOT/Content/Data/AirBattles/$R.json" mac > "$BA"; then
    echo "FAIL: with flyBoxApart off (AIR_APART_ROW=0), no two of $R's bombers met: the gate no longer sees the Play build's fault ($BA)"
    STATUS=1
  else
    echo "pass: with flyBoxApart off, $R's bombers are drawn inside each other as the Play build drew them ($(grep -c '^FAIL' "$BA") of the gate's two checks fail)"
  fi
done
"$OUT/air_box_apart_test" --source "$SRC" || STATUS=1
AIR_BOX_CLOSE=1 AIR_STRAG_FALL=1 AIR_BOX_APART=1 "$OUT/air_tight_box_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" 1 1 > "$OUT/box-apart/tight-bremen-b17.txt" || { echo "FAIL: with flyBoxApart on, Bremen's tight box ($OUT/box-apart/tight-bremen-b17.txt)"; STATUS=1; }
AIR_BOX_CLOSE=1 AIR_STRAG_FALL=1 AIR_BOX_APART=1 "$OUT/air_tight_box_test" "$ROOT/Content/Data/AirBattles/oahu.json" 1 1 > "$OUT/box-apart/tight-oahu.txt" || { echo "FAIL: with flyBoxApart on, Oahu's tight box ($OUT/box-apart/tight-oahu.txt)"; STATUS=1; }
echo "with flyBoxApart on, the tight box's gates: $(grep -c '^ *pass' "$OUT/box-apart/tight-bremen-b17.txt") passed over Bremen, $(grep -c '^ *pass' "$OUT/box-apart/tight-oahu.txt") over Oahu"
for F in "$@"; do
  if AIR_SHOW_BOX_APART=1 AIR_SHOW_TIGHT_BOX=1 AIR_SHOW_BOX_CLOSE=1 AIR_SHOW_STRAG_FALL=1 AIR_SHOW_ESCORT_OVER=1 AIR_SHOW_BOMB_RUN=1 AIR_SHOW_FLAK_HITS=1 AIR_SHOW_FALL_LOOKS=1 AIR_SHOW_PILOTS=1 AIR_SHOW_B17_FINE=1 \
       "$OUT/air_show_test" "$F" "$OUT/box-apart" > "$OUT/box-apart/$(basename "$F" .json).txt"; then
    echo "pass: with flyBoxApart and every row as shipped on, every check of the show over $(basename "$F")"
  else
    echo "FAIL: with flyBoxApart and every row as shipped on, the show over $(basename "$F") ($OUT/box-apart/$(basename "$F" .json).txt):"
    grep "FAIL" "$OUT/box-apart/$(basename "$F" .json).txt" || true
    STATUS=1
  fi
done
# ---- The aircraft's paint shaded and worn (release 2, 15 December 2026; Brian: "use blender of whatever you need to help
# improving the graphics to make it look even more realistic"; the Battle rules card's flyPlaneShade and flyPlaneWorn,
# Battle/AirLooks.h). air_plane_shade_test: every aircraft file's baked shade (Tools/plane_shade.py, Blender's ray caster)
# whole and where it belongs, as the earned colours read it, and the game's side from its source. ----
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_plane_shade_test.cpp" "$SRC/Battle/AirGrit.cpp" "$SRC/Battle/AirUnitColours.cpp" "$SRC/Battle/AirScrew.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_plane_shade_test"
"$OUT/air_plane_shade_test" "$SRC" "$ROOT/Content" || STATUS=1
# ---- The finer bombers and attack aircraft (release 2 pass 3, 15 December 2026, AIR-SCENE.md item 100; the Battle rules
# card's flyPlanesFine; the Lancaster item 107, the Dauntless, Kate and Val item 117). air_planes_fine_test: today's
# eight files and the modeller's finer eight (Tools/planes_fine.py) pinned, which file each model is read from with the row off and on, the flight core's
# engines on the finer files' sockets, their airscrews, lines and triangles, and the game's side from its source. Since
# 22 December the Lancaster is the fifth, and the three carrier aircraft the sixth to the eighth. ----
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_planes_fine_test.cpp" "$SRC/Battle/AirGrit.cpp" "$SRC/Battle/AirUnitColours.cpp" "$SRC/Battle/AirScrew.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_planes_fine_test"
"$OUT/air_planes_fine_test" "$ROOT/Content/Models" "$SRC" || STATUS=1
# ---- The aircraft's own finish and the sky's light on them (release 2 pass 3, 15 December 2026; AIR-SCENE.md items 101
# and 102; the Battle rules card's flyB17Sheen, flyMustangMetal and flySkyFill, Battle/AirSheen). air_metal_test: the
# B-17's sheen file hers, the law, her fittings alone metal, the silver Mustang's file against the art director's
# rulings, the fill's light, M_AirPaint's parameters and the game's side from its source; air_metal_grid with
# air_metal_material.py: M_AirPaint's own nodes run on plain numbers against the law, case for case. Built with clang++
# too where it is (the Mac's compiler, -Wshadow -Werror). ----
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_metal_test.cpp" "$SRC/Battle/AirSheen.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Battle/AirGrit.cpp" "$SRC/Battle/AirUnitColours.cpp" "$SRC/Battle/AirScrew.cpp" \
  -o "$OUT/air_metal_test"
"$OUT/air_metal_test" "$ROOT/Content" "$SRC" "$ROOT/Tools/build_content.py" || STATUS=1
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_metal_grid.cpp" "$SRC/Battle/AirSheen.cpp" "$SRC/Battle/LandJson.cpp" -o "$OUT/air_metal_grid"
"$OUT/air_metal_grid" > "$OUT/air_metal_grid.txt" || STATUS=1
python3 -I -B "$HERE/air_metal_material.py" "$ROOT/Tools/build_content.py" "$OUT/air_metal_grid.txt" || STATUS=1
if command -v clang++ > /dev/null 2>&1; then
  clang++ ${AIR_SHOW_FLAGS:-} -std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_metal_test.cpp" "$SRC/Battle/AirSheen.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Battle/AirGrit.cpp" "$SRC/Battle/AirUnitColours.cpp" "$SRC/Battle/AirScrew.cpp" \
    -o "$OUT/air_metal_test_clang" && echo "pass: air_metal_test and Battle/AirSheen build with clang++ -Wshadow -Werror" || { echo "FAIL: air_metal_test with clang++"; STATUS=1; }
fi
# ---- Ships throw up a wall of anti-aircraft fire (release 2, 15 December 2026; Brian: "when the torpedo or dive bombers
# are going after a ship have tons of anti aircraft gun flak like real like"; the Battle rules card's flyShipFlak,
# Battle/ShipGuns.h's Gunnery::bWall). air_ship_flak_test: the ships' gunnery under a minute of dive and torpedo runs,
# three fleets, its bounds counted from the shots (rounds shown a second, bursts hanging, streams at once, the splash
# wall, spent rounds), every firing ship's share shown, and with the wall off nothing changed. Then Oahu and Midway with
# the row on: every aircraft's and thing's row of the track the same as with it off (only the effects' rows change),
# and every check of the show passing. ----
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_ship_flak_test.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_ship_flak_test"
"$OUT/air_ship_flak_test" || STATUS=1
mkdir -p "$OUT/ship-flak"
for R in oahu midway-fleet; do
  SF="$OUT/ship-flak/$R.txt"
  if AIR_SHOW_SHIP_FLAK=1 "$OUT/air_show_test" "$ROOT/Content/Data/AirBattles/$R.json" "$OUT/ship-flak" > "$SF"; then
    echo "pass: with flyShipFlak on, every check of the show over $R ($(grep 'the wall: up' "$SF" | sed 's/^ *//'))"
  else
    echo "FAIL: with flyShipFlak on, the show over $R ($SF):"
    grep "FAIL" "$SF" || true
    STATUS=1
  fi
  if [ -f "$OUT/$R-track.csv" ]; then
    if cmp -s <(grep -v ',fx:' "$OUT/$R-track.csv") <(grep -v ',fx:' "$OUT/ship-flak/$R-track.csv"); then
      echo "pass: with flyShipFlak on, $R's aircraft and things flown as with it off (only the effects' rows differ)"
    else
      echo "FAIL: with flyShipFlak on, $R's aircraft or things are not flown as with it off ($OUT/ship-flak/$R-track.csv)"
      STATUS=1
    fi
  fi
done
# ---- Crew radio chatter (15 December 2026, release 2, branch radio/director: the Battle rules card's flyCrewRadio,
# Battle/AirRadio). air_radio_test plays Bremen as the game ships it with the director listening as the eye is with the
# lead B-17 of the first box, a B-17 of it shot down, a Mustang of the escort and an eye circling the box; Oahu's
# Japanese crews and flights and its Warhawks; and the nose art raid's three boxes, whose named bombers fall. Each
# listener's transcript ($OUT/radio/radio-*.txt) is judged: nobody over anybody, no cue again inside its rest, every
# clock and height call true from the caller's nose, pictures at most one in three spots, two minutes out about 120 s
# before the bomber's first bomb, the doors before bombs away and bombs away within half a second of it, a bomber called
# by name only where she falls in the box, and her chutes as the battle counts them. Again at 60 frames a second at x2,
# and the game's side read from its source (the row, the hook, the mix's air.radio, build_sounds.py's Sounds/Radio). ----
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_radio_test.cpp" "$SRC/Battle/AirRadio.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_radio_test"
mkdir -p "$OUT/radio" "$OUT/radio-60x2"
RADIO=("$ROOT/Content/Data/Radio/crew-radio.json" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$ROOT/Content/Data/AirBattles/oahu.json" "$HERE/nose_art_raid.json")
"$OUT/air_radio_test" "${RADIO[@]}" "$OUT/radio" 30 1 || STATUS=1
if "$OUT/air_radio_test" "${RADIO[@]}" "$OUT/radio-60x2" 60 2 > "$OUT/radio-60x2/report.txt"; then
  echo "pass: the crew radio at 60 frames a second at x2, every check ($OUT/radio-60x2/report.txt)"
else
  echo "FAIL: the crew radio at 60 frames a second at x2 ($OUT/radio-60x2/report.txt):"
  grep "FAIL" "$OUT/radio-60x2/report.txt" || true
  STATUS=1
fi
"$OUT/air_radio_test" --source "$SRC" || STATUS=1
# ---- Bombs as the real ones were (release 2, 22 December 2026; Brian, with a wartime photograph of a B-17 letting go her
# stick: "make the bombs look realistic"; the Battle rules card's flyBombLook, Battle/AirBombs.h, AIR-SCENE.md item 103).
# air_bombs_test: every real bomb's and torpedo's two shapes measured against its maker's drawing (length, body, tail),
# whole and facing out, light enough to draw, which each aircraft lets go, how one rocks as it leaves, and the game's
# side from its source. air_bombs_fly_test: Bremen, Oahu and Midway through the flight core, every bomb and torpedo let
# go naming its own aircraft's kind, and its size (which decides its blast) as before. Built with clang++ too where it
# is (the Mac's compiler, -Wshadow -Werror). ----
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/air_bombs_test.cpp" -o "$OUT/air_bombs_test"
"$OUT/air_bombs_test" --source "$SRC" --models "$ROOT/Content/Models" > "$OUT/air_bombs_test.txt" && tail -1 "$OUT/air_bombs_test.txt" || { grep "FAIL" "$OUT/air_bombs_test.txt" || true; STATUS=1; }
if command -v clang++ > /dev/null 2>&1; then
  clang++ ${AIR_SHOW_FLAGS:-} -std=c++20 -O1 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/air_bombs_test.cpp" -o "$OUT/air_bombs_test_clang" \
    && "$OUT/air_bombs_test_clang" --models "$ROOT/Content/Models" > /dev/null && echo "pass: air_bombs_test and Battle/AirBombs.h build and pass with clang++ -Wshadow -Werror" || { echo "FAIL: air_bombs_test with clang++"; STATUS=1; }
fi
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_bombs_fly_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_bombs_fly_test"
"$OUT/air_bombs_fly_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" 20 us-500 | tail -1 || STATUS=1
"$OUT/air_bombs_fly_test" "$ROOT/Content/Data/AirBattles/oahu.json" 20 jp-800 jp-250 jp-91 | tail -1 || STATUS=1
"$OUT/air_bombs_fly_test" "$ROOT/Content/Data/AirBattles/midway-fleet.json" 20 us-1000 us-mk13 | tail -1 || STATUS=1
# ---- The countries' own machines (release 2, 24 December 2026; Brian of the Greek fighter: "They look old compared to our
# new onee"; the row ownmachines, Battle/NationKit.h). air_own_machines_test: every country's fighter, bomber and tank in
# every year, each with all its files; no country's paint lilac; and one raid flown by three pairs of small countries with
# the row off and on: as many fall, each bomber lets go her own type's load. About twenty seconds. ----
$CXX ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
  "$HERE/air_own_machines_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
  -o "$OUT/air_own_machines_test"
"$OUT/air_own_machines_test" "$ROOT/Content" "$HERE/data/he111-1940.json" > "$OUT/air_own_machines_test.txt" && tail -1 "$OUT/air_own_machines_test.txt" || { grep "FAIL" "$OUT/air_own_machines_test.txt" || true; STATUS=1; }
# ---- A man at every gun (release 2 pass 4, 22 December 2026; Brian: every gun position manned; AIR-SCENE.md item 109).
# Tools/plane_crew.py --check: the finer B-17 is the file she was (sha256 pinned there) with that tool's navigator
# after her near shape's last point and triangle and nothing else changed, and her finish file is hers with him. His
# shade is worked out again only where this python3 has Blender's bpy module. ----
if python3 -c "import numpy" > /dev/null 2>&1; then
  python3 "$ROOT/Tools/plane_crew.py" --check "$ROOT/Content/Models" || { echo "FAIL: plane_crew.py --check"; STATUS=1; }
else
  echo "note: plane_crew.py --check not run (this python3 has no numpy)"
fi

# ---- The gunners of the aircraft the three recordings do not fly (release 2 pass 4, 22 December 2026; AIR-SCENE.md item
# 110). air_gunners_test: each gunner's window at his own gun in the aircraft's file (the Lancaster, the plain bomber, the
# Nell, the Betty, the Wellington, the Stuka), and a turret that turns all the way round bearing and firing, over a made-up
# day raid by Lancasters (data/lancaster-day.json) and the same raid by Nells; and a long line of dive bombers each taking
# her dive to its end (data/fleet-us-1944.json). About fifteen seconds to fly, and two builds.
# Built and run with clang++ too where it is (the Mac's compiler, -Wshadow -Werror). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_gunners_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_gunners_test"; then echo "FAIL: air_gunners_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_gunners_test" "$ROOT/Content/Models" "$HERE/data/lancaster-day.json" "$HERE/data/fleet-us-1944.json" > "$OUT/air_gunners_test.txt"; then
    echo "pass: every gunner's window at his own gun, and turrets that turn all the way round fire ($C)"
  else
    echo "FAIL: the gunners of the other bombers ($C; $OUT/air_gunners_test.txt):"
    grep "FAIL" "$OUT/air_gunners_test.txt" || true
    STATUS=1
  fi
done

# ---- "Gunners' fire true to their guns" (the Battle rules card's flyGunTrue, AirShow::Show::SetGunTrue, release 2 pass 4,
# 22 December 2026; AIR-SCENE.md item 111; Brian: "the fire from the machine guns didn't look that real"). air_gunners_test,
# just built and run, holds every window to its aircraft's file with the row on; here its tracers and its gunners' lines
# over the recordings given, and every check of the show over each with the row on beside every row as shipped. Off, the
# show is as it was: the runs above. ----
if "$OUT/air_gunners_test" "$ROOT/Content/Models" "$HERE/data/lancaster-day.json" "$HERE/data/fleet-us-1944.json" "$@" > "$OUT/air_gunners_true.txt"; then
  echo "pass: with flyGunTrue on, every tracer leaves its own gun and no gunner swings his faster than he lays it, over every recording"
else
  echo "FAIL: with flyGunTrue on, the gunners' fire ($OUT/air_gunners_true.txt):"
  grep "FAIL" "$OUT/air_gunners_true.txt" || true
  STATUS=1
fi
mkdir -p "$OUT/gun-true"
for F in "$@"; do
  if AIR_SHOW_GUN_TRUE=1 AIR_SHOW_SHIP_FLAK=1 AIR_SHOW_BOX_APART=1 AIR_SHOW_TIGHT_BOX=1 AIR_SHOW_BOX_CLOSE=1 AIR_SHOW_STRAG_FALL=1 AIR_SHOW_ESCORT_OVER=1 AIR_SHOW_BOMB_RUN=1 AIR_SHOW_FLAK_HITS=1 AIR_SHOW_FALL_LOOKS=1 AIR_SHOW_PILOTS=1 AIR_SHOW_B17_FINE=1 \
       "$OUT/air_show_test" "$F" "$OUT/gun-true" > "$OUT/gun-true/$(basename "$F" .json).txt"; then
    echo "pass: with flyGunTrue and every row as shipped on, every check of the show over $(basename "$F")"
  else
    echo "FAIL: with flyGunTrue and every row as shipped on, the show over $(basename "$F") ($OUT/gun-true/$(basename "$F" .json).txt):"
    grep "FAIL" "$OUT/gun-true/$(basename "$F" .json).txt" || true
    STATUS=1
  fi
done

# ---- Aircraft glass seen through (release 2 pass 4, 22 December 2026; Brian's Mac of 16 December: the finer B-17's nose a
# solid blue cone with her crew modelled behind it; the Battle rules card's flyGlass, shipped on 23 Dec; Battle/AirGlass,
# AIR-SCENE.md item 112). air_glass_test: which triangles of every aircraft file are panes and which walls are lined, the
# files left painted, the look's law and the game's side from its source; air_glass_material.py: M_AirGlass's own nodes
# run on plain numbers against that law. Built and run with clang++ too where it is (the Mac's compiler, -Wshadow
# -Werror). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_glass_test.cpp" "$SRC/Battle/AirGlass.cpp" "$SRC/Battle/AirScrew.cpp" "$SRC/Battle/AirSheen.cpp" "$SRC/Battle/LandJson.cpp" \
    -o "$OUT/air_glass_test"; then echo "FAIL: air_glass_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_glass_test" "$ROOT/Content/Models" "$SRC" > "$OUT/air_glass_test.txt"; then
    echo "pass: aircraft glass: the panes, their lining and the look ($C)"
  else
    echo "FAIL: aircraft glass ($C; $OUT/air_glass_test.txt):"
    grep "FAIL" "$OUT/air_glass_test.txt" || true
    STATUS=1
  fi
  "$OUT/air_glass_test" --grid > "$OUT/air_glass_grid.txt" || STATUS=1
  python3 -I -B "$HERE/air_glass_material.py" "$ROOT/Tools/build_content.py" "$OUT/air_glass_grid.txt" | grep -v "  ok" || STATUS=1
done

# ---- The new B-17 (release 2, 22 December 2026; Brian: "can you redo the b-17 bombers to see what it would look like in opus
# 5.6 now?"; the Battle rules card's flyB17New, shipped off; Battle/AirHullPack.h, AirHull, AirBattleHull.inl, AIR-SCENE.md
# item 120). air_hull_test: her file, her three levels, her stars, number, group's colours and nose art on her own skin, her
# guns, and the game's side from its source; air_hull_material.py: M_AirHull's and M_AirHullInk's own nodes run on plain
# numbers against M_AirMetal's light. Built and run with clang++ too where it is (the Mac's compiler, -Wshadow -Werror). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_hull_test.cpp" "$SRC/Battle/AirLooks.cpp" "$SRC/Battle/AirGrit.cpp" "$SRC/Battle/AirUnitColours.cpp" "$SRC/Battle/AirScrew.cpp" "$SRC/Battle/AirNoseArt.cpp" "$SRC/Battle/AirTurret.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_hull_test"; then echo "FAIL: air_hull_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_hull_test" "$ROOT/Content" "$SRC" > "$OUT/air_hull_test.txt"; then
    echo "pass: the new B-17: her skin, levels, paint, nose art and guns ($C)"
  else
    echo "FAIL: the new B-17 ($C; $OUT/air_hull_test.txt):"
    grep "FAIL" "$OUT/air_hull_test.txt" || true
    STATUS=1
  fi
done
python3 -I -B "$HERE/air_hull_material.py" "$ROOT/Tools/build_content.py" "$OUT/air_metal_grid.txt" | grep -v "  ok" || STATUS=1

# ---- Opening shots that hold the raid, falls that meet their time, and every hit shown (release 2 pass 4, 22 December
# 2026; AIR-SCENE.md item 114; mended for everyone, no row). Raids the shipped recordings do not fly, with the rows as they
# ship: Lancasters, a US carrier strike of 1944, He 111s of 1940, each formation laid as 12 to 60 aircraft too; and LeO
# 451s against cannon-armed Bf 109s on the dice that left ten rounds with no strike. On d5a316aeb each of the three
# faults fails here. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_shots_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_shots_test"; then echo "FAIL: air_shots_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_shots_test" "$HERE/data/lancaster-day.json" "$HERE/data/fleet-us-1944.json" "$HERE/data/he111-1940.json" "$HERE/data/leo-1940.json@2" > "$OUT/air_shots_test.txt"; then
    echo "pass: the opening's shot holds three quarters of the raid, burning bombers fall in the battle's time, every round that hits shows ($C)"
  else
    echo "FAIL: the opening's shot, the falls or the strikes ($C; $OUT/air_shots_test.txt):"
    grep "FAIL" "$OUT/air_shots_test.txt" || true
    STATUS=1
  fi
done

# ---- "Fighters press their attacks" (the Battle rules card's flyPressOn, AirShow::Show::SetPressOn, release 2 pass 4, 22
# December 2026; AIR-SCENE.md item 113; Brian: "the fighters fly around aimlessly"). air_press_test, on made-up raids whose
# fights go on as the bombers turn for home: with the row on a fighter of each group stays by the box it is fighting, its
# passes come on, its losses are seen struck and a sweep's first guns come soon; off, the show is as it was.
# A made-up strike on ships and Midway's: a group on dive bombers and torpedo planes at once parts between them. Built and run
# with clang++ too where it is. Then the pass probe's gate on Bremen with it on, and every check of the show over the
# recordings given with it on beside every row as shipped. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_press_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_press_test"; then echo "FAIL: air_press_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_press_test" "$HERE/data/lancaster-day.json" "$HERE/data/fleet-us-1944.json" "$HERE/data/lancaster-1944.json" "$HERE/data/fleet-ita-1941.json" "$ROOT/Content/Data/AirBattles/midway-fleet.json" > "$OUT/air_press_test.txt"; then
    echo "pass: with flyPressOn on, the fighters stay in their fight ($C)"
  else
    echo "FAIL: the fighters pressing their attacks ($C; $OUT/air_press_test.txt):"
    grep "FAIL" "$OUT/air_press_test.txt" || true
    STATUS=1
  fi
done
AIR_PASS_PRESS=1 AIR_PASS_ROW=1 AIR_PASS_HOME=1 AIR_PASS_GATE=1 AIR_PASS_SHARE=0.08 AIR_PASS_CIRCLES=0.10 AIR_PASS_SILENT=1 \
  "$OUT/air_pass_probe" "$ROOT/Content/Data/AirBattles/bremen-b17.json" 30 "$OUT/press-pass-bremen.csv" || STATUS=1
mkdir -p "$OUT/press-on"
for F in "$@"; do
  if AIR_SHOW_PRESS_ON=1 AIR_SHOW_GUN_TRUE=1 AIR_SHOW_SHIP_FLAK=1 AIR_SHOW_BOX_APART=1 AIR_SHOW_TIGHT_BOX=1 AIR_SHOW_BOX_CLOSE=1 AIR_SHOW_STRAG_FALL=1 AIR_SHOW_ESCORT_OVER=1 AIR_SHOW_BOMB_RUN=1 AIR_SHOW_FLAK_HITS=1 AIR_SHOW_FALL_LOOKS=1 AIR_SHOW_PILOTS=1 AIR_SHOW_B17_FINE=1 \
       "$OUT/air_show_test" "$F" "$OUT/press-on" > "$OUT/press-on/$(basename "$F" .json).txt"; then
    echo "pass: with flyPressOn and every row as shipped on, every check of the show over $(basename "$F")"
  else
    echo "FAIL: with flyPressOn and every row as shipped on, the show over $(basename "$F") ($OUT/press-on/$(basename "$F" .json).txt):"
    grep "FAIL" "$OUT/press-on/$(basename "$F" .json).txt" || true
    STATUS=1
  fi
done

# ---- Guns and turrets follow their fire (release 2 pass 4, 22 December 2026; the Battle rules card's flyGunsTurn, shipped
# off; Battle/AirTurret, AIR-SCENE.md item 115). air_turret_test: every turret and hand gun of every aircraft file, turned
# over its travel (no muzzle in her own hull, on the line it is given, never past its limits), the laying, the show's own table
# of their travels against the files, and five raids flown with the row off and on: no stream leaves a gun not laid on it, the
# sky no quieter, the same aircraft lost, every aircraft where it was until a gunner's fire first moves one; the scene's
# side from its source. Then every check of the show over the recordings with the row on beside every row as shipped. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_turret_test.cpp" "$SRC/Battle/AirTurret.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_turret_test"; then echo "FAIL: air_turret_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_turret_test" "$ROOT/Content/Models" "$SRC" "$HERE/data/lancaster-day.json" "$HERE/data/fleet-us-1944.json" "$ROOT"/Content/Data/AirBattles/{bremen-b17,oahu,midway-fleet}.json > "$OUT/air_turret_test.txt"; then
    echo "pass: every turret and hand gun turns to its fire, clear of her own hull, and no gunner fires until his bears ($C)"
  else
    echo "FAIL: guns and turrets that follow their fire ($C; $OUT/air_turret_test.txt):"
    grep "FAIL" "$OUT/air_turret_test.txt" || true
    STATUS=1
  fi
done
mkdir -p "$OUT/guns-turn"
for F in "$@"; do
  if AIR_SHOW_GUNS_TURN=1 AIR_SHOW_PRESS_ON=1 AIR_SHOW_GUN_TRUE=1 AIR_SHOW_SHIP_FLAK=1 AIR_SHOW_BOX_APART=1 AIR_SHOW_TIGHT_BOX=1 AIR_SHOW_BOX_CLOSE=1 AIR_SHOW_STRAG_FALL=1 AIR_SHOW_ESCORT_OVER=1 AIR_SHOW_BOMB_RUN=1 AIR_SHOW_FLAK_HITS=1 AIR_SHOW_FALL_LOOKS=1 AIR_SHOW_PILOTS=1 AIR_SHOW_B17_FINE=1 \
       "$OUT/air_show_test" "$F" "$OUT/guns-turn" > "$OUT/guns-turn/$(basename "$F" .json).txt"; then
    echo "pass: with flyGunsTurn and every row as shipped on, every check of the show over $(basename "$F")"
  else
    echo "FAIL: with flyGunsTurn and every row as shipped on, the show over $(basename "$F") ($OUT/guns-turn/$(basename "$F" .json).txt):"
    grep "FAIL" "$OUT/guns-turn/$(basename "$F" .json).txt" || true
    STATUS=1
  fi
done

# ---- "An engine dies where you can see it" (the Battle rules card's flyEngineOut, AirShow::Show::SetEngineOut, release 2,
# 23 December 2026; AIR-SCENE.md item 122; Brian: "i want it to feel like a movie and realistic with engines being show out
# an bombers being slowed"). air_engine_out_test, at the player's pace over Bremen and two made-up raids with the row off
# and on: a wing down toward the engine that dies and level again for her bombs, a length behind her box in half the time,
# its airscrew run down to its stop, as many bombers lost; off, nothing told and the show as it was; the scene's side from
# its source. Built and run with clang++ too where it is. Then Bremen's and Oahu's tight boxes with it on, and every check
# of the show over the recordings given with it on beside every row as shipped. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_engine_out_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_engine_out_test"; then echo "FAIL: air_engine_out_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_engine_out_test" "$SRC" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$HERE/data/lancaster-day.json" "$HERE/data/he111-1940.json" > "$OUT/air_engine_out_test.txt"; then
    echo "pass: with flyEngineOut on, an engine's death is seen: the wing, the way lost, the airscrew run down ($C)"
  else
    echo "FAIL: an engine dying where it can be seen ($C; $OUT/air_engine_out_test.txt):"
    grep "FAIL" "$OUT/air_engine_out_test.txt" || true
    STATUS=1
  fi
done
# ---- A dead engine burns off its oil and is done (AirShow::Show::SetEngineSpent, 25 December 2026; AIR-SCENE.md item 175;
# Brian: "once an engine is out an done shouldnt it eventually stop smoking?", "the propeller will stop").
# air_engine_spent_test: off, as a show never told of it; on, every aircraft flies, is hit and falls as before, each dead
# engine's smoke thins and stops, a fire goes on, a windmilling airscrew seizes. Both compilers. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_engine_spent_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_engine_spent_test"; then echo "FAIL: air_engine_spent_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_engine_spent_test" "$SRC" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$ROOT/Content/Data/AirBattles/midway-fleet.json" "$HERE/data/lancaster-day.json" > "$OUT/air_engine_spent_test.txt"; then
    echo "pass: a dead engine's smoke thins and stops, and its airscrew with it ($C)"
  else
    echo "FAIL: a dead engine that burns off its oil ($C; $OUT/air_engine_spent_test.txt):"
    grep "FAIL" "$OUT/air_engine_spent_test.txt" || true
    STATUS=1
  fi
done
# ---- The smoke of a hit or dead engine and old smoke out of the filmed smoke, and the filmed flame's root a tongue
# (battle-fx-air-enginesmoke.json, 25 December 2026; AIR-SCENE.md item 179). air_engine_smoke_test: from ahead no comb of
# spikes, no soft strip at the engine, no soft balls in old smoke, no straight edge at the flame's root; about as many
# pieces as today; lit as the round thing it is, and no solid block beside an old trail (item 193); without filmed fires no
# filmed piece; vapour to the byte as today; and the Unreal side from its source.
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_engine_smoke_test.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_engine_smoke_test"; then echo "FAIL: air_engine_smoke_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_engine_smoke_test" "$ROOT/Content/Effects" > "$OUT/air_engine_smoke_test.txt" \
    && "$OUT/air_engine_smoke_test" --source "$SRC" >> "$OUT/air_engine_smoke_test.txt"; then
    echo "pass: hit engines' and old smoke out of the filmed smoke, and the flame's root a tongue ($C)"
  else
    echo "FAIL: hit engines' and old smoke out of the filmed smoke ($C; $OUT/air_engine_smoke_test.txt):"
    grep "FAIL" "$OUT/air_engine_smoke_test.txt" || true
    STATUS=1
  fi
done
# ---- An aircraft that goes into the ground, and what comes down of one (battle-fx-air-crash.json, 25 December 2026; AIR-SCENE.md
# item 191). air_crash_test: a heavy's fire goes up along her way for far fewer pieces than today and burns on under a tall
# column; smaller ones smaller; it ends when it is told to; a hard day's wrecks fit in the kit's room; without its recipe or
# filmed smoke to the byte as before; and the Unreal side from its source.
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_crash_test.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_crash_test"; then echo "FAIL: air_crash_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_crash_test" "$ROOT/Content/Effects" > "$OUT/air_crash_test.txt" \
    && "$OUT/air_crash_test" --source "$SRC" >> "$OUT/air_crash_test.txt"; then
    echo "pass: an aircraft that crashes goes up in her petrol and burns under her own smoke ($C)"
  else
    echo "FAIL: an aircraft that crashes ($C; $OUT/air_crash_test.txt):"
    grep "FAIL" "$OUT/air_crash_test.txt" || true
    STATUS=1
  fi
done
# ---- What a round leaves on the aircraft it strikes (battle-fx-air-strike.json, 25 December 2026; AIR-SCENE.md item 192).
# air_strike_test: a shell's flash, fire and smoke stay behind where she was struck, the hole trails smoke, sheets of skin fly
# off and all of it is gone in four seconds; a bullet's is small and pale; a ship's shells burst as shells; from far off a few
# pieces; a long fight fits in the kit's room; without its recipe or filmed smoke to the byte as before; and the Unreal side.
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_strike_test.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_strike_test"; then echo "FAIL: air_strike_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_strike_test" "$ROOT/Content/Effects" > "$OUT/air_strike_test.txt" \
    && "$OUT/air_strike_test" --source "$SRC" >> "$OUT/air_strike_test.txt"; then
    echo "pass: a shell that strikes an aircraft bursts in fire and torn smoke and tears off her skin ($C)"
  else
    echo "FAIL: what a round leaves on the aircraft it strikes ($C; $OUT/air_strike_test.txt):"
    grep "FAIL" "$OUT/air_strike_test.txt" || true
    STATUS=1
  fi
done
mkdir -p "$OUT/engine-out"
AIR_BOX_CLOSE=1 AIR_STRAG_FALL=1 AIR_BOX_APART=1 AIR_ENGINE_OUT=1 "$OUT/air_tight_box_test" "$ROOT/Content/Data/AirBattles/bremen-b17.json" 1 1 > "$OUT/engine-out/tight-bremen-b17.txt" || { echo "FAIL: with flyEngineOut on, Bremen's tight box ($OUT/engine-out/tight-bremen-b17.txt)"; STATUS=1; }
AIR_BOX_CLOSE=1 AIR_STRAG_FALL=1 AIR_BOX_APART=1 AIR_ENGINE_OUT=1 "$OUT/air_tight_box_test" "$ROOT/Content/Data/AirBattles/oahu.json" 1 1 > "$OUT/engine-out/tight-oahu.txt" || { echo "FAIL: with flyEngineOut on, Oahu's tight box ($OUT/engine-out/tight-oahu.txt)"; STATUS=1; }
for F in "$@"; do
  if AIR_SHOW_ENGINE_OUT=1 AIR_SHOW_PRESS_ON=1 AIR_SHOW_GUN_TRUE=1 AIR_SHOW_SHIP_FLAK=1 AIR_SHOW_BOX_APART=1 AIR_SHOW_TIGHT_BOX=1 AIR_SHOW_BOX_CLOSE=1 AIR_SHOW_STRAG_FALL=1 AIR_SHOW_ESCORT_OVER=1 AIR_SHOW_BOMB_RUN=1 AIR_SHOW_FLAK_HITS=1 AIR_SHOW_FALL_LOOKS=1 AIR_SHOW_PILOTS=1 AIR_SHOW_B17_FINE=1 \
       "$OUT/air_show_test" "$F" "$OUT/engine-out" > "$OUT/engine-out/$(basename "$F" .json).txt"; then
    echo "pass: with flyEngineOut and every row as shipped on, every check of the show over $(basename "$F")"
  else
    echo "FAIL: with flyEngineOut and every row as shipped on, the show over $(basename "$F") ($OUT/engine-out/$(basename "$F" .json).txt):"
    grep "FAIL" "$OUT/engine-out/$(basename "$F" .json).txt" || true
    STATUS=1
  fi
done
# ---- "Aircraft that look flown" (the Battle rules card's flyPlaneGrit, Battle/AirGrit, release 2, 23 December 2026;
# AIR-SCENE.md item 124; Brian: "remember i want it to be gritty and dark not pristine unless they are hit").
# air_grit_test, over every aircraft file in Content/Models, near and far: every paint name placed; strengths of nought
# and the row off paint every point as today, to the byte; the marks the same from run to run, within their bounds, never
# on glass, men or blades; a faint stain brought up in streaks and a rivet in a streak stained with its skin; the film
# thicker underneath, in corners and seams, in streaks fore and aft; panels apart in tone; every coat darker by about
# half, none black, far as near; her markings with the dirt of the skin under them; earned colours dirtied the same; the
# game's side from its source. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_grit_test.cpp" "$SRC/Battle/AirGrit.cpp" "$SRC/Battle/AirUnitColours.cpp" "$SRC/Battle/AirScrew.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_grit_test"; then echo "FAIL: air_grit_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_grit_test" "$SRC" "$ROOT/Content" > "$OUT/air_grit_test.txt"; then
    echo "pass: with flyPlaneGrit on every aircraft looks flown, and off she is painted as before ($C)"
  else
    echo "FAIL: aircraft that look flown ($C; $OUT/air_grit_test.txt):"
    grep "FAIL" "$OUT/air_grit_test.txt" || true
    STATUS=1
  fi
done
# ---- Painted sheets for the aircraft other than the new B-17 (AIR-SCENE.md item 125, release 2, 23 December 2026;
# Brian: "make sure all the planes have the same level of detail and glass cockpits"). air_skins_test, over every pack
# tools/plane-skins/skin.py has written into Content/Models/Hull (the new B-17's own is air_hull_test's): it reads whole
# with the game's reader and was written from the aircraft file beside it; one group, "body"; three levels, each coarser,
# each with skin and fittings; skin on the sheet and never in the corner of squares; corners wound to face out; her box
# inside her file's and as wide; glass at every level where the file has panes and a cockpit; three sheets, square and
# alike; a marking on one side of a wing laid on that side alone. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_skins_test.cpp" -o "$OUT/air_skins_test"; then echo "FAIL: air_skins_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_skins_test" "$ROOT/Content" > "$OUT/air_skins_test.txt"; then
    echo "pass: every painted aircraft's pack reads whole and is laid as the game draws it ($C)"
  else
    echo "FAIL: painted aircraft packs ($C; $OUT/air_skins_test.txt):"
    grep "FAIL" "$OUT/air_skins_test.txt" || true
    STATUS=1
  fi
done
# ---- And the same aircraft past 300 m (AIR-SCENE.md item 190a, release 2, 25 December 2026; Brian: "find ways to make the
# graphics in the game better but also removing waste"; the row flyFarPaint). air_far_test, over every pack
# tools/plane-skins/far.py has written into Content/Models/Hull/Far, each of its three levels with paint laid as the game
# lays it: her outline kept to two pixels, her panes dark, a star on one side of a wing there alone, whole and over her skin;
# the levels by distance; and the scene's side read from its source. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_far_test.cpp" -o "$OUT/air_far_test"; then echo "FAIL: air_far_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_far_test" "$ROOT/Content" "$SRC" > "$OUT/air_far_test.txt"; then
    echo "pass: painted aircraft past 300 m keep their outline, paint and stars at every level ($C)"
  else
    echo "FAIL: painted aircraft past 300 m ($C; $OUT/air_far_test.txt):"
    grep "FAIL" "$OUT/air_far_test.txt" || true
    STATUS=1
  fi
done
# ---- The field under the opening's take-off (AIR-SCENE.md item 127, release 2, 23 December 2026; the Mac's own picture:
# "the take-off scene is nearly black, smeared ground, no airfield"; the row flyHomeField). air_field_test, over every
# recording whose opening holds the scramble and over seven nations: a field in that shot only, its runway under the
# squadron; three pictures of the ground, each inside the next, the nearest ground on the finest, every point painted;
# every face wound to be seen, and the whole cut into pieces the scene can lay one a frame; fifteen fighters, apart, on
# hard ground all through the shot, the runway clear of them; all the sun on the field and the deck's own shade 6 km off.
# And the battle's own ground (AirLand::Frames): each picture comes down to its neighbour's step before its edge, so no
# hard line lies across the country. The scene's side is read from its source.
# Over a stage (AIR-SCENE.md item 142: Oahu's Wheeler Field) the field lies on that stage's own land, along its own runway:
# the pictures on the land's triangles, the works on its slopes, the last picture's edge in the stage's own colours, the
# bare strip taken out whole, and no field on a beach or a mountain.
# Built and run with clang++ too where it is (the Mac's compiler, -Wshadow -Werror). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -pthread -I"$SRC" \
    "$HERE/air_field_test.cpp" "$SRC/Battle/AirField.cpp" "$SRC/Battle/AirStageLand.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_field_test"; then echo "FAIL: air_field_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_field_test" "$SRC" "$ROOT/Content/Data/AirGround/towns.json" "$HERE"/data/*.json "$ROOT"/Content/Data/AirBattles/*.json > "$OUT/air_field_test.txt"; then
    echo "pass: the field under the opening's take-off, and no hard line across the country ($C)"
  else
    echo "FAIL: the take-off's field ($C; $OUT/air_field_test.txt):"
    grep "FAIL" "$OUT/air_field_test.txt" || true
    STATUS=1
  fi
done
# ---- What falls off an aircraft that breaks up is cut from the aircraft (AIR-SCENE.md item 128, release 2, 23 December 2026;
# the Mac's own picture: "a flat grey-green board hangs under one burning wing"; the row flyRealWreck). air_wreck_test, over
# every aircraft file, near shape and far: her wings, tail, fuselage and every scrap cut as the game cuts them, each where it
# was on her and no more, nothing of her lost between them, every point finite and every face wound as hers are, no more than
# 55,000 faces over her own; how a piece turns, from nothing and smoothly; and the scene's side, read from its source.
# Built and run with clang++ too where it is (the Mac's compiler, -Wshadow -Werror). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_wreck_test.cpp" "$SRC/Battle/AirWreck.cpp" "$SRC/Battle/LandJson.cpp" \
    -o "$OUT/air_wreck_test"; then echo "FAIL: air_wreck_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_wreck_test" "$SRC" "$ROOT/Content/Models" > "$OUT/air_wreck_test.txt"; then
    echo "pass: what falls off an aircraft is cut from the aircraft ($C)"
  else
    echo "FAIL: the wreckage ($C; $OUT/air_wreck_test.txt):"
    grep "FAIL" "$OUT/air_wreck_test.txt" || true
    STATUS=1
  fi
done
# ---- Which of a raid's bombers are drawn close to, where 24 may be at once, and whose own letters are laid next (AIR-SCENE.md
# item 136, release 2, 24 December 2026; the Mac's raids of 48: the first two dozen to come near had the close-up shape for
# good, and letters came half a second after a cut). air_nearest_test: the nearest have the room, two as far as each other
# never change places, the eye flown along a box of 48 is never beside a plain one, letters laid nearest first and one at a
# time ahead of need, and the scene's side read from its source. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/air_nearest_test.cpp" \
    -o "$OUT/air_nearest_test"; then echo "FAIL: air_nearest_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_nearest_test" "$SRC" > "$OUT/air_nearest_test.txt"; then
    echo "pass: the nearest bombers are the detailed ones, and their letters are laid ahead ($C)"
  else
    echo "FAIL: the nearest bombers ($C; $OUT/air_nearest_test.txt):"
    grep "FAIL" "$OUT/air_nearest_test.txt" || true
    STATUS=1
  fi
done
# ---- The city burns after the bombs, and one last look back at it (AIR-SCENE.md item 145, release 2, 24 December 2026; Brian's
# "realistic like I'm watching a World War II movie"; the row flyCityBurns). air_city_burn_test, over every recorded raid
# played as the scene plays it: fires only where a bomb struck houses or a wood, apart, as many every time; their smoke low at
# first, high as the raid looks back, and a good part of the kit's room left; the look back once, seven real seconds, the
# bomber and the burning city in every frame, no cloud or black between, never with his hand on the camera; and the scene's
# side, read from its source. (Items 151 to 154 after it: the filmed fire, fires from house to house, a ship ablaze from
# end to end, and the target seen close, its houses burning one by one.) Built and run with clang++ too where it is (the Mac's compiler, -Wshadow -Werror). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_city_burn_test.cpp" "$SRC/Battle/AirCityBlaze.cpp" "$SRC/Battle/AirCityHouses.cpp" "$SRC/Battle/AirCityFire.cpp" "$SRC/Battle/AirLookBack.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_city_burn_test" -pthread; then echo "FAIL: air_city_burn_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_city_burn_test" "$ROOT/Content/Data/AirGround/towns.json" "$ROOT/Content/Effects/battle-fx.json" "$ROOT"/Content/Data/AirBattles/*.json "$HERE"/data/*.json > "$OUT/air_city_burn_test.txt" \
    && "$OUT/air_city_burn_test" --source "$SRC" >> "$OUT/air_city_burn_test.txt"; then
    echo "pass: the city burns after the bombs, and the last look back at it ($C)"
  else
    echo "FAIL: the burning city ($C; $OUT/air_city_burn_test.txt):"
    grep "FAIL" "$OUT/air_city_burn_test.txt" || true
    STATUS=1
  fi
done
# ---- What the strategy camera holds when nothing is chosen (AIR-SCENE.md item 146, release 2, 24 December 2026; the Mac's
# own pictures of Bremen, Midway and Oahu, minutes of cloud with one to three specks in it; the row flyHoldFight).
# air_hold_test, over every recorded battle played as the scene plays it, the camera as it was beside the camera held: never
# all but empty for more than 2% of the time, near enough to tell what is seen, even between its cuts, a cut a minute at
# most, the same for a fighter squadron followed; the law on skies made up for it; and the scene's side, read from its
# source. Built and run with clang++ too where it is (the Mac's compiler, -Wshadow -Werror). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_hold_test.cpp" "$SRC/Battle/AirHold.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_hold_test" -pthread; then echo "FAIL: air_hold_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_hold_test" "$ROOT"/Content/Data/AirBattles/*.json "$HERE"/data/raid-busy.json "$HERE"/data/night-bremen.json --mixed "$HERE"/data/bremen-b17-typical.json > "$OUT/air_hold_test.txt" \
    && "$OUT/air_hold_test" --source "$SRC" >> "$OUT/air_hold_test.txt"; then
    echo "pass: the camera keeps to the fight ($C)"
  else
    echo "FAIL: what the strategy camera holds ($C; $OUT/air_hold_test.txt):"
    grep "FAIL" "$OUT/air_hold_test.txt" || true
    STATUS=1
  fi
done
# ---- Which way the strategy camera looks at a fight between fighters (AIR-SCENE.md item 210, release 2, 26 December 2026; the
# Mac's own pictures of a fighter squadron followed, two aircraft over a deck of cloud in a battle of hundreds; the row
# flyFightView; Brian's "more realistic, and dramatic battles"). air_view_test, over every recorded raid, the camera as it was
# beside the row on: more of the battle in the picture, seldom one or two alone, round her once in three quarters of a minute at
# the most and never fast or with a jolt; the law on skies made up for it (his hand, a formation, ships, the sun); and the
# scene's side, read from its source. Four raids at a time, half a minute with each compiler (clang++ too where it is). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_view_test.cpp" "$SRC/Battle/AirView.cpp" "$SRC/Battle/AirHold.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_view_test" -pthread; then echo "FAIL: air_view_test does not build with $C"; STATUS=1; continue; fi
  rm -f "$OUT"/air_view_test*.txt
  if "$OUT/air_view_test" --source "$SRC" > "$OUT/air_view_test-source.txt" \
    && for R in "$ROOT"/Content/Data/AirBattles/{bremen-b17,oahu,midway-fleet}.json "$HERE"/data/{collide/bremen,grand/bremen-48,bremen-b17-1944,bremen-b17-typical,he111-1940,lancaster-1944,lancaster-day,leo-1940,raid-busy}.json; do
         printf '%s\0%s\0' "$R" "$OUT/air_view_test-$(basename "$R" .json).txt"
       done | xargs -0 -n 2 -P 4 bash -c '"$0" "$1" > "$2"' "$OUT/air_view_test"; then
    echo "pass: the camera looks into the fight ($C)"
  else
    echo "FAIL: the camera looks into the fight ($C; $OUT/air_view_test*.txt):"
    grep -h "FAIL" "$OUT"/air_view_test*.txt || true
    STATUS=1
  fi
done
# ---- The camera goes about the battle while nobody has a hand on it (AIR-SCENE.md item 212, release 2, 26 December 2026; the row
# flyRoam; Brian's "more realistic, and dramatic battles"). air_roam_test, over every recorded raid at its real height, each played
# three times (without the row, with it, and with his hand on the mouse now and then), over two at the rules' height and one
# with some of its squadrons high over the others: it gives way to every other film and none is lost to it, no picture stands for a blink between two others, somebody is always in its picture and never as a
# speck, one who burns is seen from the side of the fire, the eye never turns fast nor comes near another aircraft, his own picture never stands long, least of all in a battle of fighters alone (data/fighters-1942, a sweep over Luxembourg), his hand ends it at once; the law
# of his own picture's beginning over a formation; and the scene's side, read from its source. Four raids at a time, some four minutes with each compiler (clang++ too where it is). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_roam_test.cpp" "$SRC/Battle/AirRoam.cpp" "$SRC/Battle/AirView.cpp" "$SRC/Battle/AirBailFilm.cpp" "$SRC/Battle/AirClashFilm.cpp" "$SRC/Battle/AirCrashFilm.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_roam_test" -pthread; then echo "FAIL: air_roam_test does not build with $C"; STATUS=1; continue; fi
  rm -f "$OUT"/air_roam_test*.txt
  if "$OUT/air_roam_test" > "$OUT/air_roam_test-law.txt" && "$OUT/air_roam_test" --source "$SRC" > "$OUT/air_roam_test-source.txt" \
    && { for R in "$ROOT"/Content/Data/AirBattles/{bremen-b17,oahu,midway-fleet}.json "$HERE"/data/{collide/bremen,grand/bremen-48,bremen-b17-1944,bremen-b17-typical,he111-1940,lancaster-1944,lancaster-day,leo-1940,raid-busy,fighters-1942}.json; do
           printf '%s\0%s\0%s\0' --high "$R" "$OUT/air_roam_test--high-$(basename "$R" .json).txt"
         done
         for R in "$ROOT"/Content/Data/AirBattles/{bremen-b17,oahu}.json; do printf '%s\0%s\0%s\0' "" "$R" "$OUT/air_roam_test-$(basename "$R" .json).txt"; done
         R="$HERE"/data/bremen-b17-typical.json; printf '%s\0%s\0%s\0' --mixed "$R" "$OUT/air_roam_test--mixed-$(basename "$R" .json).txt"
       } | xargs -0 -n 3 -P 4 bash -c '"$0" $1 "$2" > "$3"' "$OUT/air_roam_test"; then
    echo "pass: the camera goes about the battle ($C)"
  else
    echo "FAIL: the camera goes about the battle ($C; $OUT/air_roam_test*.txt):"
    grep -h "FAIL" "$OUT"/air_roam_test*.txt || true
    STATUS=1
  fi
done
# ---- The survivors fly home (AIR-SCENE.md item 214, release 2, 26 December 2026; the row flyLastShot; Brian's "i want the air
# battles to be grand and epic feeling"). air_last_test, over every recorded raid played to its end and flown on for a minute and a
# half, once for each side: nobody jumps, fires or is struck down any more, they go on at an aircraft's speed; the last shot begins
# in the first frame, close beside one of them, who stays in the picture as it falls back until those about her are in it; no fast
# turn, nobody near the eye, never in the ground or the cloud; his hand ends it; and the scene's side, read from its source. Four
# raids at a time, under a minute with each compiler (clang++ too where it is). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_last_test.cpp" "$SRC/Battle/AirLastShot.cpp" "$SRC/Battle/AirRoam.cpp" "$SRC/Battle/AirView.cpp" "$SRC/Battle/AirBailFilm.cpp" "$SRC/Battle/AirClashFilm.cpp" "$SRC/Battle/AirCrashFilm.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_last_test" -pthread; then echo "FAIL: air_last_test does not build with $C"; STATUS=1; continue; fi
  rm -f "$OUT"/air_last_test*.txt
  if "$OUT/air_last_test" --source "$SRC" > "$OUT/air_last_test-source.txt" \
    && { for R in "$ROOT"/Content/Data/AirBattles/{bremen-b17,oahu,midway-fleet}.json "$HERE"/data/{collide/bremen,grand/bremen-48,bremen-b17-1944,bremen-b17-typical,he111-1940,lancaster-1944,lancaster-day,leo-1940,raid-busy}.json; do
           printf '%s\0%s\0%s\0' --high "$R" "$OUT/air_last_test--high-$(basename "$R" .json).txt"
         done
         for R in "$ROOT"/Content/Data/AirBattles/{bremen-b17,oahu}.json; do printf '%s\0%s\0%s\0' "" "$R" "$OUT/air_last_test-$(basename "$R" .json).txt"; done
       } | xargs -0 -n 3 -P 4 bash -c '"$0" $1 "$2" > "$3"' "$OUT/air_last_test"; then
    echo "pass: the survivors fly home ($C)"
  else
    echo "FAIL: the survivors fly home ($C; $OUT/air_last_test*.txt):"
    grep -h "FAIL" "$OUT"/air_last_test*.txt || true
    STATUS=1
  fi
done
# ---- Fighters fire on every pass (AIR-SCENE.md item 220, release 2, 26 December 2026; the row flyPassFire; Brian's "make it more
# realistic, and dramatic battles"). air_pass_fire_test, over raids flown with every row as shipped, this one off and on: hardly a
# close pass at a bomber without a round; as many fall, and as many of the battle's hits seen struck; nobody flown through a bomber;
# off, to the byte; and the scene's side, read from its source. Four raids at a time, a minute (clang++ too where it is). Then every check of
# the show over the recordings given with it on beside every row as shipped. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_pass_fire_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/AirVapour.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_pass_fire_test" -pthread; then echo "FAIL: air_pass_fire_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_pass_fire_test" --source "$SRC" "$ROOT/Content/Data/AirBattles/bremen-b17.json" "$HERE"/data/{collide/bremen,grand/bremen-48,bremen-b17-1944,bremen-b17-typical,he111-1940,lancaster-1944,lancaster-day,raid-busy}.json > "$OUT/air_pass_fire_test.txt"; then
    echo "pass: fighters fire on every pass ($C)"
  else
    echo "FAIL: fighters fire on every pass ($C; $OUT/air_pass_fire_test.txt):"
    grep "FAIL" "$OUT/air_pass_fire_test.txt" || true
    STATUS=1
  fi
done
mkdir -p "$OUT/pass-fire"
for F in "$@"; do
  if AIR_SHOW_PASS_FIRE=1 AIR_SHOW_SHIP_STRUCK=1 AIR_SHOW_ENGINE_OUT=1 AIR_SHOW_PRESS_ON=1 AIR_SHOW_GUN_TRUE=1 AIR_SHOW_SHIP_FLAK=1 AIR_SHOW_BOX_APART=1 AIR_SHOW_TIGHT_BOX=1 AIR_SHOW_BOX_CLOSE=1 AIR_SHOW_STRAG_FALL=1 AIR_SHOW_ESCORT_OVER=1 AIR_SHOW_BOMB_RUN=1 AIR_SHOW_FLAK_HITS=1 AIR_SHOW_FALL_LOOKS=1 AIR_SHOW_PILOTS=1 AIR_SHOW_B17_FINE=1 \
       "$OUT/air_show_test" "$F" "$OUT/pass-fire" > "$OUT/pass-fire/$(basename "$F" .json).txt"; then
    echo "pass: with flyPassFire and every row as shipped on, every check of the show over $(basename "$F")"
  else
    echo "FAIL: with flyPassFire and every row as shipped on, the show over $(basename "$F") ($OUT/pass-fire/$(basename "$F" .json).txt):"
    grep "FAIL" "$OUT/pass-fire/$(basename "$F" .json).txt" || true
    STATUS=1
  fi
done
# ---- Vapor off the wingtips (AIR-SCENE.md item 216, release 2, 26 December 2026; the row flyTipVapor; Brian's "make it more
# realistic, and dramatic battles"). air_tips_test: the law (nothing in an ordinary turn; in a hard one two lines from the very
# tips, gone within a second of it; sooner by the clouds; the pull read alike at every frame rate; nothing joined over a cut of the
# clock; never more than there is room for); over every recorded raid, a sight now and then, never off a heavy bomber; and the
# scene's side, read from its source. Four raids at a time, a minute with each compiler (clang++ too where it is). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_tips_test.cpp" "$SRC/Battle/AirTips.cpp" "$SRC/Battle/AirVapour.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_tips_test" -pthread; then echo "FAIL: air_tips_test does not build with $C"; STATUS=1; continue; fi
  rm -f "$OUT"/air_tips_test*.txt
  if "$OUT/air_tips_test" --source "$SRC" > "$OUT/air_tips_test-source.txt" && "$OUT/air_tips_test" > "$OUT/air_tips_test-law.txt" \
    && for R in "$ROOT"/Content/Data/AirBattles/{bremen-b17,oahu,midway-fleet}.json "$HERE"/data/{collide/bremen,grand/bremen-48,bremen-b17-1944,bremen-b17-typical,he111-1940,lancaster-1944,lancaster-day,leo-1940,raid-busy}.json; do
         printf '%s\0%s\0' "$R" "$OUT/air_tips_test-$(basename "$R" .json).txt"
       done | xargs -0 -n 2 -P 4 bash -c '"$0" "$1" > "$2"' "$OUT/air_tips_test"; then
    echo "pass: vapor off the wingtips ($C)"
  else
    echo "FAIL: vapor off the wingtips ($C; $OUT/air_tips_test*.txt):"
    grep -h "FAIL" "$OUT"/air_tips_test*.txt || true
    STATUS=1
  fi
done
# ---- Rough air (AIR-SCENE.md item 211, release 2, 26 December 2026; the row flyRoughAir; Brian's "make it more realistic, and
# dramatic battles"). air_rough_test: the law (the gusts stand in the air, a burst brings up the wing over it, she is fought back
# level, never more of it than there is room for, what is hers stays on her); over every recorded raid, the bombers ride by what
# can be seen, no two are brought nearer than there is room for and nobody jumps; and the scene's side, read from its source. Four
# raids at a time, half a minute with each compiler (clang++ too where it is). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_rough_test.cpp" "$SRC/Battle/AirRough.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_rough_test" -pthread; then echo "FAIL: air_rough_test does not build with $C"; STATUS=1; continue; fi
  rm -f "$OUT"/air_rough_test*.txt
  if "$OUT/air_rough_test" --source "$SRC" > "$OUT/air_rough_test-source.txt" && "$OUT/air_rough_test" > "$OUT/air_rough_test-law.txt" \
    && for R in "$ROOT"/Content/Data/AirBattles/{bremen-b17,oahu,midway-fleet}.json "$HERE"/data/{collide/bremen,grand/bremen-48,bremen-b17-1944,bremen-b17-typical,he111-1940,lancaster-1944,lancaster-day,leo-1940,raid-busy}.json; do
         printf '%s\0%s\0' "$R" "$OUT/air_rough_test-$(basename "$R" .json).txt"
       done | xargs -0 -n 2 -P 4 bash -c '"$0" "$1" > "$2"' "$OUT/air_rough_test"; then
    echo "pass: rough air ($C)"
  else
    echo "FAIL: rough air ($C; $OUT/air_rough_test*.txt):"
    grep -h "FAIL" "$OUT"/air_rough_test*.txt || true
    STATUS=1
  fi
done
# ---- Ships are struck as the bombs land (AIR-SCENE.md item 148, release 2, 24 December 2026; the row flyShipStruck,
# AirShow::Show::SetShipStruck). air_ship_struck_test, over every recorded battle played as the scene plays it with the row
# off and on: each hit of a dive bomber or a level one in the frame its bomb comes down on that ship, the misses clear of every
# hull, every hit and end the battle has and no other; the same with more hits than bombers and with none; off, the show as
# it was; and the scene's side, read from its source. Built and run with clang++ too where it is. Then every check of the
# show over the fleet battles given, with it on beside every row as shipped. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_ship_struck_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_ship_struck_test"; then echo "FAIL: air_ship_struck_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_ship_struck_test" "$ROOT"/Content/Data/AirBattles/{midway-fleet,oahu,bremen-b17}.json "$HERE"/data/fleet-*.json "$HERE"/data/strikes/level-fleet.json > "$OUT/air_ship_struck_test.txt" \
    && "$OUT/air_ship_struck_test" --source "$SRC" >> "$OUT/air_ship_struck_test.txt"; then
    echo "pass: ships are struck as the bombs land ($C)"
  else
    echo "FAIL: ships struck as the bombs land ($C; $OUT/air_ship_struck_test.txt):"
    grep "FAIL" "$OUT/air_ship_struck_test.txt" || true
    STATUS=1
  fi
done
mkdir -p "$OUT/ship-struck"
for F in "$@"; do
  grep -q '"air:ship-hit"' "$F" || continue
  if AIR_SHOW_SHIP_STRUCK=1 AIR_SHOW_GUNS_TURN=1 AIR_SHOW_ENGINE_OUT=1 AIR_SHOW_PRESS_ON=1 AIR_SHOW_GUN_TRUE=1 AIR_SHOW_SHIP_FLAK=1 AIR_SHOW_BOX_APART=1 AIR_SHOW_TIGHT_BOX=1 AIR_SHOW_BOX_CLOSE=1 AIR_SHOW_STRAG_FALL=1 AIR_SHOW_ESCORT_OVER=1 AIR_SHOW_BOMB_RUN=1 AIR_SHOW_FLAK_HITS=1 AIR_SHOW_FALL_LOOKS=1 AIR_SHOW_PILOTS=1 AIR_SHOW_B17_FINE=1 \
       "$OUT/air_show_test" "$F" "$OUT/ship-struck" > "$OUT/ship-struck/$(basename "$F" .json).txt"; then
    echo "pass: with flyShipStruck and every row as shipped on, every check of the show over $(basename "$F")"
  else
    echo "FAIL: with flyShipStruck and every row as shipped on, the show over $(basename "$F") ($OUT/ship-struck/$(basename "$F" .json).txt):"
    grep "FAIL" "$OUT/ship-struck/$(basename "$F" .json).txt" || true
    STATUS=1
  fi
done
# ---- The attacks on ships, filmed, and the torpedoes' tracks on the sea (AIR-SCENE.md item 149, release 2, 24 December 2026;
# Brian's "realistic like I'm watching a World War II movie"; the row flyShipFilm). air_ship_film_test, over every recorded
# battle played as the scene plays it: one torpedo run and a dive or two over a fleet, none over a city; the aircraft and her
# ship in the picture on every frame, nothing in the eye's way, no fast turn, the ship struck while she is watched, and his
# hand ending it; a white track to a ship's side in the moment each torpedo strikes her; and the scene's side, read from its
# source. Built and run with clang++ too where it is (the Mac's compiler, -Wshadow -Werror). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_ship_film_test.cpp" "$SRC/Battle/AirShipFilm.cpp" "$SRC/Battle/AirShore.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_ship_film_test"; then echo "FAIL: air_ship_film_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_ship_film_test" "$ROOT/Content/Effects/battle-fx.json" "$ROOT"/Content/Data/AirBattles/{midway-fleet,oahu,bremen-b17}.json "$HERE"/data/fleet-*.json "$HERE"/data/strikes/{atlantic,level-fleet,taranto}.json > "$OUT/air_ship_film_test.txt" \
    && "$OUT/air_ship_film_test" --source "$SRC" >> "$OUT/air_ship_film_test.txt"; then
    echo "pass: the attacks on ships, filmed, and the torpedoes' tracks ($C)"
  else
    echo "FAIL: the attacks on ships, filmed ($C; $OUT/air_ship_film_test.txt):"
    grep "FAIL" "$OUT/air_ship_film_test.txt" || true
    STATUS=1
  fi
done
# ---- A crew that bails out, filmed (AIR-SCENE.md item 185, release 2, 25 December 2026; the row flyBailFilm; Brian's "make it
# realistic and cinimatic feeling", "remember parachutes"). air_bail_film_test, over every recorded raid, at the rules' height
# and at its real one: one crew a battle at the most, she in the picture and then the man and his canopy, nothing between, no
# jolt and no fast turn, never with the bomb run's eye or just before it, and his hand ending it; and the scene's side, read
# from its source. Built and run with clang++ too where it is (the Mac's compiler, -Wshadow -Werror). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_bail_film_test.cpp" "$SRC/Battle/AirBailFilm.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_bail_film_test"; then echo "FAIL: air_bail_film_test does not build with $C"; STATUS=1; continue; fi
  RAIDS=("$ROOT/Content/Data/AirBattles/bremen-b17.json" "$HERE/data/grand/bremen-48.json" "$HERE"/data/{bail-soon,bremen-b17-1944,bremen-b17-typical,he111-1940,lancaster-1944,lancaster-day,leo-1940,raid-busy}.json)
  if "$OUT/air_bail_film_test" --least 6 "${RAIDS[@]}" "$ROOT/Content/Data/AirBattles/midway-fleet.json" > "$OUT/air_bail_film_test.txt" \
    && "$OUT/air_bail_film_test" --high --least 6 "${RAIDS[@]}" >> "$OUT/air_bail_film_test.txt" \
    && "$OUT/air_bail_film_test" --mixed --least 6 "${RAIDS[@]}" >> "$OUT/air_bail_film_test.txt" \
    && "$OUT/air_bail_film_test" --source "$SRC" >> "$OUT/air_bail_film_test.txt"; then
    echo "pass: a crew that bails out, filmed ($C)"
  else
    echo "FAIL: a crew that bails out, filmed ($C; $OUT/air_bail_film_test.txt):"
    grep "FAIL" "$OUT/air_bail_film_test.txt" || true
    STATUS=1
  fi
done
# ---- The first attack, filmed (AIR-SCENE.md item 201, release 2, 25 December 2026; the row flyClashFilm; Brian's "i want the air
# battles to be grand and epic feeling"). air_clash_film_test, over every recorded raid, at the rules' height and at its real one:
# one film a battle at the most, who it is with large in the picture and whom he goes for in it, no cloud between, no jolt, no
# fast turn, nothing near the eye, never with the bomb run's eye or just before it, and his hand ending it; and the scene's
# side, read from its source. Four raids at a time, about a minute with each compiler (clang++ too where it is). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_clash_film_test.cpp" "$SRC/Battle/AirClashFilm.cpp" "$SRC/Battle/AirBailFilm.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_clash_film_test" -pthread; then echo "FAIL: air_clash_film_test does not build with $C"; STATUS=1; continue; fi
  rm -f "$OUT"/air_clash_film_test*.txt
  if "$OUT/air_clash_film_test" --source "$SRC" > "$OUT/air_clash_film_test-source.txt" \
    && for R in "$ROOT"/Content/Data/AirBattles/{bremen-b17,oahu,midway-fleet}.json "$HERE"/data/{collide/bremen,grand/bremen-48,bremen-b17-1944,bremen-b17-typical,he111-1940,lancaster-1944,lancaster-day,leo-1940,raid-busy,clash/lancaster-hanoi-1943}.json; do
         for H in "" --high; do printf '%s\0%s\0%s\0' "$H" "$R" "$OUT/air_clash_film_test$H-$(basename "$R" .json).txt"; done
       done | xargs -0 -n 3 -P 4 bash -c '"$0" $1 "$2" > "$3"' "$OUT/air_clash_film_test"; then
    echo "pass: the first attack, filmed ($C)"
  else
    echo "FAIL: the first attack, filmed ($C; $OUT/air_clash_film_test*.txt):"
    grep -h "FAIL" "$OUT"/air_clash_film_test*.txt || true
    STATUS=1
  fi
done
# ---- A collision, filmed (AIR-SCENE.md item 202, release 2, 25 December 2026; the row flyCrashFilm; Brian's "use the physics to
# make it realistic"). air_crash_film_test, over the recorded raids with collisions in them (Fortresses, and Wellingtons, filmed from nearer), by several dice, at the rules'
# height and at its real one: one film a battle at the most, she who is struck large in the picture and he who comes down at her in it, what
# is left of her in it after, no cloud between, no jolt, no fast turn, nothing near the eye, his hand ending it, and the same
# strikes with nobody watching; and the scene's side, read from its source. Four at a time (clang++ too where it is). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_crash_film_test.cpp" "$SRC/Battle/AirCrashFilm.cpp" "$SRC/Battle/AirBailFilm.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_crash_film_test" -pthread; then echo "FAIL: air_crash_film_test does not build with $C"; STATUS=1; continue; fi
  rm -f "$OUT"/air_crash_film_test*.txt
  if "$OUT/air_crash_film_test" --source "$SRC" > "$OUT/air_crash_film_test-source.txt" \
    && for D in 0 1 2 3; do
         for H in "" --high; do printf '%s\0%s\0%s\0%s\0' "$H" "$D" "$HERE/data/collide/bremen.json" "$OUT/air_crash_film_test$H-$D.txt"; done
         printf '%s\0%s\0%s\0%s\0' "" "$D" "$HERE/data/collide/wellington-1942.json" "$OUT/air_crash_film_test-wellington-$D.txt"
       done | xargs -0 -n 4 -P 4 bash -c '"$0" $1 --seed "$2" --least 1 "$3" > "$4"' "$OUT/air_crash_film_test"; then
    echo "pass: a collision, filmed ($C)"
  else
    echo "FAIL: a collision, filmed ($C; $OUT/air_crash_film_test*.txt):"
    grep -h "FAIL" "$OUT"/air_crash_film_test*.txt || true
    STATUS=1
  fi
done
# ---- The three films of a moment on together (AIR-SCENE.md items 185, 201 and 202, release 2, 26 December 2026; the rows flyBailFilm,
# flyClashFilm and flyCrashFilm). air_films_together_test, over every recorded raid, at the rules' height and at its real one: never
# two at once nor one with the bomb run's eye, each once a battle, and none that is filmed alone lost to the other two. Four raids at
# a time, about a minute with each compiler (clang++ too where it is). ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_films_together_test.cpp" "$SRC/Battle/AirBailFilm.cpp" "$SRC/Battle/AirClashFilm.cpp" "$SRC/Battle/AirCrashFilm.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_films_together_test" -pthread; then echo "FAIL: air_films_together_test does not build with $C"; STATUS=1; continue; fi
  rm -f "$OUT"/air_films_together_test*.txt
  if for R in "$ROOT"/Content/Data/AirBattles/{bremen-b17,oahu,midway-fleet}.json "$HERE"/data/{collide/bremen,grand/bremen-48,bremen-b17-1944,bremen-b17-typical,he111-1940,lancaster-1944,lancaster-day,leo-1940,raid-busy}.json; do
       for H in "" --high; do printf '%s\0%s\0%s\0' "$H" "$R" "$OUT/air_films_together_test$H-$(basename "$R" .json).txt"; done
     done | xargs -0 -n 3 -P 4 bash -c '"$0" $1 "$2" > "$3"' "$OUT/air_films_together_test"; then
    echo "pass: the three films of a moment together ($C)"
  else
    echo "FAIL: the three films of a moment together ($C; $OUT/air_films_together_test*.txt):"
    grep -h "FAIL" "$OUT"/air_films_together_test*.txt || true
    STATUS=1
  fi
done
# ---- Staying with a ship (AIR-SCENE.md item 158, release 2, 24 December 2026; the row flyLockOn). air_ship_stay_test: a click
# on or near a ship takes that ship; and for every ship of every recorded fleet, from the strategy camera's heights, the eye is
# down to her in a few seconds, never in the sea, a hull or her smoke, with her side to it, and clear of her turned all round;
# from one ship to the next; and the scene's side, read from its source. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_ship_stay_test.cpp" "$SRC/Battle/AirShipStay.cpp" "$SRC/Battle/FreeEye.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Battle/LandJson.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_ship_stay_test"; then echo "FAIL: air_ship_stay_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_ship_stay_test" "$ROOT"/Content/Data/AirBattles/{midway-fleet,oahu,bremen-b17}.json "$HERE"/data/fleet-*.json > "$OUT/air_ship_stay_test.txt" \
    && "$OUT/air_ship_stay_test" --source "$SRC" >> "$OUT/air_ship_stay_test.txt"; then
    echo "pass: staying with a ship ($C)"
  else
    echo "FAIL: staying with a ship ($C; $OUT/air_ship_stay_test.txt):"
    grep "FAIL" "$OUT/air_ship_stay_test.txt" || true
    STATUS=1
  fi
done
# ---- The breaking waves under an air battle (AIR-SCENE.md item 159, release 2, 24 December 2026). air_caps_test: M_StageSea's
# whitecaps worked out over 300 m of open sea, as the sea was made and as an air battle has it: fewer great white places, many
# more small ones, torn, and some thousandths of the sea foam; and the scene's side, read from its source and the material's
# (Tools/build_content.py). A few seconds. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_caps_test.cpp" "$SRC/Battle/SeaFace.cpp" "$SRC/Battle/FleetSwell.cpp" -lpthread \
    -o "$OUT/air_caps_test"; then echo "FAIL: air_caps_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_caps_test" "$OUT/air_caps.ppm" > "$OUT/air_caps_test.txt" \
    && "$OUT/air_caps_test" --source "$SRC" >> "$OUT/air_caps_test.txt"; then
    echo "pass: the breaking waves under an air battle ($C)"
  else
    echo "FAIL: the breaking waves under an air battle ($C; $OUT/air_caps_test.txt):"
    grep "FAIL" "$OUT/air_caps_test.txt" || true
    STATUS=1
  fi
done
# ---- The sun on the sea under an air battle (AIR-SCENE.md item 167, release 2, 24 December 2026). air_shine_test: how much
# M_StageSea's water leans and how rough it is, as the sea was made and as an air battle has it, against a real sea's slopes
# (Cox and Munk); how much of the sun's patch is burnt white; and the scene's side, read from its source and the material's
# (Tools/build_content.py). Under a second. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/air_shine_test.cpp" \
    -o "$OUT/air_shine_test"; then echo "FAIL: air_shine_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_shine_test" --source "$SRC" > "$OUT/air_shine_test.txt"; then
    echo "pass: the sun on the sea under an air battle ($C)"
  else
    echo "FAIL: the sun on the sea under an air battle ($C; $OUT/air_shine_test.txt):"
    grep "FAIL" "$OUT/air_shine_test.txt" || true
    STATUS=1
  fi
done
# ---- A target on land at a winter noon (AIR-SCENE.md item 168, release 2, 24 December 2026). air_noon_ground_test: the light the
# flat country gets from a sun 4 to 90 degrees up; the scraps of cloud in the break over the target, rags and no longer balls of
# cotton, over 40 skies; the small clouds at sea, domed and on no plate, over 20 (item 194); a deck's hills and valleys, thick and thin, over 36
# (item 197), and the same past the drawn tiles over 8 (item 198); and the scene's side, read from its source. A few seconds. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" "$HERE/air_noon_ground_test.cpp" \
    "$SRC/Battle/AirSky.cpp" "$SRC/Effects/TheaterFxCore.cpp" -o "$OUT/air_noon_ground_test"; then
    echo "FAIL: air_noon_ground_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_noon_ground_test" --source "$SRC" > "$OUT/air_noon_ground_test.txt"; then
    echo "pass: a target on land at a winter noon ($C)"
  else
    echo "FAIL: a target on land at a winter noon ($C; $OUT/air_noon_ground_test.txt):"
    grep "FAIL" "$OUT/air_noon_ground_test.txt" || true
    STATUS=1
  fi
done
# ---- What a struck ship shows (AIR-SCENE.md items 160 to 162, release 2, 24 December 2026; the rows splashfilm and airfire).
# air_struck_test: the effects kit with the air battle's overlays: the filmed columns of water, seen from kilometres off and gone
# in a minute; a ship's fire that breaks out where she was hit and runs along her, nothing of it where it has not come to; the
# ball of fire of a bomb on a deck and of burning petrol; all as it was without them; and the scene's side, read from its source.
# About 8 seconds. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_struck_test.cpp" "$SRC/Effects/TheaterFxCore.cpp" "$SRC/Battle/LandJson.cpp" \
    -o "$OUT/air_struck_test"; then echo "FAIL: air_struck_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_struck_test" "$ROOT" > "$OUT/air_struck_test.txt"; then
    echo "pass: what a struck ship shows ($C)"
  else
    echo "FAIL: what a struck ship shows ($C; $OUT/air_struck_test.txt):"
    grep "FAIL" "$OUT/air_struck_test.txt" || true
    STATUS=1
  fi
done
# ---- The water the ships make under an air battle (AIR-SCENE.md item 196, release 2, 25 December 2026). air_wakes_test: a ship's way
# and her wake (AirWakes.h), how she loses them, the recorded fleet at Midway with its foam on it, and the scene's side, read from
# its source. It runs in a second; built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_wakes_test.cpp" "$SRC/Battle/AirWakes.cpp" "$SRC/Battle/SeaFoam.cpp" "$SRC/Battle/FleetWake.cpp" \
    "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_wakes_test"; then echo "FAIL: air_wakes_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_wakes_test" "$ROOT/Content/Data/AirBattles/midway-fleet.json" > "$OUT/air_wakes_test.txt" \
    && "$OUT/air_wakes_test" --source "$SRC" >> "$OUT/air_wakes_test.txt"; then
    echo "pass: the water the ships make under an air battle ($C)"
  else
    echo "FAIL: the water the ships make under an air battle ($C; $OUT/air_wakes_test.txt):"
    grep "FAIL" "$OUT/air_wakes_test.txt" || true
    STATUS=1
  fi
done

# ---- A ship that is struck in an air battle (AIR-SCENE.md item 171, release 2, 25 December 2026). air_ship_rock_test: how she
# heels, pitches and shudders, by her own weight (ShipRock.h); the deck, planks and plates torn off her, up over her masts and
# down into the sea; every other burst as it was, to the byte; and the scene's side, read from its source. About 20 seconds. Built
# and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_ship_rock_test.cpp" "$SRC/Effects/TheaterFxCore.cpp" "$SRC/Battle/LandJson.cpp" \
    -o "$OUT/air_ship_rock_test"; then echo "FAIL: air_ship_rock_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_ship_rock_test" "$ROOT/Content/Effects" > "$OUT/air_ship_rock_test.txt" \
    && "$OUT/air_ship_rock_test" --source "$SRC" >> "$OUT/air_ship_rock_test.txt"; then
    echo "pass: a ship that is struck in an air battle ($C)"
  else
    echo "FAIL: a ship that is struck in an air battle ($C; $OUT/air_ship_rock_test.txt):"
    grep "FAIL" "$OUT/air_ship_rock_test.txt" || true
    STATUS=1
  fi
done
# ---- The high bombers' trails and the height a raid is drawn at (AIR-SCENE.md items 181 and 182, release 2, 25 December 2026;
# the rows flyGrandTrails and flyHighRaid; Brian: "how about vapor trails for bombers at high levels"). air_vapour_test: what a
# trail does behind made-up aircraft, its sheet and its chip's text, the heights; every recording flown as each of the three
# kinds of raid and without; the scene's side, read from its source. About 40 seconds. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" -I"$HERE" \
    "$HERE/air_vapour_test.cpp" "$SRC/Battle/AirVapour.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_vapour_test" -pthread; then echo "FAIL: air_vapour_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_vapour_test" --laws > "$OUT/air_vapour_test.txt" \
    && "$OUT/air_vapour_test" "$HERE/data/grand/bremen-48.json" "$ROOT"/Content/Data/AirBattles/*.json "$HERE/data/bremen-b17-1944.json" "$HERE/data/lancaster-day.json" "$HERE/data/he111-1940.json" "$HERE/data/fleet-us-1944.json" >> "$OUT/air_vapour_test.txt" \
    && "$OUT/air_vapour_test" --source "$ROOT" >> "$OUT/air_vapour_test.txt"; then
    echo "pass: the high bombers' trails, at the height they flew ($C)"
  else
    echo "FAIL: the high bombers' trails ($C; $OUT/air_vapour_test.txt):"
    grep "FAIL" "$OUT/air_vapour_test.txt" || true
    STATUS=1
  fi
done
# ---- The big shots a raid opens with (AIR-SCENE.md item 183, release 2, 25 December 2026; the row flyGrandOpen; Brian: "i want
# the air battles to be grand and epic feeling", "why is the bomber movie showing only a few bombers?"). air_grand_test, over
# every recorded raid's opening: every one of its bombers in the picture as the first shot ends, begun close beside one of them,
# even all the way; the second from under them; the shots after them as they were; raids too small for it; and the scene's side,
# read from its source. About 5 seconds. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_grand_test.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
    -o "$OUT/air_grand_test" -pthread; then echo "FAIL: air_grand_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_grand_test" "$HERE/data/grand/bremen-48.json" "$ROOT"/Content/Data/AirBattles/*.json "$HERE"/data/*.json > "$OUT/air_grand_test.txt" \
    && "$OUT/air_grand_test" --source "$SRC" >> "$OUT/air_grand_test.txt"; then
    echo "pass: the big shots a raid opens with ($C)"
  else
    echo "FAIL: the big shots a raid opens with ($C; $OUT/air_grand_test.txt):"
    grep "FAIL" "$OUT/air_grand_test.txt" || true
    STATUS=1
  fi
done
# ---- One going down that hits another (AIR-SCENE.md item 199, release 2, 25 December 2026; the row flyCrashes; Brian: "if a
# plane is spiring out of of formation and going down it can hit and take down another plane", "have the other planes aware and
# try to avoid if possible"). air_collide_test, over a raid whose rules had the switch on: every bomber struck is seen to be, the
# others get out of the way as heavy bombers can, two bombers are thrown well clear of each other and their tearing is told, and
# with the row off none of it; the scene's side, read from its source; and air_box_apart_test with the row on: nobody else comes
# near. About 50 seconds. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  OK=1
  for T in air_collide_test air_box_apart_test; do
    $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
      "$HERE/$T.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirHudWords.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" \
      -o "$OUT/$T.collide" -pthread || { echo "FAIL: $T does not build with $C"; OK=0; }
  done
  if [ "$OK" = 0 ]; then STATUS=1; continue; fi
  # (by other dice too, 15: there a bomber comes down on a wing and a fighter goes into the middle of one)
  if "$OUT/air_collide_test.collide" "$HERE/data/collide/bremen.json" > "$OUT/air_collide_test.txt" && "$OUT/air_collide_test.collide" --source "$SRC" >> "$OUT/air_collide_test.txt" \
    && AIR_COLLIDE_SEED=15 AIR_COLLIDE_ONLY=1 "$OUT/air_collide_test.collide" "$HERE/data/collide/bremen.json" >> "$OUT/air_collide_test.txt" \
    && AIR_APART_CRASH=1 AIR_APART_MODELS="$ROOT/Content/Models" "$OUT/air_box_apart_test.collide" "$HERE/data/collide/bremen.json" mac >> "$OUT/air_collide_test.txt"; then
    echo "pass: one going down that hits another ($C)"
  else
    echo "FAIL: one going down that hits another ($C; $OUT/air_collide_test.txt):"
    grep "FAIL" "$OUT/air_collide_test.txt" || true
    STATUS=1
  fi
done
# ---- A raid by night that the player flies himself (AIR-SCENE.md item 200, release 2, 25 December 2026; the row flyNight; the
# idea "Fly the night raid"). air_night_test: the stream, the circle for the green flares, the corkscrew and the bombs on the
# flares, in a recorded raid of Lancasters; the searchlights that find a bomber and keep her, the flares, the fire bombs, the
# guns and the photographs' flashes; the same twice, and whatever the clock does; the orders' words; and the scene's side, read
# from its source. About a minute, on four cores. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_night_test.cpp" "$SRC/Battle/AirNight.cpp" "$SRC/Battle/AirDesk.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" "$SRC/Battle/LandJson.cpp" \
    -o "$OUT/air_night_test" -pthread; then echo "FAIL: air_night_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_night_test" "$HERE/data/night-bremen.json" > "$OUT/air_night_test.txt" \
    && "$OUT/air_night_test" --source "$ROOT" >> "$OUT/air_night_test.txt"; then
    echo "pass: a raid by night that he flies himself ($C)"
  else
    echo "FAIL: a raid by night that he flies himself ($C; $OUT/air_night_test.txt):"
    grep "FAIL" "$OUT/air_night_test.txt" || true
    STATUS=1
  fi
done
# ---- A strike on ships in a harbour that has no stage (AIR-SCENE.md item 219, release 2, 26 December 2026; the row flyShips;
# Brian: "i want every air battle playable"). air_harbor_test, over a recorded raid on Taranto: the country cut along its shore,
# the quay a wall and the rest a beach, every ship afloat and clear of the works, the painted town behind the quay, rails, wagons
# and goods on it, and the torpedo planes in over the breakwater to let go in the harbour's own water; and the scene's side, read
# from its source. About 10 seconds. Built and run with clang++ too where it is. ----
for C in "$CXX" clang++; do
  command -v "$C" > /dev/null 2>&1 || continue
  if ! $C ${AIR_SHOW_FLAGS:-} -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -I"$SRC" \
    "$HERE/air_harbor_test.cpp" "$SRC/Battle/AirShore.cpp" "$SRC/Battle/AirLand.cpp" "$SRC/Battle/AirLandClimate.cpp" "$SRC/Battle/AirShow.cpp" "$SRC/Battle/AirShowTroops.cpp" "$SRC/Battle/AirMarks.cpp" "$SRC/Battle/ShipGuns.cpp" "$SRC/Battle/AirSky.cpp" "$SRC/Battle/AirFeed.cpp" "$SRC/Battle/AirGround.cpp" "$SRC/Effects/TheaterFxCore.cpp" "$SRC/Battle/LandJson.cpp" \
    -o "$OUT/air_harbor_test" -pthread; then echo "FAIL: air_harbor_test does not build with $C"; STATUS=1; continue; fi
  if "$OUT/air_harbor_test" "$HERE"/data/strikes/{taranto,atlantic}.json "$HERE/data/bremen-b17-1944.json" "$ROOT/Content/Data/AirGround/towns.json" > "$OUT/air_harbor_test.txt" \
    && "$OUT/air_harbor_test" --source "$SRC" >> "$OUT/air_harbor_test.txt"; then
    echo "pass: a strike on ships in a harbour ($C)"
  else
    echo "FAIL: a strike on ships in a harbour ($C; $OUT/air_harbor_test.txt):"
    grep "FAIL" "$OUT/air_harbor_test.txt" || true
    STATUS=1
  fi
done
echo "tracks in $OUT"
exit $STATUS
