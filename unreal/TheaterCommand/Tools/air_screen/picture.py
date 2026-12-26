"""What the air battle's screen drew, as a picture: picture.py <drawn.txt> <out.png> [scale]

The screen's own pieces (boxes, words, lines) at their places. The sky under them is a plain drawing: clouds from a fixed
throw and every aircraft of the battle as a small shape where the strategy camera sees it."""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

FONTS = Path(__file__).resolve().parents[2] / "Content/Fonts"
SCALE = float(sys.argv[3]) if len(sys.argv) > 3 else 1.25
FLAGS = {"USA": ("#B22234", "#FFFFFF", "#3C3B6E"), "GER": ("#222222", "#FFFFFF", "#9B1C1C"), "JPN": ("#FFFFFF", "#C8102E", "#FFFFFF"), "JAP": ("#FFFFFF", "#C8102E", "#FFFFFF"), "UK": ("#1F3A7A", "#FFFFFF", "#B22234")}


def sky(wide, pitch, focal):
    w, h = wide
    level = h / 2 + math.tan(math.radians(pitch)) * focal * SCALE
    y = np.arange(h, dtype=np.float32)[:, None]
    up = np.clip((level - y) / h, 0, 1)
    down = np.clip((y - level) / h, 0, 1)
    top, haze, deck = np.array((84, 108, 134)), np.array((176, 186, 192)), np.array((150, 160, 168))
    row = np.where(y < level, haze + (top - haze) * np.sqrt(up), haze + (deck - haze) * np.clip(down * 3, 0, 1))
    rng = np.random.default_rng(238)
    lump = np.zeros((h // 8 + 1, w // 8 + 1), dtype=np.float32)
    for n, amp in ((6, 1.0), (14, 0.6), (34, 0.35), (80, 0.2)):
        small = Image.fromarray((rng.random((max(2, n * h // w * 3), n)) * 255).astype(np.uint8))
        lump += amp * np.asarray(small.resize((lump.shape[1], lump.shape[0]), Image.BICUBIC), dtype=np.float32) / 255
    lump = np.asarray(Image.fromarray(lump).resize((w, h), Image.BILINEAR))
    cloud = np.clip((lump - 1.05) * 2.2, 0, 1) * np.where(y > level + 6, 1.0, 0.25)
    out = row[:, None, :] if row.ndim == 2 and row.shape[1] == 3 else row.reshape(h, 1, 3)
    out = out + (np.array((226, 228, 226)) - out) * cloud[..., None] * 0.85
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))


def main():
    lines = Path(sys.argv[1]).read_text(encoding="utf-8").splitlines()
    size = [float(v) for v in lines[0].split()[1:]]
    wide = (int(size[0] * SCALE), int(size[1] * SCALE))
    im = sky(wide, size[3], size[4])
    d = ImageDraw.Draw(im, "RGBA")
    fonts = {}
    for line in lines[1:]:
        words = ""
        if "\t" in line:
            line, words = line.split("\t", 1)
        p = line.split()
        if p[0] == "p":
            q = [float(v) * SCALE for v in p[4:]]
            nose, tail, right, left, fin = [(q[k], q[k + 1]) for k in range(0, 10, 2)]
            ink = (70, 74, 60, 255) if p[1] == "0" else (58, 66, 74, 255)
            span = math.dist(right, left)
            body = max(1, round(span * 0.09))
            d.line((nose, tail), fill=ink, width=body)
            d.line((right, left), fill=ink, width=max(1, round(span * 0.07)))
            d.line((tail, fin), fill=ink, width=max(1, round(span * 0.05)))
            if p[3] == "1":
                d.line((tail, (tail[0] + span, tail[1] - 2 * span)), fill=(40, 36, 32, 160), width=max(2, round(span * 0.3)))
            continue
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
                if p[10][5:] == "USA":  # (three bands of these read as the Netherlands' flag)
                    deep, half = (box[3] - box[1] + 1) / 7, (box[2] - box[0]) * 2 // 5
                    for k in range(7):
                        d.rectangle((box[0], round(box[1] + k * deep), box[2], round(box[1] + (k + 1) * deep) - 1), fill="#FFFFFF" if k % 2 else "#B22234")
                    d.rectangle((box[0], box[1], box[0] + half, round(box[1] + 4 * deep) - 1), fill="#3C3B6E")
                    continue
                if p[10][5:] in ("JPN", "JAP"):
                    d.rectangle(box, fill="#FFFFFF")
                    mid, rise, wide = (box[0] + box[2]) / 2, (box[1] + box[3]) / 2, (box[3] - box[1]) * 0.3
                    d.ellipse((mid - wide, rise - wide, mid + wide, rise + wide), fill="#C8102E")
                    continue
                third = (box[3] - box[1] + 1) / 3
                for k, tint in enumerate(FLAGS.get(p[10][5:], ("#888888", "#FFFFFF", "#444444"))):
                    d.rectangle((box[0], round(box[1] + k * third), box[2], round(box[1] + (k + 1) * third) - 1), fill=tint)
                continue
            d.rectangle(box, fill=ink)
            continue
        em = float(p[11]) * 96 / 72 * SCALE
        font = fonts.setdefault((p[10], round(em, 2)), ImageFont.truetype(str(FONTS / p[10]), em, layout_engine=ImageFont.Layout.BASIC))
        at = x * SCALE
        for letter in words:
            d.text((at, y * SCALE), letter, font=font, fill=ink)
            at += font.getlength(letter) + 0.2 + int(p[12]) * em / 1000
    im.save(sys.argv[2])


main()
