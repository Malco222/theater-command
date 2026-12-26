#!/bin/bash
# tc.Speed.RulesAhead (Rules/RulesHost.cpp, Campaign/CampaignSession.cpp): the rules' helper started and told its book
# before the campaign table is built, where the game waited for the book once the table stood.
#
# What is proved here, without Unreal: that the helper the game ends up with has been told, line for line and in the
# same order, what the helper of a start without the switch is told, and answers the same; that this holds whatever
# happens between the two halves (the table lays a console variable, lays another map than foreseen, the player's
# notes change, the helper is ended, the book is torn); and that as it comes (0) nothing at all is done or written.
#
# How: the game's own Rules/RulesHost.cpp and LaunchAhead.cpp, and the start of the rules cut out of the game's own
# Campaign/CampaignSession.cpp (cut.py), are built on hand-written stand-ins (shim/) and talk down real pipes to a real
# helper process, jsc_stand_in.cjs: Node standing in for the Mac's JavaScript shell, running the game's own doorway and
# writing down every line it is told. Each kind of launch is started three ways: as the start was before the switch,
# with the switch at 0, and with it on. The three must be told the same and answer the same. (The start as it was:
# today's PrepareWith with its three lines put back, so that the proof stays whole on a tree where other work has
# added to the start since; BEFORE=<commit> takes it out of git instead, which on the branch the switch was written
# on, with BEFORE=4bd265d1c, shows that nothing else of the start was touched.)
#
# What it cannot prove: how long the Mac's own shell takes over the book beside a table being built, and so what the
# switch is worth there (HANDOVER: /mnt/project-files/code-waste/). Here the real book takes Node about half a second.
#
#   Tools/rules_ahead/run.sh              (about a minute)
#   BEFORE=<commit> Tools/rules_ahead/run.sh    the start as that commit has it (one from before the switch)
#   OUT=<folder>                          where it works (as it comes: /tmp/rules_ahead)
# Needs g++ (C++20), node and python3; with BEFORE=<commit>, git with that commit in it.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
GAME="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$GAME/../.." && pwd)"
S="$GAME/Source/TheaterCommand"
OUT="${OUT:-/tmp/rules_ahead}"
CXX="${CXX:-g++}"
BEFORE="${BEFORE:-self}"
mkdir -p "${OUT:?}/cut" "${OUT:?}/runs"
rm -rf "${OUT:?}/runs"/* "${OUT:?}/host"
# (a copy of its own: the helpers this run leaves are counted at the end by its name, and Tools/continue_ahead runs the
# same stand-in, at the same time where both tests run)
cp "$HERE/jsc_stand_in.cjs" "${OUT:?}/jsc_stand_in.cjs"
export RULES_PROOF_JSC="${OUT:?}/jsc_stand_in.cjs"

# ---- the pieces of the game, today's and as they were
python3 "$HERE/cut.py" "$S" "${OUT:?}/cut" || { echo "BROKEN: the game's sources could not be cut"; exit 2; }
if [ "$BEFORE" = self ]; then
	python3 "$HERE/cut.py" --self "$S/Campaign/CampaignSession.cpp" "${OUT:?}/cut" || { echo "BROKEN: PrepareWith is no longer Prepare as it was on another host"; exit 2; }
else
	git -C "$REPO" show "$BEFORE:unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignSession.cpp" > "${OUT:?}/session_before.cpp" 2> /dev/null \
		|| { echo "BROKEN: git has no commit $BEFORE to take the session as it was from (BEFORE=<commit>)"; exit 2; }
	python3 "$HERE/cut.py" --before "${OUT:?}/session_before.cpp" "${OUT:?}/cut" || { echo "BROKEN: the session as it was could not be cut"; exit 2; }
fi
# (PrepareWith is Prepare as it was but for three lines: its name, the host it starts on, the map it is told)
Changed="$(diff <(sed -n '/^bool FCampaignSession::PrepareWith/,$p' "${OUT:?}/cut/cut_session_start.inc") "${OUT:?}/cut/cut_before_start.inc" | grep -c '^<')"
FLAGS="-std=c++20 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -DPLATFORM_MAC=1 -I$HERE/shim -I$S -I${OUT:?}/cut"
"$CXX" $FLAGS "$S/Rules/RulesHost.cpp" "$HERE/shim/shim.cpp" "$HERE/host_proof.cpp" -o "${OUT:?}/host_proof" || { echo "BROKEN: the host's proof does not build"; exit 2; }
"$CXX" $FLAGS "$S/Rules/RulesHost.cpp" "$S/LaunchAhead.cpp" "$HERE/shim/shim.cpp" "$HERE/session_proof.cpp" -o "${OUT:?}/session_now" || { echo "BROKEN: the session's proof does not build"; exit 2; }
"$CXX" $FLAGS -DBEFORE "$S/Rules/RulesHost.cpp" "$S/LaunchAhead.cpp" "$HERE/shim/shim.cpp" "$HERE/session_proof.cpp" -o "${OUT:?}/session_before" || { echo "BROKEN: the session as it was does not build"; exit 2; }

Faults=0; Checks=0
good() { Checks=$((Checks + 1)); echo "as it should  $1"; }
bad() { Checks=$((Checks + 1)); Faults=$((Faults + 1)); echo "FAULT  $1"; }
[ "$Changed" = 3 ] && good "the-start-itself-differs-in-three-lines (set against: $BEFORE)" || bad "the-start-itself: $Changed lines of PrepareWith differ from Prepare as it was ($BEFORE), not 3"

# ---- 1. the host's half
mkdir -p "${OUT:?}/host/heard"
"${OUT:?}/host_proof" "${OUT:?}/host" > "${OUT:?}/host.out" 2> "${OUT:?}/host.log"; HostEnd=$?
sed 's/^/  /' "${OUT:?}/host.out"
HostAsked="$(grep -c '^as it should' "${OUT:?}/host.out")"
[ "$HostEnd" = 0 ] && [ "$HostAsked" -ge 30 ] && good "the-host ($HostAsked things asked)" || bad "the-host: it ended $HostEnd with $HostAsked things as they should be"
# (what the book says while it is read ahead reaches the game's log when its answer is taken: once for every reading)
Hellos="$(grep -c '^Rules: hello from the book' "${OUT:?}/host.log")"; Readings="$(cat "${OUT:?}"/host/heard/*.heard | grep -c '^L".*/book.js"')"
[ "$Hellos" -ge 5 ] && [ "$Hellos" -le "$Readings" ] && good "the-books-own-words-reach-the-log ($Hellos of $Readings readings; the others were ended first)" || bad "the-books-own-words: $Hellos in the log for $Readings readings"

