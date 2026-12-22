#!/bin/bash
# Luck like real battles, measured again: does the field win as often as the card says, by the card's odds?
# Run it on any tree after a change to the card, the field or the sight; every step picks up where it stopped.
#
#   tools/land-luck/run.sh [work folder]            the table by odds, line of sight off and on, from traced battles:
#                                                   fought with nobody quitting, then judged over every pair of
#                                                   breaking points the draw could give (steadier than as many fights,
#                                                   and 160 real fights of 160 ended as their traces said)
#   tools/land-luck/run.sh fit [work folder]        the same battles, and the numbers for realluck.json worked out afresh
#   tools/land-luck/run.sh fights [work folder]     the battles fought for real, the switch off and on: the losses' spread
#   tools/land-luck/run.sh wars [work folder]       whole computer-played wars, the switch off and on, same seeds
#
# SEEDS (2): battles to a ticket (219 tickets). PROCS (2): processes at once. MONTHS (36), WARS (1,2,3,4).
# The sight battles are fought among the hedges, gates and stone walls the 3D game lays (Normandy, England, the south),
# written out by a small C++ program that hedges.sh builds from this tree (g++, some minutes, once a work folder).
# HEDGES=<that program> uses one already built; HEDGES=none does without, and only the hedged countries differ.
# About a second of processor time a battle, five with the sight on. A band is good when 'apart' is within about 5.
# After a change to the card, the field or the sight use a fresh work folder: what is there is never fought again.
# 'fit' prints the numbers and changes nothing: put them into realluck.json by hand, then run the first form again
# (the same traces serve: only the judging changes).
set -e
cd "$(dirname "$0")/../.."
what=table; case "$1" in fit|wars|fights) what=$1; shift;; esac
W=${1:-/tmp/land-luck}; mkdir -p "$W"
SEEDS=${SEEDS:-2}; PROCS=${PROCS:-2}; MONTHS=${MONTHS:-36}; WARS=${WARS:-1,2,3,4}
export HEDGE_DIR="$W/hedges" TREE="$PWD"
build() { node_modules/.bin/esbuild "tools/land-luck/$1.ts" --bundle --platform=node --format=esm --outfile="$W/$1.mjs" --log-level=warning --loader:.json=json; }
battles() { # battles <fight|trace> <arm> <name> <seeds>
  for p in $(seq "$PROCS"); do nice -n 10 node "$W/measure.mjs" "$1" "$W/tickets.json" "$2" "$W/$3.$p.jsonl" "$4" "$p/$PROCS" & done; wait
}
if [ $what = wars ]; then
  build wars
  for a in off on; do nice -n 10 node "$W/wars.mjs" "$W/wars-$a.jsonl" "$MONTHS" "$WARS" $a & done; wait
  node tools/land-luck/wars-table.mjs "$W"/wars-off.jsonl "$W"/wars-on.jsonl
  exit
fi
build measure
if [ -z "$HEDGES" ]; then HEDGES="$W/hedge-writer"; [ -x "$HEDGES" ] || nice -n 10 tools/land-luck/hedges.sh "$HEDGES"; fi
if [ "$HEDGES" = none ]; then unset HEDGES; else export HEDGES; fi
[ -s "$W/tickets.json" ] || nice -n 10 node "$W/measure.mjs" tickets "$W/tickets.json" 36 96
if [ $what = fights ]; then
  battles fight noluck,nosight off-plain 1; battles fight luck,nosight on-plain "$SEEDS"; battles fight luck,sight on-sight 1
  node "$W/measure.mjs" table "$W"/off-plain.*.jsonl "$W"/on-plain.*.jsonl "$W"/on-sight.*.jsonl
  exit
fi
battles trace noluck,nosight trace-plain "$SEEDS"; battles trace noluck,sight trace-sight 1
if [ $what = fit ]; then nice -n 10 node "$W/measure.mjs" fit "$W"/trace-plain.*.jsonl "$W"/trace-sight.*.jsonl; fi
nice -n 10 node "$W/measure.mjs" check "$W"/trace-plain.*.jsonl "$W"/trace-sight.*.jsonl
