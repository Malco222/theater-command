#!/bin/bash
# Quick start: what the Play icon's four checks cost on this Mac, and what the quick look costs in their place.
#
#   Tools/quick_start/time.sh [--with-build] [--runs N]
#
# It changes nothing of the game. The rules are bundled into a temporary file with the bundler's own words (as
# Tools/build_rules.sh has them), the two stamps are only worked out, and the quick look only reads.
# --with-build also asks Unreal's build tool, through Tools/build.sh as the Play icon does. On a tree that is built it
# hears "up to date" in a few seconds and changes nothing. On a tree that is not built IT COMPILES, which is why it
# has to be asked for: use it on the tree the Play icon starts, after a start.
# Three runs as it comes: the first reads the recordings cold, as the first start after the Mac wakes does.
# The Mac's own bash (3.2) runs it.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
PROJECT="$(cd "$HERE/../.." && pwd)"
REPO="$(cd "$PROJECT/../.." && pwd)"
RUNS=3
BUILD=0
while [ $# -gt 0 ]; do
  if [ "$1" = "--with-build" ]; then
    BUILD=1
  elif [ "$1" = "--runs" ] && [ $# -gt 1 ]; then
    RUNS="$2"
    shift
  else
    sed -n '2,12p' "$0" | sed 's/^# \{0,1\}//'
    exit 2
  fi
  shift
done
TMP="$(mktemp -d "${TMPDIR:-/tmp}/tc-quick-time.XXXXXX")" || exit 1
trap 'rm -rf "${TMP:?}"' EXIT
[ -d "$REPO/unreal/.tools/node/bin" ] && export PATH="$REPO/unreal/.tools/node/bin:$PATH"

# took <words...>: runs them with their output thrown away; the seconds are left in SECS, how it ended in ENDED.
SECS=0
ENDED=0
took() {
  TIMEFORMAT='%R'
  SECS="$( { time { "$@" > /dev/null 2>&1; echo $? > "$TMP/ended"; }; } 2>&1 | tail -n 1)"
  ENDED="$(cat "$TMP/ended" 2> /dev/null || echo 1)"
}

bundle() {
  # (the words of Tools/build_rules.sh, into a file of our own)
  local stamp
  stamp="$(cd "$REPO" && git log -1 --format='%h %cs' -- src data 2> /dev/null || echo unknown)"
  "$REPO/node_modules/.bin/esbuild" "$PROJECT/Rules/campaign-bridge.ts" \
    --bundle --format=iife --platform=neutral --target=es2020 --charset=utf8 --log-level=warning \
    --banner:js="// The campaign rules, bundled from the browser prototype (src/campaign, data/campaign) as of $stamp. Do not edit: run Tools/build_rules.sh." \
    --outfile="$TMP/campaign-rules.js"
}

echo "Quick start: the Play icon's four checks, timed on $(uname -sm), $RUNS run(s)"
echo "the tree: $PROJECT"
RUN=1
ALL_BUILD=""
ALL_RULES=""
ALL_MUSIC=""
ALL_SOUNDS=""
ALL_QUICK=""
while [ "$RUN" -le "$RUNS" ]; do
  LINE="run $RUN:"
  if [ "$BUILD" = 1 ]; then
    took "$PROJECT/Tools/build.sh"
    LINE="$LINE the build tool $SECS s"
    [ "$ENDED" = 0 ] || LINE="$LINE (IT FAILED, exit $ENDED)"
    LINE="$LINE;"
    ALL_BUILD="$ALL_BUILD $SECS"
  fi
  if [ -x "$REPO/node_modules/.bin/esbuild" ] && command -v node > /dev/null; then
    took bundle
    LINE="$LINE the rules' bundle $SECS s"
    [ "$ENDED" = 0 ] || LINE="$LINE (IT FAILED, exit $ENDED)"
    ALL_RULES="$ALL_RULES $SECS"
  else
    LINE="$LINE the rules' bundle not timed (no bundler here)"
  fi
  took "$PROJECT/Tools/build_music.sh" --stamp
  LINE="$LINE; the music's stamp $SECS s"
  ALL_MUSIC="$ALL_MUSIC $SECS"
  took "$PROJECT/Tools/build_sounds.sh" --stamp
  LINE="$LINE; the sounds' stamp $SECS s"
  ALL_SOUNDS="$ALL_SOUNDS $SECS"
  took "$HERE/fresh.sh" key
  LINE="$LINE; the quick look $SECS s"
  ALL_QUICK="$ALL_QUICK $SECS"
  echo "$LINE"
  RUN=$((RUN + 1))
done

# The middle one of a row of figures.
middle() {
  # shellcheck disable=SC2086
  printf '%s\n' $1 | sort -n | awk '{ a[NR] = $1 } END { if (NR) printf "%.2f", a[int((NR + 1) / 2)]; else printf "0" }'
}
B="$(middle "$ALL_BUILD")"
R="$(middle "$ALL_RULES")"
M="$(middle "$ALL_MUSIC")"
S="$(middle "$ALL_SOUNDS")"
Q="$(middle "$ALL_QUICK")"
SUM="$(awk -v b="$B" -v r="$R" -v m="$M" -v s="$S" 'BEGIN { printf "%.2f", b + r + m + s }')"
if [ "$BUILD" = 1 ]; then
  echo "the middle run: the four checks $SUM s (the build tool $B, the rules $R, the music $M, the sounds $S); the quick look $Q s"
else
  echo "the middle run, without the build tool (ask with --with-build): the other three $SUM s (the rules $R, the music $M, the sounds $S); the quick look $Q s"
fi
echo "the quick look said: $("$HERE/fresh.sh" check 2>&1 | head -n 1)"