# ---- 2. the session's half: three folders that stand for the game's own
Small="${OUT:?}/game_small"; Torn="${OUT:?}/game_torn"; StandIn="${OUT:?}/game_standin"; Real="${OUT:?}/game_real"
mkdir -p "$Small/Content/Rules" "$Torn/Content/Rules" "$StandIn/Content/Rules" "$Real/Content"
cat > "$Small/Content/Rules/campaign-rules.js" <<'BOOK'
// A small book for Tools/rules_ahead/run.sh: its answers show everything it was told before it was read, and the notes.
var TC = { kept: null,
  notebook: function (book) { TC.kept = book; return { book: book }; },
  starts: function () {
    var seen = {};
    ['TC_FAR', 'TC_HOME_FRONT', 'TC_BUILD_DOOR', 'TC_HOLD_ORDER', 'TC_BARGAINS', 'TC_LEGIONS', 'TC_NICKNAMES', 'TC_COLUMNS', 'TC_MARKED', 'TC_READY_DEMO', 'TC_LORRYSHIFT', 'TC_WAGONS', 'TC_DUMPS']
      .forEach(function (name) { if (typeof globalThis[name] !== 'undefined') seen[name] = globalThis[name]; });
    return { seen: seen, notes: TC.kept };
  } };
BOOK
printf 'var TC = {};\nthrow new Error("the book is torn");\n' > "$Torn/Content/Rules/campaign-rules.js"
cp "$GAME/Content/Rules/stand-in-rules.js" "$StandIn/Content/Rules/"
ln -sfn "$GAME/Content/Rules" "$Real/Content/Rules"
LongNotes="{\"on\":true,\"done\":[\"$(head -c 9000 /dev/zero | tr '\0' 'n')\"]}"

