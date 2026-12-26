#!/bin/bash
# The quick start's own check (25 December 2026). It makes up a small game in a git checkout of its own, with
# stand-ins for Unreal and for the four checks that write down each time they are called, copies this kit and the
# real Play icon (with play.patch laid on) into it, and then changes one thing after another: every change must send
# the next start the full way, and only a tree where nothing changed may start at once.
# It needs no Unreal and no Mac, takes seconds, and touches nothing outside its temporary folder.
#   Tools/quick_start/check.sh
# What it cannot show: what the four checks cost on the MacBook Air (time.sh says), and whether the Play icon's own
# tree there is one the quick look can vouch for (fresh.sh key says).
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
REAL_REPO="$(cd "$HERE/../../../.." && pwd)"
PLAY_NAME="Play Theater Command.command"
T="$(mktemp -d "${TMPDIR:-/tmp}/tc-quick-check.XXXXXX")" || exit 1
trap 'rm -rf "${T:?}"' EXIT
R="$T/repo"
P="$R/unreal/TheaterCommand"
E="$T/engine"
F="$P/Tools/quick_start/fresh.sh"
export TC_CALLS="$T/calls.txt"
export UE_ROOT="$E"
export TC_QUICK_BUILDING=0
export HOME="$T/home"
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
unset TC_FULL_START
N=0
FAILED=0

good() { N=$((N + 1)); }
bad() { N=$((N + 1)); FAILED=$((FAILED + 1)); echo "FAIL: $1"; }
g() { git -C "$R" -c user.name=check -c user.email=check@example.invalid -c commit.gpgsign=false "$@" > /dev/null 2>&1; }
commit() { g add -A . && g commit -q -m "$1"; }

# ---- the made-up game
mkdir -p "$P/Source/TheaterCommand" "$P/Rules" "$P/Tools/quick_start" "$P/Sounds/Real" "$P/Sounds/Radio" "$P/Music/Score" \
  "$P/Content/Rules" "$P/Binaries/Mac" "$R/src" "$R/data" "$T/home" \
  "$E/Engine/Build" "$E/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS"
