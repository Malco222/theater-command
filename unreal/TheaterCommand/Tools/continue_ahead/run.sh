#!/bin/bash
# tc.Speed.ContinueAhead (Campaign/CampaignSession.cpp, CampaignGameMode.cpp, CampaignPlayerController.cpp,
# Rules/RulesHost.cpp): the saved campaign told to the rules while the opening screen is looked at, where CONTINUE
# stood still while they read it.
#
# What is proved here, without Unreal: that the rules are told, line for line and in the same order, what a CONTINUE
# without the switch tells them, and that the game takes from them, to the byte, the picture it took before; that
# wherever anything came between (the rules told something else, another war wanted, the file changed, the helper
# ended, a new war begun instead) what was told ahead is thrown away and everything is asked as it always was, and
# the war that is then played answers the same to the byte, its saved text and its picture among it; and that as it
# comes (0) nothing at all is done.
#
# How: the game's own lines (cut.py: the saved war's reading, everything the war told ahead is made of, CONTINUE in the
# game mode, the controller's asking for it; Tools/rules_ahead/cut.py: the start of the rules) are built with the
# game's own Rules/RulesHost.cpp on hand-written stand-ins and talk down real pipes to a real helper process: Node
# standing in for the Mac's JavaScript shell (Tools/rules_ahead/jsc_stand_in.cjs), running the game's own doorway and
# the real book, and writing down every line it is told. Each sitting at the opening screen is played twice, with the
# switch at 0 and with it on (and a third time as the game was before the switch, with BEFORE=<commit>). What the
# helpers heard and what the rules answered afterwards are set against each other.
#
# What it cannot prove: what the Mac's own shell takes over a saved war, and so what the switch is worth there (in the
# Mac's logs of 24 December the game stood 0.1 to 0.5 s over it; HANDOVER: /mnt/project-files/code-waste/), and that
# the game's thread stays smooth while a second thread talks to the helper.
#
#   Tools/continue_ahead/run.sh           (about two minutes on four cores; half as long again with BEFORE)
#   BEFORE=<commit> ...                   the game as that commit has it too (one from before the switch: 627c228ed)
#   OUT=<folder>                          where it works (as it comes: /tmp/continue_ahead)
#   JOBS=<n>                              how many sittings are played at a time (as it comes: a core each, four at most)
# Needs g++ (C++20), node and python3; with BEFORE=<commit>, git with that commit in it.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
GAME="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$GAME/../.." && pwd)"
S="$GAME/Source/TheaterCommand"
AHEAD="$GAME/Tools/rules_ahead"
OUT="${OUT:-/tmp/continue_ahead}"
CXX="${CXX:-g++}"
BEFORE="${BEFORE:-}"
mkdir -p "${OUT:?}/cut" "${OUT:?}/runs" "${OUT:?}/saves"
rm -rf "${OUT:?}/runs"/* "${OUT:?}/cut_before" "${OUT:?}/before"
# (a copy of its own: the helpers this run leaves are counted at the end by its name)
cp "$AHEAD/jsc_stand_in.cjs" "${OUT:?}/jsc_stand_in.cjs"
export RULES_PROOF_JSC="${OUT:?}/jsc_stand_in.cjs"

# ---- the pieces of the game
python3 "$AHEAD/cut.py" "$S" "${OUT:?}/cut" && python3 "$HERE/cut.py" "$S" "${OUT:?}/cut" || { echo "BROKEN: the game's sources could not be cut"; exit 2; }
FLAGS="-std=c++20 -O1 -Wall -Wextra -Werror -funsigned-char -fsanitize=address,undefined -pthread -DPLATFORM_MAC=1 -I$HERE -I$AHEAD/shim"
"$CXX" $FLAGS "-I$S" "-I${OUT:?}/cut" "$S/Rules/RulesHost.cpp" "$S/LaunchAhead.cpp" "$AHEAD/shim/shim.cpp" "$HERE/proof.cpp" -o "${OUT:?}/proof_now" || { echo "BROKEN: the proof does not build"; exit 2; }
Ways="off on"
if [ -n "$BEFORE" ]; then
	# (the five files the pieces come out of, as that commit has them; the start of the rules is today's in both)
	Was="${OUT:?}/before/Source/TheaterCommand"
	mkdir -p "$Was/Campaign" "$Was/Rules" "${OUT:?}/cut_before"
	for File in Campaign/CampaignSession.cpp Campaign/CampaignGameMode.cpp Campaign/CampaignView.h Rules/RulesHost.cpp Rules/RulesHost.h; do
		git -C "$REPO" show "$BEFORE:unreal/TheaterCommand/Source/TheaterCommand/$File" > "$Was/$File" 2> /dev/null \
			|| { echo "BROKEN: git has no commit $BEFORE to take the game as it was from (BEFORE=<commit>)"; exit 2; }
	done
	cp "${OUT:?}/cut"/cut_chart_choice.inc "${OUT:?}/cut"/cut_chart_foreseen.inc "${OUT:?}/cut"/cut_session_names.inc "${OUT:?}/cut"/cut_session_start.inc "${OUT:?}/cut_before/"
	python3 "$HERE/cut.py" --before "$Was" "${OUT:?}/cut_before" || { echo "BROKEN: the game as it was could not be cut"; exit 2; }
	"$CXX" $FLAGS -DBEFORE "-I$Was" "-I$S" "-I${OUT:?}/cut_before" "$Was/Rules/RulesHost.cpp" "$S/LaunchAhead.cpp" "$AHEAD/shim/shim.cpp" "$HERE/proof.cpp" -o "${OUT:?}/proof_before" || { echo "BROKEN: the game as it was does not build"; exit 2; }
	Ways="before off on"
fi

Faults=0; Checks=0
good() { Checks=$((Checks + 1)); echo "as it should  $1"; }
bad() { Checks=$((Checks + 1)); Faults=$((Faults + 1)); echo "FAULT  $1"; }

# ---- the game's folder, the ship list's campaign rules as the installed game switches them on, and saved wars
Real="${OUT:?}/game_real"; StandIn="${OUT:?}/game_standin"
mkdir -p "$Real/Content" "$StandIn/Content/Rules"
ln -sfn "$GAME/Content/Rules" "$Real/Content/Rules"
cp "$GAME/Content/Rules/stand-in-rules.js" "$StandIn/Content/Rules/"
SHIP="$(python3 - "$S/Release2Ship.cpp" <<'LIST'
import json, re, sys
rows = re.findall(r'\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)', open(sys.argv[1], encoding='utf-8').read())
print(json.dumps([words for _, words, ships in rows if ships == 'true'], separators=(',', ':')))
LIST
)"
Rows="$(printf '%s' "$SHIP" | tr ',' '\n' | wc -l)"
[ "$Rows" -ge 50 ] && good "the-ship-list-read ($Rows campaign rules on, as the installed game sets them in every war)" || bad "the-ship-list: only $Rows campaign rules read out of Release2Ship.cpp"
Auto="${OUT:?}/saves/usa-1942-03-landings-on.json"; Other="${OUT:?}/saves/chn-1942-03-alone.json"
for Each in "$Auto" "$Other"; do
	gunzip -c "$GAME/Tools/pacific_run/saves/$(basename "$Each").gz" > "$Each" || { echo "BROKEN: no saved war $(basename "$Each").gz in Tools/pacific_run/saves"; exit 2; }
done
printf 'this is no saved war' > "${OUT:?}/saves/torn.json"
: > "${OUT:?}/saves/empty.json"
WHOLE=("LINE=-game -TheaterWorld" "WISH=wide whole" HASWHOLE=1 LAYS=whole)
AMERICAS=("LINE=-game -TheaterWorld" WISH=wide HASWHOLE=1 LAYS=americas)
EUROPE=("LINE=-game" LAYS=europe)

# One sitting, each way. name | what the switch should have done | the save CONTINUE is offered | the sitting (NAME=value ...)
#   NOTHING        nothing told ahead, not a line written
#   TAKEN          which map and the war itself told ahead, and both answers taken by CONTINUE
#   MAPTAKEN       only which map told ahead, and taken; the war read by CONTINUE itself
#   NOTLAID        the same, the war not read ahead because CONTINUE would not lay it on this table
#   EITHER         TAKEN or MAPTAKEN, as the machine's speed has it
#   THROWN:<n>:<words>   told ahead and not used, saying <words>; the helper heard <n> lines more than without the switch
play() {
	local Name="$1" Want="$2" Save="$3"; shift 3
	local Dir="${OUT:?}/runs/$Name"; mkdir -p "$Dir"
	local Way Each
	for Way in $Ways; do
		local -a Env=(); local Program="${OUT:?}/proof_now"
		for Each in "$@"; do
			[ "$Way" = on ] || Each="$(printf '%s' "$Each" | sed -E 's/tc\.Speed\.ContinueAhead=[0-9]/tc.Speed.ContinueAhead=0/')"
			Env+=("$Each")
		done
		[ "$Way" = before ] && Program="${OUT:?}/proof_before"
		mkdir -p "$Dir/$Way"
		if [ -n "$Save" ]; then cp "$Save" "$Dir/$Way/campaign.json"; fi
		env GAME="$Real" REPO="$REPO" SHIP="$SHIP" SAVE="$Dir/$Way/campaign.json" RULES_PROOF_HEARD="$Dir/$Way" ANSWERS="$Dir/$Way.answers" "${Env[@]}" "$Program" > "$Dir/$Way.out" 2> "$Dir/$Way.log" \
			|| { bad "$Name ($Way): the program ended badly: $(tail -2 "$Dir/$Way.log" | cut -c1-300 | tr '\n' ' ')"; return; }
		local Final; Final="$(sed -E 's/.* final=([0-9]+).*/\1/' "$Dir/$Way.out")"
		if [ -f "$Dir/$Way/$Final.heard" ]; then mv "$Dir/$Way/$Final.heard" "$Dir/$Way.heard"; else : > "$Dir/$Way.heard"; fi
		sed -E 's/ continue_ms=.*//' "$Dir/$Way.out" > "$Dir/$Way.said"
		# (the folder each way works in is its own; a helper's number too)
		sed -E "s/helper process [0-9]+/helper process N/; s#$Dir/$Way/#SAVED/#g" "$Dir/$Way.log" > "$Dir/$Way.lines"
		sed -E "s#$Dir/$Way/#SAVED/#g" "$Dir/$Way.heard" > "$Dir/$Way.told"
		rm -f "$Dir/$Way.heard"
	done
	local Why=""
	if [ -n "$BEFORE" ]; then
		# as it comes: the same as before the switch, to the log's last line
		cmp -s "$Dir/before.said" "$Dir/off.said" || Why="$Why; at 0 it ends otherwise than before ($(cat "$Dir/off.said") against $(cat "$Dir/before.said"))"
		cmp -s "$Dir/before.told" "$Dir/off.told" || Why="$Why; at 0 the helper is told otherwise than before"
		cmp -s "$Dir/before.answers" "$Dir/off.answers" || Why="$Why; at 0 the rules answer otherwise than before"
		cmp -s "$Dir/before.lines" "$Dir/off.lines" || Why="$Why; at 0 the log reads otherwise than before"
	fi
	grep -q "^Continue ahead:" "$Dir/off.log" && Why="$Why; at 0 it wrote: $(grep '^Continue ahead:' "$Dir/off.log" | head -1)"
	grep -q " threads=0 " "$Dir/off.out" || Why="$Why; at 0 a thread was begun"
	# switched on: the same end, the same answered, and but for its own lines the same log
	cmp -s "$Dir/off.said" "$Dir/on.said" || Why="$Why; switched on it ends otherwise ($(cat "$Dir/on.said") against $(cat "$Dir/off.said"))"
	cmp -s "$Dir/off.answers" "$Dir/on.answers" || Why="$Why; switched on the rules answer otherwise afterwards"
	grep -v "^Continue ahead:" "$Dir/on.lines" | cmp -s - "$Dir/off.lines" || Why="$Why; switched on the log reads otherwise beyond its own lines: $(grep -v '^Continue ahead:' "$Dir/on.lines" | diff - "$Dir/off.lines" | head -3 | cut -c1-200 | tr '\n' ' ')"
	grep -q " kept=0 " "$Dir/on.out" || Why="$Why; something told ahead was still kept at the end"
	local Threads; Threads="$(sed -E 's/.* threads=([0-9]+) .*/\1/' "$Dir/on.out")"
	local Same=1; cmp -s "$Dir/off.told" "$Dir/on.told" || Same=0
	local Said; Said="$(grep '^Continue ahead:' "$Dir/on.log" | cut -c1-220 | tr '\n' ' ')"
	local Whole=0 Map=0 Unused=0
	grep -q "^Continue ahead: taken .* s after it was begun; the rules had said which map in [0-9]* ms and read the war in [0-9]* ms while the opening screen was looked at, and [0-9]* ms were left to wait for them" "$Dir/on.log" && Whole=1
	grep -q "^Continue ahead: which map the saved war was saved on is taken (asked in [0-9]* ms, [0-9]* ms left to wait); the war itself was not read ahead and is read now, as before" "$Dir/on.log" && Map=1
	grep -q "^Continue ahead: what the rules were told ahead is not used" "$Dir/on.log" && Unused=1
	case "$Want" in
		NOTHING) [ -z "$Said" ] && [ "$Threads" = 0 ] && [ "$Same" = 1 ] || Why="$Why; it should have done nothing ($Threads threads): $Said";;
		TAKEN) [ "$Whole$Map$Unused" = 100 ] && [ "$Threads" = 2 ] && [ "$Same" = 1 ] || Why="$Why; both should have been told ahead and taken (told the same: $Same, $Threads threads): $Said";;
		MAPTAKEN) [ "$Whole$Map$Unused" = 010 ] && [ "$Threads" = 1 ] && [ "$Same" = 1 ] || Why="$Why; which map should have been told ahead and taken (told the same: $Same, $Threads threads): $Said";;
		NOTLAID) [ "$Whole$Map$Unused" = 010 ] && [ "$Threads" = 1 ] && [ "$Same" = 1 ] && grep -q "^Continue ahead: the saved war is not read ahead, since CONTINUE would not lay it (" "$Dir/on.log" \
			|| Why="$Why; the war should not have been read ahead (told the same: $Same, $Threads threads): $Said";;
		EITHER) { [ "$Whole$Map$Unused" = 100 ] || [ "$Whole$Map$Unused" = 010 ]; } && [ "$Same" = 1 ] || Why="$Why; what was told ahead should have been taken (told the same: $Same): $Said";;
		THROWN:*)
			local More="${Want#THROWN:}"; local Words="${More#*:}"; More="${More%%:*}"
			grep -q "^Continue ahead: what the rules were told ahead is not used (.*$Words.*). A saved war is read when it is continued, as before." "$Dir/on.log" && [ "$Whole" = 0 ] \
				|| Why="$Why; it should have been thrown away saying '$Words': $Said"
			# (the helper heard what it hears without the switch, and before it the lines told ahead, and nothing else)
			diff "$Dir/off.told" "$Dir/on.told" > "$Dir/told.diff"
			[ "$(grep -c '^<' "$Dir/told.diff")" = 0 ] && [ "$(grep -c '^>' "$Dir/told.diff")" = "$More" ] && [ "$(grep -c -E "^> C(peekChart|load)$(printf '\t')" "$Dir/told.diff")" = "$More" ] \
				|| Why="$Why; the helper should have heard $More lines more and nothing else: $(grep -c '^>' "$Dir/told.diff") more, $(grep -c '^<' "$Dir/told.diff") fewer"
			rm -f "$Dir/told.diff";;
	esac
	if [ -z "$Why" ]; then
		# (what was set against each other is some megabytes a sitting: only its size is kept where all was well)
		wc -c < "$Dir/on.answers" > "$Dir/answers.bytes"; grep -c "^endMonth = {" "$Dir/on.answers" > "$Dir/answers.months"
		rm -f "$Dir"/*.told "$Dir"/*.answers
		good "$Name"
	else
		bad "$Name${Why}"
	fi
}
# A sitting is a world of its own (its folder, its game, its helper), so several are played at a time (JOBS). Each says
# what it came to in its own folder, and all_in tells and counts them in the order they stand here once all are in.
JOBS="${JOBS:-$(Cores="$(nproc 2> /dev/null || echo 2)"; [ "$Cores" -gt 4 ] && echo 4 || echo "$Cores")}"
Playing=()
sitting() {
	mkdir -p "${OUT:?}/runs/$1"
	Playing+=("$1")
	( play "$@" ) > "${OUT:?}/runs/$1/verdict" &
	while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n; done
}
all_in() {
	wait
	local Each Verdict
	for Each in "${Playing[@]}"; do
		Verdict="$(cat "${OUT:?}/runs/$Each/verdict")"
		case "$Verdict" in
			"as it should  $Each") good "$Each";;
			"FAULT  "*) bad "${Verdict#FAULT  }";;
			*) bad "$Each: it did not come to its end ($Verdict)";;
		esac
	done
	Playing=()
}
said() { sed -E "s/.* $2=([^ ]*).*/\1/" "${OUT:?}/runs/$1.out"; }

