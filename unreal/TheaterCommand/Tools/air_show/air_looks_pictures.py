#!/usr/bin/env python3
"""
The before and after sheets for the aircraft's looks of 11 December 2026 (Brian's raid of 10 December on his Play build,
items 5, 6, 7, 11 and 12 of his list), from what air_looks_test wrote:

  air_looks_test <Source/TheaterCommand> <Content> <folder> [painting.rgba width height]
  python3 Tools/air_show/air_looks_pictures.py <folder> <Content/Data/Campaign/unit-table.json> [out folder]

Writes into the out folder (the picture folder if none given):
  props-before-after.png       an airscrew close to (a B-17's 3.5 m disc at 50 m, three times) and far off (at 300 m,
                               24 times), over the sky: what Brian saw (the modeller's blur disc drawn solid), the
                               "flyPropSpin" smear, and the soft disc of "flyPropSoft"; far off, the solid disc and the
                               "flyPropBlur" haze.
  noseart-before-after.png     the B-17's port panel: before, her bare paint (the row noseArt off, the grey chequer of
                               P48 behind it); after, the painting laid on her skin cell by cell ("flyNoseArtSkin").
  hits-after.png               a machine-gun round's, a 20 mm shell's and a heavy shell's mark as "flyHitSkin" lays them
                               on her olive (before: nothing, M_HitMark not in the repository); the air runs left to right.
  spitfire-roundel-drape.png   the Spitfire's upper wing roundel seen edge on along the span, in its own frame
                               (heights three times): the flat disc standing off the camber, and laid on it ("flyMarkFit").
  sweden-roundel-before-after.png  Sweden's mark: before, the hand drawn yellow disc and blue (no crowns) the battle
                               wore; after, the table's close mark, three crowns edged in black on the blue in a yellow ring.
"""

import csv
import json
import os
import sys

from PIL import Image, ImageDraw, ImageFont

SKY = (214, 221, 229)
INK = (24, 26, 30)


def font(size):
    try:
        return ImageFont.load_default(size=size)
    except TypeError:  # (an older PIL: its one small font)
        return ImageFont.load_default()


def ppm(folder, name):
    path = os.path.join(folder, name)
    return Image.open(path).convert('RGB') if os.path.exists(path) else None


def label(draw, at, text, size=15, fill=INK):
    draw.text(at, text, fill=fill, font=font(size))


def props(folder, out):
    near, far = ppm(folder, 'props-near-before-after.ppm'), ppm(folder, 'props-far-before-after.ppm')
    if not near or not far:
        return None
    k = 3
    near = near.resize((near.width * k, near.height * k), Image.LANCZOS)
    far = far.resize((far.width * k, far.height * k), Image.LANCZOS)
    w = max(near.width, far.width) + 40
    sheet = Image.new('RGB', (w, near.height + far.height + 190), SKY)
    d = ImageDraw.Draw(sheet)
    label(d, (20, 10), 'Airscrews close to: a B-17\'s 3.5 m disc at 50 m, over the sky (three times)', 18)
    sheet.paste(near, (20, 40))
    third = near.width // 3
    for i, text in enumerate(['Before: the blur disc drawn solid', 'Before: "flyPropSpin" smear', 'After: "flyPropSoft" (ON)']):
        label(d, (20 + i * third + 12, 40 + near.height + 6), text)
    y = 40 + near.height + 50
    label(d, (20, y), 'Far off: the far shape at 300 m (24 times)', 18)
    sheet.paste(far, (20, y + 30))
    half = far.width // 2
    for i, text in enumerate(['Before: the blur disc drawn solid', 'After: "flyPropBlur" haze (ON)']):
        label(d, (20 + i * half + 12, y + 30 + far.height + 6), text)
    sheet.save(os.path.join(out, 'props-before-after.png'))
    return 'props-before-after.png'


def noseart(folder, out):
    after = ppm(folder, 'noseart-painted.ppm')
    if not after:
        return None
    before = Image.new('RGB', after.size, after.getpixel((2, 2)))
    sheet = Image.new('RGB', (after.width * 2 + 60, after.height + 80), SKY)
    d = ImageDraw.Draw(sheet)
    label(d, (20, 10), 'The B-17\'s port nose panel, seen square on (300 px a metre)', 18)
    sheet.paste(before, (20, 40))
    sheet.paste(after, (after.width + 40, 40))
    label(d, (20 + 10, 40 + after.height + 8), 'Before: bare paint (row noseArt off)')
    label(d, (after.width + 40 + 10, 40 + after.height + 8), 'After: painted on her skin, "flyNoseArtSkin" (ON)')
    sheet.save(os.path.join(out, 'noseart-before-after.png'))
    return 'noseart-before-after.png'


def hits(folder, out):
    pic = ppm(folder, 'strikes.ppm')
    if not pic:
        return None
    sheet = Image.new('RGB', (pic.width + 40, pic.height + 80), SKY)
    d = ImageDraw.Draw(sheet)
    label(d, (20, 10), 'Hits as "flyHitSkin" (ON) lays them on her paint, 250 px a metre; the air runs left to right', 18)
    sheet.paste(pic, (20, 40))
    for at, text in ((60, 'A machine-gun round'), (300, 'A 20 mm shell'), (580, 'A heavy shell')):
        label(d, (20 + at, 40 + pic.height + 8), text)
    sheet.save(os.path.join(out, 'hits-after.png'))
    return 'hits-after.png'