echo '{ "MajorVersion": 5, "MinorVersion": 8, "PatchVersion": 4 }' > "$E/Engine/Build/Build.version"
cat > "$E/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" <<'EOF'
#!/bin/bash
echo "game $*" >> "$TC_CALLS"
EOF
chmod +x "$E/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
echo 'int Game() { return 1; }' > "$P/Source/TheaterCommand/Game.cpp"
echo '{ "FileVersion": 3 }' > "$P/TheaterCommand.uproject"
echo 'export const bridge = 1;' > "$P/Rules/campaign-bridge.ts"
echo 'export const rule = 1;' > "$R/src/rule.ts"
echo '{ "regions": 3 }' > "$R/data/world.json"
echo '{ "name": "made-up" }' > "$R/package.json"
echo 'the theme' > "$P/Music/piece.txt"
echo 'a gun' > "$P/Sounds/Real/gun.wav"
echo 'a voice' > "$P/Sounds/Radio/take.wav"
printf 'Binaries/\nSaved/\nContent/\n__pycache__/\n' > "$R/.gitignore"
echo 'nothing the game is made from' > "$R/NOTES.md"
cat > "$P/Tools/build.sh" <<'EOF'
#!/bin/bash
echo "build" >> "$TC_CALLS"
exit "${TC_BUILD_ENDS:-0}"
EOF
cat > "$P/Tools/build_rules.sh" <<'EOF'
#!/bin/bash
HERE="$(cd "$(dirname "$0")" && pwd)"
echo "rules" >> "$TC_CALLS"
[ -z "${TC_RULES_FAIL:-}" ] || exit 1
cat "$HERE/../../../src/rule.ts" "$HERE/../Rules/campaign-bridge.ts" > "$HERE/../Content/Rules/campaign-rules.js"
EOF
cat > "$P/Tools/build_music.sh" <<'EOF'
#!/bin/bash
HERE="$(cd "$(dirname "$0")" && pwd)"
STAMP="$(cat "$HERE/../Music/piece.txt" | shasum | cut -d' ' -f1)"
if [ "${1:-}" = "--stamp" ]; then echo "music-stamp" >> "$TC_CALLS"; echo "$STAMP"; exit 0; fi
echo "music" >> "$TC_CALLS"
mkdir -p "$HERE/../Content/Campaign/Music" "$HERE/../Saved/Music"
echo theme > "$HERE/../Content/Campaign/Music/Theme.uasset"
echo battle > "$HERE/../Content/Campaign/Music/Battle.uasset"
echo "$STAMP" > "$HERE/../Saved/Music/made-from.txt"
EOF
cat > "$P/Tools/build_sounds.sh" <<'EOF'
#!/bin/bash
HERE="$(cd "$(dirname "$0")" && pwd)"
STAMP="$(cat "$HERE"/../Sounds/Real/*.wav "$HERE"/../Sounds/Radio/*.wav | shasum | cut -d' ' -f1)"
if [ "${1:-}" = "--stamp" ]; then echo "sounds-stamp" >> "$TC_CALLS"; echo "$STAMP"; exit 0; fi
echo "sounds" >> "$TC_CALLS"
mkdir -p "$HERE/../Content/Campaign/Sounds" "$HERE/../Saved/Sounds"
echo gun > "$HERE/../Content/Campaign/Sounds/gun.uasset"
echo "$STAMP" > "$HERE/../Saved/Sounds/made-from.txt"
EOF
chmod +x "$P"/Tools/*.sh
cp "$HERE/fresh.sh" "$HERE/time.sh" "$P/Tools/quick_start/"
# (the real Play icon; its fixed log names and its last wait are the only words changed, so that a check on the Mac
# writes over nothing of a real start's and does not sit two seconds a start)
sed -e "s#/tmp/theater-command-#$T/log-#g" -e 's/^sleep 2$/sleep 0/' "$REAL_REPO/unreal/$PLAY_NAME" > "$R/unreal/$PLAY_NAME"
chmod +x "$R/unreal/$PLAY_NAME"
git -C "$T" init -q "$R" > /dev/null 2>&1 || { echo "quick_start: git could not make a checkout"; exit 1; }
commit "a made-up game" || { echo "quick_start: git could not commit"; exit 1; }
# (what a first build leaves: the built code and the build tool's record of it)
echo 'built code' > "$P/Binaries/Mac/libUnrealEditor-TheaterCommand.dylib"
echo '{ "Modules": { "TheaterCommand": "libUnrealEditor-TheaterCommand.dylib" } }' > "$P/Binaries/Mac/UnrealEditor.modules"

# ---- the helpers
# full: the four checks run clean, by hand, and the note is written (what a full start of the Play icon does)
full() {
  "$P/Tools/build_rules.sh" && "$P/Tools/build_music.sh" && "$P/Tools/build_sounds.sh" \
    && "$F" mark "$("$P/Tools/build_music.sh" --stamp)" "$("$P/Tools/build_sounds.sh" --stamp)" > "$T/mark.txt" 2>&1
}
is_fresh() {
  if "$F" check > "$T/said.txt" 2>&1; then good; else bad "$1: expected a start at once, heard: $(cat "$T/said.txt")"; fi
}
is_full() {
  if "$F" check > "$T/said.txt" 2>&1; then
    bad "$1: a start at once where a full one was due"
  elif grep -qF -- "$2" "$T/said.txt"; then
    good
  else
    bad "$1: a full start, but for another reason than \"$2\": $(cat "$T/said.txt")"
  fi
}

# ---- the quick look by itself
is_full "before any note" "no note yet"
if "$F" key > "$T/key.txt" 2>&1; then bad "a note could be written with no rules, music or sounds made"; else good; fi
full || bad "the first full start did not end in a note: $(cat "$T/mark.txt" 2> /dev/null)"
is_fresh "after a full start"
is_fresh "asked a second time"
[ "$(wc -l < "$P/Saved/QuickStart/made-from.txt" | tr -d ' ')" -ge 12 ] && good || bad "the note is shorter than its twelve lines"

echo '// a new line' >> "$P/Source/TheaterCommand/Game.cpp"
is_full "a source file edited" "differ from the checkout's commit"
commit "the code changed"
is_full "the edit committed" "another \"unreal/TheaterCommand/Source\""
full; is_fresh "after the full start that followed"

echo 'int More() { return 2; }' > "$P/Source/TheaterCommand/More.cpp"
is_full "a new source file, not in git" "More.cpp"
rm -f "$P/Source/TheaterCommand/More.cpp"
is_fresh "the new file taken away again"

mkdir -p "$P/Tools/__pycache__" && echo x > "$P/Tools/__pycache__/x.pyc"
is_fresh "a file git ignores beside the tools"
: > "$R/src/.DS_Store"; : > "$P/Sounds/Real/.DS_Store"
is_fresh "the Finder's .DS_Store in two of the folders"
echo 'stray' > "$R/src/stray.ts"
is_full "another stray file beside a .DS_Store" "stray.ts"
rm -f "$R/src/stray.ts" "$R/src/.DS_Store" "$P/Sounds/Real/.DS_Store"
echo 'more notes' >> "$R/NOTES.md"; commit "notes only"
is_fresh "a commit that touches nothing the game is made from"

echo 'export const rule = 2;' > "$R/src/rule.ts"; commit "a rule changed"
is_full "the rules' sources changed" "another \"src\""
full; is_fresh "after the full start that followed"
echo '{ "regions": 4 }' > "$R/data/world.json"; commit "the data changed"
is_full "the rules' data changed" "another \"data\""
full
echo 'another voice' > "$P/Sounds/Radio/take2.wav"; commit "a recording added"
is_full "a recording added" "another \"unreal/TheaterCommand/Sounds\""
full
echo 'the theme, rewritten' > "$P/Music/piece.txt"; commit "the piece rewritten"
is_full "the music's piece rewritten" "another \"unreal/TheaterCommand/Music\""
full
echo '# a word' >> "$P/Tools/build.sh"; commit "a tool changed"
is_full "one of the tools changed" "another \"unreal/TheaterCommand/Tools\""
full
echo '# a word' >> "$R/unreal/$PLAY_NAME"; commit "the Play icon changed"
is_full "the Play icon itself changed" "another \"unreal/$PLAY_NAME\""
full
echo '{ "FileVersion": 3, "Plugins": [] }' > "$P/TheaterCommand.uproject"; commit "the project file changed"
is_full "the project file changed" "TheaterCommand.uproject"
full; is_fresh "after all of those and a full start"

touch -t 202601010101 "$P/Binaries/Mac/libUnrealEditor-TheaterCommand.dylib"
is_full "the built code is another file" "the built code is not the file"
full
echo 'built again' > "$P/Binaries/Mac/libUnrealEditor-TheaterCommand-0001.dylib"
is_full "a newer numbered build beside it" "the newest build is libUnrealEditor-TheaterCommand-0001.dylib"
rm -f "$P/Binaries/Mac/libUnrealEditor-TheaterCommand-0001.dylib"
is_fresh "the numbered build gone again"
mv "$P/Binaries/Mac/UnrealEditor.modules" "$T/modules"
is_full "no record of the build" "not built yet"
mv "$T/modules" "$P/Binaries/Mac/UnrealEditor.modules"
is_fresh "the record back as it was"

echo 'another bundle, longer' > "$P/Content/Rules/campaign-rules.js"
is_full "the rules' bundle written over" "the rules' bundle is not the file"
rm -f "$P/Content/Rules/campaign-rules.js"
is_full "the rules' bundle gone" "the rules' bundle is not there"
full
rm -f "$P/Content/Campaign/Music/Theme.uasset"
is_full "the theme gone" "the music is not made yet"
full
echo 'something else' > "$P/Saved/Sounds/made-from.txt"
is_full "the sounds made from something else" "the sound effects have been made again"
full
echo more > "$P/Content/Campaign/Sounds/more.uasset"
is_full "another count of sound effects" "the sound effects have been made again"
rm -f "$P/Content/Campaign/Sounds/more.uasset"
rm -rf "${P:?}/Content/Campaign/Sounds"
is_full "the sound effects gone" "the sound effects are not made yet"
full

echo '{ "MajorVersion": 5, "MinorVersion": 8, "PatchVersion": 5, "Changelist": 1 }' > "$E/Engine/Build/Build.version"
is_full "another Unreal" "Unreal itself has changed"
full
mv "$E/Engine/Build/Build.version" "$T/version"
is_full "no Unreal" "was not found"
mv "$T/version" "$E/Engine/Build/Build.version"
is_fresh "Unreal back"

# (set and taken back in so many words: the Mac's old bash is not asked to lend a word to a function for one call)
export TC_QUICK_BUILDING=1; is_full "a build at work" "build tool is at work"; export TC_QUICK_BUILDING=0
export TC_FULL_START=1; is_full "TC_FULL_START" "TC_FULL_START is set"; unset TC_FULL_START
: > "$P/Saved/QuickStart/off"
is_full "the off file" "switched off"
rm -f "$P/Saved/QuickStart/off"
is_fresh "the off file gone"

cp "$P/Saved/QuickStart/made-from.txt" "$T/note"
: > "$P/Saved/QuickStart/made-from.txt"
is_full "an empty note" "no note yet"
echo 'not a note' > "$P/Saved/QuickStart/made-from.txt"
is_full "a note of another kind" "the note is of another kind"
sed 's/^code .*/code something else/' "$T/note" > "$P/Saved/QuickStart/made-from.txt"
is_full "a note with another code line" "the built code is not the file"
cp "$T/note" "$P/Saved/QuickStart/made-from.txt"
is_fresh "the note back"