ON="HELD=tc.Speed.ContinueAhead=1"
LOOK="0:show;2:nations;3:idle"   # (the screen comes up, the countries come in, and it is looked at until the rules are done)
WAR="ASK=save;view"
MONTH="ASK=save;view;endMonth;save;view"   # (and a month played in it: the war goes on the same)

# ---- the two that are timed (section 5), each alone on the machine
sitting continue-after-a-look         TAKEN    "$Auto" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:continue" "$WAR"
all_in
sitting continue-while-the-war-is-read EITHER  "$Auto" "${WHOLE[@]}" "$ON" "PLAY=0:show;2:nations;3:reading;4:continue" "$WAR"
all_in

# ---- 1. CONTINUE, as it comes and with the switch
sitting as-it-comes                   NOTHING  "$Auto" "${WHOLE[@]}" "HELD=tc.Speed.ContinueAhead=0" "PLAY=$LOOK;4:continue" "$WAR"
sitting continue-and-a-month-played   TAKEN    "$Auto" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:continue" "$MONTH"
sitting continue-at-once              MAPTAKEN "$Auto" "${WHOLE[@]}" "$ON" "PLAY=0:show;2:nations;3:continue" "$WAR"
sitting another-war-continued         TAKEN    "$Other" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:continue" "$WAR"
sitting rules-answering-an-order      TAKEN    "$Auto" "${WHOLE[@]}" "$ON" "PLAY=0:show;2:nations;2:answering=40;60:idle;61:continue" "$WAR"
sitting a-run-of-steps-at-1           NOTHING  "$Auto" "${WHOLE[@]}" "$ON" STEPS=1 "PLAY=$LOOK;4:continue" "$WAR"
sitting a-run-of-pictures-at-1        NOTHING  "$Auto" "${WHOLE[@]}" "$ON" PICTURES=1 "PLAY=$LOOK;4:continue" "$WAR"
sitting a-run-of-steps-at-2           TAKEN    "$Auto" "${WHOLE[@]}" "HELD=tc.Speed.ContinueAhead=2" STEPS=1 "PLAY=$LOOK;4:continue" "$WAR"
sitting a-war-being-begun             NOTHING  "$Auto" "${WHOLE[@]}" "$ON" "PLAY=0:show;1:wardue;2:nations;3:idle;4:continue" "$WAR"
sitting countries-not-in-yet          NOTHING  "$Auto" "${WHOLE[@]}" "$ON" "PLAY=0:show;1:idle;2:continue" "$WAR"
sitting no-saved-campaign             NOTHING  ""      "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:continue"
sitting an-empty-file                 NOTHING  "${OUT:?}/saves/empty.json" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:continue"
all_in
grep -q "the sitting: the rules have answered the order" "${OUT:?}/runs/rules-answering-an-order/on.log" \
	&& [ "$(grep -n 'the sitting: the rules have answered the order' "${OUT:?}/runs/rules-answering-an-order/on.log" | cut -d: -f1)" -lt "$(grep -n '^Continue ahead: the saved war on the opening screen is told' "${OUT:?}/runs/rules-answering-an-order/on.log" | cut -d: -f1)" ] \
	&& good "nothing-told-ahead-while-the-rules-answer-an-order" || bad "rules-answering-an-order: the saved war was told ahead before the order was answered"

