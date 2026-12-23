"""The names on the general's screen before and after, one over the other: picture.py scene.txt out.png [field.jpg]"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

FONTS = Path(__file__).resolve().parents[2] / "Content/Fonts"
BOLD = ImageFont.truetype(str(FONTS / "CourierPrime-Bold.ttf"), 15)
SMALL = ImageFont.truetype(str(FONTS / "CourierPrime-Regular.ttf"), 14)
NEWS = ["1st Panzer Division is in action.", "28th Panzer Division has been heard moving in the woods.", "28th Panzer Division has gone to ground in the woods."]


def screen(names, now, field):
    im = Image.new("RGB", (1441, 330), "#6f7a62")
    if field:
        # (the field under the names, from lower down in the picture, where none stands)
        im.paste(Image.open(field).convert("RGB").crop((0, 300, 1441, 630)))
    d = ImageDraw.Draw(im, "RGBA")
    d.rectangle((0, 0, 1441, 66), fill="#2A1C12")
    d.line((0, 66, 1441, 66), fill="#B08D57")
    for n in names:
        x, y = (n[2], n[3]) if now else (n[0], n[1])
        wx, wy, w, edge, mine, word = n[4], n[5], n[6], n[7], n[8], n[9]
        paper, ink = ("#CDBE9B", "#2B2118") if mine else ("#6E7B85", "#EDE6D6")
        if not edge:
            d.line((wx + w / 2, wy + 60, min(max(wx + w / 2, x + 6), x + w - 6), y + 21), fill="#B08D57" if mine else "#6E7B85", width=2)
        d.rectangle((x, y, x + w, y + 20), fill=paper)
        d.rectangle((x, y + 21, x + w, y + 23), fill="#EDE6D6" if not mine else "#B08D57")
        d.text((x + 6, y + 3), word, font=BOLD, fill=ink)
        if mine:
            d.rectangle((x + w - 53, y, x + w, y + 20), fill="#5D4C37")
            d.text((x + w - 48, y + 3), "STAFF", font=BOLD, fill="#EDE6D6")
    for k, said in enumerate(NEWS):
        w = d.textlength(said, font=SMALL)
        d.rectangle((18, 70 + 20 * k, 34 + w, 89 + 20 * k), fill=(42, 28, 18, [224, 180, 135][k]))
        d.text((26, 73 + 20 * k), said, font=SMALL, fill=(237, 230, 214, [255, 204, 153][k]))
    d.rectangle((1252, 74, 1425, 104), fill=(5, 4, 3, 204))
    d.text((1260, 82), "VIEWS", font=SMALL, fill="#A89F8D")
    for k in range(4):
        d.rectangle((1309 + 28 * k, 78, 1333 + 28 * k, 100), fill="#2A1C12", outline="#5D4C37")
        d.text((1317 + 28 * k, 82), str(k + 1), font=SMALL, fill="#A89F8D")
    return im


names = []
for line in open(sys.argv[1]):
    part = line.split(None, 9)
    names.append([float(v) for v in part[:7]] + [part[7] == "1", part[8] == "1", part[9].strip()])
field = sys.argv[3] if len(sys.argv) > 3 and sys.argv[3] else None
both = Image.new("RGB", (1441, 670), "white")
both.paste(screen(names, False, field), (0, 0))
both.paste(screen(names, True, field), (0, 340))
both.save(sys.argv[2])
