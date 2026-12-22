#!/usr/bin/env python3
"""
The pictures of "Close airscrews as film shows them" (the Battle rules card's row flyPropFilm; release 2 pass 2 item 3,
Brian's "close airscrews look frozen"), from what air_prop_film_test wrote:

  air_prop_film_test <Source/TheaterCommand> <Content> <folder>
  python3 Tools/air_show/air_prop_film_pictures.py <folder> [out folder]

Writes into the out folder (the picture folder if none given):
  film-frames.png              six frames in a row, one after another: the soft disc of flyPropSoft at 40 fps; the film
                               disc at 30, 40 and 48 fps over the overcast, and at 40 over the sea; and a sharp blade
                               drawn at its true angle at 1,250 turns a minute and 40 fps (what a still airscrew's
                               blades would do: they jump about and freeze in every still).
  strobe-angles.png            how far a true three-bladed airscrew seems to turn from one frame to the next, by its
                               speed, at 30, 40 and 48 fps (the wagon wheel), against the film disc's steady step.
  b17-dead-engine-before-after.png  the finer B-17 from behind and above her left wing, about 45 m off, engine 2 stopped
                               and feathered, as in Brian's bremen-b17-10-dead-engine still: before (the soft disc and
                               the still blades) and after (the film disc and the feathered blades with their tips), two
                               frames at 40 fps each, and the engines close up three times.
These are the cloud painter's pictures (not an Unreal render): the shapes and the alpha the game lays, painted over the
sky as the scene blends them.
"""

import csv
import os
import sys

from PIL import Image, ImageDraw, ImageFont

SURFACE = (255, 255, 255)
TEXT = (25, 25, 25)
TEXT_2 = (102, 102, 102)
GRID = (231, 231, 231)
SERIES_1 = (37, 125, 224)   # the true airscrew's seeming step (blue)
SERIES_2 = (244, 114, 48)   # the film disc's drawn step (orange)
BAND = (238, 238, 238)


def font(size):
    try:
        return ImageFont.load_default(size=size)
    except TypeError:  # (an older PIL: its one small font)
        return ImageFont.load_default()


