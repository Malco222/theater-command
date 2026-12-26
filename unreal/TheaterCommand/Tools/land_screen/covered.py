"""Words of a drawn battle screen that something drawn later lies over: covered.py <drawn.txt> ...

The screens' own check (the last lines of land_screen_look and air_screen_look) knows buttons only. This one reads what
run.sh wrote (<name>.txt) for the land or the air battle's screen and names every word that a later plate or later words
run over by more than 2 units, and every word that leaves the screen. Not every line is a fault: the pointer's own
card, a new general's note and the end card lie over what is under them on purpose, and the units' labels stand in the
field under the messages."""
import sys
from pathlib import Path

from PIL import ImageFont

FONTS = Path(__file__).resolve().parents[2] / "Content" / "Fonts"
FINE = 4  # (letters measured at four times their size, for the fractions)
fonts = {}


def pieces(file):
    lines = Path(file).read_text(encoding="utf-8").splitlines()
    size = [float(v) for v in lines[0].split()[1:3]]
    words, plates = [], []
    for turn, line in enumerate(lines[1:]):
        said = ""
        if "\t" in line:
            line, said = line.split("\t", 1)
        p = line.split()
        if p[0] not in "tb" or float(p[5]) <= 0.02:
            continue
        order, x, y, w, h = (int(p[1]), turn), *(float(v) for v in p[6:10])
        if p[0] == "b":
            if float(p[5]) > 0.25:
                plates.append((order, (x, y, x + w, y + h)))
        elif said.strip():
            em = float(p[11]) * 96 / 72
            face = fonts.setdefault((p[10], round(em, 2)), ImageFont.truetype(str(FONTS / p[10]), em * FINE, layout_engine=ImageFont.Layout.BASIC))
            wide = face.getlength(said) / FINE + len(said) * int(p[12]) * em / 1000
            _, top, _, foot = face.getbbox(said)
            words.append((order, (x, y + top / FINE, x + wide, y + foot / FINE), said))
    return size, words, plates


def over(a, b):
    w, h = min(a[2], b[2]) - max(a[0], b[0]), min(a[3], b[3]) - max(a[1], b[1])
    return (w, h) if w > 2 and h > 2.5 else None


def faults(file):
    size, words, plates = pieces(file)
    for k, (order, box, said) in enumerate(words):
        at = f"at {box[0]:.0f},{box[1]:.0f}"
        if box[0] < -1 or box[1] < -1 or box[2] > size[0] + 1 or box[3] > size[1] + 1:
            yield f'off the screen: "{said}" {at}'
        for _, other, theirs in words[k + 1:]:
            if lies := over(box, other):
                yield f'words on words: "{said}" and "{theirs}" {at}, {lies[0]:.0f} by {lies[1]:.0f}'
        for theirs, plate in plates:
            if theirs > order and (lies := over(box, plate)):
                yield f'under a plate: "{said}" {at}, {lies[0]:.0f} by {lies[1]:.0f}'


for drawn in sys.argv[1:]:
    found = sorted(set(faults(drawn)))
    print(f"{Path(drawn).stem}: {len(found)}")
    for one in found:
        print("   ", one)