# ---- 2. a war CONTINUE would not lay is not read ahead
sitting war-of-another-map            NOTLAID  "$Auto" "${AMERICAS[@]}" "$ON" "PLAY=$LOOK;4:continue"
sitting table-of-europe-alone         NOTLAID  "$Auto" "${EUROPE[@]}" "$ON" "PLAY=$LOOK;4:continue"
sitting no-saved-war-in-the-file      NOTLAID  "${OUT:?}/saves/torn.json" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:continue"
all_in
for Each in war-of-another-map table-of-europe-alone no-saved-war-in-the-file; do
	grep -q "pressed=1 continued=0 why=\[..*\] laid=0 running=0" "${OUT:?}/runs/$Each/on.out" && good "$Each: CONTINUE says why, as before ($(sed -E 's/.* why=\[([^]]*)\].*/\1/' "${OUT:?}/runs/$Each/on.out" | cut -c1-70))" || bad "$Each: $(cat "${OUT:?}/runs/$Each/on.out")"
done

# ---- 3. anything in between, and what was told ahead goes
sitting a-new-war-instead             "THROWN:2:a new war is begun instead; they had read the war" "$Auto" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:new" "$MONTH"
sitting a-new-war-at-once             "THROWN:1:a new war is begun instead; they had only been asked which map" "$Auto" "${WHOLE[@]}" "$ON" "PLAY=0:show;2:nations;3:new" "$WAR"
sitting something-else-asked          "THROWN:2:the rules were told something else meanwhile; they had read the war" "$Auto" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:tell=starts;5:continue" "$MONTH"
sitting the-screen-comes-up-again     "THROWN:2:the rules were told something else meanwhile" "$Auto" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:show;6:nations;7:idle;8:continue" "$WAR"
sitting asked-while-the-war-is-read   "THROWN:2:the rules were told something else meanwhile" "$Auto" "${WHOLE[@]}" "$ON" "PLAY=0:show;2:nations;3:reading;4:tell=starts;5:continue" "$WAR"
sitting another-saved-war-laid        "THROWN:2:the game asked for something else than the next thing told ahead" "$Auto" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:restore=$Other" "$MONTH"
sitting the-file-written-over         "THROWN:2:it is not, letter for letter, the saved war that was told ahead" "$Auto" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:rewrite=$Other;5:continue" "$WAR"
sitting another-wars-map-asked        "THROWN:2:it is not, letter for letter, the saved war that was told ahead" "$Auto" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:peek=$Other;5:continue" "$WAR"
sitting its-map-asked-once-more       "THROWN:1:the game asked for something else than the next thing told ahead; they had read the war" "$Auto" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:peeksame;5:continue" "$WAR"
sitting helper-ended-meanwhile        "THROWN:2:the rules' helper has ended since" "$Auto" "${WHOLE[@]}" "$ON" "PLAY=$LOOK;4:kill;5:continue"
sitting helper-ended-before           "THROWN:0:the rules could not be asked then" "$Auto" "${WHOLE[@]}" "$ON" "PLAY=0:show;1:kill;2:nations;3:idle;4:continue"
sitting rules-that-know-no-maps       "THROWN:1:the rules could not be asked then" "$Auto" "${WHOLE[@]}" "$ON" "GAME=$StandIn" "PLAY=$LOOK;4:continue"
all_in
# (a war read ahead and never taken leaves no mark on the war that is then played: a new one, the same one read again, another one)
for Each in a-new-war-instead something-else-asked another-saved-war-laid; do
	[ "$(cat "${OUT:?}/runs/$Each/answers.bytes" 2> /dev/null || echo 0)" -gt 1000000 ] && [ "$(cat "${OUT:?}/runs/$Each/answers.months" 2> /dev/null)" = 1 ] \
		&& good "$Each: the war played after it is the same through a month's end ($(cat "${OUT:?}/runs/$Each/answers.bytes") bytes of answers)" || bad "$Each: no month's end among its answers"