def frames_sheet(folder, out):
    sheet = Image.open(os.path.join(folder, "film-frames.ppm")).convert("RGB")
    scale = 2
    sheet = sheet.resize((sheet.width * scale, sheet.height * scale), Image.NEAREST)
    rows = [
        "Before: the soft disc (flyPropSoft), 40 fps",
        "After: the film disc, 30 fps",
        "After: the film disc, 40 fps",
        "After: the film disc, 48 fps",
        "After: the film disc over the sea, 40 fps",
        "A sharp blade, true angle, 1,250 rpm, 40 fps",
    ]
    cell = sheet.height // len(rows)
    left, top = 330, 70
    img = Image.new("RGB", (left + sheet.width + 20, top + sheet.height + 60), SURFACE)
    d = ImageDraw.Draw(img)
    d.text((20, 18), "Close airscrews frame by frame (B-17, 3.5 m disc, 50 m off, square on)", fill=TEXT, font=font(22))
    for c in range(6):
        d.text((left + c * cell + cell // 2 - 30, top - 26), f"frame {c + 1}", fill=TEXT_2, font=font(16))
    for r, name in enumerate(rows):
        d.text((20, top + r * cell + cell // 2 - 10), name, fill=TEXT, font=font(16))
    img.paste(sheet, (left, top))
    d.text((20, top + sheet.height + 18),
           "The film disc's sweeps step 22.8, 17.1 and 14.25 degrees a frame: seen to turn, never a blade; the true airscrew turns 125 to 260 degrees a frame at 30 to 48 fps.",
           fill=TEXT_2, font=font(15))
    img.save(os.path.join(out, "film-frames.png"))


def strobe_chart(folder, out):
    rpm, steps, drawn = [], {30: [], 40: [], 48: []}, {}
    with open(os.path.join(folder, "angles.csv"), newline="") as f:
        for row in csv.DictReader(f):
            if row["rpm"] == "drawn":
                drawn = {30: float(row["fps30"]), 40: float(row["fps40"]), 48: float(row["fps48"])}
                continue
            rpm.append(float(row["rpm"]))
            for fps in steps:
                steps[fps].append(float(row[f"fps{fps}"]))
    W, panel_h, left, right, top = 1180, 230, 90, 190, 80
    gap = 40
    H = top + 3 * panel_h + 2 * gap + 110
    img = Image.new("RGB", (W, H), SURFACE)
    d = ImageDraw.Draw(img)
    d.text((20, 16), "How far a B-17's airscrew seems to turn each frame (three blades: the step less whole blade spacings)", fill=TEXT, font=font(21))
    d.text((20, 46), "Blue: the true airscrew, by its speed.  Orange: the film disc's sweeps (flyPropFilm), the same at every speed.", fill=TEXT_2, font=font(16))
    x0, x1 = rpm[0], rpm[-1]
    pw = W - left - right

    def X(v):
        return left + (v - x0) / (x1 - x0) * pw

    for i, fps in enumerate((30, 40, 48)):
        py = top + i * (panel_h + gap)

        def Y(v):
            return py + (60.0 - v) / 120.0 * panel_h

        # (the B-17's cruise, 2,000 to 2,300 engine rpm through her 0.5625 gearing)
        d.rectangle([X(1125), py, X(1294), py + panel_h], fill=(246, 246, 246))
        # (the band where it seems still or slow: under 8 degrees a frame either way)
        d.rectangle([left, Y(8), left + pw, Y(-8)], fill=BAND)
        for g in (-60, -30, 0, 30, 60):
            d.line([left, Y(g), left + pw, Y(g)], fill=GRID, width=1)
            d.text((left - 40, Y(g) - 8), f"{g:+d}" if g else "0", fill=TEXT_2, font=font(14))
        pts = [(X(r), Y(s)) for r, s in zip(rpm, steps[fps])]
        # (break the line where it wraps from +60 to -60: no false vertical stroke)
        run = [pts[0]]
        for a, b, sa, sb in zip(pts, pts[1:], steps[fps], steps[fps][1:]):
            if abs(sb - sa) > 60:
                if len(run) > 1:
                    d.line(run, fill=SERIES_1, width=2)
                run = [b]
            else:
                run.append(b)
        if len(run) > 1:
            d.line(run, fill=SERIES_1, width=2)
        d.line([left, Y(drawn[fps]), left + pw, Y(drawn[fps])], fill=SERIES_2, width=2)
        d.text((left + pw + 10, Y(drawn[fps]) - 18), "film disc", fill=TEXT, font=font(14))
        d.text((left + pw + 10, Y(drawn[fps]) + 0), f"{drawn[fps]:.1f} deg a frame", fill=TEXT, font=font(14))
        d.text((left + pw + 10, Y(0) + 14), "seen still or slow", fill=TEXT_2, font=font(13))
        d.text((left + pw + 10, Y(0) + 30), "(under 8 either way)", fill=TEXT_2, font=font(13))
        d.text((left + 6, py + 4), f"{fps} fps", fill=TEXT, font=font(18))
        d.text((X(1125) + 4, py + 4), "B-17 cruise", fill=TEXT_2, font=font(13))
    base = top + 3 * panel_h + 2 * gap
    for r in range(900, 1401, 100):
        d.line([X(r), base + 2, X(r), base + 8], fill=TEXT_2, width=1)
        d.text((X(r) - 16, base + 10), f"{r}", fill=TEXT_2, font=font(14))
    d.text((left + pw // 2 - 170, base + 32), "airscrew turns a minute (engine rpm x 0.5625)", fill=TEXT, font=font(15))
    d.text((20, base + 66), "Degrees a frame, -60 to +60: past 30 either way the eye reads it as turning both ways at once.", fill=TEXT_2, font=font(15))
    img.save(os.path.join(out, "strobe-angles.png"))


def b17_sheet(folder, out):
    names = [("before", 1), ("before", 2), ("after", 1), ("after", 2)]
    ims = {}
    for when, frame in names:
        path = os.path.join(folder, f"b17-dead-engine-{when}-frame{frame}.ppm")
        ims[(when, frame)] = Image.open(path).convert("RGB")
    full = ims[("before", 1)]
    crop_box = (320, 270, 630, 345)
    cw, ch = (crop_box[2] - crop_box[0]) * 3, (crop_box[3] - crop_box[1]) * 3
    half = (full.width // 2, full.height // 2)
    pad, label = 20, 34
    W = pad * 3 + half[0] + cw
    H = 60 + 4 * (max(half[1], ch) + label + pad)
    img = Image.new("RGB", (W, H), SURFACE)
    d = ImageDraw.Draw(img)
    d.text((pad, 16), "The finer B-17, engine 2 stopped and feathered (as bremen-b17-10-dead-engine), 45 m off, two frames at 40 fps", fill=TEXT, font=font(20))
    y = 60
    for when, frame in names:
        im = ims[(when, frame)]
        what = "Before (flyPropSoft's disc, the still blades)" if when == "before" else "After (flyPropFilm: the film disc, the feathered blades' yellow tips)"
        d.text((pad, y), f"{what}, frame {frame}", fill=TEXT, font=font(16))
        img.paste(im.resize(half, Image.LANCZOS), (pad, y + label))
        img.paste(im.crop(crop_box).resize((cw, ch), Image.NEAREST), (pad * 2 + half[0], y + label))
        y += max(half[1], ch) + label + pad
    img.save(os.path.join(out, "b17-dead-engine-before-after.png"))


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    folder = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else folder
    os.makedirs(out, exist_ok=True)
    frames_sheet(folder, out)
    strobe_chart(folder, out)
    b17_sheet(folder, out)
    print(f"air_prop_film_pictures: film-frames.png, strobe-angles.png, b17-dead-engine-before-after.png in {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
