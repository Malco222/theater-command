"""The fine ships of the battle: every navy's destroyers, cruisers and battleships and the merchantmen, fitted out as
the close camera wants them (shipfit.py makes the fittings; shipyard.py the hulls; shipfine.py finishes the file).

    python fineships.py <out folder> <name,name,...|all> [--was=<folder of the game's files>]

writes <out>/<name>.json in the finished form (near, mid, far, each with its shade), and with --was checks that every
part, pivot and socket the battle steers by is still where it was. A ship keeps the layout of the plain model of the
same name (ships.py): her length, her guns and where they turn, her tubes, screws and sockets. What is new is what is
built round them. Every design is our own, from general knowledge of the types; no ship carries a name, a number or a
party's emblem, and her paint never depends on the year.
"""
import json
import math
import os
import random
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import bpy  # noqa: E402,F401  (mathutils comes with it)
from mathutils import Vector, noise  # noqa: E402

import shipfit as fit  # noqa: E402
from rigid import PORT, STBD, X, Y, Z, Model, lerp, smooth  # noqa: E402
from shipfit import Frame, man, rail, rr  # noqa: E402
from shipyard import Hull, Yard, livery, weather_for  # noqa: E402
from ships import sockets_common  # noqa: E402

HANDS = ((PORT, "port"), (STBD, "starboard"))


class FineHull(Hull):
    """A hull with more rows of points up her side, laid by height, so that a level line of paint can run along her."""

    def __init__(self, *a, line=None, rows=(1.6, 2.5, 3.3), upper=4, boot=.85, aft=5.5, **k):
        super().__init__(*a, **k)
        self.aft = aft                                   # how full her stern is in plan (the plain models' is 3.4)
        self.line, self.rows, self.nup, self.boot_top = line, rows, upper, boot
        self.seams = ()                                  # (her plating is the game's material's work)
        if self.stern == "cruiser":                      # (round in plan, right to its middle)
            self.more_frames = [-1 + t for t in (.0002, .0009, .002, .0036, .0056, .0082, .0115, .0155)]

    def beam(self, u):
        if u >= 0.0 or self.stern == "transom":
            return super().beam(u)
        return self.B * .5 * max(0.0, 1.0 - (-u) ** self.aft) ** .5

    def shares(self, u):
        zd = self.deck_z(self.frame_x(u) + self.lean(u))
        if self.line:
            low = min(self.line, zd - .02)                                 # (the level line runs out to nothing where her deck comes down to it)
        elif self.step_at is not None or self.step_aft_at is not None:     # (the rows run through the break of her forecastle level, as her plates do)
            x = self.frame_x(u) + self.lean(u)
            low = zd - .02 - (self.step if self.step_at is not None and x > self.step_at else 0.0)
            if self.step_aft_at is not None:                               # (a quarterdeck cut down, or, less than nothing, a raised poop)
                low -= self.step_aft if self.step_aft > 0 and x >= self.step_aft_at else -self.step_aft if self.step_aft < 0 and x < self.step_aft_at else 0.0
        else:
            low = zd * .62
        k = min(1.0, (low - self.boot_top) / max(self.rows[-1] + .4 - self.boot_top, .1))
        z = [self.boot_top + (r - self.boot_top) * (k if self.rows[-1] > low - .3 else 1.0) for r in self.rows]
        z += [low + (zd - low) * i / self.nup for i in range(self.nup + 1)]
        return [-.07, 0.0, self.boot_top / zd] + [q / zd for q in z]


class Ship:
    """A ship being built and fitted out: her model, hull and yard, and where her deck is."""

    def __init__(self, name, title, cls, tag, hull, break_x, line=None, colours=None, deck="deck", frames=None, two_tone=False, hull_paint=None):
        paints = livery(tag, cls)
        paints.update(fit.paints_of(tag))
        paints.update(colours or {})
        self.m = m = Model(name, title, "ship", paints, True)
        self.h = h = FineHull(line=line, **hull)
        self.y = Yard(m, h, break_x=break_x)
        self.y.soot_at, self.y.rust_at = [], []
        self.tag, self.cls = tag, cls
        self.half = h.B / 2
        m.paints.setdefault("hull.side", paints["upper"])
        m.paint_at = {k: i for i, k in enumerate(m.paints)}
        self.y.hull(deck, frames=frames or int(max(112, min(200, h.L * 1.0))), side=(lambda q: q.z > min(line, h.deck_z(q.x) - .02) - .001 and h.deck_z(q.x) > line + .02) if (line and two_tone) else None)
        a, b = m.paint_at["hull.side"], m.paint_at["upper"]
        hull = m.paint_at["hull"]
        torn = m.paint_at["torn"]
        for i, (f, p) in enumerate(zip(m.faces, m.fpaint)):
            if p == torn and abs(m.verts[f[0]].x) > h.L * .4:              # (the narrow end of her stem and stern is side, not a torn edge)
                z = sum(m.verts[k].z for k in f) / len(f)
                m.fpaint[i] = m.paint_at["antifoul" if z < -.25 else "boot" if z < .64 else "hull" if not (line and two_tone) or z < line else "upper"]
                continue
            if p in (a, hull):
                q = [m.verts[k] for k in f[:3]]
                n = (q[1] - q[0]).cross(q[2] - q[0])
                if n.z > .97 * n.length and q[0].z > 1.5:                    # (the waterway along her deck's edge is deck, not side)
                    m.fpaint[i] = m.paint_at["deck"]
                elif p == a:
                    m.fpaint[i] = b
        del m.paints["hull.side"]
        m.paint_at = {k: i for i, k in enumerate(m.paints)}
        self.head = None

    def edge(self, x):
        return self.h.half_at(x)

    def D(self, x, y=0.0):
        """The deck's own height at a place (its camber counted)."""
        e = self.h.half_at(x)
        half = max(e - .35, e * .5)
        f = min(1.0, half / 4.0)
        t = min(abs(y) / max(half, .01), 1.0) * 3.0
        k = min(int(t), 2)
        c = lambda i: 1.0 - (i / 3.0) ** 2
        return self.h.deck_z(x) + .02 + .22 * f * lerp(c(k), c(k + 1), t - k)

    def on(self, x):
        return self.y.on(x)

    def F(self, x, y=0.0, z=None, yaw=0.0):
        """A frame on her deck (or at a height), in the half of her it stands on."""
        self.on(x)
        return Frame(self.m, (x, y, self.D(x, y) if z is None else z), yaw)

    def man(self, x, y, z=None, yaw=0.0, pose="stand", **k):
        man(self.F(x, y, z, yaw), pose, **k)

    def deck_rails(self, x0, x1, inset=.22, every=1.7, wires=3, gaps=(), high=1.05):
        for hand in (PORT, STBD):
            pts, x = [], x0
            n = max(2, int((x1 - x0) / every))
            for k in range(n + 1):
                x = lerp(x0, x1, k / n)
                y = max(.05, self.edge(x) - inset) * hand
                pts.append((x, y, self.D(x, y)))
            run = []
            for p in pts:
                if any(a < p[0] < b for a, b in gaps):
                    if len(run) > 1:
                        rail(self.m, run, high, 9.0, wires, on=lambda q: self.y.half(q.x))
                    run = []
                else:
                    run.append(p)
            if len(run) > 1:
                rail(self.m, run, high, 9.0, wires, on=lambda q: self.y.half(q.x))

    def scuttles(self, x0, x1, drop, every=2.4, r=.16, skip=(), low=1.5):
        x = x0
        while x <= x1:
            if not any(a <= x <= b for a, b in skip):
                for hand in (PORT, STBD):
                    z = self.h.deck_z(x) - drop
                    if z > low:
                        p, n = self.h.side(x, z, hand)
                        self.m.use(self.y.half_of(p, hand))
                        F = Frame(self.m, p, math.degrees(math.atan2(n.y, n.x)), math.degrees(math.asin(n.z)))
                        F.lathe((-.02, 0, 0), (1, 0, 0), [(0, r * 1.38), (.06, r * 1.04)], "steel", 10, (False, False))
                        F.disc((.02, 0, 0), (1, 0, 0), r * 1.05, "glass", 10)
            x += every

    def cable(self, x0, x1, drop=.55, r=.055, every=2.2):
        """The degaussing cable along her side."""
        for hand in (PORT, STBD):
            pts = []
            n = int((x1 - x0) / every)
            for k in range(n + 1):
                x = lerp(x0, x1, k / n)
                p, nn = self.h.side(x, self.h.deck_z(x) - drop, hand)
                pts.append(p + nn * (r * .8))
            k = next(i for i, p in enumerate(pts) if p.x >= self.y.break_x)
            for part, q in (("aft", pts[:k + 1]), ("fore", pts[k:])):
                self.m.use(part)
                Frame(self.m, (0, 0, 0)).pipe(q, r, "hull", 5)

    def ground_tackle(self, x_hawse, x_cap, spread, k=.6, drop=1.7, chain=.26, capstans=2, reel_at=None):
        """Hawse pipes and their anchors, cables, capstans, bitts on the forecastle."""
        h = self.h
        for hand in (PORT, STBD):
            self.m.use("fore")
            y0 = hand * min(spread, h.half_at(x_hawse) * .5)
            y1 = hand * (spread * .72 if capstans == 2 else .5)
            F = self.F(x_hawse, y0)
            F.pipe([(math.cos(2 * math.pi * i / 12) * .42 * k * 1.3, math.sin(2 * math.pi * i / 12) * .36 * k * 1.3, .05) for i in range(12)], .09 * k * 1.3, "steel", 6, closed=True)
            F.disc((0, 0, .035), (0, 0, 1), .38 * k * 1.3, "black", 12)
            fit.chain(self.m, [(x_hawse - .1, y0, 0), (x_cap + .55, y1, 0)], self.D, chain)
            xm = lerp(x_hawse, x_cap, .55)                       # the slip and the compressor on each cable
            G = self.F(xm, lerp(y0, y1, .55))
            G.box((0, 0, .12), (.5, .42, .24), "steel", top=(.8, .8))
            if capstans == 2 or hand == PORT:
                fit.capstan(self.F(x_cap, y1 if capstans == 2 else 0.0), (0, 0, 0), .46 * (k + .4), .95)
            p, n = h.side(x_hawse + 1.7 * k, h.deck_z(x_hawse) - drop, hand)
            fit.anchor(self.m, p, n, k * 1.15)
            self.y.rust_at.append((p.x, p.y, p.z - .3, 3.0 + 2.0 * k))

    def bitts(self, xs, k=.8, inset=.95):
        for x in xs:
            for hand in (PORT, STBD):
                y = hand * (self.edge(x) - inset)
                fit.bitts(self.F(x, y), (0, 0, 0), k)
                fit.fairlead(self.F(x + 1.5 * k + .4, hand * (self.edge(x + 1.5 * k + .4) - .2), None, 90 * hand), (0, 0, 0), k)

    def staffs(self, high=4.2, ens_x=None, ensign=True, off=0.0):
        """The ensign and jack staffs (`off`: the ensign's stands that far to port, clear of a stern gun's barrel)."""
        m, h = self.m, self.h
        m.use("aft")
        ex = -h.L * .49 if ens_x is None else ens_x
        z = self.D(ex)
        m.rod((ex, off, z - .05), (ex - high * .12, off, z + high), .05, "upper", rb=.03, sides=8)
        for s in (-1, 1):
            m.rod((ex + .7, off + s * .45, z - .03), (ex - high * .06, off, z + high * .5), .02, "upper", sides=5)
        m.ball((ex - high * .12, off, z + high), .06, "brass", 8, 6)
        if ensign:
            m.socket("ensign", (ex - high * .12, off, z + high - .2), (-1, 0, 0), "aft", "the ensign flies from the staff on her stern")
        ens = Vector((ex - high * .12, off, z))
        m.use("fore")
        jx = h.L * .49
        z = self.D(jx)
        m.rod((jx, 0, z - .05), (jx + .3, 0, z + 2.6), .035, "upper", rb=.022, sides=8)
        m.ball((jx + .3, 0, z + 2.6), .045, "brass", 8, 6)
        m.socket("jack", (jx + .3, 0, z + 2.4), (1, 0, 0), "fore")
        return ens, Vector((jx + .3, 0, z + 2.6))

    def screws(self, n, blades, r, rudders=1):
        aft, self.h.aft = self.h.aft, 3.4                # (where the plain model has them: the battle knows their places)
        self.y.screws_and_rudder(screws=n, blades=blades, r=r, rudders=rudders)
        self.h.aft = aft

    def prop_guards(self, x):
        """The light frames standing out over the screws."""
        for hand in (PORT, STBD):
            p, n = self.h.side(x, 1.6, hand)
            self.m.use("aft")
            F = Frame(self.m, (0, 0, 0))
            a, b = self.h.side(x + 2.6, 1.7, hand)[0], self.h.side(x - 2.6, 1.7, hand)[0]
            o = Vector((x, p.y + hand * 1.0, 1.7))
            F.pipe([a, Vector((x + 1.4, o.y - hand * .2, 1.7)), o, Vector((x - 1.4, o.y - hand * .2, 1.7)), b], .06, "hull", 7)
            for q in (Vector((x + 1.4, o.y - hand * .2, 1.7)), Vector((x - 1.4, o.y - hand * .2, 1.7))):
                s, _ = self.h.side(q.x, 2.9, hand)
                F.rod(q, s, .04, "hull", sides=6)

    def wires(self, pairs, r=.018):
        for a, b, sag in pairs:
            a, b = Vector(a), Vector(b)
            self.on(a.x)
            n = 8 if sag else 1
            pts = [a.lerp(b, k / n) - Z * sag * 4 * (k / n) * (1 - k / n) for k in range(n + 1)]
            for p, q in zip(pts, pts[1:]):
                self.m.rod(p, q, r, "rope", sides=3, caps=(False, False), smooth=False)
            if sag:
                for t in (.06, .94):
                    q = a.lerp(b, t) - Z * sag * 4 * t * (1 - t)
                    self.m.rod(q - (b - a).normalized() * .16, q + (b - a).normalized() * .16, .045, "flash", sides=6)

    def done(self, rusty=1.0, salt=.25):
        sockets_common(self.y)
        self.y.rusty = rusty
        base = weather_for(self.y)
        h = self.h

        N = lambda *q: noise.noise(Vector(q))

        def w(p, n, paint, part):
            """How worn, sooted and salted a place is: broad and even, heavier low down and under the hawse (the streaks
            themselves are drawn by the game's material)."""
            wear, soot = base(p, n, paint, part)[:2]
            s = 0.0
            if paint in ("hull", "boot"):
                up = min(max(p.z / max(h.deck_z(p.x), .5), 0.0), 1.0)
                wear = rusty * (.05 + .13 * (1.0 - up) ** 1.5) * (.75 + .5 * N(p.x * .06, p.z * .3, 3.1))
                for x, y, z, reach in self.y.rust_at:
                    if abs(p.x - x) < 1.4 and p.y * y > 0 and z - reach < p.z <= z + .6:
                        wear = max(wear, .42 * (1.0 - (z - p.z) / reach) * (1.0 - abs(p.x - x) / 1.6))
                if p.z > 0:
                    s = salt * max(0.0, 1.0 - p.z / 2.8) ** 1.3 * (.6 + .6 * N(p.x * .09, 5.0, p.z * .2))
            return min(max(wear, 0.0), 1.0), soot, min(max(s, 0.0), .3)
        self.m.weather = w
        return self


