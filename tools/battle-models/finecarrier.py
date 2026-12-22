"""The fine aircraft carrier for every navy without one of her own (see fineships.py, which writes her out).

An armoured fleet carrier of no one class: her sides plated up to the flight deck and flared into a closed bow, boats
in deep bays along them, a walkway with gun galleries round the deck's edge, four twin gun houses on sponsons in notches
at the deck's corners, an open quarterdeck under the after round-down, a long island with a tripod and a tall funnel.
Her lifts, gun houses, screws and the places aircraft leave and land are the plain model's (ships.carrier), and so is the
deck's height, because the battle knows them.
"""
import math

import fineships as fs  # noqa: I001  (bpy first: mathutils comes with it)
import shipfit as fit
from finebig import deckhouse, edge_rail, flags, gangway, lamps, light, lights, lockers, lookouts, sides, storey, tub_on
from fineships import Ship
from mathutils import Vector
from rigid import PORT, STBD, X, Y, Z, Model, lerp
from shipfit import Frame, _offset, bulwark, man, rail, rpoly, rr, sym

L, HANGAR, WIDE = 230.0, 9.6, 14.4                       # her length, the hangar's height, half the flight deck's breadth
FORE, AFT = L * .478, -L * .492                          # the flight deck's ends
NOTCH = 11.9                                             # half breadth where the gun houses stand
NOSE = 97.0                                              # where her closed bow begins to round in
ROWS = (0.0, .13, .30, .575, .75, .9, 1.0)               # the rows of points up her plated side, shares of its height


class Shifted:
    """What is built inside this stands `dy` further to port: the island is built on the middle line and moved out."""

    def __init__(self, S, dy):
        self.S, self.dy = S, dy

    def __enter__(self):
        m, y = self.S.m, self.S.y
        self.n = len(m.verts), len(m.parts), len(m.sockets), len(y.soot_at), len(y.fire_points)

    def __exit__(self, *a):
        m, y, d = self.S.m, self.S.y, Vector((0, self.dy, 0))
        for i in range(self.n[0], len(m.verts)):
            m.verts[i] = m.verts[i] + d
        for p in m.parts[self.n[1]:]:
            p.pivot = p.pivot + d
        for s in m.sockets[self.n[2]:]:
            s["at"] = Vector(s["at"]) + d
        y.soot_at[self.n[3]:] = [(q[0], q[1] + self.dy, *q[2:]) for q in y.soot_at[self.n[3]:]]
        y.fire_points[self.n[4]:] = [(q[0], q[1] + self.dy, *q[2:]) for q in y.fire_points[self.n[4]:]]


def path(x, pts):
    """A height along a broken line of (x, value), x falling."""
    for (a, u), (b, v) in zip(pts, pts[1:]):
        if a >= x >= b:
            return lerp(u, v, (a - x) / (a - b)) if a > b else v
    return pts[0][1] if x > pts[0][0] else pts[-1][1]


def deck_half(x):
    """Half the flight deck's breadth at x: full amidships, notched for the gun houses, drawn in and rounded at the bow."""
    if x > 103.0:
        t = (x - 103.0) / (FORE - 103.0)
        return 13.1 - 6.2 * (1 - math.sqrt(max(0.0, 1 - t * t)))
    if x < AFT + 3.0:
        t = (AFT + 3.0 - x) / 3.0
        return WIDE - 3.0 * (1 - math.sqrt(max(0.0, 1 - t * t)))
    return path(x, [(103.0, 13.1), (96.4, 13.6), (95.0, NOTCH), (79.0, NOTCH), (77.4, WIDE), (-84.6, WIDE), (-86.2, NOTCH), (-101.4, NOTCH), (-103.0, WIDE), (-200.0, WIDE)])


def side_top(x):
    """Half breadth of her plated side where it meets the flight deck."""
    return path(x, [(200.0, NOTCH - .15), (81.5, NOTCH - .15), (77.0, 13.78), (-84.0, 13.78), (-87.5, NOTCH - .15), (-200.0, NOTCH - .15)])


