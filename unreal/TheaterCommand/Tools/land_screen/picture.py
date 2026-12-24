"""What the battle's screen drew, as a picture: picture.py <drawn.txt> <battle folder or -> <out.png> [scale]

The screen's own pieces (boxes, words, lines) at their places, at the Mac's two pixels a point. The field under them is a
plain drawing of the battle's ground from the general's own view, so the words are judged over something like the field."""
import json
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

FONTS = Path(__file__).resolve().parents[2] / "Content/Fonts"
SCALE = float(sys.argv[4]) if len(sys.argv) > 4 else 2.0
FLAGS = {"USA": ("#B22234", "#FFFFFF", "#3C3B6E"), "GER": ("#222222", "#FFFFFF", "#9B1C1C"), "SOV": ("#B0221C", "#B0221C", "#E2B13C"), "UK": ("#1F3A7A", "#FFFFFF", "#B22234")}


def field(folder, size, eye, land):
    w, h = int(size[0]), int(size[1])
    ex, ey, ez, ax, ay, az, focal = eye
    fw, fh, cols, rows = land[0], land[1], int(land[2]), int(land[3])
    head = json.loads((Path(folder) / "header.json").read_text())["field"]
    kinds = np.array(head["ground"]).reshape(rows, cols)
    names = [str(g.get("kind", g.get("key", g))) if isinstance(g, dict) else str(g) for g in head["grounds"]]
    paint = {"wood": (52, 66, 38), "forest": (48, 62, 36), "hedge": (70, 84, 48), "water": (74, 92, 98), "river": (74, 92, 98), "road": (150, 136, 108), "town": (128, 116, 100), "build": (128, 116, 100)}
    table = np.array([next((c for k, c in paint.items() if k in n.lower()), (112 + 7 * (i % 4), 112 + 5 * (i % 3), 72)) for i, n in enumerate(names)], dtype=np.uint8)
    rl = math.hypot(ax, ay)
    r = (ay / rl, -ax / rl, 0.0)
    u = (r[1] * az, -r[0] * az, r[0] * ay - r[1] * ax)
    s = -1.0 if u[2] < 0 else 1.0
    gx, gy = np.meshgrid((np.arange(w) - w / 2) / focal, -(np.arange(h) - h / 2) / focal)
    d = [ax + gx * r[0] + gy * s * u[0], ay + gx * r[1] + gy * s * u[1], az + gy * s * u[2]]
    ground = float(np.median(head["height"])) if head.get("height") else 0.0
    with np.errstate(divide="ignore", invalid="ignore"):
        t = np.where(d[2] < -1e-4, (ground - ez) / d[2], np.inf)
    out = np.zeros((h, w, 3), dtype=np.uint8)
    out[:] = (168, 172, 168)
    seen = np.isfinite(t) & (t < 9000)
    px, py = ex + d[0] * np.where(seen, t, 0), ey + d[1] * np.where(seen, t, 0)
    on = seen & (px >= 0) & (py >= 0) & (px < fw) & (py < fh)
    out[seen] = (118, 116, 82)
    out[on] = table[kinds[(py[on] / fh * rows).astype(int), (px[on] / fw * cols).astype(int)]]
    return Image.fromarray(out)


def main():
    lines = Path(sys.argv[1]).read_text(encoding="utf-8").splitlines()
    size = [float(v) for v in lines[0].split()[1:]]
    eye = [float(v) for v in lines[1].split()[1:]]
    land = [float(v) for v in lines[2].split()[1:]]
    wide = (int(size[0] * SCALE), int(size[1] * SCALE))
    im = field(sys.argv[2], size, eye, land).resize(wide, Image.BILINEAR) if sys.argv[2] != "-" else Image.new("RGB", wide, "#8b8a66")
    d = ImageDraw.Draw(im, "RGBA")
    fonts = {}
    for line in lines[3:]:
        words = ""
        if "\t" in line:
            line, words = line.split("\t", 1)
        p = line.split()
        kind, ink = p[0], (int(p[2]), int(p[3]), int(p[4]), int(round(float(p[5]) * 255)))
        if ink[3] == 0:
            continue
        if kind == "l":
            pts = [float(v) * SCALE for v in p[7:]]
            d.line(list(zip(pts[::2], pts[1::2])), fill=ink, width=max(1, round(float(p[6]) * SCALE)), joint="curve")
            continue
        x, y, w, h = (float(v) for v in p[6:10])
        if kind == "b":
            box = (round(x * SCALE), round(y * SCALE), round((x + w) * SCALE) - 1, round((y + h) * SCALE) - 1)
            if box[2] < box[0] or box[3] < box[1]:
                continue
            if len(p) > 10 and p[10].startswith("flag:"):
                a, b, c = FLAGS.get(p[10][5:], ("#888888", "#FFFFFF", "#444444"))
                third = (box[3] - box[1] + 1) / 3
                for k, tint in enumerate((a, b, c)):
                    d.rectangle((box[0], round(box[1] + k * third), box[2], round(box[1] + (k + 1) * third) - 1), fill=tint)
                continue
            d.rectangle(box, fill=ink)
            continue
        em = float(p[11]) * 96 / 72 * SCALE
        font = fonts.setdefault((p[10], round(em, 2)), ImageFont.truetype(str(FONTS / p[10]), em, layout_engine=ImageFont.Layout.BASIC))
        at = x * SCALE
        for letter in words:
            d.text((at, y * SCALE), letter, font=font, fill=ink)
            at += math.ceil(font.getlength(letter) - 0.05) + int(p[12]) * em / 1000
    im.save(sys.argv[3])


main()