# One kind of launch, three ways. name | what the switch should have done | the launch (NAME=value ...)
#   NOTHING   nothing begun, not a line written      KEPT     begun ahead and taken
#   THROWN:<words>  begun ahead and not used, saying <words>; begun again as before
#   NOTBEGUN:<words>  asked for and nothing begun, saying <words>     DROPPED  begun ahead, never wanted, ended
#   then, optional: the number of helpers ever begun with the switch on
launch() {
	local Name="$1" Want="$2" Ever="$3"; shift 3
	local Dir="${OUT:?}/runs/$Name"; mkdir -p "$Dir/before" "$Dir/off" "$Dir/on"
	local -a Now=("$@") Off=() Was=()
	local Each
	for Each in "$@"; do
		Off+=("${Each//tc.Speed.RulesAhead=1/tc.Speed.RulesAhead=0}")
		# (the sources as they were have no such variable: the ship list's word for it is left out, a launch word stays)
		case "$Each" in HELD=*) Each="$(printf '%s' "$Each" | sed -E 's/tc\.Speed\.RulesAhead=[01],?//; s/,$//')";; esac
		Was+=("$Each")
	done
	local Way
	for Way in before off on; do
		local -a Env; local Program="${OUT:?}/session_now"
		case "$Way" in before) Env=("${Was[@]}"); Program="${OUT:?}/session_before";; off) Env=("${Off[@]}");; on) Env=("${Now[@]}");; esac
		: > "$Dir/$Way.answers"
		env GAME="$Small" REPO="$REPO" ASK=starts RULES_PROOF_HEARD="$Dir/$Way" ANSWERS="$Dir/$Way.answers" "${Env[@]}" "$Program" > "$Dir/$Way.out" 2> "$Dir/$Way.log" \
			|| { bad "$Name ($Way): the program ended badly: $(tail -2 "$Dir/$Way.log" | tr '\n' ' ')"; return; }
		local Final; Final="$(sed -E 's/.* final=([0-9]+).*/\1/' "$Dir/$Way.out")"
		if [ -f "$Dir/$Way/$Final.heard" ]; then cp "$Dir/$Way/$Final.heard" "$Dir/$Way.heard"; else : > "$Dir/$Way.heard"; fi
		sed -E 's/ prepare_ms=[0-9]+//; s/ helpers_ever=[0-9]+//; s/ final=[0-9]+//; s/ dropped=[0-9]+//' "$Dir/$Way.out" > "$Dir/$Way.said"
		sed -E 's/helper process [0-9]+/helper process N/' "$Dir/$Way.log" > "$Dir/$Way.lines"
	done
	local Why=""
	# as it comes: the same as before the switch, to the log's last line
	cmp -s "$Dir/before.said" "$Dir/off.said" || Why="$Why; at 0 it ends otherwise than before ($(cat "$Dir/off.said") against $(cat "$Dir/before.said"))"
	cmp -s "$Dir/before.heard" "$Dir/off.heard" || Why="$Why; at 0 the helper is told otherwise than before"
	cmp -s "$Dir/before.answers" "$Dir/off.answers" || Why="$Why; at 0 the rules answer otherwise than before"
	cmp -s "$Dir/before.lines" "$Dir/off.lines" || Why="$Why; at 0 the log reads otherwise than before"
	[ "$(sed -E 's/.* helpers_ever=([0-9]+).*/\1/' "$Dir/before.out")" = "$(sed -E 's/.* helpers_ever=([0-9]+).*/\1/' "$Dir/off.out")" ] || Why="$Why; at 0 another number of helpers than before"
	# switched on: the same end, the same told, the same answered
	cmp -s "$Dir/before.said" "$Dir/on.said" || Why="$Why; switched on it ends otherwise ($(cat "$Dir/on.said") against $(cat "$Dir/before.said"))"
	cmp -s "$Dir/before.heard" "$Dir/on.heard" || Why="$Why; switched on the helper is told otherwise: $(diff "$Dir/before.heard" "$Dir/on.heard" | head -4 | cut -c1-120 | tr '\n' ' ')"
	cmp -s "$Dir/before.answers" "$Dir/on.answers" || Why="$Why; switched on the rules answer otherwise"
	grep -q "helpers_running=0 " "$Dir/on.out" || Why="$Why; a helper was left running"
	# (but for its own lines the log is the same; a helper begun twice says so twice)
	local Ahead; Ahead="$(grep -c '^Rules ahead:' "$Dir/on.log")"
	case "$Want" in
		NOTHING) [ "$Ahead" = 0 ] && cmp -s "$Dir/before.lines" "$Dir/on.lines" || Why="$Why; it should have done nothing and wrote: $(grep '^Rules ahead:' "$Dir/on.log" | head -2 | tr '\n' ' ')";;
		KEPT) grep -q "^Rules ahead: the rules are begun before the table is built and not waited for (tc.Speed.RulesAhead): lines told [0-9]*;" "$Dir/on.log" && grep -q "^Rules ahead: taken .* letter for letter (lines [0-9]*), and [0-9]* ms were left to wait" "$Dir/on.log" && ! grep -q "is not used" "$Dir/on.log" \
			|| Why="$Why; it should have been begun and taken: $(grep '^Rules ahead:' "$Dir/on.log" | tr '\n' ' ')";;
		THROWN:*) grep -q "^Rules ahead: what was begun before the table is not used (.*${Want#THROWN:}.*). The rules are begun again from nothing, as before." "$Dir/on.log" && ! grep -q "^Rules ahead: taken" "$Dir/on.log" \
			|| Why="$Why; it should have been thrown away saying '${Want#THROWN:}': $(grep '^Rules ahead:' "$Dir/on.log" | tr '\n' ' ')";;
		NOTBEGUN:*) grep -q "^Rules ahead: .*${Want#NOTBEGUN:}" "$Dir/on.log" && ! grep -q "^Rules ahead: the rules are begun" "$Dir/on.log" \
			|| Why="$Why; nothing should have been begun, saying '${Want#NOTBEGUN:}': $(grep '^Rules ahead:' "$Dir/on.log" | tr '\n' ' ')";;
		DROPPED) grep -q "^Rules ahead: what was begun was not wanted" "$Dir/on.log" || Why="$Why; it should have been ended unwanted: $(grep '^Rules ahead:' "$Dir/on.log" | tr '\n' ' ')";;
	esac
	if [ -n "$Ever" ]; then
		[ "$(sed -E 's/.* helpers_ever=([0-9]+).*/\1/' "$Dir/on.out")" = "$Ever" ] || Why="$Why; $(sed -E 's/.* helpers_ever=([0-9]+).*/\1/' "$Dir/on.out") helpers were begun, not $Ever"
	fi
	[ -z "$Why" ] && good "$Name" || bad "$Name${Why}"
}
ON="HELD=tc.Speed.RulesAhead=1"
launch as-it-comes               NOTHING 1 "LINE=-game -windowed"
launch ship-list-on              KEPT 1    "$ON" "LINE=-game -windowed"
launch launch-word-on            KEPT 1    "LINE=-game -TheaterSet=tc.Speed.RiversNear=1,tc.Speed.RulesAhead=1 -windowed"
launch launch-word-off-wins      NOTHING 1 "$ON" "LINE=-game -TheaterSet=tc.Speed.RulesAhead=0"
launch europe-alone              KEPT 1    "$ON" "LINE=-game" LAYS=europe
launch americas                  KEPT 1    "$ON" "LINE=-game -TheaterWorld" WISH=wide LAYS=americas
launch whole-world               KEPT 1    "$ON" "LINE=-game -TheaterWorld" "WISH=wide whole" HASWHOLE=1 LAYS=whole
launch whole-world-no-word       KEPT 1    "$ON" "LINE=-game" WISH=whole HASWHOLE=1 LAYS=whole
launch whole-wished-no-chart     KEPT 1    "$ON" "LINE=-game -TheaterWorld" "WISH=wide whole stagefar" HASWHOLE=0 LAYS=americas
launch stage-far-switched-off    KEPT 1    "$ON" "LINE=-game -TheaterWorld" "WISH=wide stagefar" HASWHOLE=1 LAYS=americas
launch map-not-as-foreseen       "THROWN:told otherwise than ahead: line 1 of the 3" 2 "$ON" "LINE=-game -TheaterWorld" "WISH=wide whole" HASWHOLE=1 LAYS=americas
launch rows-of-the-ship-list     KEPT 1    "HELD=tc.Speed.RulesAhead=1,tc.UI.BuildDoor=1,tc.UI.HoldOrder=1,tc.UI.HomeFront=1" "LINE=-game"
launch rows-by-launch-word       KEPT 1    "$ON" "LINE=-game -TheaterHomeFront -TheaterHoldOrder -TheaterBuildDoor"
launch laid-by-the-table         "THROWN:release 2 the home front: told otherwise than ahead: line 1 of the 2" 2 "$ON" "LINE=-game" LATER=tc.UI.BuildDoor=1
launch taken-back-by-the-table   "THROWN:told otherwise than ahead: line 1 of the 4" 2 "HELD=tc.Speed.RulesAhead=1,tc.UI.BuildDoor=1" "LINE=-game" LATER=tc.UI.BuildDoor=0
launch development-words         KEPT 1    "$ON" "LINE=-game -TheaterR2Deals -TheaterR2Names -TheaterR2Columns -TheaterR2Marked -TheaterR2Ready -TheaterR2Supply" "WISH=wide whole" HASWHOLE=1 LAYS=whole
launch notes-kept                KEPT 1    "$ON" "LINE=-game" 'NOTEBOOK={"on":true,"done":["first","second"]}'
launch notes-changed-meanwhile   "THROWN:notebook: told otherwise than ahead: line 2 of the 2 told then was not this one" 2 "$ON" "LINE=-game" 'NOTEBOOK={"on":true}' 'NOTEBOOK_LATER={"on":false}'
launch notes-too-long            KEPT 1    "$ON" "LINE=-game" "NOTEBOOK=$LongNotes"
launch helper-ended-meanwhile    "THROWN:the helper begun ahead has ended since" 2 "$ON" "LINE=-game" KILL=1
launch book-torn                 "THROWN:campaign-rules.js: Error: the book is torn" 2 "$ON" "LINE=-game" "GAME=$Torn"
launch no-real-book              "NOTBEGUN:nothing could be told without waiting" 2 "$ON" "LINE=-game" "GAME=$StandIn"
launch rules-inside-the-game     NOTHING 0 "$ON" "LINE=-game -TheaterRulesInside"
launch no-shell-for-a-helper     "NOTBEGUN:the rules have no helper here" 0 "$ON" "LINE=-game" RULES_PROOF_JSC=
launch no-table-stood            DROPPED 1 "$ON" "LINE=-game" NOTABLE=1
launch game-mode-twice           KEPT 2    "$ON" "LINE=-game" TWICE=1
launch prepared-again            KEPT 2    "$ON" "LINE=-game" AGAIN=1
grep -q "^Rules ahead: what was begun was not wanted" "${OUT:?}/runs/game-mode-twice/on.log" && good "game-mode-twice: the first one begun is ended" || bad "game-mode-twice: the first one begun is not said to be ended"
grep -q '"TC_FAR":1' "${OUT:?}/runs/whole-world/on.answers" && grep -q '"TC_FAR":0' "${OUT:?}/runs/stage-far-switched-off/on.answers" && ! grep -q 'TC_FAR' "${OUT:?}/runs/europe-alone/on.answers" \
	&& good "the-map-told-is-the-map-laid" || bad "the-map-told: the small book was not told the far side as the table laid it"