def gun_letters(guns):
    fore = [g for g in guns if g[0] > 0]
    aft = [g for g in guns if g[0] <= 0]
    return fore + aft, ["ABCD"[i] for i in range(len(fore))] + ["WXY"[3 - len(aft) + i] for i in range(len(aft))]


# =========================================================================================================================
# Destroyers
# =========================================================================================================================
def amidships_gear(S, x0, x1, y, seed=0):
    """What lies about a destroyer's waist: a row of lockers, vents, reels, hatches, along one line fore and aft."""
    rg = random.Random(seed)
    x = x0
    while x > x1:
        w = rg.random()
        F = S.F(x, y)
        if w < .25:
            fit.locker(F, (0, 0, 0), (.5, 1.1, .85))
        elif w < .5:
            fit.mushroom(F, (0, 0, 0), .26, .8)
        elif w < .7:
            fit.reel(F, (0, 0, 0), .34, .55)
        elif w < .85:
            fit.hatch(F, (0, 0, 0), .9, .7, .42)
        else:
            fit.locker(F.sub((0, 0, 0), 90), (0, 0, 0), (.5, .9, 1.1))
        x -= 1.7 + rg.random() * 1.2


def bridge_us(S, x0, z1, mast_x):
    """The American destroyers' bridge: two decks of house, a round-fronted wheelhouse with an open platform round it, the
    director on a drum over it. `x0` is its fore end, `z1` the deck it stands on (the gun house's)."""
    m, y = S.m, S.y
    S.on(x0)
    # the captain's deck
    z2, p2 = fit.house(m, x0, x0 - 11.4, 3.25, z1, 2.35, r=1.3, steps=6)
    F2 = Frame(m, (0, 0, 0))
    for hand in (PORT, STBD):
        fit.dress(m, x0 - 1.5, x0 - 11.0, hand * 3.25, z1, 2.35, hand, 3 if hand > 0 else 8, doors=(.22, .78))
        fit.stairs(m, (x0 - 11.7, hand * 2.4, z1), (x0 - 9.6, hand * 3.75, z2), .6) if False else None
    for k in (-1, 0, 1):
        fit.scuttle(Frame(m, (x0, k * .95, z1), 0), (0, 0, 1.55), .16)
    # the navigating bridge: a platform all round the wheelhouse, its screen, and struts under the wings
    pl = [(x0 + 1.0, 1.7), (x0 + .55, 2.7), (x0 - .9, 3.5), (x0 - 2.0, 4.7), (x0 - 5.4, 4.7), (x0 - 6.4, 3.7), (x0 - 10.6, 3.7)]
    plan = pl + [(q[0], -q[1]) for q in reversed(pl)]
    m.prism(plan, z2 - .1, z2 + .03, "upper", top_paint="deck", bottom=True)
    zf = z2 + .03
    fit.bulwark(m, [Vector((*q, zf)) for q in [plan[6 - i] for i in range(7)] + [plan[13 - i] for i in range(7)]], 1.12, centre=(x0 - 5.0, 0, zf), ribs=1.0)
    fit.rail(m, [(x0 - 10.55, 3.65, zf), (x0 - 10.55, -3.65, zf)], 1.0, 1.4, 2)
    for hand in (PORT, STBD):
        for xx in (x0 - 2.3, x0 - 5.1):
            F2.bar((xx, hand * 3.2, z1 + .9), (xx, hand * 4.5, z2 - .1), .07, .1, "upper")
    # the wheelhouse
    w0, w1, wh = x0 - .55, x0 - 6.9, 2.45
    z3, p3 = fit.house(m, w0, w1, wh, zf, 2.3, r=1.75, steps=8, roof="roof", square=(False, False))
    fore = [q for q in fit._offset(p3, .0)]
    front = [q for q in fore if q[0] > w1 + 1.9]
    port = sorted([q for q in front if q[1] >= 0], key=lambda q: math.atan2(q[1], q[0] - (w0 - 3)))
    star = [(q[0], -q[1]) for q in reversed(port)]
    band = [(w1 + 2.2, -wh)] + star + port + [(w1 + 2.2, wh)]
    # (the front's flat run is one length: cut so that its panes are of a size)
    fit.windows(m, band, zf + 1.12, .72, .72, .1, .26, centre=(w0 - 3, 0))
    for hand in (PORT, STBD):
        fit.door(Frame(m, (w1 + 1.3, hand * wh, zf), 90 * hand), (0, 0, 0), .7, 1.62, .2, ajar=100 if hand > 0 else 0)
        fit.lamp(Frame(m, (x0 - 4.7, hand * 4.15, zf), 75 * hand), (0, 0, 0), .19, 1.35)
        fit.glasses(Frame(m, (x0 - 2.5, hand * 4.1, zf), 38 * hand), (0, 0, 0), 1.25)
        man(Frame(m, (x0 - 3.0, hand * 3.85, zf), 38 * hand), "look")
        man(Frame(m, (x0 - 5.3, hand * 3.95, zf), 70 * hand), "point")
        fit.compass(Frame(m, (x0 - 1.7, hand * 3.25, zf)), (0, 0, 0), 1.2)
        fit.flagbag(Frame(m, (x0 - 8.9, hand * 3.1, zf), 90 * hand), (0, 0, 0), 2.1, 2, 5 + hand)
        man(Frame(m, (x0 - 8.0, hand * 2.0, zf), 120 * hand), "haul")
        fit.lifebuoy(Frame(m, (x0 - 7.6, hand * 3.70, zf - .25), 90 * hand), (.03, 0, .75), .36)
        fit.searchlight(Frame(m, (w1 + .7, hand * 1.55, z3), 60 * hand), (0, 0, 0), .32, 8, .65)
        fit.ladder(Frame(m, (w1, hand * 1.1, zf), 180), (0, 0, 0), 2.3, .4)
        G = Frame(m, (x0 - 11.4, hand * 1.7, z1), 180)
        fit.ladder(G, (0, 0, 0), 2.35, .4)
    man(Frame(m, (x0 + .2, .9, zf), 0), "look", hat="cap")
    man(Frame(m, (x0 + .25, -.8, zf), 8), "ease", hat="cap")
    fit.compass(Frame(m, (x0 + .35, 0, zf)), (0, 0, 0), 1.2)
    rail(m, [(w1 + .15, -1.6, z3), (w1 + .15, 1.6, z3)], .95, 1.0, 2)
    for s in (-1, 1):
        fit.mushroom(Frame(m, (w0 - 1.2, s * 1.3, z3)), (0, 0, 0), .2, .42)
    # the director's drum
    dx = 21.6
    m.lathe((dx, 0, z3 - .05), Z, [(0, 1.55), (.1, 1.55), (.12, 1.32), (.95, 1.32), (1.0, 1.5), (1.06, 1.5)], "upper", 28)
    fit.ladder(Frame(m, (dx - 1.32, 0, z3), 180), (0, 0, 0), .95, .36)
    fit.director_us(y, "director.fore", dx, z3 + 1.0, k=.92)
    # her mast
    S.on(mast_x)
    head, ends = fit.mast(y, mast_x, z2, 15.5, lean=.055, legs=0, yards=((.50, .30), (.70, .20)), nest=None, r=.26)
    for hand in (PORT, STBD):                                        # its shrouds
        for dx_ in (-1.2, -2.4):
            S.wires([((mast_x - .55, hand * .1, z2 + 9.0), (mast_x + dx_, hand * 3.6, z2 + .1), 0)])
        fit.halyards(m, (x0 - 8.9, hand * 3.1, zf + 1.05), [e + Vector((-.05, -hand * .55 * i, 0)) for e in ends if e.y * hand > 0 and e.z < z2 + 9 for i in range(4)])
    c = Vector((mast_x - .62, 0, z2 + 12.2))
    Frame(m, c).slab(rr(1.1, -.35, -.45, .45, .15, 2), 0, .07, "upper", bottom=True)
    Frame(m, c + Vector((.7, 0, .07))).lathe((0, 0, 0), (0, 0, 1), [(0, .2), (.5, .16), (.52, .3), (.95, .3), (1.05, .1)], "upper", 12)
    fit.spin_radar(y, "radar.fore", head, "mattress", 2.7, 1.25)
    S.head = head
    return z2, z3