class Side:
    """Her side above the hull: where its surface is, and the bays cut in it."""

    def __init__(self, S, fd):
        self.S, self.fd = S, fd

    def foot(self, x):
        return self.S.y.h.deck_z(x) - .28

    def y(self, x, z):
        z0 = self.foot(x)
        t = min(max((z - z0) / (self.fd - z0), 0.0), 1.0)
        return self.at(x, t)

    def at(self, x, t):
        a = self.S.h.half_at(x) - .06
        return lerp(a, side_top(x), t ** 1.45 if x > 0 else t)

    def point(self, x, t, hand):
        return Vector((x, hand * self.at(x, t), lerp(self.foot(x), self.fd, t)))

    def plate(self, bays, x_end):
        """The skin itself, both sides and the round of the bow, with the bays left open; and the bays' own walls."""
        S, m = self.S, self.S.m
        bx = S.y.break_x
        out = lambda q: Vector((max(0.0, q.x - NOSE + 2.0), q.y, 0))
        for hand in (PORT, STBD):
            cuts = sorted({NOSE, bx, x_end, 81.5, 77.0, -84.0, -87.5, *[v for b in bays[hand] for v in b[:2]]}, reverse=True)
            xs = []
            for a, b in zip(cuts, cuts[1:]):
                n = max(1, int(round((a - b) / 3.2)))
                xs += [lerp(a, b, k / n) for k in range(n)]
            xs.append(cuts[-1])
            for part, run in (("fore", [x for x in xs if x >= bx - 1e-6]), ("aft", [x for x in xs if x <= bx + 1e-6])):
                m.use(part)
                R = len(ROWS)
                v = [self.point(x, t, hand) for x in run for t in ROWS]
                f = []
                for i in range(len(run) - 1):
                    xm = (run[i] + run[i + 1]) / 2
                    for j in range(R - 1):
                        if j in (1, 2) and any(b[0] > xm > b[1] for b in bays[hand]):
                            continue
                        f.append((i * R + j, (i + 1) * R + j, (i + 1) * R + j + 1, i * R + j + 1))
                m.add(v, f, "hull", True, out)
            for x0, x1, deep in [b[:3] for b in bays[hand]]:
                self.bay(x0, x1, deep, hand, [x for x in xs if x0 + 1e-6 >= x >= x1 - 1e-6])
        # the round of her bow
        m.use("fore")
        K, rows = 14, []
        for t in ROWS:
            tip = lerp(109.3, 110.2, t)
            ring = []
            for k in range(-K, K + 1):
                w = abs(k) / K
                a = (1 - w) * math.pi / 2
                x = lerp(NOSE, tip, math.sin(a))
                ring.append(Vector((x, (1 if k > 0 else -1) * self.at(min(x, tip), t) * math.cos(a) ** lerp(.28, .8, t) if k else 0.0, lerp(self.foot(x), self.fd, t))))
            rows.append(ring)
        n = 2 * K + 1
        m.add([p for r in rows for p in r], [(r * n + k, r * n + k + 1, (r + 1) * n + k + 1, (r + 1) * n + k) for r in range(len(rows) - 1) for k in range(n - 1)],
              "hull", True, lambda q: Vector((q.x - NOSE + 3.0, q.y, 0)))

    def bay(self, x0, x1, deep, hand, xs):
        """A bay in her side: floor, back, roof and ends, a lip round its mouth and a rail along it."""
        S, m = self.S, self.S.m
        S.on((x0 + x1) / 2)
        lo, hi = [self.point(x, ROWS[1], hand) for x in xs], [self.point(x, ROWS[3], hand) for x in xs]
        yb = min(abs(p.y) for p in lo + hi) - deep
        back = lambda p: Vector((p.x, hand * yb, p.z))
        n = len(xs)
        quad = [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)]
        m.add(lo + [back(p) for p in lo], quad, "deck", False, lambda q: Z)
        m.add(hi + [back(p) for p in hi], quad, "upper", False, lambda q: -Z)
        mid = [a.lerp(b, .5) for a, b in zip(lo, hi)]
        rows = [[back(p) for p in r] for r in (lo, mid, hi)]
        m.add([p for r in rows for p in r], [(r * n + i, r * n + i + 1, (r + 1) * n + i + 1, (r + 1) * n + i) for r in range(2) for i in range(n - 1)], "upper", False, lambda q: Y * hand)
        for i, way in ((0, -X), (-1, X)):
            j = mid[i]
            face = self.point(xs[i], ROWS[2], hand)
            m.add([lo[i], face, hi[i], back(hi[i]), back(j), back(lo[i])], [(0, 1, 2, 3, 4, 5)], "upper", False, lambda q, way=way: way)
        F = Frame(m, (0, 0, 0))
        e = lambda p: p + Y * hand * .03
        ring = [e(p) for p in lo] + [e(self.point(xs[-1], ROWS[2], hand))] + [e(p) for p in reversed(hi)] + [e(self.point(xs[0], ROWS[2], hand))]
        F.pipe(ring, .07, "hull", 6, closed=True)
        rail(m, [p - Y * hand * .18 for p in lo], 1.05, 1.7, 3)
        B = Frame(m, (0, hand * yb, lo[0].z), 90 * hand)
        for t in (.16, .84):
            fit.door(B, (0, -hand * lerp(x1, x0, t), 0), .7, 1.65, ajar=105 if t > .5 and hand > 0 else 0)
        for t in (.32, .5, .68):
            fit.scuttle(B, (0, -hand * lerp(x1, x0, t), 1.75), .17)
        fit.pipe_run(B, (0, -hand * (x1 + .4), 3.7), (0, -hand * (x0 - .4), 3.7), 3, .05)
        return yb


def flight_deck(S, fd, iz, lifts):
    """The deck: rounded down at both ends, notched at the corners, a rolled edge; its lines."""
    m = S.m
    bx = S.y.break_x
    ends = [FORE - .02, 109.7, 109.2, 108.4, 107.2, 105.8, 104.4, 103.0, 96.4, 95.0, 79.0, 77.4, bx, -84.6, -86.2, -101.4, -103.0, AFT + 3.0, AFT + 1.6, AFT + .7, AFT + .2, AFT + .02]
    xs = []
    for a, b in zip(ends, ends[1:]):
        n = max(1, int(round((a - b) / 3.4)))
        xs += [lerp(a, b, k / n) for k in range(n)]
    xs.append(ends[-1])
    top = lambda x: iz - .52 * max(0.0, (x - 105.0) / (FORE - 105.0)) ** 2 - .56 * max(0.0, (AFT + 8.0 - x) / 8.0) ** 2
    share = (-1.0, -.82, -.62, -.31, 0.0, .31, .62, .82, 1.0)
    for part, run in (("fore", [x for x in xs if x >= bx - 1e-6]), ("aft", [x for x in xs if x <= bx + 1e-6])):
        m.use(part)
        n, k = len(run), len(share)
        w = lambda x: deck_half(x) - .16
        m.add([(x, s * w(x), top(x)) for x in run for s in share], [(i * k + j, (i + 1) * k + j, (i + 1) * k + j + 1, i * k + j + 1) for i in range(n - 1) for j in range(k - 1)], "flight", True, lambda q: Z)
        m.add([(x, s * deck_half(x), fd) for x in run for s in (-1, 0, 1)], [(i * 3 + j, (i + 1) * 3 + j, (i + 1) * 3 + j + 1, i * 3 + j + 1) for i in range(n - 1) for j in range(2)], "upper", False, lambda q: -Z)
        for hand in (PORT, STBD):
            row = [[(x, hand * deck_half(x), fd) for x in run], [(x, hand * deck_half(x), top(x) - .15) for x in run], [(x, hand * w(x), top(x)) for x in run]]
            f = [(r * n + i, r * n + i + 1, (r + 1) * n + i + 1, (r + 1) * n + i) for r in range(2) for i in range(n - 1)]
            m.add([p for r in row for p in r], f, "upper", False, lambda q: Y * hand + Z * .3)
    for part, x, way in (("fore", xs[0], X), ("aft", xs[-1], -X)):
        m.use(part)
        h = deck_half(x)
        m.add([(x, -h, fd), (x, h, fd), (x, h, top(x) - .15), (x, h - .16, top(x)), (x, .16 - h, top(x)), (x, -h, top(x) - .15)], [(0, 1, 2, 3, 4, 5)], "upper", False, lambda q, way=way: way)
    # ribs under the overhang of her bow and stern
    F = Frame(m, (0, 0, 0))
    for x in (-101.0, -104.0, -107.0, -110.0):
        m.use("aft")
        h = deck_half(x) - .3
        F.bar((x, -h, fd - .2), (x, h, fd - .2), .16, .44, "upper")
    for y in (-8.0, 0.0, 8.0):
        F.bar((-99.0, y, fd - .16), (AFT + .5, y, fd - .16), .14, .34, "upper")
    # lines: the middle's dashes, the parking lines (the starboard one inboard of the island), bars across the round-downs
    x = 100.0
    while x > AFT + 10:
        if not any(abs(x - lx) < 12.5 for lx in lifts):
            S.on(x).box((x, 0, iz + .02), (6.5, .4, .03), "line")
        x -= 13.0
    for y, a, b in ((11.2, 93.0, -99.0), (-8.6, 93.0, -99.0)):
        for p, q in ((a, bx), (bx, b)):
            S.on((p + q) / 2).box(((p + q) / 2, y, iz + .02), (p - q, .26, .03), "line")
    for s in range(-4, 5):
        S.on(-100).box((-102.6, s * 2.3, iz + .015), (4.4, 1.1, .03), "white")
    for x in (102.2,):
        S.on(x).box((x, 0, iz + .02), (.45, 17.0, .03), "line")
    # arrester wires over their bow springs, their sheaves at the deck's edge; the barriers, down, and their posts
    m.use("aft")
    for i in range(8):
        x = -40.0 - i * 6.0
        if any(abs(x - lx) < 7.6 for lx in lifts):
            x = min((lx + s * 8.0 for lx in lifts for s in (-1, 1)), key=lambda q: abs(q - x))
        m.rod((x, -13.2, iz + .13), (x, 13.2, iz + .13), .035, "steel", sides=5, smooth=False)
        for y in (-9.6, -4.6, 4.6, 9.6):
            F.pipe([(x - .5, y, iz), (x - .2, y, iz + .11), (x + .2, y, iz + .11), (x + .5, y, iz)], .03, "steel", 4)
        for hand in (PORT, STBD):
            m.lathe((x, hand * 13.35, iz - .02), Z, [(0, .24), (.12, .24), (.14, .14), (.2, .14)], "steel", 12)
    for i, x in enumerate((9.0, 4.0)):
        S.on(x)
        for hand, y in ((PORT, 13.4), (STBD, 8.9)):
            G = Frame(m, (x, hand * y, iz))
            G.box((-.9, 0, .1), (2.3, .3, .2), "steel", top=(.96, .7))
            G.lathe((.3, -.24, .14), (0, 1, 0), [(0, .17), (.48, .17)], "steel", 10)
        for dy in (-.2, 0.0, .2):
            m.rod((x - 1.9 + dy, -8.9, iz + .05), (x - 1.9 + dy, 13.4, iz + .05), .022, "steel", sides=4, smooth=False)
    # the accelerator's track to port of the middle line, its two rails and the slot
    m.use("fore")
    for y in (5.2, 6.0):
        F.bar((97.0, y, iz + .02), (76.0, y, iz + .02), .1, .05, "steel")
    F.box((86.5, 5.6, iz + .012), (21.0, .22, .02), "black")
    # the wind-screen's slats, lying flat
    for k in range(9):
        F.box((74.2, -8.0 + k * 2.0, iz + .03), (.5, 1.8, .05), "door")


