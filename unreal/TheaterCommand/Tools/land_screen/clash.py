# Where words on a drawn battle screen are written over other words: reads what run.sh wrote (<out>/<name>.txt), measures
# every line with the game's own fonts and names each pair that meets. A unit's name under an open card or a staff note's
# paper is named too: look at the picture for those. Exits 1 where a pair is found.
# Usage: python3 clash.py <out>/<name>.txt ...

import math
import sys
from pathlib import Path

from PIL import ImageFont

FONTS = Path(__file__).resolve().parents[2] / "Content/Fonts"


def words(path, fonts={}):
    out = []
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        head, _, said = line.partition("\t")
        p = head.split()
        if p[0] != "t" or float(p[5]) <= 0.25 or not said.strip():
            continue
        em = float(p[11]) * 96 / 72
        font = fonts.setdefault((p[10], em), ImageFont.truetype(str(FONTS / p[10]), em, layout_engine=ImageFont.Layout.BASIC))
        wide = sum(math.ceil(font.getlength(letter) - 0.05) + int(p[12]) * em / 1000 for letter in said)
        out.append((float(p[6]), float(p[7]), wide, em * 1.1, said))
    return out


found = 0
for path in sys.argv[1:]:
    said = words(path)
    here = 0
    for k, a in enumerate(said):
        for b in said[k + 1:]:
            over = min(a[0] + a[2], b[0] + b[2]) - max(a[0], b[0])
            down = min(a[1] + a[3], b[1] + b[3]) - max(a[1], b[1])
            if over > 3 and down > 4:
                here += 1
                print(f"  {Path(path).name}: \"{a[4][:60]}\" and \"{b[4][:60]}\" meet, {over:.0f} by {down:.0f}")
    found += here
    print(f"{Path(path).name}: {len(said)} lines, {here} pairs meet")
sys.exit(1 if found else 0)