def destroyer_usa():
    """The American destroyer: a flush deck, five 5-inch guns in closed houses, two banks of five tubes, 40 mm twins and
    20 mm guns wherever there is a clear arc, and her sides navy blue to the level of her lowest deck, haze grey above."""
    guns = [(38.0, False), (30.0, True), (-23.5, True), (-32.5, True), (-44.0, False)]
    S = Ship("Destroyer_USA", "Destroyer, American layout (our own model)", "destroyer", "USA",
             dict(L=114.8, B=12.0, D=4.0, T=3.8, sheer=3.4, rake=5.0, counter=2.2, flare=.55, fine=1.6, full=.74), break_x=2.0, line=3.98, two_tone=True,
             colours={"hull": "3E4A5C", "upper": "7E878F", "deck": "3B4757", "roof": "4A5561", "door": "6C757D", "boat": "7E878F"})
    m, y, h = S.m, S.y, S.h
    Z0, half = y.deck(0.0), S.half
    order, letters = gun_letters(guns)

    # ---- the forward house (the second gun stands on it), the guns
    zb = y.deck(30.0) + 2.3
    S.on(30)
    base = y.deck(20.0) - .1
    pl = rr(33.4, 11.6, -3.55, 3.55, 1.6, 6)
    fit.house(m, 0, 0, 0, base, zb - base, plan=pl, on=S.D)
    for hand in (PORT, STBD):
        fit.dress(m, 31.0, 12.4, hand * 3.55, base + .12, zb - base - .1, hand, 1 if hand > 0 else 2, doors=(.12, .52, .86))
        rail(m, [(12.0, hand * 3.4, zb), (15.0, hand * 3.4, zb)], 1.0, 1.4, 3)
        rail(m, [(26.4, hand * 3.4, zb), (31.2, hand * 3.4, zb), (32.8, hand * 2.6, zb), (33.2, hand * 1.4, zb)], 1.0, 1.6, 3)
        fit.stairs(m, (13.9, hand * 4.2, S.D(13.9, 4.2)), (11.75, hand * 3.0, zb) if False else (16.2, hand * 4.2, zb), .6)
        Frame(m, (0, 0, 0)).slab([(16.1, hand * 3.5), (16.1, hand * 4.6), (17.4, hand * 4.6), (17.4, hand * 3.5)][::int(hand)], zb - .08, zb + .01, "upper", "deck", bottom=True)
        rail(m, [(16.2, hand * 4.55, zb), (17.3, hand * 4.55, zb), (17.3, hand * 3.6, zb)], 1.0, .9, 3)
        fit.raft(Frame(m, (24.0, hand * 3.62, base + 1.45), 0), (0, 0, 0), 2.3, 1.1, .14, tilt=-hand * 82, legs=False)
    mains = []
    for (gx, up), letter in zip(order, letters):
        mains.append(fit.house_538(y, f"turret.{letter}", gx, y.deck(gx), 2.3 if up else 0.0, 0.0 if gx > 0 else 180.0, hatch_open=letter in "BX"))
    # ---- the bridge
    z2, z3 = bridge_us(S, 26.3, zb, 15.9)
    y.fire_points.append((21.0, 0.0, zb))
    # ---- 40 mm twins abaft the bridge
    for hand in (PORT, STBD):
        S.on(13.2)
        x, yy, zt = 13.3, hand * 3.35, zb + .55
        m.lathe((x, yy, zb - .04), Z, [(0, 1.45), (.6, 1.45)], "upper", 24, (False, False))
        fit.tub(m, (x, yy, zt), 1.95, 1.1, 24, open_to=180 - hand * 20, gap=34, shelf=.5)
        fit.bofors(y, x, yy, zt + .03, hand * 58, 2, 24, ammo_ring=1.95)

    # ---- the funnels on their houses
    S.on(9.5)
    z = Z0 + 1.5
    fit.house(m, 12.6, 6.1, 2.35, Z0, 1.5, r=.7, on=S.D)
    fit.funnel(y, 9.5, z, 8.2, 4.6, 2.9, .05, .10, "US")
    y.fire_points.append((12.5, 0.0, Z0 + 1.3))
    S.on(-5.5)
    zf2 = Z0 + 2.3
    pl = rr(-2.1, -9.0, -2.9, 2.9, .8, 4)
    fit.house(m, 0, 0, 0, Z0, 2.3, plan=pl, on=S.D)
    fit.funnel(y, -5.5, zf2, 7.0, 4.3, 2.75, .05, .11, "US", platform=.42)
    y.fire_points.append((-2.5, 0.0, Z0 + 1.3))
    for hand in (PORT, STBD):
        S.on(-5.5)
        fit.dress(m, -2.8, -8.4, hand * 2.9, Z0 + .1, 2.2, hand, 11, doors=(.2,))
        x, yy = -5.6, hand * 4.0
        m.lathe((x, yy, Z0 - .05), Z, [(0, .75), (1.5, .75), (2.3, 1.7)], "upper", 24, (False, False))
        fit.tub(m, (x, yy, zf2 + .02), 1.9, 1.1, 24, open_to=-hand * 90, gap=36, shelf=.3)
        fit.bofors(y, x, yy, zf2 + .05, hand * 84, 2, 26, ammo_ring=1.9)
        S.on(9)
        fit.locker(Frame(m, (6.6, hand * 1.6, z)), (0, 0, 0), (.6, .9, .7))
        fit.dress(m, 11.9, 6.8, hand * 2.35, Z0 + .1, 1.4, hand, 5, doors=(), scuttles=False)
        # her boats
        fit.davits(S.F(8.6, hand * 4.55, None, 0 if hand > 0 else 180), (0, 0, 0), 7.6, 3.9, 1.05, 1.35)
        fit.boat(S.F(8.6, hand * 4.55, None, 0 if hand > 0 else 180), (0, 1.05, 1.35), 7.6, 2.1, .95, "whaler", cover=hand < 0)
    # a searchlight tower abaft the second funnel
    S.on(-8.6)
    F = Frame(m, (-8.3, 0, zf2))
    for sx in (-.5, .5):
        for sy in (-.55, .55):
            F.rod((sx * 1.3, sy * 1.5, -.03), (sx, sy, 3.4), .06, "upper", sides=7)
    for zz in (1.1, 2.3):
        F.bar((-.6, -.75, zz), (-.6, .75, zz), .05, .05, "upper")
        F.bar((.6, -.75, zz), (.6, .75, zz), .05, .05, "upper")
        for sy in (-1, 1):
            F.bar((-.62, sy * .72, zz - 1.0), (.58, sy * .62, zz), .04, .04, "upper")
    F.slab(rr(1.0, -1.0, -1.35, 1.35, .3, 3), 3.38, 3.46, "upper", "deck", bottom=True)
    q = [F.p((a, b, 3.46)) for a, b in rr(.95, -.95, -1.3, 1.3, .3, 1)]
    rail(m, q + [q[0]], .95, 1.0, 2)
    fit.searchlight(F.sub((0, -.55, 3.46), -80), (0, 0, 0), .46, 10, .6)
    man(F.sub((-.4, .65, 3.46), 40), "look")
    fit.ladder(F.sub((-.72, 0, 0), 180), (0, 0, 0), 3.4, .36)

    # ---- the tubes
    for i, tx in enumerate((2.0, -13.0)):
        fit.tube_bank(y, f"tubes.{i + 1}", tx, Z0 + .05, 5, 7.4, .29, .72, .95, "US")
    S.on(-17.6)
    # ---- the after house, its guns
    zh = Z0 + 2.3
    ph = rr(-19.5, -36.6, -3.0, 3.0, 1.0, 5)
    fit.house(m, 0, 0, 0, Z0, 2.3, plan=ph, on=S.D)
    for hand in (PORT, STBD):
        S.on(-28)
        fit.dress(m, -20.5, -36.0, hand * 3.0, Z0 + .1, 2.2, hand, 21 if hand > 0 else 34, doors=(.15, .5, .88))
        for a, b in ((-19.9, -25.7), (-30.3, -36.2)):
            rail(m, [(a, hand * 2.86, zh), (b, hand * 2.86, zh)], 1.0, 1.5, 3)
        x, yy = -28.0, hand * 4.05
        m.lathe((x, yy, Z0 - .05), Z, [(0, .8), (1.45, .8), (2.3, 1.75)], "upper", 24, (False, False))
        fit.tub(m, (x, yy, zh + .02), 1.9, 1.1, 24, open_to=-hand * 90, gap=36, shelf=.3)
        fit.bofors(y, x, yy, zh + .05, hand * 100, 2, 22, ammo_ring=1.9)
        fit.stairs(m, (-17.7, hand * 1.7, S.D(-17.7, 1.7)), (-19.6, hand * 1.7, zh), .6)
        # 20 mm guns on the main deck
        x, yy = -17.9, hand * 4.45
        S.on(x)
        zz = S.D(x, yy) + .3
        m.lathe((x, yy, zz - .45), Z, [(0, 1.15), (.46, 1.15)], "upper", 20, (False, False))
        fit.tub(m, (x, yy, zz), 1.3, 1.0, 20, open_to=180, gap=44)
        fit.oerlikon(y, x, yy, zz + .02, hand * 80, 28, 2, room=1.3)
    y.fire_points.append((-28.0, 0.0, zh))
    for x, yy in ((-20.7, .9), (-20.7, -.9), (-28.0, .0), (-29.2, 1.5), (-29.2, -1.5)):
        fit.mushroom(Frame(m, (x, yy, zh)), (0, 0, 0), .25, .6)
    fit.locker(Frame(m, (-27.0, 0, zh)), (0, 0, 0), (.6, 1.4, .8))

    # ---- her stern
    m.use("aft")
    for i, hand in enumerate((PORT, STBD)):
        yy = hand * min(1.5, S.edge(-54.5) * .45)
        F = S.F(-56.7, yy)
        fit.dc_rack(F, (0, 0, 0), 7, .235, .72)
        m.socket(f"depth.{i + 1}", (-57.0, yy, S.D(-56.7) + .5), (-1, 0, 0), "aft", "a depth charge rolls off the stern here")
        man(S.F(-53.6, yy + hand * .85, None, 160 * hand), "rail")
    for k, x in enumerate((-30.6, -34.8, -38.9)):
        for hand, side in HANDS:
            yy = hand * half * .72
            G = S.F(x, yy + hand * .1, None, 0 if hand > 0 else 180)
            fit.thrower(G, (0, 0, 0))
            fit.dc_stow(S.F(x + 1.6, hand * (S.edge(x) - 1.0), None), (0, 0, 0), 3)
            if k == 2:
                m.socket(f"depth.thrower.{side}", (x, yy + hand * .5, S.D(x, yy) + 1.0), (0, hand, .7), "aft", "a thrower lobs a depth charge out abeam")
            if k != 1:
                man(S.F(x - .95, yy, None, 50 * hand), "ease")
    for yy in (1.75, -1.75):
        fit.tub(m, (-50.6, yy, S.D(-50.6, yy)), 1.25, .95, 18, open_to=0, gap=50, floor=None)
        fit.oerlikon(y, -50.6, yy, S.D(-50.6, yy) - .01, 180 - math.copysign(28, yy), 26, 2, room=1.25)

    # ---- the waist and the forecastle
    for hand in (PORT, STBD):
        for x, seed in ((-10.5, 4), (-21.5, 9)):
            amidships_gear(S, x, x - 3.4, hand * (S.edge(x) - .9), seed + hand)
        fit.raft(S.F(-24.2, hand * 4.6), (0, 0, .12), 2.4, 1.15, .15, stack=2)
        fit.raft(S.F(17.6 - 3.5, hand * (S.edge(14) - .8), None), (0, 0, .12), 2.2, 1.0, .14, stack=2) if False else None
        fit.reel(S.F(34.6, hand * 2.6), (0, 0, 0), .42, .7)
        fit.mushroom(S.F(42.0, hand * 1.9), (0, 0, 0), .26, .7)
        man(S.F(-1.0 - 9.4, hand * 3.9, None, -100 * hand), "stand")
        man(S.F(24.5, hand * (S.edge(24.5) - .8), None, 90 * hand), "rail")
        man(S.F(19.2, hand * (S.edge(19.2) - 1.0), None, 170), "stand")
        fit.reel(S.F(-40.6, hand * 2.4), (0, 0, 0), .4, .7)
    S.ground_tackle(51.8, 46.8, 1.35, .62, 1.75, .25)
    fit.breakwater(m, h, 44.4, 2.9, .75, 1.6, S.D)
    fit.hatch(S.F(43.6 - 1.4, 0), (0, 0, 0), 1.1, .85, .42) if False else fit.hatch(S.F(49.4, 0), (0, 0, 0), .9, .8, .4)
    fit.hatch(S.F(-48.3, 0), (0, 0, 0), .9, .8, .42)
    for hand in (PORT, STBD):
        fit.paravane(S.F(35.6, hand * (S.edge(35.6) - 1.15)), (0, 0, 0), 2.6) if hand > 0 else fit.locker(S.F(35.6, -(S.edge(35.6) - 1.1)), (0, 0, 0), (1.4, .6, .8), lids=1)
    S.bitts((48.9, 24.8, -11.6 + 20, -21.0, -47.0), .72)
    S.deck_rails(-56.4, 55.4, gaps=((-57, -55.2),))
    S.scuttles(-41, 47, 1.15, 2.5)
    S.scuttles(26, 46, 3.2, 2.5, low=3.0)
    S.cable(-52, 51)
    S.prop_guards(-47.5)
    ens, jack = S.staffs()
    S.screws(2, 3, 1.55)
    top = S.head
    S.wires([(top - Z * .3, jack - Z * .1, 0), (top - Z * .4 + Y * .1, (-7.6, .4, zf2 + 7.6), .3), (top - Z * .4 - Y * .1, (-7.6, -.4, zf2 + 7.6), .3), ((-7.9, 0, zf2 + 7.2), ens + Z * 4.0, 1.0)])
    return S.done(1.5)


