#!/bin/bash
# The war beyond the field and the smoke over a long fight, tried with no engine (veil_test.cpp says what is held), with
# g++ and, where it is here, clang++. Then the paint's own numbers: M_LandVeil (Tools/build_content.py) must light and
# thin a card with the very numbers Battle/LandVeil.h has, or the game would not look like the clips; and, where
# glslangValidator is here (Ubuntu's glslang-tools), its sums compiled as the chip's (Tools/battle_fire/chip_check.py).
# Usage: Tools/land_front/run.sh      (half a minute)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
OUT="${LAND_FRONT_OUT:-${TMPDIR:-/tmp}/land_front}"
mkdir -p "$OUT"
CLANG="$(command -v clang++ || ls /usr/bin/clang++-[0-9]* 2>/dev/null | sort -V | tail -n 1 || true)"
for CC in g++ ${CLANG:+"$CLANG"}; do
  MORE=""; case "$CC" in *clang*) MORE="-Wshadow-field -Wunreachable-code-aggressive";; esac
  "$CC" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror -Wconversion -Wno-sign-conversion $MORE -I"$SRC" "$HERE/veil_test.cpp" "$SRC/Battle/LandFront.cpp" "$SRC/Battle/LandPall.cpp" "$SRC/Battle/LandVeil.cpp" -o "$OUT/veil_test"
  echo "== $(basename "$CC")"
  "$OUT/veil_test"
done
python3 - "$SRC/Battle/LandVeil.h" "$ROOT/Tools/build_content.py" <<'PY'
import re, sys
head, made = open(sys.argv[1]).read(), open(sys.argv[2]).read()
is_ = {n: float(re.search(r"\b%s = ([0-9.]+)" % n, head).group(1)) for n in ("Lamp", "Open", "OpenLeast", "Contact", "BurstFoot")}
look = made[made.index('LAND_VEIL_LOOK_HLSL = """'):]; look = look[:look.index('"""', 30)]
paint = made[made.index("def build_land_veil():"):]; paint = paint[:paint.index("\ndef ", 10)]
# (and the smoke columns' film is laid as it was taken: LandFront.h against Tools/land_plume/plume_shape.h)
front, shape = open(sys.argv[1].replace("LandVeil.h", "LandFront.h")).read(), open(sys.argv[2].replace("build_content.py", "land_plume/plume_shape.h")).read()
wide = [float(n) for n in re.search(r"return ([0-9.]+)f \+ ([0-9.]+)f \* Up;", shape).groups()]
taken = {"PlumePictures": float(re.search(r"Pictures = (\d+)", shape).group(1)), "PlumeEvery": float(re.search(r"Every = ([0-9.]+)f", shape).group(1)),
         "PlumeHigh": float(re.search(r"HighM = ([0-9.]+)f", shape).group(1)), "PlumeFoot": wide[0], "PlumeTop": sum(wide)}
wrong = [f"{n}: the film has {v}, LandFront.h {float(re.search(r'\b%s = ([0-9.]+)' % n, front).group(1))}" for n, v in taken.items() if abs(float(re.search(r"\b%s = ([0-9.]+)" % n, front).group(1)) - v) > 1e-6]
m = re.search(r"Lit = ([0-9.]+) \* Lit \+ ([0-9.]+) \* \(([0-9.]+) \+ ([0-9.]+) \* Lit\);", look)
got = {"Lamp": float(m.group(1)), "Open": float(m.group(2)), "OpenLeast": float(m.group(3)),
       "BurstFoot": float(re.search(r"Low = saturate\(\(1\.0 - Spot\.y\) / ([0-9.]+)\)", look).group(1)),
       "Contact": float(re.search(r'"FadeCm", ([0-9.]+)', paint).group(1)) / 100.0}
shares = float(m.group(3)) + float(m.group(4))
m = re.search(r"float Climbs = lerp\(([0-9.]+), ([0-9.]+), saturate\(Spot\.y\) \* saturate\(Spot\.y\)\);", look)
is_ |= {n: float(re.search(r"\b%s = ([0-9.]+)" % n, head).group(1)) for n in ("ClimbFoot", "ClimbTop", "FlameGain", "FlameTips", "FlameTop", "FlameFoot", "FlameContact", "FlameSides", "FlameSoot", "FlameWhole", "SootLeft")}
got |= {"ClimbTop": float(m.group(1)), "ClimbFoot": float(m.group(2))}
m = re.search(r"Tip = saturate\(\(Spot\.y - ([0-9.]+)\) / \(([0-9.]+) \* ([0-9.]+)\)\);", look)
got |= {"FlameTop": float(m.group(1)), "FlameFoot": round(float(m.group(1)) + float(m.group(2)), 9), "FlameTips": float(m.group(3)),
        "FlameGain": float(re.search(r'"FlameGain", ([0-9.]+)', paint).group(1)), "FlameContact": got["Contact"] / float(re.search(r"Quick = ([0-9.]+);\n\t}", look).group(1))}
got["FlameSides"] = float(re.search(r"Rims = saturate\(min\(Spot\.x, 1\.0 - Spot\.x\) / ([0-9.]+)\);", look).group(1))
m = re.search(r"Burns = saturate\(\(Film\.r - ([0-9.]+)\) / ([0-9.]+)\);", look)
got |= {"FlameSoot": float(m.group(1)), "FlameWhole": round(float(m.group(1)) + float(m.group(2)), 9)}
m = re.search(r"\(([0-9.]+) \+ ([0-9.]+) \* Burns\);", look)
got["SootLeft"] = float(m.group(1))
shares += abs(float(m.group(1)) + float(m.group(2)) - 1.0)
bad = [f"{n}: the paint has {got[n]}, LandVeil.h {is_[n]}" for n in is_ if abs(got[n] - is_[n]) > 1e-9]
if abs(shares - 1.0) > 1e-9: bad.append("the open light's two shares are not one")
bad += wrong
print("\n".join("FAILED: " + b for b in bad) if bad else "the paint's numbers are LandVeil's")
sys.exit(1 if bad else 0)
PY
if command -v glslangValidator > /dev/null; then (cd "$ROOT" && python3 Tools/battle_fire/chip_check.py veil); else echo "(no glslangValidator here: the chip's sums are not compiled)"; fi