grep -q '"TC_HOME_FRONT":1,"TC_BUILD_DOOR":1,"TC_HOLD_ORDER":1' "${OUT:?}/runs/rows-of-the-ship-list/on.answers" && good "the-rows-reach-the-book" || bad "the-rows: $(cat "${OUT:?}/runs/rows-of-the-ship-list/on.answers")"
grep -q "lines told 1;" "${OUT:?}/runs/notes-too-long/on.log" && grep -q "lines told 2;" "${OUT:?}/runs/notes-kept/on.log" && grep -q "nnnnnnnn" "${OUT:?}/runs/notes-too-long/on.answers" && good "long-notes-asked-when-wanted" || bad "long-notes: $(grep '^Rules ahead' "${OUT:?}/runs/notes-too-long/on.log" | tr '\n' ' ')"

# ---- 3. the real book: the same answers, and the wait gone where the table takes longer than the book
launch real-book-whole-world     KEPT 1    "$ON" "LINE=-game -TheaterWorld" "WISH=wide whole" HASWHOLE=1 LAYS=whole "GAME=$Real" TABLE_MS=1500 "ASK=starts;grand	[1,0];grand	[17,3]"
launch real-book-europe          KEPT 1    "$ON" "LINE=-game" LAYS=europe "GAME=$Real" TABLE_MS=1500 "ASK=starts;grand	[1,0]"
launch real-book-no-time         KEPT 1    "$ON" "LINE=-game -TheaterWorld" "WISH=wide whole" HASWHOLE=1 LAYS=whole "GAME=$Real" TABLE_MS=0 "ASK=starts"
ms() { sed -E 's/.* prepare_ms=([0-9]+).*/\1/' "${OUT:?}/runs/$1.out"; }
WasMs="$(ms real-book-whole-world/before)"; OffMs="$(ms real-book-whole-world/off)"; OnMs="$(ms real-book-whole-world/on)"; RushMs="$(ms real-book-no-time/on)"; RushWas="$(ms real-book-no-time/before)"
TableMs=1500
if [ "$OnMs" -ge $((WasMs / 5)) ]; then
	# (a machine busy with other things reads the book slower than that table stands: once more, with a table that
	# takes three times what the book just took)
	TableMs=$((WasMs * 3 + 1000))
	launch real-book-long-table      KEPT 1    "$ON" "LINE=-game -TheaterWorld" "WISH=wide whole" HASWHOLE=1 LAYS=whole "GAME=$Real" "TABLE_MS=$TableMs" "ASK=starts"
	WasMs="$(ms real-book-long-table/before)"; OffMs="$(ms real-book-long-table/off)"; OnMs="$(ms real-book-long-table/on)"