def platform(S, x, y, z, r, foot_z, high=1.05, open_to=None, gap=38, waist=.5, paint="upper"):
    """A gun's round platform on a waisted pillar, with its screen. Returns the height of its floor."""
    S.on(x)
    S.m.lathe((x, y, foot_z - .06), Z, [(0, r * waist * .95), ((z - foot_z) * .62, r * waist * .9), (z - foot_z + .04, r * .9)], paint, 24, (False, False))
    fit.tub(S.m, (x, y, z), r, high, 24, open_to=open_to, gap=gap, shelf=.28, paint=paint)
    return z + .03


def stern_charges(S, x_end, n, y_off=None, r=.235, guns=(), thrower_at=None, stow=3, men=True):
    """Two racks of depth charges over her stern, and throwers along her quarter; the sockets the battle drops them from."""
    m = S.m
    m.use("aft")
    for i, hand in enumerate((PORT, STBD)):
        yy = hand * (y_off or min(1.5, S.edge(x_end + 2.2) * .45))
        fit.dc_rack(S.F(x_end, yy), (0, 0, 0), n, r, .72)
        m.socket(f"depth.{i + 1}", (x_end - .3, yy, S.D(x_end) + .5), (-1, 0, 0), "aft", "a depth charge rolls off the stern here")
        if men:
            man(S.F(x_end + n * r * 2.05 + .1, yy + hand * .85, None, 160 * hand), "rail")
    for k, x in enumerate(guns):
        for hand, side in HANDS:
            yy = hand * S.half * .72
            fit.thrower(S.F(x, yy + hand * .1, None, 0 if hand > 0 else 180), (0, 0, 0))
            if stow:
                fit.dc_stow(S.F(x + 1.6, hand * (S.edge(x + 1.6) - 1.0)), (0, 0, 0), stow)
            if abs(x - thrower_at) < .01:
                m.socket(f"depth.thrower.{side}", (x, yy + hand * .5, S.D(x, yy) + 1.0), (0, hand, .7), S.y.half(x), "a thrower lobs a depth charge out abeam")
            if men and k % 2 == 0:
                man(S.F(x - .95, yy, None, 50 * hand), "ease")


def hung_boats(S, x, y, kinds=("whaler", "whaler"), long=7.2, high=3.8, out=1.05, lift=1.3, covers=(False, True)):
    """A boat at its davits on each side."""
    for hand, kind, cov in zip((PORT, STBD), kinds, covers):
        F = S.F(x, hand * y, None, 0 if hand > 0 else 180)
        fit.davits(F, (0, 0, 0), long, high, out, lift)
        # (both boats' bows look forward)
        G = F if hand > 0 else F.sub((0, out, lift), 180).sub((0, 0, 0))
        fit.boat(G, (0, out, lift) if hand > 0 else (0, 0, 0), long, 2.1 if kind == "whaler" else 2.3, .95, kind, cover=cov)


def light_tower(S, x, z, high, r=.46, two=False, base=1.35):
    """A searchlight's lattice tower with its platform and a man on it."""
    m = S.m
    S.on(x)
    F = Frame(m, (x, 0, z))
    for sx in (-.5, .5):
        for sy in (-.55, .55):
            F.rod((sx * 1.3, sy * base, -.05), (sx, sy, high), .06, "upper", sides=7)
    n = max(1, int(high / 1.2))
    for i in range(1, n + 1):
        zz = high * i / (n + .4)
        k = lerp(base, 1, i / (n + .4)) * .55
        for a, b in (((-.58, -k), (-.58, k)), ((.58, -k), (.58, k)), ((-.58, -k), (.58, -k)), ((-.58, k), (.58, k))):
            F.bar((*a, zz), (*b, zz), .05, .05, "upper")
        for sy in (-1, 1):
            F.bar((-.6, sy * (k + .04), zz - high / (n + .4)), (.58, sy * k, zz), .04, .04, "upper")
    F.slab(rr(1.0, -1.0, -1.25, 1.25, .3, 3), high - .02, high + .06, "upper", "deck", bottom=True)
    q = [F.p((a, b, high + .06)) for a, b in rr(.95, -.95, -1.2, 1.2, .3, 1)]
    rail(m, q + [q[0]], .95, 1.0, 2)
    fit.searchlight(F.sub((0, -.45 if not two else -.6, high + .06), -80), (0, 0, 0), r, 10, .6)
    if two:
        fit.searchlight(F.sub((0, .6, high + .06), 80), (0, 0, 0), r, 10, .6)
    else:
        man(F.sub((-.4, .7, high + .06), 40), "look")
    fit.ladder(F.sub((-.7, 0, 0), 180), (0, 0, 0), high, .36)


def bridge_jp_dd(S, x0, z0, dir_x, mast_x):
    """The Japanese destroyers' bridge: a tower with a round front, three decks high, the compass bridge glazed all round
    under a canvas-topped rim, the director and its rangefinder on the roof."""
    m, y = S.m, S.y
    S.on(x0)
    F0 = Frame(m, (0, 0, 0))
    z1, _ = fit.house(m, x0 + .3, x0 - 10.0, 3.15, z0, 2.2, r=1.6, steps=6, on=S.D)
    z2, _ = fit.house(m, x0 - .3, x0 - 7.8, 2.55, z1, 2.15, r=2.2, steps=8)
    for hand in (PORT, STBD):
        fit.dress(m, x0 - 1.6, x0 - 9.6, hand * 3.15, z0 + .05, 2.2, hand, 6 if hand > 0 else 13, doors=(.2, .7))
        fit.dress(m, x0 - 2.6, x0 - 7.0, hand * 2.55, z1, 2.15, hand, 9, doors=(.25,), things=False)
        rail(m, [(x0 - 9.8, hand * 3.0, z1), (x0 - 1.2, hand * 3.0, z1), (x0 - .1, hand * 2.1, z1)], 1.0, 1.4, 3)
        fit.ladder(Frame(m, (x0 - 10.0, hand * 1.5, z0), 180), (0, 0, -.1), 2.3, .4)
        fit.ladder(Frame(m, (x0 - 7.8, hand * 1.2, z1), 180), (0, 0, 0), 2.1, .4)
        fit.raft(Frame(m, (x0 - 4.6, hand * 2.62, z1 + 1.1)), (0, 0, 0), 2.0, 1.0, .13, tilt=-hand * 84, legs=False)
    # the compass bridge
    pl = rr(x0 + .1, x0 - 6.6, -2.75, 2.75, 2.35, 9)
    m.prism(fit._offset(pl, .0), z2 - .02, z2 + .12, "upper", bottom=True, smooth=True)
    z3, p3 = fit.house(m, 0, 0, 0, z2 + .1, 2.1, plan=pl, foot=False, roof="canvas")
    front = sorted([q for q in p3 if q[0] > x0 - 5.2], key=lambda q: math.atan2(q[1], q[0] - (x0 - 3.2)))
    fit.windows(m, [(x0 - 5.6, -2.75)] + front + [(x0 - 5.6, 2.75)], z2 + 1.12, .74, .62, .09, .2, centre=(x0 - 3.2, 0))
    for hand in (PORT, STBD):                                      # small wings with the big glasses, a lamp and a man each
        fit.wing(m, x0 - 4.2, x0 - 7.6, 2.3, 4.25, z2 + .1, hand, z_foot=z1 + .8)
        fit.glasses(Frame(m, (x0 - 5.1, hand * 3.65, z2 + .1), 55 * hand), (0, 0, 0), 1.25, 1.4)
        man(Frame(m, (x0 - 5.7, hand * 3.45, z2 + .1), 55 * hand), "look")
        fit.lamp(Frame(m, (x0 - 6.9, hand * 3.75, z2 + .1), 90 * hand), (0, 0, 0), .17, 1.35)
        man(Frame(m, (x0 - 7.1, hand * 3.0, z2 + .1), 80 * hand), "point")
        fit.flagbag(Frame(m, (x0 - 8.9, hand * 2.4, z1), 90 * hand), (0, 0, 0), 1.7, 2, 3 + hand)
    # the bridge's after end, open: signalmen
    F0.slab([(x0 - 6.5, 2.4), (x0 - 8.0, 2.4), (x0 - 8.0, -2.4), (x0 - 6.5, -2.4)], z2, z2 + .1, "upper", "deck", bottom=True)
    rail(m, [(x0 - 7.95, 2.3, z2 + .1), (x0 - 7.95, -2.3, z2 + .1)], 1.0, 1.2, 3)
    man(Frame(m, (x0 - 7.3, .3, z2 + .1), 170), "ease")
    # the roof: a splinter-matted rim, the rangefinder before, the director abaft
    zr = z3 + .02
    rim = fit._offset(p3, -.22)
    F0.pipe([Vector((*q, zr + .14)) for q in rim], .16, "canvas", 6, closed=True)
    m.lathe((dir_x, 0, zr - .04), Z, [(0, 1.15), (.5, 1.1), (.55, 1.0)], "upper", 24, (False, True))
    fit.director(y, "director.fore", dir_x, zr + .5, 1.75, style="box", r=1.05, high=1.35)
    S.on(x0)
    G = Frame(m, (x0 - 1.7, 0, zr))
    G.lathe((0, 0, -.03), (0, 0, 1), [(0, .55), (.45, .5), (.5, .72), (1.15, .7), (1.3, .5)], "upper", 18)
    G.box((.62, 0, .85), (.12, .55, .22), "glass")
    man(Frame(m, (x0 - 1.0, 1.45, zr), 20), "look")
    man(Frame(m, (x0 - 1.0, -1.45, zr), -20), "look")
    # the tripod mast
    S.on(mast_x)
    zf = z1 if mast_x > x0 - 9.8 else S.D(mast_x)
    head, ends = fit.mast(y, mast_x, zf, 24.6 - zf, lean=.07, legs=2.4, spread=1.7, yards=((.56, .26), (.74, .17)), r=.22, nest=None)
    for hand in (PORT, STBD):
        fit.halyards(m, (x0 - 8.9, hand * 2.4, z1 + 1.05), [e + Vector((-.05, -hand * .6 * i, 0)) for e in ends if e.y * hand > 0 and e.z < zf + 11 for i in range(4)])
    c = Vector((mast_x - .75, 0, zf + (24.6 - zf) * .47))              # the horn aerial's platform half way up
    G = Frame(m, c)
    G.slab(rr(1.5, -.3, -.8, .8, .2, 2), 0, .07, "upper", "deck", bottom=True)
    rail(m, [G.p((1.45, -.75, .07)), G.p((1.45, .75, .07)), G.p((.2, .75, .07))], .8, .8, 2)
    G.lathe((.75, 0, .05), (0, 0, 1), [(0, .3), (1.0, .28), (1.05, .4), (1.2, .4)], "upper", 12)
    for zz in (.35, .8):
        G.lathe((.95, 0, zz), (1, 0, .0), [(0, .08), (.25, .1), (.75, .24), (.76, .2), (.4, .08)], "upper", 12, (False, False))
    fit.spin_radar(y, "radar.fore", head, "mattress", 2.1, 1.15)
    S.head = head
    return z1, z2, z3