done
[ "$(said the-screen-comes-up-again/on threads)" = 2 ] && good "told-ahead-once-in-a-start-of-the-game" || bad "the-screen-comes-up-again: $(said the-screen-comes-up-again/on threads) threads, not 2"
grep -q "pressed=1 continued=0 why=\[That saved war could not be read.\]" "${OUT:?}/runs/helper-ended-meanwhile/on.out" && good "helper-ended-meanwhile: no war is laid on rules that are gone" || bad "helper-ended-meanwhile: $(cat "${OUT:?}/runs/helper-ended-meanwhile/on.out")"

# ---- 4. the smaller maps: a war of each begun here, then continued in a sitting of its own
small() {
	local Name="$1"; shift
	local Dir="${OUT:?}/runs/make-$Name"; mkdir -p "$Dir"
	env GAME="$Real" REPO="$REPO" SHIP="$SHIP" SAVE="$Dir/none.json" ANSWERS="$Dir/answers" "$@" "PLAY=0:show;2:nations;3:new" "ASK=save" "${OUT:?}/proof_now" > "$Dir/out" 2> "$Dir/log" \
		&& python3 -I - "$Dir/answers" "${OUT:?}/saves/$Name.json" <<'SAVE'
import json, sys
for line in open(sys.argv[1], encoding='utf-8', errors='surrogateescape'):
    if line.startswith('save = '):
        open(sys.argv[2], 'w', encoding='utf-8', errors='surrogateescape').write(json.loads(line[len('save = '):])['text'])  # (as FCampaignSession::Save takes it)
        break
else:
    sys.exit(1)
SAVE
}
small americas "${AMERICAS[@]}" && sitting a-war-of-the-americas-map TAKEN "${OUT:?}/saves/americas.json" "${AMERICAS[@]}" "$ON" "PLAY=$LOOK;4:continue" "$WAR" || bad "a-war-of-the-americas-map: no such war could be begun here"
small europe "${EUROPE[@]}" && sitting a-war-on-europe-alone TAKEN "${OUT:?}/saves/europe.json" "${EUROPE[@]}" "$ON" "PLAY=$LOOK;4:continue" "$WAR" || bad "a-war-on-europe-alone: no such war could be begun here"