mv "$R/.git" "$T/git-away"
is_full "no git" "not in a git checkout"
mv "$T/git-away" "$R/.git"
is_fresh "git back"

# ---- the note is refused where the four did not run clean, and an old one goes with the refusal
if "$F" mark "wrong" "$("$P/Tools/build_sounds.sh" --stamp)" > "$T/mark.txt" 2>&1; then bad "a note written with the music made from something else"; else good; fi
[ ! -e "$P/Saved/QuickStart/made-from.txt" ] && good || bad "the old note stayed after a refused one"
full; is_fresh "noted again"
echo '// not committed' >> "$P/Source/TheaterCommand/Game.cpp"
if "$F" mark > "$T/mark.txt" 2>&1; then bad "a note written over an edited tree"; else good; fi
[ ! -e "$P/Saved/QuickStart/made-from.txt" ] && good || bad "the old note stayed after an edited tree"
g checkout -- . ; full; is_fresh "the edit thrown away and noted again"
export TC_QUICK_BUILDING=1
if "$F" mark > "$T/mark.txt" 2>&1; then bad "a note written while a build ran"; else good; fi
export TC_QUICK_BUILDING=0
full
"$F" mark > "$T/mark.txt" 2>&1 && good || bad "mark without stamps did not work them out itself: $(cat "$T/mark.txt")"
"$F" forget > /dev/null 2>&1; is_full "the note forgotten" "no note yet"
"$F" why > "$T/why.txt" 2>&1; grep -q "What is here now:" "$T/why.txt" && grep -q "made of " "$T/why.txt" && good || bad "why does not show what is here now"
"$F" > "$T/usage.txt" 2>&1; [ $? = 2 ] && grep -q "fresh.sh check" "$T/usage.txt" && good || bad "no word and no usage"