def drape(folder, out):
    path = os.path.join(folder, 'spitfire-roundel-drape.csv')
    if not os.path.exists(path):
        return None
    marks, skin = [], []
    for row in csv.reader(open(path)):
        vals = [float(v) for v in row[1:]]
        (marks if row[0] == 'mark' else skin).append(vals)
    if len(marks) < 50:
        return None

    def sub(a, b):
        return [a[0] - b[0], a[1] - b[1], a[2] - b[2]]

    def dot(a, b):
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]

    def unit(a):
        n = dot(a, a) ** 0.5
        return [a[0] / n, a[1] / n, a[2] / n]

    def cross(a, b):
        return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]

    # (the mark's own frame, as the test laid it: point 0 its middle, 1 its rim toward the nose, 13 a quarter round,
    # 49 the second layer's middle a hair further out)
    mid = marks[0][:3]
    top = unit(sub(marks[1][:3], mid))
    side = unit(sub(marks[13][:3], mid))
    way = unit(cross(top, side))
    if dot(sub(marks[49][:3], mid), way) < 0.0:
        way = [-v for v in way]
    flat = [(dot(sub(m[:3], mid), top), dot(sub(m[:3], mid), way)) for m in marks]
    laid = [(dot(sub(m[3:], mid), top), dot(sub(m[3:], mid), way)) for m in marks]
    under = [(dot(sub(p[:3], mid), top), dot(sub(p[:3], mid), way)) for p in skin]
    under = [u for u in under if u[1] > -0.12 and abs(u[0]) < 1.2]
    scale, tall = 400.0, 3.0
    c0, c1 = min(c for c, _ in flat + laid + under) - 0.05, max(c for c, _ in flat + laid + under) + 0.05
    h0, h1 = min(h for _, h in flat + laid + under) - 0.02, max(h for _, h in flat + laid + under) + 0.02
    w, h = int((c1 - c0) * scale) + 40, int((h1 - h0) * scale * tall) + 140

    def at(c, z):
        # (the nose to the right, out from the skin up)
        return 20 + (c - c0) * scale, 50 + (h1 - z) * scale * tall

    sheet = Image.new('RGB', (w, h), SKY)
    d = ImageDraw.Draw(sheet)
    label(d, (20, 10), 'The Spitfire\'s upper wing roundel (1.42 m) edge on along the span; heights x3, nose right', 15)
    for c, z in under:
        x, y = at(c, z)
        d.ellipse((x - 2.5, y - 2.5, x + 2.5, y + 2.5), fill=(110, 114, 100))
    for (fc, fz), (lc, lz) in zip(flat, laid):
        x, y = at(fc, fz)
        d.ellipse((x - 2.5, y - 2.5, x + 2.5, y + 2.5), fill=(200, 40, 30))
        x, y = at(lc, lz)
        d.ellipse((x - 2.5, y - 2.5, x + 2.5, y + 2.5), fill=(30, 70, 190))
    most = max(f[1] - l[1] for f, l in zip(flat, laid))
    label(d, (20, h - 64), 'grey: the wing\'s upper skin under the roundel\'s middle', 15)
    label(d, (20, h - 44), 'red: the flat roundel (before): its rim stands up to %.1f cm off the camber' % (most * 100.0), 15)
    label(d, (20, h - 24), 'blue: laid on the skin, "flyMarkFit" (ON)', 15)
    sheet.save(os.path.join(out, 'spitfire-roundel-drape.png'))
    return 'spitfire-roundel-drape.png'


def hexrgb(c):
    return tuple(int(c[i:i + 2], 16) for i in (0, 2, 4))


def insignia(d, cx, cy, r, layers):
    for layer in layers:
        c = hexrgb(layer['c'])
        if 'ring' in layer:
            inner, outer = layer['ring']
            d.ellipse((cx - outer * r, cy - outer * r, cx + outer * r, cy + outer * r), fill=c)
            if inner > 0.0:
                d.ellipse((cx - inner * r, cy - inner * r, cx + inner * r, cy + inner * r), fill=SKY)
        elif 'rect' in layer:
            ax, bx, ay, by = layer['rect']
            # (y up: the top two crowns over the one)
            d.rectangle((cx + ax * r, cy - by * r, cx + bx * r, cy - ay * r), fill=c)


def sweden(table, out):
    swe = json.load(open(table))['countries']['SWE']
    before = [{'ring': [0.0, 1.0], 'c': 'F2C200'}, {'ring': [0.0, 0.82], 'c': '006AA7'}]  # CampaignMiniatures' hand drawn SWE
    r = 150
    sheet = Image.new('RGB', (2 * (2 * r + 60) + 20, 2 * r + 150), SKY)
    d = ImageDraw.Draw(sheet)
    label(d, (20, 10), 'Sweden\'s mark under a wing (top toward the leading edge)', 18)
    insignia(d, 30 + r + 30, 50 + r, r, before)
    insignia(d, 30 + 3 * r + 90, 50 + r, r, swe['insignia'])
    label(d, (30, 2 * r + 70), 'Before: the battle\'s hand drawn mark,\nno crowns, blue at 0.82')
    label(d, (30 + 2 * r + 60, 2 * r + 70), 'After: the table\'s close mark: three crowns\nedged in black, blue to 0.92 (hhogman.se)')
    sheet.save(os.path.join(out, 'sweden-roundel-before-after.png'))
    return 'sweden-roundel-before-after.png'


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    folder, table = sys.argv[1], sys.argv[2]
    out = sys.argv[3] if len(sys.argv) > 3 else folder
    os.makedirs(out, exist_ok=True)
    made = [m for m in (props(folder, out), noseart(folder, out), hits(folder, out), drape(folder, out), sweden(table, out)) if m]
    for m in made:
        print('wrote', os.path.join(out, m))
    return 0


if __name__ == '__main__':
    sys.exit(main())
