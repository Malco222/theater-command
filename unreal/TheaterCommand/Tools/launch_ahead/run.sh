#!/bin/bash
# tc.Speed.AssetsAhead (LaunchAhead.cpp): the game's own file, built on hand-written stand-ins and asked in every way a
# launch can ask it. It proves the switch's own part: nothing is asked of the engine as it comes, in the editor or in a
# tool; with it on the search is begun once, aside, and waited for once at the engine's last step. What the engine then
# does with a search begun early only a launch on the Mac can tell (HANDOVER: /mnt/project-files/code-waste/).
#   Tools/launch_ahead/run.sh            (about five seconds)
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
S="$HERE/../../Source/TheaterCommand"
OUT="${OUT:-/tmp/launch_ahead}"
CXX="${CXX:-g++}"
mkdir -p "$OUT"
"$CXX" -std=c++20 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -I"$HERE/shim" -I"$S" "$S/LaunchAhead.cpp" "$HERE/launch_proof.cpp" -o "${OUT:?}/launch_proof" || { echo "BROKEN: it does not build"; exit 2; }

Faults=0; Runs=0
# name | what is set | what must be told
ask() {
	local Name="$1" Want="$2"; shift 2
	local Got; Got="$(env "$@" "${OUT:?}/launch_proof" 2> "${OUT:?}/$Name.log")" || { echo "BROKEN  $Name: the program ended badly"; Faults=$((Faults + 1)); return; }
	Runs=$((Runs + 1))
	if [ "$Got" = "$Want" ]; then echo "as it should  $Name"; else echo "FAULT  $Name: told '$Got', should be '$Want'"; Faults=$((Faults + 1)); fi
}
NOTHING="| bound 0 | "
BEGUN="search:aside | bound 1 | wait "
ask as-it-comes            "$NOTHING" LINE="-game -windowed"
ask ship-list-on           "$BEGUN"   HELD=1 LINE="-game"
ask launch-word-on         "$BEGUN"   LINE="-game -TheaterSet=tc.Speed.RiversNear=1,tc.Speed.AssetsAhead=1,tc.Speed.GroundAhead=1 -windowed"
ask launch-word-capitals   "$BEGUN"   LINE="-game -theaterset=TC.SPEED.ASSETSAHEAD=1"
ask launch-word-off-wins   "$NOTHING" HELD=1 LINE="-game -TheaterSet=tc.Speed.AssetsAhead=0"
ask last-word-counts-off   "$NOTHING" LINE="-game -TheaterSet=tc.Speed.AssetsAhead=1,tc.Speed.AssetsAhead=0"
ask last-word-counts-on    "$BEGUN"   LINE="-game -TheaterSet=tc.Speed.AssetsAhead=0,tc.Speed.AssetsAhead=1"
ask other-switches-only    "$NOTHING" LINE="-game -TheaterSet=tc.Speed.GroundAhead=1,tc.Speed.AssetsAheadToo=1"
ask second-word-not-read   "$NOTHING" LINE="-game -TheaterSet=tc.Speed.GroundAhead=1 tc.Speed.AssetsAhead=1"
ask in-the-editor          "$NOTHING" HELD=1 GAME=0 LINE=""
ask in-a-tool              "$NOTHING" HELD=1 TOOL=1 LINE="-game -run=cook"
ask no-list-yet            "$NOTHING" HELD=1 THERE=0 LINE="-game"
ask engine-began-already   "$NOTHING" HELD=1 BEGUN=1 LINE="-game"
ask asked-twice            "$BEGUN"   HELD=1 TWICE=1 LINE="-game"
# (what the log says in the three kinds of launch)
grep -q "is begun as the game starts (tc.Speed.AssetsAhead); the call took" "${OUT:?}/ship-list-on.log" || { echo "FAULT  the log of a launch with it on lacks its first line"; Faults=$((Faults + 1)); }
grep -q "ms were left to wait for there" "${OUT:?}/ship-list-on.log" || { echo "FAULT  the log of a launch with it on lacks its last line"; Faults=$((Faults + 1)); }
[ -s "${OUT:?}/as-it-comes.log" ] && { echo "FAULT  a launch as it comes writes a line"; Faults=$((Faults + 1)); }
grep -q "had been begun already" "${OUT:?}/asked-twice.log" && { echo "FAULT  asked twice, the second asking went as far as the engine's list"; Faults=$((Faults + 1)); }
grep -q "had been begun already" "${OUT:?}/engine-began-already.log" || { echo "FAULT  the log does not say that the engine had begun"; Faults=$((Faults + 1)); }
grep -q "has no list of assets yet" "${OUT:?}/no-list-yet.log" || { echo "FAULT  the log does not say that there is no list yet"; Faults=$((Faults + 1)); }
echo "$Runs launches asked, $Faults faults"
[ "$Faults" = 0 ] && echo PASS || { echo FAIL; exit 1; }