# ---- the Play icon with the patch laid on, start after start
# (the patch is laid on the Play icon as the checkout has it, and the made-up game's words changed after, as above)
mkdir -p "$T/lay/unreal" && cp "$REAL_REPO/unreal/$PLAY_NAME" "$T/lay/unreal/"
if ! (cd "$T/lay" && git apply "$HERE/play.patch") > "$T/apply.txt" 2>&1; then
  bad "play.patch does not lie on the Play icon: $(head -n 3 "$T/apply.txt")"
else
  good
  sed -e "s#/tmp/theater-command-#$T/log-#g" -e 's/^sleep 2$/sleep 0/' "$T/lay/unreal/$PLAY_NAME" > "$R/unreal/$PLAY_NAME"
  commit "the Play icon with the quick start"
  bash -n "$R/unreal/$PLAY_NAME" && good || bad "the patched Play icon is not sound bash"
  # play: one start; what was called is left in $T/calls.txt
  play() {
    : > "$TC_CALLS"
    bash "$R/unreal/$PLAY_NAME" < /dev/null > "$T/play.txt" 2>&1
    local wait=0
    while ! grep -q '^game ' "$TC_CALLS" 2> /dev/null && [ "$wait" -lt 40 ]; do sleep 0.05; wait=$((wait + 1)); done
  }
  called() { grep -cx -- "$1" "$TC_CALLS"; }
  started() { [ "$(grep -c '^game .*TheaterCommand.uproject -game -windowed -TheaterWorld -TheaterSpeedLog' "$TC_CALLS")" = 1 ]; }
  went_full() { # $1 label
    if [ "$(called build)" = 1 ] && [ "$(called rules)" = 1 ] && [ "$(called music-stamp)" = 1 ] && [ "$(called sounds-stamp)" = 1 ] && started; then good
    else bad "$1: not a full start (called: $(tr '\n' ' ' < "$TC_CALLS"))"; fi
  }
  went_quick() {
    if [ "$(wc -l < "$TC_CALLS" | tr -d ' ')" = 1 ] && started && grep -q "Nothing has changed since the last start." "$T/play.txt"; then good
    else bad "$1: not a start at once (called: $(tr '\n' ' ' < "$TC_CALLS"))"; fi
  }
  play; went_full "the first start with the patch"
  play; went_quick "the second start"
  play; went_quick "the third start"
  export TC_FULL_START=1; play; unset TC_FULL_START; went_full "a start with TC_FULL_START"
  play; went_quick "the start after it"
  echo '// changed' >> "$P/Source/TheaterCommand/Game.cpp"; commit "the code changed again"
  play; went_full "the start after an update"
  [ "$(called music)" = 0 ] && [ "$(called sounds)" = 0 ] && good || bad "music or sounds made again though they had not changed"
  play; went_quick "the start after that"
  echo 'a second gun' > "$P/Sounds/Real/gun2.wav"; commit "a recording added"
  play; went_full "the start after a new recording"
  [ "$(called sounds)" = 1 ] && good || bad "the sound effects were not made again for a new recording"
  play; went_quick "the start after the sounds were made again"
  # a start whose rules could not be bundled leaves no note, so the next start tries again
  echo 'export const rule = 3;' > "$R/src/rule.ts"; commit "a rule changed again"
  export TC_RULES_FAIL=1; play; unset TC_RULES_FAIL; went_full "a start whose rules did not bundle"
  play; went_full "the start after a failed bundle"
  play; went_quick "and the one after it"
  # a build that fails starts no game and leaves no note
  echo '// broken' >> "$P/Source/TheaterCommand/Game.cpp"; commit "broken code"
  : > "$TC_CALLS"; TC_BUILD_ENDS=1 bash "$R/unreal/$PLAY_NAME" < /dev/null > "$T/play.txt" 2>&1
  sleep 0.2
  if grep -q '^game ' "$TC_CALLS"; then bad "the game started though its code did not build"; else good; fi
  play; went_full "the start after a failed build"
  # the kit's timer runs on the made-up game, changes nothing there, and says its line
  BEFORE="$(cat "$P/Saved/QuickStart/made-from.txt")"
  "$P/Tools/quick_start/time.sh" --runs 1 > "$T/time.txt" 2>&1
  grep -q "the quick look said: fresh" "$T/time.txt" && good || bad "the timer's last line: $(tail -n 1 "$T/time.txt")"
  [ "$(cat "$P/Saved/QuickStart/made-from.txt")" = "$BEFORE" ] && [ -z "$(git -C "$R" status --porcelain)" ] && good || bad "the timer changed the tree"
fi

if [ "$FAILED" -gt 0 ]; then
  echo "quick_start: FAIL ($FAILED of $N checks)"
  exit 1
fi
echo "quick_start: PASS ($N checks)"
