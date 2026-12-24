#!/bin/bash
# nor-storm-test.sh: what the short stutters of the live Normandy battle are. For any Mac session after the update of
# 23 December: no commit, no rebuild, nothing of the game switched on or kept, no picture of it for anybody.
# It flies the night's own Normandy run (timed.sh ... -TheaterLandLive=normandy-1944, 6.7 minutes) eleven times, most
# wanted first, so the list can be cut from the end; about 85 minutes in all with the waits, 30 for the first four.
# IT NEEDS A WARM MAC: fly it straight after other battle runs, with no rest before it or between its runs.
#
# What is known (the Mac's nights of 23 and 24 December, eleven runs; the reader norstorm.py prints it for any log):
#   - A stutter: for a quarter of a second to a second the chip's time of a frame climbs from 17 ms to 50, 100, 150 and
#     falls again, the game thread quick (5 to 10 ms), nothing made. 3 to 32 of them in a warm run, the picture slow
#     for 2 to 12 s of its 370; they come in rows 4.0 to 4.6 s apart, mostly 105 to 180 s into the run and again
#     around 260 to 320 s, and they go on at the same beat after the fight has ended and its clock stands.
#   - The one run that began on a cool Mac (nor-1-new, 24 December) has none, no long frame with the chip over 17 ms
#     in those stretches, and it is the same battle seen from the same places (the lens lines of the logs agree).
#   - They are not where the chip is busiest: the battle's end (24 ms a frame) has none; Vinnitsa's fight at the same
#     heat (20 ms a frame all through) has next to none. The map's step runs of 23 December had the same beat after a jump.
#   - tc.Speed.KeepShade and TornShade (in since 23 December) changed nothing: 23 December 3 to 31 a run, 24 December
#     10 to 32 in the three warm runs.
#   - A warm Mac slows this battle in two forms that come to the same rate (5 s windows, 45 to 265 s of the run,
#     where the cool run makes 59.5 a second with the chip at 14 ms): evenly (49 to 54 a second, chip 17 to 20 ms,
#     hardly a frame over 33.4 ms logged), or in pulses (58 to 60 a second with the chip at 14 ms between two
#     stutters, by the log's frame numbers, and 48 to 50 over a window that holds one). 23 December's runs are
#     mostly the even form between their stutters; 24 December's nor-3 and nor-4 mostly the pulsed one.
#     Read as one brake (not proven): warm, the chip gets 70 to 85% of its full work, as a lower steady pace or as
#     full pace with a one-second brake every 4.3 s. Then a steady cap (nstorm-pace, nstorm-cap45) trades the
#     stutter for an even pace, and only less work a frame (nstorm-size) brings 60 back.
#   - Not the rules' helper process (Prokhorovka's recorded battle has the stutters with the helper idle; Vinnitsa
#     has the busiest helper and next to none). The engine's coarsening of the shadow maps by their pool reads no
#     heat or frame time, and no run logged the pool as overflowing.
#   - Found 24 December 12:41Z in nor-looks.log (Normandy with four settings in turns of 3.5 s): between 135 and 235 s
#     six of fifteen turns of the game as built hold a stutter and none of the ten of the smaller picture (by itself or
#     with the lean set); and every one begins 2.4 to 3.5 s after its setting took over, never sooner. Four and a half
#     seconds apart in a run as built, about three after a step up in the load: so a brake on load does, and no job of the
#     game's keeps to those turns. One run, few stutters: nstorm-turns repeats it with turns long enough to hold a row.
# So no moment of the battle starts them; it takes a warm Mac and something about the picture of those stretches.
#
#   nstorm-warm      the game as built: warms the Mac, and is read like the others
#   nstorm-turns     inside one battle, so at one heat: the game as built, the picture at 85 hundredths and a cap of 45
#                    frames a second in turns of 11 s (each long enough for two or three stutters of a row). THE ONE THAT
#                    SAYS WHAT CURES THEM: norstorm.py prints the stutters a minute under each
#   nstorm-count     as built with Unreal's CSV profile of the first 10,000 frames (to about 200 s, the first row of
#                    stutters): the chip's passes and the shadow maps' counts of every frame. THE ONE THAT DECIDES:
#                    inside a stutter, do all passes grow alike, or which one?  (its frame rates are not readings)
#   nstorm-shipped   tc.Speed.Size=2: the picture's size switch as it ships in this update (row picturesize; 1 works only
#                    from the Play icon, 2 in a test run too), its aim the 50 frames a second it comes with: how much of
#                    the stutter is gone in the game as Brian now has it?
#                    (Replayed in the cloud on 24 December's frames: at that aim the switch steps down at the first
#                    stutter of each warm run, 100 to 135 s in, is at its least size 5 to 9 s later and stays small through nearly all of
#                    the rows; in the cool run it moves only for the battle's heavy end, at 275 s.)
#   nstorm-pace      tc.Speed.Pace=1: the game's own switch as it would be shipped (50 frames a second while the Mac
#                    says moderate heat, 45 at heavy, lifted on trial as it cools). THE ONE BRIAN WOULD BE ASKED
#                    ABOUT: does a chip with a third of every frame to rest still stutter, and does the Mac then
#                    stay under heavy heat? Its log's "Speed: the pace" lines tell each step.
#   nstorm-cap45     tc.Speed.FrameCap=45 from the first frame: the same rest whatever the Mac says
#   nstorm-size      tc.Speed.Size=2,tc.Speed.SizeAim=60: the game's own picture-size switch asked to hold the
#                    screen's 60 (it draws up to 15 hundredths smaller each way while the chip is the reason for
#                    missed frames): does a chip with less to draw at full pace still stutter?
#   nstorm-base      as built
#   nstorm-noshadow  ShowFlag.DynamicShadows=0: no shadows at all
#   nstorm-pool      r.Shadow.Virtual.DynamicRes.MaxPagePoolLoadFactor=0: the shadow maps never coarsen and refine
#                    themselves by how full their pool is
#   nstorm-cap30     held to 30 frames a second: the chip rests nearly half the time
# What the answers would mean:
#   the chip itself runs slower for a moment when warm (heat, power, or another program's drawing): in nstorm-count
#     every pass grows by the frame's own factor (stormbill.py says so under each storm); cap30 has none, pace and
#     cap45 fewer or none; pool is as base; noshadow may still have them if its chip is still near 17 ms a frame. Then there is no
#     fault in the game to mend, and the cure is a chip that is not flat out when warm (tc.Speed.Pace or tc.Speed.Size,
#     both off as built): cap45's line then says what a steady 45 would look like in numbers.
#   the shadow maps are drawn again in waves: nstorm-count names the shadow passes and its VSM counts jump inside each
#     storm; noshadow has none; pool has none if the waves are the pool's own coarsening; cap45 and cap30 have them
#     still, as many FRAMES apart as base.
#   another pass: nstorm-count names it.
# A run that met no heat above 0 proves nothing (its line gives the heat levels met); fly it again later in the session.
# Disk: each run's stills are deleted here once it has ended (nobody needs them); the CSV is some 10 to 15 MB. Left in
# ~/Claude Game/tonight/speed/norstorm/ (or the session's own folder), where the speed thread reads it.
. "${LIB:-$HOME/Claude Game/tonight/tool/night-lib.sh}"
O="$D/speed/norstorm"; mkdir -p "$O"
BILL="$(dirname "$0")/norstorm.py"; [ -e "$BILL" ] || BILL="$D/tool/norstorm.py"
CSVBILL="$(dirname "$0")/stormbill.py"; [ -e "$CSVBILL" ] || CSVBILL="$D/tool/stormbill.py"
[ -e "$BILL" ] || { echo "no norstorm.py beside this script or in $D/tool"; exit 1; }
# one timed launch with the words of the night's own Normandy runs; $2 the settings (- = the game as built)
# (until 24 December the men dressed in cloth were lost in half the battles, when Unreal cleared out as the field opened: night-speed.sh says how. A game without the
# mend is flown with that clear-out not asked for, tc.Speed.TidyAside 0, and every run says which men it drew)
KEEP=""; grep -q "held from here on" "$P/Source/TheaterCommand/Battle/LandCloth.cpp" 2>/dev/null || KEEP="tc.Speed.TidyAside=0"
nor() { local n="$1" s="$2" c; shift 2; [ "$s" = - ] && s=""; [ -n "$KEEP" ] && s="${s:+$s,}$KEEP"
  if [ -n "$s" ]; then "$D/tool/timed.sh" "$n" 660 take -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}" "-TheaterSet=$s" "$@"; else "$D/tool/timed.sh" "$n" 660 take -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}" "$@"; fi; c=$?
  [ -e "$D/logs/$n.log" ] || return 1; cp "$D/logs/$n.log" "$O/"
  case "$n" in nstorm-*) [ -d "$D/shots/$n" ] && rm -rf "$D/shots/$n";; esac
  grep -E "names no console variable" "$D/logs/$n.log" | clean | cut -c1-200
  if grep -q "the men dressed in cloth: .* parts made now" "$D/logs/$n.log"; then echo "    $n: the men dressed in cloth, as they should be"; else echo "    $n: THE MEN WERE DRAWN UNDRESSED: not to be set beside a run that has them dressed"; fi
  python3 -I "$BILL" "$O/$n.log" | cut -c1-320; return $c; }