def lift(S, i, lx, iz, hz, ll=13.6, lw=6.8):
    """An aircraft lift, down in the hangar at the battle's word, with the well's dark mouth under it."""
    m = S.m
    ln = m.part(f"lift.{i}", S.y.half(lx), (lx, 0, iz), slide=(0, 0, -1), slide_limits=[0.0, round(hz - .6, 2)], kind="slide",
                note="an aircraft lift: slides down to the hangar deck and back; the dark well under it is part of the deck")
    m.use(S.y.half(lx))
    plan = Model.round_rect(lx + ll / 2, lx - ll / 2, -lw / 2, lw / 2, .5, 2)
    m.add([Vector((*q, iz + .012)) for q in plan], [tuple(range(len(plan)))], "black", False, lambda q: Z)
    F = Frame(m, (0, 0, 0))
    e = _offset(plan, .16)
    F.pipe([(*q, iz + .02) for q in e], .05, "steel", 4, closed=True)
    m.use(ln)
    m.prism(plan, iz - .3, iz + .035, "upper", top_paint="flight", bottom=True)
    G = Frame(m, (lx, 0, iz + .045))
    for s in (-1, 1):
        G.box((s * (ll / 2 - .28), 0, 0), (.16, lw - 1.0, .02), "line")
        G.box((0, s * (lw / 2 - .28), 0), (ll - 1.0, .16, .02), "line")
        G.box((s * .9, 0, 0), (.1, lw - .9, .02), "seam")
    m.socket(f"lift.{i}", (lx, 0, iz + .1), (0, 0, 1), ln, "an aircraft comes up here")


def sponson(S, side, x, y, z, r, deep, hand):
    """The rounded outgrowth of her side that a gun house stands on, its floor and splinter shield."""
    m = S.m
    S.on(x)
    w = side.y(x, z) - .12
    arc = [(x + math.cos(t) * r, y + math.sin(t) * r) for t in [math.pi * k / 16 for k in range(17)]]
    plan = [(x + r, w)] + [(x + r, lerp(w, y, .5))] + arc + [(x - r, lerp(w, y, .5)), (x - r, w)]
    c = (x, side.y(x, z - deep) - .1)
    rows = []
    for k in (.10, .34, .62, .86, 1.0):
        zz = z - deep * (1 - k) ** 1.35
        g = k ** .75
        rows.append([Vector((lerp(c[0], a, g), hand * max(lerp(c[1], b, g), side.y(lerp(c[0], a, g), zz) - .12), zz)) for a, b in plan])
    n = len(plan)
    cen = Vector((x, hand * (w - 2.0), z - deep * .2))
    m.add([p for q in rows for p in q], [(i * n + k, i * n + k + 1, (i + 1) * n + k + 1, (i + 1) * n + k) for i in range(len(rows) - 1) for k in range(n - 1)], "hull", True, lambda q: q - cen)
    m.add(rows[0] + [sum(rows[0], Vector()) / n], [(k, k + 1, n) for k in range(n - 1)], "hull", True, lambda q: -Z)
    m.add([Vector((a, hand * b, z)) for a, b in plan], [tuple(range(n))], "deck", False, lambda q: Z)
    bulwark(m, [Vector((a, hand * b, z)) for a, b in _offset(plan, -.06)], .72, centre=(x, hand * w, z), ribs=1.1)


def light20(S, x, y, z, bearing, crew=3):
    """A 20 mm twin behind its small shield."""
    fit.flak(S.y, x, y, z, bearing, 2, 1.7, .03, .26, 1.25, 1.3, 26, crew, base=.55, drum=True)