def destroyer_jap():
    """The Japanese destroyer: a high forecastle stepped down to a long low waist, three houses of two guns, two raked
    funnels, tubes in shields with their reloads beside them, brown linoleum decks, a flat grey ship."""
    S = Ship("Destroyer_JAP", "Destroyer, Japanese layout (our own model)", "destroyer", "JAP",
             dict(L=118.5, B=10.8, D=3.3, T=3.7, step_at=19.0, step=2.3, sheer=2.4, sheer_aft=.3, rake=7.0, counter=2.4, flare=.7, fine=1.6, full=.72, rows=(1.4, 2.0, 2.6), upper=4),
             break_x=1.0, colours={"deck": "53585B", "roof": "4C5255", "door": "4E5458", "boat": "7C8285", "bag": "A8A290", "lino": "5F4437", "canvas": "A19A82"},
             deck=lambda q, n: "lino" if q.x < 34.0 else "deck")
    m, y = S.m, S.y
    Z0 = y.deck(0.0)
    fit.house_jp5(y, "turret.A", 40.0, y.deck(40.0), 0.0, 0.0)
    # ---- the bridge, a twin 25 mm before it
    z1, z2, z3 = bridge_jp_dd(S, 30.4, y.deck(26.0), 26.6, 21.7)
    y.fire_points.append((27.0, 0.0, z1))
    zt = platform(S, 32.9, 0, y.deck(32.9) + 1.5, 1.45, S.D(32.9), open_to=180, waist=.6)
    fit.type96(y, 32.9, 0, zt, 0, 2, 20, room=1.45)
    # ---- the waist under the forecastle's break: a bulkhead with doors, ladders down
    S.on(18.9)
    B = Frame(m, (18.94, 0, Z0), 180)
    for yy in (-2.6, 2.6):
        fit.door(B, (0, yy, 0), .68, 1.6, .2, ajar=100 if yy > 0 else 0)
        fit.stairs(m, (16.3, yy * 1.5, S.D(16.3, yy * 1.5)), (18.95, yy * 1.5, y.deck(19.3) + .02), .55)
    for yy in (-.9, .9):
        fit.scuttle(B, (0, yy, 1.5), .16, 10)
    rail(m, [(19.15, 3.3, S.D(19.2, 3.3)), (19.15, -3.3, S.D(19.2, 3.3))], 1.0, 1.4, 3)
    # ---- funnels
    S.on(10)
    fit.house(m, 14.2, 6.0, 2.3, Z0, 1.35, r=.7, on=S.D)
    fit.funnel(y, 10.0, Z0 + 1.35, 7.6, 5.4, 2.9, .24, .11, "JP")
    y.fire_points.append((13.0, 0.0, Z0 + 1.3))
    S.on(-8)
    fit.house(m, -4.2, -11.2, 2.15, Z0, 1.35, r=.7, on=S.D)
    fit.funnel(y, -8.0, Z0 + 1.35, 6.9, 4.3, 2.6, .24, .12, "JP", platform=.46)
    y.fire_points.append((-5.0, 0.0, Z0 + 1.3))
    for hand in (PORT, STBD):
        S.on(10)
        fit.dress(m, 13.4, 6.8, hand * 2.3, Z0 + .1, 1.3, hand, 17, doors=(), scuttles=False)
        S.on(-8)
        fit.dress(m, -4.9, -10.5, hand * 2.15, Z0 + .1, 1.3, hand, 27, doors=(), scuttles=False)
    hung_boats(S, 12.6, 3.85, ("motor", "whaler"), 7.4)
    # ---- tubes, and the lockers of their reloads
    for i, tx in enumerate((1.0, -19.0)):
        fit.tube_bank(y, f"tubes.{i + 1}", tx, Z0 + .05, 4, 7.4, .32, .72, .95, "JP")
    for hand in (PORT, STBD):
        for x0, x1, yy in ((-4.9, -13.2, 3.55), (-24.0, -32.0, 3.75)):
            S.on(x0)
            F = Frame(m, (0, 0, 0))
            z = S.D((x0 + x1) / 2, yy)
            F.slab(rr(x0, x1, hand * yy - .68, hand * yy + .68, .2, 2), z + .22, z + 1.35, "upper", "roof", bevel=.14, bottom=True)
            for k in range(6):
                xx = lerp(x0 - .5, x1 + .5, k / 5)
                F.box((xx, hand * yy, z + .1), (.18, 1.2, .3), "upper")
                F.bar((xx, hand * yy - .7, z + .3), (xx, hand * yy - .7, z + 1.25), .08, .05, "upper", up=(0, 1, 0))
                F.bar((xx, hand * yy + .7, z + .3), (xx, hand * yy + .7, z + 1.25), .08, .05, "upper", up=(0, 1, 0))
            for k in (.2, .8):
                fit.hatch_plate(F, (lerp(x0, x1, k), hand * yy, z + 1.36), 1.1, .7)
    # ---- the 25 mm platform abaft the second funnel, the searchlight over it
    S.on(-13.2)
    zp = Z0 + 2.35
    m.prism(rr(-11.7, -14.9, -3.9, 3.9, 1.2, 5), zp - .12, zp, "upper", top_paint="deck", bottom=True, smooth=True)
    fit.house(m, -11.9, -14.4, 1.5, Z0, 2.3, r=.5, lip=0, on=S.D)
    for hand in (PORT, STBD):
        F = Frame(m, (0, 0, 0))
        for xx in (-12.3, -14.3):
            F.rod((xx, hand * 3.3, S.D(xx, 3.3) - .05), (xx, hand * 3.3, zp - .1), .07, "upper", sides=8)
        fit.tub(m, (-13.3, hand * 2.55, zp), 1.45, 1.0, 22, open_to=-hand * 90, gap=60, floor=None)
        fit.type96(y, -13.3, hand * 2.55, zp + .01, hand * 82, 3, 26, room=1.45)
        fit.ladder(Frame(m, (-14.9, hand * 1.2, S.D(-14.9)), 180), (0, 0, 0), zp - Z0, .38)
    light_tower(S, -12.7, zp, 2.7, .5)
    # ---- the after house: the second mounting on it, a small conning place and the mainmast before that
    zh = Z0 + 2.3
    fit.house(m, 0, 0, 0, Z0, y.deck(-36.0) + 2.3 - Z0, plan=rr(-24.6, -41.0, -2.75, 2.75, 1.1, 5), on=S.D)
    zh = y.deck(-36.0) + 2.3
    fit.house_jp5(y, "turret.X", -36.0, y.deck(-36.0), 2.3, 180.0)
    fit.house_jp5(y, "turret.Y", -46.0, y.deck(-46.0), 0.0, 180.0)
    S.on(-27)
    zc, _ = fit.house(m, -25.6, -28.8, 1.45, zh, 1.9, r=.6, steps=5)
    fit.windows(m, [(-28.8, .9), (-28.8, -.9)], zh + 1.0, .5, .6, .1, .15, centre=(-27, 0))
    for hand in (PORT, STBD):
        fit.dress(m, -25.6, -40.4, hand * 2.75, Z0 + .1, 2.2, hand, 40 + hand, doors=(.12, .62, .93))
        rail(m, [(-25.0, hand * 2.6, zh), (-32.4, hand * 2.6, zh)], 1.0, 1.5, 3)
        fit.stairs(m, (-22.6, hand * 2.16, S.D(-22.6, 2.16)), (-24.7, hand * 2.16, zh), .52)
        fit.type96(y, -30.6, hand * 1.55, zh, hand * 115, 2, 24)
        fit.door(Frame(m, (-27.4, hand * 1.45, zh), 90 * hand), (0, 0, 0), .6, 1.5, .18)
    man(Frame(m, (-26.4, .6, zc), 160), "look")
    fit.compass(Frame(m, (-26.3, -.4, zc)), (0, 0, 0))
    rail(m, [(-28.7, -1.3, zc), (-25.8, -1.3, zc), (-25.8, 1.3, zc), (-28.7, 1.3, zc), (-28.7, -1.3, zc)], .9, 1.2, 2)
    main, _ = fit.mast(y, -24.95, zh, 13.0, lean=.05, legs=-1.3, spread=1.3, yards=((.72, .2),), r=.17, gaff=(.5, 2.4))
    y.fire_points.append((-35.5, 0.0, zh))
    # ---- charges, and what lies about her decks
    stern_charges(S, -57.9, 6, 1.15, guns=(-42.4,), thrower_at=-42.4)
    for hand in (PORT, STBD):
        amidships_gear(S, 17.0, 14.8, hand * 3.3, 3 + hand)
        amidships_gear(S, -33.4, -40.0, hand * (S.edge(-36) - .85), 12 + hand)
        fit.reel(S.F(35.6, hand * 2.4), (0, 0, 0), .4, .7)
        fit.reel(S.F(-51.0, hand * 2.1), (0, 0, 0), .38, .6)
        fit.mushroom(S.F(45.4, hand * 1.5), (0, 0, 0), .26, .7)
        fit.mushroom(S.F(36.8, hand * 1.3), (0, 0, 0), .28, .8)
        man(S.F(5.0, hand * 3.6, None, -120 * hand), "stand")
        man(S.F(24.0, hand * (S.edge(24) - .55), None, 90 * hand), "rail")
        man(S.F(-22.9, hand * 3.4, None, 150 * hand), "point")
        man(S.F(-41.9, hand * 1.6, None, 60 * hand), "haul")
        yy = hand * (S.edge(21.6) - 1.05)
        fit.type96(y, 21.6, yy, S.D(21.6, yy), hand * 70, 1, 30)
    fit.hatch(S.F(49.6, 0), (0, 0, 0), .9, .8, .4)
    fit.hatch(S.F(-52.0, 0), (0, 0, 0), .9, .8, .42)
    S.ground_tackle(53.0, 47.6, 1.3, .62, 1.9, .25)
    fit.breakwater(m, S.h, 45.2, 3.0, .8, 1.9, S.D)
    S.bitts((50.3, 31.6, 17.4, -15.4, -50.0), .7)
    S.deck_rails(19.4, 57.2)
    S.deck_rails(-57.5, 18.6, gaps=((-58.4, -56.2),))
    S.scuttles(20.5, 46, 1.15, 2.2)
    S.scuttles(23, 46, 3.4, 2.2, low=2.6)
    S.scuttles(-50, 17.5, 1.05, 2.6, low=1.4, skip=((-24, 14),))
    S.cable(-54, 18.6, .45)
    S.prop_guards(-49.5)
    ens, jack = S.staffs()
    S.screws(2, 3, 1.55)
    top = S.head
    S.wires([(top - Z * .3, jack - Z * .1, 0), (top - Z * .5 + Y * .1, main - Z * .2 + Y * .3, .6), (top - Z * .5 - Y * .1, main - Z * .2 - Y * .3, .6), (main - Z * .2, ens + Z * 4.0, .8)])
    return S.done(1.1)


def forecastle_break(S, x, ys=(-2.6, 2.6), run=2.5, rail_y=None):
    """The bulkhead where a raised forecastle ends: doors in it, ladders down to the waist, a rail along its edge."""
    m = S.m
    S.on(x - .1)
    z = S.D(x - .3)
    B = Frame(m, (x - .06, 0, S.h.deck_z(x - .3)), 180)
    for i, yy in enumerate(ys):
        fit.door(B, (0, yy, .1), .68, 1.6, .2, ajar=100 if i else 0)
        o = yy + math.copysign(1.35, yy)
        fit.stairs(m, (x - run, o, S.D(x - run, o)), (x - .05, o, S.h.deck_z(x + .3) + .06), .55)
    for yy in (-.9, .9):
        fit.scuttle(B, (0, yy, 1.55), .16, 10)
    fit.hose(B, (0, 0, 1.0))
    e = rail_y or S.edge(x + .2) - .3
    lim = abs(ys[-1]) + .95
    rail(m, [(x + .15, lim, S.D(x + .3, lim)), (x + .15, -lim, S.D(x + .3, lim))], 1.0, 1.4, 3)
    del z, e


def funnel_house(S, fx, x0, x1, half, high, seed=0):
    """The low casing a destroyer's funnel stands on."""
    S.on(fx)
    Z0 = S.y.deck(0.0)
    fit.house(S.m, x0, x1, half, Z0, high, r=.7, on=S.D)
    for hand in (PORT, STBD):
        fit.dress(S.m, x0 - .7, x1 + .7, hand * half, Z0 + .1, high - .05, hand, seed, doors=(), scuttles=False)
    return Z0 + high


