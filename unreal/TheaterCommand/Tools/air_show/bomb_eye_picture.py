#!/usr/bin/env python3
"""
Check pictures of the bomb run as the scene's eye watches it (the Battle rules card's "The camera watches the bomb run",
row flyBombEye, AIR-SCENE.md item 88; Brian, 11 December 2026: "When the bombers were over their target, I never saw
them open the bomb bay doors or drop their bombs"), from the dump air_bomb_eye_test writes:

  Tools/air_show/run.sh                                   (or air_bomb_eye_test <recording> with AIR_SHOW_OUT set)
  python3 Tools/air_show/bomb_eye_picture.py $AIR_SHOW_OUT/<key>-bombeye.csv [out-dir]

Not art, a look at what the eye has in its picture: drawn by a small painter here, with no clouds, no light and flat
ground, the aircraft as crosses of fuselage and wings at their true size and heading.

1. <key>-bombeye-frames.png: six frames through the eye's own lens, as the scene would aim it: her doors opening; full
   open before her first bomb; her stick leaving her, first of the box; her doors shut; the box's sticks falling away;
   the bursts walking across the ground. The bomber it goes with outlined in red, her bombs red, the box's others dark;
   a burst a flash, then a plume of smoke that stays.
2. <key>-bombeye-drop.png: who dropped when. Each bomber of the box a row, in the order its first bomb went: a tick for
   each bomb as it left her, her bay's doors as a band (pale opening, full colour open); the lead in red. Beside it the
   box from the side a few seconds after her first bomb: along the course and height, each bomber and its stick.
"""

import csv
import math
import os
import sys
from collections import defaultdict

import numpy as np
from PIL import Image, ImageDraw, ImageFont

W, H = 640, 360
LEAD, BOX, SKY_TOP, SKY_LOW, FIELD_A, FIELD_B = (200, 30, 30), (30, 30, 34), (120, 160, 210), (200, 215, 230), (150, 160, 110), (135, 148, 100)


def font(size):
    try:
        return ImageFont.load_default(size=size)
    except TypeError:
        return ImageFont.load_default()


def load(path):
    rows = []
    with open(path, newline="") as f:
        for r in csv.DictReader(f):
            for k in ("t", "air", "x", "y", "z", "a", "b", "c", "d"):
                r[k] = float(r.get(k) or 0.0)
            r["key"] = int(float(r["key"]))
            r["group"] = int(float(r["group"]))
            rows.append(r)
    return rows


class Lens:
    """The eye's picture, as air_bomb_eye_test's InPicture takes it: 16 by 9, the lens degrees across."""

    def __init__(self, eye, look, lens):
        self.e = np.array(eye, dtype=float)
        f = np.array(look, dtype=float) - self.e
        self.f = f / np.linalg.norm(f)
        r = np.array([self.f[1], -self.f[0], 0.0])
        self.r = r / np.linalg.norm(r) if np.linalg.norm(r) > 1e-9 else np.array([1.0, 0.0, 0.0])
        self.u = np.cross(self.r, self.f)
        self.half = math.tan(math.radians(lens) * 0.5)
        self.focal = (W * 0.5) / self.half

    def at(self, p):
        d = np.array(p, dtype=float) - self.e
        z = float(d @ self.f)
        if z <= 0.5:
            return None
        x = float(d @ self.r) / (z * self.half)
        y = float(d @ self.u) / (z * self.half * 9.0 / 16.0)
        return (W * 0.5 * (1.0 + x), H * 0.5 * (1.0 - y), z)

    def ground(self):
        """The sky and the flat ground (a field of 250 m squares) in the picture."""
        xs = (np.arange(W) + 0.5) / W * 2.0 - 1.0
        ys = 1.0 - (np.arange(H) + 0.5) / H * 2.0
        gx, gy = np.meshgrid(xs, ys)
        dirs = (self.f[None, None, :] + gx[..., None] * self.half * self.r[None, None, :]
                + gy[..., None] * self.half * 9.0 / 16.0 * self.u[None, None, :])
        img = np.zeros((H, W, 3), dtype=np.uint8)
        dz = dirs[..., 2]
        up = np.clip(dz / np.maximum(1e-6, np.linalg.norm(dirs, axis=2)), 0.0, 1.0)[..., None]
        sky = (np.array(SKY_LOW) * (1.0 - up) + np.array(SKY_TOP) * up).astype(np.uint8)
        img[:] = sky
        hit = dz < -1e-6
        s = np.where(hit, -self.e[2] / np.where(hit, dz, -1.0), 0.0)
        px = self.e[0] + s * dirs[..., 0]
        py = self.e[1] + s * dirs[..., 1]
        cell = (np.floor(px / 250.0) + np.floor(py / 250.0)) % 2 == 0
        far = np.clip(s * np.linalg.norm(dirs, axis=2) / 30000.0, 0.0, 1.0)[..., None]
        field = np.where(cell[..., None], np.array(FIELD_A), np.array(FIELD_B)) * (1.0 - far * 0.6) + np.array(SKY_LOW) * far * 0.6
        img[hit] = field[hit].astype(np.uint8)
        return Image.fromarray(img, "RGB")