def edge_walk(S, side, gz, galleries, clear):
    """The walkway round the flight deck's edge, a step below it: gun galleries wide of it with splinter shields, rails
    between, knees under it, lockers, reels, rafts and hands along it."""
    m, bx = S.m, S.y.break_x
    x0, x1, y0, y1, yg = 77.0, -84.0, 13.7, 15.5, 17.15
    for hand in (PORT, STBD):
        marks = [(g + 4.8, g - 4.8, True) for g in galleries]
        runs, a = [], x0
        for p, q, _ in marks:
            runs += [(a, p, False), (p, q, True)]
            a = q
        runs.append((a, x1, False))
        for a, b, gun in runs:
            for p, q in ([(a, b)] if not a > bx > b else [(a, bx), (bx, b)]):
                if p - q < .05:
                    continue
                S.on((p + q) / 2)
                yo = yg if gun else y1
                plan = [(p, hand * y0), (p, hand * (yo - (.7 if gun else 0))), (p - (.7 if gun else .01), hand * yo), (q + (.7 if gun else .01), hand * yo), (q, hand * (yo - (.7 if gun else 0))), (q, hand * y0)]
                m.prism(plan, gz - .11, gz, "upper", top_paint="deck", bottom=True)
                n = max(2, int(round((p - q) / 3.3)))
                for k in range(n + 1):
                    x = lerp(p - .15, q + .15, k / n)
                    F = Frame(m, (x, 0, 0))
                    F.plate([(0, hand * (side.y(x, gz - 1.2) - .02), gz - (1.9 if gun else 1.25)), (0, hand * (side.y(x, gz) - .02), gz - .1), (0, hand * (yo - .15), gz - .1)], .06, "upper")
                edge = [Vector((*c, gz)) for c in _offset(plan, -.06)]
                if gun:
                    bulwark(m, [edge[1] + (edge[0] - edge[1]) * .45] + edge[1:5] + [edge[4] + (edge[5] - edge[4]) * .45], .92, centre=((p + q) / 2, hand * y0, gz), ribs=1.0)
                else:
                    rail(m, [edge[1], edge[4]], 1.05, 2.1, 3)
        for g in galleries:                                      # ready-use lockers against her side, men with the next drums
            S.on(g)
            for dx in (-4.0, -.55, .55, 4.0):
                fit.locker(Frame(m, (g + dx, hand * (y0 + .42), gz), 90 * hand), (0, 0, 0), (.42, .8, .7))
            man(Frame(m, (g + .1, hand * (yg - .95), gz), 85 * hand), "look")
        k = 0
        x = x0 - 2.0
        while x > x1 + 2:
            if not any(abs(x - g) < 6.2 for g in galleries) and abs(x - bx) > 1.2:
                S.on(x)
                W = Frame(m, (x, hand * 13.86, gz), 90 * hand)
                low = hand == STBD and clear[0] > x > clear[1]    # (the island stands over the walk here: no headroom)
                what = k % 5
                if what == 0:
                    fit.reel(Frame(m, (x, hand * 14.35, gz)), (0, 0, 0), .34, .62)
                elif what == 1 and not low:
                    fit.stairs(m, (x + 1.3, hand * 14.9, gz), (x - .1, hand * 14.9, gz + 1.24), .55, rails=False)
                elif what == 2:
                    fit.hose(W, (.02, 0, .55), .24)
                    fit.locker(W, (.3, .9, 0), (.4, .9, .6))
                elif what == 3:
                    F = Frame(m, (x, hand * 15.72, gz - .1), 0)
                    fit.raft(F, (0, 0, -.55), 2.4, 1.1, .16, tilt=90, legs=False)
                    for dx in (-.8, .8):
                        F.rod((dx, 0, .0), (dx, -hand * .34, .06), .03, "upper", sides=5)
                else:
                    fit.lifebuoy(W, (.02, 0, .7))
                if not low and k % 2 == 0:
                    man(Frame(m, (x - 2.3, hand * 14.95, gz), (90 if k % 4 else -60) * hand), "rail" if k % 4 else "ease")
                k += 1
            x -= 5.4


def wireless(S, x, hand, gz, long=11.0):
    """A lattice aerial mast, let down outboard for flying."""
    m = S.m
    S.on(x)
    F = Frame(m, (x, hand * 15.3, gz - .3), 90 * hand, 0)
    F.box((.1, 0, -.1), (.8, 1.5, .5), "upper", top=(.8, .8))
    F.bar((-1.4, 0, -1.6), (.2, 0, -.3), .14, .12, "upper")
    w = lambda t: lerp(.42, .12, t)
    at = lambda t, k: Vector((.3 + long * t, (-1 if k == 0 else 1 if k == 1 else 0) * w(t), .1 + long * t * .05 + (.0 if k < 2 else w(t) * 1.5)))
    for k in range(3):
        F.rod(at(0, k), at(1, k), .045, "upper", rb=.03, sides=5)
    n = 9
    for i in range(n):
        a, b = i / n, (i + 1) / n
        for k in range(3):
            j = (k + 1) % 3
            F.rod(at(a, k), at(b, j), .02, "upper", sides=3, caps=(False, False))
            F.rod(at(b, k), at(b, j), .02, "upper", sides=3, caps=(False, False))
    tip = at(1, 2)
    F.rod(tip, Vector((.1, 0, 1.4)), .012, "rope", sides=3)


def tractor(S, x, y, z, yaw):
    """A small deck tractor and its driver."""
    F = Frame(S.on(x), (x, y, z), yaw)
    F.box((.1, 0, .52), (2.0, 1.0, .5), "bag", top=(.94, .9))
    F.box((.62, 0, .86), (.9, .82, .3), "bag", top=(.85, .8))
    F.box((-.62, 0, .82), (.5, .7, .12), "steel")
    F.bar((.12, 0, 1.0), (-.1, 0, 1.22), .05, .05, "steel")
    F.pipe([(-.14 + math.sin(t) * .05, math.cos(t) * .18, 1.25 + math.sin(t) * .16) for t in [2 * math.pi * k / 10 for k in range(10)]], .02, "steel", 4, closed=True)
    for sx, r in ((.66, .27), (-.6, .36)):
        for s in (-1, 1):
            F.lathe((sx, s * .52 - .11, r), (0, 1, 0), [(0, r * .8), (.03, r), (.19, r), (.22, r * .8)], "steel", 14)
    man(F.sub((-.55, 0, .42)), "sit", False)