def side_gun(S, x, y, z, r, make, face=90.0):
    """A gun on a waisted pillar at her side: `make(x, y, z, bearing)` puts the mounting in the tub."""
    for hand in (PORT, STBD):
        zt = platform(S, x, hand * y, z, r, S.D(x, y), open_to=-hand * 90, gap=38)
        make(x, hand * y, zt, hand * face)


def after_house(S, x0, x1, half, roof, seed=0, doors=(.12, .5, .9), rails_=(), stairs_x=None, r=1.0):
    m = S.m
    Z0 = S.y.deck(0.0)
    S.on(x0)
    zh, plan = fit.house(m, 0, 0, 0, Z0, roof - Z0, plan=rr(x0, x1, -half, half, r, 5), on=S.D)
    for hand in (PORT, STBD):
        fit.dress(m, x0 - r, x1 + r * .6, hand * half, Z0 + .1, roof - Z0 - .1, hand, seed + hand, doors=doors)
        for a, b in rails_:
            rail(m, [(a, hand * (half - .14), zh), (b, hand * (half - .14), zh)], 1.0, 1.5, 3)
        if stairs_x is not None:
            fit.stairs(m, (stairs_x, hand * half * .55, S.D(stairs_x, half * .55)), (x0 - .1, hand * half * .55, zh), .55)
    return zh


def deck_litter(S, runs, inset=.9, seed=0):
    for k, (x0, x1) in enumerate(runs):
        for hand in (PORT, STBD):
            amidships_gear(S, x0, x1, hand * (S.edge((x0 + x1) / 2) - inset), seed + 7 * k + hand)


def hands_on_deck(S, spots):
    """Men about her decks: (x, share of her half breadth, turn, pose), one on each side."""
    for x, k, yaw, pose in spots:
        for hand in (PORT, STBD):
            y = hand * S.edge(x) * k
            man(S.F(x, y, None, yaw * hand), pose)


def forecastle(S, hawse, cap, bw, k=.62, spread=1.3, drop=1.8, hatch_x=None, bitts_=(), bw_half=2.9):
    S.ground_tackle(hawse, cap, spread, k, drop, .25)
    fit.breakwater(S.m, S.h, bw, bw_half, .8, 1.8, S.D)
    if hatch_x:
        fit.hatch(S.F(hatch_x, 0), (0, 0, 0), .9, .8, .4)
    S.bitts(bitts_, .7)


# ---- Britain's, and the plain destroyer ---------------------------------------------------------------------------------
def bridge_uk_dd(S, x0, zb, dir_x, mast_x, mast_top):
    """The British destroyers' bridge: a wheelhouse with its few windows, over it the open compass platform behind a
    wedge-fronted screen of glass, gun wings at the wheelhouse's foot, the director and the rangefinder abaft, a tripod."""
    m, y = S.m, S.y
    S.on(x0)
    F0 = Frame(m, (0, 0, 0))
    wed = [(x0 + .3, 1.3), (x0 - .7, 2.75), (x0 - 7.2, 2.75)]
    plan = wed + [(q[0], -q[1]) for q in reversed(wed)]
    z2, _ = fit.house(m, 0, 0, 0, zb, 2.3, plan=plan)
    fit.windows(m, [(x0 - 2.8, -2.75), (x0 - .7, -2.75), (x0 + .3, -1.3), (x0 + .3, 1.3), (x0 - .7, 2.75), (x0 - 2.8, 2.75)], zb + 1.22, .56, .62, .16, .14, centre=(x0 - 3, 0))
    for hand in (PORT, STBD):
        fit.dress(m, x0 - 3.2, x0 - 7.0, hand * 2.75, zb, 2.3, hand, 4 + hand, doors=(.3,), scuttles=False)
        fit.stairs(m, (x0 - 9.9, hand * 1.8, zb), (x0 - 7.3, hand * 1.8, z2), .55)
        # the gun wings
        fit.wing(m, x0 - 1.6, x0 - 5.6, 2.8, 5.0, zb + .02, hand, z_foot=zb - 1.8, screen=1.0)
        fit.oerlikon(y, x0 - 3.6, hand * 3.95, zb + .02, hand * 48, 24, 1)
        fit.raft(Frame(m, (x0 - 5.7 - 1.0, hand * 2.82, zb + 1.15)), (0, 0, 0), 1.9, 1.0, .13, tilt=-hand * 84, legs=False)
    # the compass platform
    F0.slab([(q[0] + (.35 if q[0] > x0 - 5 else 0), q[1] * 1.10) for q in plan], z2 - .02, z2 + .1, "upper", "deck", bottom=True)
    zf = z2 + .1
    scr = [Vector((x0 - 6.9, -2.95, zf)), Vector((x0 - .5, -2.95, zf)), Vector((x0 + .6, -1.42, zf)), Vector((x0 + .6, 1.42, zf)), Vector((x0 - .5, 2.95, zf)), Vector((x0 - 6.9, 2.95, zf))]
    fit.bulwark(m, scr, 1.15, centre=(x0 - 3.4, 0, zf), ribs=1.2)
    for a, b in zip(scr[1:4], scr[2:5]):                        # the glass over it
        t = (b - a).normalized()
        n = max(1, int((b - a).length / .75))
        for k in range(n):
            p, q = a.lerp(b, (k + .06) / n) + Z * 1.2, a.lerp(b, (k + .94) / n) + Z * 1.2
            o = Vector((.05, 0, .34))
            m.add([p, q, q + o, p + o], [(0, 1, 2, 3)], "glass", False, lambda _, w=Vector((t.y, -t.x, 0)): w if w.x > 0 else -w)
            m.add([v - X * .02 for v in (p, q, q + o, p + o)], [(0, 1, 2, 3)], "glass", False, lambda _: -X)
        F0.bar(a + Z * 1.57 + X * .05, b + Z * 1.57 + X * .05, .05, .05, "upper")
    fit.compass(Frame(m, (x0 - 1.2, 0, zf)), (0, 0, 0), 1.25)
    F0.box((x0 - .1, 1.0, zf + .55), (.5, .9, 1.1), "upper", top=(.7, 1))
    F0.box((x0 - .1, -1.0, zf + .55), (.5, .9, 1.1), "upper", top=(.7, 1))
    man(Frame(m, (x0 - 1.8, .1, zf), 0), "ease", hat="cap")
    man(Frame(m, (x0 - .9, 1.9, zf), 12), "look", hat="cap")
    man(Frame(m, (x0 - 1.1, -1.8, zf), -30), "point", hat="cap")
    for hand in (PORT, STBD):
        fit.glasses(Frame(m, (x0 - 3.0, hand * 2.35, zf), 60 * hand), (0, 0, 0), 1.2)
        man(Frame(m, (x0 - 3.6, hand * 2.2, zf), 62 * hand), "look")
        fit.lamp(Frame(m, (x0 - 5.6, hand * 2.45, zf), 90 * hand), (0, 0, 0), .17, 1.3)
        man(Frame(m, (x0 - 5.9, hand * 1.9, zf), 85 * hand), "point")
    # the director
    m.lathe((dir_x, 0, zf - .04), Z, [(0, 1.15), (1.0, 1.05), (1.05, 1.2), (1.12, 1.2)], "upper", 24)
    fit.director(y, "director.fore", dir_x, zf + 1.05, 1.9, style="box", r=1.05, high=1.35)
    # the tripod mast
    S.on(mast_x)
    head, ends = fit.mast(y, mast_x, zb, mast_top - zb, lean=.03, legs=2.3, spread=1.9, yards=((.6, .28), (.78, .17)), r=.21, nest=.47)
    for hand in (PORT, STBD):
        fit.flagbag(Frame(m, (mast_x + 1.0, hand * 2.6, zb), 90 * hand), (0, 0, 0), 1.7, 2, 11 + hand)
        fit.halyards(m, (mast_x + 1.0, hand * 2.6, zb + 1.05), [e + Vector((-.05, -hand * .6 * i, 0)) for e in ends if e.y * hand > 0 and e.z < zb + (mast_top - zb) * .7 for i in range(4)])
        man(Frame(m, (mast_x + 1.6, hand * 1.7, zb), 100 * hand), "haul")
    fit.spin_radar(y, "radar.fore", head, "mattress", 1.9, .95)
    S.head = head
    return z2