# the same with Unreal's CSV profile from the launch (a profile is written only once its frames are reached: a warm run
# has some 9,800 frames by its 200th second and 19,700 in all; the header row of the .csv stands at its END)
G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=10000)
M="rhi.Metal.SampleComputeEncoderTimings=1,rhi.Metal.SampleBlitEncoderTimings=1,r.ProfileGPU.ShowUI=0"
count() { local n="$1" s="$2" f; [ "$s" = - ] && s=""; touch "$O/$n.began"; nor "$n" "$M${s:+,$s}" "${G[@]}"
  f=$(find "$P/Saved/Profiling/CSV" "$HOME/Library/Application Support/Epic/UnrealEngine/5.8/Saved/Profiling/CSV" -name "Profile*.csv" -newer "$O/$n.began" 2>/dev/null | sort | tail -1)
  if [ -z "$f" ]; then echo "    $n: NO CSV FILE"; return 1; fi
  mv "$f" "$O/$n.csv"; echo "    $n: $(wc -l < "$O/$n.csv") rows; $(grep -a 'GPU/' "$O/$n.csv" | tail -1 | tr ',' '\n' | grep -c '^GPU/') passes and $(grep -a 'VSM/' "$O/$n.csv" | tail -1 | tr ',' '\n' | grep -c '^VSM/') shadow counts a frame"
  [ -e "$CSVBILL" ] && python3 -I "$CSVBILL" "$O/$n.csv" -x 2.0 | cut -c1-200 | head -150 > "$O/$n.bill.txt" && sed -n '1,2p' "$O/$n.bill.txt" && grep -c '=>' "$O/$n.bill.txt" | sed 's/^/    verdicts written: /'; return 0; }