def trolley(S, x, y, z, yaw, load="ammo"):
    """A bomb trolley, loaded, and the two who push it."""
    F = Frame(S.on(x), (x, y, z), yaw)
    F.box((0, 0, .34), (1.6, .62, .07), "steel")
    for sx in (-.55, .55):
        for s in (-1, 1):
            F.lathe((sx, s * .36 - .04, .17), (0, 1, 0), [(0, .17), (.08, .17)], "steel", 12)
        F.box((sx * .7, 0, .42), (.1, .5, .12), "steel")
    F.lathe((-.75, 0, .62), (1, 0, 0), [(0, .05), (.1, .14), (.5, .2), (1.1, .2), (1.35, .12), (1.45, .02)], load, 12)
    for a in range(4):
        t = math.radians(45 + 90 * a)
        F.plate([(-.78, math.cos(t) * .05, .62 + math.sin(t) * .05), (-.35, math.cos(t) * .16, .62 + math.sin(t) * .16), (-.5, math.cos(t) * .28, .62 + math.sin(t) * .28), (-.8, math.cos(t) * .28, .62 + math.sin(t) * .28)], .015, load)
    F.bar((-.8, 0, .34), (-1.3, 0, .95), .05, .05, "steel")
    man(F.sub((-1.75, .25, 0)), "haul", False)
    man(F.sub((-1.7, -.35, 0)), "load", False)


def island(S, iz):
    """Built on the middle line (see `Shifted`): the long house, the bridge's four levels, a tripod, the funnel, a second
    control abaft it."""
    m, y = S.m, S.y
    S.q = 1.0
    B1 = rpoly(sym([(41.4, 1.0), (40.0, 2.55), (5.0, 2.55)]), .9, 5)
    t1 = deckhouse(S, B1, iz, 2.7)
    sides(S, 38.8, 5.6, 2.55, iz, 2.7, 71, doors=(.2, .75))
    m.use("fore")
    A = Frame(m, (5.0, 0, iz), 180)
    fit.door(A, (0, .6, 0), .72, 1.65, ajar=95)
    fit.hose(A, (.02, -.9, .9))
    B2 = rpoly(sym([(39.4, .9), (38.2, 2.7), (26.4, 2.7), (25.6, 1.7)]), .8, 4)
    t2 = storey(S, B2, t1, 2.5, doors=(.4,), dress=(37.6, 26.8, 2.7), walk=(1.0, (150, 210), True), seed=5)
    lookouts(S, ((36.8, 3.35, 70), (32.4, 3.35, 85)), t1 + .02)
    B3 = rpoly(sym([(39.7, 1.1), (38.4, 3.0), (28.2, 3.0), (27.4, 1.9)]), .8, 4)
    t3 = storey(S, B3, t2, 2.45, win=(1.2, .7, .72), win_x=33.0, doors=(.25,), dress=(32.6, 28.6, 3.0), under=True, walk=(1.05, (150, 210), True), seed=7)
    lookouts(S, ((30.0, 3.7, 95), (35.4, 3.75, 75)), t2 + .02, False)
    # the open bridge: a screen with a wind-deflecting lip, the compass, glasses, the captain and his watch
    top = _offset(B3, .3)
    fit.gallery(m, top, t3 + .03, 1.2, screen=True, open_=(155, 205))
    lip = [Vector((*q, t3 + 1.21)) for q in fit.band_of(_offset(B3, .27), 33.5)]
    for a, b in zip(lip, lip[1:]):
        if (b - a).length < 2.2:
            m.add([a, b, b + Z * .2 + (b - Vector((33.0, 0, b.z))).normalized() * .22, a + Z * .2 + (a - Vector((33.0, 0, a.z))).normalized() * .22], [(0, 1, 2, 3)], "upper", True, lambda q: -Z)
            m.add([a + Z * .02, b + Z * .02, b + Z * .22 + (b - Vector((33.0, 0, b.z))).normalized() * .22, a + Z * .22 + (a - Vector((33.0, 0, a.z))).normalized() * .22], [(0, 1, 2, 3)], "upper", True, lambda q: Z)
    fit.compass(Frame(m, (38.4, 0, t3 + .03)), (0, 0, 0))
    for hand in (PORT, STBD):
        man(Frame(m, (37.4, hand * 1.0, t3 + .03), 12 * hand), "look")
        man(Frame(m, (34.6, hand * 2.3, t3 + .03), 80 * hand), "look" if hand > 0 else "point")
        G = Frame(m, (36.2, hand * 2.5, t3 + .03), 60 * hand)
        fit.glasses(G, (.3, 0, 0), 1.25, 1.3)
        man(G.sub((-.15, 0, 0)), "look")
    lamps(S, 29.4, 2.55, t3 + .03, 90)
    B4 = rpoly(sym([(34.0, .7), (33.2, 1.75), (28.9, 1.75)]), .6, 4)
    t4 = storey(S, B4, t3, 2.35, doors=(.3,), dress=(32.6, 29.3, 1.75), seed=9)
    fit.column(m, 31.4, t4, t4 + .7, 1.35, 1.3, rings=(.9,))
    fit.director(y, "director.fore", 31.4, t4 + .7, 3.9, r=1.35, high=1.65, style="box")
    # the tripod, its aerial and the homing beacon's drum
    mx = 24.0
    head, ends = fit.mast(y, mx, t1, 17.4, lean=.02, legs=2.7, spread=2.0, yards=((.58, .30), (.76, .19)), r=.27, nest=.44)
    S.on(mx)
    H = Frame(m, head)
    H.lathe((0, 0, -.06), (0, 0, 1), [(0, .1), (.02, .42), (.5, .42), (.54, .3), (.66, .3)], "upper", 16)
    fit.spin_radar(y, "radar.air", head + Z * .55, "mattress", 3.8, 1.7)
    m.use("fore")
    flags(S, 25.4, 2.35, t1, ends, 1.5, 4)
    m.socket("ensign", (head.x - 1.0, 0, head.z - 3.0), (-1, 0, 0), "fore", "the battle ensign flies from the island's mast")
    # the funnel on its house, cowls and rafts about it, a searchlight platform on each side
    fx = 14.6
    b = rr(19.6, 9.4, -2.3, 2.3, .8, 4)
    fit.house(m, 0, 0, 0, t1, .9, plan=b)
    fit.funnel(y, fx, t1 + .9, 9.6, 8.4, 3.9, .05, .13, "UK", n=44, platform=.52)
    y.fire_points.append((fx + 5.2, 0, t1))
    for hand in (PORT, STBD):
        fit.cowl(Frame(m, (20.6, hand * 1.7, t1)), (0, 0, 0), .42, 2.3, 16)
    # the after control: a house, a pom-pom's director in a tub on it, searchlights, look-outs
    B5 = rpoly(sym([(9.0, 1.9), (8.4, 2.35), (5.6, 2.35), (5.2, 1.9)]), .5, 4)
    t5 = storey(S, B5, t1, 2.3, dress=(8.2, 5.9, 2.35), doors=(.5,), seed=12, rails=True)
    fit.tub(m, (7.1, 0, t5), 1.05, 1.0, 20, shelf=0, ribs=1.0, open_to=180)
    G = Frame(m, (7.1, 0, t5 + .03))
    G.lathe((.2, 0, 0), (0, 0, 1), [(0, .2), (.9, .14), (.92, .3), (1.05, .3)], "upper", 12)
    G.rod((.2, -.7, 1.25), (.2, .7, 1.25), .1, "upper", sides=10)
    G.box((.2, 0, 1.25), (.4, .5, .34), "gunmetal")
    man(G.sub((-.45, 0, 0)), "look")
    lights(S, 22.2, 3.1, t1 + 2.5, .5, 90, crew=False, foot=t1)
    edge_rail(S, B1, t1, gaps=((39.8, 0, 3.0), (22.2, 3.1, 1.4), (22.2, -3.1, 1.4)), boxes=((26.0, 41.5, -3, 3), (23.8, 27.0, -3, 3), (5.0, 9.2, -3, 3)))
    for hand in (PORT, STBD):
        for x, yaw, pose in ((19.0, 80, "ease"), (11.4, 100, "stand")):
            man(Frame(m, (x, hand * 2.4, t1), yaw * hand), pose)
        fit.raft(Frame(m, (15.4, hand * 2.62, iz + 1.35)), (0, 0, 0), 2.6, 1.2, .16, tilt=-hand * 86, legs=False)
        fit.raft(Frame(m, (11.6, hand * 2.62, iz + 1.35)), (0, 0, 0), 2.6, 1.2, .16, tilt=-hand * 86, legs=False)


