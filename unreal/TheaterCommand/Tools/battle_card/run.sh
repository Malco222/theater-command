#!/bin/bash
# The title card a land battle opens behind (tc.Speed.BattleCard), checked in the cloud: when it lifts, over the frames of
# 25 openings out of the Mac's logs (card_test.cpp, openings.txt); and the card itself, drawn by its own OnPaint
# (card_look.cpp).   bash Tools/battle_card/run.sh [folder for the pictures]   (about 20 s)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SRC="$ROOT/Source/TheaterCommand"
SCREEN="$ROOT/Tools/land_screen"
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' EXIT
SHOW="${1:-$OUT/show}"; mkdir -p "$SHOW"
STRICT="-std=c++20 -Wall -Wextra -Wshadow -Werror"
# The battle screens' stand-in for Slate, and the few words of it that the card is the first to use.
cp -r "$SCREEN/shim" "$OUT/shim"
python3 -I - "$OUT/shim" "$SCREEN/land_screen_look.cpp" "$OUT/cut_measure.inl" <<'PY'
import sys
shim, look, cut = sys.argv[1:]
def add(name, has, at, more):
    text = open(f'{shim}/{name}', encoding='utf8').read()
    if has not in text:
        assert text.count(at) == 1, (name, at)
        text = text.replace(at, more)
        open(f'{shim}/{name}', 'w', encoding='utf8').write(text)
add('CoreMinimal.h', 'ToSharedRef', '\tT* operator->() const { return P.get(); }\n\tT& operator*() const { return *P; }\n\tT* Get() const { return P.get(); }\n};\ntemplate <class T> using TSharedRef',
    '\tTSharedPtr ToSharedRef() const { return *this; }\n\tT* operator->() const { return P.get(); }\n\tT& operator*() const { return *P; }\n\tT* Get() const { return P.get(); }\n};\n'
    'template <class T> struct TWeakPtr { std::weak_ptr<T> W; TWeakPtr() = default; TWeakPtr(const TSharedPtr<T>& Of) : W(Of.P) {} TSharedPtr<T> Pin() const { return TSharedPtr<T>(W.lock()); } };\n'
    'template <class T> using TSharedRef')
add('ShimSlate.h', 'HitTestInvisible', 'enum class EVisibility : uint8 { Visible };', 'enum class EVisibility : uint8 { Visible, HitTestInvisible };\nenum class EInvalidateWidgetReason : uint8 { Paint };\nclass SLeafWidget;\nusing SWidget = SLeafWidget;')
add('ShimSlate.h', 'void Invalidate(', '\tvoid SetVisibility(EVisibility) {}\n', '\tvoid SetVisibility(EVisibility) {}\n\tvoid Invalidate(EInvalidateWidgetReason) {}\n')
text = open(look, encoding='utf8').read()
a = text.index('std::wstring FCommandLine::Given;')
# (the stand-ins' own numbers and the letters' widths; what stands between them is the land battle's state, which the card has nothing to do with)
own, wide = text[a:text.index('\n\n', a)], text[text.index('bool FSlateFontMeasure::Load(', a):text.index('int main(', a)]
open(cut, 'w', encoding='utf8').write('#include <fstream>\n#include <set>\n' + (own + '\n\n' + wide).replace('std::set<std::wstring> FLandLive::On;\n', ''))
PY
python3 "$SCREEN/widths.py" "$ROOT/Content/Fonts" "$OUT/widths.txt"
for CXX in g++ clang++; do
  command -v $CXX >/dev/null || continue
  MORE=""; [ $CXX = clang++ ] && MORE="-Wshadow-field"
  $CXX $STRICT $MORE -Wconversion -Wno-sign-conversion -O1 -I"$SRC" "$HERE/card_test.cpp" -o "$OUT/card_test"
  echo "$CXX:"; "$OUT/card_test" "$HERE/openings.txt" | tail -2
  $CXX $STRICT -Wno-unused-parameter -O1 -I"$OUT/shim" -I"$OUT" -I"$SRC" "$HERE/card_look.cpp" -o "$OUT/card_look"
done
draw() { local name="$1"; shift; "$OUT/card_look" "$OUT/widths.txt" "$ROOT/Content/" "$OUT/$name.txt" "$@"; python3 "$SCREEN/picture.py" "$OUT/$name.txt" - "$SHOW/$name.png" "${CARD_SCALE:-2.5}"; }
WAIT="GETTING THE BATTLEFIELD READY"
draw card-normandy "The hedgerows before Le Mesnil" "July 1944" "$WAIT" 1
draw card-clears "The Battle of Vinnitsa" "June 1944" "$WAIT" 0.5
draw card-long "A battle of your own: the eastern suburbs of Kharkov before the thaw" "January 1943" "GETTING THE BATTLEFIELD READY: 1,234 SHADERS LEFT" 1
draw card-small "A battle of your own: Orel in deep winter" "January 1943" "$WAIT" 1 640 420
echo "the card's pictures: $SHOW"