all_in

# ---- 5. what it is for
Bytes="$(cat "${OUT:?}/runs/continue-and-a-month-played/answers.bytes" 2> /dev/null || echo 0)"
[ "$Bytes" -gt 3000000 ] && [ "$(cat "${OUT:?}/runs/continue-and-a-month-played/answers.months" 2> /dev/null)" = 1 ] && good "the-war-plays-on-the-same ($Bytes bytes of answers the same: its picture, its saved text, a month's end, and both again)" || bad "the-war-plays-on: only $Bytes bytes of answers"
WasMs="$(said continue-after-a-look/off continue_ms)"; OnMs="$(said continue-after-a-look/on continue_ms)"; LeftMs="$(said continue-after-a-look/on wait_ms)"
RushOn="$(said continue-while-the-war-is-read/on continue_ms)"; RushWas="$(said continue-while-the-war-is-read/off continue_ms)"
# (what the rules took over the two things told ahead, by the game's own line; what is left at CONTINUE is the ship
# list's switches set in the war, r2Ship, which follow OPTIONS as they stand at the press and are told then as before)
AheadMs="$(sed -n -E 's/^Continue ahead: taken .* said which map in ([0-9]+) ms and read the war in ([0-9]+) ms .*/\1 \2/p' "${OUT:?}/runs/continue-after-a-look/on.log" | awk '{ print $1 + $2 }')"
echo "  CONTINUE stands for the rules (Node here, and a first war of the process): $WasMs ms with the switch at 0, $OnMs ms with it on after a look at the screen ($LeftMs ms left to wait); told ahead: ${AheadMs:-?} ms of the rules' work"
echo "  pressed while the war was still being read: $RushOn ms with it on, $RushWas ms at 0"
[ -n "$AheadMs" ] && [ $((WasMs - OnMs)) -ge $((AheadMs / 2)) ] && [ "$AheadMs" -ge 100 ] && [ "$LeftMs" = 0 ] && good "the-wait-gone ($OnMs ms for $WasMs: $((WasMs - OnMs)) ms less, of the ${AheadMs} the rules worked ahead)" || bad "the-wait: $OnMs ms with the switch on ($LeftMs left to wait), $WasMs at 0, ${AheadMs:-no} ms told ahead"
[ "$RushOn" -lt $((RushWas * 2 + 300)) ] && good "never-much-longer ($RushOn ms for $RushWas, pressed while it was read)" || bad "never-much-longer: $RushOn ms with the switch on, pressed while the war was read, $RushWas at 0"

Left="$(pgrep -f "${OUT:?}/jsc_stand_in.cjs" | wc -l)"
[ "$Left" = 0 ] && good "no-helper-left-running" || bad "no-helper-left: $Left of the proof's helpers still run"

echo
if [ "$Faults" = 0 ]; then
	echo "PASS: $Checks checks. The rules are told what CONTINUE tells them and no more, the game takes the same picture, and anything in between throws away what was told ahead${BEFORE:+ (set against the game as $BEFORE has it too)}."
	exit 0
fi
echo "$Faults FAULTS in $Checks checks. The sittings are in ${OUT:?}/runs."
exit 1