fi
Bytes="$(wc -c < "${OUT:?}/runs/real-book-whole-world/on.answers")"
echo "  the real book ($(wc -c < "$GAME/Content/Rules/campaign-rules.js") bytes), the whole world, $Bytes bytes of answers the same three ways"
echo "  the game stands for the rules: $WasMs ms before the switch, $OffMs ms with it at 0, $OnMs ms with it on beside a table of $TableMs ms"
echo "  with no table at all between the two halves: $RushMs ms with it on, $RushWas ms before ($(grep -o '[0-9]* ms were left to wait' "${OUT:?}/runs/real-book-no-time/on.log"))"
[ "$Bytes" -gt 5000 ] && good "real-book-answers-are-answers" || bad "real-book: only $Bytes bytes of answers"
[ "$OnMs" -lt $((WasMs / 5)) ] && good "real-book-wait-gone ($OnMs ms for $WasMs)" || bad "real-book-wait: $OnMs ms with the switch on, $WasMs before"
[ "$RushMs" -lt $((RushWas * 3 + 500)) ] && good "real-book-never-longer ($RushMs ms for $RushWas with no table between)" || bad "real-book-never-longer: $RushMs ms with the switch on and no table between, $RushWas before"

Left="$(pgrep -f "${OUT:?}/jsc_stand_in.cjs" | wc -l)"
[ "$Left" = 0 ] && good "no-helper-left-running" || bad "no-helper-left: $Left of the proof's helpers still run"
echo "$Checks checks, $Faults faults"
[ "$Faults" = 0 ] && echo PASS || { echo FAIL; exit 1; }
