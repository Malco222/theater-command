#!/usr/bin/env python3
"""sizelook.py: does a land battle look right drawn at 85 hundredths? (Brian's term for row picturesize, 24 December 2026.)

    python3 -I sizelook.py <folder of speed-size-full> <its log> <folder of speed-size-small> <its log> <folder for the sheets>

The two launches of night-speed.sh fly the same Vinnitsa fight, once at full size and once with tc.Speed.Size held down.
It prints, for each of the placed cameras, the size the small one was drawn at and two figures of its stills:
  detail  the fine detail left (the picture less its own blur, summed): small against full. 1.00 is the same
  crawl   how much the picture changes from one still to the next where nothing goes by (the middle point of the picture,
          and the point nine in ten are under): a shimmer of leaves and grass shows here. Full, then small, of 255
and lays, twice as large, as the player's own window shows them:
  eye-NN-detail.jpg  the most detailed part of the camera's view, full on the left, small on the right
  eye-NN-moving.jpg  the part where the most moves (ghost trails behind men and tanks show here), the same still of each
  film-<battle second>.jpg  the film's own moving camera: photographs nearest in battle time, in the same shot of both
  change-<n>.jpg     the photographs just before and just after each change of size (a jump of the whole picture shows here)
The figures say where to look; the sheets are to be looked at. Needs numpy and Pillow."""
import glob
import os
import re
import sys
from datetime import datetime, timezone

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

STAMP = re.compile(r"^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):(\d{3})\]")
CUT = re.compile(r"Land battle: the film cuts at ([\d.]+) s of battle: a (\w+) shot of (-?\d+)")
STILL = re.compile(r"Land battle: placed eye (\d+), still (\d+) at ([\d.]+) s")
SIZE = re.compile(r"Speed: the picture is drawn at (?:(\d+) hundredths|its own size again)")
CW, CH = 480, 300


def log(path):
    """The log's battle clock and film shots by wall clock, the size drawn by wall clock."""
    cuts, clock, sizes = [], [], []
    for line in open(path, errors="replace"):
        m = STAMP.match(line)
        if not m:
            continue
        at = datetime.strptime(m[1], "%Y.%m.%d-%H.%M.%S").replace(tzinfo=timezone.utc).timestamp() + int(m[2]) / 1000
        c = CUT.search(line)
        if c:
            cuts.append((at, float(c[1]), f"{c[2]} {c[3]}"))
            clock.append((at, float(c[1])))
        s = STILL.search(line)
        if s:
            clock.append((at, float(s[3])))
        z = SIZE.search(line)
        if z:
            sizes.append((at, int(z[1]) if z[1] else 100))
    return cuts, clock, sizes


def last(rows, at, none):
    got = none
    for row in rows:
        if row[0] > at:
            break
        got = row
    return got


def grey(picture):
    return np.asarray(picture.convert("L"), dtype=np.int16)


def fine(picture):
    a = picture.convert("L")
    return np.abs(np.asarray(a, dtype=np.int16) - np.asarray(a.filter(ImageFilter.GaussianBlur(1.5)), dtype=np.int16)).astype(np.uint8)