def destroyer_uk(plain=False):
    """The British fleet destroyer: a raised forecastle, four guns in open-backed shields with their crews about them, an
    open bridge, two funnels, two banks of four tubes abaft them, a pom-pom between the funnels."""
    col = {"hull": "65717B", "upper": "8C969B", "deck": "4F555A", "roof": "6C757A", "door": "767F84", "boat": "8C969B"}
    if plain:
        col = {"boat": "8E979C"}
    S = Ship("Destroyer" if plain else "Destroyer_UK", "Destroyer (our own model)" if plain else "Destroyer, British layout (our own model)", "destroyer", "PLAIN" if plain else "UK",
             dict(L=114.0, B=11.0, D=3.4, T=3.5, step_at=14.0, step=2.3, sheer=1.4, rake=4.5, counter=2.2, flare=.5, fine=1.6, full=.72, rows=(1.4, 2.0, 2.65), upper=4), break_x=1.0, colours=col)
    m, y = S.m, S.y
    Z0 = y.deck(0.0)
    zb = y.deck(31.5) + 2.3
    S.on(31)
    fit.house(m, 0, 0, 0, y.deck(20.0) - .1, zb - y.deck(20.0) + .1, plan=rr(34.6, 15.4, -3.2, 3.2, 1.5, 6), on=S.D)
    for hand in (PORT, STBD):
        fit.dress(m, 32.6, 16.4, hand * 3.2, y.deck(24) + .05, 2.2, hand, 3 + hand, doors=(.1, .42, .74))
        rail(m, [(20.8, hand * 3.05, zb), (15.7, hand * 3.05, zb)], 1.0, 1.4, 3)
        rail(m, [(28.2, hand * 3.05, zb), (33.2, hand * 3.05, zb), (34.3, hand * 1.9, zb)], 1.0, 1.4, 3)
        fit.stairs(m, (18.1, hand * 3.95, S.D(18.1, 3.95)), (20.9 - .6, hand * 3.95, zb), .55)
        Frame(m, (0, 0, 0)).slab([(20.2, hand * 3.1), (20.2, hand * 4.3), (21.4, hand * 4.3), (21.4, hand * 3.1)][::int(hand)], zb - .08, zb + .01, "upper", "deck", bottom=True)
    fit.shield_gun(y, "turret.A", 39.0, y.deck(39.0), 0.0, 0.0, .12, 5.2, S=3.0, crew=6)
    fit.shield_gun(y, "turret.B", 31.5, y.deck(31.5), 2.3, 0.0, .12, 5.2, S=3.0, crew=6)
    S.on(39)
    m.lathe((39.0, 0, y.deck(39.0) - .05), Z, [(0, 1.32), (.3, 1.32)], "upper", 28)
    bridge_uk_dd(S, 26.6, zb, 20.6, 16.6, 25.0)
    y.fire_points.append((22.5, 0.0, zb))
    forecastle_break(S, 14.0)
    # ---- funnels, the pom-pom between them
    z = funnel_house(S, 7.0, 10.6, 3.4, 2.3, 1.3, 5)
    fit.funnel(y, 7.0, z, 7.8, 4.7, 3.0, .08, .10, "UK")
    y.fire_points.append((10.0, 0.0, Z0 + 1.3))
    z = funnel_house(S, -5.0, -1.8, -8.2, 2.2, 1.3, 8)
    fit.funnel(y, -5.0, z, 7.2, 4.1, 2.8, .08, .11, "UK", platform=.44)
    y.fire_points.append((-2.0, 0.0, Z0 + 1.3))
    S.on(1.1)
    zp = Z0 + 2.5
    m.prism(rr(3.2, -1.3, -3.0, 3.0, 1.4, 6), zp - .12, zp, "upper", top_paint="deck", bottom=True, smooth=True)
    fit.house(m, 2.4, -.6, 1.4, Z0, 2.42, r=.5, lip=0, on=S.D)
    F = Frame(m, (0, 0, 0))
    for hand in (PORT, STBD):
        for xx in (2.4, -.6):
            F.rod((xx, hand * 2.5, S.D(xx, 2.5) - .05), (xx, hand * 2.5, zp - .1), .07, "upper", sides=8)
        fit.ladder(Frame(m, (-.6, hand * .8, S.D(-.6)), 180), (0, 0, 0), zp - Z0, .38)
    fit.tub(m, (1.0, 0, zp), 2.05, 1.0, 24, open_to=180, gap=40, floor=None)
    fit.flak(y, 1.0, 0, zp + .01, 90, 4, 1.55, .045, .34, 0, 1.35, 22, 5, rows=2, base=.95, room=2.05)
    hung_boats(S, 9.0, 4.05, ("motor", "whaler"), 7.4)
    hung_boats(S, -5.4, 4.15, ("whaler", "whaler"), 6.6, covers=(True, False))
    # ---- tubes, the searchlight and the 20 mm guns between them
    for i, tx in enumerate((-15.0, -25.5)):
        fit.tube_bank(y, f"tubes.{i + 1}", tx, Z0 + .05, 4, 7.4, .30, .72, .95, "UK")
    S.on(-20.3)
    zq, _ = fit.house(m, -19.4, -21.1, 1.5, Z0, 2.0, r=.4, on=S.D)
    light_tower(S, -20.2, zq, 2.0, .46)
    side_gun(S, -20.3, 3.75, Z0 + 1.7, 1.3, lambda x, yy, zz, b: fit.oerlikon(y, x, yy, zz, b, 26, 2, room=1.3))
    # ---- the after house
    zh = after_house(S, -29.9, -40.2, 2.75, Z0 + 2.3, 31, rails_=((-30.5, -33.0), (-36.6, -39.8)), stairs_x=-28.1 if False else None)
    fit.shield_gun(y, "turret.X", -35.0, y.deck(-35.0), 2.3, 180.0, .12, 5.2, S=3.0, crew=6)
    fit.shield_gun(y, "turret.Y", -45.0, y.deck(-45.0), 0.0, 180.0, .12, 5.2, S=3.0, crew=6)
    S.on(-45)
    m.lathe((-45.0, 0, y.deck(-45.0) - .05), Z, [(0, 1.32), (.3, 1.32)], "upper", 28)
    S.on(-31)
    main, _ = fit.mast(y, -30.9, zh, 9.5, lean=.0, legs=0, yards=((.8, .16),), r=.14)
    F = Frame(m, main)                                       # the direction finder's birdcage at its head
    for k in range(4):
        a = math.pi * k / 4
        F.pipe([(math.cos(a) * .5 * math.sin(t), math.sin(a) * .5 * math.sin(t), .5 - .5 * math.cos(t)) for t in [math.pi * i / 6 for i in range(7)]], .018, "upper", 4)
        F.pipe([(-math.cos(a) * .5 * math.sin(t), -math.sin(a) * .5 * math.sin(t), .5 - .5 * math.cos(t)) for t in [math.pi * i / 6 for i in range(7)]], .018, "upper", 4)
    for hand in (PORT, STBD):
        fit.locker(Frame(m, (-31.6, hand * 1.7, zh), 0), (0, 0, 0), (.6, 1.0, .8))
        fit.mushroom(Frame(m, (-38.6, hand * 1.6, zh)), (0, 0, 0), .24, .6)
        fit.raft(S.F(-37.0, hand * (S.edge(-37) - .85)), (0, 0, .12), 2.1, 1.0, .14, stack=2)
        fit.raft(S.F(-32.4, hand * (S.edge(-32.4) - .85)), (0, 0, .12), 2.1, 1.0, .14, stack=1)
    y.fire_points.append((-35.0, 0.0, zh))
    stern_charges(S, -55.6, 6, 1.15, guns=(-29.8, -41.4), thrower_at=-41.4)
    deck_litter(S, ((-10.6, -13.6),), seed=5)
    hands_on_deck(S, ((25.0, .84, 90, "rail"), (12.6, .55, 160, "stand"), (-11.6, .55, -100, "stand"), (-23.0, .72, 120, "point"), (-49.4, .5, 30, "haul"), (45.6, .5, 60, "stand")))
    for hand in (PORT, STBD):
        fit.reel(S.F(35.6, hand * 2.6), (0, 0, 0), .4, .7)
        fit.reel(S.F(-50.2, hand * 2.3), (0, 0, 0), .38, .6)
        fit.mushroom(S.F(44.6, hand * 1.5), (0, 0, 0), .26, .7)
    fit.hatch(S.F(-50.4, 0), (0, 0, 0), .9, .8, .42)
    fit.paravane(S.F(-42.8, 2.6), (0, 0, 0), 2.4) if False else None
    forecastle(S, 51.6, 46.6, 44.0, hatch_x=48.9, bitts_=(49.2, 28.4, 11.6, -11.8, -48.6))
    S.deck_rails(14.4, 55.2)
    S.deck_rails(-55.6, 13.6, gaps=((-56.6, -54.4),))
    S.scuttles(15.5, 46, 1.15, 2.2)
    S.scuttles(18, 45, 3.3, 2.2, low=2.4)
    S.scuttles(-49, 12, 1.05, 2.5, low=1.4, skip=((-22, 10),))
    S.cable(-52, 13.6, .45)
    S.prop_guards(-47.5)
    ens, jack = S.staffs()
    S.screws(2, 3, 1.55)
    top = S.head
    S.wires([(top - Z * .3, jack - Z * .1, 0), (top - Z * .4 + Y * .2, main + Z * .6, .7), (top - Z * .4 - Y * .2, main + Z * .5 - Y * .2, .7), (main - Z * .2, ens + Z * 4.0, .5)])
    return S.done(1.5)


# ---- Germany's -----------------------------------------------------------------------------------------------------------
def destroyer_ger():
    """The German destroyer: big and slab-sided, five guns in deep shields, a square bridge with wide wings, two flat-topped
    funnels with their slanted caps, 3.7 cm twins and fours of 2 cm on platforms, pale upperworks over a darker hull."""
    S = Ship("Destroyer_GER", "Destroyer, German layout (our own model)", "destroyer", "GER",
             dict(L=123.0, B=11.8, D=3.6, T=3.8, step_at=17.0, step=2.4, sheer=1.8, rake=6.0, counter=2.4, flare=.6, fine=1.6, full=.72, rows=(1.45, 2.1, 2.8), upper=4), break_x=.5,
             colours={"hull": "6A7278", "upper": "969DA0", "deck": "484E52", "roof": "747B7F", "door": "7E8589", "boat": "969DA0"})
    m, y = S.m, S.y
    Z0 = y.deck(0.0)
    zb = y.deck(35.0) + 2.3
    S.on(30)
    F0 = Frame(m, (0, 0, 0))
    fit.house(m, 0, 0, 0, y.deck(22.0) - .1, zb - y.deck(22.0) + .1, plan=fit.rpoly(fit.sym([(38.2, 2.4, 1.0), (33.2, 3.6, 3.0), (18.6, 3.6, 1.2)]), 1.0, 6), on=S.D)
    for hand in (PORT, STBD):
        fit.dress(m, 32.0, 19.6, hand * 3.6, y.deck(26) + .05, 2.3, hand, 13 + hand, doors=(.1, .45, .8))
        rail(m, [(30.9, hand * 3.45, zb), (33.2, hand * 3.4, zb), (37.4, hand * 2.4, zb), (38.0, hand * 1.7, zb)], 1.0, 1.4, 3)
        rail(m, [(18.9, hand * 3.45, zb), (21.0, hand * 3.45, zb)], 1.0, 1.1, 3)
    fit.shield_gun(y, "turret.A", 43.0, y.deck(43.0), 0.0, 0.0, .127, 5.8, S=3.2, style="GER", crew=6)
    fit.shield_gun(y, "turret.B", 35.0, y.deck(35.0), 2.3, 0.0, .127, 5.8, S=3.2, style="GER", crew=6)
    S.on(43)
    m.lathe((43.0, 0, y.deck(43.0) - .05), Z, [(0, 1.4), (.3, 1.4)], "upper", 28)
    # ---- the bridge: a square block, the wheelhouse across its front, wings out to her side
    x0 = 30.6
    S.on(x0)
    z2, _ = fit.house(m, x0, x0 - 10.6, 3.15, zb, 2.35, r=.5)
    pl = [(x0 + .35, 2.6), (x0 - .4, 3.3), (x0 - .9, 5.6), (x0 - 3.6, 5.6), (x0 - 4.4, 3.35), (x0 - 10.4, 3.35)]
    plan = pl + [(q[0], -q[1]) for q in reversed(pl)]
    m.prism(plan, z2 - .1, z2 + .03, "upper", top_paint="deck", bottom=True)
    zf = z2 + .03
    n = len(pl)
    fit.bulwark(m, [Vector((*plan[(n - 1 - i) % (2 * n)], zf)) for i in range(n)] + [Vector((*plan[2 * n - 1 - i], zf)) for i in range(n)], 1.1, centre=(x0 - 5, 0, zf), ribs=1.0)
    z3, _ = fit.house(m, x0 - .15, x0 - 6.4, 2.55, zf, 2.25, r=.7, roof="roof")
    fit.windows(m, [(x0 - 3.0, -2.55), (x0 - .85, -2.55), (x0 - .36, -2.34), (x0 - .15, -1.85), (x0 - .15, 1.85), (x0 - .36, 2.34), (x0 - .85, 2.55), (x0 - 3.0, 2.55)], zf + 1.15, .62, .74, .15, .22, centre=(x0 - 3, 0))
    for hand in (PORT, STBD):
        fit.dress(m, x0 - .8, x0 - 10.0, hand * 3.15, zb, 2.35, hand, 23 + hand, doors=(.3, .8))
        fit.dress(m, x0 - 3.2, x0 - 6.1, hand * 2.55, zf, 2.2, hand, 5, doors=(.4,), scuttles=False)
        for xx in (x0 - 1.2, x0 - 3.3):
            F0.bar((xx, hand * 3.1, zb + .8), (xx, hand * 5.3, z2 - .1), .08, .1, "upper")
        fit.glasses(Frame(m, (x0 - 1.6, hand * 4.9, zf), 50 * hand), (0, 0, 0), 1.25, 1.5)
        man(Frame(m, (x0 - 2.2, hand * 4.6, zf), 50 * hand), "look")
        man(Frame(m, (x0 - 3.0, hand * 3.7, zf), 90 * hand), "ease", hat="cap")
        fit.lamp(Frame(m, (x0 - 5.4, hand * 2.95, zf), 90 * hand), (0, 0, 0), .17, 1.3) if False else None
        fit.stairs(m, (x0 - 12.0, hand * 2.0, zb), (x0 - 10.4, hand * 2.0, z2), .55) if False else fit.ladder(Frame(m, (x0 - 10.6, hand * 1.8, zb), 180), (0, 0, 0), 2.4, .42)
        fit.flak(y, x0 - 8.4, hand * 2.15, zf, hand * 70, 1, 1.5, .03, .3, .9, 1.35, 26, 1, drum=True, base=.45)
        fit.raft(Frame(m, (x0 - 7.2, hand * 3.22, zb + 1.2)), (0, 0, 0), 2.2, 1.05, .14, tilt=-hand * 84, legs=False)
    m.lathe((26.4, 0, z3 - .04), Z, [(0, 1.35), (.45, 1.3), (.5, 1.2)], "upper", 26, (False, True))
    fit.director(y, "director.fore", 26.4, z3 + .42, 2.2, style="box", r=1.25, high=1.45)
    S.on(28)
    man(Frame(m, (x0 - 1.0, 1.5, z3), 15), "look")
    fit.compass(Frame(m, (x0 - .9, 0, z3)), (0, 0, 0), 1.1)
    rail(m, [(x0 - 6.2, -2.4, z3), (x0 - .5, -2.4, z3), (x0 - .3, 0, z3), (x0 - .5, 2.4, z3), (x0 - 6.2, 2.4, z3)], .95, 1.3, 2)
    y.fire_points.append((26.0, 0.0, zb))
    # her foremast with the searchlight's platform
    head, ends = fit.mast(y, 19.8, zb, 17.6, lean=.03, legs=0, yards=((.62, .3), (.8, .17)), r=.26)
    G = Frame(m, (19.8 - .15, 0, zb + 5.6))
    G.slab(rr(1.9, -.4, -1.0, 1.0, .3, 3), 0, .08, "upper", "deck", bottom=True)
    q = [G.p((a, b, .08)) for a, b in ((-.3, .9), (1.8, .9), (1.8, -.9), (-.3, -.9))]
    rail(m, q, .95, 1.0, 2)
    fit.searchlight(G.sub((1.1, 0, .08)), (0, 0, 0), .5, 6, .55)
    for s in (-1, 1):
        G.bar((1.5, s * .7, 0), (.15, s * .1, -1.6), .08, .08, "upper")
        S.wires([((19.6, s * .1, zb + 10.5), (17.6, s * 3.5, zb + .1), 0)])
        fit.flagbag(Frame(m, (20.6 + .2, s * 2.7, zb), 90 * s), (0, 0, 0), 1.5, 2, 5 + s)
        fit.halyards(m, (20.7, s * 2.7, zb + 1.05), [e + Vector((-.05, -s * .6 * i, 0)) for e in ends if e.y * s > 0 and e.z < zb + 12 for i in range(4)])
    fit.spin_radar(y, "radar.fore", head, "mattress", 2.3, 1.3)
    S.head = head
    forecastle_break(S, 17.0, (-2.8, 2.8))
    # ---- funnels
    z = funnel_house(S, 9.0, 13.6, 5.0, 2.6, 1.35, 5)
    fit.funnel(y, 9.0, z, 8.0, 5.8, 3.5, .03, .17, "GER")
    y.fire_points.append((12.0, 0.0, Z0 + 1.3))
    z = funnel_house(S, -8.0, -4.6, -11.6, 2.3, 1.35, 6)
    fit.funnel(y, -8.0, z, 6.9, 4.4, 3.0, .03, .17, "GER", platform=.44)
    y.fire_points.append((-5.0, 0.0, Z0 + 1.3))
    side_gun(S, -8.2, 4.05, Z0 + 2.4, 1.75, lambda x, yy, zz, b: fit.flak(y, x, yy, zz, b, 2, 2.6, .045, .34, 1.3, 1.3, 20, 5, base=.8, room=1.75))
    hung_boats(S, 11.0, 4.3, ("motor", "motor"), 7.6)
    # ---- tubes
    for i, tx in enumerate((.5, -17.0)):
        fit.tube_bank(y, f"tubes.{i + 1}", tx, Z0 + .05, 4, 7.4, .32, .72, .95, "GER")
    # ---- the after house, with the second director
    zh = after_house(S, -21.9, -41.8, 3.0, Z0 + 2.3, 51, doors=(.1, .42, .72, .95), rails_=((-22.4, -26.0), (-30.4, -35.4), (-39.4, -41.3)))
    fit.shield_gun(y, "turret.W", -28.0, y.deck(-28.0), 2.3, 180.0, .127, 5.8, S=3.2, style="GER", crew=6)
    fit.shield_gun(y, "turret.X", -37.5, y.deck(-37.5), 2.3, 180.0, .127, 5.8, S=3.2, style="GER", crew=6)
    fit.shield_gun(y, "turret.Y", -49.0, y.deck(-49.0), 0.0, 180.0, .127, 5.8, S=3.2, style="GER", crew=6)
    S.on(-49)
    m.lathe((-49.0, 0, y.deck(-49.0) - .05), Z, [(0, 1.4), (.3, 1.4)], "upper", 28)
    S.on(-24)
    zc, _ = fit.house(m, -22.3, -25.2, 1.5, zh, 1.7, r=.5)
    m.lathe((-23.7, 0, zc - .04), Z, [(0, .9), (.3, .9)], "upper", 20)
    G = Frame(m, (-23.7, 0, zc + .26))
    G.lathe((0, 0, 0), (0, 0, 1), [(0, .85), (1.1, .83), (1.3, .6)], "upper", 22)
    G.lathe((0, -1.6, .75), (0, 1, 0), [(0, .13), (.05, .2), (.4, .2), (.42, .14), (2.78, .14), (2.8, .2), (3.15, .2), (3.2, .13)], "upper", 12)
    side_gun(S, -32.8, 4.3, Z0 + 2.4, 1.6, lambda x, yy, zz, b: fit.flak(y, x, yy, zz, b, 4, 1.45, .03, .3, 1.5, 1.2, 24, 5, rows=2, drum=False, base=.75, room=1.6), face=100)
    main, _ = fit.mast(y, -21.4, S.D(-21.4), 11.5, lean=.0, yards=((.84, .15),), r=.13)
    y.fire_points.append((-32.5, 0.0, zh))
    stern_charges(S, -60.0, 6, 1.2, guns=(-43.4,), thrower_at=-43.4)
    deck_litter(S, ((15.0, 14.0), (-12.4, -14.4)), seed=15)
    hands_on_deck(S, ((29.0, .86, 90, "rail"), (15.0, .5, 160, "stand"), (-12.8, .5, -100, "stand"), (-22.2, .74, 120, "point"), (-54.2, .5, 30, "haul"), (49.6, .5, 60, "stand"), (-40.5, .78, 90, "ease")))
    for hand in (PORT, STBD):
        fit.reel(S.F(39.6, hand * 2.9), (0, 0, 0), .4, .7)
        fit.reel(S.F(-54.6, hand * 2.4), (0, 0, 0), .38, .6)
        fit.mushroom(S.F(48.6, hand * 1.5), (0, 0, 0), .26, .7)
        fit.raft(S.F(-37.4, hand * (S.edge(-37) - .85)), (0, 0, .12), 2.2, 1.0, .14, stack=2)
        fit.locker(S.F(-26.4, hand * (S.edge(-26) - .8), None, 90), (0, 0, 0), (.6, 1.4, .9))
    fit.hatch(S.F(-54.6, 0), (0, 0, 0), .9, .8, .42)
    forecastle(S, 55.6, 50.4, 47.8, .66, hatch_x=53.0, bitts_=(53.2, 31.4, 15.2, -13.2, -52.6), bw_half=3.1)
    S.deck_rails(17.4, 59.5)
    S.deck_rails(-60.0, 16.6, gaps=((-61, -58.8),))
    S.scuttles(18.5, 50, 1.2, 2.2)
    S.scuttles(21, 49, 3.5, 2.2, low=2.6)
    S.scuttles(-53, 15, 1.1, 2.5, low=1.5, skip=((-20, 13),))
    S.cable(-56, 16.6, .48)
    S.prop_guards(-51.5)
    ens, jack = S.staffs()
    S.screws(2, 3, 1.55)
    top = S.head
    S.wires([(top - Z * .3, jack - Z * .1, 0), (top - Z * .4 + Y * .2, main - Z * .1 + Y * .5, .7), (top - Z * .4 - Y * .2, main - Z * .1 - Y * .5, .7), (main - Z * .2, ens + Z * 4.0, .7)])
    return S.done(1.4)