def plane_lines(at, heading, span, length):
    h = math.radians(heading)
    fwd = np.array([math.sin(h), math.cos(h), 0.0])
    right = np.array([math.cos(h), -math.sin(h), 0.0])
    p = np.array(at)
    return [(p - fwd * length * 0.55, p + fwd * length * 0.45), (p - right * span * 0.5 + fwd * length * 0.05, p + right * span * 0.5 + fwd * length * 0.05),
            (p - fwd * length * 0.5 - right * span * 0.17, p - fwd * length * 0.5 + right * span * 0.17)]


def frame(rows_at, eye, bursts, t_air, size, label, lead_key):
    L = Lens(eye[0:3], eye[3:6], eye[6])
    img = L.ground()
    dr = ImageDraw.Draw(img)
    span, length = size
    # (the bursts: a flash, then a plume that grows and stays)
    for b in bursts:
        age = t_air - b["air"]
        if age < 0.0 or age > 40.0:
            continue
        rad = 12.0 + 3.0 * age
        top = L.at((b["x"], b["y"], b["z"] + rad * 0.8))
        if not top:
            continue
        pr = max(1.5, rad / top[2] * L.focal)
        col = (255, 200, 80) if age < 0.4 else (110, 100, 90)
        dr.ellipse([top[0] - pr, top[1] - pr, top[0] + pr, top[1] + pr], fill=col)
    # (the box's bombers, the one the eye goes with in red, her bay as a dark slot under her as it opens)
    for p in rows_at.get("plane", []):
        if p["c"] >= 1.0:
            continue
        mine = p["key"] == lead_key
        for a, b in plane_lines((p["x"], p["y"], p["z"]), p["b"], span, length):
            pa, pb = L.at(a), L.at(b)
            if pa and pb:
                w = max(1, int(min(6.0, 1.2 / pa[2] * L.focal)))
                dr.line([pa[0], pa[1], pb[0], pb[1]], fill=LEAD if mine else BOX, width=w)
        if p["a"] > 0.02:
            c = L.at((p["x"], p["y"], p["z"] - 1.0))
            if c:
                bw = max(1.5, length * 0.14 / c[2] * L.focal)
                bh = max(1.0, span * 0.05 * p["a"] / c[2] * L.focal)
                dr.rectangle([c[0] - bh, c[1] - bw * 0.5, c[0] + bh, c[1] + bw * 0.5], fill=(10, 10, 10))
    # (the bombs: hers red)
    for b in rows_at.get("bomb", []):
        q = L.at((b["x"], b["y"], b["z"]))
        if not q:
            continue
        pr = max(1.3, 1.1 / q[2] * L.focal)
        dr.ellipse([q[0] - pr, q[1] - pr, q[0] + pr, q[1] + pr], fill=LEAD if b["key"] == lead_key else (25, 25, 25))
    dr.rectangle([0, 0, W - 1, 22], fill=(0, 0, 0))
    dr.text((6, 4), label, fill=(240, 240, 240), font=font(13))
    dr.rectangle([0, 0, W - 1, H - 1], outline=(0, 0, 0))
    return img