def carrier():
    """The plain fleet carrier."""
    S = Ship("Carrier", "Aircraft carrier (our own model)", "carrier", "PLAIN", dict(L=L, B=28.5, D=7.0, T=8.2, sheer=1.2, rake=6.0, counter=4.5, flare=.5, fine=1.75, full=.7),
             break_x=-2.0, colours={"plane": "5A6468", "door": "6A737A", "roof": "707A81", "bag": "6A6A48"})
    m, y, h = S.m, S.y, S.h
    Z0 = y.deck(0.0)
    fd = Z0 + HANGAR
    iz = fd + .7
    gz = iz - 1.28
    lifts = (L * .27, -L * .24)
    side = Side(S, fd)
    bays = {PORT: [(70.0, 62.6, 2.4), (36.4, 20.0, 3.6), (-14.4, -34.0, 3.6), (-66.0, -73.4, 2.4)], STBD: [(70.0, 62.6, 2.4), (30.4, 14.0, 3.6), (-28.0, -44.4, 3.6), (-66.0, -73.4, 2.4)]}
    side.plate(bays, -99.0)
    flight_deck(S, fd, iz, lifts)
    for i, lx in enumerate(lifts):
        lift(S, i + 1, lx, iz, HANGAR)
    # ---- the hangar's after wall, with its roller door, over the open quarterdeck
    m.use("aft")
    ts = [i / 5 for i in range(6)]
    k = (-1, -.6, -.2, .2, .6, 1)
    v = [Vector((-99.0, side.at(-99.0, t) * q, lerp(side.foot(-99.0), fd, t))) for t in ts for q in k]
    m.add(v, [(r * 6 + i, r * 6 + i + 1, (r + 1) * 6 + i + 1, (r + 1) * 6 + i) for r in range(5) for i in range(5)], "upper", False, lambda q: -X)
    W = Frame(m, (-99.0, 0, S.D(-99.0)), 180)
    n = 15
    for i in range(n):
        W.box((.05 + (.03 if i % 2 else 0), 0, .3 + i * .36), (.1, 7.2, .34), "door")
    W.box((.16, 0, .3 + n * .36 + .2), (.5, 8.0, .6), "upper", top=(.8, 1))
    for s in (-1, 1):
        W.box((.1, s * 3.75, 2.9), (.26, .3, 5.8), "upper")
        fit.door(W, (0, s * 5.6, 0), .72, 1.65, ajar=100 if s > 0 else 0)
        fit.ladder(W, (0, s * 7.6, .1), 9.0, .42)
        fit.hose(W, (.02, s * 6.6, 1.1))
        for zz in (3.4, 6.0):
            for q in (4.8, 6.4):
                fit.scuttle(W, (0, s * q, zz), .17)
        W.box((.14, s * 4.7, 4.6), (.26, .5, .6), "upper", top=(.9, .94))
    F = Frame(m, (0, 0, 0))
    for x, f in ((-103.4, .82), (-108.6, .78)):
        for hand in (PORT, STBD):
            yy = hand * h.half_at(x) * f
            z = S.D(x, yy)
            m.lathe((x, yy, z - .05), Z, [(0, .5), (.12, .5), (.14, .3), (fd - z - .5, .3), (fd - z, .62)], "upper", 14, (False, False))
            F.bar((x, yy, fd - 1.7), (x, yy + hand * 2.4, fd - .3), .16, .16, "upper")
            F.bar((x, yy, fd - 1.7), (x + 2.4, yy, fd - .3), .16, .16, "upper")
    # ---- the four gun houses in the deck's notches
    for i, gx in enumerate((L * .37, -L * .4)):
        for hand in (PORT, STBD):
            yg, zg = 28.5 / 2 * .97 + .6, fd - 3.4
            sponson(S, side, gx, yg, zg, 3.0, 3.9 if gx > 0 else 3.4, hand)
            S.on(gx)
            fit.house_twin_dp(y, f"sec.{'P' if hand == PORT else 'S'}{i + 1}", gx, zg, 3.6, 0.0, hand * yg, 0.0 if gx > 0 else 180.0, (-150, 30) if (hand == PORT) == (gx > 0) else (-30, 150),
                              elev=(-5, 80), rest=8.0, bore=.11, long=4.6, style="UK")
            S.on(gx)
            back = 180 if gx > 0 else 0
            for dx, dy, pose in ((-2.5, -1.9, "ease"), (-1.4, -2.7, "stand")):
                q = 1 if gx > 0 else -1
                man(Frame(m, (gx + dx * q, hand * (yg + dy), zg + .02), 90 * hand + back * .2), pose)
            a = side.y(gx, zg + 1)
            fit.ladder(Frame(m, (gx - (2.4 if gx > 0 else -2.4), hand * a, zg), 90 * hand), (.0, 0, 0), fd - zg + .5, .42)
    # ---- the island, built amidships and moved to her starboard edge
    yc = STBD * (WIDE - 2.35)
    for x, up in ((45.4, 1.5), (1.4, 0.0)):                      # the eight-barrelled guns before and abaft it
        S.on(x)
        z = tub_on(S, x, yc, iz, 2.35, up=up, open_to=180 if x > 20 else 0)
        light(S, "pom8", x, yc, z, -70 if x > 20 else -110, 2.35)
        lockers(S, x, yc, z, 2.35, 3, start=110, spread=80)
    with Shifted(S, yc):
        island(S, iz)
    m.use("fore")
    F = Frame(m, (0, 0, 0))                                      # knees under the island where it stands out over the walkway
    for x in [7.0 + 3.6 * i for i in range(10)]:
        F.plate([(x, -14.42, iz - .75), (x, -14.42, iz - .02), (x, yc - 2.5, iz - .02)], .08, "upper")
    # ---- the walkway, the guns along it, aerial masts let down
    galleries = (L * .3, L * .19, -L * .1, -L * .22, -L * .34)
    edge_walk(S, side, gz, galleries, (42.5, 4.0))
    for gx in galleries:
        for hand in (PORT, STBD):
            for dx in (-2.4, 2.4):
                S.on(gx)
                light20(S, gx + dx, hand * 15.55, gz, hand * 90)
    for x, hand in ((56.6, PORT), (56.6, STBD), (-63.6, PORT), (-63.6, STBD)):
        wireless(S, x, hand, gz)
    z = tub_on(S, 50.6, yc, iz, 2.35, open_to=180)
    light(S, "pom8", 50.6, yc, z, -60, 2.35)
    # ---- boats and rafts in the bays
    for hand in (PORT, STBD):
        for i, (x0, x1, deep) in enumerate(bays[hand]):
            x = (x0 + x1) / 2
            S.on(x)
            zf = lerp(side.foot(x), fd, ROWS[1])
            yw = side.at(x, ROWS[1])
            G = Frame(m, (0, 0, 0))
            if deep > 3:
                for j, dx in enumerate((-(x0 - x1) / 4, (x0 - x1) / 4)):
                    long = min(7.2, (x0 - x1) / 2 - 1.0)
                    fit.chocked(G, (x + dx, hand * (yw - 1.75), zf + .02), long, 2.0, .95, "motor" if (i + j) % 2 else "whaler", (i + j) % 3 == 0)
                    for e in (-1, 1):                            # the head of its davit, slung under the bay's roof
                        G.box((x + dx + e * long * .36, hand * (yw - .9), zf + 4.33), (.24, 2.6, .28), "upper")
                        m.rod((x + dx + e * long * .36, hand * (yw - 1.75), zf + 1.3), (x + dx + e * long * .36, hand * (yw - 1.75), zf + 4.25), .02, "rope", sides=4)
                for dx, pose, yaw in ((0.0, "rail", 90), (.8, "ease", 40), ((x0 - x1) / 2 - .8, "haul", 200)):
                    man(Frame(m, (x + dx, hand * (yw - .75), zf + .02), yaw * hand), pose)
            else:
                fit.raft(Frame(m, (x + 1.6, hand * (yw - 1.3), zf + .02)), (0, 0, 0), 2.4, 1.2, .16, stack=3)
                fit.bitts(Frame(m, (x - 1.7, hand * (yw - .9), zf + .02)), (0, 0, 0), .8)
                man(Frame(m, (x - .5, hand * (yw - .75), zf + .02), 90 * hand), "rail")
                man(Frame(m, (x - 2.8, hand * (yw - .8), zf + .02), 60 * hand), "stand")
    # ---- what hangs on her side: trunks, doors, scuttles, a boom, ladders
    for hand in (PORT, STBD):
        busy = [(b[0] + 1.0, b[1] - 1.0) for b in bays[hand]]
        open_ = lambda x, r=0.0: all(not (a + r > x > b - r) for a, b in busy)
        for j, x in enumerate([74.0 - 7.7 * i for i in range(21)]):
            if not open_(x, .8) or abs(x + 2.0) < 1.6:
                continue
            S.on(x)
            z0, z1 = Z0 + 1.5, gz - (2.2 if any(abs(x - g) < 5.4 for g in galleries) else 1.5)
            p, q = Vector((x, hand * (side.y(x, z0) - .02), z0)), Vector((x, hand * (side.y(x, z1) - .02), z1))
            if j % 3 == 0:                                       # a ventilation trunk, its louvred mouth low down
                w = Y * hand * .26
                Frame(m, (0, 0, 0)).bar(p + w * .5, q + w * .5, 1.1, .56, "hull", up=(0, hand, 0))
                for t in range(5):
                    Frame(m, (0, 0, 0)).box(p.lerp(q, (.35 + t * .24) / (q - p).length) + w * 1.62, (.9, .14, .07), "door", roll=-hand * 30)
            elif j % 3 == 1:                                     # a steam pipe with its flanges
                off = Y * hand * .16
                F.pipe([p + off, q + off], .09, "hull", 8)
                for t in (.1, .4, .7, .95):
                    c = p.lerp(q, t) + off
                    F.lathe(c - Z * .05, (0, 0, 1), [(0, .16), (.1, .16)], "hull", 10)
                    F.box(c - Y * hand * .12, (.08, .16, .08), "hull")
            else:
                B = Frame(m, (x, hand * (side.y(x, Z0 + 5.4) - .01), Z0 + 5.4), 90 * hand)
                B.box((.12, 0, 0), (.3, 1.1, 1.5), "hull", top=(.7, .96))
                fit.lifebuoy(Frame(m, (x + 2.1, hand * side.y(x + 2.1, Z0 + 1.6), Z0 + 1.6), 90 * hand), (.02, 0, 0))
        x = 92.0
        while x > -96.0:                                         # two rows of scuttles in the plated side, over the hull's own
            for z in (Z0 + 1.62, Z0 + 6.9):
                if (z < Z0 + 3 and not open_(x, .3)) or abs(x + 2) < .8 or (z > Z0 + 3 and (int(x) % 3 == 0 or x > 76 or x < -84)):
                    continue
                S.on(x)
                a, b = side.y(x, z), side.y(x, z + .3)
                fit.scuttle(Frame(m, (x, hand * (a - .01), z), 90 * hand, -math.degrees(math.atan2(b - a, .3))), (0, 0, 0), .17)
            x -= 3.1
        for x in (50.0, -10.6, -52.0):                           # (a door in her side, its ladder rungs below)
            S.on(x)
            B = Frame(m, (x, hand * side.y(x, Z0 + 1.0), Z0 + .75), 90 * hand)
            fit.door(B, (.0, 0, 0), .75, 1.7)
    S.scuttles(-104.0, 104.0, 1.75, 3.1, .17, low=2.0)
    S.scuttles(-94.0, 98.0, 3.95, 3.1, .17, low=2.4)
    S.cable(-108, 100, .6, .07)
    gangway(S, -56.0, .5, 9.5)
    # ---- the crane abaft the island, folded along the deck's edge; the mobile crane
    m.use("aft")
    fit.crane(Frame(m, (0, 0, 0)), (-6.0, STBD * 13.0, iz), 5.4, 9.5, 180.0, 6.0, hook=.05)
    # ---- the forecastle's tip and the cable deck's openings, her anchors
    m.use("fore")
    for hand in (PORT, STBD):
        p, nn = h.side(103.4, h.deck_z(103.4) - 2.3, hand)
        fit.anchor(m, p, nn, 1.1)
        y.rust_at.append((p.x, p.y, p.z - .3, 4.0))
        for x in (94.6, 91.0, 87.4):                             # (mooring ports: framed holes with a roller in them)
            z = Z0 + 2.7
            a, b = side.y(x, z), side.y(x, z + .4)
            t = math.degrees(math.atan2(side.y(x - 1, z) - side.y(x + 1, z), 2.0))
            G = Frame(m, (x, hand * (a + .01), z), (90 - t) * hand, -math.degrees(math.atan2(b - a, .4)))
            G.box((.0, 0, .35), (.1, 1.7, .95), "black")
            for q in ((0, -.1), (0, .8)):
                G.box((.05, 0, q[1]), (.2, 1.9, .12), "hull")
            for s in (-1, 1):
                G.box((.05, s * .9, .35), (.2, .12, .95), "hull")
                G.lathe((.06, s * .35, -.02), (0, 0, 1), [(0, .1), (.74, .1)], "steel", 10)
        fit.bitts(S.F(111.2, hand * .75), (0, 0, 0), .55)
    S.deck_rails(109.8, 114.0, .16, 1.4)
    man(S.F(110.6, 0.0, None, 160), "stand")
    # ---- the quarterdeck: capstan, reels, boats, hands
    m.use("aft")
    S.deck_rails(-112.6, -99.4)
    S.bitts((-102.2, -110.4), .85, 1.0)
    fit.capstan(S.F(-106.6, 0), (0, 0, 0), .55, 1.0)
    fit.hatch(S.F(-101.8, 0.6), (0, 0, 0), 1.6, 1.2, .5, open_=True)
    for hand in (PORT, STBD):
        fit.reel(S.F(-101.4, hand * 4.2), (0, 0, 0), .55, 1.0)
        fit.mushroom(S.F(-109.4, hand * 2.6), (0, 0, 0), .32, .85)
        fit.chocked(S.F(0, 0, 0), (-105.6, hand * 5.2, S.D(-105.6, 5.2)), 6.6, 1.9, .9, "whaler", hand > 0)
        fit.paravane(S.F(-110.2, hand * 1.1), (0, 0, 0))
        man(S.F(-103.2, hand * 2.6, None, 170 * hand), "haul")
        man(S.F(-108.0, hand * 3.4, None, 120 * hand), "stand")
        man(S.F(-111.0, hand * 3.4, None, 150 * hand), "rail")
    S.staffs(4.2, ensign=False)
    # ---- the flight deck's hands, tractors and trolleys, by the island and along the port edge
    for x, yy, yaw, pose in ((52.0, -7.6, 60, "point"), (49.0, -6.9, 10, "stand"), (47.6, -7.9, 300, "ease"), (36.0, -8.2, 90, "ease"), (33.8, -7.7, 200, "stand"), (32.6, -8.4, 20, "point"), (22.0, -8.0, 90, "stand"),
                             (10.0, -7.8, 120, "ease"), (8.6, -7.4, 300, "stand"), (-1.0, -7.2, 80, "point"), (-9.0, -7.0, 180, "stand"), (-11.0, -7.6, 170, "haul"), (-18.0, -11.6, 90, "ease"), (-19.4, -12.4, 60, "stand"), (-27.0, -12.2, 90, "stand"),
                             (71.0, 11.9, 270, "stand"), (58.0, 12.4, 280, "ease"), (56.4, 12.0, 250, "point"), (44.0, 12.5, 270, "stand"), (30.0, 12.3, 270, "ease"), (28.6, 12.8, 255, "stand"), (12.0, 12.6, 270, "stand"), (-6.0, 12.4, 280, "point"), (-24.0, 12.3, 260, "ease"), (-30.0, 12.7, 270, "stand")):
        man(Frame(S.on(x), (x, yy, iz + .01), yaw), pose)
    tractor(S, 5.4, -6.9, iz + .01, 178)
    tractor(S, -13.6, -11.2, iz + .01, 10)
    trolley(S, 24.6, -7.6, iz + .01, 5)
    trolley(S, 27.8, -7.6, iz + .01, 5)
    trolley(S, -17.0, 12.0, iz + .01, 184)
    # ---- where the aircraft stand, leave and land
    m.part("deckpark", "aft", (-L * .26, 0, iz), kind="fixed",
           note="where her aircraft are ranged: the range named in `deck_park` stands at this pivot (its x forward) and rides with this part")
    m.info.setdefault("file", {})["deck_park"] = [{"model": "DeckPark_CarrierFighter"}]
    m.socket("launch", (L * .42, 0, iz + 1.5), (1, 0, 0), "fore", "an aircraft leaves the deck here, climbing ahead")
    m.socket("land", (-L * .43, 0, iz + 2.5), (-1, 0, .1), "aft", "an aircraft comes in over the stern here")
    S.screws(4, 3, 2.3)
    y.fire_points += [(L * .2, 0.0, iz), (-L * .08, 0.0, iz), (-L * .27, 0.0, iz)]
    return S.done(1.2, .3)


CARRIERS = {"Carrier": carrier}