FINE = {"Destroyer_USA": destroyer_usa, "Destroyer_JAP": destroyer_jap, "Destroyer_UK": destroyer_uk, "Destroyer_GER": destroyer_ger, "Destroyer": lambda: destroyer_uk(True)}
WAS = {"Destroyer_UK": "Destroyer", **{"Submarine_" + n: "Submarine" for n in ("UK", "UK_1940", "UK_G3", "JAP", "JAP_1944", "ITA", "ITA_1942", "SOV", "FRA", "FRA_1943")}}                          # (a ship the game has no file of yet: whose layout she keeps)


# =========================================================================================================================
# Into files
# =========================================================================================================================
MUST = ("break", "wake.", "muzzle.", "funnel.", "torpedo.", "depth.", "ensign", "jack", "wash.", "fire.", "hit.", "aa.")


def fine():
    """Every ship's builder by her name (the big ones are in finebig.py, the Soviet navy's in finesov.py, France's and Italy's
    later ones in finemed.py, the other navies' submarines in navysubs.py, the merchantmen in finemerch.py, the carrier in finecarrier.py)."""
    import finebig
    import finecarrier
    import finemed
    import finemerch
    import finesov
    import finesubs
    import navysubs
    import ships
    from types import SimpleNamespace
    boats = {n: (lambda n=n: SimpleNamespace(m=ships.BUILDERS[n](True)[0])) for n in ships.BUILDERS if n.startswith("Submarine")}    # (the submarines of ships.py, made fine there)
    return {**boats, **finesubs.SUBS, **navysubs.NAVIES, **FINE, **finebig.BIG, **finesov.SOVIET, **finemed.MED, **finemerch.MERCHANTS, **finecarrier.CARRIERS}


def compare(new, was):
    """What the battle steers by, new against old: parts, pivots of the guns, socket names. Returns the faults."""
    bad = []
    old = {p["name"]: p for p in was["parts"]}
    now = {p["name"]: p for p in new["parts"]}
    names = lambda d, L: [d["parts"][p["parent"]]["name"] if p["parent"] >= 0 else None for p in L]
    pa, pb = dict(zip(old, names(was, was["parts"]))), dict(zip(now, names(new, new["parts"])))
    for n, p in old.items():
        if n not in now:
            bad.append("part lost: " + n)
            continue
        q = now[n]
        if pa[n] != pb[n]:
            bad.append(f"parent of {n}: {pa[n]} was, {pb[n]} is")
        d = max(abs(a - b) for a, b in zip(p["pivot"], q["pivot"]))
        if n.startswith(("turret", "sec", "tubes", "rudder", "screw", "fore", "aft", "lift")) and d > .011:
            bad.append(f"pivot of {n} moved {d:.2f} m: {p['pivot']} -> {q['pivot']}")
        elif d > .011:
            print(f"      (pivot of {n}: {p['pivot']} -> {q['pivot']})")
        for k in ("axis", "limits", "kind", "slide", "slide_limits"):
            if p.get(k) != q.get(k) and not (k in ("axis", "slide") and p.get(k) and q.get(k) and max(abs(a - b) for a, b in zip(p[k], q[k])) < .002):
                bad.append(f"{k} of {n}: {p.get(k)} -> {q.get(k)}")
    so, sn = {s["name"]: s for s in was["sockets"]}, {s["name"]: s for s in new["sockets"]}
    for n, s in so.items():
        if n not in sn:
            bad.append("socket lost: " + n)
        elif was["parts"][s["part"]]["name"] != new["parts"][sn[n]["part"]]["name"] and not n.startswith("aa."):
            bad.append(f"socket {n} on {new['parts'][sn[n]['part']]['name']}, was on {was['parts'][s['part']]['name']}")
    more = [n for n in now if n not in old]
    if more:
        print("      new parts:", " ".join(more))
    return bad


def raw(name, out):
    """A ship as the generator leaves her: near only."""
    import kit
    import rigid
    import stage
    t = time.time()
    kit.fresh()
    S = fine()[name]()
    m = S.m
    stage.PICTURES = False
    ob, arm = rigid.to_blender(m, stage.ship_look, crease=38.0)
    near = rigid.gather(m, ob)
    t3 = near["triangles"]                                   # (a face that names a corner twice has no face to it; Blender falls over on one)
    near["triangles"] = [q for i in range(0, len(t3), 3) if len({t3[i], t3[i + 1], t3[i + 2]}) == 3 for q in t3[i:i + 3]]
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, name + ".json")
    d = rigid.write_json(m, near, {k: [] for k in near}, path)
    print(f"  {name}: {len(near['triangles']) // 3} faces, {len(near['points']) // 3} points, {len(m.parts)} parts, {len(m.sockets)} sockets, {time.time() - t:.0f} s", flush=True)
    return d


def main():
    a = [q for q in sys.argv[1:] if not q.startswith("--")]
    opt = dict(q[2:].split("=", 1) if "=" in q else (q[2:], "1") for q in sys.argv[1:] if q.startswith("--"))
    out, names = a[0], (list(fine()) if a[1] == "all" else a[1].split(","))
    import shipfine
    for n in names:
        d = raw(n, out)
        if "was" in opt:
            bad = compare(d, json.load(open(os.path.join(opt["was"], WAS.get(n, n) + ".json"))))
            print("      as the battle knows her" if not bad else "      WRONG " + "\n      WRONG ".join(bad), flush=True)
        if "raw" in opt:
            continue
        r = shipfine.finish(d, buried=True)
        for b in shipfine.check(r):
            print("      WRONG:", b)
        with open(os.path.join(out, n + ".json"), "w") as f:
            json.dump(r, f, separators=(",", ":"))


if __name__ == "__main__":
    sys.modules["fineships"] = sys.modules["__main__"]       # (finebig.py asks for this file by its name)
    main()