def window(field):
    """Top-left corner of the CW x CH window holding the most of a field (away from the picture's edges, where cards stand)."""
    h, w = field.shape
    q, top, side = 8, int(h * 0.12), int(w * 0.08)
    inner = field[top:h - top, side:w - side]
    hh, ww = inner.shape[0] // q * q, inner.shape[1] // q * q
    small = inner[:hh, :ww].reshape(hh // q, q, ww // q, q).astype(np.int64).sum(axis=(1, 3))
    table = np.zeros((small.shape[0] + 1, small.shape[1] + 1), dtype=np.int64)
    table[1:, 1:] = small.cumsum(axis=0).cumsum(axis=1)
    a, b = min(CH // q, small.shape[0]), min(CW // q, small.shape[1])
    sums = table[a:, b:] - table[:-a, b:] - table[a:, :-b] + table[:-a, :-b]
    y, x = np.unravel_index(int(sums.argmax()), sums.shape)
    return int(x) * q + side, int(y) * q + top


def words(picture, text):
    draw = ImageDraw.Draw(picture)
    try:
        f = ImageFont.load_default(size=26)
    except TypeError:
        f = ImageFont.load_default()
    box = draw.textbbox((0, 0), text, font=f)
    draw.rectangle([0, 0, box[2] + 20, box[3] + 16], fill=(0, 0, 0))
    draw.text((10, 6), text, fill=(255, 255, 255), font=f)
    return picture


def sheet(path, parts):
    """Parts (picture, label) side by side, a white line between."""
    done = [words(p, t) for p, t in parts]
    out = Image.new("RGB", (sum(p.width for p in done) + 8 * (len(done) - 1), done[0].height), (255, 255, 255))
    x = 0
    for p in done:
        out.paste(p, (x, 0))
        x += p.width + 8
    out.save(path, quality=92)


def crop(picture, x, y):
    return picture.crop((x, y, x + CW, y + CH)).resize((CW * 2, CH * 2), Image.BICUBIC)


def eyes(folder):
    got = {}
    for path in sorted(glob.glob(os.path.join(folder, "*-eye[0-9][0-9]-[0-9]*.jpg")) + glob.glob(os.path.join(folder, "*-eye[0-9][0-9]-[0-9]*.png"))):
        m = re.search(r"-eye(\d+)-(\d+)\.", path)
        got.setdefault(int(m[1]), {})[int(m[2])] = path
    return got


def main():
    if len(sys.argv) != 6:
        print(__doc__)
        return 2
    full, fulllog, small, smalllog, out = sys.argv[1:]
    os.makedirs(out, exist_ok=True)
    fcuts, fclock, _ = log(fulllog)
    scuts, sclock, sizes = log(smalllog)
    print("changes of size in the small run:", ", ".join(f"{b} at {datetime.fromtimestamp(a, timezone.utc):%H:%M:%S}" for a, b in sizes) or "NONE: the switch never acted")
    a, b = eyes(full), eyes(small)
    stood = {}
    for line in open(smalllog, errors="replace"):
        m, s = STAMP.match(line), STILL.search(line)
        if m and s:
            at = datetime.strptime(m[1], "%Y.%m.%d-%H.%M.%S").replace(tzinfo=timezone.utc).timestamp()
            stood.setdefault(int(s[1]), set()).add(last(sizes, at, (0, 100))[1])
    for eye in sorted(set(a) & set(b)):
        both = sorted(set(a[eye]) & set(b[eye]))
        if len(both) < 2:
            print(f"camera {eye:02d}: only {len(both)} stills in both; skipped")
            continue
        detail, crawl, before, moved = [[], []], [[], []], [None, None], None
        for k in both:
            for side, got in enumerate((a, b)):
                picture = Image.open(got[eye][k]).convert("RGB")
                detail[side].append(float(fine(picture).mean()))
                g = grey(picture)
                if before[side] is not None and before[side].shape == g.shape:
                    d = np.abs(g - before[side]).astype(np.uint8)
                    crawl[side].append((float(np.percentile(d, 50)), float(np.percentile(d, 90))))
                    if side == 0:
                        moved = d.astype(np.int64) if moved is None else moved + d
                before[side] = g
        mean = lambda rows, i: sum(r[i] for r in rows) / max(len(rows), 1)
        print(f"camera {eye:02d}: {len(both)} stills in both, the small one at {sorted(stood.get(eye, {100}))} hundredths; "
              f"detail {sum(detail[1]) / max(sum(detail[0]), 1e-9):.2f}; crawl {mean(crawl[0], 0):.1f} and {mean(crawl[0], 1):.1f} full, "
              f"{mean(crawl[1], 0):.1f} and {mean(crawl[1], 1):.1f} small")
        k = both[len(both) // 2]
        one, two = Image.open(a[eye][k]).convert("RGB"), Image.open(b[eye][k]).convert("RGB")
        if one.size != two.size:
            print(f"camera {eye:02d}: {one.size} against {two.size}; no sheets")
            continue
        for name, field in (("detail", fine(one)), ("moving", moved)):
            x, y = window(field)
            sheet(os.path.join(out, f"eye-{eye:02d}-{name}.jpg"), [(crop(one, x, y), "Full size"), (crop(two, x, y), "Drawn smaller")])
    shots = [sorted((float(re.search(r"film-([\d.]+)\.(?:jpg|png)$", p)[1]), p) for p in glob.glob(os.path.join(f, "film-*.*"))) for f in (full, small)]
    print(f"photographs of the film: {len(shots[0])} full, {len(shots[1])} small")

    def battle(clock, at):
        clock = sorted(clock)
        return float(np.interp(at, [c[0] for c in clock], [c[1] for c in clock])) if clock else -1.0

    placed = [[(battle(clock, at), last(cuts, at, (0, 0, "?"))[2], at, p) for at, p in rows] for rows, clock, cuts in ((shots[0], fclock, fcuts), (shots[1], sclock, scuts))]
    best = {}  # (of each shot of the film, the two photographs nearest each other in battle time)
    for when, shot, at, path in placed[1]:
        for r in placed[0]:
            if r[1] == shot and shot != "?" and (shot not in best or abs(r[0] - when) < best[shot][0]):
                best[shot] = (abs(r[0] - when), r[0], r[3], when, at, path)
    laid = 0
    for shot, (apart, then, one, when, at, two) in sorted(best.items(), key=lambda b: b[1][3]):
        one, two = Image.open(one).convert("RGB"), Image.open(two).convert("RGB")
        if apart <= 0.4 and one.size == two.size:
            sheet(os.path.join(out, f"film-{when:05.1f}.jpg"), [(one, f"Full size, {shot} at {then:.1f} s"), (two, f"{last(sizes, at, (0, 100))[1]} hundredths, at {when:.1f} s")])
            laid += 1
    print(f"shots of the film with photographs of both within 0.4 s of battle: {laid} of {len({r[1] for r in placed[1]} - {'?'})}")
    for n, (at, size) in enumerate(sizes, 1):
        was = [r for r in shots[1] if r[0] < at]
        now = [r for r in shots[1] if r[0] > at]
        if was and now and at - was[-1][0] < 2 and now[0][0] - at < 2:
            sheet(os.path.join(out, f"change-{n}.jpg"), [(Image.open(was[-1][1]).convert("RGB"), f"{at - was[-1][0]:.1f} s before"), (Image.open(now[0][1]).convert("RGB"), f"{now[0][0] - at:.1f} s after, {size} hundredths")])
            print(f"change {n} to {size}: photographed {at - was[-1][0]:.1f} s before and {now[0][0] - at:.1f} s after")
        else:
            print(f"change {n} to {size}: no photograph on both sides of it")
    return 0


if __name__ == "__main__":
    sys.exit(main())