# (names given on the command line: those launches and no others, "bash nor-storm-test.sh nstorm-turns nstorm-count"; none given: all, as ever)
ONLY="$*"; pick() { [ -z "$ONLY" ] && { once "$@"; return; }; case " $ONLY " in *" $1 "*) once "$@";; esac; }
pick nstorm-warm nor nstorm-warm -
pick nstorm-turns nor nstorm-turns - "-TheaterLookTime=base|size85:r.ScreenPercentage=64|cap45:tc.Speed.FrameCap=45" -TheaterLookTimeSettle=1 -TheaterLookTimeMeasure=10
pick nstorm-count count nstorm-count -
pick nstorm-shipped nor nstorm-shipped "tc.Speed.Size=2"
pick nstorm-size nor nstorm-size "tc.Speed.Size=2,tc.Speed.SizeAim=60"
pick nstorm-pace nor nstorm-pace "tc.Speed.Pace=1"
pick nstorm-base nor nstorm-base -
pick nstorm-noshadow nor nstorm-noshadow "ShowFlag.DynamicShadows=0"
pick nstorm-pool nor nstorm-pool "r.Shadow.Virtual.DynamicRes.MaxPagePoolLoadFactor=0"
pick nstorm-cap45 nor nstorm-cap45 "tc.Speed.FrameCap=45"
pick nstorm-cap30 nor nstorm-cap30 "tc.Speed.FrameCap=30"
part "nor-storm-test done"; F=(); for n in warm turns count shipped size pace base noshadow pool cap45 cap30; do [ -e "$O/nstorm-$n.log" ] && F+=("$O/nstorm-$n.log"); done
[ ${#F[@]} -gt 1 ] && python3 -I "$BILL" "${F[@]}" | sed -n '/^Side by side/,$p' | cut -c1-320
[ -e "$O/nstorm-count.bill.txt" ] && grep -E "^frames |=>" "$O/nstorm-count.bill.txt" | cut -c1-260 | head -40
[ -e "$O/nstorm-pace.log" ] && grep -E "Speed: the pace" "$O/nstorm-pace.log" | clean | cut -c1-240 | head -30
for n in shipped size; do [ -e "$O/nstorm-$n.log" ] && echo "nstorm-$n:" && grep -E "Speed: the picture is drawn at" "$O/nstorm-$n.log" | clean | cut -c1-240 | head -30; done
ls -la "$O" | cut -c1-160