def main():
    path = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.dirname(path) or "."
    key = os.path.basename(path).replace("-bombeye.csv", "")
    rows = load(path)
    size = (15.5, 10.3) if "oahu" in key else (31.6, 22.7)
    eyes = [r for r in rows if r["kind"] == "eye"]
    leads = [r for r in rows if r["kind"] == "lead"]
    if not eyes:
        print(f"{key}: no watch in {path}: no pictures")
        return 0
    by_t = defaultdict(lambda: defaultdict(list))
    for r in rows:
        if r["kind"] in ("plane", "bomb"):
            by_t[r["air"]][r["kind"]].append(r)
    sampled = sorted(by_t)
    eye_at = {r["air"]: r for r in eyes}
    bursts = [r for r in rows if r["kind"] == "burst" and r["key"] == 1]
    lead_key = eyes[0]["key"]

    # Who dropped when: each bomber's bombs as they leave (its count of bombs in the air rising).
    count_was, drops, bay = defaultdict(int), defaultdict(list), defaultdict(list)
    for t in sampled:
        n = defaultdict(int)
        for b in by_t[t]["bomb"]:
            n[b["key"]] += 1
        for k, c in n.items():
            if c > count_was[k]:
                drops[k].extend([t] * (c - count_was[k]))
            count_was[k] = max(count_was[k], c)
        for p in by_t[t]["plane"]:
            bay[p["key"]].append((t, p["a"]))
    first = {k: v[0] for k, v in drops.items() if v}
    if not first:
        print(f"{key}: no bombs left the box in the dump")
        return 1
    order = sorted(first, key=lambda k: (first[k], k))
    lead_key = next((r["key"] for r in eyes if r["group"] == 1), lead_key)
    t0 = first.get(lead_key, first[order[0]])

    # 1. The frames.
    def nearest(t):
        s = min(sampled, key=lambda x: abs(x - t))
        e = eye_at.get(s) or min(eyes, key=lambda r: abs(r["air"] - s))
        return s, e

    def when_lead(cond):
        for r in leads:
            if cond(r):
                return r["air"]
        return None

    opening = when_lead(lambda r: r["a"] >= 0.4) or leads[0]["air"] if leads else eyes[0]["air"]
    shut = when_lead(lambda r: r["c"] >= 1.0 and r["a"] <= 0.0)
    fall_from = next((r["air"] for r in eyes if r["group"] == 2), None)
    first_burst = bursts[0]["air"] if bursts else None
    picks = [(opening, "her doors opening"), (t0 - 0.4, "doors full open: her first bomb next"),
             (t0 + 1.2, "her stick leaving her, first of the box"), ((shut + 0.2) if shut else t0 + 6.0, "her doors shut, the box's sticks falling"),
             (((fall_from + first_burst) * 0.5) if fall_from and first_burst else t0 + 15.0, "the fall: the sticks drop away"),
             ((first_burst + 2.5) if first_burst else t0 + 35.0, "the bursts walk across the ground")]
    tiles = []
    for t, what in picks:
        s, e = nearest(t)
        lens = e["d"] if e["d"] > 0 else 50.0
        label = f"air {s - t0:+.1f} s from her first bomb   {what}   (lens {lens:.0f})"
        tiles.append(frame(by_t[s], (e["x"], e["y"], e["z"], e["a"], e["b"], e["c"], lens), bursts, s, size, label, lead_key))
    sheet = Image.new("RGB", (W * 2 + 6, H * 3 + 34), (255, 255, 255))
    dr = ImageDraw.Draw(sheet)
    dr.text((6, 8), f"{key}: the bomb run through the eye (air_bomb_eye_test; the lead {lead_key} red, her bombs red)", fill=(0, 0, 0), font=font(15))
    for i, img in enumerate(tiles):
        sheet.paste(img, ((i % 2) * (W + 6), 30 + (i // 2) * (H + 2)))
    frames_png = os.path.join(out, f"{key}-bombeye-frames.png")
    sheet.save(frames_png)

    # 2. Who dropped when, and the box from the side.
    CW, CH = 1300, 60 + 26 * len(order) + 40
    chart = Image.new("RGB", (CW, max(CH, 520)), (255, 255, 255))
    dr = ImageDraw.Draw(chart)
    dr.text((10, 8), f"{key}: who dropped when (air s from the lead's first bomb); her bay's doors as a band", fill=(0, 0, 0), font=font(15))
    x0, x1, lo, hi = 140, 640, -12.0, 8.0
    tx = lambda t: x0 + (t - t0 - lo) / (hi - lo) * (x1 - x0)
    for s in range(int(lo), int(hi) + 1, 2):
        dr.line([tx(t0 + s), 40, tx(t0 + s), 50 + 26 * len(order)], fill=(225, 225, 225))
        dr.text((tx(t0 + s) - 8, 52 + 26 * len(order)), f"{s:+d}", fill=(0, 0, 0), font=font(12))
    dr.text((x0, 70 + 26 * len(order)), "air seconds from her first bomb; a tick each bomb as it leaves", fill=(0, 0, 0), font=font(12))
    for i, k in enumerate(order):
        y = 50 + 26 * i
        col = LEAD if k == lead_key else BOX
        dr.text((10, y + 3), f"{'lead ' if k == lead_key else ''}{k}  +{first[k] - t0:.1f} s", fill=col, font=font(12))
        for (t, a) in bay.get(k, []):
            if lo <= t - t0 <= hi and a > 0.0:
                shade = tuple(int(255 - (255 - c) * (0.25 + 0.35 * a)) for c in ((230, 160, 60)))
                dr.rectangle([tx(t) - 1, y + 2, tx(t) + 1, y + 20], fill=shade)
        for t in drops[k]:
            if lo <= t - t0 <= hi:
                dr.line([tx(t), y + 4, tx(t), y + 18], fill=col, width=2)
    # (the box from the side at her first bomb + 4 s: along her course and height)
    s, _ = nearest(t0 + 4.0)
    planes = [p for p in by_t[s]["plane"] if p["c"] < 1.0]
    lead_p = next((p for p in planes if p["key"] == lead_key), planes[0] if planes else None)
    if lead_p:
        h = math.radians(lead_p["b"])
        fx, fy = math.sin(h), math.cos(h)
        along = lambda r: (r["x"] - lead_p["x"]) * fx + (r["y"] - lead_p["y"]) * fy
        px0, px1, pz0, pz1 = 700, 1280, 60, 500
        span_m = 500.0
        ax = lambda a: px0 + (a + span_m * 0.8) / span_m * (px1 - px0)
        az = lambda z: pz1 - (z - (lead_p["z"] - 160.0)) / 200.0 * (pz1 - pz0)
        dr.rectangle([px0, pz0, px1, pz1], outline=(180, 180, 180))
        dr.text((px0, 40), f"the box from the side, {s - t0:+.1f} s: along her course (500 m) and height (200 m)", fill=(0, 0, 0), font=font(12))
        for p in planes:
            a, z = ax(along(p)), az(p["z"])
            if not (px0 + 10 <= a <= px1 - 10 and pz0 + 6 <= z <= pz1 - 6):
                continue
            col = LEAD if p["key"] == lead_key else BOX
            dr.line([a - 9, z, a + 7, z], fill=col, width=3)
            dr.line([a + 2, z - 5, a + 2, z + 5], fill=col, width=2)
        for b in by_t[s]["bomb"]:
            a, z = ax(along(b)), az(b["z"])
            if px0 <= a <= px1 and pz0 <= z <= pz1:
                dr.ellipse([a - 2, z - 2, a + 2, z + 2], fill=LEAD if b["key"] == lead_key else (60, 60, 60))
    drop_png = os.path.join(out, f"{key}-bombeye-drop.png")
    chart.save(drop_png)
    before = [k for k in order if first[k] < first.get(lead_key, 1e18)]
    print(f"{key}: {frames_png}, {drop_png}; first away {order[0]} (the lead {lead_key}), "
          f"{len(order)} bombers, the rest {min(first[k] - t0 for k in order[1:]) if len(order) > 1 else 0:.1f} to "
          f"{max(first[k] - t0 for k in order):.1f} s after her; before her: {before or 'none'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
