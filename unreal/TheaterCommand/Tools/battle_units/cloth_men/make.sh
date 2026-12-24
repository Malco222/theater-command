#!/bin/bash
# The dressed men of the armies named, from today's soldier files to the files the game reads:
#   ./make.sh USA GER ...           every step
#   STEPS="weigh export" ./make.sh USA   only these (sew dress fit levels weigh export kin limbs)
# The work between the steps is kept in $CLOTH_WORK (default /tmp/cloth_men), about 150 MB an army.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
export TC_PROJECT="${TC_PROJECT:-$(cd "$HERE/../../.." && pwd)}"
WORK="${CLOTH_WORK:-/tmp/cloth_men}"
mkdir -p "$WORK" && cd "$WORK" && ln -sfn "$HERE/gaits" gaits
declare -A KIN=([USA]="USA_nco USA_bar USA_bazooka USA_loader USA_radio" [GER]="GER_lmg GER_lmg34"
  [ITA]="ITA_desert ITA_lmg ITA_desert_lmg" [SOV]="SOV_lmg" [SOV_winter]="SOV_winter_lmg" [UK]="UK_lmg" [JAP]="JAP_lmg"
  [FRA]="FRA_lmg" [POL]="POL_lmg" [CHN]="CHN_lmg")
for a in "$@"; do
  for s in ${STEPS:-sew dress fit levels weigh export kin limbs}; do
    case "$s$a" in
      sewSOV) run=("sov.py") ;;
      dressSOV) run=("dress_sov.py") ;;
      sew*) run=("sim.py $a") ;;
      kin*) run=(); for k in ${KIN[$a]:-}; do run+=("kin.py $k"); done ;;
      limbs*) run=(); for k in $a ${KIN[$a]:-}; do run+=("limbs.py $k"); done ;;
      *) run=("$s.py $a") ;;
    esac
    for r in ${run[@]+"${run[@]}"}; do
      echo "$(date +%T) $r"
      python3 "$HERE/"$r > "${a}_$s.log" 2>&1 || { echo "$r failed:"; tail -5 "${a}_$s.log"; exit 1; }
    done
  done
done
