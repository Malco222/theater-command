"""The warships of the real-time sea battles, each built from numbers to the measurements of its type.

    python ships.py <out folder> [--only Battleship_UK,Destroyer] [--far]

The layouts are the ones the campaign's ships already have (CampaignShips.cpp on the 3D game's branch): the same
navies, the same lengths, the same number of turrets and funnels, so a fleet in a battle is the fleet he sent. What is
new is the detail a close camera asks for, and that things move: turrets train, guns lift and run back, directors
turn, screws and rudder turn, and she can list, capsize, go down by the bow or the stern, or break her back.
"""

import bisect
import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from mathutils import Vector  # noqa: E402

from rigid import PORT, STBD, X, Y, Z, Model, lerp, smooth  # noqa: E402
from shipyard import Hull, Yard, livery, weather_for  # noqa: E402

LETTERS_FORE, LETTERS_AFT = "ABC", "XY"


def floatplane(yard, x, y, z, bearing=0.0, span=11.0):
    """The ship's own seaplane on its catapult: a small machine on one big float and two small ones."""
    m = yard.on(x)
    a = math.radians(bearing)
    f = Vector((math.cos(a), math.sin(a), 0))
    s = Vector((-math.sin(a), math.cos(a), 0))
    o = Vector((x, y, z))
    L = span * 0.82

    def P(fx, sy, uz):
        return o + f * fx + s * sy + Z * uz
    rings = []
    for t, w, hh in ((0.5, 0.1, 0.1), (0.44, 0.5, 0.5), (0.2, 0.55, 0.62), (-0.1, 0.45, 0.55), (-0.5, 0.08, 0.2)):
        rings.append([P(t * L, math.cos(2 * math.pi * k / 8) * w, 2.3 + math.sin(2 * math.pi * k / 8) * hh) for k in range(8)])
    m.skin(rings, "boat", (True, True))
    for hand in (1, -1):      # wings, one above the float struts
        m.add([P(0.28 * L, 0, 2.5), P(0.02 * L, 0, 2.5), P(0.05 * L, hand * span / 2, 2.75), P(0.2 * L, hand * span / 2, 2.75),
               P(0.28 * L, 0, 2.38), P(0.02 * L, 0, 2.38), P(0.05 * L, hand * span / 2, 2.67), P(0.2 * L, hand * span / 2, 2.67)],
              [(0, 1, 2, 3), (7, 6, 5, 4), (0, 3, 7, 4), (1, 5, 6, 2), (3, 2, 6, 7)], "boat", False, None)
        m.add([P(-0.38 * L, 0, 2.5), P(-0.5 * L, 0, 2.5), P(-0.5 * L, hand * span * 0.2, 2.5), P(-0.42 * L, hand * span * 0.2, 2.5)], [(0, 1, 2, 3), (3, 2, 1, 0)], "boat", False, None)
        m.lathe(P(0.3 * L, hand * span * 0.36, 0.95), -f, [(0.0, 0.05), (0.3, 0.26), (L * 0.3, 0.2), (L * 0.36, 0.04)], "boat", 6)
        m.rod(P(0.15 * L, hand * span * 0.36, 1.1), P(0.15 * L, hand * span * 0.36, 2.55), 0.05, "steel", sides=4)
    m.add([P(-0.36 * L, 0.04, 2.5), P(-0.5 * L, 0.04, 2.5), P(-0.5 * L, 0.04, 3.9), P(-0.43 * L, 0.04, 3.9)], [(0, 1, 2, 3), (3, 2, 1, 0)], "boat", False, None)
    m.lathe(P(0.5 * L, 0, 0.75), -f, [(0.0, 0.06), (0.5, 0.5), (L * 0.55, 0.42), (L * 0.75, 0.05)], "boat", 8)
    for t in (0.3, 0.05):
        for hand in (1, -1):
            m.rod(P(t * L, hand * 0.3, 1.1), P(t * L, hand * 0.3, 1.9), 0.05, "steel", sides=4)
    m.lathe(P(0.5 * L, 0, 2.3), f, [(0.0, 0.12), (0.25, 0.02)], "steel", 6)
    m.box(P(0.52 * L, 0, 2.3), (0.06, 2.6, 0.16), "black", yaw=bearing)
    m.ball(P(0.12 * L, 0, 2.85), (1.1, 0.4, 0.32), "glass", 8, 4, top_only=True)


def catapult(yard, x, y, z, long=18.0, bearing=0.0, plane=True):
    m = yard.on(x)
    m.lathe((x, y, z), Z, [(0.0, 1.6), (0.7, 1.6)], "upper", 10)
    m.box((x, y, z + 1.0), (long, 1.5, 0.7), "upper", yaw=bearing)
    if m.fine:
        a = math.radians(bearing)
        for k in range(-4, 5):
            c = Vector((x + math.cos(a) * k * long / 9.5, y + math.sin(a) * k * long / 9.5, z + 1.37))
            m.box(c, (0.1, 1.5, 0.04), "steel", yaw=bearing)
    if plane:
        a = math.radians(bearing)
        floatplane(yard, x + math.cos(a) * long * 0.1, y + math.sin(a) * long * 0.1, z + 1.3, bearing)


class _Scaled:
    """A yard that builds everything nearer a middle line and narrower: a battleship's bridge at a cruiser's size."""

    def __init__(self, yard, x, k):
        self.yard, self.x, self.k = yard, x, k

    def __getattr__(self, name):
        return getattr(self.yard, name)

    def sx(self, v):
        return self.x + (v - self.x) * self.k

    def house(self, x0, x1, half, z, high, paint="upper", r=0.8, y=0.0, **kw):
        return self.yard.house(self.sx(x0), self.sx(x1), half * self.k, z, high, paint, r * self.k, y * self.k, **kw)

    def windows(self, x, half, z, high=0.9, wide=None, y=0.0, back=None, part=None):
        return self.yard.windows(self.sx(x), half * self.k, z, high, wide * self.k if wide else None, y * self.k, back * self.k if back else None, part)

    def director(self, name, x, z, arm, y=0.0, r=None, high=None, bearing=0.0, parent=None):
        return self.yard.director(name, self.sx(x), z, arm * self.k, y * self.k, r * self.k if r else None, high, bearing, parent)

    def mast(self, x, z, high, **kw):
        if kw.get("tripod"):
            kw["tripod"] *= self.k
        return self.yard.mast(self.sx(x), z, high, **kw)

    def searchlight(self, x, y, z, r=0.55, facing=(1, 0, 0)):
        return self.yard.searchlight(self.sx(x), y * self.k, z, r, facing)


def tower(yard, style, x, z, high, half_beam, k=1.0):
    """The bridge and what stands over it. Returns the height of its top and where the foremast's wires start.
    `k` makes it smaller in plan (a cruiser's is two thirds of a battleship's)."""
    m = yard.m
    fine = m.fine
    top = z
    real = yard
    if k != 1.0:
        yard = _Scaled(yard, x, k)

    def R(profile):
        return [(a, b * k) for a, b in profile]

    def X(v):
        return x + (v - x) * k
    if style == "block":            # a big square armoured bridge, a director on its roof, a tripod abaft it
        top = yard.house(x + 7.5, x - 7.0, 6.0, z, high * 0.42, r=1.0)
        yard.windows(x + 7.5, 6.0, z + high * 0.42 - 1.6, 1.0, back=5.0)
        yard.house(x + 9.0, x + 7.0, 6.8, z + high * 0.42 - 2.4, 0.25, r=0.3, top="deck")        # the bridge wings
        top = yard.house(x + 5.5, x - 5.5, 4.6, top, high * 0.2, r=0.8)
        yard.windows(x + 5.5, 4.6, top - 1.5, 0.9, back=3.0)
        yard.house(x + 3.0, x - 3.0, 3.0, top, high * 0.1, r=0.8)
        d = yard.director("director.fore", x + 0.5, top + high * 0.1, 4.6)
        yard.director("director.ha.1", x - 4.0, top, 2.2, y=PORT * 3.4)
        yard.director("director.ha.2", x - 4.0, top, 2.2, y=STBD * 3.4)
        head = yard.mast(x - 8.5, z + high * 0.42, high * 1.05, lean=0.03, tripod=4.0, yards=((0.7, 0.2), (0.86, 0.12)), top=(0.56, 1.7))
        radar(real, "radar.fore", head.x, head.z + 0.3, 2.6, 1.2)
        for hand in (PORT, STBD):
            yard.searchlight(x - 2.0, hand * 5.2, top - high * 0.2 + 0.0, 0.6)
    elif style == "tall":           # a tower mast, narrow and high, a rangefinder with wide arms on its foretop
        yard.house(x + 9.0, x - 8.0, 6.2, z, 3.0, r=1.2)
        z1 = z + 3.0
        m.use(yard.half(X(x + 6.0)))
        m.lathe((X(x + 6.0), 0, z1), Z, R([(0.0, 3.4), (3.6, 3.4), (4.0, 3.0)]), "upper", 16 if fine else 8)   # the conning tower
        yard.windows(x + 9.35, 2.0, z1 + 2.6, 0.5, wide=3.4)
        yard.director("director.conn", x + 6.0, z1 + 4.0, 3.6)
        t = yard.house(x + 2.5, x - 5.0, 4.0, z1, high * 0.32, r=1.0, taper=0.3)
        yard.house(x + 4.2, x - 6.0, 5.6, t, 0.25, r=0.5, top="deck")                                # the admiral's bridge
        yard.windows(x + 2.5, 3.6, t - 1.5, 0.9, back=3.0)
        t = yard.house(x + 1.6, x - 4.2, 3.2, t + 0.25, high * 0.3, r=0.9, taper=0.3)
        yard.house(x + 3.0, x - 5.2, 4.6, t, 0.25, r=0.5, top="deck")                                # the searchlight platform
        for hand in (PORT, STBD):
            yard.searchlight(x - 1.2, hand * 3.9, t + 0.25, 0.75, (0.3, hand, 0.1))
        t = yard.house(x + 1.2, x - 3.6, 2.6, t + 0.25, high * 0.2, r=0.8, taper=0.2)
        t = yard.house(x + 2.6, x - 4.4, 4.4, t, 2.3, r=1.0)                                         # the foretop
        yard.windows(x + 2.6, 4.4, t - 1.6, 0.8, back=4.0)
        yard.director("director.fore", x - 0.8, t, 5.25)
        head = yard.mast(x - 3.2, t, high * 0.42, lean=0.02, yards=((0.45, 0.4), (0.8, 0.22)))
        top = t
    elif style == "pagoda":         # many storeys, each a little smaller, with platforms standing out round it
        tiers = 7
        step = high / (tiers + 0.6)
        for tier in range(tiers):   # (never `k`: that is the size of the whole tower, and is wanted after this loop)
            f = 1.0 - tier * 0.07
            yard.house(x + 5.4 * f, x - 5.6 * f + tier * 0.35, 4.7 * f, z + tier * step, step - 0.35, r=1.0)
            yard.house(x + (6.3 - (tier % 2) * 0.9) * f, x - 6.4 * f + tier * 0.35, (5.5 - (tier % 2) * 0.5) * f, z + (tier + 1) * step - 0.35, 0.35, paint="hull", r=0.8, top="deck")
            if tier in (2, 4, 5):
                yard.windows(x + 5.4 * f, 4.7 * f, z + tier * step + step * 0.42, 0.7, back=3.0)
            if tier in (1, 3) and fine:
                for hand in (PORT, STBD):
                    yard.searchlight(x - 2.0, hand * 5.0 * f, z + (tier + 1) * step, 0.6, (0.3, hand, 0.0))
        top = z + tiers * step
        yard.director("director.fore", x - 0.4, top, 7.6, r=2.6, high=2.8)
        m.use(yard.half(x))
        head = yard.mast(x - 2.4, top + 2.8, high * 0.22, lean=0.0, yards=((0.6, 0.6),))
        # the aerial frame over the rangefinder: an open frame on a short post, a ship's cabin wide, never a solid sheet
        m.rod((X(x - 0.4), 0, top + 2.8), (X(x - 0.4), 0, top + 3.4), 0.12, "upper", sides=5)
        aerial_frame(m, Vector((X(x - 0.4), 0, top + 3.4 + 1.1)), 3.4 * k, 2.2)
    elif style == "cone":           # a low bridge round the conning tower and a tall fire-control tower abaft it
        yard.house(x + 8.0, x - 6.0, 5.4, z, 5.6, r=1.4)
        yard.windows(x + 8.0, 5.4, z + 3.6, 1.0, back=5.0)
        yard.house(x + 9.6, x + 7.6, 6.6, z + 2.9, 0.25, r=0.3, top="deck")
        m.use(yard.half(X(x + 6.5)))
        m.lathe((X(x + 6.5), 0, z + 5.6), Z, R([(0.0, 2.6), (2.6, 2.6), (3.0, 2.2)]), "upper", 14 if fine else 8)
        yard.windows(x + 9.15, 2.0, z + 7.4, 0.4, wide=2.6)
        m.use(yard.half(x))
        m.lathe((X(x - 0.5), 0, z + 5.6), Z, R([(0.0, 3.0), (high * 0.28, 2.6), (high * 0.3, 3.6), (high * 0.33, 3.6), (high * 0.34, 2.4), (high * 0.62, 2.0),
                                              (high * 0.63, 3.2), (high * 0.66, 3.2), (high * 0.67, 1.9), (high * 0.78, 1.8)]), "upper", 14 if fine else 8)
        yard.director("director.fore", x - 0.5, z + 5.6 + high * 0.78, 4.2, r=2.0, high=2.4)
        radar(real, "radar.fore", X(x - 0.5), z + 5.6 + high * 0.78 + 4.2 * k, 4.6 * k, 1.5, parent="director.fore", spin=False)
        for hand in (PORT, STBD):
            yard.director(f"director.ha.{1 if hand == PORT else 2}", x - 5.0, z + 5.6, 2.3, y=hand * 4.0)
            yard.searchlight(x - 0.5, hand * 3.3, z + 5.6 + high * 0.34, 0.6, (0.2, hand, 0))
        head = yard.mast(x - 3.4, z + 5.6 + high * 0.66, high * 0.5, lean=0.02, yards=((0.5, 0.42),))
        radar(real, "radar.air", head.x, head.z + 0.2, 5.2 * k, 2.2 * k)
        top = z + 5.6 + high * 0.78
    elif style == "drums":          # a round tower of stacked drums, each a director that turns
        yard.house(x + 8.0, x - 6.5, 5.6, z, 3.0, r=1.4)
        yard.windows(x + 8.0, 5.6, z + 1.3, 0.9, back=4.0)
        m.use(yard.half(x))
        m.lathe((x, 0, z + 3.0), Z, R([(0.0, 4.2), (high * 0.2, 4.0), (high * 0.21, 4.9), (high * 0.24, 4.9), (high * 0.25, 3.6), (high * 0.5, 3.3)]), "upper", 18 if fine else 9)
        yard.windows(x + 4.2, 2.6, z + 3.0 + high * 0.12, 0.8, wide=4.6)
        t = z + 3.0 + high * 0.5
        yard.director("director.fore", x, t, 5.4, r=3.3, high=high * 0.13)
        yard.director("director.fore.2", x, t + high * 0.13 + 0.2, 3.8, r=2.6, high=high * 0.1, parent="director.fore")
        yard.director("director.fore.3", x, t + high * 0.23 + 0.4, 2.6, r=1.9, high=high * 0.08, parent="director.fore.2")
        head = yard.mast(x - 2.6, t + high * 0.2, high * 0.5, lean=0.0, yards=((0.6, 0.45),))
        top = t + high * 0.3
    else:                           # plain: a bridge, a director, a pole mast
        top = yard.house(x + 6.0, x - 6.0, 5.6, z, high * 0.4, r=1.0)
        yard.windows(x + 6.0, 5.6, top - 1.6, 1.0, back=4.0)
        top = yard.house(x + 4.4, x - 4.2, 4.2, top, high * 0.28, r=0.8)
        yard.windows(x + 4.4, 4.2, top - 1.5, 0.9, back=3.0)
        yard.director("director.fore", x, top, 3.8)
        head = yard.mast(x - 5.0, z + high * 0.4, high * 1.1, lean=0.04, yards=((0.62, 0.2),), top=(0.5, 1.4))
    return top, head


def radar(yard, name, x, z, wide, high, y=0.0, parent=None, spin=True):
    """A radar aerial: a framed mattress on a short post; the search sets turn all the time."""
    m = yard.m
    rn = m.part(name, parent or yard.half(x), (x, y, z), axis=(0, 0, -1), kind="spin" if spin else "fixed",
                note="a radar aerial: turns steadily, about a turn in six seconds" if spin else "an aerial on its director")
    m.use(rn)
    m.rod((x, y, z), (x, y, z + 0.6), 0.12, "upper", sides=5)
    aerial_frame(m, Vector((x, y, z + 0.6 + high / 2)), wide, high)
    return rn


def aerial_frame(m, c, wide, high):
    """An open frame in the pale grey of her upperworks, its middle at `c`: bars with the sky between them (the art
    director's review of 2026-11-18: a solid dark sheet read as a black flag at every masthead)."""
    b = 0.09 if m.fine else 0.12
    for sy in (-1, 1):
        m.box(c + Vector((0, sy * (wide - b) / 2.0, 0)), (b, b, high), "upper")
    for sz in (-1, 1):
        m.box(c + Vector((0, 0, sz * (high - b) / 2.0)), (b, wide, b), "upper")
    nv, nh = (5, 2) if m.fine else (1, 1)
    for i in range(nv):
        m.box(c + Vector((0, (i + 1) * wide / (nv + 1.0) - wide / 2.0, 0)), (0.06, 0.06, high), "upper")
    for i in range(nh):
        m.box(c + Vector((0, 0, (i + 1) * high / (nh + 1.0) - high / 2.0)), (0.06, wide, 0.06), "upper")


def capital(name, title, cls, tag, hull, guns, gun_size, gun_long, bore, funnels, funnel, tower_at, tower_high, tower_style,
            side_turrets, aircraft="stern", mainmast="pole", sec_size=5.0, sec_long=5.6, sec_bore=0.1, fine=True, hull_hex=None,
            stripes=False, screws=4, deck_paint="planks", aa=1.0, belt=True, k=1.0, tubes=0, houses=(2.9, 2.8), aft_high=5.5):
    """A battleship or a cruiser: big guns on the middle line, a bridge tower, funnels, a mainmast. `k` is the size of
    her upperworks in plan beside a battleship's (a cruiser's are about two thirds)."""
    m = Model(name, title, "ship", livery(tag, cls, hull_hex), fine)
    h = Hull(**hull)
    yard = Yard(m, h, break_x=(funnels[0] + funnels[-1]) * 0.5 - 2.0 if len(funnels) > 1 else funnels[0] - funnel[1] * 0.9)
    yard.soot_at, yard.rust_at = [], []
    yard.hull(deck_paint)
    Z0 = yard.deck(0.0)
    half = h.B * 0.5

    # ---- the big guns, bow to stern
    fore = [g for g in guns if g[0] > 0]
    after = [g for g in guns if g[0] <= 0]
    names = [LETTERS_FORE[i] for i in range(len(fore))] + ([LETTERS_AFT[i] for i in range(len(after))] if len(after) > 1 else ["Y"] * len(after))
    mains = []
    for (gx, raised, barrels), letter in zip(fore + after, names):
        bearing = 0.0 if gx > 0 else 180.0
        tn, gs = yard.turret(f"turret.{letter}", gx, yard.deck(gx), gun_size, barrels, gun_long, bearing, bore, raised=gun_size * 0.34 if raised else 0.0,
                             rate=5.0 if cls == "battleship" else 7.0, elev=(-3, 40))
        mains.append((tn, gs, gx, raised))
        yard.fire_points.append((gx, 0.0, yard.deck(gx) + (gun_size * 0.34 if raised else 0.0) + gun_size * 0.4))
    front = min(g[0] for g in fore) - gun_size * 0.98
    back = (max(g[0] for g in after) + gun_size * 0.98) if after else -h.L * 0.3

    # ---- the superstructure: two decks of it between the turrets
    yard.house(front, back, half * 0.66, Z0, houses[0], r=2.0 * k)
    Z1 = Z0 + houses[0]
    yard.house(front - 3.0 * k, back + 7.0 * k, half * 0.46, Z1, houses[1], r=1.6 * k)
    Z2 = Z1 + houses[1]

    # ---- the bridge tower, funnels, mainmast and after control
    top, forehead = tower(yard, tower_style, tower_at, Z2, tower_high, half, k)
    fh, fl, fw, flean = funnel
    for fx in funnels:
        yard.house(fx + fl * 0.62, fx - fl * 0.62, fw * 0.75, Z2, 1.6, r=1.2 * k)
        yard.funnel(fx, Z2 + 1.6, fh, fl, fw, flean)
        if fine:
            for hand in (PORT, STBD):
                yard.searchlight(fx + fl * 0.2, hand * (fw * 0.5 + 1.4), Z2 + 1.6, 0.6, (0.2, hand, 0))
    aft_x = back + 9.0 * k
    yard.house(aft_x + 5.0 * k, aft_x - 4.0 * k, 4.2 * k, Z2, aft_high, r=1.2 * k)
    yard.windows(aft_x - 4.0 * k, 4.2 * k, Z2 + aft_high - 1.7, 0.8, wide=6.0 * k)
    yard.director("director.aft", aft_x, Z2 + aft_high, 4.0 if cls == "battleship" else 3.0, bearing=180.0)
    mast_x = aft_x + 9.0 * k
    mainhead = yard.mast(mast_x, Z2, tower_high * (0.95 if mainmast == "pole" else 1.0), lean=0.05, tripod=3.2 if mainmast == "tripod" else 0.0,
                         yards=((0.7, 0.16),), top=(0.5, 1.3) if mainmast == "tripod" else None)
    yard.wire(forehead, mainhead, 0.025, sag=1.0)
    yard.wire(forehead, (h.frame_x(1.0) + h.rake * 0.9, 0, yard.deck(h.L * 0.49) + 1.0), 0.025)
    yard.wire(mainhead, (-h.L * 0.49, 0, yard.deck(-h.L * 0.49) + 6.5), 0.025)
    m.socket("ensign", (mainhead.x - 2.0, 0, mainhead.z - tower_high * 0.25), (-1, 0, 0), yard.half(mast_x), "the battle ensign flies from the mainmast's gaff")

    # ---- the smaller turrets along each side
    for i in range(side_turrets):
        sx = lerp(front - 9.0 * k, back + 9.0 * k, i / (side_turrets - 1) if side_turrets > 1 else 0.5)
        ahead = sx > (front + back) * 0.5
        up = (i % 2 == (0 if ahead else 1)) and side_turrets >= 4
        for hand in (PORT, STBD):
            yard.turret(f"sec.{'P' if hand == PORT else 'S'}{i + 1}", sx, Z1 + (2.6 if up else 0.0) - 0.4, sec_size, 2, sec_long, 0.0 if ahead else 180.0, sec_bore,
                        y=hand * half * (0.6 if up else 0.7), style="medium", rate=15.0, elev=(-5, 80), rest_elev=8.0,
                        limits=(-150, 30) if (hand == PORT) == ahead else (-30, 150))
            if up:
                m.use(yard.half(sx))
                m.lathe((sx, hand * half * 0.6, Z1), Z, [(0.0, sec_size * 0.48), (2.3, sec_size * 0.48)], "upper", 12 if fine else 6, caps=(False, True))

    # ---- boats and cranes amidships, the aircraft and its catapult
    mid = (front + back) * 0.5
    for hand in (PORT, STBD):
        yard.boat(mid - 4.0 * k, hand * half * 0.26, Z2 + 0.3, 10.5 if k > 0.8 else 8.5)
        yard.boat(mid - 16.0 * k, hand * half * 0.3, Z2 + 0.3, 8.0 if k > 0.8 else 7.0)
        yard.crane(mid + 3.0 * k, hand * half * 0.4, Z2, 9.5 * (0.5 + 0.5 * k), 8.0 * (0.5 + 0.5 * k), bearing=180.0 - hand * 25.0)
    if aircraft == "stern":
        tail = -h.L * 0.42
        for hand in ((PORT, STBD) if cls == "battleship" else (PORT,)):
            catapult(yard, tail, hand * (h.half_at(tail) * 0.55 if cls == "battleship" else 0.0), yard.deck(tail), 17.0, bearing=180.0 - hand * 12.0, plane=(hand == PORT))
        yard.crane(-h.L * 0.475, 0.0, yard.deck(-h.L * 0.475), 9.0, 7.0, bearing=0.0)
    else:
        cx = (funnels[0] + funnels[-1]) * 0.5 if len(funnels) > 1 else funnels[0] - funnel[1] * 1.3
        catapult(yard, cx, 0.0, Z1 + 0.1, min(h.B * 0.9, 26.0), bearing=90.0)

    # ---- light guns: on the superfiring turrets, along the upper deck, on forecastle and quarterdeck
    for tn, gs, gx, raised in mains:
        if raised and aa > 0.5:
            p = m.parts[m.part_at[tn]]
            m.use(tn)
            zt = p.pivot.z + gun_size * 0.34
            m.tub((gx - gun_size * 0.2 * (1 if gx > 0 else -1), 0, zt), 1.5, 0.9, "upper", sides=12 if fine else 6, floor="roof")
            for s_ in (-0.4, 0.4):
                m.rod((gx - gun_size * 0.2 * (1 if gx > 0 else -1), s_, zt + 1.0), (gx + (1.4 if gx > 0 else -1.4), s_, zt + 2.2), 0.05, "steel", sides=4)
    n_side = int(round(6 * aa))
    for i in range(n_side):
        lx = lerp(front - 5.0, back + 5.0, (i + 0.5) / n_side)
        for hand in (PORT, STBD):
            yard.light_gun(lx, hand * (half * 0.46 + 1.5), Z1 + 0.02, 2, facing=hand * 70.0)
    for lx in ([h.L * 0.36, -h.L * 0.36] if aa > 0.5 else []):
        for hand in (PORT, STBD):
            yard.light_gun(lx, hand * h.half_at(lx) * 0.55, yard.deck(lx), 4, facing=hand * 60.0)

    # ---- forecastle and quarterdeck, rails, scuttles, staffs
    xh = h.L * 0.455
    yard.anchor_gear(xh, h.L * 0.39, breakwater=(max(g[0] for g in fore) + gun_size * 1.25, h.half_at(max(g[0] for g in fore) + gun_size * 1.25) * 0.8, 1.1))
    for bx in (h.L * 0.43, h.L * 0.3, -h.L * 0.3, -h.L * 0.44):
        for hand in (PORT, STBD):
            yard.bollards(bx, hand * (h.half_at(bx) - 0.9), yard.deck(bx))
    if fine:
        for vx in (front - 4.0, mid, back + 4.0):
            for hand in (PORT, STBD):
                yard.vent(vx, hand * half * 0.58, Z1, 0.5, 1.5)
        for hx in (h.L * 0.33, h.L * 0.27, -h.L * 0.33):
            m.use(yard.half(hx))
            m.box((hx, 0.0 if hx > 0 else 3.0, yard.deck(hx) + 0.22), (1.8, 1.8, 0.4), "upper")
    yard.rails(-h.L * 0.485, h.L * 0.47)
    yard.portholes(-h.L * 0.4, h.L * 0.42, 2.0, every=3.4, skip=[(back - 8, front + 8)] if belt else [])
    yard.portholes(-h.L * 0.34, h.L * 0.4, 4.3, every=3.4, skip=[(back - 14, front + 14)] if belt else [])
    m.use("aft")
    sx = -h.L * 0.492
    m.rod((sx, 0, yard.deck(sx)), (sx - 0.8, 0, yard.deck(sx) + 6.5), 0.07, "upper", sides=4)
    m.use("fore")
    jx = h.L * 0.49
    m.rod((jx, 0, yard.deck(jx)), (jx + 0.5, 0, yard.deck(jx) + 3.6), 0.06, "upper", sides=4)
    m.socket("jack", (jx + 0.5, 0, yard.deck(jx) + 3.6), (1, 0, 0), "fore")
    if stripes:      # the red and white stripes the Italian navy painted on its forecastles for its own airmen
        for i in range(8):
            x0, x1 = h.L * 0.33 + i * 4.2, h.L * 0.33 + (i + 1) * 4.2
            rows = [[Vector((xx, yy * (h.half_at(xx) - 0.4), yard.deck(xx) + 0.035 + 0.2 * (1 - yy * yy) * min(1.0, h.half_at(xx) / 4.0))) for yy in (-1, -0.5, 0, 0.5, 1)] for xx in (x0, (x0 + x1) / 2, x1)]
            m.sheet(rows, "red" if i % 2 == 0 else "white", Z, smooth=False)

    if tubes:        # a cruiser's torpedo tubes, a bank on each side of the upper deck
        tx = (front + back) * 0.5 - 14.0 * k
        for hand, side in ((PORT, "port"), (STBD, "starboard")):
            yard.tubes(f"tubes.{side}", tx, Z0 + 0.1, n=tubes, long=7.0, y=hand * max(half * 0.66 - 1.0, half - 5.2), rest=90.0 * -hand, limits=(-50, 50))
    yard.screws_and_rudder(screws=screws, r=2.4 if cls == "battleship" else 2.0, rudders=1)

    # ---- where she burns, where she is hit
    for fx in funnels:
        yard.fire_points.append((fx + 8.0, 0.0, Z2 + 1.0))
    yard.fire_points.append((tower_at - 4.0, 0.0, Z2 + 3.0))
    yard.fire_points.append((aft_x - 6.0, 0.0, Z2))
    sockets_common(yard)
    m.weather = weather_for(yard)
    clips_for_ship(m, yard, mains, cls)
    return m, yard


def sockets_common(yard):
    m, h = yard.m, yard.h
    for i, (x, y, z) in enumerate(yard.fire_points):
        m.socket(f"fire.{i + 1}", (x, y, z), (0, 0, 1), yard.half(x), "a place she burns when hit: flame at the foot, black smoke leaning downwind")
    k = 0
    for u in (-0.7, -0.35, 0.0, 0.35, 0.7):
        for hand, side in ((PORT, "port"), (STBD, "starboard")):
            k += 1
            p, n = h.side(h.frame_x(u), 0.0, hand)
            m.socket(f"hit.{side}.{(k + 1) // 2}", p, n, yard.half(p.x), "the waterline: a torpedo's column of water or a shell's splash alongside")


def wave(t, long, amp, phase=0.0, n=1):
    return amp * math.sin(2.0 * math.pi * (n * t / long + phase))


def quat_keys(long, fn, step=0.25):
    """Keys of a rotation given as f(t) -> (roll, pitch, yaw) in degrees: roll plus is starboard side down, pitch plus is
    bow up, yaw plus is to starboard."""
    from mathutils import Quaternion
    keys = []
    n = max(1, int(round(long / step)))
    for i in range(n + 1):
        t = long * i / n
        roll, pitch, yaw = fn(t)
        q = Quaternion((0, 0, -1), math.radians(yaw)) @ Quaternion((0, -1, 0), math.radians(pitch)) @ Quaternion((1, 0, 0), math.radians(roll))
        keys.append([t, q.w, q.x, q.y, q.z])
    return keys


def move_keys(long, fn, step=0.25):
    n = max(1, int(round(long / step)))
    return [[long * i / n, *fn(long * i / n)] for i in range(n + 1)]


def clips_for_ship(m, yard, mains, cls):
    h = yard.h
    big = {"battleship": 1.0, "cruiser": 0.7, "carrier": 0.9, "destroyer": 0.45, "submarine": 0.35, "merchant": 0.6, "liner": 0.8, "landing": 0.25}.get(cls, 0.6)
    small = cls == "landing"
    heavy = cls in ("battleship", "carrier")
    gun_cue = {"battleship": "ship_gun_heavy", "cruiser": "ship_gun_medium"}.get(cls, "ship_guns")      # (the sound director's names)
    # under way, two loops together, by her size (the sound director, 2026-11-18): a small hull has a choppy wash, a
    # great one a heavy bow wave; a merchant or a liner has a steam engine's beat
    wash_cue = "destroyer_wash_loop" if cls in ("destroyer", "submarine", "landing") else "ship_wash_loop"
    engine_cue = "ship_steam_engine_loop" if cls in ("merchant", "liner") else "ship_engine_loop"
    screws = [p.name for p in m.parts if p.name.startswith("screw.")]
    radars = [p.name for p in m.parts if p.name.startswith("radar.") and p.kind == "spin"]

    # under way: she rides the swell (a small ship works more than a great one), her screws turn, her aerials turn
    long = 12.0
    roll, pitch, heave = (1.2, 0.5, 0.25) if heavy else {"cruiser": (2.0, 0.8, 0.3), "liner": (2.0, 0.7, 0.3), "merchant": (3.0, 1.0, 0.35), "landing": (5.0, 2.4, 0.22)}.get(cls, (4.0, 1.6, 0.45))
    revs = 14 if cls in ("merchant", "liner") else 24
    m.clips["sail"] = {"long": long, "loop": True, "about": "under way in a moderate sea: plays all the time she is afloat; other clips play over it",
                       "tracks": [{"part": "ship", "rot": quat_keys(long, lambda t: (wave(t, long, roll, 0.0, 1) + wave(t, long, roll * 0.3, 0.3, 2), wave(t, long, pitch, 0.2, 2), 0.0)),
                                   "move": move_keys(long, lambda t: (0.0, 0.0, wave(t, long, heave, 0.45, 2)))}]
                       + [{"part": s, "turn": [[0.0, 0.0], [long, 360.0 * revs]]} for s in screws]
                       + [{"part": r, "turn": [[0.0, 0.0], [long, 360.0 * 2]]} for r in radars],
                       "events": [{"t": 0.0, "fx": "wake", "socket": "wake.stern", "cue": wash_cue}, {"t": 0.0, "fx": "bow_wave", "socket": "wake.bow", "cue": engine_cue}]
                       + ([{"t": 0.0, "fx": "funnel_smoke", "socket": "funnel.1"}] if any(s["name"] == "funnel.1" for s in m.sockets) else [])}

    # a turret fires: each gun runs back and comes out again; the flash and the brown smoke are the game's own effects
    for tn, guns, gx, raised in mains:
        letter = tn.split(".")[1]
        back = m.parts[m.part_at[guns[0]]].slide_limits[1] * 0.75
        tracks, events = [], []
        for i, g in enumerate(guns):
            d = 0.06 * i                                   # (the guns of a turret do not fire on the same instant)
            tracks.append({"part": g, "slide": [[0.0, 0.0], [d, 0.0], [d + 0.07, back], [d + 0.25, back * 0.9], [d + 1.4, 0.0], [2.2, 0.0]]})
            events.append({"t": round(d, 2), "fx": "muzzle_flash_heavy" if cls == "battleship" else "muzzle_flash", "socket": f"muzzle.{tn}.{i + 1}", "cue": gun_cue if i == 0 else ""})
            events.append({"t": round(d + 0.05, 2), "fx": "gun_smoke", "socket": f"muzzle.{tn}.{i + 1}"})
        m.clips[f"fire.{letter}"] = {"long": 2.2, "loop": False, "about": f"turret {letter} fires a salvo: train and lay it first by turning the turret and its guns", "tracks": tracks, "events": events}
    # the whole ship heels a little from a full broadside
    if mains:
        m.clips["broadside.heel"] = {"long": 4.0, "loop": False, "about": "play with the fire clips when every turret fires to one side: she heels away and comes back (mirror for the other side)",
                                     "tracks": [{"part": "ship", "rot": quat_keys(4.0, lambda t: (-1.4 * big * math.exp(-t * 0.9) * math.sin(min(t, 4.0) * 2.2), 0, 0), 0.1)}], "events": []}
    for p in m.parts:
        if p.name.startswith("sec.") and ".gun." not in p.name:
            guns = [q.name for q in m.parts if q.name.startswith(p.name + ".gun.")]
            m.clips[f"fire.{p.name}"] = {"long": 0.9, "loop": False, "about": "a secondary turret fires",
                                         "tracks": [{"part": g, "slide": [[0.0, 0.0], [0.05, 0.35], [0.6, 0.0], [0.9, 0.0]]} for g in guns],
                                         "events": [{"t": 0.0, "fx": "muzzle_flash", "socket": f"muzzle.{p.name}.1", "cue": "ship_guns"}, {"t": 0.0, "fx": "muzzle_flash", "socket": f"muzzle.{p.name}.2"}]}

    # she is hit: a shudder
    m.clips["hit"] = {"long": 1.6, "loop": False, "about": "a shell or a bomb strikes: she shudders; put the burst at the nearest fire socket (a torpedo: the column of water at a hit socket)",
                      "tracks": [{"part": "ship", "rot": quat_keys(1.6, lambda t: (1.1 / big * 0.5 * math.exp(-t * 2.5) * math.sin(t * 9.0), 0.3 * math.exp(-t * 2.5) * math.sin(t * 7.0), 0), 0.05)}],
                      "events": [{"t": 0.0, "fx": "shell_burst", "socket": "fire.1", "cue": "shell_impact_near"}]}

    def settle(t, T, a):
        return a * smooth(t / T)

    # she lists and stays listed: a ship that is burning or out of the fight
    for side, sgn in (("port", -1.0), ("starboard", 1.0)):
        m.clips[f"list.{side}"] = {"long": 8.0, "loop": False, "after": "hold", "about": "she takes a list and settles a little: hold the last pose (a ship out of the fight, burning)",
                                   "tracks": [{"part": "ship", "rot": quat_keys(8.0, lambda t, s=sgn: (s * settle(t, 8.0, 9.0), 0.4 * smooth(t / 8.0), 0)),
                                               "move": move_keys(8.0, lambda t: (0, 0, -settle(t, 8.0, 0.9 * big + 0.3)))}],
                                   "events": [{"t": 0.0, "fx": "fire", "socket": "fire.2", "cue": "fire_loop"}]}

    deep = h.D + (26.0 if heavy else (6.0 if small else 16.0))
    # she goes down by the bow: the stern lifts clear, the screws still turning, and she slides under
    T = 26.0 if heavy else (11.0 if small else 20.0)

    def by_bow(t, s=1.0):
        a = smooth(t / (T * 0.7))
        return (s * (6.0 * smooth(t / (T * 0.3)) + 10.0 * smooth((t - T * 0.5) / (T * 0.5))), -(5.0 * smooth(t / (T * 0.35)) + 37.0 * a * a), 0.0)

    def by_bow_move(t):
        a = smooth(t / T)
        return (h.L * 0.1 * a * a, 0.0, -(1.5 * smooth(t / (T * 0.3)) + deep * 1.35 * a ** 2.2))
    m.clips["sink.bow"] = {"long": T, "loop": False, "after": "gone", "about": "she goes down by the bow: the stern lifts clear of the water and she slides under. Then she is gone: leave an oil slick and wreckage",
                           "tracks": [{"part": "ship", "rot": quat_keys(T, by_bow), "move": move_keys(T, by_bow_move)}] + [{"part": s, "turn": [[0.0, 0.0], [T * 0.6, 360.0 * 20], [T, 360.0 * 24]]} for s in screws],
                           "events": [{"t": 0.0, "fx": "fire", "socket": "fire.1"}, {"t": T * 0.5, "fx": "steam_and_bubbles", "socket": "wake.bow", "cue": "ship_sinking"}, {"t": T * 0.95, "fx": "oil_slick", "socket": "wake.stern"}]}

    def by_stern(t):
        a = smooth(t / (T * 0.75))
        return (-(5.0 * smooth(t / (T * 0.3)) + 8.0 * smooth((t - T * 0.5) / (T * 0.5))), 4.0 * smooth(t / (T * 0.35)) + 30.0 * a * a, 0.0)

    def by_stern_move(t):
        a = smooth(t / T)
        return (-h.L * 0.08 * a * a, 0.0, -(1.5 * smooth(t / (T * 0.3)) + deep * 1.3 * a ** 2.2))
    m.clips["sink.stern"] = {"long": T, "loop": False, "after": "gone", "about": "she settles by the stern, the bows rise, and she goes down stern first",
                             "tracks": [{"part": "ship", "rot": quat_keys(T, by_stern), "move": move_keys(T, by_stern_move)}],
                             "events": [{"t": 0.0, "fx": "fire", "socket": "fire.3"}, {"t": T * 0.5, "fx": "steam_and_bubbles", "socket": "wake.stern", "cue": "ship_sinking"}, {"t": T * 0.95, "fx": "oil_slick", "socket": "wake.bow"}]}

    # she rolls over: on her beam ends, then bottom up, the red of her bottom showing, and down
    Tc = 24.0 if heavy else (9.0 if small else 18.0)
    for side, sgn in (("port", -1.0), ("starboard", 1.0)):
        def over(t, s=sgn):
            return (s * (20.0 * smooth(t / (Tc * 0.3)) + 70.0 * smooth((t - Tc * 0.22) / (Tc * 0.25)) + 82.0 * smooth((t - Tc * 0.45) / (Tc * 0.3))), -6.0 * smooth((t - Tc * 0.5) / (Tc * 0.5)), 0.0)

        def over_move(t):
            return (0.0, 0.0, -(1.0 * smooth(t / (Tc * 0.3)) - 2.0 * smooth((t - Tc * 0.3) / (Tc * 0.3)) + (deep * 0.55 + 3.0) * smooth((t - Tc * 0.62) / (Tc * 0.38)) ** 1.5))
        m.clips[f"capsize.{side}"] = {"long": Tc, "loop": False, "after": "gone", "about": "she rolls over on her beam ends and then bottom up, and goes down",
                                      "tracks": [{"part": "ship", "rot": quat_keys(Tc, over), "move": move_keys(Tc, over_move)}],
                                      "events": [{"t": Tc * 0.3, "fx": "steam_and_bubbles", "socket": "fire.2", "cue": "ship_sinking"}, {"t": Tc * 0.95, "fx": "oil_slick", "socket": "fire.2"}]}

    # her magazine goes up: she breaks in two and the halves go down apart
    Tb = 22.0 if heavy else (9.0 if small else 16.0)

    def fore_rot(t):
        return (4.0 * smooth(t / 6.0), 6.0 * smooth(t / 2.5) + 30.0 * smooth((t - 2.0) / (Tb * 0.7)) ** 1.5, 2.0 * smooth(t / 8.0))

    def aft_rot(t):
        return (-7.0 * smooth(t / 5.0), -(5.0 * smooth(t / 2.5) + 26.0 * smooth((t - 3.0) / (Tb * 0.75)) ** 1.5), -2.0 * smooth(t / 8.0))
    m.clips["break"] = {"long": Tb, "loop": False, "after": "gone", "about": "a magazine explodes: she breaks her back; bow and stern rise as the middle goes down, then both halves sink",
                        "tracks": [{"part": "fore", "rot": quat_keys(Tb, fore_rot), "move": move_keys(Tb, lambda t: (3.0 * smooth(t / 6.0), 0, -deep * 0.9 * smooth((t - 1.0) / (Tb - 1.0)) ** 1.6))},
                                   {"part": "aft", "rot": quat_keys(Tb, aft_rot), "move": move_keys(Tb, lambda t: (-3.0 * smooth(t / 6.0), 0, -deep * 0.95 * smooth((t - 2.0) / (Tb - 2.0)) ** 1.7))},
                                   {"part": "ship", "rot": quat_keys(Tb, lambda t: (2.0 * math.exp(-t * 0.8) * math.sin(t * 5.0), 0, 0), 0.1)}],
                        "events": [{"t": 0.0, "fx": "magazine_explosion", "socket": "fire.2", "cue": "magazine_explosion"}, {"t": 0.3, "fx": "fire", "socket": "fire.1"},
                                   {"t": 0.3, "fx": "fire", "socket": "fire.3"}, {"t": Tb * 0.6, "fx": "steam_and_bubbles", "socket": "fire.2", "cue": "ship_sinking"}, {"t": Tb * 0.95, "fx": "oil_slick", "socket": "fire.2"}]}
    if "tear.fore" in m.part_at:
        # (her deck is heaved up at the tear as she breaks, and steam and smoke pour from the gap until it goes under)
        m.clips["break"]["tracks"] += [{"part": "tear.fore", "turn": [[0.0, 0.0], [0.3, 30.0], [1.3, 37.0], [Tb, 37.0]]},
                                       {"part": "tear.aft", "turn": [[0.0, 0.0], [0.35, -23.0], [1.5, -29.0], [Tb, -29.0]]}]
        m.clips["break"]["events"].append({"t": 0.2, "fx": "steam", "socket": "break"})


# ---- the ships ---------------------------------------------------------------------------------------
# Each is our own model of a layout of the period, from published measurements (length, beam, how many turrets and how
# many guns in each, how many funnels, the shape of the bridge), as the campaign's ships are.

def battleship(tag, fine=True, hull_hex=None):
    c = dict(cls="battleship", tag=tag, fine=fine, hull_hex=hull_hex, gun_size=11.5, gun_long=15.0, bore=0.36, funnel=(13.0, 9.0, 6.0, 0.06),
             tower_high=22.0, tower_style="plain", side_turrets=3, aircraft="stern", mainmast="pole")
    if tag == "GER":      # 251 m by 36: four turrets of two 38 cm guns, one funnel, a tower mast
        c.update(name="Battleship_GER", title="Battleship, German layout (our own model)", hull=dict(L=251.0, B=36.0, D=7.2, T=9.3, sheer=2.6, rake=9.0, counter=5.0, flare=0.55),
                 guns=[(74.0, False, 2), (56.0, True, 2), (-60.0, True, 2), (-78.0, False, 2)], gun_long=17.0, bore=0.38, funnels=[4.0], funnel=(13.5, 11.0, 7.4, 0.04),
                 tower_at=32.0, tower_high=24.0, tower_style="tall", aircraft="amidships", screws=3)
    elif tag == "USA":    # 270 m by 33: three turrets of three 16-inch guns, two funnels, a long fine bow
        c.update(name="Battleship_USA", title="Battleship, American layout (our own model)", hull=dict(L=270.0, B=33.0, D=6.6, T=10.0, sheer=5.0, rake=12.0, counter=4.0, flare=0.7, fine=1.55, full=0.72),
                 guns=[(72.0, False, 3), (52.0, True, 3), (-72.0, False, 3)], gun_long=20.0, bore=0.4, funnels=[10.0, -14.0], funnel=(12.5, 9.0, 5.6, 0.05),
                 tower_at=30.0, tower_high=26.0, tower_style="cone", side_turrets=5, aa=1.4)
    elif tag in ("JAP", "JPN"):   # 263 m by 39: three turrets of three 46 cm guns, one raked funnel, a pagoda of a bridge
        c.update(name="Battleship_JAP", title="Battleship, Japanese layout (our own model)", hull=dict(L=263.0, B=38.9, D=6.2, T=10.4, sheer=5.0, sheer_aft=1.0, rake=10.0, counter=4.0, flare=0.6, fine=1.7),
                 guns=[(64.0, False, 3), (44.0, True, 3), (-66.0, False, 3)], gun_size=12.5, gun_long=20.0, bore=0.46, funnels=[-6.0], funnel=(14.0, 10.5, 7.0, 0.24),
                 tower_at=20.0, tower_high=30.0, tower_style="pagoda", mainmast="tripod", aa=1.3)
    elif tag == "ITA":    # 238 m by 33: three turrets of three 15-inch guns, two funnels
        c.update(name="Battleship_ITA", title="Battleship, Italian layout (our own model)", hull=dict(L=238.0, B=32.8, D=6.8, T=9.6, sheer=3.2, rake=9.0, counter=4.0),
                 guns=[(62.0, False, 3), (44.0, True, 3), (-62.0, True, 3)], bore=0.38, funnels=[8.0, -10.0], funnel=(12.0, 8.6, 5.8, 0.05), tower_at=26.0,
                 tower_style="drums", stripes=True)
    elif tag in ("FRA", "VIC", "FFR"):   # 248 m by 33: both turrets forward, four 380 mm guns in each
        c.update(name="Battleship_FRA", title="Battleship, French layout (our own model)", hull=dict(L=248.0, B=33.0, D=6.8, T=9.6, sheer=3.2, rake=9.0, counter=4.0),
                 guns=[(70.0, False, 4), (48.0, True, 4)], gun_size=12.5, bore=0.38, funnels=[-22.0], funnel=(13.0, 9.5, 6.4, 0.3), tower_at=22.0, tower_high=26.0,
                 tower_style="drums", side_turrets=4)
    elif tag == "PLAIN":  # the plain battleship, no navy's own: 215 m by 30; six guns in three turrets of two; two funnels close together
        c.update(name="Battleship", title="Battleship (our own model)", hull=dict(L=215.0, B=30.0, D=6.8, T=8.8, sheer=2.0, rake=6.0, counter=4.0),
                 guns=[(60.0, False, 2), (44.0, True, 2), (-58.0, False, 2)], gun_size=11.0, bore=0.36, funnels=[8.0, -6.0], funnel=(12.0, 7.6, 5.6, 0.06), tower_at=26.0,
                 tower_high=18.0, side_turrets=2, aa=0.7)
    else:                 # Britain's own: 227 m by 31: four guns forward, two above them, four aft; two funnels; a square bridge
        c.update(name="Battleship_UK", title="Battleship, British layout (our own model)", hull=dict(L=227.0, B=31.4, D=7.4, T=9.0, sheer=1.4, rake=4.0, counter=4.5, flare=0.35),
                 guns=[(64.0, False, 4), (48.0, True, 2), (-64.0, False, 4)], gun_size=11.5, gun_long=15.0, bore=0.36, funnels=[8.0, -16.0], funnel=(12.0, 8.4, 6.0, 0.03),
                 tower_at=28.0, tower_high=20.0, tower_style="block", side_turrets=4, aircraft="amidships", mainmast="tripod")
    return capital(**c)


def cruiser(tag, fine=True, hull_hex=None):
    """A heavy cruiser: eight-inch guns in turrets on the middle line, built like a small battleship and half again as fast."""
    c = dict(cls="cruiser", tag=tag, fine=fine, hull_hex=hull_hex, gun_size=7.2, gun_long=9.6, bore=0.2, funnel=(9.5, 6.4, 4.2, 0.08), tower_high=14.0, tower_style="plain",
             side_turrets=2, aircraft="amidships", mainmast="pole", sec_size=3.4, sec_long=4.2, sec_bore=0.08, k=0.66, aa=0.67, belt=False, houses=(2.6, 2.5), aft_high=4.0)
    if tag == "GER":      # 208 m by 21.7: four turrets of two 20.3 cm guns, one big funnel, a tower mast
        c.update(name="Cruiser_GER", title="Heavy cruiser, German layout (our own model)", hull=dict(L=208.0, B=21.7, D=6.4, T=6.6, sheer=2.6, rake=9.0, counter=4.0, flare=0.6, fine=1.7, full=0.7),
                 guns=[(66.0, False, 2), (54.0, True, 2), (-52.0, True, 2), (-64.0, False, 2)], funnels=[6.0], funnel=(10.5, 9.0, 5.4, 0.05), tower_at=30.0, tower_high=17.0,
                 tower_style="tall", side_turrets=3, screws=3, tubes=3)
    elif tag == "USA":    # 186 m by 20: three turrets of three 8-inch guns, two funnels, aircraft amidships
        c.update(name="Cruiser_USA", title="Heavy cruiser, American layout (our own model)", hull=dict(L=186.0, B=20.1, D=6.6, T=6.4, sheer=3.4, rake=8.0, counter=3.5, flare=0.6, fine=1.7, full=0.7),
                 guns=[(56.0, False, 3), (44.0, True, 3), (-54.0, False, 3)], gun_size=7.8, funnels=[12.0, -8.0], funnel=(9.0, 6.0, 4.0, 0.06), tower_at=28.0, tower_high=15.0,
                 tower_style="cone", side_turrets=4, aa=1.0)
    elif tag in ("JAP", "JPN"):   # 204 m by 20.7: five turrets of two 20 cm guns, three forward; a raked double funnel
        c.update(name="Cruiser_JAP", title="Heavy cruiser, Japanese layout (our own model)", hull=dict(L=204.0, B=20.7, D=5.8, T=6.3, sheer=4.6, sheer_aft=0.6, rake=11.0, counter=4.0, flare=0.7, fine=1.6, full=0.7),
                 guns=[(72.0, False, 2), (61.0, True, 2), (50.0, False, 2), (-50.0, True, 2), (-62.0, False, 2)], funnels=[10.0, -3.0], funnel=(9.5, 8.0, 4.6, 0.3), tower_at=32.0,
                 tower_high=17.0, tower_style="pagoda", side_turrets=3, aircraft="stern", tubes=4, mainmast="tripod")
    elif tag in ("UK", "GBR", "ENG"):   # 192 m by 20.1: four turrets of two 8-inch guns, three tall funnels, a high side
        c.update(name="Cruiser_UK", title="Heavy cruiser, British layout (our own model)", hull=dict(L=192.0, B=20.1, D=8.2, T=6.2, sheer=1.2, rake=5.0, counter=4.0, flare=0.3, fine=1.8, full=0.68),
                 guns=[(60.0, False, 2), (49.0, True, 2), (-52.0, True, 2), (-63.0, False, 2)], funnels=[16.0, 4.0, -8.0], funnel=(11.0, 5.4, 3.8, 0.16), tower_at=33.0, tower_high=13.0,
                 tower_style="block", side_turrets=2, tubes=4)
    elif tag == "ITA":    # 183 m by 20.6: four turrets of two, two funnels well apart
        c.update(name="Cruiser_ITA", title="Heavy cruiser, Italian layout (our own model)", hull=dict(L=183.0, B=20.6, D=6.4, T=6.4, sheer=3.0, rake=8.0, counter=3.5, flare=0.5, fine=1.7, full=0.7),
                 guns=[(56.0, False, 2), (45.0, True, 2), (-48.0, True, 2), (-59.0, False, 2)], funnels=[10.0, -14.0], funnel=(9.5, 6.4, 4.4, 0.08), tower_at=27.0, tower_high=15.0,
                 tower_style="drums", side_turrets=3, stripes=True)
    elif tag == "FRA":    # 186.2 m by 20: four turrets of two 203 mm guns, a tall tower, one broad funnel, twin high-angle guns along her sides
        c.update(name="Cruiser_FRA", title="Heavy cruiser, French layout (our own model)", hull=dict(L=186.2, B=20.0, D=6.8, T=6.2, sheer=2.2, rake=8.0, counter=2.6, flare=0.55, fine=1.7, full=0.7),
                 guns=[(58.0, False, 2), (46.8, True, 2), (-48.6, True, 2), (-59.8, False, 2)], gun_long=9.8, bore=0.203, funnels=[11.0], funnel=(10.4, 9.2, 5.2, 0.07), tower_at=28.0,
                 tower_high=17.0, tower_style="tall", side_turrets=0, tubes=3)
    elif tag == "SOV":    # 191 m by 17.7: three turrets of three 18 cm guns, two funnels far apart, single high-angle guns round the after one
        c.update(name="Cruiser_SOV", title="Cruiser, Soviet layout (our own model)", hull=dict(L=191.0, B=17.7, D=6.2, T=6.2, sheer=3.8, rake=9.0, counter=3.5, flare=0.65, fine=1.7, full=0.7),
                 guns=[(60.0, False, 3), (48.5, True, 3), (-57.0, False, 3)], gun_size=7.4, gun_long=9.4, bore=0.18, funnels=[13.0, -13.5], funnel=(10.0, 7.2, 4.4, 0.13), tower_at=30.5,
                 tower_high=17.0, tower_style="drums", side_turrets=0, tubes=3, mainmast="tripod")
    else:                 # the plain cruiser: 180 m by 18; four turrets of two; two funnels
        c.update(name="Cruiser", title="Cruiser (our own model)", hull=dict(L=180.0, B=18.4, D=6.2, T=6.0, sheer=2.4, rake=6.0, counter=3.5, fine=1.7, full=0.68),
                 guns=[(54.0, False, 2), (43.0, True, 2), (-46.0, True, 2), (-57.0, False, 2)], funnels=[8.0, -8.0], tower_at=25.0, tower_high=12.0, side_turrets=2)
    return capital(**c)


def destroyer(tag, fine=True, hull_hex=None):
    """A destroyer: a long lean hull, guns in shields or small houses, banks of torpedo tubes, depth charges on her stern."""
    if tag == "UK":       # Britain's: the V&W convoy destroyer, a model of her own (vw_destroyer)
        return vw_destroyer(fine)
    # the plain destroyer (and Britain's): 114 m by 11, a raised forecastle, four single guns in shields, two funnels
    c = dict(name="Destroyer", title="Destroyer (our own model)", hull=dict(L=114.0, B=11.0, D=3.4, T=3.5, step_at=14.0, step=2.3, sheer=1.4, rake=4.5, counter=2.2, flare=0.5, fine=1.6, full=0.72),
             guns=[(39.0, False), (31.5, True), (-35.0, True), (-45.0, False)], barrels=1, mount="shield", size=3.0, gun_long=5.2, bore=0.12, bridge_at=22.5, bridge="open",
             funnels=[(7.0, 6.4, 4.6, 3.0), (-5.0, 6.0, 4.0, 2.8)], lean=0.1, tubes=[(-15.0, 4), (-25.5, 4)], house=(-31.0, -39.0), mast=13.0, screws=2)
    if tag == "GER":      # 123 m by 11.8: five single guns, two forward and three aft; the fore funnel the bigger, with a cap
        c.update(name="Destroyer_GER", title="Destroyer, German layout (our own model)", hull=dict(L=123.0, B=11.8, D=3.6, T=3.8, step_at=17.0, step=2.4, sheer=1.8, rake=6.0, counter=2.4, flare=0.6, fine=1.6, full=0.72),
                 guns=[(43.0, False), (35.0, True), (-28.0, True), (-37.5, True), (-49.0, False)], size=3.2, gun_long=5.8, bore=0.127, bridge_at=26.0, bridge="box",
                 funnels=[(9.0, 7.4, 5.8, 3.6), (-8.0, 6.2, 4.4, 3.0)], lean=0.06, tubes=[(0.5, 4), (-17.0, 4)], house=(-24.0, -41.0), mast=14.0)
    elif tag == "USA":    # 114.8 m by 12: a flush deck with a long sheer, five guns in closed houses, two funnels, two banks of five tubes
        c.update(name="Destroyer_USA", title="Destroyer, American layout (our own model)", hull=dict(L=114.8, B=12.0, D=4.0, T=3.8, sheer=3.4, rake=5.0, counter=2.2, flare=0.55, fine=1.6, full=0.74),
                 guns=[(38.0, False), (30.0, True), (-23.5, True), (-32.5, True), (-44.0, False)], mount="medium", size=3.5, gun_long=4.9, bore=0.127, bridge_at=21.0, bridge="box",
                 funnels=[(9.5, 6.4, 4.4, 3.0), (-5.5, 6.0, 4.2, 2.9)], lean=0.04, tubes=[(2.0, 5), (-13.0, 5)], house=(-19.5, -36.5), mast=14.0)
    elif tag in ("JAP", "JPN"):   # 118.5 m by 10.8: three houses of two guns, one forward and two aft; two raked funnels; tubes in shields
        c.update(name="Destroyer_JAP", title="Destroyer, Japanese layout (our own model)", hull=dict(L=118.5, B=10.8, D=3.3, T=3.7, step_at=19.0, step=2.3, sheer=2.4, sheer_aft=0.3, rake=7.0, counter=2.4, flare=0.7, fine=1.55, full=0.72),
                 guns=[(40.0, False), (-36.0, True), (-46.0, False)], barrels=2, mount="medium", size=3.7, gun_long=5.6, bore=0.127, bridge_at=27.0, bridge="round",
                 funnels=[(10.0, 6.6, 5.2, 3.0), (-8.0, 6.0, 4.2, 2.7)], lean=0.28, tubes=[(1.0, 4), (-19.0, 4)], house=(-31.0, -40.0), mast=13.5)
    elif tag != "PLAIN":
        c.update(name=f"Destroyer_{tag}", title=f"Destroyer ({tag} paint; our own model)")
    name, title = c["name"], c["title"]
    m = Model(name, title, "ship", livery(tag, "destroyer", hull_hex), fine)
    h = Hull(**c["hull"])
    funnels = c["funnels"]
    yard = Yard(m, h, break_x=(funnels[0][0] + funnels[-1][0]) * 0.5)
    yard.soot_at, yard.rust_at = [], []
    yard.hull("deck")
    Z0 = yard.deck(0.0)
    half = h.B * 0.5
    S, style = c["size"], c["mount"]

    # ---- the after deckhouse (the guns that fire over the others stand on it), the guns
    hx0, hx1 = c["house"]
    yard.house(hx0, hx1, half * 0.5, Z0, 2.3, r=0.7)
    fore = [g for g in c["guns"] if g[0] > 0]
    after = [g for g in c["guns"] if g[0] <= 0]
    letters = [LETTERS_FORE[i] for i in range(len(fore))] + ["WXY"[3 - len(after) + i] for i in range(len(after))]
    mains = []
    for (gx, raised), letter in zip(fore + after, letters):
        z = yard.deck(gx)
        lift = 2.3 if raised else 0.0
        if raised and gx > 0:          # the gun over the forward one stands on its own round house
            m.use(yard.half(gx))
        tn, gs = yard.turret(f"turret.{letter}", gx, z, S, c["barrels"], c["gun_long"], 0.0 if gx > 0 else 180.0, c["bore"], raised=lift, style=style, rate=15.0,
                             elev=(-8, 40) if style == "shield" else (-10, 80), rest_elev=4.0, floats=False)
        mains.append((tn, gs, gx, raised))
    for gx, raised in fore:
        if raised:
            yard.house(gx + 2.6, gx - 4.5, half * 0.42, yard.deck(gx), 2.25, r=0.7, rail=False)

    # ---- the bridge
    bx = c["bridge_at"]
    bz = yard.deck(bx)
    kind = c["bridge"]
    if kind == "open":        # a wheelhouse with an open bridge over it, the director behind
        t1 = yard.house(bx + 5.0, bx - 5.0, 3.9, bz, 2.3, r=0.8)
        t2 = yard.house(bx + 4.4, bx - 1.6, 3.2, t1, 2.2, r=0.7)
        yard.windows(bx + 4.4, 3.2, t2 - 1.35, 0.8, back=2.4)
        yard.house(bx + 4.6, bx + 3.2, 3.5, t2, 1.1, r=0.3, top="deck", rail=False)           # the windscreen of the open bridge
        yard.director("director.fore", bx - 2.6, t1, 2.0, high=2.6)
        top = t2
    elif kind == "box":       # a closed square bridge two decks high, the director on its roof
        t1 = yard.house(bx + 5.4, bx - 5.4, 4.0, bz, 2.4, r=0.8)
        t2 = yard.house(bx + 4.8, bx - 3.0, 3.4, t1, 2.4, r=0.6)
        yard.windows(bx + 4.8, 3.4, t2 - 1.4, 0.85, back=3.0)
        yard.house(bx + 6.2, bx + 4.6, 4.3, t1 + 1.0, 0.2, r=0.3, top="deck")                     # the bridge wings
        yard.director("director.fore", bx + 0.6, t2, 2.3, high=1.6)
        top = t2
    else:                     # a rounded tower bridge
        t1 = yard.house(bx + 4.0, bx - 4.6, 3.6, bz, 2.3, r=1.6)
        t2 = yard.house(bx + 3.2, bx - 3.0, 2.9, t1, 2.3, r=1.8)
        yard.windows(bx + 3.2, 2.2, t2 - 1.3, 0.8, back=1.6)
        t3 = yard.house(bx + 2.0, bx - 2.4, 2.2, t2, 1.7, r=1.4)
        yard.director("director.fore", bx - 0.2, t3, 2.1, high=1.5)
        top = t3
    head = yard.mast(bx - 4.4, t1, c["mast"], lean=0.07, tripod=1.7, yards=((0.6, 0.32), (0.8, 0.18)))
    radar(yard, "radar.fore", head.x, head.z + 0.2, 1.9, 0.9)
    for hand in (PORT, STBD):
        yard.light_gun(bx - 2.2, hand * 3.0, t1 + 0.02, 1, tub=True, facing=hand * 50.0, long=1.5)
    yard.fire_points.append((bx, 0.0, t1))

    # ---- funnels on their casings, the boats beside the first
    for i, (fx, fh, fl, fw) in enumerate(funnels):
        yard.house(fx + fl * 0.72, fx - fl * 0.72, fw * 0.85, Z0, 1.3, r=0.6, rail=False)
        yard.funnel(fx, Z0 + 1.3, fh, fl, fw, c["lean"], cap=0.16 if (tag == "GER" and i == 0) else 0.1)
        yard.fire_points.append((fx + 3.0, 0.0, Z0 + 1.3))
    fx = funnels[0][0]
    for hand in (PORT, STBD):
        yard.boat(fx - 0.5, hand * (half - 1.0), Z0 + 1.5, 7.2)
        m.use(yard.half(fx))
        for t in (-2.4, 2.4):
            m.rod((fx - 0.5 + t, hand * (half - 0.25), Z0), (fx - 0.5 + t, hand * (half - 0.8), Z0 + 2.9), 0.07, "upper", sides=4)

    # ---- torpedo tubes, the searchlight and the light guns between them
    tubes = []
    for i, (tx, n) in enumerate(c["tubes"]):
        tubes.append(yard.tubes(f"tubes.{i + 1}", tx, Z0 + 0.05, n=n, long=7.4))
        if tag in ("JAP", "JPN"):     # a shield over the tubes
            m.use(tubes[-1])
            m.house(tx + 2.4, tx - 2.2, n * 0.42 + 0.25, Z0 + 0.55, 1.45, "upper", 0.5)
    t_aft = c["tubes"][-1][0]
    px = (c["tubes"][0][0] + t_aft) * 0.5 if abs(c["tubes"][0][0] - t_aft) > 12.5 and not any(abs(f[0] - (c["tubes"][0][0] + t_aft) * 0.5) < 4.5 for f in funnels) else t_aft - 5.6
    if px > hx0 + 1.0 or px < hx0 - 30:
        plat = yard.house(px + 1.7, px - 1.7, 3.0, Z0, 2.2, r=0.5, rail=False)
        yard.searchlight(px, 0.0, plat, 0.5, (0, -1, 0.1))
        for hand in (PORT, STBD):
            yard.light_gun(px, hand * 2.0, plat + 0.02, 2, tub=False, facing=hand * 80.0, long=1.6)
    for hand in (PORT, STBD):
        yard.light_gun(hx0 - 1.6, hand * (half * 0.5 - 0.9), Z0 + 2.32, 2, tub=True, facing=hand * 110.0, long=1.7)

    # ---- the stern: depth charges on their rails and their throwers
    sx = -h.L * 0.5 + 5.2
    m.use("aft")
    for i, hand in enumerate((PORT, STBD)):
        y = hand * min(1.5, h.half_at(sx) * 0.42)
        zd = yard.deck(sx)
        m.box((sx, y, zd + 0.22), (5.2, 1.0, 0.12), "steel")
        for k in range(6):
            m.rod((sx - 2.2 + k * 0.86, y - 0.42, zd + 0.62), (sx - 2.2 + k * 0.86, y + 0.42, zd + 0.62), 0.24, "steel", sides=8 if fine else 5)
        for k in (-2.5, 2.5):
            m.rod((sx + k, y - 0.5, zd), (sx + k, y - 0.5, zd + 0.95), 0.04, "upper", sides=3)
            m.rod((sx + k, y + 0.5, zd), (sx + k, y + 0.5, zd + 0.95), 0.04, "upper", sides=3)
        m.socket(f"depth.{i + 1}", (sx - 3.0, y, zd + 0.5), (-1, 0, 0), "aft", "a depth charge rolls off the stern here")
    for hand in (PORT, STBD):
        tx_ = hx1 - 2.4
        m.use(yard.half(tx_))
        m.rod((tx_, hand * (half * 0.72), yard.deck(tx_)), (tx_, hand * (half * 0.72 + 0.5), yard.deck(tx_) + 0.9), 0.16, "steel", sides=6)
        m.socket(f"depth.thrower.{'port' if hand == PORT else 'starboard'}", (tx_, hand * (half * 0.72 + 0.5), yard.deck(tx_) + 0.9), (0, hand, 0.7), yard.half(tx_), "a thrower lobs a depth charge out abeam")

    # ---- forecastle, rails, scuttles, staffs, screws
    yard.anchor_gear(h.L * 0.455, h.L * 0.405, spread=1.3, breakwater=(fore[0][0] + S * 1.5, h.half_at(fore[0][0] + S * 1.5) * 0.8, 0.7))
    for bx_ in (h.L * 0.42, h.L * 0.2, -h.L * 0.2, -h.L * 0.45):
        for hand in (PORT, STBD):
            yard.bollards(bx_, hand * (h.half_at(bx_) - 0.5), yard.deck(bx_))
    yard.rails(-h.L * 0.485, h.L * 0.47, every=2.4)
    yard.portholes(-h.L * 0.36, h.L * 0.42, 1.25, every=2.8)
    m.use("aft")
    ex = -h.L * 0.49
    m.rod((ex, 0, yard.deck(ex)), (ex - 0.5, 0, yard.deck(ex) + 4.2), 0.05, "upper", sides=4)
    m.socket("ensign", (ex - 0.5, 0, yard.deck(ex) + 4.0), (-1, 0, 0), "aft", "the ensign flies from the staff on her stern")
    m.use("fore")
    jx = h.L * 0.49
    m.rod((jx, 0, yard.deck(jx)), (jx + 0.3, 0, yard.deck(jx) + 2.4), 0.04, "upper", sides=4)
    m.socket("jack", (jx + 0.3, 0, yard.deck(jx) + 2.4), (1, 0, 0), "fore")
    yard.wire(head, (h.frame_x(1.0) + h.rake * 0.8, 0, yard.deck(h.L * 0.49) + 0.6), 0.02)
    yard.wire(head, (ex - 0.5, 0, yard.deck(ex) + 4.2), 0.02, sag=1.5)
    yard.screws_and_rudder(screws=2, blades=3, r=1.55, rudders=1)
    yard.fire_points.append(((hx0 + hx1) * 0.5, 0.0, Z0 + 2.3))
    sockets_common(yard)
    m.weather = weather_for(yard)
    clips_for_ship(m, yard, mains, "destroyer")

    # ---- her own clips: a spread of torpedoes to either side, a pattern of depth charges
    for side, sgn in (("port", -1.0), ("starboard", 1.0)):
        tracks, events = [], []
        for i, tn in enumerate(tubes):
            n = c["tubes"][i][1]
            tracks.append({"part": tn, "turn": [[0.0, 0.0], [2.6, 90.0 * sgn], [2.6 + 0.5 * n + 1.0, 90.0 * sgn], [2.6 + 0.5 * n + 3.6, 0.0]]})
            for k in range(n):
                events.append({"t": round(2.8 + i * 0.25 + k * 0.5, 2), "fx": "torpedo_launch", "socket": f"torpedo.{tn}.{k + 1}", "cue": "torpedo_launch" if k == 0 else ""})
        long = max(tr["turn"][-1][0] for tr in tracks)
        m.clips[f"torpedoes.{side}"] = {"long": long, "loop": False, "about": f"she fires her torpedoes to {side}: the tubes train out, each fish leaves with a puff and splashes in, the tubes train back",
                                        "tracks": tracks, "events": events}
    m.clips["depth_charges"] = {"long": 6.0, "loop": False, "about": "a pattern of depth charges: two roll off the stern, the throwers fire one to each side; the sea heaves white astern some seconds after",
                                "tracks": [], "events": [{"t": 0.0, "fx": "depth_charge", "socket": "depth.1", "cue": "depth_charge_roll"}, {"t": 0.6, "fx": "depth_charge", "socket": "depth.thrower.port", "cue": "depth_charge_thrower"},
                                                         {"t": 0.6, "fx": "depth_charge", "socket": "depth.thrower.starboard"}, {"t": 1.6, "fx": "depth_charge", "socket": "depth.2"},
                                                         {"t": 5.0, "fx": "depth_charge_burst", "socket": "wake.stern", "cue": "depth_charge"}]}
    return m, yard


def carrier(tag, fine=True, hull_hex=None):
    """An aircraft carrier: a hull, a hangar the length of her, a flight deck over all, an island on the starboard side."""
    # the plain carrier (and Britain's): 230 m by 28.5; a closed bow, an armoured steel deck, the funnel in the island; two lifts
    c = dict(name="Carrier", title="Aircraft carrier (our own model)", hull=dict(L=230.0, B=28.5, D=7.0, T=8.2, sheer=1.2, rake=6.0, counter=4.5, flare=0.5, fine=1.75, full=0.7),
             hangar=9.6, deck_half=14.4, island=(0.1, 24.0), lifts=[(0.27, 0.0), (-0.24, 0.0)], lift=(13.6, 6.8), bow="closed", funnels="island", plane="5A6468", wood=False, disc=False)
    if tag == "USA":      # 247 m by 28.4; an open hangar under a wooden deck; a big island and funnel; three lifts, one on the deck's edge
        c.update(name="Carrier_USA", title="Aircraft carrier, American layout (our own model)", hull=dict(L=247.0, B=28.4, D=7.4, T=8.4, sheer=1.6, rake=7.0, counter=4.5, flare=0.55, fine=1.7, full=0.7),
                 hangar=9.2, deck_half=16.2, island=(0.08, 31.0), lifts=[(0.26, 0.0), (-0.01, 1.0), (-0.3, 0.0)], lift=(14.6, 13.4), bow="open", plane="36425A", wood=True)
    elif tag in ("JAP", "JPN"):   # 257.5 m by 29; a small island well forward; two funnels turned down over the starboard side; three lifts; the red disc on her deck
        c.update(name="Carrier_JAP", title="Aircraft carrier, Japanese layout (our own model)", hull=dict(L=257.5, B=29.0, D=7.0, T=8.6, sheer=2.0, sheer_aft=0.4, rake=9.0, counter=4.5, flare=0.6, fine=1.65, full=0.7),
                 hangar=9.6, deck_half=14.2, island=(0.2, 13.0), lifts=[(0.3, 0.0), (0.02, 0.0), (-0.3, 0.0)], lift=(13.0, 13.0), bow="open", funnels="side", plane="3E4A3C", wood=True, disc=True)
    elif tag != "PLAIN":
        c.update(name=f"Carrier_{tag}", title=f"Aircraft carrier ({tag} paint; our own model)")
    paints = livery(tag, "carrier", hull_hex)
    paints["plane"] = c["plane"]
    if c["wood"]:
        paints["flight"] = "B79E74"
    m = Model(c["name"], c["title"], "ship", paints, fine)
    h = Hull(**c["hull"])
    L, half = h.L, h.B * 0.5
    bx = -2.0
    yard = Yard(m, h, break_x=bx)
    yard.soot_at, yard.rust_at = [], []
    yard.hull("deck")
    Z0 = yard.deck(0.0)
    hz, w = c["hangar"], c["deck_half"]
    fd = Z0 + hz                 # the underside of the flight deck
    iz = fd + 0.7                # its top
    top_paint = "planks" if c["wood"] else "flight"
    closed = c["bow"] == "closed"

    # ---- the hangar, in two halves at the place she would break
    hx0, hx1 = L * 0.36, -L * 0.41
    hw = half * (0.97 if closed else 0.93)
    yard.house(hx0, bx, hw, Z0, hz, paint="hull", r=1.6, top=None, rail=False, walls=closed)
    yard.house(bx, hx1, hw, Z0, hz, paint="hull", r=1.6, top=None, rail=False, walls=closed)
    if not closed and fine:      # the open hangar's roller doors along each side
        x = hx0 - 9.0
        while x > hx1 + 8.0:
            for hand in (PORT, STBD):
                yard.on(x).box((x, hand * (hw + 0.03), Z0 + hz * 0.45), (9.6, 0.08, hz * 0.62), "door")
            x -= 13.5
    if closed:                   # her plating carried up to the flight deck at the bow
        xs = [L * 0.475 - k * (L * 0.475 - hx0 + 2.0) / 8.0 for k in range(9)]
        plan = [(x, max(h.half_at(x) * 0.93, 0.3)) for x in xs] + [(x, -max(h.half_at(x) * 0.93, 0.3)) for x in reversed(xs)]
        top = [(x + 1.2 * (k < 9 and 1 or 1), y * 1.04) for k, (x, y) in enumerate(plan)]
        m.use("fore")
        m.prism(plan, Z0 - 0.3, fd, "hull", top=top, top_paint="hull")
    else:                        # or the deck stands on pillars over an open forecastle
        m.use("fore")
        for px in (L * 0.445, L * 0.405):
            for hand in (PORT, STBD):
                yy = hand * min(h.half_at(px) * 0.7, 4.2)
                m.rod((px, yy, yard.deck(px)), (px, yy * 1.3, fd), 0.3, "upper", sides=6)
    m.use("aft")
    for px in (-L * 0.455, -L * 0.435):
        for hand in (PORT, STBD):
            yy = hand * min(h.half_at(px) * 0.6, 5.0)
            m.rod((px, yy, yard.deck(px)), (px, yy * 1.3, fd), 0.3, "upper", sides=6)

    # ---- the flight deck
    x_fore, x_aft = L * 0.478, -L * 0.492
    rf, ra = (5.0, 3.0)

    def corner(cx, cy, r, a0):
        return [(cx + math.cos(a0 + k * math.pi / 8) * r, cy + math.sin(a0 + k * math.pi / 8) * r) for k in range(5)]
    wf = w * (0.86 if tag in ("JAP", "JPN") else 0.95)      # (a little narrower at the fore end)
    fore_plan = [(bx, -w)] + [(L * 0.25, -w)] + corner(x_fore - rf, -wf + rf, rf, -math.pi / 2) + corner(x_fore - rf, wf - rf, rf, 0.0) + [(L * 0.25, w), (bx, w)]
    aft_plan = [(bx, w)] + corner(x_aft + ra, w - ra, ra, math.pi / 2) + corner(x_aft + ra, -w + ra, ra, math.pi) + [(bx, -w)]
    m.use("fore")
    m.prism(fore_plan, fd, iz, "upper", top_paint=top_paint, bottom=True)
    m.use("aft")
    m.prism(aft_plan, fd, iz, "upper", top_paint=top_paint, bottom=True)
    # the lines painted on it, the arrester wires, the round-down's stripes
    lifts = [(L * fx, side) for fx, side in c["lifts"]]
    ll, lw = c["lift"]
    x = x_fore - 12.0
    while x > x_aft + 10.0:
        if not any(abs(x - lx) < ll * 0.5 + 4.0 and side == 0.0 for lx, side in lifts) and not (c["disc"] and abs(x - L * 0.38) < 7.6 + 4.2):
            yard.on(x).box((x, 0, iz + 0.02), (6.5, 0.4, 0.03), "line")
        x -= 13.0
    for hand in (PORT, STBD):
        for a, b in ((x_fore - 8.0, bx), (bx, x_aft + 6.0)):
            yard.on((a + b) * 0.5).box(((a + b) * 0.5, hand * (w - 1.3), iz + 0.02), (a - b, 0.3, 0.03), "line")
    m.use("aft")
    for k in range(7):
        xw = -L * 0.2 - k * L * 0.03
        m.rod((xw, -w + 1.6, iz + 0.14), (xw, w - 1.6, iz + 0.14), 0.035, "steel", sides=3, smooth=False)
    if c["disc"]:
        m.use("fore")
        m.disc((L * 0.38, 0, iz + 0.03), Z, 7.6, "red", 32)
        m.use("aft")
        for k in range(6):       # the red and white stripes on her round-down
            m.box((x_aft + 3.2, (k - 2.5) * w * 0.3, iz + 0.025), (4.6, w * 0.15, 0.03), "red" if k % 2 == 0 else "white")

    # ---- the lifts: each a part that goes down to the hangar deck
    for i, (lx, side) in enumerate(lifts):
        ly = (w + lw * 0.5 - 0.6) * side
        ln = m.part(f"lift.{i + 1}", yard.half(lx), (lx, ly, iz), slide=(0, 0, -1), slide_limits=[0.0, round(hz - 0.6, 2)], kind="slide",
                    note="an aircraft lift: slides down to the hangar deck and back; the dark well under it is part of the deck")
        m.use(yard.half(lx))
        plan = Model.round_rect(lx + ll * 0.5, lx - ll * 0.5, ly - lw * 0.5, ly + lw * 0.5, 0.5, 2)
        if side == 0.0:
            m.add([Vector((px, py, iz + 0.012)) for px, py in plan], [tuple(range(len(plan)))], "black", False, lambda q: Z)
        else:                    # a lift on the deck's edge hangs outside the ship: its guides down her side
            for dx in (-ll * 0.4, ll * 0.4):
                m.box((lx + dx, hw * side + 0.3 * side, Z0 + hz * 0.5), (0.5, 0.5, hz), "upper")
        m.use(ln)
        m.prism(plan, iz - 0.3, iz + 0.035, "upper", top_paint=top_paint, bottom=True)
        if fine:
            for dx in (-0.5, 0.5):
                m.box((lx + dx * (ll - 0.2), ly, iz + 0.045), (0.14, lw - 0.6, 0.02), "seam")
            for dy in (-0.5, 0.5):
                m.box((lx, ly + dy * (lw - 0.2), iz + 0.045), (ll - 0.6, 0.14, 0.02), "seam")
        m.socket(f"lift.{i + 1}", (lx, ly, iz + 0.1), (0, 0, 1), ln, "an aircraft comes up here")

    # ---- the island
    ix, il = L * c["island"][0], c["island"][1]
    yc = STBD * (w - 2.6)
    if tag == "USA":
        # The tall American island. (The art director, 10:34 UTC on 18 November 2026: the first, 8 m to its bridge
        # roof with a 12 m funnel, was "a long low box with a squat funnel ... it reads like a Japanese island". The
        # historian's sizes, for a 266 m ship, his own reckoning from plans and photographs, shapes surer than
        # metres: four bridge levels to 11 or 12 m over the deck with a director box on top to 15 m; one stout mast
        # between bridge and funnel to 30 m, the big square air-search aerial on a platform, a homing beacon at
        # its head; a big flat-sided upright funnel in the after half, 12 to 14 m long, 6 wide, its top at 18 to
        # 20 m; a second director at the after end and a smaller aerial on a pole by the funnel; and on the flight
        # deck two twin gun houses before the island and two abaft it, the inner of each pair firing over the
        # outer: the surest sign of an American carrier.)
        k = L / 266.0
        il = 40.0 * k
        x_f, x_a = ix + il * 0.5, ix - il * 0.5
        yc = STBD * (w - 3.0)                                     # (the middle of its foot; its outboard wall stands at the deck's edge)
        yu = yc + STBD * 0.7                                      # (its upper levels are wider and overhang outboard)
        t1 = yard.house(x_f, x_a, 2.8, iz, 3.0, r=1.0, y=yc, rail=False)
        t2 = yard.house(x_f - 4.2, x_f - 16.5, 3.5, t1, 2.7, r=1.0, y=yu, rail=False)
        t3 = yard.house(x_f - 5.0, x_f - 15.8, 3.5, t2, 2.6, r=1.0, y=yu)
        yard.windows(x_f - 5.0, 3.5, t3 - 1.5, 0.9, y=yu, back=4.0)
        t4 = yard.house(x_f - 6.4, x_f - 14.6, 3.0, t3, 2.5, r=0.9, y=yu)
        yard.windows(x_f - 6.4, 3.0, t4 - 1.45, 0.9, y=yu, back=3.2)
        yard.light_gun(x_f - 2.0, yc, t1 + 0.02, 4, tub=True, facing=0.0, long=2.0)      # the four-barrelled guns before her bridge
        for name_, dx_, dz_ in (("director.fore", x_f - 9.6, t4), ("director.aft", x_a + 2.7, None)):
            if dz_ is None:                                       # (the after one on a house of its own at the island's end)
                dz_ = yard.house(x_a + 4.9, x_a + 0.5, 2.3, t1, 4.0, r=0.9, y=yc, rail=False)
            dy_ = yu if name_ == "director.fore" else yc
            yard.on(dx_).lathe((dx_, dy_, dz_), Z, [(0.0, 1.45), (0.5, 1.3)], "upper", 14 if fine else 8)
            yard.director(name_, dx_, dz_ + 0.5, 4.0, y=dy_, r=1.25, high=1.6, bearing=0.0 if name_ == "director.fore" else 180.0)
            radar(yard, "radar." + name_.split(".")[1], dx_, dz_ + 0.5 + 1.6 + 0.3, 1.7, 1.0, y=dy_, parent=name_, spin=False)
        mx = x_f - 18.0
        head = yard.mast(mx, t1, 25.0, lean=0.015, tripod=2.3, yards=((0.84, 0.1),), top=(0.965, 0.38), y=yc)
        m_ = yard.on(mx)
        m_.box((mx + 1.6, yc, t1 + 17.6), (4.6, 2.4, 0.14), "upper")                     # the platform her big aerial stands on, and its brace
        m_.rod((mx + 0.2, yc, t1 + 14.6), (mx + 3.4, yc, t1 + 17.5), 0.1, "upper", sides=5)
        radar(yard, "radar.air", mx + 2.9, t1 + 17.7, 4.6, 4.3, y=yc)
        fl = 13.0 * k
        fxn = x_a + 5.6 + fl * 0.5
        yard.funnel(fxn, t1, 17.5 - 3.0, fl, 5.4, 0.0, cap=0.06, y=yc, flat=True)
        yard.fire_points.append((fxn + 7.5, yc, t1))
        if fine:
            # A wall this size left bare reads as a slab, and a working funnel shows its work (the art director,
            # 11:00 UTC on 18 November 2026): its plates' seams; a railed gallery round its sides and after end two
            # thirds of the way up; a railed searchlight platform on each side; a ladder up each side to the gallery
            # and another from there to the top. (Its soot and its steam pipes are the funnel's own: `Yard.funnel`.)
            m_ = yard.on(fxn)
            fa, ff, fr = fxn - fl * 0.5, fxn + fl * 0.5, 5.4 * 0.3
            plating(m_, Model.round_rect(ff, fa, yc - 2.7, yc + 2.7, fr, 3), t1 + 0.1, t1 + 13.4, [t1 + 2.9, t1 + 5.8, t1 + 8.7, t1 + 11.6], every=2.4, pitch=99.0)
            zg, gw = t1 + 9.7, 0.85                               # the gallery: how high, how wide
            gf = ff - 1.3                                         # (it stops short of her fore face, where the mast's legs stand)

            def round_aft(out):                                   # the gallery's plan so far out from her wall, from its fore end to starboard round her after end
                pts = [(gf, yc - 2.7 - out)]
                for cy_, a0 in ((yc - 2.7 + fr, -0.5), (yc + 2.7 - fr, -1.0)):
                    for i_ in range(5):
                        a_ = (a0 - 0.5 * i_ / 4.0) * math.pi
                        pts.append((fa + fr + math.cos(a_) * (fr + out), cy_ + math.sin(a_) * (fr + out)))
                return pts + [(gf, yc + 2.7 + out)]
            m_.prism(round_aft(gw), zg - 0.09, zg, "upper", top_paint="deck", bottom=True)
            edge = [Vector((px_, py_, zg)) for px_, py_ in round_aft(gw - 0.06)]
            railing(m_, [Vector((gf - 0.06, yc - 2.7, zg))] + [q_ - X * 0.06 if n_ in (0, len(edge) - 1) else q_ for n_, q_ in enumerate(edge)] + [Vector((gf - 0.06, yc + 2.7, zg))])
            under = list(zip(round_aft(0.0), round_aft(gw - 0.1)))                                  # the brackets under it
            for hand in (PORT, STBD):
                under += [((bx_, yc + hand * 2.7), (bx_, yc + hand * (2.7 + gw - 0.1))) for bx_ in (lerp(gf, fa + fr, 0.33), lerp(gf, fa + fr, 0.67))]
            for n_, ((px_, py_), (qx_, qy_)) in enumerate(under):
                if n_ not in (2, 4, 7, 9):
                    m_.rod((px_, py_, zg - 1.0), (qx_, qy_, zg - 0.07), 0.05, "upper", sides=4)
            for hand in (PORT, STBD):
                py_ = yc + hand * (2.7 + 0.85)
                sx_, sz_ = fxn + 2.4, t1 + 5.6
                m_.box((sx_, py_, sz_), (3.4, 1.7, 0.1), "upper")
                for dx_ in (-1.4, 0.0, 1.4):
                    m_.rod((sx_ + dx_, yc + hand * 2.7, sz_ - 1.2), (sx_ + dx_, py_ + hand * 0.7, sz_ - 0.05), 0.06, "upper", sides=4)
                yard.searchlight(sx_, py_, sz_ + 0.05, 0.5, (0.3, hand, 0.1))
                railing(m_, [Vector((sx_ + dx_, yc + hand * (2.7 + out_), sz_ + 0.05)) for dx_, out_ in ((1.64, 0.0), (1.64, 1.64), (-1.64, 1.64), (-1.64, 0.0))], every=1.2)
                wall = Vector((0.0, yc + hand * 2.7, 0.0))
                ladder(m_, wall + X * (fa + fr + 1.0) + Z * t1, zg + 1.0, (0, hand, 0))
                ladder(m_, wall + X * (fxn - 0.6) + Z * zg, t1 + 13.5, (0, hand, 0))
        px_ = x_a + 5.0                                           # the smaller aerial on its pole, at the funnel's after end
        yard.on(px_).rod((px_, yc, t1 + 4.0), (px_, yc, t1 + 15.4), 0.17, "upper", rb=0.1, sides=7 if fine else 5)
        radar(yard, "radar.air.2", px_, t1 + 15.4, 2.8, 1.3, y=yc)
        # her twin gun houses on the flight deck, two before the island and two abaft it; the inner of each pair
        # stands on a round base and fires over the outer
        for n_, (gx_, up_, bearing_) in enumerate(((x_f + 11.4, 0.01, 0.0), (x_f + 4.6, 2.8, 0.0), (x_a - 4.6, 2.8, 180.0), (x_a - 11.4, 0.01, 180.0))):
            if up_ > 1.0:     # (the inner ones stand on a deckhouse of their own, hard against the island's end)
                yard.house(gx_ + 3.1, gx_ - 3.1, 2.35, iz, up_, r=1.1, y=yc, rail=False)
            yard.turret(f"sec.S{n_ + 1}", gx_, iz, 4.2, 2, 4.4, bearing_, 0.11, raised=up_, y=yc, style="house", rate=15.0, elev=(-5, 80), rest_elev=6.0,
                        limits=(-140, 140), floats=False)
    else:
        t1 = yard.house(ix + il * 0.5, ix - il * 0.5, 2.4, iz, 3.2, r=1.0, y=yc, rail=False)
        t2 = yard.house(ix + il * 0.5 - 0.8, ix + il * 0.5 - min(9.0, il * 0.6), 2.2, t1, 2.6, r=0.9, y=yc, rail=False)
        yard.windows(ix + il * 0.5 - 0.8, 2.2, t2 - 1.45, 0.9, y=yc, back=3.0)
        t3 = yard.house(ix + il * 0.5 - 1.8, ix + il * 0.5 - min(7.4, il * 0.5), 1.8, t2, 2.2, r=0.8, y=yc, rail=False)
        yard.windows(ix + il * 0.5 - 1.8, 1.8, t3 - 1.35, 0.8, y=yc, back=2.4)
        yard.director("director.fore", ix + il * 0.5 - min(4.6, il * 0.3), t3, 2.2, y=yc)
        mx = ix + il * 0.5 - min(10.0, il * 0.66)
        head = yard.mast(mx, t1, 15.0, lean=0.03, tripod=1.5, yards=((0.6, 0.24), (0.8, 0.14)), y=yc)
        radar(yard, "radar.air", head.x, head.z + 0.2, 4.2, 1.8, y=yc)
        if c["funnels"] == "island":
            fl = il * 0.36
            fxn = ix - il * 0.5 + fl * 0.5 + 1.2
            yard.funnel(fxn, t1, 7.4, fl, 3.9, 0.06, y=yc)
            yard.fire_points.append((fxn + 4.0, yc, t1))
        else:                        # the boiler smoke is led out and down over the starboard side, abaft the island
            for k, fx_ in enumerate((-L * 0.02, -L * 0.075)):
                m.use(yard.half(fx_))
                a, b, e = Vector((fx_, STBD * (hw - 1.0), fd - 2.4)), Vector((fx_ - 0.5, STBD * (hw + 3.2), fd - 2.6)), Vector((fx_ - 1.6, STBD * (hw + 5.0), fd - 5.4))
                m.rod(a, b, 1.75, "upper", sides=12 if fine else 6)
                m.rod(b, e, 1.7, "upper", rb=1.55, sides=12 if fine else 6)
                m.ball(b, (1.74, 1.74, 1.74), "upper", 10, 6)
                d = (e - b).normalized()
                m.disc(e + d * 0.02, d, 1.35, "black", 12)
                m.socket(f"funnel.{k + 1}", e + d * 0.6, d, yard.half(fx_), "a funnel's mouth, turned down over the side: her smoke rolls out and aft along the water")
                yard.soot_at.append((e.x, e.y, e.z + 2.0, 6.0))
            yard.fire_points.append((ix, yc, t1))
        for dx in (il * 0.5 + 3.0, -il * 0.5 - 3.0):
            yard.light_gun(ix + dx, yc, iz + 0.02, 4, tub=True, facing=-70.0 if dx > 0 else -110.0, long=2.0)

    # ---- the guns: galleries of light guns under the deck's edge, heavier pairs at her four corners
    k = 0
    for gx in (L * 0.3, L * 0.19, -L * 0.1, -L * 0.22, -L * 0.34):
        for hand in (PORT, STBD):
            if hand == STBD and c["funnels"] == "side" and -L * 0.11 < gx < L * 0.02:
                continue
            if any(side * hand > 0 and abs(gx - lx) < ll * 0.5 + 5.0 for lx, side in lifts):
                continue
            yg = hand * (w + 1.1)
            mm = yard.on(gx)
            mm.box((gx, yg, fd - 0.75), (9.0, 2.6, 0.24), "upper")
            for dx in (-3.6, 3.6):
                mm.rod((gx + dx, hand * hw, fd - 3.2), (gx + dx, yg + hand * 0.9, fd - 0.85), 0.12, "upper", sides=4)
            for dx in (-2.4, 2.4):
                yard.light_gun(gx + dx, yg, fd - 0.62, 2, tub=False, facing=hand * 90.0, long=1.8)
    for i, gx in enumerate((L * 0.37, -L * 0.4)):
        for hand in (PORT, STBD):
            if tag == "USA" and hand == STBD:                 # (hers to starboard are the four gun houses on her flight deck)
                continue
            yg = hand * (hw + 0.6)
            zg = fd - 3.4
            mm = yard.on(gx)
            mm.lathe((gx, yg, zg - 2.6), Z, [(0.0, 0.6), (1.6, 2.5), (2.6, 2.7)], "hull", 12 if fine else 6)
            yard.turret(f"sec.{'P' if hand == PORT else 'S'}{i + 1}", gx, zg, 3.6, 2, 4.6, 0.0 if gx > 0 else 180.0, 0.11, y=yg, style="medium", rate=15.0, elev=(-5, 80), rest_elev=8.0,
                        limits=(-150, 30) if (hand == PORT) == (gx > 0) else (-30, 150), floats=False)

    # ---- boats under the overhang, forecastle and quarterdeck, the aircraft ranged aft
    for hand in (PORT, STBD):
        yard.boat(-L * 0.445, hand * min(h.half_at(-L * 0.445) * 0.5, 4.0), yard.deck(-L * 0.445) + 0.5, 8.5)
    yard.anchor_gear(L * 0.455, L * 0.41, spread=2.0)
    for bx_ in (L * 0.43, -L * 0.455):
        for hand in (PORT, STBD):
            yard.bollards(bx_, hand * (h.half_at(bx_) - 0.8), yard.deck(bx_))
    yard.rails(hx0 + 1.5, L * 0.47)
    yard.rails(-L * 0.485, hx1 - 1.5)
    yard.portholes(-L * 0.4, L * 0.42, 2.0, every=3.4)
    yard.portholes(-L * 0.36, L * 0.4, 4.4, every=3.4)
    # the aircraft ranged aft are models of their own (deckpark.py): which one she wears, by the month, is in her file,
    # and it stands at this part's pivot, the deck under its foremost row
    m.part("deckpark", "aft", (-L * 0.26, 0, iz), kind="fixed",
           note="where her aircraft are ranged: the range named in `deck_park` stands at this pivot (its x forward) and rides with this part")
    m.info.setdefault("file", {})["deck_park"] = ([{"model": "DeckPark_CarrierFighter"}, {"from": "1943-01", "model": "DeckPark_Hellcat"}] if tag == "USA"
                                                  else [{"model": "DeckPark_Zero"}] if tag in ("JAP", "JPN") else [{"model": "DeckPark_CarrierFighter"}])
    m.socket("launch", (L * 0.42, 0, iz + 1.5), (1, 0, 0), "fore", "an aircraft leaves the deck here, climbing ahead")
    m.socket("land", (-L * 0.43, 0, iz + 2.5), (-1, 0, 0.1), "aft", "an aircraft comes in over the stern here")
    m.socket("ensign", (head.x - 1.0, yc, head.z - 3.0), (-1, 0, 0), yard.half(head.x), "the battle ensign flies from the island's mast")
    yard.screws_and_rudder(screws=4, r=2.3, rudders=1)
    yard.fire_points += [(L * 0.2, 0.0, iz), (-L * 0.08, 0.0, iz), (-L * 0.27, 0.0, iz)]
    sockets_common(yard)
    m.weather = weather_for(yard)
    clips_for_ship(m, yard, [], "carrier")
    for i in range(len(lifts)):
        down = round(hz - 0.6, 2)
        m.clips[f"lift.{i + 1}"] = {"long": 16.0, "loop": False, "about": "a lift goes down to the hangar, waits for an aircraft, and comes up with it",
                                   "tracks": [{"part": f"lift.{i + 1}", "slide": [[0.0, 0.0], [5.0, down], [10.0, down], [15.0, 0.0], [16.0, 0.0]]}],
                                   "events": [{"t": 0.0, "fx": "", "socket": f"lift.{i + 1}", "cue": "lift_motor"}]}
    return m, yard


def _outward(line):
    """The points of an open line of (x, y), and at each the level way out from the middle of what it goes round."""
    pts = [Vector((q[0], q[1], 0.0)) for q in line]
    mid = sum(pts, Vector()) / len(pts)
    outs = []
    for i, q in enumerate(pts):
        along = pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]
        n = Vector((along.y, -along.x, 0.0)).normalized()
        outs.append(n if n.dot(q - mid) > 0 else -n)
    return pts, outs, mid


def bulwark(m, line, z0, z1, thick, paint, lip=0.0):
    """A thin wall standing along an open line of (x, y) points, with an outside, an inside and a top: the screen round
    an open bridge. `lip` turns the top of its outer face outward (the wind deflector round a submarine's bridge)."""
    pts, outs, mid = _outward(line)
    n = len(pts)
    lo = [q + Z * z0 for q in pts]
    hi = [q + Z * (z1 - (0.2 if lip else 0.0)) for q in pts]
    top = [q + o * lip + Z * z1 for q, o in zip(pts, outs)]
    in_hi = [q - o * thick + Z * z1 for q, o in zip(pts, outs)]
    in_lo = [q - o * thick + Z * z0 for q, o in zip(pts, outs)]

    def band(a, b, way):
        m.add(a + b, [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)], paint, True, way)
    band(lo, hi, lambda q: Vector((q.x - mid.x, q.y - mid.y, 0.0)))
    if lip:
        band(hi, top, lambda q: Vector((q.x - mid.x, q.y - mid.y, 0.0)))
    band(top, in_hi, lambda q: Z)
    band(in_hi, in_lo, lambda q: Vector((mid.x - q.x, mid.y - q.y, 0.0)))
    for i in (0, n - 1):                                     # (its two ends)
        along = (pts[1] - pts[0]) if i == 0 else (pts[-2] - pts[-1])
        m.add([lo[i], hi[i], top[i], in_hi[i], in_lo[i]], [(0, 1, 2, 3, 4)], paint, False, lambda q, w=-along: w)


def ledge(m, line, z, reach, paint, thick=0.05):
    """A narrow shelf standing out from a wall along an open line of (x, y) points, its upper face sloping down and out,
    dying away into the wall at each end: the spray deflector half way up a submarine's tower."""
    pts, outs, mid = _outward(line)
    n = len(pts)
    far = [reach * (0.02 if i in (0, n - 1) else 1.0) for i in range(n)]
    root_hi = [q + Z * (z + thick + r_ * 0.35) for q, r_ in zip(pts, far)]
    edge = [q + o * r_ + Z * z for q, o, r_ in zip(pts, outs, far)]
    edge_lo = [q + o * r_ + Z * (z - thick * 0.5) for q, o, r_ in zip(pts, outs, far)]
    root_lo = [q + Z * (z - thick - r_ * 0.2) for q, r_ in zip(pts, far)]
    for a, b, way in ((root_hi, edge, Z), (edge, edge_lo, None), (edge_lo, root_lo, -Z)):
        m.add(a + b, [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)], paint, way is not None,
              (lambda q, w=way: w) if way is not None else (lambda q: Vector((q.x - mid.x, q.y - mid.y, 0.0))))
    for i in (0, n - 1):
        along = (pts[1] - pts[0]) if i == 0 else (pts[-2] - pts[-1])
        m.add([root_hi[i], edge[i], edge_lo[i], root_lo[i]], [(0, 1, 2, 3)], paint, False, lambda q, w=-along: w)


def slot(m, at, facing, long, high, paint="black", lift=0.02, arch=False):
    """A free-flooding hole in a submarine's casing, lying flat on her side: a slot with round ends along her length,
    or (`arch`) the upper half of a round hole, its flat side down."""
    n = Vector(facing).normalized()
    t = Z.cross(n).normalized()                              # (level, along the skin: it serves on a wall that faces ahead too)
    u = n.cross(t)
    if u.z < 0:
        u = -u
    c = Vector(at) + n * lift
    if arch:
        ring = [t * (math.cos(math.pi * i / 8.0) * long * 0.5) + u * (math.sin(math.pi * i / 8.0) * high) for i in range(9)]
        hub = c + u * (high * 0.35)
    else:
        a, r = (long - high) * 0.5, high * 0.5
        ring = ([t * (a + r * math.cos(math.radians(d))) + u * (r * math.sin(math.radians(d))) for d in (-90, -54, -18, 18, 54, 90)]
                + [t * (-a + r * math.cos(math.radians(d))) + u * (r * math.sin(math.radians(d))) for d in (90, 126, 162, 198, 234, 270)])
        hub = c
    k = len(ring)
    m.add([c + q for q in ring] + [hub], [(i, (i + 1) % k, k) for i in range(k if not arch else k - 1)] + ([(k - 1, 0, k)] if arch else []), paint, False, lambda q: n)


def walk(plan):
    """A closed plan of (x, y) points as a path to walk: its length, and a function of the distance gone along it that
    gives the place and the level way out from it there."""
    pts = [Vector((q[0], q[1], 0.0)) for q in plan]
    count = len(pts)
    mid = sum(pts, Vector()) / count
    legs = [(pts[(i + 1) % count] - pts[i]).length for i in range(count)]
    total = sum(legs)

    def at(s):
        s %= total
        for i in range(count):
            if s <= legs[i] or i == count - 1:
                a, b = pts[i], pts[(i + 1) % count]
                q = a + (b - a) * (s / max(legs[i], 1e-9))
                out = Vector(((b - a).y, -(b - a).x, 0.0))
                if out.length < 1e-9:
                    out = q - mid
                out.normalize()
                return q, (out if out.dot(q - mid) > 0 else -out)
            s -= legs[i]
    return total, at


def plating(m, plan, z0, z1, belts, every=1.3, pitch=0.14, stud=0.015, skip=(), rake=None, on_plan=False):
    """A wall of plates: seams round it at the heights `belts`, upright seams every so far along it, and a row of
    rivets beside each. `skip`: lengths (x from, x to) of the wall left bare (a door). `rake`: f(x, z) -> how far the
    wall's face stands forward of its plan there (less than nothing where its front rakes back: a British tower's).
    `on_plan`: the seams round it have a point at every point of the plan (a wall whose round front is drawn in flat
    facets: a seam laid on even steps cut across them, dipped under the facets and showed as a dashed line)."""
    total, at = walk(plan)
    rk = rake or (lambda x_, z_: 0.0)

    def rivet(q, out, z):
        if any(a <= q.x <= b for a, b in skip):
            return
        side = Z.cross(out)
        c = q + Z * z + out * 0.006 + X * rk(q.x, z)
        m.add([c - side * stud, c - Z * stud, c + side * stud, c + Z * stud], [(0, 1, 2, 3)], "seam", False, lambda w, o=out: o)
    steps = max(8, int(total / 0.3))
    ring = [at(total * i / steps) for i in range(steps + 1)]
    if on_plan:
        marks_, s_ = [], 0.0
        for i in range(len(plan)):
            a_, b_ = Vector((plan[i][0], plan[i][1], 0.0)), Vector((plan[(i + 1) % len(plan)][0], plan[(i + 1) % len(plan)][1], 0.0))
            leg_ = (b_ - a_).length
            k_ = max(1, int(math.ceil(leg_ / 0.3)))
            marks_ += [s_ + leg_ * j / k_ for j in range(k_)]
            s_ += leg_
        ring = []
        for s_ in marks_ + [total]:
            q, o1 = at(s_)
            o2 = at(s_ + 1e-4)[1]
            ring.append((q, (o1 + o2).normalized()))
    for z in belts:
        m.strip([q + Z * z + X * rk(q.x, z) for q, _ in ring], [o for _, o in ring], 0.011, "seam", 0.006)
        for i in range(int(total / pitch)):
            q, out = at(i * pitch)
            rivet(q, out, z + 0.045)
            rivet(q, out, z - 0.045)
    for i in range(int(total / every)):
        q, out = at((i + 0.5) * total / int(total / every))
        if any(a <= q.x <= b for a, b in skip):
            continue
        m.strip([q + Z * z0 + X * rk(q.x, z0), q + Z * z1 + X * rk(q.x, z1)], [out, out], 0.011, "seam", 0.006)
        side = Z.cross(out)
        z = z0 + pitch * 0.5
        while z < z1:
            if all(abs(z - b) > 0.07 for b in belts):
                rivet(q + side * 0.045, out, z)
            z += pitch


def railing(m, pts, high=1.0, every=1.6, paint="upper"):
    """A guard rail along a row of points at a platform's edge: stanchions, a top rail and one at knee height."""
    pts = [Vector(p) for p in pts]
    for a, b in zip(pts, pts[1:]):
        steps = max(1, round((b - a).length / every))
        for j in range(steps):
            p, q = a + (b - a) * (j / steps), a + (b - a) * ((j + 1) / steps)
            m.rod(p - Z * 0.03, p + Z * high, 0.03, paint, sides=3, caps=(False, True), smooth=False)
            for hz in (high, high * 0.55):
                m.rod(p + Z * hz, q + Z * hz, 0.018, "rope", sides=3, caps=(False, False), smooth=False)
    m.rod(pts[-1] - Z * 0.03, pts[-1] + Z * high, 0.03, paint, sides=3, caps=(False, True), smooth=False)


def ladder(m, foot, top, out, wide=0.42, off=0.13, every=0.32, paint="upper"):
    """A ladder up a wall from `foot` (a point on the wall) to the height `top`; `out` is the way the wall faces. Its
    two rails stand a hand's breadth off the wall, held to it every few metres."""
    foot, out = Vector(foot), Vector(out).normalized()
    side = Z.cross(out)
    a, b = foot + out * off - side * (wide * 0.5), foot + out * off + side * (wide * 0.5)
    high = top - foot.z
    for p in (a, b):
        m.rod(p - Z * 0.03, p + Z * high, 0.024, paint, sides=3, caps=(False, True), smooth=False)
    for i in range(1, int(high / every) + 1):
        m.rod(a + Z * (i * every - 0.12), b + Z * (i * every - 0.12), 0.015, paint, sides=3, caps=(False, False), smooth=False)
    holds = max(2, int(high / 2.6) + 1)
    for i in range(holds):
        z = 0.4 + (high - 0.8) * i / (holds - 1)
        m.box(foot + Z * z + out * (off * 0.5 - 0.02), (wide + 0.06 if abs(out.y) > 0.5 else off + 0.04, off + 0.04 if abs(out.y) > 0.5 else wide + 0.06, 0.05), paint)


def hoop(m, mid, axis, r, thick, paint, sides=12):
    """A ring of thin rod: a direction-finding loop."""
    axis = Vector(axis).normalized()
    a = axis.cross(Z)
    if a.length < 1e-6:
        a = axis.cross(X)
    a.normalize()
    b = a.cross(axis)
    pts = [Vector(mid) + (a * math.cos(2 * math.pi * i / sides) + b * math.sin(2 * math.pi * i / sides)) * r for i in range(sides)]
    for i in range(sides):
        m.rod(pts[i], pts[(i + 1) % sides], thick, paint, sides=4, caps=(False, False))


def _pchip(table, t):
    """A smooth curve through a table of (t, value) sorted by t that never overshoots it (a monotone cubic); level beyond its ends."""
    n = len(table)
    if t <= table[0][0]:
        return table[0][1]
    if t >= table[-1][0]:
        return table[-1][1]
    i = min(bisect.bisect_right([p[0] for p in table], t) - 1, n - 2)

    def sec(k):
        return (table[k + 1][1] - table[k][1]) / (table[k + 1][0] - table[k][0])

    def slope(k):
        if k == 0:
            return sec(0)
        if k == n - 1:
            return sec(n - 2)
        a, b = sec(k - 1), sec(k)
        return 0.0 if a * b <= 0.0 else 2.0 / (1.0 / a + 1.0 / b)
    (t0, v0), (t1, v1) = table[i], table[i + 1]
    w = t1 - t0
    s = (t - t0) / w
    m0, m1 = slope(i) * w, slope(i + 1) * w
    return (2 * s ** 3 - 3 * s * s + 1) * v0 + (s ** 3 - 2 * s * s + s) * m0 + (-2 * s ** 3 + 3 * s * s) * v1 + (s ** 3 - s * s) * m1


class TBoatHull(Hull):
    """The hull of Britain's T class (the historian's measurements, 2026-11-24). A casing 2.8 m wide stands on saddle
    tanks that give her 8.1 m at the waterline amidships, so her side has a definite shoulder there (the tanks' sides
    stand to 0.45 m and round over into the casing's foot), not the round of the plain boat; the casing climbs from
    1.9 m to 3.35 m at her stem head and falls to 1.4 m at her stern. Her bow is the class's own mark. Group 1 (the
    default): blunt and swollen at the waterline round her two external tubes, a near-upright stem above, and a
    knuckle where the two meet; Group 3: a fine stem, the tubes set back in cheeks of their own (`submarine`).

    Her frames crowd toward each end (`frame_x` is not a straight line in u), so the round of her bow and of her stern
    is smooth, and the frames there lean with the line of her stem and of her stern."""

    ZH = 3.4                     # (the height her stem's line is drawn to: just over her stem head)
    BOOT = 0.4                   # (the top of her boot topping)
    SH0 = 0.45                   # (her saddle tanks' sides stand to here, then round over into the casing's foot...)
    SH_SHARE = 0.493             # (...which they meet at the row of points this share of her side above the boot)
    # (Group 1: the nose of her bulb, round the external tubes just over the waterline, is her most forward point; a
    #  knuckle at 0.95 m, and above it the stem stands 0.45 m back and rises near upright to her stem head: the review of
    #  2026-11-24, when a stem head that overhung the waterline read as a trawler's slab bow)
    STEM = {1: ((-4.2, 35.6), (-3.0, 38.7), (-1.8, 40.4), (-0.8, 41.35), (0.0, 41.78), (0.35, 41.9), (0.62, 41.84), (0.95, 41.45), (1.3, 41.36), (3.4, 41.42)),
            3: ((-4.2, 35.6), (-3.65, 37.2), (-3.3, 38.3), (-2.8, 39.3), (-2.1, 40.05), (-1.3, 40.6), (-0.6, 40.95), (0.0, 41.2), (0.6, 41.35), (3.4, 41.9))}
    # half breadths by the share of her length from the stem: the casing at its top, the waterline without the
    # saddle tanks, the pressure hull below; and her depth
    # (the casing narrows to a point at her stem head, so the jumping wire's post stands on a point and only her bulb is
    #  broad: a casing 3 m wide to the stem read as the blunt end of a barge)
    HC = {1: ((0.0, 0.35), (0.04, 0.8), (0.1, 1.3), (0.2, 1.44), (0.3, 1.4), (0.72, 1.4), (0.8, 1.3), (0.88, 1.1), (0.94, 0.84), (0.98, 0.62), (1.0, 0.55)),
          3: ((0.0, 0.3), (0.03, 0.78), (0.08, 1.35), (0.2, 1.44), (0.3, 1.4), (0.72, 1.4), (0.8, 1.3), (0.88, 1.1), (0.94, 0.84), (0.98, 0.62), (1.0, 0.55))}
    HW = {1: ((0.0, 1.55), (0.025, 1.66), (0.06, 1.6), (0.12, 1.62), (0.2, 1.68), (0.3, 1.72), (0.7, 1.72), (0.78, 1.68), (0.85, 1.5), (0.9, 1.26), (0.94, 0.98),
              (0.97, 0.74), (1.0, 0.5)),
          3: ((0.0, 1.15), (0.03, 1.2), (0.06, 1.38), (0.12, 1.6), (0.2, 1.68), (0.3, 1.72), (0.7, 1.72), (0.78, 1.68), (0.85, 1.5), (0.9, 1.26), (0.94, 0.98),
              (0.97, 0.74), (1.0, 0.5))}
    HP = ((0.0, 1.1), (0.04, 1.4), (0.09, 2.0), (0.16, 2.45), (0.8, 2.45), (0.88, 2.0), (0.94, 1.3), (1.0, 0.6))
    KEEL = ((0.0, 3.9), (0.08, 3.95), (0.3, 4.4), (0.5, 4.5), (0.8, 4.5), (0.86, 4.35), (0.9, 4.0), (0.95, 3.4), (0.98, 3.0), (1.0, 2.8))

    def __init__(self, group=1, **kw):
        self.group = 1 if group == 1 else 3
        self.stem = self.STEM[self.group]
        kw["rake"] = kw["L"] * 0.5 - _pchip(self.stem, 0.0)
        super().__init__(**kw)
        self.x_stem = self.x_aft + self.Lwl
        n = 3000
        xs = [self.x_aft + self.Lwl * i / n for i in range(n + 1)]
        wt = [1.0 + 2.5 * math.exp(-((self.x_stem - x) / 2.4) ** 2) + 1.3 * math.exp(-((x - self.x_aft) / 2.6) ** 2) for x in xs]
        cum = [0.0]
        for i in range(n):
            cum.append(cum[-1] + 0.5 * (wt[i] + wt[i + 1]))
        self._xs, self._us = xs, [-1.0 + 2.0 * c_ / cum[-1] for c_ in cum]
        # the plating's seams along her sides (`Yard.hull`): one along the round of her saddle tanks, one along her
        # casing between its two rows of holes (clear of both: the casing is 1.9 m high amidships)
        self.seams = ((0.36, self.u_of(-38.5), self.u_of(39.5)), (0.766, self.u_of(-36.5), self.u_of(39.0)))

    @staticmethod
    def _map(a, b, v):
        if v <= a[0]:
            return b[0] + (v - a[0]) * (b[1] - b[0]) / (a[1] - a[0])
        if v >= a[-1]:
            return b[-1] + (v - a[-1]) * (b[-1] - b[-2]) / (a[-1] - a[-2])
        i = min(bisect.bisect_right(a, v) - 1, len(a) - 2)
        return b[i] + (b[i + 1] - b[i]) * (v - a[i]) / (a[i + 1] - a[i])

    def frame_x(self, u):
        return self._map(self._us, self._xs, u)

    def u_of(self, x):
        return self._map(self._xs, self._us, x)

    def _f(self, x):
        return (self.L * 0.5 - x) / self.L

    def _lb(self, xu):            # (how far a frame leans with her stem's line, and with her stern's)
        return 1.0 - smooth((self.x_stem - xu - 2.6) / 6.5)

    def _ls(self, xu):
        return 1.0 - smooth((xu - self.x_aft - 1.2) / 6.0)

    def _stem_dx(self, z):
        return _pchip(self.stem, z) - self.x_stem

    def lean(self, u):
        xu = self.frame_x(u)
        return self._lb(xu) * self._stem_dx(self.ZH) - self._ls(xu) * self.counter

    def deck_z(self, x):
        z = self.D
        rise_from, fall_from = self.L * 0.28, -self.L * 0.32          # (f 0.22 and f 0.82)
        if x > rise_from:
            z += 1.45 * min((x - rise_from) / (self.L * 0.5 - rise_from), 1.05) ** 1.7
        elif x < fall_from:
            z -= 0.5 * smooth((fall_from - x) / (self.L * 0.5 + fall_from))
        return z

    def keel(self, u):
        xu = self.frame_x(u)
        return min(_pchip(self.KEEL, self._f(xu)), 3.05 + 0.95 * smooth((self.x_stem - xu) / 6.0))

    def _saddle(self, f):
        # (the swell fairs in over about 14 m at each end: entered in 9 m her waterline pinched into a wasp waist ahead of
        #  the gun from the battle camera)
        return smooth((f - 0.16) / 0.17) * (1.0 - smooth((f - 0.58) / 0.17))

    def _nose(self, d, z):
        """How much of her breadth she has so far `d` abaft her stem's line, at height z: round in the bulb, a blunt
        vee up the stem (Group 1); a fine vee (Group 3)."""
        if self.group == 1:          # (a full round bulb from 0.8 m under water to the knuckle; a vee above it; the forefoot under it)
            b, c = smooth((z - 0.85) / 0.3), smooth((-z - 0.8) / 1.2)
            rn, e = lerp(lerp(1.25, 2.2, c), 5.5, b), lerp(lerp(0.45, 0.62, c), 0.75, b)
        else:
            c = smooth((-z - 0.8) / 1.5)
            rn, e = lerp(5.0, 3.2, c), lerp(1.0, 0.75, c)
        q = min(max(d, 0.0) / rn, 1.0)
        return (1.0 - (1.0 - q) ** 2) ** e

    def _tail(self, ds, z):
        """The same at her stern: the casing's overhang ends round, the hull under water closes over three metres."""
        b = smooth((z + 0.3) / 0.9)
        rs, e = lerp(3.0, 1.1, b), lerp(0.8, 0.5, b)
        q = min(max(ds, 0.0) / rs, 1.0)
        return (1.0 - (1.0 - q) ** 2) ** e

    def point(self, u, where, hand=PORT):
        xu = self.frame_x(u)
        f = self._f(xu)
        lb, ls = self._lb(xu), self._ls(xu)
        hwp = _pchip(self.HW[self.group], f)
        s = self._saddle(f)
        hw = hwp + (self.B * 0.5 - hwp) * s
        if where <= 0.0:
            k = self.keel(u)
            mm = 2.0 + 0.5 * s
            # (the shares of her side under water are taken closer together near the waterline: else the first row
            #  under it falls 0.8 m, the face above it is painted as antifouling, and the red shows at the waterline;
            #  so her boot topping reaches half a metre under water, as a ship's does)
            phi = (1.0 - (-where) ** (1.05 + 0.15 * s)) * math.pi / 2.0
            yy, zz = math.sin(phi) ** (2.0 / mm), -(math.cos(phi) ** (2.0 / mm))
            z = k * zz
            hb = max(hw, _pchip(self.HP, f))                       # (the pressure hull, broader than her waterline beyond the tanks)
            y = yy * (hw + (hb - hw) * min(1.0, -zz / 0.45) ** 0.7)
            x = xu + lb * self._stem_dx(z) + ls * 1.1 * smooth(-z / 2.0)
        else:
            zd = self.deck_z(xu + self.lean(u))
            z = zd * where
            hc = _pchip(self.HC[self.group], f)
            wk = where ** 0.9
            if self.group == 1 and f < 0.14:                       # (her bulb: its full breadth up to the knuckle, then in to the narrow casing)
                wk = lerp(max(0.0, (z - 0.7) / max(zd - 0.7, 0.1)) ** 0.8, wk, smooth((f - 0.05) / 0.09))
            y = hwp + (hc - hwp) * wk
            if s > 0.0:                                            # (the saddle tank: its side, then its top rounding over to the casing)
                dlt = hw - hwp
                lean_in = 0.12 * min(1.0, dlt / 0.6)
                z1 = self.BOOT + (zd - self.BOOT) * self.SH_SHARE
                if z <= self.SH0:
                    y += dlt - lean_in * (z / self.SH0) ** 1.5
                elif z < z1:
                    q = (z - self.SH0) / (z1 - self.SH0)
                    y += (dlt - lean_in) * math.sqrt(max(0.0, 1.0 - q * q))
            x = xu + lb * self._stem_dx(z) - ls * self.counter * where ** 1.3
        y = max(y * self._nose(self.x_stem - xu, z) * self._tail(xu - self.x_aft, z), 0.03)
        return Vector((x, hand * y, z))

    def half_water(self, u):
        return self.point(u, 0.0).y

    def half_deck(self, u):
        return self.point(u, 1.0).y

    def beam(self, u):
        return self.half_water(u)

    def side(self, x, z, hand=PORT):
        u = self.u_of(x)
        for _ in range(10):        # (the frames lean, and are not evenly spaced: step in u by how far x is out)
            w = min(max(z / max(self.deck_z(self.frame_x(u) + self.lean(u)), 0.1), 0.0), 1.0)
            p = self.point(u, w, hand)
            if abs(p.x - x) < 1e-4:
                break
            u = min(max(u + self.u_of(x) - self.u_of(p.x), -1.0), 1.0)
        w = min(max(z / max(self.deck_z(self.frame_x(u) + self.lean(u)), 0.1), 0.0), 1.0)
        p = self.point(u, w, hand)
        a = self.point(min(u + 0.004, 1.0), w, hand) - self.point(max(u - 0.004, -1.0), w, hand)
        b = self.point(u, min(w + 0.04, 1.0), hand) - self.point(u, max(w - 0.04, 0.0), hand)
        n = a.cross(b)
        if n.length < 1e-9:
            n = Vector((0, hand, 0))
        n.normalize()
        if n.y * hand < 0:
            n = -n
        return p, n

    def at_depth(self, u, z, hand=PORT):
        """The skin's point on frame u at a height under water, and its outward facing."""
        lo, hi = -1.0, 0.0
        for _ in range(28):
            w = (lo + hi) * 0.5
            if self.point(u, w, hand).z < z:
                lo = w
            else:
                hi = w
        w = (lo + hi) * 0.5
        p = self.point(u, w, hand)
        a = self.point(min(u + 0.004, 1.0), w, hand) - self.point(max(u - 0.004, -1.0), w, hand)
        b = self.point(u, min(w + 0.02, 0.0), hand) - self.point(u, max(w - 0.02, -1.0), hand)
        n = a.cross(b)
        if n.length < 1e-9:
            n = Vector((0, hand, 0))
        n.normalize()
        return p, (n if n.y * hand > 0 else -n)

    def at_breadth(self, y, z, hand=PORT, bow=True):
        """Near her bow (or stern), the skin's point at height z where she is `y` off her middle line, and its facing."""
        def breadth(u):
            return abs((self.at_depth(u, z, hand) if z < 0 else self.side(self.frame_x(u), z, hand))[0].y)
        lo, hi = (self.u_of(self.x_stem - 9.0), 1.0) if bow else (-1.0, self.u_of(self.x_aft + 9.0))
        for _ in range(26):
            mid = (lo + hi) * 0.5
            if (breadth(mid) > y) == bow:
                lo = mid
            else:
                hi = mid
        u = (lo + hi) * 0.5
        return self.at_depth(u, z, hand) if z < 0 else self.side(self.frame_x(u), z, hand)


class KaidaiHull(TBoatHull):
    """The hull of Japan's Type C1 fleet boat, the I-16 class (the historian's measurements, 2026-11-24): 109.3 m by
    9.1, long and slim (her length 12 times her beam). A narrow casing 3 m wide stands on a round hull 9.1 m across at
    the waterline, so amidships her side rounds in from the waterline to the casing's foot, 1 m up, where it meets the
    casing's upright side in a crease; toward her ends the round dies away and her bow is a fine, high vee. Her casing
    is 2.1 m over the water amidships and 1.6 m at her stern; from 0.3 of her length forward it climbs, steeper and
    steeper, to 4.6 m at her stem head, the highest point of her hull, over a straight stem raked 26 degrees (the rise
    forward is her mark: a flat casing makes her a big American boat). Her stern overhangs in a narrow round counter.

    Built as `TBoatHull` is (its `side`, `at_depth`, `at_breadth`, its frames crowding toward each end), with her own
    lines: breadths and depths by the share `f` of her length from her stem head."""

    BOOT = 0.3                   # (the row of points over her waterline: she has no boot topping, black to the water)
    CF = 0.4                     # (her casing's foot: the row of points this share of her side above that row)
    HEAD = 4.6                   # (her stem head over the water)
    ZH = 4.75
    # her stem's line, (height, x): straight and raked from her stem head down to the waterline, then curving back
    # under her into her forefoot
    STEM = ((-5.3, 42.6), (-4.7, 45.7), (-3.9, 48.1), (-2.9, 49.9), (-1.8, 51.2), (-0.8, 51.95), (0.0, 52.39), (2.3, 53.52), (4.6, 54.65), (5.3, 54.99))
    # half breadths: the waterline (and her greatest breadth under it), the casing at its top
    HW = ((0.0, 0.5), (0.02, 0.62), (0.04, 0.95), (0.07, 1.5), (0.11, 2.22), (0.16, 3.0), (0.22, 3.72), (0.28, 4.25), (0.34, 4.53), (0.4, 4.55), (0.62, 4.55),
          (0.69, 4.42), (0.76, 4.02), (0.82, 3.42), (0.88, 2.62), (0.93, 1.82), (0.97, 1.15), (1.0, 0.78))
    HC = ((0.0, 0.34), (0.03, 0.52), (0.07, 0.84), (0.12, 1.12), (0.2, 1.38), (0.28, 1.49), (0.6, 1.5), (0.67, 1.47), (0.76, 1.37), (0.86, 1.15), (0.93, 0.9),
          (0.97, 0.72), (1.0, 0.62))
    KEEL = ((0.0, 4.4), (0.05, 4.8), (0.12, 5.15), (0.25, 5.3), (0.72, 5.3), (0.8, 5.0), (0.87, 4.25), (0.92, 3.55), (0.96, 2.85), (1.0, 2.3))

    def __init__(self, **kw):
        self.group = 0
        self.stem = self.STEM
        kw["rake"] = kw["L"] * 0.5 - _pchip(self.stem, 0.0)
        Hull.__init__(self, **kw)
        self.x_stem = self.x_aft + self.Lwl
        n = 3000
        xs = [self.x_aft + self.Lwl * i / n for i in range(n + 1)]
        # (frames crowd toward her stem, over the whole rise of her forecastle, and toward her counter)
        wt = [1.0 + 2.4 * math.exp(-((self.x_stem - x) / 2.6) ** 2) + 0.7 * math.exp(-((self.x_stem - x) / 14.0) ** 2) + 1.3 * math.exp(-((x - self.x_aft) / 2.6) ** 2)
              for x in xs]
        cum = [0.0]
        for i in range(n):
            cum.append(cum[-1] + 0.5 * (wt[i] + wt[i + 1]))
        self._xs, self._us = xs, [-1.0 + 2.0 * c_ / cum[-1] for c_ in cum]
        # the plating's seams along her sides (`Yard.hull`, by the share of her side over the water): one low on the round
        # of her hull, one along her casing between its two rows of holes
        #  (plain here; at her bow forward of her planes and at her counter they run on riveted, `kd_landing` in `submarine`)
        self.seams = ((0.32, self.u_of(-44.0), self.u_of(46.7)), (0.735, self.u_of(-44.0), self.u_of(46.7)))

    def deck_z(self, x):
        f = (self.L * 0.5 - x) / self.L
        if f < 0.3:
            return self.D + (self.HEAD - self.D) * ((0.3 - max(f, 0.0)) / 0.3) ** 1.8
        return self.D - 0.5 * smooth((f - 0.58) / 0.42)

    def keel(self, u):
        xu = self.frame_x(u)
        return min(_pchip(self.KEEL, self._f(xu)), 3.4 + 1.9 * smooth((self.x_stem - xu) / 9.0))

    def _shoulder(self, f):
        """How much of the round of her hull shows under her casing (amidships all of it; none at her ends)."""
        return smooth((f - 0.1) / 0.16) * (1.0 - smooth((f - 0.84) / 0.12))

    def _nose(self, d, z):
        c = smooth((-z - 0.3) / 2.0)                       # (a fine vee above water, rounder in her forefoot)
        rn, e = lerp(3.4, 2.2, c), lerp(0.92, 0.62, c)
        q = min(max(d, 0.0) / rn, 1.0)
        return (1.0 - (1.0 - q) ** 2) ** e

    def point(self, u, where, hand=PORT):
        xu = self.frame_x(u)
        f = self._f(xu)
        lb, ls = self._lb(xu), self._ls(xu)
        hw = _pchip(self.HW, f)
        s = self._shoulder(f)
        if where <= 0.0:
            k = self.keel(u)
            mm = lerp(1.6, 2.25, s)
            phi = (1.0 - (-where) ** 1.1) * math.pi / 2.0
            yy, zz = math.sin(phi) ** (2.0 / mm), -(math.cos(phi) ** (2.0 / mm))
            z = k * zz
            y = yy * hw
            x = xu + lb * self._stem_dx(z) + ls * 1.4 * smooth(-z / 2.5)
        else:
            zd = self.deck_z(xu + self.lean(u))
            z = zd * where
            hc = _pchip(self.HC, f)
            yb = hw + (hc - hw) * where ** 1.15                 # (her bow and her counter: one side from the water to the deck's edge)
            zc = self.BOOT + (zd - self.BOOT) * self.CF
            if z <= zc:                                        # (amidships: the round of her hull, then the casing's upright side)
                ys = hc + (hw - hc) * (1.0 - (z / zc) ** 1.7)
            else:
                ys = hc + 0.035 * (zd - z) / max(zd - zc, 0.1)
            y = lerp(yb, ys, s)
            x = xu + lb * self._stem_dx(z) - ls * self.counter * where ** 1.3
        y = max(y * self._nose(self.x_stem - xu, z) * self._tail(xu - self.x_aft, z), 0.03)
        return Vector((x, hand * y, z))


def screen_wall(m, lo, hi, z0, z1, thick, paint, lip=0.0):
    """`bulwark`, its top line `hi` set back from its foot line `lo` where its face rakes (a British bridge's front)."""
    pl, ol, mid = _outward(lo)
    ph, oh, _ = _outward(hi)
    n = len(pl)

    def at(i, z):
        return pl[i].lerp(ph[i], (z - z0) / (z1 - z0)) + Z * z
    a = [at(i, z0) for i in range(n)]
    b = [at(i, z1 - (0.2 if lip else 0.0)) for i in range(n)]
    top = [ph[i] + oh[i] * lip + Z * z1 for i in range(n)]
    in_hi = [ph[i] - oh[i] * thick + Z * z1 for i in range(n)]
    in_lo = [pl[i] - ol[i] * thick + Z * z0 for i in range(n)]

    def band(p, q, way):
        m.add(p + q, [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)], paint, True, way)
    band(a, b, lambda q: Vector((q.x - mid.x, q.y - mid.y, 0.0)))
    if lip:
        band(b, top, lambda q: Vector((q.x - mid.x, q.y - mid.y, 0.0)))
    band(top, in_hi, lambda q: Z)
    band(in_hi, in_lo, lambda q: Vector((mid.x - q.x, mid.y - q.y, 0.0)))
    for i in (0, n - 1):
        along = (pl[1] - pl[0]) if i == 0 else (pl[-2] - pl[-1])
        m.add([a[i], b[i], top[i], in_hi[i], in_lo[i]], [(0, 1, 2, 3, 4)], paint, False, lambda q, w=-along: w)


def plating_line(m, line, z0, z1, belts, every=1.3, pitch=0.14, stud=0.015):
    """`plating` along an open line of (x, y) points (a wall that does not close on itself: a gun platform's)."""
    pts, outs, _ = _outward(line)
    legs = [(pts[i + 1] - pts[i]).length for i in range(len(pts) - 1)]
    total = sum(legs)

    def at(s):
        for i, leg in enumerate(legs):
            if s <= leg or i == len(legs) - 1:
                t = min(max(s / max(leg, 1e-9), 0.0), 1.0)
                return pts[i].lerp(pts[i + 1], t), outs[i].lerp(outs[i + 1], t).normalized()
            s -= leg

    def rivet(q, out, z):
        side = Z.cross(out)
        c = q + Z * z + out * 0.006
        m.add([c - side * stud, c - Z * stud, c + side * stud, c + Z * stud], [(0, 1, 2, 3)], "seam", False, lambda w, o=out: o)
    for z in belts:
        m.strip([q + Z * z for q in pts], outs, 0.011, "seam", 0.006)
        for i in range(int(total / pitch)):
            q, out = at((i + 0.5) * pitch)
            rivet(q, out, z + 0.045)
            rivet(q, out, z - 0.045)
    k = max(1, int(total / every))
    for i in range(k):
        q, out = at((i + 0.5) * total / k)
        m.strip([q + Z * z0, q + Z * z1], [out, out], 0.011, "seam", 0.006)
        side = Z.cross(out)
        z = z0 + pitch * 0.5
        while z < z1:
            if all(abs(z - b_) > 0.07 for b_ in belts):
                rivet(q + side * 0.045, out, z)
            z += pitch


def oerlikon(yard, x, y, z, facing=180.0, lift=12.0):
    """A 20 mm Oerlikon on its pedestal (a British boat's from 1942): a column on a foot, the gun in its cradle with the
    drum on top, the light shield before the gunner and his shoulder rests behind; 1.6 m from the foot to the top of the
    drum. Gives the socket aa.N at the muzzle."""
    m = yard.on(x)
    a, e = math.radians(facing), math.radians(lift)
    flat = Vector((math.cos(a), math.sin(a), 0.0))
    side = Vector((-math.sin(a), math.cos(a), 0.0))
    f = (flat * math.cos(e) + Z * math.sin(e)).normalized()
    up = f.cross(side)
    m.lathe((x, y, z), Z, [(0.0, 0.3), (0.05, 0.3), (0.1, 0.14), (1.0, 0.11), (1.08, 0.16)], "oerlikon", 12 if m.fine else 6)
    c = Vector((x, y, z + 1.22))
    m.box(c - Z * 0.06, (0.3, 0.42, 0.18), "oerlikon", yaw=facing)                          # the cradle
    m.box(c + f * 0.05 + up * 0.05, (0.78, 0.15, 0.2), "oerlikon", yaw=facing, pitch=lift)  # the gun's body
    m.rod(c + f * 0.3 + up * 0.04, c + f * 0.9 + up * 0.04, 0.055, "oerlikon", sides=8)     # the recoil spring's casing
    m.rod(c + f * 0.4 + up * 0.04, c + f * 1.78 + up * 0.04, 0.028, "steel", sides=6)       # the barrel
    m.lathe(c + f * 1.74 + up * 0.04, f, [(0.0, 0.034), (0.16, 0.046)], "steel", 8)          # the flash hider
    m.lathe(c - f * 0.02 + up * 0.15, up, [(0.0, 0.21), (0.12, 0.21)], "oerlikon", 14 if m.fine else 6)   # the drum
    if m.fine:
        # the shield: a curved plate before the gunner, the gun through its middle
        rows = []
        for hz in (-0.33, 0.27):
            rows.append([Vector((x, y, z + 1.22 + hz)) + flat * (0.34 + 0.07 * (1.0 - (s_ / 0.4) ** 2)) + side * s_ for s_ in (-0.4, -0.2, 0.0, 0.2, 0.4)])
        m.sheet(rows, "oerlikon", flat, smooth=True)
        m.sheet([[q - flat * 0.02 for q in row] for row in rows], "oerlikon", -flat, smooth=True)
        for hand in (PORT, STBD):                                                         # the shoulder rests
            m.rod(c - f * 0.3 + side * hand * 0.06, c - f * 0.62 + side * hand * 0.21 - up * 0.04, 0.018, "steel", sides=4)
            m.rod(c - f * 0.62 + side * hand * 0.21 - up * 0.16, c - f * 0.62 + side * hand * 0.21 + up * 0.05, 0.024, "steel", sides=4)
    n = sum(1 for sk in m.sockets if sk["name"].startswith("aa.")) + 1
    m.socket(f"aa.{n}", c + f * 1.92 + up * 0.04, f, yard.half(x), "a light gun's muzzle: tracer starts here")


def tboat_stern(yard):
    """Under a T boat's stern: two three-bladed screws 1.9 m across on shaft bossings, 1.7 m out from her middle line,
    and her rudder, deep, behind them (the historian, 2026-11-24)."""
    m, h = yard.m, yard.h
    L = h.L
    xs, zs, r = L * 0.5 - L * 0.95, -3.0, 0.95
    for k, hand in enumerate((PORT, STBD)):
        y = hand * 1.7
        m.use("aft")
        m.rod((xs + 7.5, hand * 1.0, zs + 0.9), (xs + 0.75, y, zs), 0.34, "antifoul", rb=0.22, sides=10 if m.fine else 6)     # the bossing
        m.rod((xs + 0.8, y, zs), (xs + 0.2, y, zs), 0.11, "steel", sides=8)
        for to in ((xs + 1.5, hand * 0.55, zs + 1.6), (xs + 1.4, hand * 0.45, zs - 0.15)):                     # the bracket's two legs
            m.rod((xs + 1.0, y, zs), to, 0.09, "antifoul", sides=5)
        name = m.part(f"screw.{k + 1}", "aft", (xs, y, zs), axis=(1 if hand == PORT else -1, 0, 0), kind="spin",
                      note="a screw: turns while she is under way (outward-turning, about two turns a second at speed)")
        m.use(name)
        m.lathe((xs + 0.25, y, zs), -X, [(0.0, 0.2), (0.4, 0.17), (0.7, 0.04)], "brass", 10 if m.fine else 6)
        for b in range(3):
            ang = 2.0 * math.pi * b / 3.0 + 0.4
            along = Vector((0, math.cos(ang), math.sin(ang)))
            across = Vector((1, 0, 0)).cross(along)
            rings = []
            for sh, chord, twist in ((0.18, 0.26, 58.0), (0.45, 0.5, 40.0), (0.78, 0.46, 28.0), (1.0, 0.16, 22.0)):
                t = math.radians(twist) * (1 if hand == PORT else -1)
                flat = across * math.cos(t) + X * math.sin(t)
                upn = flat.cross(along)
                mid = Vector((xs, y, zs)) + along * r * sh
                rings.append([mid + flat * (math.cos(2 * math.pi * j / 6) * chord * r * 0.5) + upn * (math.sin(2 * math.pi * j / 6) * 0.035 * r) for j in range(6)])
            m.skin(rings, "brass", (True, True))
        m.socket(f"wash.{k + 1}", (xs - 1.0, y, 0.0), (-1, 0, 0), "ship", "over a screw: the churned water rises here")
    # the rudder: from 0.5 m under water to 4.2 m, abaft her screws
    xl, xt = L * 0.5 - L * 0.98, -L * 0.5
    name = m.part("rudder", "aft", (xl - 0.25, 0.0, -0.5), axis=(0, 0, -1), limits=[-35, 35], kind="turn", note="the rudder: plus is helm to starboard")
    m.use(name)
    plan = [(xl, 0.0), (xl - 0.3, 0.17), (xt, 0.03), (xt, -0.03), (xl - 0.3, -0.17)]
    m.prism(plan, -4.2, -0.5, "antifoul", bottom=True, smooth=False)
    m.use("aft")
    m.rod((xl - 0.25, 0.0, -0.45), (xl - 0.25, 0.0, -1.3), 0.12, "antifoul", sides=6)          # (its stock, up into her stern)


def tboat_rake(x0, rnd, gun_deck=3.0, per=0.2):
    """How far a T boat's tower's face stands forward of its plan at (x, z): the round of its front is set back `per` in
    every metre over her gun deck (the review of 2026-11-24: an upright front read as a cylinder, not the 10 to 15
    degrees from the gun platform to the bridge), carried on up her screen, so wall and screen are one raked face."""
    def rake(x, z):
        return -per * max(0.0, z - gun_deck) * max(0.0, (x - (x0 - rnd)) / rnd) ** 1.2
    return rake


def tboat_gun(yard, x, z, rest_elev=2.0):
    """A T boat's 4-inch gun (40 calibres, 4.4 m from breech to muzzle) on its open pedestal mounting, no shield (the
    review of 2026-11-24: a block breech on a plain tube read as a pipe): a pedestal and a carriage with a cheek each side
    holding the trunnions; the cradle round the barrel with its recoil cylinder under it and the run-out spring over it;
    a tapered barrel with a step where its jacket ends and a ring at the muzzle; the breech ring and its block; the
    layer's sight to port and the trainer's to starboard on the cradle, each with its handwheel on the carriage and a
    shoulder rest behind it. Parts as `Yard.turret` makes them: `turret.A` trains, `turret.A.gun.1` lifts and runs
    back. Returns (the turret, [its gun])."""
    m = yard.m
    fine = m.fine
    half = yard.half(x)
    tname = m.part("turret.A", half, (x, 0.0, z + 0.45), axis=(0, 0, -1), limits=[-145, 145], kind="turn",
                   note="trains: plus turns it clockwise seen from above, so its bearing is its rest bearing plus the turn (0 ahead, 90 to starboard, 180 astern); rest bearing 0; about 12 degrees a second")
    m.parts[m.part_at[tname]].rest = 0.0
    m.parts[m.part_at[tname]].rate = 12.0
    m.use(tname)
    tz = z + 1.04                                                  # (the trunnions' height)
    m.lathe((x, 0, z), Z, [(0.0, 0.5), (0.06, 0.5), (0.1, 0.33), (0.2, 0.25), (0.56, 0.23), (0.6, 0.31), (0.68, 0.31)], "upper", 20 if fine else 6)
    m.box((x - 0.05, 0, z + 0.72), (0.7, 0.5, 0.08), "upper")                  # (the carriage's floor)
    for hand in (PORT, STBD):                                      # (its two cheeks, the trunnions in their heads)
        m.add([Vector((x - 0.36, hand * 0.21, z + 0.68)), Vector((x + 0.3, hand * 0.21, z + 0.68)), Vector((x + 0.16, hand * 0.21, tz + 0.1)), Vector((x - 0.12, hand * 0.21, tz + 0.1))],
              [(0, 1, 2, 3)], "upper", False, lambda q, hh=hand: Vector((0.0, hh, 0.0)))
        m.add([Vector((x - 0.36, hand * 0.17, z + 0.68)), Vector((x + 0.3, hand * 0.17, z + 0.68)), Vector((x + 0.16, hand * 0.17, tz + 0.1)), Vector((x - 0.12, hand * 0.17, tz + 0.1))],
              [(0, 1, 2, 3)], "upper", False, lambda q, hh=hand: Vector((0.0, -hh, 0.0)))
        m.box((x + 0.02, hand * 0.19, tz + 0.1), (0.28, 0.04, 0.02), "upper")
        m.rod((x, hand * 0.16, tz), (x, hand * 0.26, tz), 0.07, "steel", sides=10 if fine else 6)
        if fine:                                                   # (the layer's handwheel to port, the trainer's to starboard)
            w = Vector((x - 0.22, hand * 0.44, z + 0.92))
            m.rod(w - Y * hand * 0.24, w, 0.022, "steel", sides=6)
            hoop(m, w, Y, 0.13, 0.014, "steel", sides=14)
            for a in (0.0, 120.0, 240.0):
                d = Vector((math.cos(math.radians(a)), 0.0, math.sin(math.radians(a))))
                m.rod(w, w + d * 0.12, 0.01, "steel", sides=4, caps=(False, False))
            m.rod(w + Vector((0.13, 0.0, 0.0)), w + Vector((0.13, hand * 0.08, 0.0)), 0.014, "steel", sides=5)
    piv = Vector((x, 0.0, tz))
    gname = m.part("turret.A.gun.1", tname, tuple(piv), axis=(0, -1, 0), limits=[-10, 30], slide=(-1, 0, 0), slide_limits=[0.0, 0.5], kind="turn",
                   note="a gun: plus lifts the muzzle; slides back along its own length when it fires")
    m.use(gname)
    e = math.radians(rest_elev)
    a = Vector((math.cos(e), 0.0, math.sin(e)))
    up = Vector((-math.sin(e), 0.0, math.cos(e)))
    sides = 14 if fine else 6
    m.lathe(piv - a * 0.55, a, [(0.0, 0.12), (0.04, 0.15), (1.36, 0.15), (1.4, 0.13)], "upper", sides)                      # (the cradle)
    m.lathe(piv - a * 0.88, a, [(0.0, 0.13), (0.03, 0.17), (0.3, 0.17), (0.33, 0.15)], "steel", sides)                      # (the breech ring)
    m.box(piv - a * 0.8 - up * 0.02, (0.2, 0.26, 0.3), "steel", pitch=rest_elev)                                              # (its block)
    m.lathe(piv + a * 0.85, a, [(0.0, 0.118), (0.75, 0.112), (0.77, 0.099), (2.6, 0.086), (2.63, 0.096), (2.79, 0.096), (2.8, 0.09)], "upper", sides, caps=(False, True))
    tip = piv + a * 3.65
    m.disc(tip + a * 0.002, a, 0.048, "black", 10 if fine else 6)
    if fine:
        m.rod(piv - a * 0.42 - up * 0.17, piv + a * 0.8 - up * 0.17, 0.07, "upper", sides=10)       # (the recoil cylinder)
        m.rod(piv - a * 0.3 + up * 0.17, piv + a * 0.75 + up * 0.17, 0.055, "upper", sides=10)      # (the run-out spring's case)
        m.rod(piv - a * 0.85 + Y * 0.17 + up * 0.04, piv - a * 0.85 + Y * 0.33 - up * 0.08, 0.016, "steel", sides=5)     # (the breech lever)
        for hand in (PORT, STBD):                                  # (a sight each side, on a bracket off the cradle, and a shoulder rest behind it)
            sx = piv + Y * hand * 0.3 + up * 0.12
            m.box(piv + Y * hand * 0.2 + up * 0.08 + a * 0.05, (0.2, 0.14, 0.05), "upper", pitch=rest_elev)
            m.box(sx + a * 0.02, (0.34, 0.09, 0.15), "upper", pitch=rest_elev)
            m.rod(sx - a * 0.3 + up * 0.11, sx + a * 0.34 + up * 0.11, 0.032, "steel", sides=8)
            m.disc(sx + a * 0.345 + up * 0.11, a, 0.026, "glass", 8)
            m.lathe(sx - a * 0.3 + up * 0.11, -a, [(0.0, 0.034), (0.05, 0.045), (0.07, 0.045)], "rope", 8, caps=(False, True))     # (its eyepiece's rubber)
            rest = sx - a * 0.62 + Y * hand * 0.1 - up * 0.02
            m.rod(sx - a * 0.12 - up * 0.04, rest, 0.018, "steel", sides=5)
            m.box(rest - a * 0.02, (0.06, 0.07, 0.24), "rope", pitch=rest_elev)
    m.socket("muzzle.turret.A.1", tip, a, gname, "flash, smoke and the shell leave here")
    return tname, [gname]


def tboat_bridge(yard, x0, x1, half, rnd, Z0, t1, screen, xb, turn, year, small_arms, aerial):
    """What stands on and about a T boat's tower (the historian, 2026-11-24), so that casing, gun deck, bridge and the
    tall faired standard read as one stepped shape rising aft: the 4-inch gun on a round-fronted platform 1.1 m over
    the casing, built onto the tower's front, with a waist-high breastwork open aft into the bridge's front; the open
    bridge 4.5 m up inside its screen; the periscopes in one streamlined standard (never open shears); the W/T mast,
    the D/F loop and, by the year, the radar abaft them; and at the tower's after end the round bandstand with its
    Oerlikon (from 1942), or an open rail and a machine gun on each quarter (before). Returns (the deck gun's mains,
    the standard's front and back x at 7 m, where the jumping wires meet it)."""
    m, h = yard.m, yard.h
    fine = m.fine
    fz = 4.5                                                       # (her bridge's floor)
    rake = tboat_rake(x0, rnd)
    line = [(xb, half)] + turn + [(xb, -half)]
    pts, outs, _ = _outward(line)
    m.use(yard.half(x0))
    if fine:
        # the bridge's floor, worn dark, and the step down from it to the deck abaft (the bandstand's, or the open rail's)
        floor = [q - o * 0.075 + X * rake(q.x, fz) for q, o in zip(pts, outs)]
        c = sum(floor, Vector()) / len(floor)
        nf = len(floor)
        m.add([q + Z * fz for q in floor] + [c + Z * fz], [(i, i + 1, nf) for i in range(nf - 1)] + [(nf - 1, 0, nf)], "bridge", False, lambda q: Z)
        m.add([Vector((xb, half - 0.07, t1)), Vector((xb, -half + 0.07, t1)), Vector((xb, -half + 0.07, fz)), Vector((xb, half - 0.07, fz))], [(0, 1, 2, 3)], "upper", False, lambda q: -X)

    # ---- the periscope standard: one tall, narrow faired housing rising out of the after part of the bridge, its front
    # raked back and its after edge upright, the two periscopes' heads housed out of its top (the review of 2026-11-24:
    # an after edge leaning forward and two bands round it read as a funnel)
    def std_ring(z, nose=0.0, narrow=1.0, back=0.0):
        t = (z - fz) / (7.8 - fz)
        xf, xr, w = lerp(6.3, 5.35, math.copysign(abs(t) ** 0.9, t)) - nose, lerp(3.05, 2.9, t) + back, lerp(0.45, 0.25, t) * narrow
        xm = xf - 0.42 * (xf - xr)
        ring = []
        for k in range(24 if fine else 10):
            a = 2.0 * math.pi * k / (24 if fine else 10)
            ca, sa = math.cos(a), math.sin(a)
            ring.append(Vector((xm + (xf - xm) * ca, w * sa, z)) if ca >= 0 else Vector((xm + (xm - xr) * ca, w * sa * (1.0 + 0.3 * ca), z)))
        return ring
    # (its top's fore edge rounds down into its front: no flat lid)
    levels = ([std_ring(z) for z in (fz - 0.05, 5.0, 5.6, 6.2, 6.8, 7.3, 7.74)] + [std_ring(7.8, 0.1, 0.94, 0.02), std_ring(7.86, 0.3, 0.8, 0.06)]) if fine \
        else [std_ring(z) for z in (fz - 0.05, 6.2, 7.8)]
    m.skin(levels, "upper", caps=(False, True), cap_paint="roof")
    top_z = 7.86 if fine else 7.8
    if fine:
        for k in (6, 9, 15, 18):                                   # (its plates' butts: upright seams up each side)
            run = [lv[k] for lv in levels[:7]]
            m.strip(run, [Vector((0.0, q.y, 0.0)).normalized() for q in run], 0.011, "seam", 0.008)
    front7, back7 = std_ring(7.0)[0].x, min(q.x for q in std_ring(7.0))
    for i, (px, r_, head) in enumerate(((4.7, 0.085, 8.3), (3.75, 0.12, 8.2))):     # (the attack periscope forward, slim; the search periscope abaft it; housed, their heads stand at about 8.3 m)
        if fine:
            m.lathe((px, 0, top_z - 0.01), Z, [(0.0, r_ + 0.045), (0.08, r_ + 0.04), (0.11, r_ + 0.02)], "steel", 12)          # (its gland on the standard's top)
        pn = m.part(f"periscope.{i + 1}", yard.half(px), (px, 0, 7.8 + 0.4), slide=(0, 0, 1), slide_limits=[0.0, 4.2], kind="slide",
                    note="a periscope: slides up out of its standard" + (" (the attack periscope)" if i == 0 else " (the search periscope)"))
        m.use(pn)
        m.rod((px, 0, 5.4), (px, 0, head), r_, "steel", sides=10 if fine else 6)
        if fine:
            if i == 0:        # (a slim head with a small window)
                m.lathe((px, 0, head), Z, [(0.0, r_), (0.08, r_ * 0.72), (0.3, r_ * 0.55), (0.35, r_ * 0.25)], "steel", 10)
                m.disc((px + r_ * 0.57, 0, head + 0.22), (1, 0, 0), r_ * 0.38, "glass", 8)
            else:             # (a broader head, its window bigger)
                m.lathe((px, 0, head), Z, [(0.0, r_), (0.06, r_ * 1.08), (0.3, r_ * 1.08), (0.36, r_ * 0.45)], "steel", 12)
                m.disc((px + r_ * 1.1, 0, head + 0.19), (1, 0, 0), r_ * 0.5, "glass", 8)
        else:
            m.box((px + 0.03, 0, head + 0.15), (0.2, 0.18, 0.3), "steel")
        m.socket(f"periscope.{i + 1}", (px, 0, head + 0.3), (0, 0, 1), pn, "the periscope's head: its feather of spray starts here when she runs just under")
    m.use(yard.half(x0))

    # ---- abaft the standard: the W/T mast, the D/F loop, and the radar of her year
    if fine:
        m.lathe((2.7, 0.5, fz), Z, [(0.0, 0.07), (1.9, 0.06), (1.95, 0.045), (4.1, 0.032)], "upper", 8)
        m.rod((2.35, -0.55, fz), (2.35, -0.55, 6.3), 0.04, "upper", sides=6)
        hoop(m, (2.35, -0.55, 6.62), Y, 0.3, 0.02, "steel")
    kind = aerial or ("291" if year >= 1943 else None)            # (its mast stands a little to starboard, clear of the after jumping wire)
    if kind == "286":         # (a fixed 'bedstead' on a short mast, 1942)
        m.lathe((2.55, -0.25, fz), Z, [(0.0, 0.1), (2.8, 0.08)], "upper", 8)
        radar(yard, "radar.1", 2.55, fz + 2.8, 1.2, 0.6, y=-0.25, spin=False)
    elif kind == "291":       # (a turning X of dipoles on a mast raised to 9.5 m, 1943 on)
        m.lathe((2.55, -0.25, fz), Z, [(0.0, 0.11), (2.4, 0.09), (2.45, 0.075), (4.65, 0.065)], "upper", 8)
        rn = m.part("radar.1", yard.half(2.55), (2.55, -0.25, fz + 4.65), axis=(0, 0, -1), kind="spin", note="a radar aerial: turns steadily, about a turn in six seconds")
        m.use(rn)
        top = Vector((2.55, -0.25, fz + 4.8))
        m.lathe((2.55, -0.25, fz + 4.6), Z, [(0.0, 0.09), (0.22, 0.09), (0.25, 0.05)], "upper", 8)
        for a in (45.0, 135.0):
            d = Vector((math.cos(math.radians(a)), math.sin(math.radians(a)), 0.0))
            m.box(top, (1.5, 0.05, 0.05), "upper", yaw=a)
            if fine:
                for s_ in (-0.7, -0.35, 0.35, 0.7):
                    m.rod(top + d * s_ - Z * 0.16, top + d * s_ + Z * 0.16, 0.012, "steel", sides=4)
        m.use(yard.half(x0))

    if fine:
        # on the bridge: the hatch down into her, the sight at the front, voicepipes, the compass, the lookouts' steps
        m.lathe((7.4, 0, fz), Z, [(0.0, 0.38), (0.1, 0.38), (0.13, 0.32)], "upper", 14)
        m.lathe((7.4, 0, fz + 0.1), Z, [(0.0, 0.03), (0.07, 0.03), (0.07, 0.13), (0.1, 0.13)], "steel", 10)
        m.rod((10.3, 0, fz), (10.3, 0, fz + 0.85), 0.06, "upper", sides=8)
        m.box((10.3, 0, fz + 0.88), (0.14, 0.26, 0.06), "upper")
        for hand in (PORT, STBD):
            m.rod((10.16, hand * 0.07, fz + 0.96), (10.46, hand * 0.07, fz + 0.96), 0.05, "steel", rb=0.062, sides=8)
            m.rod((10.15, hand * 0.45, fz), (10.15, hand * 0.45, fz + 0.8), 0.04, "steel", sides=6)
            m.lathe((10.15, hand * 0.45, fz + 0.8), Z, [(0.0, 0.065), (0.08, 0.065), (0.1, 0.03)], "brass", 8)
            m.box((9.3, hand * 0.92, fz + 0.15), (0.45, 0.36, 0.3), "bridge")
            m.box((9.2, hand * (half + 0.04), fz + 0.55), (0.14, 0.08, 0.16), "steel")                 # (her side lights)
            m.disc((9.2, hand * (half + 0.085), fz + 0.55), (0, hand, 0), 0.05, "glass", 8)
        m.lathe((9.5, -0.62, fz), Z, [(0.0, 0.15), (0.78, 0.15), (0.82, 0.19), (0.95, 0.12)], "upper", 10)
        m.lathe((9.5, -0.62, fz + 0.95), Z, [(0.0, 0.12), (0.06, 0.06)], "brass", 10)
        # her windscreen: framed panes standing on the screen's capping round her fore end, raked back, in a pale glass
        # that shows the sky, so that her bridge reads open (the review of 2026-11-24: dark panes let into the wall
        # read as a closed cab's windows)
        zc_ = t1 + screen + 0.012
        run = [i for i in range(len(pts)) if pts[i].x >= x0 - rnd * 0.62]
        feet = [pts[i] + X * rake(pts[i].x, zc_) - outs[i] * 0.03 + Z * zc_ for i in run]
        heads = [q - outs[i] * 0.12 + Z * 0.3 for q, i in zip(feet, run)]
        for k in range(len(run) - 1):
            o = ((outs[run[k]] + outs[run[k + 1]]) * 0.5).normalized()
            a_, b_, c_, d_ = feet[k], feet[k + 1], heads[k + 1], heads[k]
            mid = (a_ + b_ + c_ + d_) * 0.25
            m.add([mid + (q - mid) * 0.9 for q in (a_, b_, c_, d_)], [(0, 1, 2, 3)], "glass.screen", False, lambda q, w=o: w)
        for q, r_ in zip(feet, heads):                             # (its frames: a post between each two panes, a rail along the top and the foot)
            m.rod(q, r_, 0.014, "upper", sides=4)
        for row in (feet, heads):
            for q, r_ in zip(row, row[1:]):
                m.rod(q, r_, 0.016, "upper", sides=4, caps=(False, False))
        # rungs up her port side, from the casing to the bridge
        rz = Z0 + 0.4
        while rz < t1 + screen - 0.1:
            m.rod((xb + 0.35, half + 0.06, rz), (xb + 0.7, half + 0.06, rz), 0.016, "steel", sides=4)
            m.rod((xb + 0.35, half + 0.06, rz), (xb + 0.35, half - 0.02, rz), 0.012, "steel", sides=3, caps=(False, False))
            m.rod((xb + 0.7, half + 0.06, rz), (xb + 0.7, half - 0.02, rz), 0.012, "steel", sides=3, caps=(False, False))
            rz += 0.3

    # ---- the gun platform: round-fronted, 3 m across, its deck 1.1 m over the casing, a breastwork round it
    gz, pr = 3.0, 1.4                                              # (as broad as her casing, its wall standing on the casing's edge: the review of 2026-11-24)
    gx = 13.0
    front = gx + 1.2
    ys = (half - rnd) + math.sqrt(max(rnd * rnd - (10.0 - (x0 - rnd)) ** 2, 0.0))
    side_ = [(10.0, ys), (10.45, (ys + pr) * 0.5 + 0.03), (10.9, pr - 0.02), (11.5, pr)]
    nose = [(front - pr + pr * math.cos(math.radians(d)), pr * math.sin(math.radians(d))) for d in range(90, -91, -15 if fine else -45)]
    U = side_ + nose + [(px, -py) for px, py in reversed(side_)]
    m.use(yard.half(gx))
    wall_foot = h.deck_z(gx) - 0.04                                # (flush with her casing's side, so no edge hangs over her saddle tanks)
    if fine:
        bulwark(m, U, wall_foot, gz + 0.9, 0.07, "upper")
        up_, uo_, _ = _outward(U)
        for a, b in zip(up_, up_[1:]):                             # (the breastwork's rounded capping)
            m.rod(a + Z * (gz + 0.92), b + Z * (gz + 0.92), 0.045, "upper", sides=6, caps=(False, False))
        plating_line(m, U, h.deck_z(gx) + 0.05, gz + 0.68, [gz - 0.55, gz], every=1.25)
        inner = [q - o * 0.07 for q, o in zip(up_, uo_)]
        deck = inner + [Vector((px, py, 0.0)) for px, py in reversed(turn) if px >= 10.0]      # (closed along the tower's front)
        c = Vector((gx - 0.4, 0.0, 0.0))
        nd = len(deck)
        m.add([q + Z * gz for q in deck] + [c + Z * gz], [(i, (i + 1) % nd, nd) for i in range(nd)], "deck", False, lambda q: Z)
        # the gun tower's hatch abaft the gun (her crew and the ready rounds come up it), and two ready-use lockers
        m.lathe((11.35, 0, gz), Z, [(0.0, 0.31), (0.1, 0.31), (0.13, 0.26)], "upper", 14)
        m.lathe((11.35, 0, gz + 0.1), Z, [(0.0, 0.03), (0.06, 0.03), (0.06, 0.1), (0.09, 0.1)], "steel", 10)
        for hand in (PORT, STBD):
            m.box((10.75, hand * 1.1, gz + 0.22), (0.5, 0.32, 0.44), "upper")
        # footholds up her port bow quarter to the platform
        for k in range(4):
            fzk = h.deck_z(gx) + 0.25 + k * 0.3
            a_ = math.radians(52.0)
            p_ = Vector((front - pr + (pr + 0.06) * math.cos(a_), (pr + 0.06) * math.sin(a_), fzk))
            m.rod(p_ - Vector((math.sin(a_), -math.cos(a_), 0.0)) * 0.18, p_ + Vector((math.sin(a_), -math.cos(a_), 0.0)) * 0.18, 0.016, "steel", sides=4)
    else:
        m.prism(U, wall_foot, gz + 0.9, "upper", top_paint="deck")
    tn, gs = tboat_gun(yard, gx, gz)
    mains = [(tn, gs, gx, False)]

    # ---- the tower's after end: the bandstand (from 1942) or an open rail and a machine gun each quarter (before)
    m.use(yard.half(x1))
    back = [(xb, half), (x1 + rnd, half)] + [(x1 + rnd + rnd * math.cos(math.radians(d)), (half - rnd) + rnd * math.sin(math.radians(d))) for d in (105, 120, 135, 150, 165, 180)] \
        + [(x1 + rnd + rnd * math.cos(math.radians(d)), -(half - rnd) + rnd * math.sin(math.radians(d))) for d in (180, 195, 210, 225, 240, 255)] + [(x1 + rnd, -half), (xb, -half)]
    bp, bo, _ = _outward(back)
    band = year >= 1942
    reach = 0.2 if band else 0.0
    edge = [q + o * reach for q, o in zip(bp, bo)]
    if fine:
        if band:              # (her deck reaches out over the tower's wall: 3 m across)
            nb_ = len(bp)
            m.add([q + Z * t1 for q in bp] + [q + Z * t1 for q in edge], [(i, i + 1, nb_ + i + 1, nb_ + i) for i in range(nb_ - 1)], "deck", False, lambda q: Z)
            m.add([q + Z * (t1 - 0.1) for q in bp] + [q + Z * (t1 - 0.1) for q in edge], [(i, i + 1, nb_ + i + 1, nb_ + i) for i in range(nb_ - 1)], "upper", False, lambda q: -Z)
            bulwark(m, [(q.x, q.y) for q in edge], t1 - 0.1, t1 + 0.16, 0.04, "upper")
        # a rail round it, open at the back where the ladder comes up from the after casing
        rails_at = [q - o * 0.05 + Z * (t1 + (0.16 if band else 0.0)) for q, o in zip(edge, bo)]
        port_rail = [q for q in rails_at if q.y > 0.32]
        star_rail = [q for q in rails_at if q.y < -0.32]
        for run in (port_rail, star_rail):
            railing(m, run, high=0.9 if band else 1.0, every=1.0)
        ladder(m, (x1, 0.0, Z0), t1 - 0.12, (-1, 0, 0))
    if band:
        oerlikon(yard, x1 + rnd - 0.05, 0.0, t1, facing=180.0)
    elif small_arms:
        for hand in (PORT, STBD):
            yard.light_gun(xb - 0.32, hand * (half - 0.28), t1 - 0.15, 1, tub=False, facing=hand * 125.0, long=1.0, slim=True)
    # her ensign's staff, on the after rail
    m.use(yard.half(x1))
    sx = x1 - reach + 0.06
    m.rod((sx, 0.5, t1 - 0.2), (sx - 0.08, 0.5, t1 + 2.0), 0.035, "upper", sides=4)
    m.socket("ensign", (sx - 0.08, 0.5, t1 + 1.85), (-1, 0, 0), yard.half(x1), "her ensign flies from a staff at the after end of her tower")
    return mains, front7, back7


def fin(m, root, out, fwd, span, chord, thick, paint, tip=0.8, lead=0.45, sides=16):
    """A plane or a fin: a foil, rounded at its fore edge and fine at its after edge, carried `span` out from `root`
    along `out`; `fwd` is the way its fore edge faces, `lead` the share of its chord before `root` (its shaft)."""
    out, fwd = Vector(out).normalized(), Vector(fwd)
    fwd = (fwd - out * fwd.dot(out)).normalized()
    up = out.cross(fwd).normalized()
    rings = []
    for s, t_ in ((0.0, 1.0), (0.5, 1.0), (0.86, 0.94), (0.97, 0.7), (1.0, 0.3)):
        ch = chord * (1.0 - (1.0 - tip) * s)
        mid = Vector(root) + out * span * s
        ring = []
        for k in range(sides):
            a = 2.0 * math.pi * k / sides
            q = (1.0 - math.cos(a)) * 0.5                       # (0 at its fore edge, 1 at its after edge)
            yt = 5.0 * thick * (0.2969 * math.sqrt(q) - 0.126 * q - 0.3516 * q * q + 0.2843 * q ** 3 - 0.1036 * q ** 4)
            ring.append(mid + fwd * ch * (lead - q) + up * (yt * t_ * (1.0 if math.sin(a) >= 0.0 else -1.0)))
        rings.append(ring)
    m.skin(rings, paint, caps=(True, True), smooth=True)


def insulator(m, at, along, k=1.0):
    """A wire's insulator: a ribbed porcelain egg 0.36 m long (`k` times that), its middle at `at`."""
    d = Vector(along).normalized()
    m.lathe(Vector(at) - d * 0.18 * k, d, [(a_ * k, r_ * k) for a_, r_ in ((0.0, 0.026), (0.04, 0.05), (0.08, 0.04), (0.12, 0.058), (0.16, 0.044), (0.2, 0.058), (0.24, 0.04), (0.28, 0.05),
                                                                         (0.32, 0.035), (0.36, 0.026))], "insulator", 10)


def tboat_planes(yard):
    """A T boat's planes (the historian, 2026-11-24): the fore pair 1 m under her bow casing's edge, folded up flat
    against its sides while she is on the surface (`planes.bow.port`, `planes.bow.starboard`: plus swings each down
    and out to work; the pair tilts together on `planes.bow`), and the after pair under her stern, abaft her screws."""
    m, h = yard.m, yard.h
    fine = m.fine
    px, pz, span, chord = 36.03, 1.6, 1.7, 1.35                        # (f 0.07)
    bow = m.part("planes.bow", yard.half(px), (px, 0, pz), axis=(0, -1, 0), limits=[-25, 25], kind="turn",
                 note="the fore planes, port and starboard together: plus turns their fore edges up (they work only rigged out: planes.bow.port, planes.bow.starboard)")
    for hand, side_ in ((PORT, "port"), (STBD, "starboard")):
        p, _ = h.side(px, pz, hand)
        hinge = Vector((px, p.y + hand * 0.13, pz))
        m.use(yard.half(px))                                           # (the gland in the casing's side)
        m.lathe((px, p.y - hand * 0.05, pz), (0, hand, 0), [(0.0, 0.2), (0.08, 0.2), (0.11, 0.16)], "upper", 16 if fine else 6)
        m.use(bow)                                                     # (the shaft, and the knuckle it ends in)
        m.rod((px, p.y - hand * 0.1, pz), hinge, 0.1, "steel", sides=12 if fine else 6)
        m.rod(hinge - X * 0.32, hinge + X * 0.32, 0.085, "steel", sides=12 if fine else 6)
        name = m.part(f"planes.bow.{side_}", bow, tuple(hinge), axis=(-hand, 0, 0), limits=[0, 80], kind="turn",
                      note="a fore plane: housed folded up against the casing (0) on the surface; plus swings it down and out, 80 rigs it out level to dive")
        m.use(name)
        a = math.radians(80.0)
        out = Vector((0.0, hand * math.cos(a), math.sin(a)))
        if fine:
            fin(m, hinge + out * 0.06, out, X, span, chord, 0.13, "upper", tip=0.82, lead=0.55)
            m.rod(hinge + out * 0.02 - X * 0.5, hinge + out * 0.02 + X * 0.62, 0.05, "steel", sides=8)     # (its hinge's leaf)
        else:
            mid = hinge + out * (span * 0.5 + 0.06)
            m.box(mid + X * 0.1, (chord, 0.12, span), "upper", roll=hand * -10.0)
    # the after pair: under her stern, before her rudder (f 0.965)
    sx, sz, span, chord = h.L * 0.5 - h.L * 0.965, -2.6, 2.0, 1.4
    aft = m.part("planes.stern", yard.half(sx), (sx, 0, sz), axis=(0, -1, 0), limits=[-25, 25], kind="turn",
                 note="the after planes, port and starboard together: plus turns their fore edges up")
    m.use(aft)
    for hand in (PORT, STBD):
        u = h.u_of(sx)
        for _ in range(6):
            p, _ = h.at_depth(u, sz, hand)
            u = min(max(u + h.u_of(sx) - h.u_of(p.x), -1.0), 1.0)
        y0 = abs(p.y)
        if fine:
            fin(m, Vector((sx, hand * max(y0 - 0.15, 0.05), sz)), (0, hand, 0), X, span + 0.15, chord, 0.15, "antifoul", tip=0.78, lead=0.5)
        else:
            m.box((sx, hand * (y0 + span * 0.5 - 0.1), sz), (chord, span, 0.14), "antifoul")


def _smax(a, b, k):
    """The greater of a and b, rounded over where they are within k of each other (a fillet)."""
    q = max(k - abs(a - b), 0.0) / k
    return max(a, b) + q * q * k * 0.25


def tboat_section(h, x, z_lo, bow=False):
    """Her skin's section where it crosses x, on her port side (y >= 0): (y, z) from z_lo up her side to her deck's edge,
    then in along her deck to her middle line. Her frames lean near her bow (`bow`), so there it is found height by height."""
    pts = []
    if not bow:
        u = h.u_of(x)
        zd = h.deck_z(h.frame_x(u) + h.lean(u))
        n = 240
        for i in range(n + 1):
            z = z_lo + (zd - z_lo) * i / n
            p = h.point(u, z / zd) if z >= 0.0 else h.at_depth(u, z)[0]
            pts.append((p.y, p.z))
    else:
        zd = h.side(x, 99.0)[0].z
        n = 80
        for i in range(n + 1):
            z = z_lo + (zd - z_lo) * i / n
            if z >= 0.0:
                p = h.side(x, z)[0]
            else:
                uu = h.u_of(x)
                for _ in range(6):
                    p = h.at_depth(uu, z)[0]
                    uu = min(max(uu + h.u_of(x) - h.u_of(p.x), -1.0), 1.0)
            pts.append((p.y, p.z))
    ye, ze = pts[-1]
    pts += [(ye * (1.0 - k / 4.0), ze + 0.02) for k in range(1, 5)]
    return pts


def _ray_hit(poly, oy, oz, dy, dz):
    """How far along a ray from (oy, oz) the line through `poly` is first met (None: not at all)."""
    best = None
    for (ay, az), (by, bz) in zip(poly, poly[1:]):
        ey, ez = by - ay, bz - az
        den = dy * ez - dz * ey
        if abs(den) < 1e-12:
            continue
        wy, wz = ay - oy, az - oz
        t = (wy * ez - wz * ey) / den
        s = (wy * dz - wz * dy) / den
        if t > 1e-6 and -1e-9 <= s <= 1.0 + 1e-9 and (best is None or t < best):
            best = t
    return best


def tboat_bulge(yard, hands, muzzle, axis, radius, x_end, origin, rays, z_lo, k=0.2, cap=0.22, bow=False, centre=False):
    """An external tube's fairing as a bulge of her skin, not a tube lying on it (the review of 2026-11-24: a free
    cylinder beside her tower read as a torpedo on a deck mount). In each section across her it is her skin and a round
    fairing about the tube, the greater of the two and filleted where they meet (seen as rays out from `origin`, a
    point inside her), so it swells out of her casing's side, runs up flush into her deck's edge, fairs down into the top
    of her saddle tank, and as the tube runs inboard toward `x_end` it sinks back into her skin with no tail. At the
    tube's mouth a flat face carries the closed bow cap (they were shut at sea), its hinge along its outboard edge.
    `muzzle` (x, y, z) and `axis` (toward the mouth) are given for her port side; `radius` may be a function of x.
    `centre`: a tube on her middle line (Group 3's stern tube): each hand makes its half of one fairing, and there is one
    cap, hinged to port."""
    m, h = yard.m, yard.h
    fine = m.fine
    xm = muzzle[0]
    sgn = 1.0 if xm > x_end else -1.0
    axis = Vector(axis).normalized()
    oy, oz = origin
    nr = 30 if fine else 9
    dirs = [(math.cos(a), math.sin(a)) for a in (math.radians(rays[0] + (rays[1] - rays[0]) * i / (nr - 1)) for i in range(nr))]
    n_sec = max(3, int(abs(xm - x_end) / (0.2 if fine else 1.0)))
    xs = [x_end + (xm - x_end) * (1.0 - (1.0 - j / n_sec) ** 1.15) for j in range(n_sec + 1)]       # (a little closer together toward the mouth)
    rad = radius if callable(radius) else (lambda x_, r_=radius: r_)
    secs, inner = [], []
    for x in xs:
        poly = tboat_section(h, x, z_lo, bow)
        c = Vector(muzzle) + axis * ((x - xm) / axis.x)
        r = rad(x)
        row, ins = [], []
        for dy, dz in dirs:
            rh = _ray_hit(poly, oy, oz, dy, dz)
            if rh is None:
                rh = 0.05
            # (the far side of the fairing's round along the ray)
            wy, wz = oy - c.y, oz - c.z
            b = dy * wy + dz * wz
            disc = b * b - (wy * wy + wz * wz - r * r)
            rc = -b + math.sqrt(disc) if disc > 0.0 else -1e9
            rr = _smax(rh - 0.012, rc, k)
            row.append((oy + dy * rr, oz + dz * rr))
            ins.append((oy + dy * (rh - 0.05), oz + dz * (rh - 0.05)))
        secs.append(row)
        inner.append(ins)
    BOOT_ = TBoatHull.BOOT

    def paint(mid, n_):
        return "antifoul" if mid.z < -0.27 else "boot" if mid.z < BOOT_ - 0.01 else "hull"
    for hand in hands:
        m.use(yard.half(xm))
        verts, faces = [], []
        for x, row in zip(xs, secs):
            verts += [Vector((x, hand * y, z)) for y, z in row]
        for j in range(len(xs) - 1):
            for i in range(nr - 1):
                faces.append((j * nr + i, j * nr + i + 1, (j + 1) * nr + i + 1, (j + 1) * nr + i))
        m.add(verts, faces, paint, True, lambda q, h_=hand: Vector((0.0, q.y - h_ * oy, q.z - oz)))
        # its face at the tube's mouth: from the fairing's outline in to her skin
        face = [Vector((xm, hand * y, z)) for y, z in secs[-1]] + [Vector((xm, hand * y, z)) for y, z in inner[-1]]
        m.add(face, [(i, i + 1, nr + i + 1, nr + i) for i in range(nr - 1)], paint, False, lambda q, s_=sgn: Vector((s_, 0.0, 0.0)))
        if centre and hand != hands[0]:
            continue
        # the bow cap, shut: a round plate standing proud of the face, a dark joint round it, its hinge outboard
        c = Vector((xm, hand * muzzle[1], muzzle[2]))
        f = Vector((sgn, 0.0, 0.0))
        m.disc(c + f * 0.004, f, cap + 0.035, "seam", 20 if fine else 8)
        m.lathe(c, f, [(0.0, cap), (0.045, cap), (0.06, cap - 0.025)], "door", 20 if fine else 8)
        if fine:
            hz = Vector((0.0, hand, 0.0))
            for a_, b_ in ((-0.75, -0.25), (-0.15, 0.15), (0.25, 0.75)):
                m.rod(c + f * 0.03 + hz * (cap + 0.035) + Z * (a_ * cap), c + f * 0.03 + hz * (cap + 0.035) + Z * (b_ * cap), 0.03, "steel", sides=8)
            m.rod(c + f * 0.03 + hz * (cap + 0.035) + Z * (-0.8 * cap), c + f * 0.03 + hz * (cap + 0.035) + Z * (0.8 * cap), 0.016, "steel", sides=6)
            m.box(c + f * 0.065 - hz * (cap * 0.55), (0.05, 0.12, 0.05), "steel", yaw=90.0)          # (the lug its gear works on)
    return xs


def tboat_bow_cap(yard, hand, yc=0.9, zc=0.5, half=(0.4, 0.35), proud=0.07):
    """A raised bow cap on the face of her bulb (Group 1's external bow pair, the review of 2026-11-24): an oval shutter
    0.8 m by 0.7, shaped to the bulb and standing 7 cm proud of it, a dark joint round its rim and its hinge bar along its
    outboard edge. Centred 0.5 m over the waterline, so that its upper half shows when she is on the surface. Returns
    (its middle on the bulb, the bulb's facing there)."""
    m, h = yard.m, yard.h
    fine = m.fine

    def pt(u, z):
        if z >= 0.0:
            return h.point(u, z / h.deck_z(h.frame_x(u) + h.lean(u)), hand)
        return h.at_depth(u, z, hand)[0]

    def bulb(y, z):
        """The bulb's skin where it is y off her middle line at height z, and its facing (`Hull.at_breadth` cannot
        reach the nose of the bulb, which stands before her stem's line at the waterline)."""
        lo, hi = h.u_of(h.x_stem - 9.0), 1.0
        for _ in range(32):
            mid = (lo + hi) * 0.5
            if abs(pt(mid, z).y) > y:
                lo = mid
            else:
                hi = mid
        u = (lo + hi) * 0.5
        p = pt(u, z)
        n = (pt(min(u + 0.003, 1.0), z) - pt(u - 0.003, z)).cross(pt(u, z + 0.03) - pt(u, z - 0.03))
        n.normalize()
        return p, (n if n.x + hand * n.y > 0.0 else -n)
    ys = [0.3 + 0.05 * i for i in range(24)]
    line = [bulb(y, zc)[0] for y in ys]
    arc = [0.0]
    for a, b in zip(line, line[1:]):
        arc.append(arc[-1] + (b - a).length)

    def y_at(s):
        return TBoatHull._map(arc, ys, s)
    s0 = TBoatHull._map(ys, arc, yc)
    pc, nc = bulb(yc, zc)
    m.use("fore")
    if not fine:
        m.disc(pc + nc * 0.03, nc, half[1], "hull", 8, oval=half[0] / half[1])
        return pc, nc
    na = 20
    rings = []
    for rho, lift in ((1.0, -0.02), (1.0, proud - 0.012), (0.93, proud), (0.62, proud + 0.004), (0.3, proud + 0.006)):
        ring = []
        for k in range(na):
            a = 2.0 * math.pi * k / na
            s, z = s0 + half[0] * rho * math.cos(a), zc + half[1] * rho * math.sin(a)
            p, n = bulb(y_at(s), z)
            ring.append((p + n * lift, n))
        rings.append(ring)
    top = pc + nc * (proud + 0.007)

    def paint(mid, n_):
        return "boot" if mid.z < TBoatHull.BOOT - 0.01 else "hull"
    for r_, (a, b) in enumerate(zip(rings, rings[1:])):
        verts = [q for q, _ in a] + [q for q, _ in b]
        faces = [(k, (k + 1) % na, na + (k + 1) % na, na + k) for k in range(na)]
        if r_ == 0:       # (its rim: a dark joint all round)
            m.add(verts, faces, "seam", False, lambda q: Vector((q - pc) - nc * (q - pc).dot(nc)))
        else:
            m.add(verts, faces, paint, True, lambda q, nn=nc: nn)
    m.add([q for q, _ in rings[-1]] + [top], [(k, (k + 1) % na, na) for k in range(na)], paint, True, lambda q, nn=nc: nn)
    # the hinge bar along its outboard edge, on three knuckles
    edge = [bulb(y_at(s0 + half[0] + 0.05), zc + half[1] * t) for t in (-0.7, -0.35, 0.0, 0.35, 0.7)]
    for (p, n), (q, n2) in zip(edge, edge[1:]):
        m.rod(p + n * 0.05, q + n2 * 0.05, 0.022, "steel", sides=6)
    for t in (0, 2, 4):
        p, n = edge[t]
        m.rod(p + n * 0.01, p + n * 0.075, 0.04, "steel", sides=8)
    return pc, nc


def tboat_tubes(yard, group):
    """A T boat's torpedo tubes (the historian, 2026-11-24): six inside her bow, their doors in her forefoot; and her
    external tubes. Group 1: two more in her swollen bow just over the waterline, behind raised bow caps on the face of
    the bulb, and two in bulges of her casing either side before her tower, toed out 7 degrees and firing forward (ten
    forward, none aft). Group 3: the bow pair set back in cheeks of their own, the pair abaft her tower turned to fire
    aft in bulges of the casing as Group 1's are, and one in her stern (eight forward, three aft). The ASDIC dome under
    her forefoot as well. Returns (tubes forward, tubes aft)."""
    m, h = yard.m, yard.h
    fine = m.fine
    nb = ns = 0

    def door(p, n, r, oval):
        m.disc(p + n * 0.012, n, r * 1.22, "seam", 12 if fine else 6, oval=oval)
        m.disc(p + n * 0.024, n, r, "black", 12 if fine else 6, oval=oval)

    m.use("fore")
    for k in range(6):                                                 # (inside her bow: three each side, one over another)
        hand = PORT if k % 2 == 0 else STBD
        p, n = h.at_breadth(0.7, (-0.9, -1.8, -2.7)[k // 2], hand)
        door(p, n, 0.28, 1.7)
        nb += 1
        m.socket(f"torpedo.bow.{nb}", p + X * 1.0, (1, 0, 0), "fore", "a torpedo leaves her bow here, under water: only a track of bubbles shows")

    a7 = math.radians(7.0)
    if group == 1:
        for hand in (PORT, STBD):                                      # (in her swollen bow, just over the waterline, behind raised caps)
            p, n = tboat_bow_cap(yard, hand)
            nb += 1
            a = math.radians(3.0)
            m.socket(f"torpedo.bow.{nb}", p + X * 1.0, (math.cos(a), hand * math.sin(a), 0.0), "fore", "a torpedo leaves her bow here, at the waterline")
        # (in bulges of her casing before her tower, toed out, firing forward: the tube's mouth 1.7 m out, its round 0.34)
        tboat_bulge(yard, (PORT, STBD), (8.38, 1.7, 1.36), (math.cos(a7), math.sin(a7), 0.0), 0.34, 1.8, (0.9, 1.75), (32.0, -25.0), 0.5)
        for hand in (PORT, STBD):
            nb += 1
            m.socket(f"torpedo.bow.{nb}", Vector((8.38, hand * 1.5, 1.3)) + Vector((math.cos(a7), hand * math.sin(a7), 0.0)) * 1.0, (math.cos(a7), hand * math.sin(a7), 0.0),
                     yard.half(8.38), "a torpedo leaves the tube beside her tower here, firing forward, toed out")
    else:
        # (the bow pair, set back in cheeks: a bulge about half a metre proud of her fine bow, from f 0.025 aft to f 0.08)
        tboat_bulge(yard, (PORT, STBD), (39.8, 0.9, 0.45), (1.0, 0.03, 0.0), lambda x_: 0.38 + 0.22 * smooth((39.8 - x_) / 4.6), 33.5, (0.05, 0.45), (55.0, -55.0),
                    -0.4, cap=0.22, bow=True)
        for hand in (PORT, STBD):
            nb += 1
            m.socket(f"torpedo.bow.{nb}", (40.8, hand * 0.9, 0.45), (1, 0, 0), "fore", "a torpedo leaves her bow here, from a cheek just over the waterline")
        # (abaft her tower, turned to fire aft, in bulges of the casing)
        tboat_bulge(yard, (PORT, STBD), (-10.06, 1.7, 1.36), (-math.cos(a7), math.sin(a7), 0.0), 0.34, -3.46, (0.9, 1.75), (32.0, -25.0), 0.5)
        for hand in (PORT, STBD):
            ns += 1
            d = Vector((-math.cos(a7), hand * math.sin(a7), 0.0))
            m.socket(f"torpedo.stern.{ns}", Vector((-10.06, hand * 1.45, 1.25)) + d * 1.0, tuple(d), yard.half(-10.06), "a torpedo leaves the tube beside her after casing here, firing aft")
        # (and one in her stern, over her rudder. The review of 2026-11-24: drawn as a tube of its own in the bridge's
        #  grey, it crossed her black boot topping and its lit top poked out under her dark counter at the waterline as
        #  a pale bullet. It is a fairing of her own skin now, as the bulges are: her stern comes down round the tube
        #  under the overhang of her counter, painted as her side is, with the shut cap in its after face)
        ns += 1
        xm, zc = -41.25, 0.62
        tboat_bulge(yard, (PORT, STBD), (xm, 0.0, zc), (-1.0, 0.0, 0.0), 0.4, -38.6, (0.0, zc), (-90.0, 90.0), -0.8, k=0.18, cap=0.22, bow=True, centre=True)
        m.socket(f"torpedo.stern.{ns}", (xm - 1.0, 0.0, zc), (-1, 0, 0), "aft", "a torpedo leaves her stern here")
    # the ASDIC dome under her forefoot (f 0.03-0.05)
    m.use("fore")
    m.lathe((37.9, 0.0, -3.35), -Z, [(0.0, 0.5), (0.65, 0.5), (0.85, 0.36), (0.95, 0.0)], "antifoul", 16 if fine else 6, caps=(True, False))
    return nb, ns


def tboat_deck(yard, crown, anchor):
    """What stands on a T boat's casing (the historian, 2026-11-24): the capstan aft, her hatches (the torpedo loading
    hatch forward set at a slant for the fish to slide down it), and her anchor in its recess, to starboard."""
    m, h = yard.m, yard.h
    cx = h.L * 0.5 - h.L * 0.88
    yard.on(cx).lathe((cx, 0, crown(cx) - 0.03), Z, [(0.0, 0.3), (0.05, 0.3), (0.1, 0.22), (0.36, 0.2), (0.4, 0.27), (0.48, 0.25), (0.5, 0.2)], "steel", 24)
    for hx in (h.L * 0.5 - h.L * f for f in (0.21, 0.62, 0.70)):
        yard.on(hx).lathe((hx, 0, crown(hx) - 0.03), Z, [(0.0, 0.42), (0.17, 0.42), (0.2, 0.38), (0.21, 0.3)], "upper", 28)
        m.lathe((hx, 0, crown(hx) + 0.17), Z, [(0.0, 0.035), (0.06, 0.035), (0.06, 0.14), (0.09, 0.14)], "steel", 12)
        m.rod((hx - 0.4, -0.18, crown(hx) + 0.12), (hx - 0.4, 0.18, crown(hx) + 0.12), 0.04, "steel", sides=8)       # (its hinge, abaft it)
    # the loading hatch: an oval coaming leaning aft, so that its mouth looks up and aft
    hx = h.L * 0.5 - h.L * 0.17
    lean = Vector((-math.sin(math.radians(32.0)), 0.0, math.cos(math.radians(32.0))))
    base = Vector((hx, 0.0, crown(hx) - 0.32))
    yard.on(hx).lathe(base, lean, [(0.0, 0.48), (0.55, 0.48), (0.6, 0.44), (0.62, 0.36)], "upper", 28)
    m.lathe(base + lean * 0.62, lean, [(0.0, 0.035), (0.06, 0.035), (0.06, 0.15), (0.09, 0.15)], "steel", 12)
    m.rod(base + lean * 0.5 + Vector((-0.5 * lean.z, -0.2, 0.5 * lean.x)), base + lean * 0.5 + Vector((-0.5 * lean.z, 0.2, 0.5 * lean.x)), 0.045, "steel", sides=8)
    # her anchor, stowed in its recess on her starboard bow
    ax, az = anchor
    p, n = h.side(ax, az, STBD)
    slot(yard.on(ax), p, n, 1.05, 0.66, lift=0.015)
    yaw = math.degrees(math.atan2(n.y, n.x)) + 90.0
    m.box(p + n * 0.05 + Z * 0.05, (0.12, 0.08, 0.5), "steel", yaw=yaw)            # (its shank)
    m.box(p + n * 0.06 - Z * 0.2, (0.66, 0.1, 0.14), "steel", yaw=yaw)             # (its crown and flukes)
    for s_ in (-1.0, 1.0):
        m.box(p + n * 0.06 - Z * 0.12 + Vector((-n.y, n.x, 0.0)) * (0.29 * s_), (0.1, 0.09, 0.2), "steel", yaw=yaw)


def tboat_wires(yard, front7, back7):
    """Her jumping wires (the historian, 2026-11-24): from a post 1.2 m high at her stem head up to the front of her
    periscope standard, and from its back down to a post at her stern; an insulator near each end (they are her
    wireless aerials as well as her guard against nets)."""
    m, h = yard.m, yard.h
    # her stem bar, from under water up her stem's line to her stem head (her two sides meet there in a fine edge)
    m.use("fore")
    zt = h.deck_z(h.x_stem + h.lean(1.0)) + 0.01
    zs = [-0.6 + (zt + 0.6) * i / 40 for i in range(41)]
    line = [Vector((_pchip(h.stem, z) - 0.012, 0.0, z)) for z in zs]
    rings = []
    for i, q in enumerate(line):
        t = (line[min(i + 1, 40)] - line[max(i - 1, 0)]).normalized()
        a = t.cross(Y).normalized()
        rings.append([q + (a * math.cos(2 * math.pi * k / 8) + Y * math.sin(2 * math.pi * k / 8)) * 0.034 for k in range(8)] if m.fine
                     else [q + (a * math.cos(2 * math.pi * k / 4) + Y * math.sin(2 * math.pi * k / 4)) * 0.034 for k in range(4)])
    m.skin(rings, lambda mid, n_: "antifoul" if mid.z < -0.27 else "boot" if mid.z < TBoatHull.BOOT - 0.01 else "hull", caps=(True, True))
    posts = []
    for x in (40.9, -40.4):                                  # (her stem head is a point: the post stands just abaft it)
        base = Vector((x, 0.0, yard.deck(x) - 0.05))
        top = base + Vector((-0.12 if x > 0 else 0.12, 0.0, 1.25))
        m.use(yard.half(x))
        m.rod(base, top, 0.06, "upper", rb=0.04, sides=8 if m.fine else 4)
        posts.append(top - Z * 0.05)
    for a, b in ((posts[0], Vector((front7 - 0.02, 0.0, 7.0))), (Vector((back7 + 0.02, 0.0, 7.0)), posts[1])):
        yard.wire(a, b, 0.02)
        if m.fine:
            d = (b - a).normalized()
            for at in (a + d * 1.3, b - d * 1.3):
                m.use(yard.half(at.x))
                insulator(m, at, d)


# ---- Japan's fleet boat (the Type C1, I-16 class: the historian, 2026-11-24) ---------------------------------------
# Places along her are the historian's, as shares of her length from her stem head (`kd_x`).

KD_L = 109.3


def kd_x(f):
    """Metres forward of her middle at the share `f` of her length from her stem head."""
    return KD_L * 0.5 - KD_L * f


def _kd_outward_closed(plan):
    """A closed plan of (x, y): its points and the level way out at each."""
    pts = [Vector((q[0], q[1], 0.0)) for q in plan]
    n = len(pts)
    mid = sum(pts, Vector()) / n
    outs = []
    for i, q in enumerate(pts):
        along = pts[(i + 1) % n] - pts[i - 1]
        o = Vector((along.y, -along.x, 0.0)).normalized()
        outs.append(o if o.dot(q - mid) > 0 else -o)
    return pts, outs, mid


def kd_tower(yard, Z0, marks, rng):
    """Her fairwater (the historian, 2026-11-24): long, low and streamlined, 10.4 m from its rounded front, which leans
    back 17 degrees, to its after end, slab-sided and a little narrower aft (2.8 m across at its front, 2.6 at its after
    end); round its top the bridge screen, 3.6 m over the casing round the bridge and 2.95 m abaft it, its lip turned
    out as a wind deflector, the bridge's floor 2.55 m up inside it; a step down abaft it to the railed platform of the
    twin 25 mm gun, its floor 1.75 m up inside a solid bulwark; and abaft that a low faired tail that dies into the
    casing. No shears, no bars, no spray deflector. Plated and riveted, a row of small holes along its foot, the foot
    flared into the casing. Returns what the rest of her is hung from (a dict)."""
    m, h = yard.m, yard.h
    fine = m.fine
    stains, pale, dark = marks
    key = lambda v: (round(v.x, 3), round(v.y, 3), round(v.z, 3))
    X0, X1 = kd_x(0.385), kd_x(0.48)                          # (12.57, 2.19)
    HB, HA, NOSE = 1.4, 1.3, 2.4
    TOP_F, TOP_A, FLOOR = Z0 + 3.6, Z0 + 2.95, Z0 + 2.55
    RAKE = 0.3
    XS = X0 - NOSE                                             # (where the round of its front begins)

    def top_of(x):
        return TOP_A + (TOP_F - TOP_A) * smooth((x - 6.3) / 2.0)

    def lean_of(x):                                            # (how much of the front's rake a point of the plan takes)
        return smooth((x - (XS - 1.0)) / (NOSE + 1.0))

    def half_main(x):
        return HA + (HB - HA) * min(max((x - X1) / (XS - X1), 0.0), 1.0)
    rc = 0.3
    plan = [(X1 + rc + rc * math.cos(math.radians(d)), HA - rc + rc * math.sin(math.radians(d))) for d in (180, 150, 120)]
    n_side = 14 if fine else 4
    for i in range(n_side + 1):
        x = X1 + rc + (XS - X1 - rc) * i / n_side
        plan.append((x, half_main(x)))
    steps = 24 if fine else 6
    for i in range(1, steps):
        a = math.pi * 0.5 - math.pi * i / steps
        plan.append((XS + NOSE * math.cos(a), HB * math.sin(a)))
    plan += [(px, -py) for px, py in reversed(plan[3:3 + n_side + 1])]
    plan += [(X1 + rc + rc * math.cos(math.radians(d)), -(HA - rc) + rc * math.sin(math.radians(d))) for d in (240, 210, 180)]
    pts, outs, _ = _kd_outward_closed(plan)
    npl = len(pts)
    is_aft = [q.x < X1 + 0.02 and abs(q.y) < HA - rc + 0.01 for q in pts]

    def at(i, z):
        q = pts[i]
        return Vector((q.x - RAKE * (z - Z0) * lean_of(q.x), q.y, z))
    m.use(yard.half(X0))
    shares = [0.0, 0.06, 0.14, 0.25, 0.38, 0.52, 0.66, 0.8, 0.9] if fine else [0.0, 0.5]
    rings = []
    for s in shares:
        rings.append([at(i, Z0 + (top_of(pts[i].x) - Z0 - 0.18) * s / shares[-1] if s else Z0) for i in range(npl)])
    rings.append([at(i, top_of(pts[i].x) - 0.18) for i in range(npl)])
    lip = [0.0 if is_aft[i] else 0.075 for i in range(npl)]
    rings.append([at(i, top_of(pts[i].x)) + outs[i] * lip[i] for i in range(npl)])
    m.skin(rings, "upper", closed=True)
    t_out = rings[-1]
    t_in = [at(i, top_of(pts[i].x)) - outs[i] * 0.06 for i in range(npl)]
    f_in = [at(i, FLOOR) - outs[i] * 0.06 for i in range(npl)]
    m.add(t_out + t_in, [(i, (i + 1) % npl, npl + (i + 1) % npl, npl + i) for i in range(npl)], "upper", False, lambda q: Z)
    m.skin([f_in, t_in], "upper", closed=True, inside=True)
    c_ = sum(f_in, Vector()) / npl
    m.add(f_in + [c_], [(i, (i + 1) % npl, npl) for i in range(npl)], "bridge", False, lambda q: Z)

    # ---- the step abaft it: the platform of the twin 25 mm gun, a solid bulwark round it and a rail over that
    PLAT = Z0 + 1.75
    PB = PLAT + 0.45
    PA, PH, pr = kd_x(0.52), HA - 0.05, 0.55                  # (its after end, its half breadth, the round of its after corners)
    pplan = [(X1 + 0.3, PH)] + [(PA + pr + pr * math.cos(math.radians(d)), PH - pr + pr * math.sin(math.radians(d))) for d in range(90, 181, 15 if fine else 45)]
    pplan += [(px, -py) for px, py in reversed(pplan)]
    pp, po, _ = _kd_outward_closed(pplan)
    npp = len(pp)
    prings = [[q + Z * z for q in pp] for z in ((Z0, Z0 + 0.5, Z0 + 1.1, PB - 0.12, PB) if fine else (Z0, PB))]
    m.use(yard.half(PA))
    m.skin(prings, "upper", closed=True)
    pin_t = [q - o * 0.05 + Z * PB for q, o in zip(pp, po)]
    pin_f = [q - o * 0.05 + Z * PLAT for q, o in zip(pp, po)]
    m.add(prings[-1] + pin_t, [(i, (i + 1) % npp, npp + (i + 1) % npp, npp + i) for i in range(npp)], "upper", False, lambda q: Z)
    m.skin([pin_f, pin_t], "upper", closed=True, inside=True)
    pc = sum(pin_f, Vector()) / npp
    m.add(pin_f + [pc], [(i, (i + 1) % npp, npp) for i in range(npp)], "bridge", False, lambda q: Z)

    # ---- the tail: from under the platform's after end, sloping and narrowing down into the casing
    TT = kd_x(0.56)                                           # (where it dies into the casing: -6.56)
    tail_top = lambda x: Z0 + 0.06 + (PLAT - 0.02 - Z0 - 0.06) * min(max((x - TT) / (PA - TT), 0.0), 1.0) ** 0.85
    tail_half = lambda x: max(0.22, 0.22 + (PH - 0.12 - 0.22) * min(max((x - TT) / (PA - TT), 0.0), 1.0) ** 0.55)

    def tail_sec(x, fine_=fine):
        """The tail's section at x: from its foot on her port side up, over its crown and down to its starboard foot.
        (Its foot is flared by the ring that runs round the whole tower's foot, below.)"""
        half_, top_ = tail_half(x), tail_top(x)
        rcor = min(0.5, (top_ - Z0) * 0.6, half_ * 0.8)
        low_ = Z0 + min(0.12, (top_ - Z0) * 0.3)
        sec = [Vector((x, half_, Z0 - 0.04)), Vector((x, half_, Z0 + 0.03 * min(1.0, (top_ - Z0) / 0.4))), Vector((x, half_, low_))]
        for k in range(1, 3):
            sec.append(Vector((x, half_, low_ + (top_ - rcor - low_) * k / 2.0)))
        for k in range(1, 6 if fine_ else 3):
            a = math.pi * 0.5 * k / (6 if fine_ else 3)
            sec.append(Vector((x, half_ - rcor + rcor * math.cos(a), top_ - rcor + rcor * math.sin(a))))
        sec.append(Vector((x, half_ * 0.4, top_)))
        sec.append(Vector((x, 0.0, top_)))
        return sec + [Vector((q.x, -q.y, q.z)) for q in reversed(sec[:-1])]
    secs = []
    nx = 16 if fine else 4
    for i in range(nx + 1):
        secs.append(tail_sec(PA + 0.7 - (PA + 0.7 - TT) * i / nx))
    m.use(yard.half(TT))
    m.skin(secs, "upper", caps=(False, True), closed=False)

    # ---- the foot of the main body, and of the platform and the tail as one, curving out into the casing (rust gathers in it).
    #  (The review of 2026-11-24: the platform's foot ran into the tail's side and ended there square and bright; it now runs
    #  on round the tail's foot to its end, lower where the tail is low)
    a_j = math.asin(min(1.0, (tail_half(PA) - (PH - pr)) / pr))            # (where the platform's after corner meets the tail's side)
    x_j = PA + pr + pr * math.cos(math.pi - a_j)
    tplan = [(X1 + 0.3, PH)] + [(PA + pr + pr * math.cos(math.radians(d)), PH - pr + pr * math.sin(math.radians(d)))
                                for d in range(90, int(180 - math.degrees(a_j)), 8)]
    xt_ = x_j - 0.15
    while xt_ > TT + 0.05:
        tplan.append((xt_, tail_half(xt_)))
        xt_ -= 0.3 if fine else 1.2
    tplan += [(TT, tail_half(TT)), (TT - 0.14, tail_half(TT) * 0.55), (TT - 0.19, 0.0)]
    tplan += [(px_, -py_) for px_, py_ in reversed(tplan[:-1])]
    if fine:
        for plan_, part_x in ((plan, X0), (tplan, PA)):
            total, where = walk(plan_)
            steps_ = 96 if plan_ is plan else 220
            ring = [where(total * i / float(steps_)) for i in range(steps_)]
            if plan_ is plan:
                ring = [(q, o) for q, o in ring if not (q.x < X1 + 0.05 and abs(q.y) < HA - 0.1)]
            else:
                ring = [(q, o) for q, o in ring if q.x < X1 - 0.05]
            first = len(m.verts)
            m.use(yard.half(part_x))
            lines = []
            for reach, up in ((0.12, -0.03), (0.06, 0.02), (0.022, 0.08), (0.0, 0.2)):
                row = []
                for q, o in ring:
                    k_ = 1.0 if q.x > x_j else min(1.0, max(0.05, (tail_top(q.x) - Z0 - 0.02) / 0.32))     # (low round the tail's end)
                    row.append(Vector((q.x + o.x * reach * (0.5 + 0.5 * k_), q.y + o.y * reach * (0.5 + 0.5 * k_), Z0 - 0.03 + (up + 0.03) * k_)))
                lines.append(row)
            m.skin(lines, "upper", closed=False)
            for v in m.verts[first:]:
                stains[key(v)] = 0.22 * min(1.0, max(0.0, 1.0 - (v.z - Z0) / 0.2)) * (0.5 + 0.5 * math.sin(v.x * 2.3 + v.y * 1.7))
                dark[key(v)] = 0.1 * stains[key(v)]
                pale[key(v)] = 0.05 + 0.04 * math.sin(v.x * 1.1 + v.y * 2.9)

    # ---- plating: seams round it and up it, a row of rivets beside each; on the tail a seam along its crown and three butts
    if fine:
        rk = lambda x_, z_: -RAKE * (z_ - Z0) * lean_of(x_)
        plating(m.use(yard.half(X0)), plan, Z0 + 0.22, Z0 + 2.8, [Z0 + 0.95, Z0 + 1.95], every=1.45, rake=rk, skip=((X1 - 1.0, X1 + 0.05),))
        plating(m.use(yard.half(PA)), [q for q in pplan if q[0] < X1 - 0.05] + [(X1 - 0.05, -PH)], Z0 + 0.22, PB - 0.12, [Z0 + 0.95], every=1.45)
        # (the review of 2026-11-24: the tail, the largest single surface of her upperworks, was a bare smooth wedge, "a plastic
        #  nose cone")
        m.use(yard.half(TT))
        crown_ = []
        xt_ = x_j - 0.1
        while xt_ > TT + 0.25:
            crown_.append(xt_)
            xt_ -= 0.2
        slope_ = lambda x_: (tail_top(x_ + 0.05) - tail_top(x_ - 0.05)) / 0.1
        m.strip([Vector((x_, 0.0, tail_top(x_))) for x_ in crown_], [Vector((-slope_(x_), 0.0, 1.0)).normalized() for x_ in crown_], 0.011, "seam", 0.006)
        for xb_ in (-3.05, -4.25, -5.4):
            sec_ = [q for q in tail_sec(xb_) if q.z > Z0 + 0.06]
            nrm_ = []
            for j_, q in enumerate(sec_):
                d_ = sec_[min(j_ + 1, len(sec_) - 1)] - sec_[max(j_ - 1, 0)]
                o_ = d_.cross(X).normalized()
                nrm_.append(o_ if o_.dot(q - Vector((xb_, 0.0, Z0))) > 0 else -o_)
            m.strip(sec_, nrm_, 0.011, "seam", 0.006)
            total_ = sum((b_ - a_).length for a_, b_ in zip(sec_, sec_[1:]))
            d_, j_, gone = 0.07, 0, 0.0
            while d_ < total_ - 0.05:                         # (a rivet every 14 cm, either side of the butt)
                while j_ < len(sec_) - 2 and gone + (sec_[j_ + 1] - sec_[j_]).length < d_:
                    gone += (sec_[j_ + 1] - sec_[j_]).length
                    j_ += 1
                a_, b_ = sec_[j_], sec_[j_ + 1]
                f_ = min(1.0, max(0.0, (d_ - gone) / max((b_ - a_).length, 1e-6)))
                q = a_.lerp(b_, f_)
                n_ = nrm_[j_].lerp(nrm_[j_ + 1], f_).normalized()
                t_ = (b_ - a_).normalized()
                for dx in (-0.045, 0.045):
                    c_ = q + X * dx + n_ * 0.007
                    m.add([c_ - X * 0.015, c_ - t_ * 0.015, c_ + X * 0.015, c_ + t_ * 0.015], [(0, 1, 2, 3)], "seam", False, lambda w_, o=n_: o)
                d_ += 0.14

    # ---- the painted-out number: a patch of fresher black on each side, a ghost of it in close-ups
    gx0, gx1, gz0, gz1 = 4.95, 7.85, Z0 + 1.05, Z0 + 1.95
    if fine:
        for hand in (PORT, STBD):
            ya, yb = hand * half_main(gx0), hand * half_main(gx1)
            o = Vector((-(yb - ya), (gx1 - gx0), 0.0)).normalized() * hand
            o = o if o.y * hand > 0 else -o
            grid = [[Vector((x_, ya + (yb - ya) * (x_ - gx0) / (gx1 - gx0), z_)) + o * 0.004 for x_ in (gx0, (gx0 + gx1) * 0.5, gx1)] for z_ in (gz0, gz1)]
            m.sheet(grid, "ghost", o, smooth=False)

    # ---- the row of small round holes along the foot, on round the tail's sides, and the rust that weeps from them
    #  (the review of 2026-11-24: a weep's darkening is her black, so on her it only cancels the rust: hers are rust, with
    #  hardly any darkening, lighter and warmer than the paint)
    holes = []
    tail_out = lambda x_, hand: Vector((-(tail_half(x_ + 0.05) - tail_half(x_ - 0.05)) / 0.1, hand, 0.0)).normalized()
    if fine:
        hx_ = PA + pr + 0.2
        while hx_ < XS - 0.3:
            if not (X1 - 0.35 < hx_ < X1 + 0.5):
                holes.append(hx_)
            hx_ += 0.46
        tholes = []
        hx_ = x_j - 0.25
        while tail_top(hx_) - Z0 > 0.95:
            tholes.append(hx_)
            hx_ -= 0.46
        longs = {hand: set(random.Random(61 + (5 if hand > 0 else 2)).sample(range(len(holes)), 2)) for hand in (PORT, STBD)}
        for k_hole, hx_ in enumerate(holes + tholes):
            on_tail = k_hole >= len(holes)
            for hand in (PORT, STBD):
                yw = half_main(hx_) if hx_ > X1 else PH if not on_tail else tail_half(hx_)
                o_ = tail_out(hx_, hand) if on_tail else Vector((0.0, hand, 0.0))
                at_ = Vector((hx_, hand * yw, Z0 + 0.34))
                slot(m.use(yard.half(hx_)), at_, o_, 0.11, 0.11, lift=0.008)
                own = random.Random(int(hx_ * 131.0) + (5 if hand > 0 else 2) + 77)
                luck = own.random()
                if not on_tail and k_hole in longs[hand]:
                    long_, wide_, rust_ = own.uniform(0.3, 0.38), own.uniform(0.035, 0.05), own.uniform(0.75, 1.0)
                elif luck < (0.5 if not on_tail else 0.62):
                    continue
                else:
                    long_ = own.uniform(0.08, 0.14) if luck > 0.85 else own.uniform(0.03, 0.08)
                    wide_, rust_ = own.uniform(0.022, 0.035), own.uniform(0.35, 0.65)
                zt_ = Z0 + 0.28
                way = [(0.0, zt_ - long_ * t_, t_) for t_ in (0.0, 0.25, 0.5, 0.75, 1.0)]
                got = m.ribbon([at_ - Z * (Z0 + 0.34) + o_ * r_ + Z * z_ for r_, z_, _ in way], [o_] * len(way), wide_, "upper", 0.003,
                               taper=lambda q_: max(0.06, 1.0 - q_) ** 1.2, core=0.6)
                for i, (_, z_, s_) in enumerate(way):
                    fade = rust_ * (1.0 - s_) ** 1.2
                    for j, (wet, black) in enumerate(((0.0, 0.0), (0.45, 0.05), (0.75, 0.1), (0.45, 0.05), (0.0, 0.0))):
                        v = got[j][i]
                        stains[key(v)], dark[key(v)] = wet * fade, black * fade

    # ---- salt. (The review of 2026-11-24: her tower read clean from the battle camera.) First two to four patches low along each
    #  side, over the holes and their weeps, each its own length (1.5 to 4 m), the gaps between uneven, the tops wandering and
    #  each at its own height, one of them fainter (the first were three of a size, evenly spaced: "a stencilled row"); then a
    #  few broad faint runs down from the lip of the screen, two or three of them on down to the foot between the patches; and
    #  on the tail's flanks a run or two (none on the painted-out number)
    if fine:
        for hand in (PORT, STBD):
            xa_, xz_ = PA + pr + 0.3, XS - 0.2
            patches, x_ = [], xa_ + rng.uniform(0.0, 1.0)
            while x_ < xz_ - 1.4:
                long = min(rng.uniform(1.5, 4.0), xz_ - x_)
                if x_ < X1 + 0.6 < x_ + long:                     # (not across the step at the main body's after corner)
                    if X1 - 0.4 - x_ > 1.2:
                        long = X1 - 0.4 - x_
                    else:
                        x_ = X1 + 0.6
                        long = min(long, xz_ - x_)
                if long >= 1.2:
                    patches.append([x_, long, rng.uniform(0.7, 1.0)])
                x_ += long + rng.uniform(0.5, 2.8)
            faint = rng.randrange(max(1, len(patches)))
            for j, (xs_, long, top_h) in enumerate(patches):
                nst = max(4, int(long / 0.25))
                ph1, ph2 = rng.uniform(0.0, 6.3), rng.uniform(0.0, 6.3)
                peak = rng.uniform(0.1, 0.14) if j == faint else rng.uniform(0.15, 0.26)     # (at 0.22 to 0.36 they read as pale blobs)
                xs = [xs_ + long * k / nst for k in range(nst + 1)]
                tops = [Z0 + top_h + 0.1 * math.sin(xx * 1.9 + ph1) + 0.06 * math.sin(xx * 4.3 + ph2) for xx in xs]
                bot_ = Z0 + 0.46
                ys_ = [hand * (half_main(xx) if xx > X1 else PH) for xx in xs]
                lines = [[Vector((xx, yy, bot_ + (tz - bot_) * f_)) for xx, yy, tz in zip(xs, ys_, tops)] for f_ in (1.0, 0.62, 0.28, 0.0)]
                m.use(yard.half(xs_))
                got = m.bands(lines, [Vector((0.0, hand, 0.0))] * len(xs), "upper", 0.003)
                for k, xx in enumerate(xs):
                    t_ = k / nst
                    v_ = peak * math.sin(math.pi * t_) ** 0.9 * (0.75 + 0.25 * math.sin(xx * 2.7 + ph2))
                    pale[key(got[1][k])], pale[key(got[2][k])] = 0.65 * v_, v_
            # (the long runs, to the foot: in the gaps between the patches, clear of the painted-out number and of the step)
            gaps = [(a_ + 0.3, b_ - 0.3) for a_, b_ in zip([X1 + 0.6] + [xs_ + long for xs_, long, _ in patches],
                                                         [xs_ for xs_, long, _ in patches] + [XS - 0.5])]
            spots = []
            for a_, b_ in gaps:
                for xx in (a_ + (b_ - a_) * f_ for f_ in (0.3, 0.7)):
                    if a_ < xx < b_ and not (gx0 - 0.35 < xx < gx1 + 0.35) and not (X1 - 0.5 < xx < X1 + 0.7) and not 3.0 < xx < 3.75:
                        spots.append(xx)
            rng.shuffle(spots)
            to_foot = []
            for xx in spots:
                if len(to_foot) < rng.randint(1, 2) and all(abs(xx - f_) > 1.0 for f_ in to_foot):
                    to_foot.append(xx)
            runs = [(xx, True) for xx in to_foot]
            # (the third review: seven or eight a side, one a plate, evenly spaced, short, narrow and bright, read as white
            #  icicles with straight sides, and the runs to the foot as pale pinstripes. Now two to four a side, broad (0.3 to
            #  0.5 m across) and faint, each its own length (0.8 to 2.5 m), palest a quarter of the way down, thinning to
            #  nothing at its edges over seven lines and narrowing only over its last third; the runs to the foot wider and
            #  fainter still)
            x_ = X1 + 0.6 + rng.uniform(0.0, 0.8)
            while x_ < XS - 0.4 and len(runs) - len(to_foot) < 3:
                wide = rng.uniform(0.15, 0.25)
                if rng.random() < 0.65 or any(abs(x_ - f_) < wide * 2.0 + 0.45 for f_ in to_foot) or any(abs(x_ - r_) < wide * 2.0 + 0.6 for r_, _ in runs):
                    x_ += rng.uniform(0.5, 0.9)
                    continue
                runs.append((x_, False))
                x_ += wide * 2.0 + rng.uniform(0.5, 1.2)
            lengths = []
            for x_, foot_ in runs:
                wide = rng.uniform(0.2, 0.3) if foot_ else rng.uniform(0.15, 0.25)
                top_ = top_of(x_) - 0.22
                if foot_:
                    long = top_ - (Z0 + 0.45)
                else:
                    low_ = gz1 + 0.08 if gx0 - wide - 0.1 < x_ < gx1 + wide + 0.1 else Z0 + 0.6
                    low_ = max([low_] + [Z0 + th_ + 0.24 for xs_, long_p, th_ in patches if xs_ - wide - 0.1 < x_ < xs_ + long_p + wide + 0.1])
                    long = rng.uniform(0.8, 2.5)
                    for _ in range(6):                    # (no two of a length)
                        if all(abs(long - l_) > 0.25 for l_ in lengths):
                            break
                        long = rng.uniform(0.8, 2.5)
                    long = min(long, top_ - low_)
                lengths.append(long)
                if long < 0.5:
                    continue
                m.use(yard.half(x_))
                yw = hand * (half_main(x_) if x_ > X1 else PH)
                o = Vector((0.0, hand, 0.0))
                nst = max(9, int(long / 0.15) + 1)
                wob = rng.uniform(0.0, 6.3)
                widths = [wide * (1.0 + 0.12 * math.sin(n_ * 1.3 + wob)) * (1.0 if n_ / (nst - 1.0) < 0.67 else 1.0 - 0.8 * ((n_ / (nst - 1.0) - 0.67) / 0.33) ** 1.2)
                          for n_ in range(nst)]
                lines_ = [[Vector((x_ + w_ * f_, yw, top_ - long * n_ / (nst - 1.0))) for n_, w_ in enumerate(widths)] for f_ in (-1.0, -0.66, -0.33, 0.0, 0.33, 0.66, 1.0)]
                got = m.bands(lines_, [o] * nst, "upper", 0.003)
                peak = rng.uniform(0.12, 0.18) if foot_ else rng.uniform(0.15, 0.25)
                for n_ in range(nst):
                    t_ = n_ / (nst - 1.0)
                    v_ = peak * ((0.5 + 0.5 * t_ / 0.25) if t_ <= 0.25 else (1.0 - (t_ - 0.25) / 0.75) ** (1.2 if not foot_ else 0.9))
                    for j, sh_ in enumerate((0.0, 0.3, 0.75, 1.0, 0.75, 0.3, 0.0)):
                        pale[key(got[j][n_])] = v_ * sh_
            # (on the tail's flank: a run or two from near its top down to just over its holes, between them)
            m.use(yard.half(TT))
            for xx in rng.sample([x_j - 0.48, x_j - 1.4, x_j - 2.3], rng.randint(1, 2)):
                o = tail_out(xx, hand)
                top_ = tail_top(xx) - min(0.5, (tail_top(xx) - Z0) * 0.6) - 0.02
                if top_ - (Z0 + 0.45) < 0.2:
                    continue
                yw = hand * tail_half(xx)
                nst = 9
                got = m.ribbon([Vector((xx, yw, top_ - (top_ - Z0 - 0.45) * n_ / (nst - 1.0))) for n_ in range(nst)], [o] * nst, rng.uniform(0.1, 0.15), "upper", 0.003,
                               taper=lambda t_: 1.0 - 0.7 * t_ ** 1.3, core=0.5)
                peak = rng.uniform(0.18, 0.26)
                for n_ in range(nst):
                    t_ = n_ / (nst - 1.0)
                    v_ = peak * ((0.5 + 0.5 * t_ / 0.25) if t_ <= 0.25 else (1.0 - (t_ - 0.25) / 0.75) ** 1.2)
                    pale[key(got[2][n_])] = v_
                    pale[key(got[1][n_])] = pale[key(got[3][n_])] = 0.45 * v_

    # ---- on her bridge: the hatch, the sight and the big binoculars, voice pipes, the compass, the D/F loop
    m.use(yard.half(X0))
    xp1, xp2 = 10.55, 9.3                                     # (the attack periscope forward, the search periscope abaft it)
    if fine:
        m.lathe((4.1, 0, FLOOR), Z, [(0.0, 0.38), (0.12, 0.38), (0.15, 0.32)], "upper", 16)               # (the hatch down into her)
        m.lathe((4.1, 0, FLOOR + 0.12), Z, [(0.0, 0.03), (0.07, 0.03), (0.07, 0.13), (0.1, 0.13)], "steel", 10)
        m.rod((3.7, -0.2, FLOOR + 0.1), (3.7, 0.2, FLOOR + 0.1), 0.04, "steel", sides=8)
        sx = X0 - RAKE * (TOP_F - Z0) - 0.45                  # (the torpedo sight on its post at the screen's front)
        m.rod((sx, 0, FLOOR), (sx, 0, TOP_F - 0.12), 0.06, "upper", sides=8)
        m.box((sx, 0, TOP_F - 0.08), (0.16, 0.3, 0.07), "upper")
        for hand in (PORT, STBD):
            m.rod((sx - 0.15, hand * 0.08, TOP_F + 0.01), (sx + 0.15, hand * 0.08, TOP_F + 0.01), 0.05, "steel", rb=0.062, sides=8)
        for hand in (PORT, STBD):                             # (the big binoculars on their posts, one each side of the sight)
            bx, by = 10.0, hand * 0.82
            m.rod((bx, by, FLOOR), (bx, by, TOP_F - 0.05), 0.05, "upper", sides=8)
            m.box((bx, by, TOP_F - 0.02), (0.16, 0.36, 0.08), "steel")
            for s_ in (-1.0, 1.0):
                m.rod((bx - 0.3, by + s_ * 0.12, TOP_F + 0.1), (bx + 0.36, by + s_ * 0.12, TOP_F + 0.1), 0.065, "steel", rb=0.075, sides=10)
                m.disc((bx + 0.365, by + s_ * 0.12, TOP_F + 0.1), (1, 0, 0), 0.06, "glass", 8)
            m.rod((11.0, hand * 0.45, FLOOR), (11.0, hand * 0.45, TOP_F - 0.25), 0.035, "steel", sides=6)          # (voice pipes)
            m.lathe((11.0, hand * 0.45, TOP_F - 0.25), Z, [(0.0, 0.05), (0.08, 0.06), (0.11, 0.035)], "brass", 8)
            m.box((8.4, hand * (half_main(8.4) + 0.04), FLOOR + 0.62), (0.14, 0.08, 0.16), "steel")                 # (her side lights)
            m.disc((8.4, hand * (half_main(8.4) + 0.085), FLOOR + 0.62), (0, hand, 0), 0.05, "glass", 8)
        m.lathe((8.6, -0.62, FLOOR), Z, [(0.0, 0.15), (0.8, 0.15), (0.84, 0.19), (0.97, 0.12)], "upper", 10)      # (the compass)
        m.lathe((8.6, -0.62, FLOOR + 0.97), Z, [(0.0, 0.12), (0.06, 0.06)], "brass", 10)
        for k, wx in enumerate((-0.32, 0.32)):                # (the lookout's window pair in its front)
            q = Vector((X0 - RAKE * 2.6, wx, Z0 + 2.6))
            m.box(q + X * 0.01, (0.04, 0.26, 0.15), "black", pitch=-17.0)
        # the D/F loop on a short post on the after part of the bridge
        dfx = kd_x(0.43)
        m.rod((dfx, 0.35, FLOOR), (dfx, 0.35, TOP_A + 0.75), 0.04, "upper", sides=8)
        hoop(m, (dfx, 0.35, TOP_A + 1.15), Y, 0.4, 0.022, "steel", sides=18)
        # rungs up her port side, from the casing to the bridge, abaft the patch
        rz = Z0 + 0.45
        while rz < TOP_A - 0.15:
            m.rod((3.2, HA + 0.07, rz), (3.55, HA + 0.07, rz), 0.016, "steel", sides=4)
            for rx in (3.2, 3.55):
                m.rod((rx, HA + 0.07, rz), (rx, HA - 0.03, rz), 0.012, "steel", sides=3, caps=(False, False))
            rz += 0.3
        # the ladder from the platform up the step to the bridge
        ladder(m, (X1, 0.55, PLAT), TOP_A - 0.05, (-1, 0, 0))
        # (the review of 2026-11-24: the after half of her bridge was open to the knee inside its low coaming, "a bare flat
        #  roof with a lip". A rail on the coaming along both its sides, waist high, as on the platform below; to port a gap
        #  where the rungs come up her side)
        for hand in (PORT, STBD):
            for xa_, xb_ in (((2.3, 2.95), (3.8, 6.2)) if hand == PORT else ((2.3, 6.2),)):
                railing(m, [Vector((xa_, hand * (half_main(xa_) - 0.03), TOP_A)), Vector((xb_, hand * (half_main(xb_) - 0.03), TOP_A))], high=0.65, every=0.9)

    # ---- her periscopes, bare out of the bridge's floor, one behind the other
    for i, (px, r_, head) in enumerate(((xp1, 0.085, TOP_F + 1.5), (xp2, 0.12, TOP_F + 2.3))):
        if fine:
            m.use(yard.half(px))
            m.lathe((px, 0, FLOOR), Z, [(0.0, r_ + 0.11), (0.06, r_ + 0.11), (0.09, r_ + 0.06), (0.42, r_ + 0.05), (0.46, r_ + 0.075), (0.52, r_ + 0.075), (0.55, r_ + 0.03)], "steel", 14)
        pn = m.part(f"periscope.{i + 1}", yard.half(px), (px, 0, TOP_F + 0.4), slide=(0, 0, 1), slide_limits=[0.0, 4.2], kind="slide",
                    note="a periscope: slides up out of her" + (" (the attack periscope)" if i == 0 else " (the search periscope)"))
        m.use(pn)
        m.rod((px, 0, FLOOR - 2.0), (px, 0, head), r_, "steel", sides=12 if fine else 6)
        if fine:
            if i == 0:
                m.lathe((px, 0, head), Z, [(0.0, r_), (0.08, r_ * 0.72), (0.3, r_ * 0.55), (0.35, r_ * 0.25)], "steel", 10)
                m.disc((px + r_ * 0.57, 0, head + 0.22), (1, 0, 0), r_ * 0.38, "glass", 8)
            else:
                m.lathe((px, 0, head), Z, [(0.0, r_), (0.06, r_ * 1.08), (0.3, r_ * 1.08), (0.36, r_ * 0.45)], "steel", 12)
                m.disc((px + r_ * 1.1, 0, head + 0.19), (1, 0, 0), r_ * 0.5, "glass", 8)
        else:
            m.box((px + 0.03, 0, head + 0.15), (0.2, 0.18, 0.3), "steel")
        m.socket(f"periscope.{i + 1}", (px, 0, head + 0.3), (0, 0, 1), pn, "the periscope's head: its feather of spray starts here when she runs just under")

    # ---- on the platform: the twin 25 mm, its rail, the staff her ensign is hoisted on, the after wire's post
    kd_twin25(yard, kd_x(0.5), 0.0, PLAT, facing=180.0, lift=12.0)
    m.use(yard.half(PA))
    if fine:
        rail = [q - o * 0.03 + Z * PB for q, o in zip(pp, po) if q.x < X1 - 0.1]
        for hand in (PORT, STBD):                            # (and along its straight sides, back to the step)
            xr = X1 - 0.15
            while xr > PA + pr + 0.2:
                rail.append(Vector((xr, hand * (PH - 0.03), PB)))
                xr -= 0.9
        rail.sort(key=lambda q: math.atan2(q.y, q.x - (PA + 1.6)) % (2.0 * math.pi))
        railing(m, rail, high=0.65, every=0.9)
        for a, b in zip(pp, pp[1:]):                          # (the bulwark's rounded capping)
            if a.x < X1 and b.x < X1:
                m.rod(a + Z * (PB + 0.02) - (a - pc).normalized() * 0.0, b + Z * (PB + 0.02), 0.035, "upper", sides=6, caps=(False, False))
    ens = Vector((PA + 0.35, -(PH - 0.35), PB))
    m.rod(ens, ens + Vector((-0.06, 0.0, 1.9)), 0.03, "upper", sides=5)
    m.socket("ensign", ens + Vector((-0.06, 0.0, 1.75)), (-1, 0, 0), yard.half(PA), "her ensign is hoisted on a staff at the after end of her bridge (on meeting a friendly ship)")
    aft_post = Vector((PA + 0.12, 0.0, PB + 0.62))
    m.rod(Vector((PA + 0.15, 0.0, PB - 0.1)), aft_post, 0.045, "upper", rb=0.035, sides=8)
    fore_post = Vector((X0 - RAKE * (TOP_F - Z0) + 0.06, 0.0, TOP_F + 0.42))
    m.use(yard.half(X0))
    m.rod(Vector((X0 - RAKE * (TOP_F - Z0) - 0.04, 0.0, TOP_F - 0.25)), fore_post, 0.05, "upper", rb=0.035, sides=8)
    return {"x0": X0, "x1": X1, "z0": Z0, "top_f": TOP_F, "top_a": TOP_A, "floor": FLOOR, "plat": PLAT, "pa": PA, "tail": TT, "tail_top": tail_top,
            "fore_post": fore_post, "aft_post": aft_post, "half": half_main, "plan": plan, "holes": holes, "ghost": (gx0, gx1)}


def kd_twin25(yard, x, y, z, facing=180.0, lift=12.0):
    """Her twin 25 mm Type 96 (the historian, 2026-11-24): an open pedestal, a seat each side for the two layers, the two
    guns side by side 0.25 m apart, barrels 1.5 m long with their flash hiders, each with its 15-round box magazine
    standing on top of it (never a drum), and a ring sight over them. Gives the socket aa.N at the muzzles."""
    m = yard.on(x)
    fine = m.fine
    a, e = math.radians(facing), math.radians(lift)
    flat = Vector((math.cos(a), math.sin(a), 0.0))
    side = Vector((-math.sin(a), math.cos(a), 0.0))
    f = (flat * math.cos(e) + Z * math.sin(e)).normalized()
    up = f.cross(side)
    if up.z < 0:
        up = -up
    m.lathe((x, y, z), Z, [(0.0, 0.36), (0.05, 0.36), (0.09, 0.2), (0.62, 0.16), (0.68, 0.24), (0.74, 0.24)], "upper", 14 if fine else 6)
    c = Vector((x, y, z + 1.02))
    m.box(c - Z * 0.2, (0.42, 0.6, 0.12), "upper", yaw=facing)                         # (the cradle's yoke)
    for s_ in (-1.0, 1.0):
        m.box(c + side * s_ * 0.27 - Z * 0.05, (0.3, 0.05, 0.32), "upper", yaw=facing)
    for s_ in (-1.0, 1.0):
        g = c + side * s_ * 0.125
        m.box(g - f * 0.1, (0.62, 0.11, 0.17), "steel", yaw=facing, pitch=lift)          # (the receiver)
        m.rod(g + f * 0.2, g + f * 1.42, 0.022, "steel", sides=8 if fine else 4)          # (the barrel)
        m.lathe(g + f * 1.38, f, [(0.0, 0.03), (0.17, 0.05)], "steel", 8 if fine else 4, caps=(False, True))     # (the flash hider)
        m.rod(g + f * 0.15 - up * 0.04, g + f * 0.6 - up * 0.04, 0.035, "steel", sides=8)   # (the recoil spring's casing)
        if fine:
            mag = g - f * 0.06 + up * 0.22                    # (the box magazine, standing up on the receiver)
            m.box(mag, (0.24, 0.07, 0.28), "steel", yaw=facing, pitch=lift - 8.0)
    if fine:
        ring_at = c + up * 0.42 + f * 0.25                   # (the ring sight, on a post over the guns)
        m.rod(c + up * 0.12 + f * 0.25, ring_at - up * 0.15, 0.015, "steel", sides=4)
        hoop(m, ring_at, f, 0.15, 0.008, "steel", sides=16)
        for s_ in (-1.0, 1.0):                                # (the layers' seats, either side behind the guns, and their handwheels)
            seat = Vector((x, y, z)) - flat * 0.55 + side * s_ * 0.5 + Z * 0.55
            m.rod(Vector((x, y, z + 0.55)), seat, 0.03, "upper", sides=5)
            m.box(seat, (0.3, 0.3, 0.05), "upper", yaw=facing)
            m.box(seat - flat * 0.15 + Z * 0.22, (0.05, 0.3, 0.38), "upper", yaw=facing)
            w = c - f * 0.35 + side * s_ * 0.42 - Z * 0.18
            hoop(m, w, side, 0.12, 0.012, "steel", sides=12)
            m.rod(w, w - side * s_ * 0.12, 0.015, "steel", sides=4)
    n = sum(1 for sk in m.sockets if sk["name"].startswith("aa.")) + 1
    m.socket(f"aa.{n}", c + f * 1.55, f, yard.half(x), "a light gun's muzzles: tracer starts here")


def kd_single25(yard, x, y, z, facing=180.0, lift=12.0):
    """A single 25 mm Type 96 (the review of 2026-11-24, her late fit): a plain pedestal on a round foot, a yoke on it,
    the one gun in it with its 1.5 m barrel and flash hider, the 15-round box magazine standing up on it, a ring sight on
    a post and the layer's shoulder rests behind; no seat and no shield. Gives the socket aa.N at the muzzle."""
    m = yard.on(x)
    fine = m.fine
    a, e = math.radians(facing), math.radians(lift)
    flat = Vector((math.cos(a), math.sin(a), 0.0))
    side = Vector((-math.sin(a), math.cos(a), 0.0))
    f = (flat * math.cos(e) + Z * math.sin(e)).normalized()
    up = f.cross(side)
    if up.z < 0:
        up = -up
    m.lathe((x, y, z), Z, [(0.0, 0.26), (0.04, 0.26), (0.08, 0.13), (0.84, 0.1), (0.9, 0.15), (0.95, 0.15)], "upper", 12 if fine else 6)
    c = Vector((x, y, z + 1.1))
    m.box(c - Z * 0.12, (0.26, 0.34, 0.08), "upper", yaw=facing)                     # (the yoke)
    for s_ in (-1.0, 1.0):
        m.box(c + side * s_ * 0.13, (0.18, 0.04, 0.24), "upper", yaw=facing)
    m.box(c - f * 0.05, (0.6, 0.11, 0.16), "steel", yaw=facing, pitch=lift)           # (the receiver)
    m.rod(c + f * 0.25, c + f * 1.45, 0.022, "steel", sides=8 if fine else 4)          # (the barrel)
    m.lathe(c + f * 1.41, f, [(0.0, 0.03), (0.17, 0.05)], "steel", 8 if fine else 4, caps=(False, True))     # (the flash hider)
    m.rod(c + f * 0.2 - up * 0.04, c + f * 0.62 - up * 0.04, 0.035, "steel", sides=8)  # (the recoil spring's casing)
    m.box(c - f * 0.02 + up * 0.2, (0.24, 0.07, 0.28), "steel", yaw=facing, pitch=lift - 8.0)     # (the box magazine, standing up)
    if fine:
        ring_at = c + up * 0.36 + f * 0.3 + side * 0.12      # (the ring sight, on a post beside the magazine)
        m.rod(c + up * 0.08 + f * 0.3 + side * 0.12, ring_at - up * 0.13, 0.012, "steel", sides=4)
        hoop(m, ring_at, f, 0.12, 0.007, "steel", sides=14)
        for s_ in (-1.0, 1.0):                                # (the shoulder rests, curved bars behind the receiver)
            m.rod(c - f * 0.3 + side * s_ * 0.06, c - f * 0.6 + side * s_ * 0.2 - up * 0.04, 0.018, "steel", sides=4)
            m.rod(c - f * 0.6 + side * s_ * 0.2 - up * 0.15, c - f * 0.6 + side * s_ * 0.2 + up * 0.06, 0.024, "steel", sides=4)
        m.rod(c - f * 0.25 - up * 0.1, c - f * 0.45 - up * 0.3, 0.02, "steel", sides=4)   # (the trigger grip)
    n = sum(1 for sk in m.sockets if sk["name"].startswith("aa.")) + 1
    m.socket(f"aa.{n}", c + f * 1.6, f, yard.half(x), "a light gun's muzzle: tracer starts here")


def kd_late_fit(yard, Z0, tw):
    """Her fittings from mid 1944 (the review of 2026-11-24): the Type 22 surface-search radar's two horns, one over the
    other, on a trunk at her bridge's front a little to starboard, about a metre over the screen and looking ahead (trained
    by hand: no part of its own); the E27 detector's small hoop on a post at the after end of her bridge; and a single 25 mm
    on her bridge's after corner to starboard (aa.2) and another on her after casing (aa.3)."""
    m = yard.m
    fine = m.fine
    TOP_F, TOP_A, FLOOR = tw["top_f"], tw["top_a"], tw["floor"]
    tx, ty = 10.6, -0.55
    hz = TOP_F + 1.0
    m.use(yard.half(tx))
    m.rod((tx, ty, FLOOR), (tx, ty, hz - 0.3), 0.09, "upper", rb=0.075, sides=12 if fine else 6)          # (the trunk)
    m.lathe((tx, ty, hz - 0.33), Z, [(0.0, 0.12), (0.06, 0.12), (0.09, 0.08)], "upper", 12 if fine else 6)
    m.box((tx - 0.05, ty, hz), (0.16, 0.2, 0.62), "upper")                               # (the frame the horns hang on)
    for dz, (wm, hm) in ((0.18, (0.44, 0.3)), (-0.18, (0.44, 0.3))):  # (the two horns: sending over, receiving under)
        back, mouth = tx - 0.05, tx + 0.62
        ring = lambda xx, w_, h_: [Vector((xx, ty + w_ * sy * 0.5, hz + dz + h_ * sz * 0.5)) for sy, sz in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
        m.skin([ring(back, 0.12, 0.08), ring(mouth, wm, hm)], "upper", caps=(True, False), smooth=False)
        m.add(ring(mouth - 0.02, wm - 0.02, hm - 0.02) + [Vector((mouth - 0.02, ty, hz + dz))], [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)], "black", False, lambda q: X)
    # the E27's hoop, on a thin post at the after end of her bridge, to starboard of the hatch
    ex, ey = 5.4, -0.7
    m.use(yard.half(ex))
    m.rod((ex, ey, FLOOR), (ex, ey, TOP_A + 0.95), 0.03, "upper", rb=0.022, sides=6)
    hoop(m, (ex, ey, TOP_A + 1.15), X, 0.2, 0.014, "steel", sides=16 if fine else 8)
    # the singles: on her bridge's after corner to starboard, and on her after casing on its own round foot
    kd_single25(yard, 2.75, -0.82, FLOOR, facing=200.0, lift=12.0)
    sx = kd_x(0.66)
    z_ = yard.deck(sx)
    yard.on(sx).lathe((sx, 0.0, z_ - 0.05), Z, [(0.0, 0.5), (0.13, 0.5), (0.16, 0.46)], "deck", 20 if fine else 6)
    kd_single25(yard, sx, 0.0, z_ + 0.11, facing=180.0, lift=12.0)


def kd_gun(yard, x, z, rest_elev=2.0):
    """Her 14 cm/40 deck gun abaft her tower (the historian, 2026-11-24), on an open pedestal mounting, no shield: a round
    base plate 1.8 m across and a pedestal 1 m high, the carriage on it with a cheek each side holding the trunnions 1.6 m
    over the casing, an open seat each side (the layer to port, the trainer to starboard) with a handwheel before it;
    the cradle round the barrel with the recoil cylinders over and under it, the breech ring and its round screw block,
    a curved shell tray behind it; the barrel 5.6 m from breech to muzzle, stepped where its jacket ends, black, with a
    ring of bright steel at its muzzle 0.26 m across. Stowed pointing forward over the tail of her tower (rest bearing
    0). Parts `turret.A` (trains) and `turret.A.gun.1` (lifts and runs back). Returns (the turret, [its gun])."""
    m = yard.m
    fine = m.fine
    half = yard.half(x)
    m.use(half)                                                # (the base plate, bolted to the deck, and the pedestal's foot)
    m.lathe((x, 0, z - 0.12), Z, [(0.0, 0.9), (0.15, 0.9), (0.17, 0.86)], "deck", 28 if fine else 8)
    m.lathe((x, 0, z + 0.04), Z, [(0.0, 0.5), (0.08, 0.5), (0.12, 0.42), (0.5, 0.38)], "upper", 20 if fine else 6)
    if fine:
        for k in range(12):
            b = math.radians(30.0 * k + 15.0)
            m.lathe((x + 0.78 * math.cos(b), 0.78 * math.sin(b), z + 0.05), Z, [(0.0, 0.035), (0.03, 0.035), (0.045, 0.02)], "steel", 6)
    tname = m.part("turret.A", half, (x, 0.0, z + 0.6), axis=(0, 0, -1), limits=[-170, 170], kind="turn",
                   note="trains: plus turns it clockwise seen from above, so its bearing is its rest bearing plus the turn (0 ahead, 90 to starboard, 180 astern); rest bearing 0 (stowed forward over the tail of her tower); about 10 degrees a second")
    m.parts[m.part_at[tname]].rest = 0.0
    m.parts[m.part_at[tname]].rate = 10.0
    m.use(tname)
    tz = z + 1.6                                               # (the trunnions)
    m.lathe((x, 0, z + 0.5), Z, [(0.0, 0.36), (0.12, 0.36), (0.16, 0.44), (0.24, 0.44), (0.28, 0.34), (0.5, 0.3)], "upper", 20 if fine else 6)
    m.box((x - 0.05, 0, z + 0.86), (0.9, 0.62, 0.1), "upper")
    for hand in (PORT, STBD):                                  # (the two cheeks, the trunnions in their heads)
        for yy, way in ((0.31, 1.0), (0.26, -1.0)):
            m.add([Vector((x - 0.5, hand * yy, z + 0.82)), Vector((x + 0.42, hand * yy, z + 0.82)), Vector((x + 0.2, hand * yy, tz + 0.14)), Vector((x - 0.2, hand * yy, tz + 0.14))],
                  [(0, 1, 2, 3)], "upper", False, lambda q, hh=hand, w=way: Vector((0.0, hh * w, 0.0)))
        m.box((x, hand * 0.285, tz + 0.14), (0.4, 0.05, 0.03), "upper")
        m.box((x - 0.04, hand * 0.285, z + 0.82), (0.92, 0.05, 0.04), "upper")
        m.rod((x, hand * 0.22, tz), (x, hand * 0.36, tz), 0.1, "steel", sides=12 if fine else 6)
        if fine:                                               # (the open seat each side, the handwheel before it, a footrest under it)
            seat = Vector((x - 0.55, hand * 0.78, z + 1.0))
            m.rod(Vector((x - 0.25, hand * 0.3, z + 0.92)), seat + Vector((0.1, -hand * 0.1, -0.04)), 0.035, "upper", sides=6)
            m.box(seat, (0.34, 0.32, 0.05), "upper")
            m.box(seat + Vector((-0.17, 0.0, 0.22)), (0.05, 0.3, 0.4), "upper")
            m.rod(seat + Vector((0.12, 0.0, -0.05)), seat + Vector((0.38, 0.0, -0.55)), 0.025, "upper", sides=5)
            m.box(seat + Vector((0.42, 0.0, -0.57)), (0.12, 0.3, 0.03), "upper")
            w = Vector((x - 0.12, hand * 0.62, z + 1.22))
            m.rod(w - Y * hand * 0.3, w, 0.024, "steel", sides=6)
            hoop(m, w, Y, 0.17, 0.016, "steel", sides=16)
            for a in (0.0, 120.0, 240.0):
                d = Vector((math.cos(math.radians(a)), 0.0, math.sin(math.radians(a))))
                m.rod(w, w + d * 0.16, 0.011, "steel", sides=4, caps=(False, False))
            m.rod(w + Vector((0.17, 0.0, 0.0)), w + Vector((0.17, hand * 0.1, 0.0)), 0.016, "steel", sides=5)
    piv = Vector((x, 0.0, tz))
    gname = m.part("turret.A.gun.1", tname, tuple(piv), axis=(0, -1, 0), limits=[-7, 30], slide=(-1, 0, 0), slide_limits=[0.0, 0.7], kind="turn",
                   note="a gun: plus lifts the muzzle; slides back along its own length when it fires")
    m.use(gname)
    e = math.radians(rest_elev)
    a = Vector((math.cos(e), 0.0, math.sin(e)))
    up = Vector((-math.sin(e), 0.0, math.cos(e)))
    sides = 16 if fine else 6
    m.lathe(piv - a * 0.75, a, [(0.0, 0.17), (0.05, 0.215), (1.45, 0.215), (1.5, 0.18)], "upper", sides)                   # (the cradle)
    m.lathe(piv - a * 1.05, a, [(0.0, 0.2), (0.04, 0.25), (0.3, 0.25), (0.34, 0.21)], "gunmetal", sides)                 # (the breech ring)
    m.disc(piv - a * 1.052, -a, 0.17, "steel", 14 if fine else 6)                                                        # (its screw block)
    m.lathe(piv + a * 0.75, a, [(0.0, 0.18), (1.1, 0.172), (1.13, 0.152), (3.55, 0.136), (3.6, 0.14), (3.77, 0.14), (3.78, 0.13)], "gunmetal", sides, caps=(False, False))
    m.lathe(piv + a * 4.53, a, [(0.0, 0.132), (0.02, 0.135), (0.07, 0.135), (0.08, 0.128)], "muzzle", sides, caps=(False, True))   # (the bright ring at its muzzle)
    tip = piv + a * 4.61
    m.disc(tip + a * 0.002, a, 0.07, "black", 12 if fine else 6)
    if fine:
        m.rod(piv - a * 0.7 + up * 0.25, piv + a * 0.65 + up * 0.25, 0.08, "upper", sides=10)       # (the recoil cylinders)
        m.rod(piv - a * 0.6 - up * 0.24, piv + a * 0.7 - up * 0.24, 0.085, "upper", sides=10)
        m.box(piv - a * 1.14 - Y * 0.17, (0.08, 0.1, 0.34), "steel", pitch=rest_elev)            # (the block's carrier and its hinge)
        m.rod(piv - a * 1.12 + Y * 0.18 + up * 0.06, piv - a * 1.25 + Y * 0.36 - up * 0.12, 0.018, "steel", sides=5)     # (its lever)
        # the shell tray: a curved trough behind the breech, to starboard of the line of the bore, on an arm off the cradle
        rows = []
        for t_ in (0.0, 0.5, 1.0):
            c0 = piv - a * (1.2 + 0.85 * t_) - Y * 0.05 - up * 0.02
            rows.append([c0 + Y * (0.13 * math.cos(math.radians(d))) + up * (-0.11 * math.sin(math.radians(d)) + 0.0) for d in (0, 45, 90, 135, 180)])
        m.sheet(rows, "steel", up, smooth=True)
        m.sheet([[q - up * 0.015 for q in row] for row in rows], "steel", -up, smooth=True)
        m.rod(piv - a * 0.9 - up * 0.2, piv - a * 1.3 - up * 0.13, 0.025, "steel", sides=5)
        for hand in (PORT, STBD):                              # (a sight each side on a bracket off the cradle)
            sx = piv + Y * hand * 0.36 + up * 0.14
            m.box(piv + Y * hand * 0.25 + up * 0.1 + a * 0.1, (0.24, 0.16, 0.05), "upper", pitch=rest_elev)
            m.box(sx + a * 0.05, (0.38, 0.1, 0.16), "upper", pitch=rest_elev)
            m.rod(sx - a * 0.32 + up * 0.12, sx + a * 0.4 + up * 0.12, 0.036, "steel", sides=8)
            m.disc(sx + a * 0.405 + up * 0.12, a, 0.03, "glass", 8)
            m.lathe(sx - a * 0.32 + up * 0.12, -a, [(0.0, 0.038), (0.05, 0.05), (0.07, 0.05)], "rope", 8, caps=(False, True))
    m.socket("muzzle.turret.A.1", tip, a, gname, "flash, smoke and the shell leave here")
    return tname, [gname]


def kd_masts(yard, Z0, tw):
    """Her two W/T masts (the historian, 2026-11-24), each hinged on a tabernacle at an end of her tower and raised to
    about 11.5 m over the water, a light yard near its head; housed, they lie along her: the fore one forward on the
    casing (`mast.fore`, plus folds it forward, 90 lies it on the deck), the after one aft over the tail of her tower
    to the casing (`mast.aft`, plus folds it aft). Each stands a little off her middle line, clear of the jumping wire.
    Returns [(part, the turn that houses it)]."""
    m, h = yard.m, yard.h
    fine = m.fine
    got = []
    for name, (hx, hy, hz), long, axis, way in (
            ("mast.fore", (kd_x(0.38) + 0.05, -0.55, yard.deck(kd_x(0.38)) + 0.2), 9.0, (0, 1, 0), 1.0),
            ("mast.aft", (tw["pa"] - 0.3, 0.5, tw["tail_top"](tw["pa"] - 0.3) - 0.06), 7.4, (0, -1, 0), -1.0)):
        m.use(yard.half(hx))
        if fine:                                              # (the tabernacle: two cheeks and the pin)
            for s_ in (-1.0, 1.0):
                m.box((hx, hy + s_ * 0.11, hz - 0.08), (0.36, 0.04, 0.34), "upper")
            m.rod((hx, hy - 0.15, hz), (hx, hy + 0.15, hz), 0.035, "steel", sides=8)
        else:
            m.box((hx, hy, hz - 0.08), (0.36, 0.26, 0.34), "upper")
        # (housed: lying along the casing, its head resting on a crutch)
        if way > 0:
            fold = 90.0 - math.degrees(math.atan2(yard.deck(hx + long) + 0.12 - hz, long))
        else:
            xe = hx - long * 0.95
            fold = 90.0 + math.degrees(math.asin(min(1.0, max(-1.0, (hz - (yard.deck(xe) + 0.14)) / long))))
        pn = m.part(name, yard.half(hx), (hx, hy, hz), axis=axis, limits=[0.0, round(fold + 2.0, 1)], kind="turn",
                    note=f"a W/T mast on its hinge: 0 raised; plus houses it, {fold:.1f} lies it along the casing")
        m.use(pn)
        m.lathe((hx, hy, hz - 0.12), Z, [(0.0, 0.085), (long * 0.5, 0.07), (long, 0.04)], "upper", 10 if fine else 5)
        if fine:
            m.lathe((hx, hy, hz + long), Z, [(0.0, 0.05), (0.06, 0.05), (0.09, 0.02)], "steel", 8)
            yz = hz + long * 0.86
            m.rod((hx, hy - 0.55, yz), (hx, hy + 0.55, yz), 0.025, "upper", sides=5)
            for s_ in (-1.0, 1.0):                            # (a third smaller than the wires' own: hung from the yard, they read as dots in the air)
                insulator(m, (hx, hy + s_ * 0.5, yz - 0.16), Z, k=0.67)
        got.append((pn, round(fold, 1)))
        # the crutch its head lies in when housed
        m.use(yard.half(hx))
        if fine:
            if way > 0:
                cx_ = hx + long - 0.4
                cz_ = yard.deck(cx_)
                m.rod((cx_, hy, cz_), (cx_, hy, cz_ + 0.1), 0.03, "steel", sides=5)
                m.box((cx_, hy, cz_ + 0.1), (0.06, 0.2, 0.03), "steel")
            else:
                cx_ = hx - long * math.sin(math.radians(fold)) + 0.4
                cz_ = yard.deck(cx_)
                m.rod((cx_, hy, cz_), (cx_, hy, cz_ + 0.16), 0.03, "steel", sides=5)
                m.box((cx_, hy, cz_ + 0.16), (0.06, 0.2, 0.03), "steel")
    return got


def kd_planes(yard):
    """Her planes (the historian, 2026-11-24): the bow pair at f 0.065, 0.5 m over the water, 3.2 m by 1.2, housed
    folded up flat against her bow's sides on the surface (`planes.bow.port`, `planes.bow.starboard`: plus swings each
    down and out, the angle in its limits rigs it out level; the pair tilts together on `planes.bow`); the stern pair
    abaft her screws at f 0.95. Returns the fold parts.

    The review of 2026-11-24: a flat blade standing 0.15 to 0.2 m proud of her side, with a shadow gap behind it, read
    from the battle camera as a black crack across her bow and close as a plank stuck on. Her bow's side twists under
    the blade, so the housed blade follows it: its inner face lies 1.2 cm off her skin all over, its outer face swells
    to 4.5 cm over its fore third and runs out thin to both edges, so it casts no hard line. It hinges about the line of
    her skin at its foot (its axis lies along her side there, level), is painted and weathered as her side is, and a
    thin seam outlines its housing."""
    m, h = yard.m, yard.h
    fine = m.fine
    px, pz, span, chord, lead, tip, clear, thick = kd_x(0.065), 0.5, 3.0, 1.2, 0.55, 0.8, 0.012, 0.045
    bow = m.part("planes.bow", yard.half(px), (px, 0, pz), axis=(0, -1, 0), limits=[-25, 25], kind="turn",
                 note="the bow planes, port and starboard together: plus turns their fore edges up (they work only rigged out: planes.bow.port, planes.bow.starboard)")
    folds = []
    z_lo, z_hi = pz + 0.07, pz + 0.07 + span * 0.985              # (the blade's root and tip, up her side)

    def thin(s_):                                                  # (how much of its thickness the blade keeps toward its tip)
        return _pchip(((0.0, 1.0), (0.5, 1.0), (0.86, 0.94), (0.97, 0.7), (1.0, 0.3)), s_)

    def chord_at(s_):
        return chord * (1.0 - (1.0 - tip) * s_)
    for hand, side_ in ((PORT, "port"), (STBD, "starboard")):
        p, n0 = h.side(px, pz, hand)
        n0 = Vector(n0).normalized()
        t = Z.cross(n0).normalized()
        t = t if t.x > 0 else -t                                   # (level, along her skin, forward)
        q, _ = h.side(px, z_hi, hand)
        u = (q - p) - t * (q - p).dot(t)
        u.normalize()                                              # (up her skin)
        w = t.cross(Z).normalized()
        w = w if w.y * hand > 0 else -w                            # (level and outward)
        up_ = math.degrees(u.angle(w))
        axis = u.cross(w).normalized()
        hinge = p + n0 * 0.04
        m.use(yard.half(px))
        m.lathe(p - n0 * 0.01, n0, [(0.0, 0.2), (0.012, 0.2), (0.017, 0.15)], "hull", 16 if fine else 6, caps=(False, True))     # (the gland, nearly flush)
        m.use(bow)
        m.rod(p - n0 * 0.1, hinge, 0.06, "steel", sides=12 if fine else 6)
        m.rod(hinge - t * 0.32, hinge + t * 0.32, 0.04, "steel", sides=10 if fine else 6)
        name = m.part(f"planes.bow.{side_}", bow, tuple(hinge), axis=tuple(round(v, 5) for v in axis), limits=[0, round(up_, 1)], kind="turn",
                      note=f"a bow plane: housed folded up against her side (0) on the surface; plus swings it down and out, {up_:.0f} rigs it out level to dive")
        m.use(name)
        if fine:
            sides = 18
            rings = []
            for s_ in (0.0, 0.08, 0.2, 0.35, 0.5, 0.65, 0.78, 0.86, 0.92, 0.97, 1.0):
                zz = z_lo + (z_hi - z_lo) * s_
                ch = chord_at(s_)
                ring = []
                for k in range(sides):
                    a = 2.0 * math.pi * k / sides
                    qq = (1.0 - math.cos(a)) * 0.5                       # (0 at its fore edge, 1 at its after edge)
                    yt = 5.0 * thick * (0.2969 * math.sqrt(qq) - 0.126 * qq - 0.3516 * qq * qq + 0.2843 * qq ** 3 - 0.1036 * qq ** 4) * thin(s_)
                    sk, nk = h.side(px + ch * (lead - qq), zz, hand)
                    nk = Vector(nk).normalized()
                    ring.append(sk + nk * (clear + (2.0 * yt if math.sin(a) > 1e-6 else 0.0)))
                rings.append(ring)
            m.skin(rings, "hull", caps=(True, True), smooth=True)
            # (a thin seam round its housing, just outside the blade, on her skin)
            m.use(yard.half(px))
            path = []
            for k in range(9):                                     # (along its foot, from aft forward)
                path.append((px - chord_at(0.0) * (1.0 - lead) - 0.025 + (chord_at(0.0) + 0.05) * k / 8.0, z_lo - 0.1))
            for k in range(1, 12):                                 # (up its fore edge)
                s_ = k / 11.0
                path.append((px + chord_at(s_) * lead + 0.025, z_lo - 0.1 + (z_hi + 0.125 - z_lo) * s_))
            for k in range(1, 9):                                  # (across its tip)
                path.append((px + chord_at(1.0) * lead + 0.025 - (chord_at(1.0) + 0.05) * k / 8.0, z_hi + 0.025))
            for k in range(1, 12):                                 # (down its after edge)
                s_ = 1.0 - k / 11.0
                path.append((px - chord_at(s_) * (1.0 - lead) - 0.025, z_lo - 0.1 + (z_hi + 0.125 - z_lo) * s_))
            pts, nrm = [], []
            for xx, zz in path:
                sk, nk = h.side(xx, zz, hand)
                pts.append(sk)
                nrm.append(Vector(nk).normalized())
            m.strip(pts, nrm, 0.007, "seam", 0.006)
        else:
            m.box(hinge + u * (span * 0.5 + 0.07) + n0 * 0.03, (chord, 0.06, span), "hull", yaw=math.degrees(math.atan2(t.y, t.x)), roll=hand * -(90.0 - up_))
        folds.append((name, round(up_, 1)))
    sx, sz, span, chord = kd_x(0.95), -2.5, 2.3, 1.4
    aft = m.part("planes.stern", yard.half(sx), (sx, 0, sz), axis=(0, -1, 0), limits=[-25, 25], kind="turn",
                 note="the stern planes, port and starboard together: plus turns their fore edges up")
    m.use(aft)
    for hand in (PORT, STBD):
        u = h.u_of(sx)
        for _ in range(6):
            p, _ = h.at_depth(u, sz, hand)
            u = min(max(u + h.u_of(sx) - h.u_of(p.x), -1.0), 1.0)
        y0 = abs(p.y)
        if fine:
            fin(m, Vector((sx, hand * max(y0 - 0.15, 0.05), sz)), (0, hand, 0), X, span + 0.15, chord, 0.15, "antifoul", tip=0.78, lead=0.5)
        else:
            m.box((sx, hand * (y0 + span * 0.5 - 0.1), sz), (chord, span, 0.14), "antifoul")
    return folds


def kd_stern(yard):
    """Under her counter (the historian, 2026-11-24): two shafts on bossings with three-bladed screws 2.4 m across at
    f 0.93, and her rudder, 2.8 m deep, at f 0.98 abaft them."""
    m, h = yard.m, yard.h
    fine = m.fine
    xs, zs, r = kd_x(0.93), -2.65, 1.2
    for k, hand in enumerate((PORT, STBD)):
        y = hand * 1.95
        m.use("aft")
        m.rod((xs + 9.0, hand * 1.25, zs + 0.9), (xs + 0.85, y, zs), 0.36, "antifoul", rb=0.24, sides=10 if fine else 6)
        m.rod((xs + 0.9, y, zs), (xs + 0.25, y, zs), 0.12, "steel", sides=8)
        for to in ((xs + 1.6, hand * 0.9, zs + 1.4), (xs + 1.5, hand * 0.7, zs - 0.4)):
            m.rod((xs + 1.1, y, zs), to, 0.1, "antifoul", sides=5)
        name = m.part(f"screw.{k + 1}", "aft", (xs, y, zs), axis=(1 if hand == PORT else -1, 0, 0), kind="spin",
                      note="a screw: turns while she is under way (outward-turning, about two turns a second at speed)")
        m.use(name)
        m.lathe((xs + 0.3, y, zs), -X, [(0.0, 0.24), (0.45, 0.2), (0.8, 0.05)], "brass", 10 if fine else 6)
        for b in range(3):
            ang = 2.0 * math.pi * b / 3.0 + 0.7
            along = Vector((0, math.cos(ang), math.sin(ang)))
            across = Vector((1, 0, 0)).cross(along)
            rings = []
            for sh, ch, twist in ((0.18, 0.26, 58.0), (0.45, 0.5, 40.0), (0.78, 0.46, 28.0), (1.0, 0.16, 22.0)):
                t = math.radians(twist) * (1 if hand == PORT else -1)
                flat = across * math.cos(t) + X * math.sin(t)
                upn = flat.cross(along)
                mid = Vector((xs, y, zs)) + along * r * sh
                rings.append([mid + flat * (math.cos(2 * math.pi * j / 6) * ch * r * 0.5) + upn * (math.sin(2 * math.pi * j / 6) * 0.035 * r) for j in range(6)])
            m.skin(rings, "brass", (True, True))
        m.socket(f"wash.{k + 1}", (xs - 1.0, y, 0.0), (-1, 0, 0), "ship", "over a screw: the churned water rises here")
    xl = kd_x(0.98) + 0.45
    xt = xl - 1.9
    name = m.part("rudder", "aft", (xl - 0.25, 0.0, -0.6), axis=(0, 0, -1), limits=[-35, 35], kind="turn", note="the rudder: plus is helm to starboard")
    m.use(name)
    plan = [(xl, 0.0), (xl - 0.3, 0.18), (xt, 0.035), (xt, -0.035), (xl - 0.3, -0.18)]
    m.prism(plan, -3.4, -0.6, "antifoul", bottom=True, smooth=False)
    m.use("aft")
    m.rod((xl - 0.25, 0.0, -0.55), (xl - 0.25, 0.0, -1.5), 0.13, "antifoul", sides=6)


def kd_tubes(yard):
    """Her eight bow tubes (the historian, 2026-11-24): four a side in two upright rows of two, low on her bow at and
    under the waterline, each closed by a faired oval shutter 0.9 m by 0.7 standing a little proud of her skin, a dark
    seam round it. Gives torpedo.bow.1-8."""
    m, h = yard.m, yard.h
    fine = m.fine
    k = 0
    for col, dx in enumerate((1.9, 3.3)):
        for row, zz in enumerate((-0.38, -1.42)):
            for hand in (PORT, STBD):
                k += 1
                x_target = _pchip(h.stem, zz) - dx
                u = h.u_of(x_target)
                for _ in range(8):
                    p, n = h.at_depth(u, zz, hand)
                    u = min(max(u + h.u_of(x_target) - h.u_of(p.x), -1.0), 1.0)
                p, n = h.at_depth(u, zz, hand)
                m.use("fore")
                m.disc(p + n * 0.012, n, 0.38, "seam", 14 if fine else 6, oval=1.24)
                m.disc(p + n * 0.03, n, 0.345, "hull", 14 if fine else 6, oval=1.24)
                if fine:                                       # (the shutter's hinge, along its fore edge)
                    side = n.cross(Z).normalized()
                    lead = side if side.x > 0 else -side
                    m.rod(p + n * 0.04 + lead * 0.36 - Z * 0.22, p + n * 0.04 + lead * 0.36 + Z * 0.22, 0.03, "steel", sides=6)
                m.socket(f"torpedo.bow.{k}", p + X * 1.0, (1, 0, 0), "fore", "a torpedo leaves her bow here, under water: only a track of bubbles shows")
    return k


def kd_bow(yard):
    """Her stem (the historian, 2026-11-24): a bar down her stem from her stem head into the water; the net cutter, a
    blade of saw teeth 0.25 m deep along the stem's upper 3 m, rising 0.9 m over her stem head in a prong the jumping
    wire is made fast to; and the short jackstaff abaft it. Returns where the wire is made fast."""
    m, h = yard.m, yard.h
    fine = m.fine
    m.use("fore")
    zt = h.deck_z(h.x_stem + h.lean(1.0)) + 0.01
    zs = [-0.8 + (zt + 0.8) * i / 40 for i in range(41)]
    line = [Vector((_pchip(h.stem, z) - 0.012, 0.0, z)) for z in zs]
    rings = []
    for i, q in enumerate(line):
        t = (line[min(i + 1, 40)] - line[max(i - 1, 0)]).normalized()
        a = t.cross(Y).normalized()
        sd = 8 if fine else 4
        rings.append([q + (a * math.cos(2 * math.pi * k / sd) + Y * math.sin(2 * math.pi * k / sd)) * 0.04 for k in range(sd)])
    m.skin(rings, lambda mid, n_: "antifoul" if mid.z < -0.27 else "hull", caps=(True, True))
    # the net cutter: a blade on the stem's line, its fore edge cut in saw teeth, its head a prong over the stem head
    head = zt + 0.9
    along = lambda z: Vector((_pchip(h.stem, z), 0.0, z))
    zl = zt - 2.7
    inner, outer = [], []
    nt = 14
    for i in range(nt * 2 + 1):
        z = zl + (zt - zl) * i / (nt * 2)
        q = along(z)
        t = (along(z + 0.05) - along(z - 0.05)).normalized()
        fw = Vector((t.z, 0.0, -t.x))
        if fw.x < 0:
            fw = -fw
        inner.append(q - fw * 0.05)
        outer.append(q + fw * (0.22 if i % 2 == 1 else 0.05) + t * (0.08 if i % 2 == 1 else 0.0))
    # (the prong: up from the stem head, leaning forward with the stem)
    t = (along(zt) - along(zt - 0.1)).normalized()
    fw = Vector((t.z, 0.0, -t.x))
    tip = along(zt) + t * (head - zt) / t.z + fw * 0.05
    inner += [along(zt) + t * 0.45 / t.z - fw * 0.1, tip - fw * 0.06]
    outer += [along(zt) + t * 0.45 / t.z + fw * 0.08, tip + fw * 0.04]
    th = 0.025
    for s_ in (1.0, -1.0):
        vs = [q + Y * th * s_ for q in inner] + [q + Y * th * s_ for q in outer]
        nn = len(inner)
        m.add(vs, [(i, i + 1, nn + i + 1, nn + i) for i in range(nn - 1)], "steel", False, lambda q, w=s_: Vector((0.0, w, 0.0)))
    edge = outer
    for a_, b_ in zip(edge, edge[1:]):
        o = (b_ - a_).cross(Y).normalized()
        o = o if o.x > 0 or o.z > 0.9 else -o
        m.add([a_ + Y * th, b_ + Y * th, b_ - Y * th, a_ - Y * th], [(0, 1, 2, 3)], "steel", False, lambda q, w=o: w)
    wire_at = tip - Z * 0.08
    # the jackstaff, short and folding, just abaft the stem head
    jx = kd_x(0.012)
    m.rod((jx, 0.0, yard.deck(jx) - 0.05), (jx - 0.05, 0.0, yard.deck(jx) + 1.25), 0.025, "upper", sides=5)
    return wire_at


def kd_deck(yard, crown):
    """What stands on her casing (the historian, 2026-11-24): the capstan flush forward, a cleat by each pair of bollards,
    the torpedo loading hatch at f 0.18 in its raised coaming, the hatches at f 0.33, 0.585 (the gun's ammunition) and
    0.70, the ready-use locker abaft the gun, the casing widened under the gun to 3.4 m as a working platform, and her
    anchor in its pocket on the starboard bow with the hawse on the deck above it."""
    m, h = yard.m, yard.h
    fine = m.fine
    cx = kd_x(0.05)
    yard.on(cx).lathe((cx, 0, crown(cx) - 0.03), Z, [(0.0, 0.3), (0.05, 0.3), (0.08, 0.24), (0.14, 0.22), (0.16, 0.16)], "steel", 20 if fine else 6)
    for hx in (kd_x(f) for f in (0.33, 0.58, 0.70, 0.872)):            # (and one on her after casing: the review of 2026-11-24 found it bare)
        yard.on(hx).lathe((hx, 0, crown(hx) - 0.03), Z, [(0.0, 0.42), (0.17, 0.42), (0.2, 0.38), (0.21, 0.3)], "upper", 28 if fine else 8)
        if fine:
            m.lathe((hx, 0, crown(hx) + 0.17), Z, [(0.0, 0.035), (0.06, 0.035), (0.06, 0.14), (0.09, 0.14)], "steel", 12)
            m.rod((hx - 0.4, -0.18, crown(hx) + 0.12), (hx - 0.4, 0.18, crown(hx) + 0.12), 0.04, "steel", sides=8)
    # the loading hatch: a raised coaming 1.2 m by 0.8, its lid hinged aft
    hx = kd_x(0.18)
    z_ = crown(hx)
    yard.on(hx).prism(Model.round_rect(hx + 0.6, hx - 0.6, -0.4, 0.4, 0.28, 4 if fine else 1), z_ - 0.08, z_ + 0.32, "upper", top_paint="upper")
    if fine:
        m.prism(Model.round_rect(hx + 0.55, hx - 0.55, -0.35, 0.35, 0.24, 4), z_ + 0.32, z_ + 0.37, "upper")
        m.rod((hx - 0.62, -0.25, z_ + 0.3), (hx - 0.62, 0.25, z_ + 0.3), 0.045, "steel", sides=8)
        for s_ in (-0.2, 0.2):
            m.box((hx + 0.1, s_, z_ + 0.39), (0.5, 0.04, 0.03), "steel")
    # the working platform under the gun, and the ready-use locker abaft it
    gx = kd_x(0.605)
    z_ = crown(gx)
    yard.on(gx).prism(Model.round_rect(gx + 2.0, gx - 2.0, -1.7, 1.7, 0.6, 4 if fine else 1), z_ - 0.14, yard.deck(gx) + 0.08, "deck", top_paint="deck", bottom=True)
    if fine:
        for bx in (gx - 1.2, gx, gx + 1.2):                  # (its brackets, under its edges where they stand out over the casing's side)
            for hand in (PORT, STBD):
                p, n = h.side(bx, h.deck_z(bx) - 0.25, hand)
                m.add([Vector((bx, hand * 1.68, z_ - 0.14)), Vector((bx, p.y, p.z)), Vector((bx, p.y, z_ - 0.14))], [(0, 1, 2)], "upper", False, lambda q: X)
    lx = kd_x(0.63)
    yard.on(lx).box((lx, -0.75, crown(lx) + 0.3), (0.9, 0.6, 0.66), "upper")
    if fine:
        m.box((lx, -0.75, crown(lx) + 0.65), (0.94, 0.64, 0.04), "upper")
        for s_ in (-0.25, 0.25):
            m.box((lx + s_, -0.75 + 0.31, crown(lx) + 0.42), (0.1, 0.02, 0.04), "steel")
    # cleats beside the bollards
    for bx in (kd_x(0.06), kd_x(0.12), kd_x(0.75), kd_x(0.905)):
        for hand in (PORT, STBD):
            yc = hand * max(0.18, h.half_at(bx) - 0.45)
            xc = bx - 1.0
            zc = yard.deck(xc) + 0.01
            yard.on(xc).box((xc, yc, zc + 0.06), (0.08, 0.08, 0.12), "steel")
            if fine:
                m.box((xc, yc, zc + 0.13), (0.42, 0.07, 0.04), "steel")
    # her anchor in its pocket on the starboard bow, the hawse on the deck above
    ax, az = kd_x(0.03), 2.5
    p, n = h.side(ax, az, STBD)
    t_ = Z.cross(n).normalized()                              # (along her skin, level; and up it)
    u_ = n.cross(t_)
    if u_.z < 0:
        u_ = -u_
    yard.on(ax)

    def flat(pts2, paint, lift):                              # (a convex plate lying on her skin here, its points (along, up))
        vs = [p + t_ * a_ + u_ * b_ + n * lift for a_, b_ in pts2]
        c_ = sum(vs, Vector()) / len(vs)
        k_ = len(vs)
        m.add(vs + [c_], [(i, (i + 1) % k_, k_) for i in range(k_)], paint, False, lambda q: n)
    flat([(0.414 * math.cos(math.radians(d)) + (0.05 if math.cos(math.radians(d)) > 0 else -0.05), 0.33 * math.sin(math.radians(d))) for d in range(0, 360, 20)], "black", 0.012)   # (the pocket)
    if fine:                  # (in it the anchor: its shank up into the hawse, its crown and two flukes turned up either side)
        flat([(-0.04, -0.12), (0.04, -0.12), (0.04, 0.33), (-0.04, 0.33)], "steel", 0.03)
        flat([(-0.14, -0.27), (0.14, -0.27), (0.2, -0.14), (-0.2, -0.14)], "steel", 0.03)
        for s_ in (-1.0, 1.0):
            flat([(s_ * 0.1, -0.15), (s_ * 0.2, -0.26), (s_ * 0.36, 0.08), (s_ * 0.29, 0.14)][::int(s_)], "steel", 0.032)
        flat([(-0.07, 0.24), (0.07, 0.24), (0.07, 0.3), (-0.07, 0.3)], "steel", 0.034)
    hx_ = ax - 0.6
    m.disc((hx_, -max(0.12, h.half_at(hx_) * 0.4), yard.deck(hx_) + 0.04), Z, 0.16, "black", 10)
    return (ax, az)


# ---- Italy's ocean boat: the Marconi class (CRDA Monfalcone, 1939-40), her tower as built ------------------------------
# The historian's measurements of 2026-11-24: 76.5 m by 6.81 over her side bulges, 1.9 m of freeboard amidships rising
# to 3 m at her stem head and falling to 1.2 m at her stern; the tall, round-fronted Italian tower, 11.5 m long and its
# screen 3.6 m over the casing, its periscope standards hidden in a tall fairwater over its after half; one 100 mm/47 on a
# round platform forward of it, open, no shield; two twin 13.2 mm Bredas in wells on the tower, raised for action; four
# tubes in her bow and four in her stern. Every shape is our own; the class gives the proportions and the fittings.
ITA_L = 76.5
# her code letters, white on each side of her tower in her light grey of 1939-40 (the period's two letters from a boat's
# name, block capitals about 1 m high). Our own pair: not the code of any boat of the class
ITA_CODE = "RT"
ITA_GLYPHS = {
    "R": [[(0.0, 0.0), (0.0, 1.0)], [(0.0, 1.0), (0.42, 1.0), (0.56, 0.95), (0.62, 0.84), (0.62, 0.7), (0.56, 0.59), (0.42, 0.54), (0.0, 0.54)], [(0.3, 0.54), (0.62, 0.0)]],
    "T": [[(0.0, 1.0), (0.62, 1.0)], [(0.31, 1.0), (0.31, 0.0)]],
}


def ita_x(f):
    """Metres forward of her middle at the share `f` of her length from her stem head."""
    return ITA_L * 0.5 - ITA_L * f


class ItaHull(Hull):
    """The hull of the Marconi class: the plain boat's lines with her own casing and two marks of the class. Her casing
    is 3 m across amidships and narrows to a sharp, flared vee at her raked stem (wider at its edge than her waterline
    there, so her upper bow overhangs) and to 0.6 m at her stern (`HC`); and her external ballast tanks show as a soft
    bulge along her waterline between 0.2 and 0.8 of her length, 0.2 m beyond the pressure hull's line, gentler than
    the German boat's saddle tanks (`bulge`)."""

    BOOT = 0.35                  # (the top of her boot topping)
    BULGE = 0.2
    # the casing's half breadth at its edge, by the share of her length from her stem head
    HC = ((0.0, 0.3), (0.02, 0.5), (0.05, 0.85), (0.1, 1.2), (0.17, 1.42), (0.25, 1.5), (0.72, 1.5), (0.8, 1.38), (0.87, 1.12), (0.93, 0.78), (0.97, 0.5), (1.0, 0.3))

    def __init__(self, **kw):
        super().__init__(**kw)
        # the plating's seams along her sides (`Yard.hull`): one between her two rows of slots, one over the upper row
        self.seams = ((0.6, -0.93, 0.94), (0.8, -0.94, 0.955))

    def half_deck(self, u):
        x = self.frame_x(u) + self.lean(u)
        return _pchip(self.HC, (self.L * 0.5 - x) / self.L)

    def bulge(self, u, z):
        along = smooth((u + 0.72) / 0.16) * smooth((0.7 - u) / 0.16)
        return self.BULGE * along * math.exp(-((z + 0.15) / 0.75) ** 2)

    def point(self, u, where, hand=PORT):
        p = Hull.point(self, u, where, hand)
        p.y += hand * self.bulge(u, p.z)
        return p


def ita_twin13(yard, n, x, z, facing, lift=14.0, well=0.5, fixed=False):
    """A twin 13.2 mm Breda on its retractable mount (the historian, 2026-11-24): a pillar rising out of a well in the
    tower's deck, the two guns side by side in their cradle about 1 m over the deck, each with its 30-round box magazine
    upright on top, shoulder rests behind them for the gunner and a ring sight over them. To house it the guns are lifted
    upright (`aa.mount.<n>.guns`: plus lifts their muzzles from their rest, 62 stands them upright) and the mount slides
    down into its well (`aa.mount.<n>`: 0 raised for action, 2.3 housed); the well's lid, `aa.lid.<n>`, stands open
    beside it (0) and closes flush over it (100). Gives the socket aa.N at the muzzles. `fixed` (her tower as cut down in
    1942): no well and no lid, the mount fixed on its pillar in the open (`aa.mount.<n>` a fixed part); only the guns
    lift."""
    m = yard.m
    fine = m.fine
    a, e = math.radians(facing), math.radians(lift)
    flat = Vector((math.cos(a), math.sin(a), 0.0))
    side = Vector((-math.sin(a), math.cos(a), 0.0))
    f = (flat * math.cos(e) + Z * math.sin(e)).normalized()
    up = f.cross(side).normalized()
    if up.z < 0:
        up = -up
    half = yard.half(x)
    lid = None
    if not fixed:
        # the well: a low coaming round a dark mouth, and its lid hinged on the coaming's far side from the guns, standing open
        m.use(half)
        m.lathe((x, 0, z - 0.02), Z, [(0.0, well + 0.07), (0.06, well + 0.07), (0.08, well + 0.03), (0.08, well)], "upper", 20 if fine else 8, caps=(False, False))
        m.disc((x, 0, z + 0.004), Z, well, "black", 20 if fine else 8)
        hinge = Vector((x, 0, z + 0.07)) - flat * (well + 0.04)
        lid = m.part(f"aa.lid.{n}", half, tuple(hinge), axis=tuple(side), limits=[0, 100], kind="turn",
                     note="the lid of a twin 13.2 mm mount's well: stands open (0) while the mount is up; plus closes it flush over the well (100)")
        m.use(lid)
        lean = math.radians(100.0)                                 # (open: 100 degrees up from closed, leaning a little away from the guns)
        face = flat * math.cos(lean) + Z * math.sin(lean)
        mid = hinge + face * (well + 0.03)
        m.lathe(mid, side.cross(face).normalized(), [(0.0, well + 0.03), (0.04, well + 0.03), (0.05, well)], "upper", 20 if fine else 8)
        if fine:                                                   # (its hinge's two knuckles)
            for s_ in (-0.25, 0.25):
                m.rod(hinge + side * (s_ - 0.06), hinge + side * (s_ + 0.06), 0.035, "steel", sides=8)
        pn = m.part(f"aa.mount.{n}", half, (x, 0.0, z), slide=(0, 0, -1), slide_limits=[0.0, 2.3], kind="slide",
                    note="a twin 13.2 mm Breda on its retractable mount: raised for action (0); plus lowers it into its well in the tower (2.3 houses it, its guns lifted upright first), the lid then closes over it")
    else:
        pn = m.part(f"aa.mount.{n}", half, (x, 0.0, z), kind="fixed",
                    note="a twin 13.2 mm Breda fixed on its pillar in the open (her tower as cut down in 1942: no well); only its guns move")
    m.use(pn)
    c = Vector((x, 0.0, z + 0.98))                                 # (the cradle's trunnions, 1 m over the deck)
    if fixed:                 # (its pillar stands on the deck, a bolted foot round it)
        m.lathe((x, 0, z - 0.01), Z, [(0.0, 0.3), (0.05, 0.3), (0.08, 0.17), (0.58, 0.13), (0.64, 0.19), (0.72, 0.19)], "upper", 12 if fine else 6)
    else:
        m.lathe((x, 0, z - 1.05), Z, [(0.0, 0.15), (1.05 + 0.58, 0.13), (1.05 + 0.64, 0.19), (1.05 + 0.72, 0.19)], "upper", 12 if fine else 6)
    for hand in (PORT, STBD):                                      # (the yoke: a cheek each side holding the cradle)
        m.box(c - Z * 0.14 + side * hand * 0.26, (0.18, 0.04, 0.34), "upper", yaw=facing)
    gn = m.part(f"aa.mount.{n}.guns", pn, tuple(c), axis=tuple(-side), limits=[-15, 62], kind="turn",
                note="a twin 13.2 mm's cradle and guns: plus lifts their muzzles from their rest, 14 degrees up (62 stands them upright, to be housed)")
    m.use(gn)
    m.rod(c + side * 0.27, c - side * 0.27, 0.04, "steel", sides=8)
    m.box(c - f * 0.05, (0.42, 0.36, 0.1), "upper", yaw=facing, pitch=lift)                     # (the cradle)
    for hand in (PORT, STBD):
        g = c + side * hand * 0.13 + up * 0.09
        m.box(g - f * 0.06, (0.64, 0.1, 0.15), "steel", yaw=facing, pitch=lift)                 # (the gun's body)
        m.rod(g + f * 0.24, g + f * 1.22, 0.026, "steel", sides=8 if fine else 4)              # (its barrel)
        if fine:
            for k in range(6):                                     # (the finned cooling sleeve over the barrel's rear part)
                q = g + f * (0.32 + k * 0.06)
                m.lathe(q, f, [(0.0, 0.045), (0.022, 0.045)], "steel", 8)
            m.lathe(g + f * 1.18, f, [(0.0, 0.03), (0.1, 0.042)], "steel", 8)                  # (the flash hider)
            m.box(g + up * 0.19 - f * 0.08, (0.2, 0.055, 0.26), "steel", yaw=facing, pitch=lift - 8.0)    # (the box magazine, upright on top)
            m.rod(g - f * 0.38, g - f * 0.38 - up * 0.13, 0.016, "steel", sides=5)              # (the spade grip)
            m.rod(g - f * 0.38 - up * 0.13 - side * 0.05, g - f * 0.38 - up * 0.13 + side * 0.05, 0.018, "steel", sides=5)
    if fine:
        for hand in (PORT, STBD):                                  # (the gunner's shoulder rests)
            r0 = c - f * 0.35 + side * hand * 0.2
            m.rod(c - f * 0.1 + side * hand * 0.19, r0 - f * 0.12, 0.016, "steel", sides=4)
            m.box(r0 - f * 0.14 - up * 0.02, (0.06, 0.08, 0.2), "rope", yaw=facing, pitch=lift)
        ring = c + up * 0.36 + f * 0.25                            # (the ring sight on its post)
        m.rod(c + up * 0.06 + f * 0.25, ring - up * 0.1, 0.012, "steel", sides=4)
        hoop(m, ring, f, 0.1, 0.008, "steel", sides=12)
    k_ = sum(1 for sk in m.sockets if sk["name"].startswith("aa.")) + 1
    m.socket(f"aa.{k_}", c + f * 1.32 + up * 0.09, f, gn, "a twin 13.2 mm's muzzles: tracer starts here")
    return pn, gn, lid


def ita_gun(yard, gx, gz):
    """Her 100 mm/47 on its open pedestal mounting (the historian, 2026-11-24): no shield; a round platform 2.6 m across
    flush with the casing; a pedestal about 1 m tall and the carriage on it, its trunnions 1.25 m over the casing; a long
    slender barrel, 4.7 m from the breech's face to the muzzle, in gunmetal; the cradle with its recoil cylinder under the
    barrel and the run-out cylinder over it; the layer's seat and sight to port, the trainer's to starboard, each with
    its handwheel and shoulder rest. Parts as `Yard.turret` makes them: `turret.A` trains (150 degrees each way: the
    tower stops it astern), `turret.A.gun.1` lifts (-5 to 40) and runs back. Returns (the turret, [its gun])."""
    m = yard.m
    fine = m.fine
    half = yard.half(gx)
    m.use(half)
    # the platform: a round plate let into the casing, a bolted rim round it
    m.lathe((gx, 0, gz - 0.06), Z, [(0.0, 1.3), (0.08, 1.3), (0.1, 1.27)], "deck", 28 if fine else 8)
    if fine:
        m.lathe((gx, 0, gz + 0.02), Z, [(0.0, 1.31), (0.035, 1.31), (0.045, 1.25)], "upper", 28, caps=(False, False))
        for k in range(32):
            t = 2.0 * math.pi * k / 32
            c_ = Vector((gx + 1.17 * math.cos(t), 1.17 * math.sin(t), gz + 0.045))
            m.add([c_ - X * 0.02, c_ - Y * 0.02, c_ + X * 0.02, c_ + Y * 0.02], [(0, 1, 2, 3)], "seam", False, lambda w: Z)
    tname = m.part("turret.A", half, (gx, 0.0, gz + 0.45), axis=(0, 0, -1), limits=[-150, 150], kind="turn",
                   note="trains: plus turns it clockwise seen from above, so its bearing is its rest bearing plus the turn (0 ahead, 90 to starboard, 180 astern); rest bearing 0; about 12 degrees a second")
    m.parts[m.part_at[tname]].rest = 0.0
    m.parts[m.part_at[tname]].rate = 12.0
    m.use(tname)
    z = gz + 0.04
    tz = gz + 1.25                                                 # (the trunnions' height)
    m.lathe((gx, 0, z), Z, [(0.0, 0.52), (0.07, 0.52), (0.12, 0.34), (0.24, 0.26), (0.84, 0.23), (0.9, 0.33), (0.98, 0.33)], "upper", 20 if fine else 6)
    m.box((gx - 0.06, 0, z + 1.0), (0.78, 0.56, 0.08), "upper")                 # (the carriage's floor)
    for hand in (PORT, STBD):                                      # (its two cheeks, the trunnions in their heads)
        for yy, way in ((0.24, 1.0), (0.2, -1.0)):
            m.add([Vector((gx - 0.4, hand * yy, z + 0.96)), Vector((gx + 0.34, hand * yy, z + 0.96)), Vector((gx + 0.18, hand * yy, tz + 0.12)), Vector((gx - 0.14, hand * yy, tz + 0.12))],
                  [(0, 1, 2, 3)], "upper", False, lambda q, hh=hand, w_=way: Vector((0.0, hh * w_, 0.0)))
        m.box((gx + 0.02, hand * 0.22, tz + 0.12), (0.32, 0.04, 0.02), "upper")
        m.rod((gx, hand * 0.18, tz), (gx, hand * 0.3, tz), 0.08, "steel", sides=10 if fine else 6)
        if fine:
            # the layer's handwheel to port, the trainer's to starboard; each man's seat on its arm off the carriage
            w = Vector((gx - 0.26, hand * 0.5, z + 1.18))
            m.rod(w - Y * hand * 0.26, w, 0.022, "steel", sides=6)
            hoop(m, w, Y, 0.14, 0.014, "steel", sides=14)
            for a_ in (0.0, 120.0, 240.0):
                d = Vector((math.cos(math.radians(a_)), 0.0, math.sin(math.radians(a_))))
                m.rod(w, w + d * 0.13, 0.01, "steel", sides=4, caps=(False, False))
            m.rod(w + Vector((0.14, 0.0, 0.0)), w + Vector((0.14, hand * 0.08, 0.0)), 0.014, "steel", sides=5)
            seat = Vector((gx - 0.55, hand * 0.62, z + 0.72))
            m.rod(Vector((gx - 0.2, hand * 0.25, z + 0.98)), seat + Vector((0.08, 0.0, -0.03)), 0.025, "upper", sides=6)
            m.box(seat, (0.3, 0.28, 0.05), "rope")
            m.box(seat + Vector((-0.15, 0.0, 0.16)), (0.04, 0.26, 0.28), "rope")
    piv = Vector((gx, 0.0, tz))
    gname = m.part("turret.A.gun.1", tname, tuple(piv), axis=(0, -1, 0), limits=[-5, 40], slide=(-1, 0, 0), slide_limits=[0.0, 0.45], kind="turn",
                   note="a gun: plus lifts the muzzle; slides back along its own length when it fires")
    m.use(gname)
    e = math.radians(2.0)
    a = Vector((math.cos(e), 0.0, math.sin(e)))
    up = Vector((-math.sin(e), 0.0, math.cos(e)))
    sides = 16 if fine else 6
    m.lathe(piv - a * 0.62, a, [(0.0, 0.13), (0.04, 0.165), (1.5, 0.165), (1.54, 0.14)], "upper", sides)                     # (the cradle)
    m.lathe(piv - a * 0.98, a, [(0.0, 0.15), (0.03, 0.19), (0.34, 0.19), (0.37, 0.17)], "gunmetal", sides)                   # (the breech ring)
    m.box(piv - a * 0.9 - up * 0.02, (0.22, 0.28, 0.32), "gunmetal", pitch=2.0)                                              # (its block)
    m.lathe(piv + a * 0.9, a, [(0.0, 0.128), (0.9, 0.12), (0.93, 0.106), (2.62, 0.093), (2.65, 0.104), (2.8, 0.104), (2.82, 0.097)], "gunmetal", sides, caps=(False, True))
    tip = piv + a * 3.72
    m.disc(tip + a * 0.002, a, 0.05, "black", 10 if fine else 6)
    if fine:
        m.rod(piv - a * 0.45 - up * 0.19, piv + a * 0.88 - up * 0.19, 0.075, "upper", sides=10)       # (the recoil cylinder)
        m.rod(piv - a * 0.3 + up * 0.19, piv + a * 0.84 + up * 0.19, 0.06, "upper", sides=10)        # (the run-out cylinder)
        m.rod(piv - a * 0.95 + Y * 0.19 + up * 0.04, piv - a * 0.95 + Y * 0.36 - up * 0.1, 0.016, "steel", sides=5)     # (the breech lever)
        m.box(piv - a * 1.12 - up * 0.08, (0.08, 0.36, 0.05), "steel", pitch=2.0)                     # (the loading tray's lip)
        for hand in (PORT, STBD):                                  # (a sight each side on a bracket off the cradle, a shoulder rest behind it)
            sx = piv + Y * hand * 0.33 + up * 0.13
            m.box(piv + Y * hand * 0.22 + up * 0.09 + a * 0.05, (0.2, 0.14, 0.05), "upper", pitch=2.0)
            m.box(sx + a * 0.02, (0.36, 0.09, 0.15), "upper", pitch=2.0)
            m.rod(sx - a * 0.32 + up * 0.11, sx + a * 0.36 + up * 0.11, 0.033, "steel", sides=8)
            m.disc(sx + a * 0.365 + up * 0.11, a, 0.027, "glass", 8)
            m.lathe(sx - a * 0.32 + up * 0.11, -a, [(0.0, 0.035), (0.05, 0.046), (0.07, 0.046)], "rope", 8, caps=(False, True))
            rest = sx - a * 0.64 + Y * hand * 0.1 - up * 0.02
            m.rod(sx - a * 0.12 - up * 0.04, rest, 0.018, "steel", sides=5)
            m.box(rest - a * 0.02, (0.06, 0.07, 0.24), "rope", pitch=2.0)
    m.socket("muzzle.turret.A.1", tip, a, gname, "flash, smoke and the shell leave here")
    return tname, [gname]


def ita_tower(yard, Z0, marks, rng, code=ITA_CODE, cut=False):
    """Her tower as built, 1939-41 (the historian, 2026-11-24), the class's mark: 11.5 m long and 2.6 m across, from
    x 6.9 to -4.6. Its fore end a full half round in plan the whole way up, its face leaning back a little, a spray
    deflector round it at 55% of its height; the main body, sides parallel, to x -0.7, its bridge screen 3.6 m over the
    casing with its lip rolled out and the bridge's floor 1.1 m under that; in the bridge's after half the periscope
    fairwater, plated, rising 1.15 m over the screen with the two standards' heads out of its top (the forward one, the
    search periscope, the taller); abaft the main body the after step, its floor 0.8 m under the bridge's inside a
    bulwark, its plan rounding in to the tower's after end; a twin 13.2 mm in a well in the fore part of the bridge
    (x 6.3) and another on the step (x -2.3); the compass, the torpedo sight's post and a voicepipe on the bridge; the
    direction-finding loop to starboard abaft it; the ensign's staff at the after end; her two code letters on each side.
    Plated and riveted, a row of small holes along its foot, the foot curving out into the casing. Returns what the rest
    of her is hung from (a dict).

    `cut`: her tower as cut down at Bordeaux for her patrols of 1942-43 (the review of 2026-11-24: the two boats of the
    class that lived into 1942 made those patrols with it). 8.5 m long, from x 6.9 to -1.6, its screen 3 m over the
    casing and the fairwater lowered with it (the standards' heads keep their height, 7.3 m over the water); abaft it,
    where the after step was, an open railed platform on the step's old level with the second twin 13.2 mm fixed on its
    pillar at x -2.3; the forward twin fixed in the open on the forward bridge. No wells and no lids: `dive` and
    `surface` only lift their guns. No code letters."""
    m, h = yard.m, yard.h
    fine = m.fine
    stains, pale, dark = marks
    key = lambda v: (round(v.x, 3), round(v.y, 3), round(v.z, 3))
    X0, X1, HB = 6.9, (-3.45 if cut else -4.6), 1.3
    XS = X0 - HB                                               # (where the half round of its front begins)
    XM = -1.6 if cut else -0.7                                 # (the main body's after face)
    TOP = Z0 + (3.0 if cut else 3.6)
    FLOOR = TOP - 1.1
    PLAT, PB = Z0 + 1.7, Z0 + (1.72 if cut else 2.62)          # (the after step's floor and the top of its bulwark; cut down, the platform's edge)
    FT = TOP + 1.15                                            # (the top of the periscope fairwater)
    RAKE = 0.07                                                # (its front leans back 7 cm in every metre)
    if cut:
        code = None

    def lean_of(x):
        return smooth((x - (XS - 0.9)) / (HB + 0.9))

    def at(q, z):
        return Vector((q.x - RAKE * (z - Z0) * lean_of(q.x), q.y, z))

    # ---- the main body: its plan, the after face square but for a small round at each corner
    rc = 0.08
    plan = [(XM + rc + rc * math.cos(math.radians(d)), HB - rc + rc * math.sin(math.radians(d))) for d in (180, 135)]
    n_side = 16 if fine else 3
    for i in range(n_side + 1):
        plan.append((XM + rc + (XS - XM - rc) * i / n_side, HB))
    steps = 28 if fine else 6
    for i in range(1, steps):
        a = math.pi * 0.5 - math.pi * i / steps
        plan.append((XS + HB * math.cos(a), HB * math.sin(a)))
    plan += [(px, -py) for px, py in reversed(plan[2:2 + n_side + 1])]
    plan += [(XM + rc + rc * math.cos(math.radians(d)), -(HB - rc) + rc * math.sin(math.radians(d))) for d in (225, 180)]
    pts, outs, _ = _kd_outward_closed(plan)
    npl = len(pts)
    is_aft = [q.x < XM + 0.03 and abs(q.y) < HB - 0.05 for q in pts]
    m.use(yard.half(X0))
    shares = [0.0, 0.07, 0.17, 0.3, 0.44, 0.58, 0.72, 0.85, 0.95] if fine else [0.0, 0.5]
    rings = [[at(pts[i], Z0 + (TOP - 0.2 - Z0) * s / shares[-1]) for i in range(npl)] for s in shares]
    rings.append([at(pts[i], TOP - 0.2) for i in range(npl)])
    lip = [0.0 if is_aft[i] else 0.08 for i in range(npl)]
    rings.append([at(pts[i], TOP - 0.06) + outs[i] * lip[i] * 0.75 for i in range(npl)])
    rings.append([at(pts[i], TOP) + outs[i] * lip[i] for i in range(npl)])
    m.skin(rings, "upper", closed=True)
    t_out = rings[-1]
    t_in = [at(pts[i], TOP) - outs[i] * 0.06 for i in range(npl)]
    f_in = [at(pts[i], FLOOR) - outs[i] * 0.06 for i in range(npl)]
    m.add(t_out + t_in, [(i, (i + 1) % npl, npl + (i + 1) % npl, npl + i) for i in range(npl)], "upper", False, lambda q: Z)
    m.skin([f_in, t_in], "upper", closed=True, inside=True)
    c_ = sum(f_in, Vector()) / npl
    m.add(f_in + [c_], [(i, (i + 1) % npl, npl) for i in range(npl)], "bridge", False, lambda q: Z)

    # ---- the spray deflector round its fore end, half way up (55%), dying into the sides
    zl = Z0 + 0.55 * (TOP - Z0)
    line = [(XS - 1.2, HB), (XS - 0.6, HB)] + [(XS + HB * math.cos(math.radians(d)), HB * math.sin(math.radians(d))) for d in range(90, -91, -10 if fine else -30)] \
        + [(XS - 0.6, -HB), (XS - 1.2, -HB)]
    ledge(m, [(px - RAKE * (zl - Z0) * lean_of(px), py) for px, py in line], zl, 0.13, "upper", thick=0.04)

    # ---- the after step: its sides go on from the main body's, its plan rounds in to the tower's after end
    PA = -2.5                                                  # (where its sides begin to round in)
    hs = HB - 0.012                                            # (a hair inside the main body's sides, where the two overlap)
    nq = 12 if fine else 3
    half_plan = [(XM + 0.25, hs)] + [(XM - (XM - PA) * i / 3.0, hs) for i in range(1, 4)] \
        + [(PA + (X1 - PA) * math.sin(math.pi * 0.5 * i / nq), hs * math.cos(math.pi * 0.5 * i / nq) ** 0.85) for i in range(1, nq)]
    splan = half_plan + [(X1, 0.0)] + [(px, -py) for px, py in reversed(half_plan)]
    sp, so, _ = _kd_outward_closed(splan)
    nsp = len(sp)
    inside_main = [q.x > XM - 0.02 for q in sp]
    m.use(yard.half(PA))
    srings = [[q + Z * z_ for q in sp] for z_ in (((Z0, Z0 + 0.5, Z0 + 1.1, Z0 + 1.45) if cut else (Z0, Z0 + 0.5, Z0 + 1.1, Z0 + 1.7, PB - 0.2)) if fine else (Z0, PB - 0.2))]
    slip = [0.0 if inside_main[i] or cut else 0.06 for i in range(nsp)]      # (cut down, the platform's edge has no lip)
    srings.append([sp[i] + so[i] * slip[i] * 0.75 + Z * (PB - 0.06) for i in range(nsp)])
    srings.append([sp[i] + so[i] * slip[i] + Z * PB for i in range(nsp)])
    m.skin(srings, "upper", closed=True)
    s_in = [q - o * 0.05 + Z * PB for q, o in zip(sp, so)]
    s_fl = [q - o * 0.05 + Z * PLAT for q, o in zip(sp, so)]
    m.add(srings[-1] + s_in, [(i, (i + 1) % nsp, nsp + (i + 1) % nsp, nsp + i) for i in range(nsp)], "upper", False, lambda q: Z)
    m.skin([s_fl, s_in], "upper", closed=True, inside=True)
    sc = sum(s_fl, Vector()) / nsp
    m.add(s_fl + [sc], [(i, (i + 1) % nsp, nsp) for i in range(nsp)], "bridge", False, lambda q: Z)

    # ---- the foot of the whole tower, curving out into the casing (rust gathers in it)
    foot_plan = [(px, py) for px, py in half_plan[::-1] if px < XM] + [(px, py) for px, py in plan if py > 0 and px > XM + 0.05]
    port_run = [q for q in foot_plan if q[1] > 0]
    port_run.sort(key=lambda q: q[0])
    fp = [(X1, 0.0)] + port_run + [(X0, 0.0)] + [(px, -py) for px, py in reversed(port_run)]
    if fine:
        total, where = walk(fp)
        ring = [where(total * i / 200.0) for i in range(200)]
        first = len(m.verts)
        m.use(yard.half(XS))
        lines = [[Vector((q.x + o.x * reach, q.y + o.y * reach, Z0 + up_)) for q, o in ring] for reach, up_ in ((0.13, -0.03), (0.065, 0.02), (0.024, 0.085), (0.0, 0.21))]
        m.skin(lines, "upper", closed=True)
        # (the review of 2026-11-24: rust and salt laid evenly along it, it faced the sky and read from the battle camera as a
        #  pale salmon pinstripe round her tower's foot. It is dirty, a little darker than the wall, with no salt; its rust
        #  lies only in short patches under the holes that weep, darkened as much as it is rusty: see the holes below)
        fillet = list(m.verts[first:])
        for v in fillet:
            stains[key(v)], pale[key(v)] = 0.0, 0.0
            dark[key(v)] = 0.1 * min(1.0, max(0.0, 1.0 - (v.z - Z0) / 0.21)) * (0.8 + 0.2 * math.sin(v.x * 0.9 + v.y * 1.7))
    else:
        fillet = []

    # ---- plating: seams round it and up it, a row of rivets beside each (clear of the code letters)
    if fine:
        rk = lambda x_, z_: -RAKE * (z_ - Z0) * lean_of(x_)
        plating(m.use(yard.half(X0)), plan, Z0 + 0.23, TOP - 0.24, [Z0 + 0.9, FLOOR - 0.06], every=1.4, rake=rk)
        plating(m.use(yard.half(PA)), [q for q in splan if q[0] < XM - 0.05], Z0 + 0.23, PB - 0.22, [Z0 + 0.9] if not cut else [], every=1.4)

    # ---- the periscope fairwater: a tall faired housing in the bridge's after half, its front raked, narrowing aft
    def fw_ring(z, nose=0.0, narrow=1.0):
        t = (z - (FLOOR - 0.05)) / (FT - FLOOR + 0.05)
        xf, xr, w = lerp(4.05, 3.45, min(max(t, 0.0), 1.0) ** 0.9) - nose, lerp(-0.62, 0.28, t), lerp(0.7, 0.52, t) * narrow
        xm = xf - 0.45 * (xf - xr)
        out_ = []
        for k in range(28 if fine else 10):
            a = 2.0 * math.pi * k / (28 if fine else 10)
            ca, sa = math.cos(a), math.sin(a)
            out_.append(Vector((xm + (xf - xm) * ca, w * sa, z)) if ca >= 0 else Vector((xm + (xm - xr) * ca, w * sa * (1.0 + 0.35 * ca), z)))
        return out_
    levels = ([fw_ring(z) for z in (FLOOR - 0.05, FLOOR + 0.6, TOP, TOP + 0.45, FT - 0.25, FT - 0.08)] + [fw_ring(FT - 0.025, 0.05, 0.93), fw_ring(FT, 0.16, 0.78)]) if fine \
        else [fw_ring(z) for z in (FLOOR - 0.05, FT)]
    m.use(yard.half(1.5))
    m.skin(levels, "upper", caps=(False, True), cap_paint="roof")
    if fine:
        for k in (4, 7, 21, 24):                               # (its plates' butts, up each side; a seam round it at the screen's height)
            run = [lv[k] for lv in levels[:6]]
            m.strip(run, [Vector((0.0, q.y, 0.0)).normalized() for q in run], 0.011, "seam", 0.008)
        rz = levels[2]
        m.strip(rz + rz[:1], [Vector((q.x - (sum(p.x for p in rz) / len(rz)), q.y, 0.0)).normalized() for q in rz + rz[:1]], 0.011, "seam", 0.008)
    # the two standards, tapering, their heads out of its top; the periscopes housed in them
    tops = []
    for i, (px, r0, high, rp) in enumerate(((3.06, 0.225, Z0 + 5.42, 0.1), (0.77, 0.21, Z0 + 5.12, 0.075))):
        m.use(yard.half(px))
        m.lathe((px, 0, FT - 0.3), Z, [(0.0, r0 * 0.86), (high - FT + 0.3 - 0.06, r0 * 0.74), (high - FT + 0.3, r0 * 0.62)], "upper", 16 if fine else 6)
        if fine:
            m.lathe((px, 0, high - 0.01), Z, [(0.0, rp + 0.05), (0.08, rp + 0.045), (0.11, rp + 0.02)], "steel", 12)
        head = high + (0.5 if i == 0 else 0.4)
        pn = m.part(f"periscope.{i + 1}", yard.half(px), (px, 0, high + 0.4), slide=(0, 0, 1), slide_limits=[0.0, 4.2], kind="slide",
                    note="a periscope: slides up out of its standard" + (" (the search periscope, forward)" if i == 0 else " (the attack periscope)"))
        m.use(pn)
        m.rod((px, 0, FLOOR), (px, 0, head), rp, "steel", sides=10 if fine else 6)
        if fine:
            if i == 0:        # (a broad head, its window big)
                m.lathe((px, 0, head), Z, [(0.0, rp), (0.06, rp * 1.08), (0.3, rp * 1.08), (0.36, rp * 0.45)], "steel", 12)
                m.disc((px + rp * 1.1, 0, head + 0.19), (1, 0, 0), rp * 0.5, "glass", 8)
            else:             # (a slim head with a small window)
                m.lathe((px, 0, head), Z, [(0.0, rp), (0.08, rp * 0.72), (0.3, rp * 0.55), (0.35, rp * 0.25)], "steel", 10)
                m.disc((px + rp * 0.57, 0, head + 0.22), (1, 0, 0), rp * 0.38, "glass", 8)
        else:
            m.box((px + 0.03, 0, head + 0.15), (0.2, 0.18, 0.3), "steel")
        m.socket(f"periscope.{i + 1}", (px, 0, head + 0.3), (0, 0, 1), pn, "the periscope's head: its feather of spray starts here when she runs just under")
        tops.append(head)
    m.use(yard.half(X0))

    # ---- on the bridge: the hatch down into her, the compass, the torpedo sight's post, a voicepipe; the forward mount's well
    aa = []
    if fine:
        m.lathe((4.45, 0, FLOOR), Z, [(0.0, 0.36), (0.1, 0.36), (0.13, 0.31)], "upper", 16)
        m.lathe((4.45, 0, FLOOR + 0.1), Z, [(0.0, 0.03), (0.07, 0.03), (0.07, 0.13), (0.1, 0.13)], "steel", 10)
        m.lathe((5.15, 0.0, FLOOR), Z, [(0.0, 0.16), (0.82, 0.14), (0.86, 0.19), (1.0, 0.19), (1.12, 0.12)], "upper", 12)          # (the compass's binnacle)
        m.lathe((5.15, 0.0, FLOOR + 1.0), Z, [(0.0, 0.17), (0.08, 0.08)], "brass", 12)
        # (the torpedo sight on its post, clear of the forward well's lid where it stands open)
        m.rod((5.55, -0.65, FLOOR), (5.55, -0.65, FLOOR + 1.0), 0.05, "upper", sides=8)
        m.box((5.55, -0.65, FLOOR + 1.03), (0.16, 0.24, 0.07), "upper")
        for hand in (PORT, STBD):
            m.rod((5.42, -0.65 + hand * 0.07, FLOOR + 1.1), (5.72, -0.65 + hand * 0.07, FLOOR + 1.1), 0.045, "steel", rb=0.056, sides=8)
        m.rod((5.5, 0.55, FLOOR), (5.5, 0.55, FLOOR + 0.85), 0.04, "steel", sides=6)                                            # (a voicepipe)
        m.lathe((5.5, 0.55, FLOOR + 0.85), Z, [(0.0, 0.06), (0.08, 0.065), (0.1, 0.03)], "brass", 8)
        for hand in (PORT, STBD):     # (her side lights on the main body's sides, near its front)
            m.box((XS - 0.35, hand * (HB + 0.04), TOP - 0.55), (0.16, 0.08, 0.18), "steel")
            m.disc((XS - 0.35, hand * (HB + 0.085), TOP - 0.55), (0, hand, 0), 0.055, "glass", 8)
        # small round windows in the front of the tower under the bridge: the enclosed conning position
        for d in (-28.0, 0.0, 28.0):
            q = Vector((XS + HB * math.cos(math.radians(d)), HB * math.sin(math.radians(d)), 0.0))
            o = (q - Vector((XS, 0.0, 0.0))).normalized()
            p_ = at(q, Z0 + (1.3 if cut else 2.2)) + o * 0.006
            m.disc(p_ + o * 0.012, o, 0.13, "glass", 12)
            hoop(m, p_ + o * 0.014, o, 0.15, 0.022, "steel", sides=12)
    # (the forward Breda's well: the review of 2026-11-24 measured its coaming, round x 6.25, standing 0.1 m out of the tower's
    #  front; at x 6.0 and 0.42 across it lies inside the inner wall, x 6.665 there, and clear of the binnacle)
    aa.append(ita_twin13(yard, 1, 6.0, FLOOR, 0.0, well=0.42, fixed=cut))
    m.use(yard.half(1.5))
    if fine:                  # the direction-finding loop on its post, to starboard abaft the bridge
        m.rod((1.6, -0.95, FLOOR), (1.6, -0.95, TOP + 0.3), 0.04, "upper", sides=6)
        m.lathe((1.6, -0.95, TOP + 0.26), Z, [(0.0, 0.06), (0.08, 0.06), (0.1, 0.03)], "upper", 8)
        hoop(m, (1.6, -0.95, TOP + 0.62), Y, 0.3, 0.02, "steel", sides=16)

    # ---- the after step: the after mount in its well (cut down: on its pillar on the open platform), the ladder up to the
    #  bridge, the ensign's staff at its after end
    aa.append(ita_twin13(yard, 2, -2.3, PLAT, 180.0, fixed=cut))
    LADX = -2.0 if cut else -1.6                               # (where the ladder climbs her port side from the casing to the step)
    m.use(yard.half(XM))
    if fine:
        ladder(m, (XM - 0.0, 0.62, PLAT), TOP - 0.05, (-1, 0, 0), wide=0.4)
        ladder(m, (LADX, hs + 0.01, Z0), PB - 0.08, (0, 1, 0), wide=0.38)          # (and up her port side from the casing to the step)
        # (the Bredas' ready-use locker under the bridge's after face: a lid 0.5 by 0.4 m and its two dogs. The review of
        #  2026-11-24: a door here could be no more than 0.75 m tall under the bridge, a crawl hole, not a door)
        m.box((XM - 0.11, -0.6, PLAT + 0.42), (0.22, 0.56, 0.46), "upper")
        m.box((XM - 0.225, -0.6, PLAT + 0.42), (0.012, 0.5, 0.4), "door")
        for s_ in (-0.17, 0.17):
            m.box((XM - 0.24, -0.6 + s_, PLAT + 0.56), (0.03, 0.05, 0.08), "steel")
        if cut:               # (the platform's guard rail round its edge, and its stanchions)
            run_ = [Vector((q.x, q.y, PLAT)) - o_ * 0.07 for q, o_ in zip(sp, so) if q.x < XM - 0.12]
            run_.sort(key=lambda q: (q.y < 0, -q.x if q.y >= 0 else q.x))      # (down her port side, round her after end, up her starboard side)
            run_ = run_[::2] + ([run_[-1]] if len(run_) % 2 == 0 else [])
            gap_ = [k for k, q in enumerate(run_) if q.y > 0 and abs(q.x - LADX) < 0.35]      # (open where the ladder comes up)
            for piece in ((run_[:gap_[0]], run_[gap_[-1] + 1:]) if gap_ else (run_,)):
                if len(piece) > 1:
                    railing(m, piece, high=0.9, every=0.75, paint="upper")
    m.use(yard.half(X1))
    sx = X1 + 0.32
    m.rod((sx, 0.0, PB - 0.35), (sx - 0.08, 0.0, PB + 2.2), 0.035, "upper", sides=5 if fine else 3)
    m.socket("ensign", (sx - 0.08, 0.0, PB + 2.05), (-1, 0, 0), yard.half(X1), "her ensign flies from a staff at the after end of her tower (in harbour)")

    # ---- her code letters on each side of the main body, mid-height (white in 1939-40; painted over from her Atlantic grey)
    code_box = (1.6, 4.4, Z0 + 1.05, Z0 + 2.15) if code else None
    if fine and code:
        high = 0.95
        stroke = high * 0.14
        w_ = len(code) * (0.62 + 0.26) * high - 0.26 * high
        xc, zc = 3.0, Z0 + 1.6
        for hand in (PORT, STBD):
            start, way = (xc + w_ / 2, -1.0) if hand == PORT else (xc - w_ / 2, 1.0)
            for j, ch in enumerate(code):
                a0 = j * (0.62 + 0.26) * high
                # (each stroke one strip, and each a few millimetres off the one before: where two strokes of one paint
                #  overlap in one plane, each shades the other black. Painted, so in what lies on a skin's paint: it casts no
                #  hairline of shadow, and painted out in her grey it is gone: it weathers as the wall under it, by where it
                #  is, and is as rough as the wall in the pictures, `stage.ship_look`)
                for k_s, stroke_line in enumerate(ITA_GLYPHS.get(ch, [])):
                    pts_ = [Vector((start + way * (a0 + s * high), hand * HB, zc + (t - 0.5) * high)) for s, t in stroke_line]
                    pts_[0] = pts_[0] - (pts_[1] - pts_[0]).normalized() * stroke * 0.5
                    pts_[-1] = pts_[-1] + (pts_[-1] - pts_[-2]).normalized() * stroke * 0.5
                    m.strip(pts_, [Vector((0, hand, 0))] * len(pts_), stroke * 0.5, m.on_paint("code"), 0.008 + 0.004 * k_s)

    # ---- salt runs down from the lip of the screen (laid before the patches low on its sides, which keep clear of the
    #  long ones): two to four a side, broad, each its own length (0.8 to 2.5 m), one or two on to the foot, wider and
    #  fainter; on the main body's flat sides, round its front and down the after step's side; never over her code
    #  letters, her side lights or the ladder on her port side, and stopping on the spray deflector where they meet it.
    #  (The second review of 2026-11-24: at 0.25-0.35 and 0.13-0.2 m to either side, with a thin core, her tower read
    #  from the battle camera as one clean grey box. Now 0.45-0.6 at their palest, 0.22-0.35 m to either side, and the
    #  core broad (shoulders at 0.7 of the width carrying 0.6 of the middle's), so each reads as a band.)
    zl_ = Z0 + 0.55 * (TOP - Z0)                               # (the spray deflector's height)
    x_ledge = XS - 1.2                                         # (where it dies into the flat side)
    runs = {PORT: [], STBD: []}
    if fine:
        for hand in (PORT, STBD):
            cands = [("flat", rng.uniform(XM + 0.45, (code_box[0] - 0.45) if code_box else XS - 1.6)), ("front", 0.0)]
            if rng.random() < 0.6:
                cands.append(("flat", rng.uniform((code_box[1] + 0.35) if code_box else XS - 0.95, XS - 0.68)))
            if not cut and (hand == STBD or rng.random() < 0.5):
                cands.append(("step", rng.uniform(-2.3, -2.15) if hand == PORT else rng.uniform(-2.3, -1.0)))
            to_foot = set(rng.sample(range(len(cands)), 2 if rng.random() < 0.4 else 1))
            for k_r, (where, xx) in enumerate(cands):
                lip_ = (PB - 0.2) if where == "step" else (TOP - 0.26)
                if where == "front":   # (round the front: a run down the half round, clear of the scuttles at 28 degrees)
                    d_ = math.radians(rng.uniform(48.0, 62.0)) * hand
                    q = Vector((XS + HB * math.cos(d_), HB * math.sin(d_), 0.0))
                    o = (q - Vector((XS, 0.0, 0.0))).normalized()
                elif where == "step":
                    q, o = Vector((xx, hand * hs, 0.0)), Vector((0.0, hand, 0.0))
                else:
                    q, o = Vector((xx, hand * HB, 0.0)), Vector((0.0, hand, 0.0))
                foot_ = k_r in to_foot and where != "step"
                if foot_:
                    long, peak, wide = lip_ - (Z0 + 0.5), rng.uniform(0.35, 0.45), rng.uniform(0.3, 0.4)
                else:
                    long, peak, wide = min(rng.uniform(0.8, 2.5), lip_ - (Z0 + 0.7)), rng.uniform(0.45, 0.6), rng.uniform(0.22, 0.35)
                if where == "front":   # (on the round a ribbon wider than this stands off the wall at its edges)
                    wide = min(wide, 0.25)
                elif where == "step":  # (on the step's flat side, clear of its rounding and of the ladder)
                    wide = min(wide, xx - (PA - 0.05), (XM - 0.08) - xx, 0.26, *((abs(xx - LADX) - 0.28,) if hand == PORT else ()))
                elif code_box and xx < code_box[0]:
                    wide = min(wide, code_box[0] - 0.05 - xx, xx - (XM + 0.12))
                else:              # (clear of the code letters and of the side light)
                    wide = min(wide, (XS - 0.47) - xx, xx - ((code_box[1] + 0.05) if code_box else XM + 0.12))
                if wide < 0.12:
                    continue
                if (where == "front" or xx + wide > x_ledge) and lip_ - long < zl_ + 0.1:
                    long = min(long, lip_ - (zl_ + 0.12))      # (it stops on the spray deflector)
                    foot_ = False
                nst = 11
                got = m.ribbon([at(q, lip_ - long * n_ / (nst - 1.0)) for n_ in range(nst)], [o] * nst, wide, "upper", 0.003,
                               taper=lambda t_: 1.0 - 0.65 * t_ ** 1.3, core=0.7)
                ph_ = rng.uniform(0.0, 6.3)
                for n_ in range(nst):
                    t_ = n_ / (nst - 1.0)
                    v_ = peak * ((0.5 + 0.5 * t_ / 0.25) if t_ <= 0.25 else (1.0 - (t_ - 0.25) / 0.75) ** 1.3) * (0.85 + 0.15 * math.sin(t_ * 9.0 + ph_))
                    pale[key(got[2][n_])] = v_
                    pale[key(got[1][n_])] = pale[key(got[3][n_])] = 0.6 * v_
                if where != "front":
                    runs[hand].append((q.x, wide, lip_ - long))

    # ---- rust from the spray deflector: from the after end of it on each side, where it dies into the flat side, a weep
    #  down the wall (the water it catches runs off there), one from under it below each side's after scuttle, and one
    #  from under each side light down to the deflector (the second review: her tower showed no rust at all from the
    #  battle camera). Brown through and through, its rust fading
    #  faster than its darkening, as her hull's weeps.
    ledge_weeps = {PORT: [], STBD: []}
    if fine:
        for hand in (PORT, STBD):
            own = random.Random(5821 + (7 if hand > 0 else 3))
            for kind in ("end", "scuttle", "light"):
                if kind == "light":   # (and from under her side light: its box and bracket weep, down to the spray deflector)
                    xw_ = XS - 0.35 + own.uniform(-0.02, 0.02)
                    q, o = Vector((xw_, hand * HB, 0.0)), Vector((0.0, hand, 0.0))
                    zt_ = TOP - 0.66
                    long_, wide_, rust_ = min(own.uniform(0.5, 0.85), zt_ - (zl_ + 0.12)), own.uniform(0.055, 0.075), own.uniform(0.75, 0.95)
                    if long_ < 0.25 or any(abs(xw_ - xr_) < wr_ + wide_ + 0.03 for xr_, wr_, _ in runs[hand]):
                        continue
                elif kind == "end":
                    xw_ = x_ledge + own.uniform(0.04, 0.1)
                    q, o = Vector((xw_, hand * HB, 0.0)), Vector((0.0, hand, 0.0))
                    zt_, long_, wide_, rust_ = zl_ - 0.08, own.uniform(0.75, 1.05), own.uniform(0.09, 0.12), own.uniform(0.85, 1.0)
                    if any(abs(xw_ - xr_) < wr_ + wide_ + 0.04 and zb_ < zt_ for xr_, wr_, zb_ in runs[hand]):
                        continue      # (a salt run from the lip comes down there)
                    runs[hand].append((xw_, wide_ + 0.04, zt_ - long_))
                else:
                    d_ = math.radians(28.0 + own.uniform(-3.0, 3.0)) * hand
                    q = Vector((XS + HB * math.cos(d_), HB * math.sin(d_), 0.0))
                    o = (q - Vector((XS, 0.0, 0.0))).normalized()
                    zt_, long_, wide_, rust_ = zl_ - 0.09, own.uniform(0.45, 0.75), own.uniform(0.06, 0.08), own.uniform(0.7, 0.95)
                nst = 9
                got = m.ribbon([at(q, zt_ - long_ * n_ / (nst - 1.0)) + o * 0.0 for n_ in range(nst)], [o] * nst, wide_, "upper", 0.003,
                               taper=lambda q_: 1.0 - 0.55 * q_ ** 1.2, core=0.55)
                for n_ in range(nst):
                    t_ = n_ / (nst - 1.0)
                    fade = (0.5 + 0.5 * min(1.0, t_ / 0.15)) * (1.0 - smooth((t_ - 0.45) / 0.55))
                    for j, (wet, black) in enumerate(((0.0, 0.0), (0.5, 0.75), (0.78, 0.95), (0.5, 0.75), (0.0, 0.0))):
                        v = got[j][n_]
                        stains[key(v)], dark[key(v)] = wet * rust_ * fade ** 1.6, black * rust_ * fade
                ledge_weeps[hand].append((q.x, wide_, zt_ - long_))

    # ---- the row of small round holes along its foot, and the rust that weeps from them (few: half none, most a faint
    #  run of a few centimetres, one or two each side long, out over the foot's curve); under those that weep, a short
    #  patch of rust on the foot's fillet, as dark as it is rusty
    holes = []
    if fine:
        hx_ = X1 + 0.9
        while hx_ < XS - 0.25:
            if not (XM - 0.3 < hx_ < XM + 0.3) and not (LADX - 0.15 < hx_ < LADX + 0.15):
                holes.append(hx_)
            hx_ += 0.5
        longs = {hand: set(random.Random(71 + (5 if hand > 0 else 2)).sample(range(len(holes)), 2)) for hand in (PORT, STBD)}
        # (the second review: at 0.3-0.4 m and 0.035-0.05 m to either side the long ones were under a pixel from the battle
        #  camera. Now 0.6-0.9 m of rust, 0.07-0.1 m to either side, their core darkened 0.95: there is only 0.36 m of wall
        #  under the holes, so each runs strong down it and over the foot's curve to the fillet's edge, and the rest of
        #  its length is the patch it spreads in along the fillet. And one or two a side of middling length, 0.2-0.35 m)
        mids = {}
        for hand in (PORT, STBD):
            rest_ = [k for k in range(len(holes)) if k not in longs[hand] and all(abs(k - k2) > 1 for k2 in longs[hand])]
            own_ = random.Random(173 + (5 if hand > 0 else 2))
            mids[hand] = set(own_.sample(rest_, min(len(rest_), own_.choice((1, 2, 2)))))
        prof_ = ((Z0 - 0.03, 0.13), (Z0 + 0.02, 0.065), (Z0 + 0.085, 0.024), (Z0 + 0.21, 0.0))       # (the fillet's section: height, reach)

        def reach_at(z_):
            if z_ >= prof_[-1][0]:
                return 0.0
            for (za_, ra_), (zb_, rb_) in zip(prof_, prof_[1:]):
                if za_ <= z_ <= zb_:
                    return lerp(ra_, rb_, (z_ - za_) / (zb_ - za_))
            return prof_[0][1]
        for k_hole, hx_ in enumerate(holes):
            for hand in (PORT, STBD):
                if hx_ < PA:          # (where the step rounds in: on its own curve)
                    t_ = math.asin(min(1.0, (PA - hx_) / (PA - X1)))
                    yw = hs * math.cos(t_) ** 0.85
                    o_ = Vector((-(PA - X1) * math.sin(t_) * 0.0 - 0.6 * math.sin(t_), hand * math.cos(t_), 0.0)).normalized()
                else:
                    yw, o_ = HB, Vector((0.0, hand, 0.0))
                at_ = Vector((hx_, hand * yw, Z0 + 0.36))
                slot(m.use(yard.half(hx_)), at_, o_, 0.11, 0.11, lift=0.008, paint="hole")
                own = random.Random(int(hx_ * 131.0) + (5 if hand > 0 else 2) + 91)
                luck = own.random()
                big = k_hole in longs[hand]
                if big:
                    long_, wide_, rust_ = own.uniform(0.6, 0.9), own.uniform(0.07, 0.1), own.uniform(0.85, 1.0)
                elif k_hole in mids[hand]:
                    long_, wide_, rust_ = own.uniform(0.2, 0.35), own.uniform(0.045, 0.06), own.uniform(0.65, 0.9)
                elif luck < 0.5:
                    continue
                else:
                    long_ = own.uniform(0.08, 0.14) if luck > 0.85 else own.uniform(0.03, 0.08)
                    wide_, rust_ = own.uniform(0.022, 0.035), own.uniform(0.35, 0.65)
                zt_ = Z0 + 0.3
                if long_ > 0.15:      # (down the wall and over the foot's curve, on the fillet's own section, to its edge at most)
                    z_end = max(zt_ - long_, Z0 - 0.03)
                    zs_ = [zt_ - (zt_ - (Z0 + 0.21)) * a_ for a_ in (0.0, 0.3, 0.65, 1.0)] + [z_ for z_ in (Z0 + 0.15, Z0 + 0.085, Z0 + 0.05, Z0 + 0.02, Z0 - 0.005, Z0 - 0.03) if z_ > z_end + 0.01] + [z_end]
                    way = [(reach_at(z_), z_, (zt_ - z_) / long_) for z_ in zs_]
                else:
                    way = [(0.0, zt_ - long_ * t_, t_) for t_ in (0.0, 0.25, 0.5, 0.75, 1.0)]
                    way = [(max(0.0, 0.13 * (1.0 - (z_ - Z0) / 0.21)) if z_ < Z0 + 0.21 else 0.0, z_, t_) for _, z_, t_ in way]
                # (the long ones leave the hole no wider than it and spread a little as they run down)
                tp_ = (lambda q_, w0=0.05 / wide_, sw=way, z0_=zt_: lerp(w0, 1.0, min(1.0, (z0_ - sw[min(int(round(q_ * (len(sw) - 1))), len(sw) - 1)][1]) / 0.12)) * (1.0 - 0.3 * q_)) if big \
                    else (lambda q_: max(0.06, 1.0 - q_) ** 1.2)
                got = m.ribbon([at_ - Z * (Z0 + 0.36) + o_ * r_ + Z * z_ for r_, z_, _ in way], [o_] * len(way), wide_, "upper", 0.003,
                               taper=tp_, core=0.62 if big else 0.6)
                for i, (_, z_, s_) in enumerate(way):
                    fade = (1.0 - s_) ** 1.2
                    if long_ > 0.15:  # (strong down the wall, fading in under the hole and dying only past the fillet)
                        fade = (0.55 + 0.45 * min(1.0, s_ / 0.1)) * (1.0 - smooth((s_ - 0.4) / 0.6))
                    # (its rust fades faster than its darkening, or where it thins it is lighter and redder than the grey: the
                    #  review of 2026-11-24 found these salmon pink)
                    for j, (wet, black) in enumerate(((0.0, 0.0), (0.5, 0.75), (0.78, 0.95), (0.5, 0.75), (0.0, 0.0)) if long_ > 0.15
                                                     else ((0.0, 0.0), (0.35, 0.6), (0.7, 0.92), (0.35, 0.6), (0.0, 0.0))):
                        v = got[j][i]
                        stains[key(v)], dark[key(v)] = wet * rust_ * fade ** 1.6, black * rust_ * fade
                if long_ > 0.05:      # (its short patch of rust on the fillet below, as dark as it is rusty)
                    reach_ = 0.18 + 0.5 * long_
                    for v in fillet:
                        if v.y * hand <= 0.0 or abs(v.x - hx_) > reach_:
                            continue
                        q_ = rust_ * (1.0 - abs(v.x - hx_) / reach_) ** 1.5 * min(1.0, max(0.0, 1.0 - (v.z - Z0) / 0.21))
                        stains[key(v)] = max(stains.get(key(v), 0.0), 0.5 * q_ ** 1.6)
                        dark[key(v)] = max(dark.get(key(v), 0.0), min(1.0, 0.1 + 0.85 * q_))

    # ---- salt: two or three uneven soft patches low along each side, over the holes and their weeps, each its own length
    #  and height, one fainter, clear of the long runs from the lip and of her code letters
    if fine:
        for hand in (PORT, STBD):
            xa_, xz_ = X1 + 1.6, XS - 0.15
            patches, x_ = [], xa_ + rng.uniform(0.0, 1.0)
            while x_ < xz_ - 1.4:
                long = min(rng.uniform(1.6, 3.6), xz_ - x_)
                if long >= 1.2:
                    patches.append([x_, long, rng.uniform(0.62, 0.95)])
                x_ += long + rng.uniform(0.6, 2.4)
            for xr_, wr_, zb_ in runs[hand]:          # (a run from the lip that comes down low: the patches part round it)
                if zb_ > Z0 + 1.25:
                    continue
                cut_ = []
                for xs_, long, top_h in patches:
                    a_, b_ = xr_ - wr_ - 0.15, xr_ + wr_ + 0.15
                    if xs_ + long <= a_ or xs_ >= b_:
                        cut_.append([xs_, long, top_h])
                        continue
                    if a_ - xs_ >= 0.9:
                        cut_.append([xs_, a_ - xs_, top_h])
                    if xs_ + long - b_ >= 0.9:
                        cut_.append([b_, xs_ + long - b_, top_h])
                patches = cut_
            faint = rng.randrange(max(1, len(patches)))
            for j, (xs_, long, top_h) in enumerate(patches):
                nst = max(4, int(long / 0.25))
                ph1, ph2 = rng.uniform(0.0, 6.3), rng.uniform(0.0, 6.3)
                peak = rng.uniform(0.16, 0.22) if j == faint else rng.uniform(0.3, 0.45)       # (the second review: at 0.18-0.3 they did not read)
                xs = [xs_ + long * k / nst for k in range(nst + 1)]
                tops_ = [Z0 + min(top_h + 0.1 * math.sin(xx * 1.9 + ph1) + 0.06 * math.sin(xx * 4.3 + ph2), 1.0 if code_box and code_box[0] - 0.2 < xx < code_box[1] + 0.2 else 9.0) for xx in xs]
                bot_ = Z0 + 0.46
                ys_ = []
                for xx in xs:
                    if xx < PA:
                        t_ = math.asin(min(1.0, (PA - xx) / (PA - X1)))
                        ys_.append(hand * hs * math.cos(t_) ** 0.85)
                    else:
                        ys_.append(hand * HB)
                lines = [[Vector((xx, yy, bot_ + (tz - bot_) * f_)) for xx, yy, tz in zip(xs, ys_, tops_)] for f_ in (1.0, 0.62, 0.28, 0.0)]
                m.use(yard.half(xs_))
                got = m.bands(lines, [Vector((0.0, hand, 0.0))] * len(xs), "upper", 0.003)
                for k, xx in enumerate(xs):
                    t_ = k / nst
                    v_ = peak * math.sin(math.pi * t_) ** 0.9 * (0.75 + 0.25 * math.sin(xx * 2.7 + ph2))
                    pale[key(got[1][k])], pale[key(got[2][k])] = 0.65 * v_, v_
    # (where the jumping wires meet her: the fairwater's raked front and its after edge, near its top)
    fw_top = fw_ring(FT - 0.3)
    fore_eye = Vector((max(q.x for q in fw_top) + 0.04, 0.0, FT - 0.3))
    aft_eye = Vector((min(q.x for q in fw_top) - 0.03, 0.0, FT - 0.3))
    if fine:
        for q in (fore_eye, aft_eye):
            m.use(yard.half(q.x))
            hoop(m, q, Y, 0.05, 0.012, "steel", sides=8)
    metox = None
    if cut:                   # (the Metox search receiver's aerial, from the autumn of 1942: a wooden cross on a post at the bridge's
        #  fore end, starboard of the binnacle, wired round; a `fits` entry, so the game shows it from 1942-09)
        metox = m.part("radar.1", yard.half(X0), (5.0, -0.85, TOP), kind="fixed",
                       note="the Metox search receiver's aerial, a wooden cross wired round, rigged on the bridge from the autumn of 1942 (see `fits`)")
        m.use(metox)
        m.rod((5.0, -0.85, FLOOR + 0.9), (5.0, -0.85, TOP + 0.75), 0.025, "steel", sides=6 if fine else 4)
        mid_ = Vector((5.0, -0.85, TOP + 0.95))
        for a_ in (45.0, -45.0):
            d_ = Vector((math.cos(math.radians(a_)), 0.0, math.sin(math.radians(a_))))
            m.box(mid_, (0.9, 0.04, 0.04), "rope", pitch=a_)
            if fine:
                for s_ in (-1.0, 1.0):
                    m.rod(mid_ + d_ * 0.42 * s_ + Y * 0.025, mid_ - d_.cross(Y) * 0.1 * s_ + Y * 0.025, 0.006, "steel", sides=3)
        m.rod(mid_ - Z * 0.2, mid_ - Z * 0.02, 0.02, "steel", sides=5)
        m.use(yard.half(X0))
    return {"x0": X0, "x1": X1, "half": HB, "top": TOP, "floor": FLOOR, "plat": PLAT, "pb": PB, "ft": FT, "xm": XM, "fore_eye": fore_eye, "aft_eye": aft_eye,
            "heads": tops, "aa": aa, "code_box": code_box, "cut": cut, "metox": metox, "ends": (XS + 0.35, PA - 0.35)}


def ita_planes(yard):
    """Her planes (the historian, 2026-11-24): the fore pair at 0.06 of her length, hinged at the casing's edge 0.4 m
    under the deck line and housed folded up against it on the surface, as Italian boats kept them (`planes.bow.port`,
    `planes.bow.starboard`: plus swings each down and out to work, 80 rigs it out level; the pair tilts together on
    `planes.bow`); the after pair under her stern, set on the hull just forward of her screws."""
    m, h = yard.m, yard.h
    fine = m.fine
    px = ita_x(0.06)
    pz = yard.deck(px) - 0.42
    span, chord = 0.9, 1.9
    bow = m.part("planes.bow", yard.half(px), (px, 0, pz), axis=(0, -1, 0), limits=[-25, 25], kind="turn",
                 note="the fore planes, port and starboard together: plus turns their fore edges up (they work only rigged out: planes.bow.port, planes.bow.starboard)")
    for hand, side_ in ((PORT, "port"), (STBD, "starboard")):
        p, n = h.side(px, pz, hand)
        hinge = Vector((px, p.y + hand * 0.12, pz))
        m.use(yard.half(px))                                       # (the gland in the casing's side)
        m.lathe((px, p.y - hand * 0.05, pz), (0, hand, 0), [(0.0, 0.19), (0.08, 0.19), (0.11, 0.15)], "upper", 16 if fine else 6)
        m.use(bow)                                                 # (the shaft, and the knuckle it ends in)
        m.rod((px, p.y - hand * 0.1, pz), hinge, 0.09, "steel", sides=12 if fine else 6)
        m.rod(hinge - X * 0.3, hinge + X * 0.3, 0.08, "steel", sides=12 if fine else 6)
        name = m.part(f"planes.bow.{side_}", bow, tuple(hinge), axis=(-hand, 0, 0), limits=[0, 78], kind="turn",
                      note="a fore plane: housed folded up against the casing (0) on the surface; plus swings it down and out, 78 rigs it out level to dive")
        m.use(name)
        a = math.radians(78.0)
        out = Vector((0.0, hand * math.cos(a), math.sin(a)))
        if fine:
            fin(m, hinge + out * 0.06, out, X, span, chord, 0.12, "upper", tip=0.66, lead=0.55)
            m.rod(hinge + out * 0.02 - X * 0.5, hinge + out * 0.02 + X * 0.6, 0.05, "steel", sides=8)
        else:
            mid = hinge + out * (span * 0.5 + 0.06)
            m.box(mid + X * 0.1, (chord, 0.12, span), "upper", roll=hand * -12.0)
    # the after pair (f 0.947), level, on the hull under her stern
    sx, sz, span, chord = ita_x(0.947), -0.85, 2.0, 1.25
    aft = m.part("planes.stern", yard.half(sx), (sx, 0, sz), axis=(0, -1, 0), limits=[-25, 25], kind="turn",
                 note="the after planes, port and starboard together: plus turns their fore edges up")
    m.use(aft)
    u = h.u_of(sx)
    for hand in (PORT, STBD):
        lo, hi = -1.0, 0.0
        for _ in range(24):
            w = (lo + hi) * 0.5
            if h.point(u, w, hand).z < sz:
                lo = w
            else:
                hi = w
        y0 = abs(h.point(u, (lo + hi) * 0.5, hand).y)
        if fine:
            fin(m, Vector((sx, hand * max(y0 - 0.15, 0.05), sz)), (0, hand, 0), X, span + 0.15, chord, 0.14, "antifoul", tip=0.78, lead=0.5)
        else:
            m.box((sx, hand * (y0 + span * 0.5 - 0.1), sz), (chord, span, 0.14), "antifoul")


def ita_tubes(yard, below):
    """Her eight 533 mm tubes, four in her bow and four in her stern, in pairs one over the other, all inside her hull:
    nothing shows but each muzzle's oval shutter, a faint outline 0.8 m high in her skin under water. Returns (bow, stern)."""
    m = yard.m
    for where, u, zs, n_ in (("bow", 0.945, (-1.2, -2.15), 4), ("stern", -0.925, (-0.45, -0.88), 4)):
        for k in range(n_):
            hand = PORT if k % 2 == 0 else STBD
            zz = zs[k // 2]
            p, n = below(u, zz, hand)
            part = "fore" if where == "bow" else "aft"
            m.use(part)
            if m.fine:
                t = Z.cross(n).normalized()
                v = n.cross(t).normalized()
                if v.z < 0:
                    v = -v
                hw_, hh_ = (0.36, 0.42) if where == "bow" else (0.3, 0.36)
                ring = [p + n * 0.012 + t * (hw_ * math.cos(2 * math.pi * i / 16)) + v * (hh_ * math.sin(2 * math.pi * i / 16)) for i in range(17)]
                m.strip(ring, [n] * 17, 0.022, "seam", 0.0)
            m.socket(f"torpedo.{where}.{k + 1}", p + X * (1.0 if where == "bow" else -1.0), (1 if where == "bow" else -1, 0, 0), part,
                     "a torpedo leaves her " + where + " here, under water: only a track of bubbles shows")
    return 4, 4


def ita_stern(yard):
    """Under her stern: two three-bladed screws 1.6 m across on shaft bossings, under her counter, and her single rudder
    abaft them, 2.4 m tall, its head just over the water."""
    m, h = yard.m, yard.h
    fine = m.fine
    xs, zs, r = ita_x(0.965), -1.3, 0.8
    for k, hand in enumerate((PORT, STBD)):
        y = hand * 1.05
        m.use("aft")
        m.rod((xs + 6.0, hand * 0.55, zs + 0.55), (xs + 0.7, y, zs), 0.3, "antifoul", rb=0.2, sides=10 if fine else 6)     # (the bossing)
        m.rod((xs + 0.75, y, zs), (xs + 0.18, y, zs), 0.1, "steel", sides=8)
        for to in ((xs + 1.4, hand * 0.45, zs + 1.0), (xs + 1.3, hand * 0.35, zs - 0.15)):                     # (the bracket's two legs)
            m.rod((xs + 0.9, y, zs), to, 0.08, "antifoul", sides=5)
        name = m.part(f"screw.{k + 1}", "aft", (xs, y, zs), axis=(1 if hand == PORT else -1, 0, 0), kind="spin",
                      note="a screw: turns while she is under way (outward-turning, about two turns a second at speed)")
        m.use(name)
        m.lathe((xs + 0.22, y, zs), -X, [(0.0, 0.18), (0.36, 0.15), (0.62, 0.04)], "brass", 10 if fine else 6)
        for b in range(3):
            ang = 2.0 * math.pi * b / 3.0 + 0.4 + k * 0.9
            along = Vector((0, math.cos(ang), math.sin(ang)))
            across = Vector((1, 0, 0)).cross(along)
            rings = []
            for sh, chord, twist in ((0.18, 0.26, 58.0), (0.45, 0.5, 40.0), (0.78, 0.46, 28.0), (1.0, 0.16, 22.0)):
                t = math.radians(twist) * (1 if hand == PORT else -1)
                flat = across * math.cos(t) + X * math.sin(t)
                upn = flat.cross(along)
                mid = Vector((xs, y, zs)) + along * r * sh
                rings.append([mid + flat * (math.cos(2 * math.pi * j / 6) * chord * r * 0.5) + upn * (math.sin(2 * math.pi * j / 6) * 0.035 * r) for j in range(6)])
            m.skin(rings, "brass", (True, True))
        m.socket(f"wash.{k + 1}", (xs - 1.0, y, 0.0), (-1, 0, 0), "ship", "over a screw: the churned water rises here")
    # the rudder: from 0.4 m over the water to 2 m under it, abaft her screws, its stock up into her counter
    xl, xt = ita_x(0.982), ita_x(0.982) - 1.25
    name = m.part("rudder", "aft", (xl - 0.2, 0.0, 0.4), axis=(0, 0, -1), limits=[-35, 35], kind="turn", note="the rudder: plus is helm to starboard")
    m.use(name)
    plan = [(xl, 0.0), (xl - 0.3, 0.13), (xt, 0.025), (xt, -0.025), (xl - 0.3, -0.13)]
    m.prism(plan, -2.0, 0.4, "antifoul", bottom=True, smooth=False)
    m.rod((xl - 0.2, 0.0, 0.35), (xl - 0.2, 0.0, 0.75), 0.09, "steel", sides=8)
    m.use("aft")
    m.rod((xl - 0.2, 0.0, -1.95), (xs - 0.5, 0.0, -1.95), 0.07, "antifoul", sides=6)       # (the heel bar under the screws, from her keel to the rudder's foot)


def ita_bow(yard):
    """Her net cutter on the stem head: a narrow serrated blade 2.2 m tall, leaning back a little, its foot run aft along
    the casing, its teeth along its fore edge, its head where the jumping wire begins. Returns the wire's end."""
    m, h = yard.m, yard.h
    fine = m.fine
    xs = ita_x(0.0) - 0.08
    zs = yard.deck(xs) - 0.04
    base = Vector((xs, 0.0, zs))
    top = Vector((xs - 0.42, 0.0, zs + 2.2))
    back_top = Vector((xs - 0.66, 0.0, zs + 2.08))
    foot = Vector((xs - 1.25, 0.0, yard.deck(xs - 1.25) - 0.02))
    m.use("fore")
    th = 0.035
    poly = [foot, base, top, back_top]
    for yy, way in ((th, 1.0), (-th, -1.0)):
        m.add([q + Y * yy for q in poly], [(0, 1, 2, 3)] if way > 0 else [(3, 2, 1, 0)], "upper", False, lambda q, w=way: Y * w)
    mid_ = sum(poly, Vector()) / 4.0
    for a, b in zip(poly, poly[1:] + poly[:1]):
        o = (b - a).cross(Y).normalized()
        if o.dot((a + b) * 0.5 - mid_) < 0:
            o = -o
        m.add([a + Y * th, b + Y * th, b - Y * th, a - Y * th], [(0, 1, 2, 3)], "upper", False, lambda q, w=o: w)
    if fine:                  # (its teeth along the fore edge, each a small barb pointing forward and down)
        d = (top - base)
        nrm = Vector((d.z, 0.0, -d.x)).normalized()
        if nrm.x < 0:
            nrm = -nrm
        for k in range(7):
            s0, s1 = 0.1 + k * 0.12, 0.18 + k * 0.12
            a_, b_ = base + d * s0, base + d * s1
            tip = a_ + nrm * 0.13 - d.normalized() * 0.05
            for yy, way in ((th * 0.8, 1.0), (-th * 0.8, -1.0)):
                m.add([a_ + Y * yy, b_ + Y * yy, tip + Y * yy], [(0, 1, 2)], "upper", False, lambda q, w=way: Y * w)
            for p_, q_ in ((a_, tip), (tip, b_)):
                o = (q_ - p_).cross(Y).normalized()
                if o.dot(nrm) < 0:
                    o = -o
                m.add([p_ + Y * th * 0.8, q_ + Y * th * 0.8, q_ - Y * th * 0.8, p_ - Y * th * 0.8], [(0, 1, 2, 3)], "upper", False, lambda q, w=o: w)
        m.rod(top + Vector((-0.05, 0, -0.04)), top + Vector((0.06, 0, 0.06)), 0.045, "upper", sides=6)       # (the wire's shackle at its head)
    return top + Vector((0.0, 0.0, 0.02))


def ita_deck(yard, crown, tw, anchor):
    """What stands on her casing (the historian, 2026-11-24): the forward torpedo loading hatch at 0.10 of her length, set
    oblique, and the round access hatch beside it; the after loading hatch at 0.86 and its own round hatch; the engine
    air induction grilles flush at 0.64 and the galley and battery ventilation mast folded flush along the deck at 0.62;
    the ready-use locker at the forward foot of her tower; her anchor housed flush in its pocket to starboard at 0.05 and
    its hawse on deck; the sockets of her guard rails' stanchions along both edges (rails rigged in harbour only)."""
    m, h = yard.m, yard.h
    fine = m.fine

    def hatch_long(x, y, long, wide, tilt):
        m_ = yard.on(x)
        z = crown(x)
        m_.box((x, y, z + 0.06), (long + 0.14, wide + 0.14, 0.12), "upper", pitch=tilt)
        m_.box((x, y, z + 0.13), (long, wide, 0.04), "deck", pitch=tilt)
        if fine:
            for s_ in (-0.3, 0.3):
                m_.rod((x - long * 0.5 - 0.02, y + s_, z + 0.12), (x - long * 0.5 + 0.12, y + s_, z + 0.12), 0.03, "steel", sides=6)
            m_.box((x + long * 0.35, y, z + 0.16), (0.04, 0.22, 0.04), "steel")

    def hatch_round(x, y):
        m_ = yard.on(x)
        z = crown(x)
        m_.lathe((x, y, z - 0.02), Z, [(0.0, 0.4), (0.14, 0.4), (0.17, 0.34)], "upper", 16 if fine else 6)
        if fine:
            m_.lathe((x, y, z + 0.13), Z, [(0.0, 0.03), (0.06, 0.03), (0.06, 0.12), (0.09, 0.12)], "steel", 10)
    hatch_long(ita_x(0.10), 0.0, 1.6, 0.8, 8.0)
    hatch_round(ita_x(0.10) - 1.5, 0.0)
    hatch_long(ita_x(0.86), 0.0, 1.6, 0.8, -8.0)
    hatch_round(ita_x(0.86) + 1.5, 0.0)
    if fine:
        # the engines' air induction grilles, flush, either side of her middle line
        xg = ita_x(0.64)
        for hand in (PORT, STBD):
            z = crown(xg) + 0.012
            m.use(yard.half(xg))
            m.box((xg, hand * 0.5, z), (1.0, 0.62, 0.02), "black")
            for k in range(9):
                m.box((xg - 0.44 + k * 0.11, hand * 0.5, z + 0.016), (0.035, 0.62, 0.02), "steel")
        # the galley and battery ventilation mast, housed flush along the deck in its trough
        xv = ita_x(0.62)
        m.use(yard.half(xv))
        z = crown(xv) + 0.03
        m.box((xv - 1.4, -0.62, z - 0.02), (3.1, 0.3, 0.025), "black")
        m.rod((xv, -0.62, z + 0.06), (xv - 2.8, -0.62, z + 0.06), 0.09, "upper", sides=10)
        m.lathe((xv + 0.02, -0.62, z + 0.06), X, [(0.0, 0.09), (0.12, 0.15), (0.3, 0.16)], "upper", 10)
        m.rod((xv - 2.5, -0.62, z), (xv - 2.5, -0.62, z + 0.06), 0.06, "steel", sides=6)
    # the ready-use locker at the forward foot of her tower, for the gun's first rounds
    xr = tw["x0"] + 0.45
    m.use(yard.half(xr))
    m.box((xr, 0.0, crown(xr) + 0.3), (0.5, 0.95, 0.6), "upper")
    if fine:
        m.box((xr + 0.26, 0.0, crown(xr) + 0.45), (0.02, 0.85, 0.04), "steel")
        for s_ in (-0.3, 0.3):
            m.box((xr + 0.26, s_, crown(xr) + 0.3), (0.03, 0.06, 0.08), "steel")
    # her anchor, housed flush in its pocket in her starboard bow, and its hawse on the deck over it. (The review of
    # 2026-11-24: a flat black oval with nothing in it read from the battle camera as a hole punched in her bow. The pocket
    # is lined in her own paint, its upper lining in shadow and its back darker than her side, so that it reads as a
    # recess; the anchor's crown and flukes sit flush in it in dark steel, its shank up into the hawse.)
    ax_, az_ = anchor
    p, n = h.side(ax_, az_, STBD)
    m.use("fore")
    t_ = Z.cross(n).normalized()
    u_ = n.cross(t_)
    if u_.z < 0:
        u_ = -u_

    def flat(pts2, paint, lift):                              # (a convex plate lying on her skin here, its points (along, up))
        vs = [p + t_ * a_ + u_ * b_ + n * lift for a_, b_ in pts2]
        c_ = sum(vs, Vector()) / len(vs)
        k_ = len(vs)
        m.add(vs + [c_], [(i, (i + 1) % k_, k_) for i in range(k_)], paint, False, lambda q: n)

    def ring(a0, a1, r_out, r_in, paint, lift):               # (a part of the pocket's lining: between two ovals, from angle a0 to a1)
        k_ = 12
        outer = [(r_out[0] * math.cos(math.radians(a0 + (a1 - a0) * i / k_)), r_out[1] * math.sin(math.radians(a0 + (a1 - a0) * i / k_))) for i in range(k_ + 1)]
        inner = [(r_in[0] * math.cos(math.radians(a0 + (a1 - a0) * i / k_)), r_in[1] * math.sin(math.radians(a0 + (a1 - a0) * i / k_))) for i in range(k_ + 1)]
        vs = [p + t_ * a_ + u_ * b_ + n * lift for a_, b_ in outer + inner]
        m.add(vs, [(i, i + 1, k_ + 2 + i, k_ + 1 + i) for i in range(k_)], paint, False, lambda q: n)
    if fine:
        flat([(0.42 * math.cos(math.radians(d)), 0.26 * math.sin(math.radians(d))) for d in range(0, 360, 15)], "pocket", 0.012)       # (its back)
        ring(0.0, 180.0, (0.5, 0.31), (0.42, 0.26), "black", 0.012)                     # (its upper lining, in the shadow of its lip)
        ring(180.0, 360.0, (0.5, 0.31), (0.42, 0.26), "upper", 0.012)                   # (its lower lining, in the light)
        flat([(-0.045, -0.1), (0.045, -0.1), (0.045, 0.26), (-0.045, 0.26)], "gunmetal", 0.03)         # (the shank, up into the hawse)
        flat([(-0.15, -0.24), (0.15, -0.24), (0.21, -0.12), (-0.21, -0.12)], "gunmetal", 0.03)         # (the crown)
        for s_ in (-1.0, 1.0):                                                                          # (the two flukes, turned up)
            flat([(s_ * 0.11, -0.14), (s_ * 0.21, -0.24), (s_ * 0.35, 0.06), (s_ * 0.28, 0.12)][::int(s_)], "gunmetal", 0.032)
        flat([(-0.07, 0.2), (0.07, 0.2), (0.07, 0.25), (-0.07, 0.25)], "gunmetal", 0.034)              # (the shackle's lug)
    else:
        slot(m, p, n, 1.0, 0.62, lift=0.012)
    if fine:
        hy = -(h.half_at(ax_ - 0.4) - 0.45)
        m.disc((ax_ - 0.4, hy, yard.deck(ax_ - 0.4) + 0.03), Z, 0.15, "black", 10)
        m.lathe((ax_ - 0.4, hy, yard.deck(ax_ - 0.4) - 0.01), Z, [(0.0, 0.2), (0.05, 0.2), (0.06, 0.16)], "steel", 12, caps=(False, False))
    yard.rust_at.append((p.x, p.y, p.z - 0.3, 1.5))
    # the sockets of her guard rails' stanchions along both edges of her casing, abreast her tower and gun: flush rings in
    # her deck's paint, a centimetre and a half proud (the review of 2026-11-24: black studs 6 cm proud read as pegs)
    if fine:
        x = ita_x(0.22)
        while x > ita_x(0.7):
            if not (tw["x1"] - 0.6 < x < tw["x0"] + 0.6):
                for hand in (PORT, STBD):
                    e = h.side(x, h.deck_z(x), hand)[0]
                    yy = hand * (abs(e.y) - 0.16)
                    m.use(yard.half(x))
                    m.lathe((x, yy, yard.deck(x) - 0.01), Z, [(0.0, 0.045), (0.022, 0.045), (0.026, 0.03)], "deck", 8)
            x -= 1.6


SOV_L = 77.75
# her tactical number, white on each side of her tower: the navy's plain marking of the period, the class's Cyrillic С
# (never a Latin S) and her number in block figures 0.75 m high. Our own drawing of the figures: (strokes, width)
SOV_CODE = "С-56"
# her weeps' rust and darkening, at their core and their shoulders (the review of 2026-11-25: at 0.8 rust and 0.91 darkening, on
# her blue-grey and under the sky's sheen, a weep came out a neutral dark grey, 63,58,57, and from the battle camera her rust
# vanished: more rust and less darkening, still darker than her grey; at its core about 86,47,26 before the sky's sheen, against
# her casing's 86,94,106)
SOV_WEEP = (1.0, 0.48, 0.78, 0.36)
# (and on her tower, whose grey is lighter and takes the sun square: at her hull's they read there as thin orange-red pen lines.
# Darker there, a brown: about 67,45,37 at the core before the sky's sheen)
SOV_WEEP_TOWER = (0.9, 0.72, 0.7, 0.52)
# (France's boat, the review of 2026-11-25: on her light blue-grey the Soviet boat's weeps came out ruled bars 45-55 levels darker
# than her grey. Hers are a brown 20-30 levels darker at the core, its shoulders less: rust and darkening at the core and the
# shoulders, as SOV_WEEP; her longest, held from a bollard, her hawse or her tower's foot, a little stronger)
FRA_WEEP = (0.7, 0.2, 0.5, 0.12)
FRA_HELD = (0.78, 0.22, 0.56, 0.14)
# (and on her dark grey of 1943, as refitted in America: more darkening, or rust alone reads lighter and redder than the paint)
FRA_WEEP_LATE = (0.75, 0.55, 0.52, 0.4)
FRA_HELD_LATE = (0.84, 0.6, 0.6, 0.45)
SOV_GLYPHS = {
    "С": ([[(0.31 + 0.31 * math.cos(math.radians(d)), 0.5 + 0.5 * math.sin(math.radians(d))) for d in range(48, 313, 12)]], 0.62),
    "-": ([[(0.05, 0.47), (0.35, 0.47)]], 0.4),
    "5": ([[(0.58, 1.0), (0.1, 1.0)], [(0.1, 1.0), (0.05, 0.56)],
           [(0.05, 0.58), (0.2, 0.635), (0.4, 0.625), (0.54, 0.53), (0.6, 0.35), (0.57, 0.16), (0.44, 0.03), (0.25, 0.0), (0.09, 0.05), (0.0, 0.15)]], 0.6),
    "6": ([[(0.55, 0.9), (0.43, 0.99), (0.27, 1.0), (0.12, 0.9), (0.03, 0.7), (0.0, 0.46), (0.03, 0.21), (0.13, 0.05), (0.3, 0.0), (0.47, 0.05), (0.58, 0.2),
            (0.6, 0.36), (0.54, 0.52), (0.41, 0.6), (0.25, 0.6), (0.12, 0.53)]], 0.6),
}


def sov_x(f):
    """Metres forward of her middle at the share `f` of her length from her stem head."""
    return SOV_L * 0.5 - SOV_L * f


class SovHull(TBoatHull):
    """The hull of the Soviet S class, Series IX-bis (the historian, 2026-11-25): 77.75 m by 6.4 over her saddle tanks, the
    pressure hull 4.4 m across. A narrow casing 2.8 m wide stands on the tanks, whose sides stand to 0.45 m over the water and
    round over into the casing's foot at about 0.85 m, so her side has the T boat's shoulder amidships (built as `TBoatHull`
    is); the tanks run from 0.25 to 0.75 of her length and fair away to nothing at their ends. Her casing is 1.6 m over the
    water amidships, rises from 0.3 of her length to 2.75 m at her stem head and falls to 1.2 m at her stern. Her stem is
    straight and raked 28 degrees, a knife edge at its head, with no bulb and no net cutter; under water it curves back into
    her forefoot. Her stern is a pointed casing over a round counter."""

    ZH = 2.85                    # (the height her stem's line is drawn to: just over her stem head)
    HEAD = 2.75                  # (her stem head over the water)
    BOOT = 0.35                  # (the top of her boot topping)
    SH0 = 0.45                   # (her saddle tanks' sides stand to here, then round over into the casing's foot...)
    SH_SHARE = 0.4               # (...which they meet at the row of points this share of her side above the boot)
    STEM = ((-4.0, 30.5), (-3.7, 32.6), (-3.2, 34.3), (-2.5, 35.6), (-1.6, 36.45), (-0.8, 37.0), (0.0, 37.42), (1.4, 38.16), (2.75, 38.875), (3.4, 39.22))
    # half breadths by the share of her length from her stem head: the casing at its top, the waterline without the
    # saddle tanks, the pressure hull below; and her depth
    HC = {0: ((0.0, 0.12), (0.03, 0.45), (0.07, 0.85), (0.12, 1.15), (0.2, 1.36), (0.28, 1.4), (0.72, 1.4), (0.8, 1.3), (0.87, 1.05), (0.93, 0.7), (0.97, 0.4),
              (1.0, 0.15))}
    HW = {0: ((0.0, 0.3), (0.03, 0.55), (0.07, 0.95), (0.12, 1.3), (0.2, 1.6), (0.3, 1.7), (0.7, 1.7), (0.8, 1.55), (0.87, 1.3), (0.93, 1.0), (0.97, 0.7),
              (1.0, 0.45))}
    HP = ((0.0, 0.3), (0.05, 0.7), (0.1, 1.2), (0.16, 1.75), (0.22, 2.1), (0.3, 2.2), (0.7, 2.2), (0.8, 1.9), (0.87, 1.5), (0.93, 1.05), (0.97, 0.7), (1.0, 0.45))
    KEEL = ((0.0, 2.6), (0.05, 3.2), (0.12, 3.7), (0.25, 4.0), (0.7, 4.0), (0.8, 3.7), (0.88, 3.1), (0.94, 2.6), (1.0, 2.2))

    def __init__(self, **kw):
        self.group = 0
        self.stem = self.STEM
        kw["rake"] = kw["L"] * 0.5 - _pchip(self.stem, 0.0)
        Hull.__init__(self, **kw)
        self.x_stem = self.x_aft + self.Lwl
        n = 3000
        xs = [self.x_aft + self.Lwl * i / n for i in range(n + 1)]
        # (frames crowd toward her stem, over the rise of her forecastle, and toward her counter)
        wt = [1.0 + 2.4 * math.exp(-((self.x_stem - x) / 2.4) ** 2) + 0.5 * math.exp(-((self.x_stem - x) / 10.0) ** 2) + 1.3 * math.exp(-((x - self.x_aft) / 2.6) ** 2)
              for x in xs]
        cum = [0.0]
        for i in range(n):
            cum.append(cum[-1] + 0.5 * (wt[i] + wt[i + 1]))
        self._xs, self._us = xs, [-1.0 + 2.0 * c_ / cum[-1] for c_ in cum]
        # the plating's seams along her sides (`Yard.hull`, by the share of her side over the water): one where the tops of her
        # saddle tanks meet her casing's foot, one along her casing's upright side under its lower row of holes
        self.seams = ((0.53, self.u_of(-30.0), self.u_of(30.0)), (0.625, self.u_of(-36.5), self.u_of(36.5)))

    def deck_z(self, x):
        f = (self.L * 0.5 - x) / self.L
        if f < 0.3:
            return self.D + (self.HEAD - self.D) * ((0.3 - max(f, 0.0)) / 0.3) ** 1.8
        return self.D - 0.4 * smooth((f - 0.62) / 0.38)

    def keel(self, u):
        xu = self.frame_x(u)
        return min(_pchip(self.KEEL, self._f(xu)), 2.3 + 1.7 * smooth((self.x_stem - xu) / 8.0))

    def _saddle(self, f):
        return smooth((f - 0.15) / 0.15) * (1.0 - smooth((f - 0.7) / 0.15))

    def _nose(self, d, z):
        c = smooth((-z - 0.3) / 2.0)                       # (a fine vee above water, rounder in her forefoot)
        rn, e = lerp(2.8, 2.2, c), lerp(0.9, 0.62, c)
        q = min(max(d, 0.0) / rn, 1.0)
        return (1.0 - (1.0 - q) ** 2) ** e


def sov_tower(yard, Z0, marks, rng, code=SOV_CODE):
    """Her fence (the historian, 2026-11-25), the class's mark: from x 7.6 to -4.6. The main fence 8 m long and 2.2 m across,
    slab-sided, its front a half round 1.1 m in radius raked back 10 degrees, its top level 3.4 m over the casing with a lip
    curling out 8 cm and no glass; the bridge's floor 1.1 m under that; the attack periscope's standard (x 4.28) and the
    search periscope's (x 2.72) rising out of it, 1.3 and 1.0 m over the top; the binocular sight's post at the bridge's
    front, the compass, a voicepipe, the hatch down into her; two scuttles and a lamp high on each side near the front.
    Abaft it the fence steps down 1.0 m into the after gun deck, a narrower bulwarked enclosure to x -4.6 with a round after
    end, its deck 1.4 m over the casing and its bulwark's top 2.4 m (the 45 mm stands in it: `sov_45mm`); the ladder up its
    port side and on to the bridge; the ensign's staff at the main fence's after end; her number on each side. Plated, its
    seams fainter than her hull's, a row of small holes along its foot, the foot curving out into the casing. No spray
    ledge, no D/F loop. Returns what the rest of her is hung from (a dict)."""
    m, h = yard.m, yard.h
    fine = m.fine
    stains, pale, dark = marks
    key = lambda v: (round(v.x, 3), round(v.y, 3), round(v.z, 3))
    X0, X1, HB = 7.6, -4.6, 1.1
    XS = X0 - HB                                               # (where the half round of its front begins)
    XM = -0.4                                                  # (the main fence's after face)
    TOP = Z0 + 3.4
    FLOOR = TOP - 1.1
    PLAT, PB = Z0 + 1.4, Z0 + 2.4                              # (the after gun deck's floor and the top of its bulwark)
    RAKE = math.tan(math.radians(10.0))                        # (its front leans back 10 degrees)

    def lean_of(x):
        return smooth((x - (XS - 0.9)) / (HB + 0.9))

    def at(q, z):
        return Vector((q.x - RAKE * (z - Z0) * lean_of(q.x), q.y, z))

    # ---- the main fence: its plan, the after face square but for a small round at each corner
    rc = 0.08
    plan = [(XM + rc + rc * math.cos(math.radians(d)), HB - rc + rc * math.sin(math.radians(d))) for d in (180, 135)]
    n_side = 18 if fine else 3
    for i in range(n_side + 1):
        plan.append((XM + rc + (XS - XM - rc) * i / n_side, HB))
    steps = 28 if fine else 6
    for i in range(1, steps):
        a = math.pi * 0.5 - math.pi * i / steps
        plan.append((XS + HB * math.cos(a), HB * math.sin(a)))
    plan += [(px, -py) for px, py in reversed(plan[2:2 + n_side + 1])]
    plan += [(XM + rc + rc * math.cos(math.radians(d)), -(HB - rc) + rc * math.sin(math.radians(d))) for d in (225, 180)]
    pts, outs, _ = _kd_outward_closed(plan)
    npl = len(pts)
    is_aft = [q.x < XM + 0.03 and abs(q.y) < HB - 0.05 for q in pts]
    m.use(yard.half(X0))
    shares = [0.0, 0.07, 0.17, 0.3, 0.44, 0.58, 0.72, 0.85, 0.95] if fine else [0.0, 0.5]
    rings = [[at(pts[i], Z0 + (TOP - 0.2 - Z0) * s / shares[-1]) for i in range(npl)] for s in shares]
    rings.append([at(pts[i], TOP - 0.2) for i in range(npl)])
    lip = [0.0 if is_aft[i] else 0.08 for i in range(npl)]
    rings.append([at(pts[i], TOP - 0.06) + outs[i] * lip[i] * 0.75 for i in range(npl)])
    rings.append([at(pts[i], TOP) + outs[i] * lip[i] for i in range(npl)])
    m.skin(rings, "upper", closed=True)
    t_out = rings[-1]
    t_in = [at(pts[i], TOP) - outs[i] * 0.06 for i in range(npl)]
    f_in = [at(pts[i], FLOOR) - outs[i] * 0.06 for i in range(npl)]
    m.add(t_out + t_in, [(i, (i + 1) % npl, npl + (i + 1) % npl, npl + i) for i in range(npl)], "upper", False, lambda q: Z)
    m.skin([f_in, t_in], "upper", closed=True, inside=True)
    c_ = sum(f_in, Vector()) / npl
    m.add(f_in + [c_], [(i, (i + 1) % npl, npl) for i in range(npl)], "bridge", False, lambda q: Z)

    # ---- the after gun deck: a step down of 1 m and a little narrower, its plan rounding in to the fence's after end
    PA = -3.0                                                  # (where its sides begin to round in)
    hs = HB - 0.1
    nq = 14 if fine else 3
    half_plan = [(XM + 0.25, hs)] + [(XM - (XM - PA) * i / 3.0, hs) for i in range(1, 4)] \
        + [(PA + (X1 - PA) * math.sin(math.pi * 0.5 * i / nq), hs * math.cos(math.pi * 0.5 * i / nq) ** 0.85) for i in range(1, nq)]
    splan = half_plan + [(X1, 0.0)] + [(px, -py) for px, py in reversed(half_plan)]
    sp, so, _ = _kd_outward_closed(splan)
    nsp = len(sp)
    inside_main = [q.x > XM - 0.02 for q in sp]
    m.use(yard.half(PA))
    srings = [[q + Z * z_ for q in sp] for z_ in ((Z0, Z0 + 0.5, Z0 + 1.1, PLAT + 0.4, PB - 0.2) if fine else (Z0, PB - 0.2))]
    slip = [0.0 if inside_main[i] else 0.07 for i in range(nsp)]
    srings.append([sp[i] + so[i] * slip[i] * 0.75 + Z * (PB - 0.06) for i in range(nsp)])
    srings.append([sp[i] + so[i] * slip[i] + Z * PB for i in range(nsp)])
    m.skin(srings, "upper", closed=True)
    s_in = [q - o * 0.05 + Z * PB for q, o in zip(sp, so)]
    s_fl = [q - o * 0.05 + Z * PLAT for q, o in zip(sp, so)]
    m.add(srings[-1] + s_in, [(i, (i + 1) % nsp, nsp + (i + 1) % nsp, nsp + i) for i in range(nsp)], "upper", False, lambda q: Z)
    m.skin([s_fl, s_in], "upper", closed=True, inside=True)
    sc = sum(s_fl, Vector()) / nsp
    m.add(s_fl + [sc], [(i, (i + 1) % nsp, nsp) for i in range(nsp)], "bridge", False, lambda q: Z)

    # ---- the foot of the whole fence, curving out into the casing (dirty, a little darker than the wall, no salt)
    foot_plan = [(px, py) for px, py in half_plan[::-1] if px < XM - 0.03] + [(XM - 0.02, hs), (XM, HB)] + [(px, py) for px, py in plan if py > 0 and px > XM + 0.05]
    port_run = [q for q in foot_plan if q[1] > 0]
    port_run.sort(key=lambda q: q[0])
    fp = [(X1, 0.0)] + port_run + [(X0, 0.0)] + [(px, -py) for px, py in reversed(port_run)]
    if fine:
        total, where = walk(fp)
        ring = [where(total * i / 220.0) for i in range(220)]
        first = len(m.verts)
        m.use(yard.half(XS))
        lines = [[Vector((q.x + o.x * reach, q.y + o.y * reach, Z0 + up_)) for q, o in ring] for reach, up_ in ((0.13, -0.03), (0.065, 0.02), (0.024, 0.085), (0.0, 0.21))]
        m.skin(lines, "upper", closed=True)
        fillet = list(m.verts[first:])
        for v in fillet:
            stains[key(v)], pale[key(v)] = 0.0, 0.0
            dark[key(v)] = 0.1 * min(1.0, max(0.0, 1.0 - (v.z - Z0) / 0.21)) * (0.8 + 0.2 * math.sin(v.x * 0.9 + v.y * 1.7))
    else:
        fillet = []

    # ---- plating: a few seams round it and up it, welded, so fainter than her hull's (small rivets only at the belts)
    if fine:
        rk = lambda x_, z_: -RAKE * (z_ - Z0) * lean_of(x_)
        plating(m.use(yard.half(X0)), plan, Z0 + 0.23, TOP - 0.24, [FLOOR - 0.06], every=2.1, pitch=0.2, stud=0.009, rake=rk, on_plan=True)
        plating(m.use(yard.half(PA)), [q for q in splan if q[0] < XM - 0.05], Z0 + 0.23, PB - 0.22, [], every=2.1, pitch=0.2, stud=0.009)

    # ---- the two periscope standards rising out of the bridge, tapering; the periscopes housed in them
    tops = []
    for i, (px, r0, high, rp) in enumerate(((4.28, 0.225, TOP + 1.3, 0.065), (2.72, 0.25, TOP + 1.0, 0.09))):
        m.use(yard.half(px))
        m.lathe((px, 0, FLOOR - 0.02), Z, [(0.0, r0 * 1.18), (0.12, r0 * 1.18), (0.16, r0), (high - FLOOR - 0.04, r0 * 0.8), (high - FLOOR + 0.02, r0 * 0.66)],
                "upper", 18 if fine else 6)
        if fine:
            m.lathe((px, 0, high + 0.01), Z, [(0.0, rp + 0.05), (0.08, rp + 0.045), (0.11, rp + 0.02)], "steel", 12)
            for zb_ in (FLOOR + 0.9, TOP + 0.15):            # (the standard's own seams)
                hoop(m, (px, 0, zb_), Z, r0 * (1.0 - 0.2 * (zb_ - FLOOR) / (high - FLOOR)) + 0.006, 0.008, "seam", sides=16)
        head = high + (0.45 if i == 0 else 0.4)
        pn = m.part(f"periscope.{i + 1}", yard.half(px), (px, 0, high + 0.4), slide=(0, 0, 1), slide_limits=[0.0, 4.2], kind="slide",
                    note="a periscope: slides up out of its standard" + (" (the attack periscope, forward)" if i == 0 else " (the search periscope)"))
        m.use(pn)
        m.rod((px, 0, FLOOR), (px, 0, head), rp, "steel", sides=10 if fine else 6)
        if fine:
            if i == 0:        # (the attack periscope: a slim head with a small window)
                m.lathe((px, 0, head), Z, [(0.0, rp), (0.08, rp * 0.72), (0.3, rp * 0.6), (0.35, rp * 0.28)], "steel", 10)
                m.disc((px + rp * 0.62, 0, head + 0.22), (1, 0, 0), rp * 0.4, "glass", 8)
            else:             # (the search periscope: a broad head, its window big)
                m.lathe((px, 0, head), Z, [(0.0, rp), (0.06, rp * 1.08), (0.3, rp * 1.08), (0.36, rp * 0.45)], "steel", 12)
                m.disc((px + rp * 1.1, 0, head + 0.19), (1, 0, 0), rp * 0.5, "glass", 8)
        else:
            m.box((px + 0.03, 0, head + 0.15), (0.2, 0.18, 0.3), "steel")
        m.socket(f"periscope.{i + 1}", (px, 0, head + 0.3), (0, 0, 1), pn, "the periscope's head: its feather of spray starts here when she runs just under")
        tops.append(head)
    m.use(yard.half(X0))

    # ---- on the bridge: the binocular sight's post at its front, the compass, a voicepipe, the hatch down into her; the
    #  post at the fence's front that the jumping wire comes down to
    xf_in = X0 - RAKE * (TOP - Z0) - 0.1                       # (the inside of the fence's front at its top)
    if fine:
        m.lathe((1.0, 0, FLOOR), Z, [(0.0, 0.36), (0.1, 0.36), (0.13, 0.31)], "upper", 16)
        m.lathe((1.0, 0, FLOOR + 0.1), Z, [(0.0, 0.03), (0.07, 0.03), (0.07, 0.13), (0.1, 0.13)], "steel", 10)
        m.lathe((5.35, 0.0, FLOOR), Z, [(0.0, 0.16), (0.82, 0.14), (0.86, 0.19), (1.0, 0.19), (1.12, 0.12)], "upper", 12)          # (the compass's binnacle)
        m.lathe((5.35, 0.0, FLOOR + 1.0), Z, [(0.0, 0.17), (0.08, 0.08)], "brass", 12)
        sx_ = xf_in - 0.55                                     # (the binocular sight on its post, at the bridge's front)
        m.rod((sx_, -0.35, FLOOR), (sx_, -0.35, FLOOR + 1.0), 0.05, "upper", sides=8)
        m.box((sx_, -0.35, FLOOR + 1.03), (0.16, 0.24, 0.07), "upper")
        for hand in (PORT, STBD):
            m.rod((sx_ - 0.13, -0.35 + hand * 0.07, FLOOR + 1.1), (sx_ + 0.17, -0.35 + hand * 0.07, FLOOR + 1.1), 0.045, "steel", rb=0.056, sides=8)
        m.rod((5.8, 0.6, FLOOR), (5.8, 0.6, FLOOR + 0.85), 0.04, "steel", sides=6)                                            # (a voicepipe)
        m.lathe((5.8, 0.6, FLOOR + 0.85), Z, [(0.0, 0.06), (0.08, 0.065), (0.1, 0.03)], "brass", 8)
        for hand in (PORT, STBD):     # (two scuttles high on each side near the front, and a lamp before them)
            for xs_ in (5.05, 5.75):
                q = Vector((xs_, hand * HB, TOP - 0.62))
                o = Vector((0.0, hand, 0.0))
                m.disc(q + o * 0.018, o, 0.1, "glass", 12)
                hoop(m, q + o * 0.02, o, 0.12, 0.02, "steel", sides=12)
            d_ = math.radians(32.0) * hand
            q = Vector((XS + HB * math.cos(d_), HB * math.sin(d_), 0.0))
            o = (q - Vector((XS, 0.0, 0.0))).normalized()
            lp = at(q, TOP - 0.55)
            m.box(lp + o * 0.04, (0.14, 0.14, 0.18), "steel", yaw=math.degrees(math.atan2(o.y, o.x)))
            m.disc(lp + o * 0.115, o, 0.05, "glass", 8)
    fore_post = Vector((xf_in - 0.05, 0.0, TOP + 0.42))
    m.rod(Vector((xf_in - 0.02, 0.0, FLOOR + 0.5)), fore_post, 0.04, "upper", rb=0.03, sides=8 if fine else 4)

    # ---- the after gun deck: the ladders up her port side and on to the bridge; the ensign's staff at the main fence's
    #  after end, and the post the jumping wire runs aft from
    LADX = -1.5
    m.use(yard.half(XM))
    if fine:
        ladder(m, (XM, 0.55, PLAT), TOP - 0.05, (-1, 0, 0), wide=0.4)
        ladder(m, (LADX, hs + 0.01, Z0), PB - 0.08, (0, 1, 0), wide=0.38)
        # (the ready-use locker for the 45 mm's rounds under the bridge's after face: a lid and its two dogs)
        m.box((XM - 0.11, -0.55, PLAT + 0.32), (0.22, 0.6, 0.64), "upper")
        m.box((XM - 0.225, -0.55, PLAT + 0.34), (0.012, 0.52, 0.5), "door")
        for s_ in (-0.19, 0.19):
            m.box((XM - 0.24, -0.55 + s_, PLAT + 0.5), (0.03, 0.05, 0.08), "steel")
    aft_post = Vector((XM - 0.1, 0.0, TOP + 0.42))
    m.rod(Vector((XM - 0.07, 0.0, TOP - 0.35)), aft_post, 0.04, "upper", rb=0.03, sides=8 if fine else 4)
    if fine:
        for z_ in (TOP - 0.3, TOP - 0.05):                     # (its two clips to the after face)
            m.box((XM - 0.05, 0.0, z_), (0.08, 0.1, 0.04), "upper")
    sx = XM - 0.08
    m.rod((sx, -0.32, TOP - 0.7), (sx - 0.06, -0.32, TOP + 2.1), 0.035, "upper", sides=5 if fine else 3)
    if fine:
        for z_ in (TOP - 0.6, TOP - 0.1):
            m.box((XM - 0.04, -0.32, z_), (0.08, 0.08, 0.04), "upper")
    m.socket("ensign", (sx - 0.06, -0.32, TOP + 1.95), (-1, 0, 0), yard.half(XM), "her ensign flies from a staff at the after end of her main fence")

    # ---- her number on each side of the main fence, on its forward half under the scuttles, mid-height: strokes painted
    #  on it (`Model.ON`: they weather as the wall under them, by where they are, and are as rough as the wall in the
    #  pictures) in a dull off-white (the review of 2026-11-25: fresh white, it was the brightest and cleanest thing on her
    #  and read from the battle camera as new paint). Under them a plain patch of her grey, `code.patch`: the wall's own
    #  grey, but for the Baltic boats, whose numbers were painted out in a fresher grey (her file's `variants`; painting out
    #  only the strokes would leave a ghost of the number). The patch is a grid of points a hand's breadth apart, so that it
    #  takes the wall's weather as the wall does, and what runs across it lies on it in its paint (`lay7`).
    high = 0.75
    stroke = 0.1
    gap = 0.2 * high
    w_ = sum(SOV_GLYPHS[ch][1] for ch in code) * high + gap * (len(code) - 1)
    xc, zc = 4.9, Z0 + 1.72
    code_box = (xc - w_ * 0.5 - 0.08, xc + w_ * 0.5 + 0.08, zc - high * 0.5 - 0.1, zc + high * 0.5 + 0.1)
    PX, PZ = (code_box[0] - 0.04, code_box[1] + 0.04), (code_box[2] - 0.04, code_box[3] + 0.04)      # (the patch)
    code_pts = {PORT: [], STBD: []}                            # (the strokes' points: what runs across her number marks them too)
    if fine:
        m.use(yard.half(PX[0]))
        for hand in (PORT, STBD):
            nx_, nz_ = int(math.ceil((PX[1] - PX[0]) / 0.1)), int(math.ceil((PZ[1] - PZ[0]) / 0.1))
            grid = [Vector((PX[0] + (PX[1] - PX[0]) * i / nx_, hand * (HB + 0.0015), PZ[0] + (PZ[1] - PZ[0]) * k / nz_)) for k in range(nz_ + 1) for i in range(nx_ + 1)]
            m.add(grid, [(k * (nx_ + 1) + i, k * (nx_ + 1) + i + 1, (k + 1) * (nx_ + 1) + i + 1, (k + 1) * (nx_ + 1) + i) for k in range(nz_) for i in range(nx_)],
                  m.on_paint("code.patch"), False, lambda q, hh=hand: Vector((0.0, hh, 0.0)))
            start, way = (xc + w_ / 2, -1.0) if hand == PORT else (xc - w_ / 2, 1.0)
            a0 = 0.0
            first = len(m.verts)
            for ch in code:
                strokes_, wd_ = SOV_GLYPHS[ch]
                for k_s, stroke_line in enumerate(strokes_):
                    pts_ = [Vector((start + way * (a0 + s * high), hand * HB, zc + (t - 0.5) * high)) for s, t in stroke_line]
                    pts_[0] = pts_[0] - (pts_[1] - pts_[0]).normalized() * stroke * 0.5
                    pts_[-1] = pts_[-1] + (pts_[-1] - pts_[-2]).normalized() * stroke * 0.5
                    fine_ = [pts_[0]]                          # (a point every few centimetres: what runs across it marks it as the wall)
                    for a_, b_ in zip(pts_, pts_[1:]):
                        k_ = max(1, int(math.ceil((b_ - a_).length / 0.04)))
                        fine_ += [a_.lerp(b_, j / k_) for j in range(1, k_ + 1)]
                    # (over the patch and what runs across it, under the plating's welded seams: painted out, a stroke standing
                    #  proud of a seam would break it into a dashed ghost of her number)
                    m.strip(fine_, [Vector((0, hand, 0))] * len(fine_), stroke * 0.5, m.on_paint("code"), 0.0035 + 0.0006 * k_s)
                a0 += wd_ * high + gap
            code_pts[hand] = list(range(first, len(m.verts)))

    # ---- what weathers on its walls, laid on its flat sides only (the review of 2026-11-25: runs laid round the raked half
    #  round of its front sank between its facets and showed close as a bundle of thin dark and light slivers), each seven
    #  points across with soft shoulders and no edge, and none over another
    ACROSS = (1.0, 0.66, 0.33, 0.0, -0.33, -0.66, -1.0)
    on_code = {PORT: [], STBD: []}                             # (f(x, z) -> (rust, darkening, salt) of each that crosses her number)

    def soft(u, shares):
        """What a soft band carries a share u of its half width out from its middle (shares at 0, 1/3, 2/3 and 1)."""
        u = min(abs(u), 1.0)
        k = min(int(u * 3.0), 2)
        return lerp(shares[k], shares[k + 1], u * 3.0 - k)

    def lay7(q, o, z_top, long, width, nst):
        """Seven lines down a flat of the wall from z_top, `long` down it and width(t) to either side; returns [(t, line, its
        point)]. Where it crosses the patch under her number it is laid in the patch's paint, so that with her number
        painted out it lies on the patch as it lies on the wall."""
        sd = Vector((-o.y, o.x, 0.0)).normalized()
        m.use(yard.half(q.x))
        ts = [n_ / (nst - 1.0) for n_ in range(nst)]
        over = PX[0] < q.x - width(0.0) and q.x + width(0.0) < PX[1] and abs(abs(q.y) - HB) < 0.01
        if over:
            ts = sorted(set(ts + [t_ for t_ in ((z_top - PZ[1]) / long, (z_top - PZ[0]) / long) if 0.01 < t_ < 0.99]))
        on_patch = lambda t_: over and PZ[0] < z_top - long * t_ < PZ[1]
        pieces, cur = [], [ts[0]]
        for a_, b_ in zip(ts, ts[1:]):
            if len(cur) > 1 and on_patch((a_ + b_) * 0.5) != on_patch((cur[-2] + cur[-1]) * 0.5):
                pieces.append(cur)
                cur = [a_]
            cur.append(b_)
        pieces.append(cur)
        out = []
        for piece in pieces:
            lines = [[at(q + sd * width(t_) * f_, z_top - long * t_) for t_ in piece] for f_ in ACROSS]
            over_ = on_patch((piece[0] + piece[1]) * 0.5)
            got = m.bands(lines, [o] * len(piece), "code.patch" if over_ else "upper", 0.0022 if over_ else 0.003)
            out += [(t_, f_, got[j][n_]) for j, f_ in enumerate(ACROSS) for n_, t_ in enumerate(piece)]
        return out

    def tongue(q, o, z_top, long, wide, peak, hand):
        """A broad soft tongue of salt down the wall (the review of 2026-11-25: five across with strong shoulders, her runs
        read as narrow straight-sided bluish stripes, sky on gloss, and one as a straight-sided rectangle): palest a quarter
        of the way down its middle, thinning to nothing at its edge and its foot. Returns f(x, z) -> its salt."""
        ph_ = rng.uniform(0.0, 6.3)
        width = lambda t_: wide * (1.0 - 0.5 * t_ ** 1.3)
        along = lambda t_: peak * ((0.5 + 0.5 * t_ / 0.25) if t_ <= 0.25 else max(0.0, 1.0 - (t_ - 0.25) / 0.75) ** 1.3) * (0.85 + 0.15 * math.sin(t_ * 9.0 + ph_))
        shares = (1.0, 0.75, 0.3, 0.0)
        for t_, f_, v in lay7(q, o, z_top, long, width, 11):
            pale[key(v)] = max(pale.get(key(v), 0.0), along(t_) * soft(f_, shares))
        runs[hand].append((q.x, wide, z_top - long))
        return lambda x_, z_: (0.0, 0.0, along((z_top - z_) / long) * soft((x_ - q.x) / width((z_top - z_) / long), shares)) if 0.0 <= z_top - z_ <= long else (0.0, 0.0, 0.0)

    def weep(q, o, z_top, long, wide, rust_, hand, fade_in=0.18, keep=0.3):
        """A weep of rust down the wall from just under what it comes from: brown through and through and darker than the
        wall, seven across with soft shoulders (the outer carrying a third of the middle), fading in under its lip over the
        first part of it, holding a while and dying before its foot; its rust fading a little faster than its darkening.
        (The review of 2026-11-25: one thin crisp line under each light, all of a length, read close as pen-line
        pinstripes.) Returns f(x, z) -> (rust, darkening)."""
        width = lambda t_: wide * (1.0 - 0.45 * t_ ** 1.2)
        strength = lambda t_: (0.12 + 0.88 * smooth(t_ / fade_in)) * (1.0 - smooth((t_ - keep) / (1.0 - keep)))
        shares = (1.0, 0.85, 0.35, 0.0)

        def got(t_, f_):
            s_ = soft(f_, shares) * strength(t_)
            w_, b_ = (SOV_WEEP_TOWER[0], SOV_WEEP_TOWER[1]) if abs(f_) < 0.5 else (SOV_WEEP_TOWER[2], SOV_WEEP_TOWER[3])
            return w_ * rust_ * s_ ** 1.2, b_ * rust_ * s_
        for t_, f_, v in lay7(q, o, z_top, long, width, 9):
            stains[key(v)], dark[key(v)] = got(t_, f_)
        runs[hand].append((q.x, wide + 0.04, z_top - long))
        return lambda x_, z_: got((z_top - z_) / long, (x_ - q.x) / width((z_top - z_) / long)) + (0.0,) if 0.0 <= z_top - z_ <= long else (0.0, 0.0, 0.0)

    runs = {PORT: [], STBD: []}
    LIP = TOP - 0.26
    if fine:
        for hand in (PORT, STBD):
            own = random.Random(6131 + (7 if hand > 0 else 3))
            o = Vector((0.0, hand, 0.0))
            # a broad run of salt down across her number, from the lip to below it
            xr_ = own.uniform(4.45, 4.62)                       # (over its middle strokes, clear of the weeps from the scuttles)
            on_code[hand].append(tongue(Vector((xr_, hand * HB, 0.0)), o, LIP, own.uniform(1.65, 2.05), own.uniform(0.22, 0.26), own.uniform(0.62, 0.72), hand))
            # under the two scuttles and the lamp on each side: one weeps long, one a little, one not at all
            longer = own.choice((5.05, 5.75))
            for xs_ in (5.05, 5.75):
                big = xs_ == longer
                long_ = own.uniform(0.8, 0.9) if big else own.uniform(0.14, 0.28)          # (the long one down over her number)
                f_ = weep(Vector((xs_ + own.uniform(-0.02, 0.02), hand * HB, 0.0)), o, TOP - 0.75, long_, own.uniform(0.065, 0.08) if big else own.uniform(0.045, 0.055),
                          own.uniform(0.85, 1.0) if big else own.uniform(0.55, 0.75), hand, fade_in=0.2 if big else 0.3, keep=0.55 if big else 0.15)
                on_code[hand].append(f_)
            # abaft her number: broad salt runs from the lip, one of them (or two) on to the foot, and the weeps from the
            # freeing ports in the wall at the bridge's floor (the water off the bridge runs out there), none over another
            # (the third review: from the battle camera her tower read as a clean grey box with one thin rust line. So two or three
            #  broad runs abaft her number as well as the one across it, and the run on her after enclosure, three to five a side
            #  from the lip; and both freeing ports weep, each its own length)
            kinds = ["salt"] * own.choice((2, 3, 3)) + ["port", "port"]
            own.shuffle(kinds)
            to_foot = own.sample([k for k, kd in enumerate(kinds) if kd == "salt"], 2 if own.random() < 0.35 else 1)
            wides = [(own.uniform(0.28, 0.34) if k in to_foot else own.uniform(0.22, 0.3)) if kd == "salt" else own.uniform(0.1, 0.12) for k, kd in enumerate(kinds)]
            gaps = [own.uniform(0.12, 0.32) for _ in kinds]
            room = (code_box[0] - 0.08) - (XM + 0.12)
            need = sum(2.0 * w_ for w_ in wides) + sum(gaps)
            if need > room:           # (narrower runs and closer, so that all of them find room abaft her number)
                f_ = room / need
                wides = [w_ * f_ if kd == "salt" else w_ for w_, kd in zip(wides, kinds)]
                gaps = [g_ * f_ for g_ in gaps]
            x_ = XM + 0.12 + max(0.0, room - sum(2.0 * w_ for w_ in wides) - sum(gaps)) * own.uniform(0.0, 0.5)
            for k, kd in enumerate(kinds):
                wide = wides[k]
                xx = x_ + wide
                if xx + wide > code_box[0] - 0.07:
                    break
                q = Vector((xx, hand * HB, 0.0))
                if kd == "salt":
                    if k in to_foot:
                        tongue(q, o, LIP, LIP - (Z0 + 0.5), wide, own.uniform(0.55, 0.65), hand)
                    else:
                        tongue(q, o, LIP, min(own.uniform(0.8, 2.5), LIP - (Z0 + 0.7)), wide, own.uniform(0.58, 0.7), hand)
                else:
                    slot(m.use(yard.half(xx)), Vector((xx, hand * HB, FLOOR + 0.07)), o, 0.17, 0.07, lift=0.008, paint="hole")
                    weep(q, o, FLOOR + 0.02, own.uniform(0.95, 1.6) if kinds.index("port") == k else own.uniform(0.55, 0.9), wide, own.uniform(0.85, 1.0), hand,
                         fade_in=0.15, keep=0.4)
                x_ = xx + wide + gaps[k]
            # a run down the after enclosure's flat side on each side (clear of the ladder up its port side), and a weep from the
            # scupper at its round end
            wide = own.uniform(0.22, 0.28)
            lo_, hi_ = PA + 0.05 + wide, XM - 0.1 - wide
            xx = own.uniform(lo_, hi_)
            if hand == PORT and abs(xx - LADX) < wide + 0.3:
                xx = LADX - wide - 0.3 if LADX - wide - 0.3 > lo_ else LADX + wide + 0.3
            if lo_ <= xx <= hi_:
                tongue(Vector((xx, hand * hs, 0.0)), o, PB - 0.2, min(own.uniform(0.6, 1.4), PB - 0.2 - (Z0 + 0.6)), wide, own.uniform(0.62, 0.72), hand)
            xw_ = own.uniform(-3.6, -3.2)
            t_ = math.asin(min(1.0, (PA - xw_) / (PA - X1)))
            q = Vector((xw_, hand * hs * math.cos(t_) ** 0.85, 0.0))
            o_ = Vector((-0.6 * math.sin(t_), hand * math.cos(t_), 0.0)).normalized()
            slot(m.use(yard.half(xw_)), Vector((q.x, q.y, PLAT + 0.05)), o_, 0.16, 0.08, lift=0.008, paint="hole")
            m.use(yard.half(xw_))
            weep(q, o_, PLAT, own.uniform(0.6, 1.0), own.uniform(0.07, 0.09), own.uniform(0.8, 1.0), hand, fade_in=0.15, keep=0.35)
        # (and what runs across her number marks its strokes as it marks the wall)
        for hand in (PORT, STBD):
            for i in code_pts[hand]:
                v = m.verts[i]
                w_ = b_ = s_ = 0.0
                for f_ in on_code[hand]:
                    a_, c_, d_ = f_(v.x, v.z)
                    w_, b_, s_ = max(w_, a_), max(b_, c_), max(s_, d_)
                # (only what crosses the patch under it: weathered apart from the patch, the strokes would show through
                #  as a ghost when her number is painted out, `variants`)
                if w_ > 0.0 or s_ > 0.0:
                    stains[key(v)], dark[key(v)], pale[key(v)] = w_, b_, s_

    # ---- the row of small round holes along its foot, and the rust that weeps from them (half none, most a faint run of a
    #  few centimetres, one or two each side long, out over the foot's curve, with a short dark patch on the fillet)
    holes = []
    if fine:
        hx_ = X1 + 0.9
        while hx_ < XS - 0.25:
            if not (XM - 0.3 < hx_ < XM + 0.3) and not (LADX - 0.15 < hx_ < LADX + 0.15):
                holes.append(hx_)
            hx_ += 0.5
        longs = {hand: set(random.Random(79 + (5 if hand > 0 else 2)).sample(range(len(holes)), 2)) for hand in (PORT, STBD)}
        mids = {}
        for hand in (PORT, STBD):
            rest_ = [k for k in range(len(holes)) if k not in longs[hand] and all(abs(k - k2) > 1 for k2 in longs[hand])]
            own_ = random.Random(181 + (5 if hand > 0 else 2))
            mids[hand] = set(own_.sample(rest_, min(len(rest_), own_.choice((1, 2, 2)))))
        prof_ = ((Z0 - 0.03, 0.13), (Z0 + 0.02, 0.065), (Z0 + 0.085, 0.024), (Z0 + 0.21, 0.0))

        def reach_at(z_):
            if z_ >= prof_[-1][0]:
                return 0.0
            for (za_, ra_), (zb_, rb_) in zip(prof_, prof_[1:]):
                if za_ <= z_ <= zb_:
                    return lerp(ra_, rb_, (z_ - za_) / (zb_ - za_))
            return prof_[0][1]
        for k_hole, hx_ in enumerate(holes):
            for hand in (PORT, STBD):
                if hx_ < PA:
                    t_ = math.asin(min(1.0, (PA - hx_) / (PA - X1)))
                    yw = hs * math.cos(t_) ** 0.85
                    o_ = Vector((-0.6 * math.sin(t_), hand * math.cos(t_), 0.0)).normalized()
                elif hx_ < XM:
                    yw, o_ = hs, Vector((0.0, hand, 0.0))
                else:
                    yw, o_ = HB, Vector((0.0, hand, 0.0))
                at_ = Vector((hx_, hand * yw, Z0 + 0.36))
                slot(m.use(yard.half(hx_)), at_, o_, 0.11, 0.11, lift=0.008, paint="hole")
                own = random.Random(int(hx_ * 131.0) + (5 if hand > 0 else 2) + 97)
                luck = own.random()
                big = k_hole in longs[hand]
                if big:
                    long_, wide_, rust_ = own.uniform(0.6, 0.9), own.uniform(0.07, 0.1), own.uniform(0.85, 1.0)
                elif k_hole in mids[hand]:
                    long_, wide_, rust_ = own.uniform(0.2, 0.35), own.uniform(0.045, 0.06), own.uniform(0.65, 0.9)
                elif luck < 0.5:
                    continue
                else:
                    long_ = own.uniform(0.08, 0.14) if luck > 0.85 else own.uniform(0.03, 0.08)
                    wide_, rust_ = own.uniform(0.022, 0.035), own.uniform(0.35, 0.65)
                zt_ = Z0 + 0.3
                if long_ > 0.15:
                    z_end = max(zt_ - long_, Z0 - 0.03)
                    zs_ = [zt_ - (zt_ - (Z0 + 0.21)) * a_ for a_ in (0.0, 0.3, 0.65, 1.0)] + [z_ for z_ in (Z0 + 0.15, Z0 + 0.085, Z0 + 0.05, Z0 + 0.02, Z0 - 0.005, Z0 - 0.03) if z_ > z_end + 0.01] + [z_end]
                    way = [(reach_at(z_), z_, (zt_ - z_) / long_) for z_ in zs_]
                else:
                    way = [(0.0, zt_ - long_ * t_, t_) for t_ in (0.0, 0.25, 0.5, 0.75, 1.0)]
                    way = [(max(0.0, 0.13 * (1.0 - (z_ - Z0) / 0.21)) if z_ < Z0 + 0.21 else 0.0, z_, t_) for _, z_, t_ in way]
                tp_ = (lambda q_, w0=0.05 / wide_, sw=way, z0_=zt_: lerp(w0, 1.0, min(1.0, (z0_ - sw[min(int(round(q_ * (len(sw) - 1))), len(sw) - 1)][1]) / 0.12)) * (1.0 - 0.3 * q_)) if big \
                    else (lambda q_: max(0.06, 1.0 - q_) ** 1.2)
                got = m.ribbon([at_ - Z * (Z0 + 0.36) + o_ * r_ + Z * z_ for r_, z_, _ in way], [o_] * len(way), wide_, "upper", 0.003,
                               taper=tp_, core=0.62 if big else 0.6)
                for i, (_, z_, s_) in enumerate(way):
                    fade = (1.0 - s_) ** 1.2
                    if long_ > 0.15:
                        fade = (0.55 + 0.45 * min(1.0, s_ / 0.1)) * (1.0 - smooth((s_ - 0.4) / 0.6))
                    # (brown, darker than the wall: her tower's weeps' rust and darkening, `SOV_WEEP_TOWER`)
                    for j, (wet, black) in enumerate(((0.0, 0.0), (SOV_WEEP_TOWER[2], SOV_WEEP_TOWER[3]), (SOV_WEEP_TOWER[0], SOV_WEEP_TOWER[1]), (SOV_WEEP_TOWER[2], SOV_WEEP_TOWER[3]), (0.0, 0.0)) if long_ > 0.15
                                                     else ((0.0, 0.0), (0.45, 0.45), (0.8, 0.68), (0.45, 0.45), (0.0, 0.0))):
                        v = got[j][i]
                        stains[key(v)], dark[key(v)] = wet * rust_ * fade ** 1.2, black * rust_ * fade
                if long_ > 0.05:
                    reach_ = 0.18 + 0.5 * long_
                    for v in fillet:
                        if v.y * hand <= 0.0 or abs(v.x - hx_) > reach_:
                            continue
                        q_ = rust_ * (1.0 - abs(v.x - hx_) / reach_) ** 1.5 * min(1.0, max(0.0, 1.0 - (v.z - Z0) / 0.21))
                        stains[key(v)] = max(stains.get(key(v), 0.0), 0.5 * q_ ** 1.6)
                        dark[key(v)] = max(dark.get(key(v), 0.0), min(1.0, 0.1 + 0.85 * q_))

    # ---- salt: two or three uneven soft patches low along each side, over the holes and their weeps, each its own length
    #  and height, one fainter, clear of the long runs from the lip and of her number
    if fine:
        for hand in (PORT, STBD):
            xa_, xz_ = X1 + 1.6, XS - 0.15
            patches, x_ = [], xa_ + rng.uniform(0.0, 1.0)
            while x_ < xz_ - 1.4:
                long = min(rng.uniform(1.6, 3.6), xz_ - x_)
                if long >= 1.2:
                    patches.append([x_, long, rng.uniform(0.62, 0.95)])
                x_ += long + rng.uniform(0.6, 2.4)
            for xr_, wr_, zb_ in runs[hand]:
                if zb_ > Z0 + 1.25:
                    continue
                cut_ = []
                for xs_, long, top_h in patches:
                    a_, b_ = xr_ - wr_ - 0.15, xr_ + wr_ + 0.15
                    if xs_ + long <= a_ or xs_ >= b_:
                        cut_.append([xs_, long, top_h])
                        continue
                    if a_ - xs_ >= 0.9:
                        cut_.append([xs_, a_ - xs_, top_h])
                    if xs_ + long - b_ >= 0.9:
                        cut_.append([b_, xs_ + long - b_, top_h])
                patches = cut_
            faint = rng.randrange(max(1, len(patches)))
            for j, (xs_, long, top_h) in enumerate(patches):
                if xs_ < XM + 0.08 and xs_ + long > XM - 0.08:  # (not across the step at the main fence's after face)
                    a_len, b_len = (XM - 0.08) - xs_, xs_ + long - (XM + 0.08)
                    if a_len >= b_len:
                        long = a_len
                    else:
                        xs_, long = XM + 0.08, b_len
                if long < 1.0:
                    continue
                nst = max(4, int(long / 0.25))
                ph1, ph2 = rng.uniform(0.0, 6.3), rng.uniform(0.0, 6.3)
                peak = rng.uniform(0.16, 0.22) if j == faint else rng.uniform(0.3, 0.45)
                xs = [xs_ + long * k / nst for k in range(nst + 1)]
                tops_ = [Z0 + min(top_h + 0.1 * math.sin(xx * 1.9 + ph1) + 0.06 * math.sin(xx * 4.3 + ph2), (code_box[2] - Z0 - 0.05) if code_box[0] - 0.2 < xx < code_box[1] + 0.2 else 9.0)
                         for xx in xs]
                bot_ = Z0 + 0.46
                ys_ = []
                for xx in xs:
                    if xx < PA:
                        t_ = math.asin(min(1.0, (PA - xx) / (PA - X1)))
                        ys_.append(hand * hs * math.cos(t_) ** 0.85)
                    else:
                        ys_.append(hand * (hs if xx < XM else HB))
                lines = [[Vector((xx, yy, bot_ + (tz - bot_) * f_)) for xx, yy, tz in zip(xs, ys_, tops_)] for f_ in (1.0, 0.62, 0.28, 0.0)]
                m.use(yard.half(xs_))
                got = m.bands(lines, [Vector((0.0, hand, 0.0))] * len(xs), "upper", 0.003)
                for k, xx in enumerate(xs):
                    t_ = k / nst
                    v_ = peak * math.sin(math.pi * t_) ** 0.9 * (0.75 + 0.25 * math.sin(xx * 2.7 + ph2))
                    pale[key(got[1][k])], pale[key(got[2][k])] = 0.65 * v_, v_
    if fine:
        for q in (fore_post, aft_post):
            m.use(yard.half(q.x))
            hoop(m, q, Y, 0.05, 0.012, "steel", sides=8)
    return {"x0": X0, "x1": X1, "half": HB, "top": TOP, "floor": FLOOR, "plat": PLAT, "pb": PB, "xm": XM, "hs": hs, "pa": PA,
            "fore_eye": fore_post, "aft_eye": aft_post, "heads": tops, "code_box": code_box, "ends": (X0 - 0.45, X1 + 0.9)}


def sov_gun(yard, gx, gz):
    """Her 100 mm/51 on its open pedestal mounting (the historian, 2026-11-25): no shield; a round platform 2.2 m across
    flush with the casing, a rim and bolts round it; a pedestal and the carriage on it, the trunnions 1.25 m over the
    platform; a long barrel, 5.1 m from the breech's face to the muzzle, 0.18 m across at the muzzle; the cradle 1.6 m long
    with the recoil cylinder under the barrel and the run-out cylinder over it; the layer's seat, sight and handwheel to
    port, the trainer's to starboard. Parts as `Yard.turret` makes them: `turret.A` trains (150 degrees each way: the
    fence stops it astern), `turret.A.gun.1` lifts (-5 to 45) and runs back. Rests trained ahead, 2 degrees up. Returns
    (the turret, [its gun])."""
    m = yard.m
    fine = m.fine
    half = yard.half(gx)
    m.use(half)
    m.lathe((gx, 0, gz - 0.06), Z, [(0.0, 1.1), (0.08, 1.1), (0.1, 1.07)], "deck", 28 if fine else 8)
    if fine:
        m.lathe((gx, 0, gz + 0.02), Z, [(0.0, 1.11), (0.035, 1.11), (0.045, 1.05)], "upper", 28, caps=(False, False))
        for k in range(28):
            t = 2.0 * math.pi * k / 28
            c_ = Vector((gx + 0.98 * math.cos(t), 0.98 * math.sin(t), gz + 0.045))
            m.add([c_ - X * 0.02, c_ - Y * 0.02, c_ + X * 0.02, c_ + Y * 0.02], [(0, 1, 2, 3)], "seam", False, lambda w: Z)
    tname = m.part("turret.A", half, (gx, 0.0, gz + 0.45), axis=(0, 0, -1), limits=[-150, 150], kind="turn",
                   note="trains: plus turns it clockwise seen from above, so its bearing is its rest bearing plus the turn (0 ahead, 90 to starboard, 180 astern); rest bearing 0; about 12 degrees a second")
    m.parts[m.part_at[tname]].rest = 0.0
    m.parts[m.part_at[tname]].rate = 12.0
    m.use(tname)
    z = gz + 0.04
    tz = gz + 1.25                                                 # (the trunnions' height)
    m.lathe((gx, 0, z), Z, [(0.0, 0.5), (0.07, 0.5), (0.12, 0.33), (0.24, 0.25), (0.84, 0.22), (0.9, 0.32), (0.98, 0.32)], "upper", 20 if fine else 6)
    m.box((gx - 0.06, 0, z + 1.0), (0.8, 0.58, 0.08), "upper")
    for hand in (PORT, STBD):                                      # (its two cheeks, the trunnions in their heads)
        for yy, way in ((0.25, 1.0), (0.21, -1.0)):
            m.add([Vector((gx - 0.42, hand * yy, z + 0.96)), Vector((gx + 0.36, hand * yy, z + 0.96)), Vector((gx + 0.18, hand * yy, tz + 0.13)), Vector((gx - 0.15, hand * yy, tz + 0.13))],
                  [(0, 1, 2, 3)], "upper", False, lambda q, hh=hand, w_=way: Vector((0.0, hh * w_, 0.0)))
        m.box((gx + 0.015, hand * 0.23, tz + 0.13), (0.34, 0.04, 0.02), "upper")
        m.rod((gx, hand * 0.19, tz), (gx, hand * 0.31, tz), 0.085, "steel", sides=10 if fine else 6)
        if fine:
            w = Vector((gx - 0.26, hand * 0.52, z + 1.18))         # (the layer's handwheel to port, the trainer's to starboard)
            m.rod(w - Y * hand * 0.27, w, 0.022, "steel", sides=6)
            hoop(m, w, Y, 0.14, 0.014, "steel", sides=14)
            for a_ in (0.0, 120.0, 240.0):
                d = Vector((math.cos(math.radians(a_)), 0.0, math.sin(math.radians(a_))))
                m.rod(w, w + d * 0.13, 0.01, "steel", sides=4, caps=(False, False))
            m.rod(w + Vector((0.14, 0.0, 0.0)), w + Vector((0.14, hand * 0.08, 0.0)), 0.014, "steel", sides=5)
            seat = Vector((gx - 0.58, hand * 0.64, z + 0.72))     # (each man's seat on its arm off the carriage)
            m.rod(Vector((gx - 0.2, hand * 0.26, z + 0.98)), seat + Vector((0.08, 0.0, -0.03)), 0.025, "upper", sides=6)
            m.box(seat, (0.3, 0.28, 0.05), "rope")
            m.box(seat + Vector((-0.15, 0.0, 0.16)), (0.04, 0.26, 0.28), "rope")
    piv = Vector((gx, 0.0, tz))
    gname = m.part("turret.A.gun.1", tname, tuple(piv), axis=(0, -1, 0), limits=[-5, 45], slide=(-1, 0, 0), slide_limits=[0.0, 0.5], kind="turn",
                   note="a gun: plus lifts the muzzle; slides back along its own length when it fires")
    m.use(gname)
    e = math.radians(2.0)
    a = Vector((math.cos(e), 0.0, math.sin(e)))
    up = Vector((-math.sin(e), 0.0, math.cos(e)))
    sides = 18 if fine else 6
    m.lathe(piv - a * 0.66, a, [(0.0, 0.135), (0.04, 0.17), (1.56, 0.17), (1.6, 0.145)], "upper", sides)                     # (the cradle, 1.6 m)
    m.lathe(piv - a * 1.1, a, [(0.0, 0.155), (0.03, 0.195), (0.38, 0.195), (0.41, 0.175)], "gunmetal", sides)                # (the breech ring)
    m.box(piv - a * 1.0 - up * 0.02, (0.24, 0.29, 0.33), "gunmetal", pitch=2.0)                                              # (its block)
    m.lathe(piv + a * 0.94, a, [(0.0, 0.132), (1.0, 0.122), (1.03, 0.108), (2.88, 0.092), (2.91, 0.098), (3.04, 0.098), (3.06, 0.09)], "gunmetal", sides,
            caps=(False, True))
    tip = piv + a * 4.0
    m.disc(tip + a * 0.002, a, 0.05, "muzzle", 10 if fine else 6)
    if fine:
        m.rod(piv - a * 0.5 - up * 0.2, piv + a * 0.92 - up * 0.2, 0.078, "upper", sides=10)       # (the recoil cylinder)
        m.rod(piv - a * 0.32 + up * 0.2, piv + a * 0.88 + up * 0.2, 0.062, "upper", sides=10)      # (the run-out cylinder)
        m.rod(piv - a * 1.05 + Y * 0.2 + up * 0.04, piv - a * 1.05 + Y * 0.37 - up * 0.1, 0.016, "steel", sides=5)     # (the breech lever)
        m.box(piv - a * 1.25 - up * 0.08, (0.08, 0.36, 0.05), "steel", pitch=2.0)                   # (the loading tray's lip)
        for hand in (PORT, STBD):                                  # (a sight each side on a bracket off the cradle, a shoulder rest behind it)
            sx = piv + Y * hand * 0.34 + up * 0.13
            m.box(piv + Y * hand * 0.23 + up * 0.09 + a * 0.05, (0.2, 0.14, 0.05), "upper", pitch=2.0)
            m.box(sx + a * 0.02, (0.36, 0.09, 0.15), "upper", pitch=2.0)
            m.rod(sx - a * 0.32 + up * 0.11, sx + a * 0.36 + up * 0.11, 0.033, "steel", sides=8)
            m.disc(sx + a * 0.365 + up * 0.11, a, 0.027, "glass", 8)
            m.lathe(sx - a * 0.32 + up * 0.11, -a, [(0.0, 0.035), (0.05, 0.046), (0.07, 0.046)], "rope", 8, caps=(False, True))
            rest = sx - a * 0.64 + Y * hand * 0.1 - up * 0.02
            m.rod(sx - a * 0.12 - up * 0.04, rest, 0.018, "steel", sides=5)
            m.box(rest - a * 0.02, (0.06, 0.07, 0.24), "rope", pitch=2.0)
    m.socket("muzzle.turret.A.1", tip, a, gname, "flash, smoke and the shell leave here")
    return tname, [gname]


def sov_45mm(yard, x, z, facing=180.0, lift=10.0):
    """Her 45 mm/46 21-K on the after gun deck (the historian, 2026-11-25): a small pedestal, no shield, the cradle on a
    yoke about 1 m over the deck, a barrel 2.07 m long with its recoil cylinder under it, the gunner's shoulder rests and
    a seat each side, a ring sight. `aa.mount.1` trains (rest bearing astern), `aa.mount.1.gun` lifts (-10 to 85); its
    muzzle is the socket aa.N. Returns (the mount, the gun)."""
    m = yard.m
    fine = m.fine
    half = yard.half(x)
    m.use(half)
    m.lathe((x, 0, z - 0.01), Z, [(0.0, 0.34), (0.05, 0.34), (0.08, 0.28)], "upper", 16 if fine else 6)      # (its foot, bolted down)
    pn = m.part("aa.mount.1", half, (x, 0.0, z), axis=(0, 0, -1), limits=[-170, 170], kind="turn",
                note="the 45 mm's mount: trains (plus clockwise seen from above); rest bearing astern")
    m.use(pn)
    m.lathe((x, 0, z + 0.06), Z, [(0.0, 0.2), (0.08, 0.17), (0.62, 0.13), (0.68, 0.18), (0.74, 0.18)], "upper", 14 if fine else 6)
    a_ = math.radians(facing)
    flat = Vector((math.cos(a_), math.sin(a_), 0.0))
    side = Vector((-math.sin(a_), math.cos(a_), 0.0))
    c = Vector((x, 0.0, z + 1.0))
    for hand in (PORT, STBD):                                      # (the yoke's two cheeks)
        m.box(c - Z * 0.14 + side * hand * 0.2, (0.3, 0.04, 0.36), "upper", yaw=facing)
    gn = m.part("aa.mount.1.gun", pn, tuple(c), axis=tuple(-side), limits=[-10, 85], kind="turn",
                note="the 45 mm's cradle and gun: plus lifts the muzzle (10 degrees up at rest)")
    m.use(gn)
    e = math.radians(lift)
    f = (flat * math.cos(e) + Z * math.sin(e)).normalized()
    up = f.cross(side).normalized()
    if up.z < 0:
        up = -up
    m.rod(c + side * 0.2, c - side * 0.2, 0.045, "steel", sides=8)
    m.lathe(c - f * 0.55, f, [(0.0, 0.07), (0.02, 0.09), (0.85, 0.09), (0.88, 0.075)], "upper", 12 if fine else 6)       # (the cradle)
    m.box(c - f * 0.5, (0.3, 0.2, 0.22), "gunmetal", yaw=facing, pitch=lift)                                              # (the breech: its face 2.07 m from the muzzle)
    m.lathe(c + f * 0.1, f, [(0.0, 0.055), (0.95, 0.045), (0.97, 0.04), (1.32, 0.038)], "gunmetal", 12 if fine else 6, caps=(False, True))
    tip = c + f * 1.42
    m.disc(tip + f * 0.002, f, 0.022, "muzzle", 8)
    if fine:
        m.rod(c - f * 0.3 - up * 0.12, c + f * 0.45 - up * 0.12, 0.04, "upper", sides=8)      # (the recoil cylinder)
        for hand in (PORT, STBD):                                  # (the gunner's and the layer's shoulder rests and seats)
            r0 = c - f * 0.5 + side * hand * 0.3
            m.rod(c - f * 0.15 + side * hand * 0.12, r0 - f * 0.15, 0.016, "steel", sides=4)
            m.box(r0 - f * 0.17 - up * 0.02, (0.06, 0.08, 0.2), "rope", yaw=facing, pitch=lift)
        ring = c + up * 0.32 + f * 0.25                            # (the ring sight on its post)
        m.rod(c + up * 0.08 + f * 0.25, ring - up * 0.1, 0.012, "steel", sides=4)
        hoop(m, ring, f, 0.1, 0.008, "steel", sides=12)
        m.use(pn)
        for hand in (PORT, STBD):
            seat = Vector((x, 0.0, z + 0.6)) - flat * 0.35 + side * hand * 0.45
            m.rod(Vector((x, 0.0, z + 0.55)) + side * hand * 0.12, seat, 0.022, "upper", sides=6)
            m.box(seat, (0.26, 0.24, 0.05), "rope", yaw=facing)
    k_ = sum(1 for sk in m.sockets if sk["name"].startswith("aa.")) + 1
    m.socket(f"aa.{k_}", tip, f, gn, "the 45 mm's muzzle: flash and tracer start here")
    return pn, gn


def sov_dshk(yard, x, y, floor, top, facing=180.0, lift=10.0):
    """Her DShK 12.7 mm machine gun (the review of 2026-11-25; fitted from 1942, `fits`): on a demountable pedestal on the
    bridge's floor at the main fence's after end, to port of the ensign's staff, its receiver about 0.3 m over the fence's
    lip. The pedestal's socket on a foot plate and the column that lifts out of it; the swivel and the yoke; the receiver
    with its round feed cover, back plate and spade grips; the barrel 1.07 m long, finned over its first third, with its
    muzzle brake; a ring sight on its post and a bead at the muzzle; a small round ammunition drum on its left.
    `aa.mount.2` trains (rest bearing astern), `aa.mount.2.gun` lifts (-10 to 85); its muzzle is the socket aa.N.
    Returns (the mount, the gun)."""
    m = yard.m
    fine = m.fine
    half = yard.half(x)
    m.use(half)
    hz = top + 0.12                                            # (where the mount turns, on the column's head)
    if fine:                                                   # (the foot plate and the socket the column drops into)
        m.lathe((x, y, floor), Z, [(0.0, 0.14), (0.02, 0.14), (0.03, 0.08), (0.3, 0.065), (0.32, 0.078), (0.36, 0.078)], "upper", 12)
        m.box((x, y + 0.085, floor + 0.33), (0.04, 0.03, 0.04), "steel")       # (its locking pin)
    m.rod((x, y, floor + 0.3), (x, y, hz - 0.08), 0.04, "upper", sides=10 if fine else 5)
    pn = m.part("aa.mount.2", half, (x, y, hz), axis=(0, 0, -1), limits=[-170, 170], kind="turn",
                note="the DShK's mount: trains (plus clockwise seen from above); rest bearing astern")
    m.use(pn)
    m.lathe((x, y, hz - 0.09), Z, [(0.0, 0.05), (0.07, 0.05), (0.08, 0.058), (0.1, 0.058)], "upper", 12 if fine else 5)     # (the swivel)
    a_ = math.radians(facing)
    flat = Vector((math.cos(a_), math.sin(a_), 0.0))
    side = Vector((-math.sin(a_), math.cos(a_), 0.0))          # (the gun's left)
    c = Vector((x, y, hz + 0.16))                              # (the trunnions)
    m.box(Vector((x, y, hz + 0.02)), (0.12, 0.16, 0.03), "upper", yaw=facing)
    for hand in (PORT, STBD):                                  # (the yoke's two cheeks)
        m.box(c - Z * 0.075 + side * hand * 0.066, (0.1, 0.018, 0.17), "upper", yaw=facing)
    gn = m.part("aa.mount.2.gun", pn, tuple(c), axis=tuple(-side), limits=[-10, 85], kind="turn",
                note="the DShK: plus lifts the muzzle (10 degrees up at rest)")
    m.use(gn)
    e = math.radians(lift)
    f = (flat * math.cos(e) + Z * math.sin(e)).normalized()
    up = f.cross(side).normalized()
    if up.z < 0:
        up = -up
    m.rod(c + side * 0.064, c - side * 0.064, 0.014, "steel", sides=6)                                   # (the trunnion pin)
    m.box(c - f * 0.06 + up * 0.02, (0.46, 0.1, 0.11), "gunmetal", yaw=facing, pitch=lift)               # (the receiver)
    m.box(c - f * 0.3 + up * 0.02, (0.03, 0.12, 0.13), "gunmetal", yaw=facing, pitch=lift)               # (its back plate)
    m.lathe(c - f * 0.04 + up * 0.105, f, [(0.0, 0.035), (0.01, 0.05), (0.13, 0.05), (0.14, 0.035)], "gunmetal", 14 if fine else 6)     # (the round feed cover)
    prof = [(0.0, 0.024), (0.12, 0.024)]
    if fine:                                                   # (the barrel's radiator fins over its first third)
        for i in range(12):
            d = 0.13 + i * 0.027
            prof += [(d, 0.028), (d + 0.004, 0.045), (d + 0.012, 0.045), (d + 0.016, 0.028)]
    prof += [(0.47, 0.024), (0.96, 0.021), (0.965, 0.034), (1.07, 0.034)]
    m.lathe(c + f * 0.05, f, prof, "gunmetal", 12 if fine else 6, caps=(False, True))                   # (the barrel: 1.07 m)
    tip = c + f * 1.12
    m.disc(tip + f * 0.002, f, 0.016, "muzzle", 8)
    if fine:
        for s_ in (-1.0, 1.0):                                 # (the spade grips, and the trigger bar between them)
            g0 = c - f * 0.31 + side * s_ * 0.045 + up * 0.06
            m.rod(g0, c - f * 0.41 + side * s_ * 0.06 - up * 0.03, 0.014, "steel", sides=6)
        m.rod(c - f * 0.35 + side * 0.05 + up * 0.03, c - f * 0.35 - side * 0.05 + up * 0.03, 0.007, "steel", sides=4)
        ring = c + f * 0.24 + up * 0.21                        # (the ring sight on its post, and the bead at the muzzle)
        m.rod(c + f * 0.24 + up * 0.06, ring - up * 0.075, 0.008, "steel", sides=4)
        hoop(m, ring, f, 0.075, 0.006, "steel", sides=14)
        m.rod(c + f * 0.95 + up * 0.02, c + f * 0.95 + up * 0.07, 0.005, "steel", sides=4)
        # (the small round ammunition drum on its left, and its feed into the receiver)
        m.lathe(c + side * 0.085 - f * 0.03 - up * 0.02, side, [(0.0, 0.09), (0.01, 0.1), (0.07, 0.1), (0.08, 0.09)], "gunmetal", 16)
        m.box(c + side * 0.07 - f * 0.03 + up * 0.05, (0.08, 0.03, 0.05), "gunmetal", yaw=facing, pitch=lift)
    k_ = sum(1 for sk in m.sockets if sk["name"].startswith("aa.")) + 1
    m.socket(f"aa.{k_}", tip, f, gn, "the DShK's muzzle: flash and tracer start here")
    return pn, gn


def sov_masts(yard, Z0, tw):
    """Her two folding W/T masts (the historian, 2026-11-25), on her middle line at 0.38 and 0.60 of her length, each
    hinged on a tabernacle and raised to about 7 m over the water; the jumping wire runs over their heads. Housed, they lie
    along her casing on a crutch: the fore one forward toward her gun (`mast.fore`, plus folds it forward), the after one
    aft (`mast.aft`, plus folds it aft). Returns ([(part, the turn that houses it)], {part: its head})."""
    m, h = yard.m, yard.h
    fine = m.fine
    got, heads = [], {}
    for name, hx, long, axis, way in (("mast.fore", sov_x(0.38), 5.3, (0, 1, 0), 1.0), ("mast.aft", sov_x(0.6), 5.5, (0, -1, 0), -1.0)):
        hz = yard.deck(hx) + 0.22
        m.use(yard.half(hx))
        if fine:                                              # (the tabernacle: two cheeks on a foot plate, and the pin)
            m.box((hx, 0.0, yard.deck(hx) + 0.01), (0.5, 0.36, 0.04), "upper")
            for s_ in (-1.0, 1.0):
                m.box((hx, s_ * 0.11, hz - 0.1), (0.34, 0.04, 0.3), "upper")
            m.rod((hx, -0.15, hz), (hx, 0.15, hz), 0.035, "steel", sides=8)
        else:
            m.box((hx, 0.0, hz - 0.08), (0.36, 0.26, 0.34), "upper")
        xe = hx + way * long * 0.97
        fold = 90.0 - math.degrees(math.atan2(yard.deck(xe) + 0.16 - hz, long))
        pn = m.part(name, yard.half(hx), (hx, 0.0, hz), axis=axis, limits=[0.0, round(fold + 2.0, 1)], kind="turn",
                    note=f"a W/T mast on its hinge: 0 raised; plus houses it, {fold:.1f} lies it along the casing")
        m.use(pn)
        m.lathe((hx, 0.0, hz - 0.12), Z, [(0.0, 0.08), (long * 0.5, 0.065), (long, 0.038)], "upper", 10 if fine else 5)
        if fine:
            m.lathe((hx, 0.0, hz + long), Z, [(0.0, 0.05), (0.06, 0.05), (0.09, 0.02)], "steel", 8)
            m.rod((hx - 0.12, 0.0, hz + long - 0.05), (hx + 0.12, 0.0, hz + long - 0.05), 0.022, "steel", sides=5)     # (the cross-tree the wire rides on)
            for s_ in (-1.0, 1.0):                            # (its two shrouds' eyes)
                m.rod((hx, s_ * 0.03, hz + long * 0.8), (hx, s_ * 0.12, hz + long * 0.8), 0.015, "steel", sides=4)
        got.append((pn, round(fold, 1)))
        heads[pn] = Vector((hx, 0.0, hz + long - 0.02))
        m.use(yard.half(hx))
        if fine:                                              # (the crutch its head lies in when housed)
            cx_ = hx + way * (long - 0.45)
            cz_ = yard.deck(cx_)
            m.rod((cx_, 0.0, cz_), (cx_, 0.0, cz_ + 0.12), 0.03, "steel", sides=5)
            m.box((cx_, 0.0, cz_ + 0.12), (0.06, 0.22, 0.03), "steel")
    return got, heads


def sov_planes(yard):
    """Her planes (the historian, 2026-11-25): the fore pair at 0.07 of her length, hinged low on her bow's flanks 0.35 m
    over the water, each blade 1.9 m long and 1.4 m wide (the review of 2026-11-25), and housed folded up flat against them on the surface (`planes.bow.port`, `planes.bow.starboard`: plus
    swings each down and out, the angle returned rigs it out level; the pair tilts together on `planes.bow`); the after pair
    at 0.96, abaft her screws, level, 1.8 m out each side. Returns the angle that rigs a fore plane out."""
    m, h = yard.m, yard.h
    fine = m.fine
    px = sov_x(0.07)
    pz, span, chord = 0.35, 1.9, 1.4                           # (the review of 2026-11-25: at 1.35 m by 1.3 they read as toy fins)
    bow = m.part("planes.bow", yard.half(px), (px, 0, pz), axis=(0, -1, 0), limits=[-25, 25], kind="turn",
                 note="the fore planes, port and starboard together: plus turns their fore edges up (they work only rigged out: planes.bow.port, planes.bow.starboard)")
    rig = 80.0
    for hand, side_ in ((PORT, "port"), (STBD, "starboard")):
        p, n = h.side(px, pz, hand)
        q, _ = h.side(px, pz + span, hand)
        mid_z = pz + span * 0.5
        t_ = (h.side(px + 0.6, mid_z, hand)[0] - h.side(px - 0.6, mid_z, hand)[0]).normalized()     # (her skin's line along her there)
        hinge = p + n * 0.07                                              # (housed, its blade lies 1.5 cm off her skin)
        rise = (q - p).normalized()                                       # (housed: lying up her flank, as her skin leans)
        rise = (rise - t_ * rise.dot(t_)).normalized()
        rig = 90.0 + math.degrees(math.atan2(-hand * rise.y, rise.z))    # (from there down and out to level)
        m.use(yard.half(px))                                       # (the gland in her side)
        m.lathe((px, p.y - hand * 0.05, pz), (0, hand, 0), [(0.0, 0.18), (0.08, 0.18), (0.1, 0.14)], "upper", 16 if fine else 6)
        m.use(bow)                                                 # (the shaft, and the knuckle it ends in)
        m.rod((px, p.y - hand * 0.08, pz), hinge, 0.085, "steel", sides=12 if fine else 6)
        m.rod(hinge - t_ * 0.28, hinge + t_ * 0.28, 0.075, "steel", sides=12 if fine else 6)
        name = m.part(f"planes.bow.{side_}", bow, tuple(hinge), axis=tuple(-t_ * hand), limits=[0, 95], kind="turn",
                      note="a fore plane: housed folded up flat against her flank (0) on the surface; plus swings it down and out to dive (see the clips for the angle that rigs it out level)")
        m.use(name)
        out = rise
        root = hinge + out * 0.05
        if fine:
            fin(m, root, out, t_, span, chord, 0.11, "hull", tip=0.7, lead=0.55)
            m.rod(hinge + out * 0.02 - t_ * 0.5, hinge + out * 0.02 + t_ * 0.6, 0.045, "steel", sides=8)
        else:
            mid = hinge + out * (span * 0.5 + 0.05)
            m.box(mid + X * 0.1, (chord, 0.11, span), "hull")
    # the after pair (f 0.96), level, abaft the screws
    sx, sz, span, chord = sov_x(0.96), -1.9, 1.8, 1.3
    aft = m.part("planes.stern", yard.half(sx), (sx, 0, sz), axis=(0, -1, 0), limits=[-25, 25], kind="turn",
                 note="the after planes, port and starboard together: plus turns their fore edges up")
    m.use(aft)
    u = h.u_of(sx)
    for hand in (PORT, STBD):
        lo, hi = -1.0, 0.0
        for _ in range(24):
            w = (lo + hi) * 0.5
            if h.point(u, w, hand).z < sz:
                lo = w
            else:
                hi = w
        y0 = abs(h.point(u, (lo + hi) * 0.5, hand).y)
        if fine:
            fin(m, Vector((sx, hand * max(y0 - 0.15, 0.05), sz)), (0, hand, 0), X, span + 0.15, chord, 0.13, "antifoul", tip=0.78, lead=0.5)
        else:
            m.box((sx, hand * (y0 + span * 0.5 - 0.1), sz), (chord, span, 0.13), "antifoul")
    return round(rig, 1)


def sov_tubes(yard, below):
    """Her six 533 mm tubes, four in her bow (two each side of her stem, one over the other) and two in her stern, all
    inside her hull: nothing shows but each muzzle's shutter, an outline 0.75 by 0.9 m in her skin under water. Returns
    (bow, stern)."""
    m, h = yard.m, yard.h
    for where, x_, zs, n_ in (("bow", sov_x(0.035), (-1.0, -2.2), 4), ("stern", sov_x(0.97), (-1.5,), 2)):
        u = h.u_of(x_)
        for k in range(n_):
            hand = PORT if k % 2 == 0 else STBD
            zz = zs[k // 2]
            p, n = below(u, zz, hand)
            part = "fore" if where == "bow" else "aft"
            m.use(part)
            if m.fine:
                t = Z.cross(n).normalized()
                v = n.cross(t).normalized()
                if v.z < 0:
                    v = -v
                hw_, hh_ = (0.375, 0.45) if where == "bow" else (0.34, 0.42)
                ring = [p + n * 0.012 + t * (hw_ * math.cos(2 * math.pi * i / 20)) + v * (hh_ * math.sin(2 * math.pi * i / 20)) for i in range(21)]
                m.strip(ring, [n] * 21, 0.022, "seam", 0.0)
            m.socket(f"torpedo.{where}.{k + 1}", p + X * (1.0 if where == "bow" else -1.0), (1 if where == "bow" else -1, 0, 0), part,
                     "a torpedo leaves her " + where + " here, under water: only a track of bubbles shows")
    return 4, 2


def sov_stern(yard):
    """Under her stern: two three-bladed screws 1.4 m across at 0.93 of her length, 2.2 m under the water, on shafts in
    bossings with a bracket each; her single balanced rudder at 0.985, its head just under her counter."""
    m, h = yard.m, yard.h
    fine = m.fine
    xs, zs, r = sov_x(0.93), -2.2, 0.7
    for k, hand in enumerate((PORT, STBD)):
        y = hand * 1.15
        m.use("aft")
        m.rod((xs + 6.5, hand * 0.7, zs + 0.5), (xs + 0.65, y, zs), 0.28, "antifoul", rb=0.17, sides=10 if fine else 6)     # (the bossing)
        m.rod((xs + 0.7, y, zs), (xs + 0.16, y, zs), 0.09, "steel", sides=8)
        for to in ((xs + 1.3, hand * 0.55, zs + 1.0), (xs + 1.2, hand * 0.4, zs - 0.3)):                      # (the bracket's two legs)
            m.rod((xs + 0.85, y, zs), to, 0.075, "antifoul", sides=5)
        name = m.part(f"screw.{k + 1}", "aft", (xs, y, zs), axis=(1 if hand == PORT else -1, 0, 0), kind="spin",
                      note="a screw: turns while she is under way (outward-turning, about two turns a second at speed)")
        m.use(name)
        m.lathe((xs + 0.2, y, zs), -X, [(0.0, 0.16), (0.34, 0.13), (0.56, 0.035)], "brass", 10 if fine else 6)
        for b in range(3):
            ang = 2.0 * math.pi * b / 3.0 + 0.3 + k * 1.1
            along = Vector((0, math.cos(ang), math.sin(ang)))
            across = Vector((1, 0, 0)).cross(along)
            rings = []
            for sh, chord, twist in ((0.2, 0.28, 58.0), (0.47, 0.52, 40.0), (0.8, 0.46, 28.0), (1.0, 0.16, 22.0)):
                t = math.radians(twist) * (1 if hand == PORT else -1)
                flat = across * math.cos(t) + X * math.sin(t)
                upn = flat.cross(along)
                mid = Vector((xs, y, zs)) + along * r * sh
                rings.append([mid + flat * (math.cos(2 * math.pi * j / 6) * chord * r * 0.5) + upn * (math.sin(2 * math.pi * j / 6) * 0.035 * r) for j in range(6)])
            m.skin(rings, "brass", (True, True))
        m.socket(f"wash.{k + 1}", (xs - 1.0, y, 0.0), (-1, 0, 0), "ship", "over a screw: the churned water rises here")
    # the rudder: balanced, its stock at 0.985 of her length, from just under her counter to 3 m under the water
    xl = sov_x(0.985)
    name = m.part("rudder", "aft", (xl, 0.0, 0.2), axis=(0, 0, -1), limits=[-35, 35], kind="turn", note="the rudder: plus is helm to starboard")
    m.use(name)
    plan = [(xl + 0.42, 0.0), (xl + 0.2, 0.12), (xl - 0.35, 0.13), (xl - 1.05, 0.025), (xl - 1.05, -0.025), (xl - 0.35, -0.13), (xl + 0.2, -0.12)]
    m.prism(plan, -3.0, -0.05, "antifoul", bottom=True, smooth=False)
    m.rod((xl, 0.0, -0.1), (xl, 0.0, 0.35), 0.08, "steel", sides=8)
    m.use("aft")
    m.rod((xl, 0.0, -2.95), (xs - 0.4, 0.0, -2.95), 0.065, "antifoul", sides=6)       # (the heel bar under the screws, from her keel to the rudder's foot)
    m.rod((xs - 0.4, 0.0, -2.95), (xs + 2.5, 0.0, -2.4), 0.065, "antifoul", sides=6)


def sov_bow(yard):
    """Her stem head (the historian, 2026-11-25): no net cutter; the jumping wire's fitting, a short raked post on the
    knife edge of her casing with its shackle, a stem bar down her stem to the water. Returns the wire's end."""
    m, h = yard.m, yard.h
    fine = m.fine
    xs = sov_x(0.012)
    zs = yard.deck(xs) - 0.05
    m.use("fore")
    base = Vector((xs, 0.0, zs))
    top = Vector((xs - 0.16, 0.0, zs + 0.78))
    m.rod(base, top, 0.06, "upper", rb=0.04, sides=8 if fine else 4)
    m.box((xs - 0.25, 0.0, zs + 0.03), (0.7, 0.1, 0.08), "upper", pitch=-4.0)               # (its foot along the casing's edge)
    if fine:
        m.rod(top + Vector((-0.05, 0, -0.04)), top + Vector((0.06, 0, 0.06)), 0.035, "steel", sides=6)       # (the wire's shackle)
        # the stem bar: a narrow band of steel down the knife edge of her stem
        pts_, nrm_ = [], []
        for k in range(9):
            z_ = 2.6 - 2.5 * k / 8.0
            x_ = _pchip(h.stem, z_)
            pts_.append(Vector((x_, 0.0, z_)))
            d_ = (_pchip(h.stem, z_ + 0.05) - _pchip(h.stem, z_ - 0.05)) / 0.1
            nrm_.append(Vector((1.0, 0.0, -d_)).normalized())
        m.strip(pts_, nrm_, 0.03, "steel", 0.008)
    return top + Vector((0.0, 0.0, 0.03))


def sov_deck(yard, crown, tw, anchor, gx):
    """What stands on her casing (the historian, 2026-11-25): the inclined torpedo loading hatch at 0.20 of her length and a
    round access hatch abaft it, the ready-use hatch for the gun's rounds at 0.33, the after loading hatch and its round
    hatch; the diesels' air grilles on her casing's sides at 0.56-0.62; a pair of small bollards and a fairlead at the stem
    head; her anchor housed in its pocket to starboard at about 0.09, its hawse on deck; a guard rail 1 m high only abreast
    her gun; the sockets of the stanchions of her harbour rails along both edges."""
    m, h = yard.m, yard.h
    fine = m.fine

    def hatch_long(x, y, long, wide, tilt):
        m_ = yard.on(x)
        z = crown(x)
        m_.box((x, y, z + 0.06), (long + 0.14, wide + 0.14, 0.12), "upper", pitch=tilt)
        m_.box((x, y, z + 0.13), (long, wide, 0.04), "deck", pitch=tilt)
        if fine:
            for s_ in (-0.28, 0.28):
                m_.rod((x - long * 0.5 - 0.02, y + s_, z + 0.12), (x - long * 0.5 + 0.12, y + s_, z + 0.12), 0.03, "steel", sides=6)
            m_.box((x + long * 0.35, y, z + 0.16), (0.04, 0.22, 0.04), "steel")

    def hatch_round(x, y, r=0.4):
        m_ = yard.on(x)
        z = crown(x)
        m_.lathe((x, y, z - 0.02), Z, [(0.0, r), (0.14, r), (0.17, r - 0.06)], "upper", 16 if fine else 6)
        if fine:
            m_.lathe((x, y, z + 0.13), Z, [(0.0, 0.03), (0.06, 0.03), (0.06, 0.12), (0.09, 0.12)], "steel", 10)
    hatch_long(sov_x(0.2), 0.0, 1.7, 0.8, 9.0)
    hatch_round(sov_x(0.2) - 1.6, 0.0)
    hatch_long(sov_x(0.86), 0.0, 1.6, 0.8, -9.0)
    hatch_round(sov_x(0.86) + 1.5, 0.0)
    hatch_round(sov_x(0.33), 0.55, 0.32)                           # (the ready-use hatch for the gun's rounds, to port of the housed mast)
    if fine:
        # the diesels' air grilles on her casing's sides: two each side, each 2 m long and 0.4 m high, their bars upright
        for xg in (sov_x(0.574), sov_x(0.606)):
            for hand in (PORT, STBD):
                zg = yard.deck(xg) - 0.34
                p, n = h.side(xg, zg, hand)
                m.use(yard.half(xg))
                t_ = Z.cross(n).normalized()
                yaw_ = math.degrees(math.atan2(n.y, n.x)) + 90.0
                m.box(p + n * 0.01, (2.0, 0.02, 0.4), "black", yaw=yaw_)
                m.box(p + n * 0.03 + Z * 0.21, (2.08, 0.04, 0.04), "upper", yaw=yaw_)
                m.box(p + n * 0.03 - Z * 0.21, (2.08, 0.04, 0.04), "upper", yaw=yaw_)
                for k in range(15):
                    m.box(p + t_ * (-0.98 + k * 0.14) + n * 0.028, (0.04, 0.035, 0.4), "upper", yaw=yaw_)
    # the small bollards and the fairlead at her stem head
    xb = sov_x(0.04)
    yard.bollards(xb, 0.0, yard.deck(xb), k=0.32, sides=12 if fine else 6, paint="deck")
    if fine:
        xf = sov_x(0.058)
        for hand in (PORT, STBD):
            e = h.side(xf, h.deck_z(xf), hand)[0]
            m.use("fore")
            m.box((xf, hand * (abs(e.y) - 0.1), yard.deck(xf) + 0.07), (0.32, 0.08, 0.14), "deck")
            m.box((xf, hand * (abs(e.y) - 0.1), yard.deck(xf) + 0.15), (0.32, 0.18, 0.03), "deck")
    # her anchor, housed in its pocket in her starboard bow (lined in her own paint, its back darker than her side so it
    # reads as a recess; the anchor's crown and flukes in it, its shank up into the hawse) and its hawse on deck
    ax_, az_ = anchor
    p, n = h.side(ax_, az_, STBD)
    m.use("fore")
    t_ = Z.cross(n).normalized()
    u_ = n.cross(t_)
    if u_.z < 0:
        u_ = -u_

    def flat(pts2, paint, lift):
        vs = [p + t_ * a_ + u_ * b_ + n * lift for a_, b_ in pts2]
        c_ = sum(vs, Vector()) / len(vs)
        k_ = len(vs)
        m.add(vs + [c_], [(i, (i + 1) % k_, k_) for i in range(k_)], paint, False, lambda q: n)

    def ring(a0, a1, r_out, r_in, paint, lift):
        k_ = 12
        outer = [(r_out[0] * math.cos(math.radians(a0 + (a1 - a0) * i / k_)), r_out[1] * math.sin(math.radians(a0 + (a1 - a0) * i / k_))) for i in range(k_ + 1)]
        inner = [(r_in[0] * math.cos(math.radians(a0 + (a1 - a0) * i / k_)), r_in[1] * math.sin(math.radians(a0 + (a1 - a0) * i / k_))) for i in range(k_ + 1)]
        vs = [p + t_ * a_ + u_ * b_ + n * lift for a_, b_ in outer + inner]
        m.add(vs, [(i, i + 1, k_ + 2 + i, k_ + 1 + i) for i in range(k_)], paint, False, lambda q: n)
    if fine:
        # (a stockless anchor: its shank plumb, its crown low, its two flukes close along the shank with their tips up)
        flat([(0.34 * math.cos(math.radians(d)), 0.31 * math.sin(math.radians(d))) for d in range(0, 360, 15)], "pocket", 0.012)
        ring(0.0, 180.0, (0.41, 0.37), (0.34, 0.31), "black", 0.012)
        ring(180.0, 360.0, (0.41, 0.37), (0.34, 0.31), "hull.side" if p.z > SovHull.BOOT + (h.deck_z(ax_) - SovHull.BOOT) * SovHull.SH_SHARE else "hull", 0.012)
        flat([(-0.04, -0.14), (0.04, -0.14), (0.04, 0.26), (-0.04, 0.26)], "steel", 0.03)
        flat([(-0.12, -0.25), (0.12, -0.25), (0.14, -0.15), (-0.14, -0.15)], "steel", 0.03)
        for s_ in (-1.0, 1.0):
            flat([(s_ * 0.07, -0.16), (s_ * 0.15, -0.25), (s_ * 0.21, 0.03), (s_ * 0.16, 0.07)][::int(s_)], "steel", 0.032)
        flat([(-0.065, 0.21), (0.065, 0.21), (0.065, 0.27), (-0.065, 0.27)], "steel", 0.034)
        hx_ = ax_ - 0.35
        hy = -(h.half_at(hx_) - 0.38)
        m.disc((hx_, hy, yard.deck(hx_) + 0.03), Z, 0.14, "black", 10)
        m.lathe((hx_, hy, yard.deck(hx_) - 0.01), Z, [(0.0, 0.19), (0.05, 0.19), (0.06, 0.15)], "steel", 12, caps=(False, False))
    else:
        slot(m, p, n, 0.82, 0.74, lift=0.012)
    yard.rust_at.append((p.x, p.y, p.z - 0.3, 1.5))
    # the guard rail abreast her gun, 1 m high, on both edges of the casing
    yard.rails(gx - 1.7, gx + 1.7, inset=0.12, every=0.85, high=1.0)
    # the sockets of her harbour rails' stanchions along both edges: flush rings in her deck's paint
    if fine:
        x = sov_x(0.25)
        while x > sov_x(0.72):
            if not (tw["x1"] - 0.6 < x < tw["x0"] + 0.6) and not abs(x - gx) < 2.0:
                for hand in (PORT, STBD):
                    e = h.side(x, h.deck_z(x), hand)[0]
                    yy = hand * (abs(e.y) - 0.16)
                    m.use(yard.half(x))
                    m.lathe((x, yy, yard.deck(x) - 0.01), Z, [(0.0, 0.045), (0.022, 0.045), (0.026, 0.03)], "deck", 8)
            x -= 1.6


FRA_L = 92.3
# her pennant number, white block letters 0.9 m high high on each side of her tower: the navy's plain marking of the period,
# a Q and her number (painted out in many boats from September 1939: her coats by the month). Our own drawing of the
# letters: (strokes, width)
FRA_CODE = "Q 170"
FRA_GLYPHS = {
    "Q": ([[(0.33 + 0.33 * math.cos(math.radians(d)), 0.5 + 0.5 * math.sin(math.radians(d))) for d in range(-90, 271, 15)],
           [(0.42, 0.24), (0.72, -0.05)]], 0.68),
    " ": ([], 0.22),
    "1": ([[(0.1, 0.78), (0.3, 1.0), (0.3, 0.0)]], 0.42),
    "7": ([[(0.0, 1.0), (0.56, 1.0), (0.2, 0.0)]], 0.58),
    "0": ([[(0.29 + 0.29 * math.cos(math.radians(d)), 0.5 + 0.5 * math.sin(math.radians(d))) for d in range(-90, 271, 15)]], 0.58),
    # (the late boat's number, "Q 168": our own drawing too)
    "6": ([[(0.29 + 0.29 * math.cos(math.radians(d)), 0.3 + 0.3 * math.sin(math.radians(d))) for d in range(-180, 181, 15)],
           [(0.0, 0.3), (0.03, 0.6), (0.13, 0.84), (0.3, 0.97), (0.5, 1.0)]], 0.58),
    "8": ([[(0.29 + 0.24 * math.cos(math.radians(d)), 0.77 + 0.23 * math.sin(math.radians(d))) for d in range(-90, 271, 15)],
           [(0.29 + 0.29 * math.cos(math.radians(d)), 0.27 + 0.27 * math.sin(math.radians(d))) for d in range(90, 451, 15)]], 0.58),
}
# where her two trainable tube mounts stand in her casing (the historian, 2026-11-25): the forward triple at 0.50-0.54 of her
# length, the after one (two 550 mm inboard, two 400 mm outboard) at 0.74-0.79; each tube's (offset across her, radius, length).
# (The review of 2026-11-25: with the outer tubes 0.8 m inside her side they sat in full shadow under her deck and the windows read
# as black slabs; the tubes stand wider, the outer ones 0.3-0.55 m inside her side, where the light through the opening reaches)
FRA_MOUNTS = (("tubes.1", 0.52, ((-0.85, 0.275, 6.6), (0.0, 0.275, 6.6), (0.85, 0.275, 6.6))),
              ("tubes.2", 0.765, ((-1.05, 0.2, 5.2), (-0.37, 0.275, 6.6), (0.37, 0.275, 6.6), (1.05, 0.2, 5.2))))


def fra_reach(tubes):
    """How far from its pivot anything of a mount reaches as it trains (its tubes' muzzle rings), and how far fore and aft of
    the pivot her casing's side must be open so that no tube passes through her plating anywhere in its 100 degrees of train
    either way (her side stands 1.42 m out at least, over the height of the tubes, along the opening)."""
    r_max = max(math.hypot(long * 0.5 + 0.003, abs(off) + r + 0.03) for off, r, long in tubes)
    return r_max, math.sqrt(max(r_max * r_max - 1.42 ** 2, 0.0)) + 0.07


def fra_x(f):
    """Metres forward of her middle at the share `f` of her length from her stem head."""
    return FRA_L * 0.5 - FRA_L * f


class FraHull(SovHull):
    """The hull of the French 1,500-ton ocean boat, the Redoutable class (the historian, 2026-11-25): 92.3 m by 8.1 over her
    saddle tanks, the pressure hull about 5 m across. A narrow casing 2.6 m wide (3.4 m over her two trainable tube mounts,
    where it bulges, and 2.8 m round her gun) stands on saddle tanks that run from 0.15 to 0.8 of her length and blend into
    a broad round side; built as `SovHull` is. Her casing is 2.0 m over the water amidships, rises steadily from 0.3 of her
    length to 3.2 m at her stem head and falls to 1.3 m at her stern. Her stem is sharp and nearly upright, raked about 10
    degrees at its top, with a slight knuckle forward at the waterline and no net cutter; under water it curves back into
    her forefoot. Her tail is low and pointed, nearly awash."""

    ZH = 3.35
    HEAD = 3.2
    BOOT = 0.35
    SH0 = 0.45
    SH_SHARE = 0.4
    STEM = ((-4.2, 38.3), (-3.6, 40.5), (-2.9, 42.35), (-2.1, 43.7), (-1.3, 44.62), (-0.6, 45.2), (-0.15, 45.52), (0.15, 45.63), (0.5, 45.61), (1.0, 45.69),
            (2.0, 45.89), (3.2, 46.1), (3.45, 46.15))
    HC = {0: ((0.0, 0.16), (0.03, 0.4), (0.07, 0.76), (0.12, 1.04), (0.2, 1.25), (0.25, 1.3), (0.27, 1.4), (0.29, 1.4), (0.31, 1.3), (0.47, 1.3),
              (0.49, 1.42), (0.505, 1.7), (0.535, 1.7), (0.55, 1.42), (0.57, 1.3), (0.72, 1.3), (0.735, 1.42), (0.75, 1.7), (0.78, 1.7), (0.795, 1.42),
              (0.81, 1.27), (0.87, 1.0), (0.93, 0.66), (0.97, 0.38), (1.0, 0.13))}
    HW = {0: ((0.0, 0.3), (0.03, 0.58), (0.07, 0.98), (0.12, 1.34), (0.2, 1.62), (0.3, 1.7), (0.7, 1.7), (0.8, 1.55), (0.87, 1.28), (0.93, 0.95), (0.97, 0.64),
              (1.0, 0.4))}
    HP = ((0.0, 0.3), (0.05, 0.8), (0.1, 1.4), (0.16, 2.0), (0.24, 2.45), (0.3, 2.5), (0.7, 2.5), (0.8, 2.2), (0.87, 1.7), (0.93, 1.15), (0.97, 0.72), (1.0, 0.45))
    KEEL = ((0.0, 2.9), (0.05, 3.6), (0.12, 4.2), (0.25, 4.5), (0.72, 4.5), (0.82, 4.1), (0.9, 3.4), (0.95, 2.8), (1.0, 2.2))

    def __init__(self, **kw):
        super().__init__(**kw)
        # (her frames crowd toward her tail as the T boat's do toward her bow (the review of 2026-11-25: her low pointed tail ended
        #  in a few large flat planes, a bevel at its tip): every 0.25-0.4 m over its last 6 m and a few centimetres at its very
        #  tip, so that its round in plan is drawn round; and toward her stem as the Soviet boat's)
        n = 3000
        xs = [self.x_aft + self.Lwl * i / n for i in range(n + 1)]
        wt = [1.0 + 2.4 * math.exp(-((self.x_stem - x) / 2.4) ** 2) + 0.5 * math.exp(-((self.x_stem - x) / 10.0) ** 2)
              + 1.4 * math.exp(-((x - self.x_aft) / 7.5) ** 2) + 2.0 * math.exp(-((x - self.x_aft) / 1.6) ** 2) + 4.0 * math.exp(-((x - self.x_aft) / 0.3) ** 2)
              for x in xs]
        cum = [0.0]
        for i in range(n):
            cum.append(cum[-1] + 0.5 * (wt[i] + wt[i + 1]))
        self._xs, self._us = xs, [-1.0 + 2.0 * c_ / cum[-1] for c_ in cum]
        # (her seams along her sides: one along the crease where her tanks' tops meet her casing's foot, one along her casing
        #  under its lower row of holes; cut where her mounts' windows are, `fra_windows`)
        self.seams = ((0.505, self.u_of(-28.0), self.u_of(31.5)), (0.65, self.u_of(-38.5), self.u_of(40.5)))

    def _tail(self, ds, z):
        """Her tail in plan: round at its tip (about 0.3 m at her waterline), not a knife edge; under water it closes over three
        metres as the T boat's."""
        b = smooth((z + 0.3) / 0.9)
        rs, e = lerp(3.0, 0.7, b), lerp(0.8, 0.5, b)
        q = min(max(ds, 0.0) / rs, 1.0)
        return (1.0 - (1.0 - q) ** 2) ** e

    def point(self, u, where, hand=PORT):
        """As `TBoatHull.point`; over her last six metres her casing's side rounds over into her deck's edge (the review of
        2026-11-25 found a hard crease there at her tail), on her side's top four rows, so that no two faces there meet at
        more than about 35 degrees and her skin is smooth-shaded across it."""
        p = super().point(u, where, hand)
        if where <= 0.0:
            return p
        xu = self.frame_x(u)
        k = 1.0 - smooth((xu - self.x_aft - 1.5) / 5.0)
        if k <= 0.0:
            return p
        zd = self.deck_z(xu + self.lean(u))
        r = 0.22 * max(zd - self.BOOT, 0.3)
        d = zd - p.z
        if d >= r:
            return p
        top = abs(super().point(u, 1.0, hand).y)
        inset = (r - math.sqrt(max(r * r - (r - d) ** 2, 0.0))) * k * min(1.0, 0.45 * top / r)
        return Vector((p.x, hand * max(abs(p.y) - inset, 0.03), p.z))

    def deck_z(self, x):
        f = (self.L * 0.5 - x) / self.L
        if f < 0.3:
            return self.D + (self.HEAD - self.D) * ((0.3 - max(f, 0.0)) / 0.3) ** 1.6
        return self.D - 0.7 * smooth((f - 0.6) / 0.4)

    def keel(self, u):
        xu = self.frame_x(u)
        return min(_pchip(self.KEEL, self._f(xu)), 2.6 + 1.9 * smooth((self.x_stem - xu) / 9.0))

    def _saddle(self, f):
        return smooth((f - 0.15) / 0.15) * (1.0 - smooth((f - 0.65) / 0.15))


def fra_tower(yard, Z0, marks, rng, code=FRA_CODE, late=False):
    """Her conning tower (the historian, 2026-11-25), the class's mark: from 0.355 to 0.47 of her length, 10.6 m at its
    foot, 2.2 m across there and 1.9 m at the bridge's top, flat-sided with a little tumble-home; its nose well rounded and
    rather pointed, sloping back 15 degrees. The open bridge in its forward half, a cockpit 5.5 m long inside a screen whose
    top stands 3.4 m over the casing, its lip turned out round the front as a wind deflector; in its after half the
    periscope fairing, 3.2 m long and 1.2 m across at its foot, tapering, its front sloping and its back near upright, its
    top 5.6 m over the casing, so that the profile reads as two steps; the two periscope heads and the after telescopic mast
    on its top, the forward mast at the bridge's front. Abaft the fairing a step down to the small round platform of the
    twin 13.2 mm (`fra_hotchkiss`), bulwarked. Plated and riveted, a row of flooding holes along its foot, a navigation
    light in a box on each side of the bridge, the tricolour panels of 1940-42 on each side and her pennant number high
    over them (`code.blue`, `code.white`, `code.red`; `code.over.*`, the number where it lies over a stripe: her coats by
    the month). Returns what the rest of her is hung from (a dict).
    `late`: as refitted in America in 1943 (the review of 2026-11-25, `Submarine_FRA_1943`): her bridge's screen cut down to 2.8 m
    over the casing, her periscope fairing cut back to two slim standards braced together, no masts and no jumping wire, the SJ
    surface-search radar's bedspring on a mast at the bridge's after end (`radar.1`, turning) and the SD air-search pole over it
    (`radar.2`); a low coaming round the after platform, its gun given by `submarine`; no panels, her number small and light."""
    m, h = yard.m, yard.h
    fine = m.fine
    stains, pale, dark = marks
    key = lambda v: (round(v.x, 3), round(v.y, 3), round(v.z, 3))
    X0, X1 = fra_x(0.355), fra_x(0.47)                         # (13.38, 2.77)
    HB, HT = 1.1, 0.95                                         # (its half breadth at its foot and at the bridge's top)
    LN = 2.1                                                   # (its nose's length)
    XS = X0 - LN                                               # (where its flat sides end and its nose begins)
    XM = 4.1                                                   # (the main tower's after face; the fairing's back stands on it)
    TOP = Z0 + (2.8 if late else 3.4)
    FLOOR = TOP - 1.15
    PLAT, PB = (Z0 + 1.45, Z0 + 1.95) if late else (Z0 + 2.0, Z0 + 2.95)       # (the after platform's floor and the top of its bulwark)
    STOP = Z0 + 5.6                                            # (the fairing's top)
    RAKE = math.tan(math.radians(15.0))
    FLAT_N = math.atan((HB - HT) / (TOP - Z0))                 # (how far her flat sides lean in)
    W_ACROSS = (1.0, 0.72, 0.38, 0.0, -0.38, -0.72, -1.0)       # (a weep's seven lines across, and what each carries of its core)
    W_CARRY = {1.0: 0.0, 0.72: 0.45, 0.38: 0.85, 0.0: 1.0}
    WC = (0.62, 0.45) if late else (0.42, 0.08)                # (a weep's rust and darkening at its core: on her dark grey of 1943 a brown
    #  darker than the paint needs more darkening, or rust alone reads lighter and redder than the grey)

    def lean_of(x):
        return smooth((x - (XS - 0.3)) / (LN + 0.3))

    def sc(z):                                                 # (its sides come in as they rise: a share of the foot's breadth)
        return 1.0 - (1.0 - HT / HB) * min(max((z - Z0) / (TOP - Z0), 0.0), 1.0)

    def at(q, z):
        return Vector((q.x - RAKE * (z - Z0) * lean_of(q.x), q.y * sc(z), z))

    def flat_n(hand):                                          # (the way her flat side faces)
        return Vector((0.0, hand * math.cos(FLAT_N), math.sin(FLAT_N)))

    def wall(x, z, hand, half=HB):                             # (a point on a flat side of hers)
        return Vector((x, hand * half * sc(z), z))

    # ---- the main tower: its plan, the after face square but for a small round at each corner
    rc = 0.1
    plan = [(XM + rc + rc * math.cos(math.radians(d)), HB - rc + rc * math.sin(math.radians(d))) for d in (180, 135)]
    n_side = 26 if fine else 3
    for i in range(n_side + 1):
        plan.append((XM + rc + (XS - XM - rc) * i / n_side, HB))
    steps = 32 if fine else 6
    for i in range(1, steps):
        a = math.pi * 0.5 - math.pi * i / steps
        s_ = math.sin(a)
        plan.append((XS + LN * math.cos(a), HB * math.copysign(abs(s_) ** 0.9, s_)))
    plan += [(px, -py) for px, py in reversed(plan[2:2 + n_side + 1])]
    plan += [(XM + rc + rc * math.cos(math.radians(d)), -(HB - rc) + rc * math.sin(math.radians(d))) for d in (225, 180)]
    pts, outs, _ = _kd_outward_closed(plan)
    npl = len(pts)
    is_aft = [q.x < XM + 0.03 and abs(q.y) < HB - 0.05 for q in pts]
    m.use(yard.half(X0))
    shares = [0.0, 0.07, 0.17, 0.3, 0.44, 0.58, 0.72, 0.85, 0.95] if fine else [0.0, 0.5]
    rings = [[at(pts[i], Z0 + (TOP - 0.2 - Z0) * s / shares[-1]) for i in range(npl)] for s in shares]
    FOOT = (Z0 + (TOP - 0.2 - Z0) * 0.17 / 0.95, Z0 + (TOP - 0.2 - Z0) * 0.3 / 0.95)      # (its third and fourth rings, fine: `panel_foot`)
    rings.append([at(pts[i], TOP - 0.2) for i in range(npl)])
    # (the wind deflector: the lip turned out 0.12 m round her nose, 0.06 along the bridge's sides)
    lip = [0.0 if is_aft[i] else 0.06 + 0.06 * lean_of(pts[i].x) for i in range(npl)]
    rings.append([at(pts[i], TOP - 0.07) + outs[i] * lip[i] * 0.6 for i in range(npl)])
    rings.append([at(pts[i], TOP) + outs[i] * lip[i] for i in range(npl)])
    m.skin(rings, "upper", closed=True)
    t_out = rings[-1]
    t_in = [at(pts[i], TOP) - outs[i] * 0.06 for i in range(npl)]
    f_in = [at(pts[i], FLOOR) - outs[i] * 0.06 for i in range(npl)]
    m.add(t_out + t_in, [(i, (i + 1) % npl, npl + (i + 1) % npl, npl + i) for i in range(npl)], "upper", False, lambda q: Z)
    m.skin([f_in, t_in], "upper", closed=True, inside=True)
    c_ = sum(f_in, Vector()) / npl
    m.add(f_in + [c_], [(i, (i + 1) % npl, npl) for i in range(npl)], "bridge", False, lambda q: Z)

    # ---- the after platform: a step down and a little narrower, its plan a round end behind the main tower's after face
    hs = HB - 0.06
    PA = X1 + hs * 0.96                                        # (where its round end begins)
    nq = 16 if fine else 3
    half_plan = [(XM + 0.25, hs), (XM, hs), (PA, hs)] + [(PA + (X1 - PA) * math.sin(math.pi * 0.5 * i / nq), hs * math.cos(math.pi * 0.5 * i / nq)) for i in range(1, nq)]
    splan = half_plan + [(X1, 0.0)] + [(px, -py) for px, py in reversed(half_plan)]
    sp, so, _ = _kd_outward_closed(splan)
    nsp = len(sp)
    inside_main = [q.x > XM - 0.02 for q in sp]
    m.use(yard.half(PA))
    srings = [[at(q, z_) for q in sp] for z_ in ((sorted(z2 for z2 in {Z0, Z0 + 0.5, Z0 + 1.1, PLAT + 0.4} if z2 < PB - 0.3) + [PB - 0.2]) if fine else (Z0, PB - 0.2))]
    slip = [0.0 if inside_main[i] else 0.06 for i in range(nsp)]
    srings.append([at(sp[i], PB - 0.06) + so[i] * slip[i] * 0.6 for i in range(nsp)])
    srings.append([at(sp[i], PB) + so[i] * slip[i] for i in range(nsp)])
    m.skin(srings, "upper", closed=True)
    s_in = [at(q, PB) - o * 0.05 for q, o in zip(sp, so)]
    s_fl = [at(q, PLAT) - o * 0.05 for q, o in zip(sp, so)]
    m.add(srings[-1] + s_in, [(i, (i + 1) % nsp, nsp + (i + 1) % nsp, nsp + i) for i in range(nsp)], "upper", False, lambda q: Z)
    m.skin([s_fl, s_in], "upper", closed=True, inside=True)
    sc_ = sum(s_fl, Vector()) / nsp
    m.add(s_fl + [sc_], [(i, (i + 1) % nsp, nsp) for i in range(nsp)], "bridge", False, lambda q: Z)

    # ---- the periscope fairing on the bridge's after half: a teardrop in plan, its front sloping back, its back near upright,
    #  tapering as it rises; its top a shallow dome with the periscopes' collars and the after mast's tube through it
    FA0, FA1 = 7.25, XM + 0.06

    def fair_ring(z):
        t = min(max((z - FLOOR) / (STOP - FLOOR), 0.0), 1.0)
        xf, xb = FA0 - (FA0 - 5.95) * t, FA1 + 0.08 * t
        hw = 0.6 - 0.17 * t
        lf = min(0.95, (xf - xb) * 0.55)
        rb = 0.12
        ring = []
        nn, ns_ = (14, 6) if fine else (5, 2)
        xs0 = xf - lf
        for i in range(nn + 1):                                # (its round front, port to starboard)
            a = math.pi * 0.5 - math.pi * i / nn
            ring.append(Vector((xs0 + lf * math.cos(a), hw * math.copysign(abs(math.sin(a)) ** 0.8, math.sin(a)), z)))
        for i in range(1, ns_ + 1):                             # (aft along its starboard side)
            ring.append(Vector((xs0 - (xs0 - xb - rb) * i / ns_, -hw, z)))
        for d in (240, 210, 180):                              # (round its starboard after corner)
            ring.append(Vector((xb + rb + rb * math.cos(math.radians(d)), -hw + rb + rb * math.sin(math.radians(d)), z)))
        for d in (180, 150, 120):                              # (across its back and round its port after corner)
            ring.append(Vector((xb + rb + rb * math.cos(math.radians(d)), hw - rb + rb * math.sin(math.radians(d)), z)))
        for i in range(ns_, 0, -1):                            # (and forward along its port side)
            ring.append(Vector((xs0 - (xs0 - xb - rb) * i / ns_, hw, z)))
        return ring
    m.use(yard.half(FA0))
    frings = []
    if late:                                                   # (the refit of 1943: the fairing cut back to two slim standards, braced)
        for px_, r_ in ((5.45, 0.17), (4.85, 0.21)):
            m.lathe((px_, 0, FLOOR - 0.02), Z, [(0.0, r_ + 0.06), (0.06, r_ + 0.06), (0.1, r_), (STOP - FLOOR - 0.04, r_ * 0.92)], "upper", 16 if fine else 6)
        for z_w in ((TOP + 0.5, TOP + 1.6) if fine else ()):
            m.box((5.15, 0.0, z_w), (0.42, 0.06, 0.32), "upper")
        m.box((4.62, 0.0, TOP + 0.35), (0.3, 0.06, 0.5), "upper")
        if fine:
            for s_ in (-1.0, 1.0):                             # (stays from the standards down to the bridge's sides)
                m.rod((5.15, s_ * 0.12, TOP + 1.2), (5.6, s_ * (HT - 0.12), TOP - 0.05), 0.03, "upper", sides=6)
    if not late:
        fz = [FLOOR - 0.02, TOP - 0.3, TOP + 0.3, TOP + 0.9, TOP + 1.5, STOP - 0.12, STOP - 0.04] if fine else [FLOOR - 0.02, STOP - 0.04]
        frings = [fair_ring(z_) for z_ in fz]
        top_ring = [Vector((q.x, q.y, STOP)) for q in fair_ring(STOP)]
        mid_ = sum(top_ring, Vector()) / len(top_ring)
        frings.append([mid_.lerp(q, 0.94) for q in top_ring])
        m.skin(frings, "upper", caps=(False, False), closed=True)
        dome = mid_ + Z * 0.05
        nf_ = len(frings[-1])
        m.add(frings[-1] + [dome], [(i, (i + 1) % nf_, nf_) for i in range(nf_)], "roof", True, lambda q: Z)
    if fine and not late:                                      # (its own seams: one round it, uprights up its sides)
        for z_ in (TOP + 0.6, TOP + 1.45):
            ring_ = fair_ring(z_)
            o_ = [Vector((q.x - mid_.x, q.y, 0.0)).normalized() for q in ring_]
            m.strip([q + o * 0.004 for q, o in zip(ring_, o_)] + [ring_[0] + o_[0] * 0.004], o_ + [o_[0]], 0.009, "seam", 0.004)

    # ---- the foot of the whole tower, curving out into the casing (dirty, a little darker than the wall, no salt)
    foot_plan = [(px, py) for px, py in half_plan[::-1] if px < XM - 0.03] + [(XM - 0.02, hs), (XM, HB)] + [(px, py) for px, py in plan if py > 0 and px > XM + 0.05]
    port_run = [q for q in foot_plan if q[1] > 0]
    port_run.sort(key=lambda q: q[0])
    fp = [(X1, 0.0)] + port_run + [(X0, 0.0)] + [(px, -py) for px, py in reversed(port_run)]
    if fine:
        total, where = walk(fp)
        ring = [where(total * i / 240.0) for i in range(240)]
        first = len(m.verts)
        m.use(yard.half(XS))
        lines = [[at(q, Z0 + up_) + o * reach for q, o in ring] for reach, up_ in ((0.13, -0.03), (0.065, 0.02), (0.024, 0.085), (0.0, 0.21))]
        m.skin(lines, "upper", closed=True)
        fillet = list(m.verts[first:])
        for v in fillet:
            stains[key(v)], pale[key(v)] = 0.0, 0.0
            dark[key(v)] = 0.1 * min(1.0, max(0.0, 1.0 - (v.z - Z0) / 0.21)) * (0.8 + 0.2 * math.sin(v.x * 0.9 + v.y * 1.7))
    else:
        fillet = []

    # ---- the tricolour panel on each side (1940-42, `code.blue`, `code.white`, `code.red`): three upright stripes each 0.8 m
    #  wide, blue forward, from just over the row of holes along its foot to under its lip; and her pennant number over its
    #  upper part. Grids of points a hand's breadth apart lying on the wall (`Model.ON`), so that they take its weather as the
    #  wall does; in the coats without them they are painted in the wall's own grey and are gone. Her number lies wholly over
    #  the panel, each stroke cut where a stripe ends: what lies over a stripe is `code.over.red`, `.white` or `.blue`, her
    #  number's colour in the coats that show it and the stripe's own in the coat of the panels, so that the stripes' painter
    #  leaves no grey number on them (the first look: "Q 170" in grey over the tricolour)
    PX = (8.42, 10.97)
    SW = (PX[1] - PX[0]) / 3.0                                 # (each stripe 0.85 m wide)
    PZ = (Z0 + 0.52, TOP - 0.24)
    high, stroke = (0.42, 0.065) if late else (0.78, 0.12)    # (the refit of 1943: no panels, her number small)
    gap = 0.15 * high
    w_ = sum(FRA_GLYPHS[ch][1] for ch in code) * high + gap * (len(code) - 1)
    xc, zc = (PX[0] + PX[1]) * 0.5, TOP - (0.62 if late else 0.74)
    code_box = (xc - w_ * 0.5 - 0.08, xc + w_ * 0.5 + 0.08, zc - high * 0.5 - 0.1, zc + high * 0.5 + 0.1)
    bands_ = [("code", -1e9, PX[0])] + [(pa_, PX[0] + SW * k, PX[0] + SW * (k + 1)) for k, pa_ in enumerate(("code.over.red", "code.over.white", "code.over.blue"))] + \
        [("code", PX[1], 1e9)]
    if late:
        bands_ = [("code", -1e9, 1e9)]

    def clip_x(poly, xa, xb):                                  # (a polygon in (x, z) cut to the upright band from xa to xb)
        for lim, sgn in ((xa, 1.0), (xb, -1.0)):
            out = []
            for i in range(len(poly)):
                a_, b_ = poly[i], poly[(i + 1) % len(poly)]
                ka, kb = (a_.x - lim) * sgn >= 0.0, (b_.x - lim) * sgn >= 0.0
                if ka:
                    out.append(a_)
                if ka != kb:
                    out.append(a_.lerp(b_, (lim - a_.x) / (b_.x - a_.x)))
            poly = out
            if len(poly) < 3:
                return []
        return poly
    # (the review of 2026-11-25: the panels new-painted on a weathered wall. They weather as the wall does, by where they are, the
    #  number's strokes over them alike: the wall's fade (in `weather`), a salt run or two from the lip, a faint weep at reduced
    #  strength, and the grime of the foot along their lower edge, which shows on the white)
    # (the second review of 2026-11-25: still pristine from the battle camera, the white one flat tone. Now a dull white; along
    #  their foot the grime of the tower's foot, 0.2-0.3 darker over 0.35-0.45 m with an uneven top; a weep or two from the lip,
    #  brown, 0.08-0.12 m to either side, one over the white; a salt run or two on the red and the blue only (on the white it
    #  would not show); and the wall's fade over their upper half)
    pw_ = random.Random(6421)
    panel_runs = {}
    SW_ = (PX[1] - PX[0]) / 3.0
    for hand in (PORT, STBD):
        salt_ = []
        for k_s in sorted(pw_.sample((0, 2), pw_.choice((1, 2)))):            # (on the red, aft, or the blue, forward)
            salt_.append((PX[0] + SW_ * k_s + pw_.uniform(0.2, SW_ - 0.2), pw_.uniform(0.12, 0.17), pw_.uniform(0.8, 1.7), pw_.uniform(0.3, 0.45)))
        weep_ = [(PX[0] + SW_ * pw_.uniform(1.25, 1.75), pw_.uniform(0.1, 0.13), pw_.uniform(0.9, 1.5), pw_.uniform(0.55, 0.7))]
        if pw_.random() < 0.6:
            free_ = [x_ for x_ in (PX[0] + 0.2 + k * 0.1 for k in range(int((PX[1] - PX[0] - 0.4) / 0.1) + 1))
                     if all(abs(x_ - w[0]) > 0.6 for w in weep_) and all(abs(x_ - sr[0]) > sr[1] + 0.15 for sr in salt_)]
            if free_:
                weep_.append((pw_.choice(free_), pw_.uniform(0.09, 0.11), pw_.uniform(0.5, 1.0), pw_.uniform(0.5, 0.6)))
        panel_runs[hand] = (salt_, weep_, pw_.uniform(0.0, 6.3))

    def panel_foot(x_, z_, hand):
        """The grime of the tower's foot: 0.3 darker from the deck up to the wall's third ring, just over the panels' lower edge,
        and dying straight to nothing at its fourth, 0.44 m higher, all round the tower and so across the panels' foot. (The
        panels' grid is painted in the wall's grey in her other coats, and grime held to their width showed their outline there;
        and a band of another shape on their fine grid than the wall's rings can carry showed it as well: so it runs the tower's
        length, dies as the wall's rings carry it, and wanders only slowly along it, the wall's points being a quarter metre apart.)"""
        if late:
            return 0.0
        ph_ = panel_runs[hand][2]
        g_ = min(1.0, max(0.0, (FOOT[1] - z_) / (FOOT[1] - FOOT[0])))
        return (0.3 + 0.04 * math.sin(x_ * 3.1 + hand) + 0.015 * math.sin(x_ * 7.3 + ph_)) * g_

    def panel_weather(hand, x_, z_):
        salt_, weep_, ph_ = panel_runs[hand]
        pl_, st_, dk_ = 0.0, 0.0, 0.0
        zm_ = (PZ[0] + PZ[1]) * 0.5
        # (the wall's fade over their upper half; none at their very edges, so that in her other coats, where the panels' grid is
        #  painted grey, no paler oblong shows)
        pl_ = ((0.1 + 0.1 * (0.5 + 0.5 * math.sin(x_ * 2.1 + ph_) * math.sin(x_ * 5.3 + 1.0))) * smooth((z_ - zm_) / (0.6 * (PZ[1] - zm_)))
               * smooth((PZ[1] - z_) / 0.3) * smooth((x_ - PX[0]) / 0.35) * smooth((PX[1] - x_) / 0.35))
        for xs_, wd_, long_, peak_ in salt_:
            t_ = (PZ[1] - z_) / long_
            if 0.0 <= t_ <= 1.0:
                w_ = wd_ * (1.0 - 0.4 * t_)
                along_ = (0.5 + 0.5 * t_ / 0.25) if t_ <= 0.25 else max(0.0, 1.0 - (t_ - 0.25) / 0.75) ** 1.3
                pl_ = max(pl_, peak_ * along_ * (1.0 - smooth((abs(x_ - xs_) / w_ - 0.3) / 0.7)))
        for xw_, wd_, long_, rust_ in weep_:
            t_ = (PZ[1] - 0.03 - z_) / long_
            xo_ = x_ - xw_ - 0.02 * math.sin(z_ * 3.1 + ph_)
            if 0.0 <= t_ <= 1.0 and abs(xo_) < wd_:
                # (its core flat over half its width: on the panel's grid, 0.06 m apart, a narrower one came out a hairline)
                s_ = smooth(t_ / 0.2) * (1.0 - smooth((t_ - 0.6) / 0.4)) * (1.0 - smooth((abs(xo_) / (wd_ * (1.0 - 0.2 * t_)) - 0.5) / 0.5))
                st_, dk_ = max(st_, rust_ * s_ ** 1.6), max(dk_, 0.3 * s_)
        g_ = panel_foot(x_, z_, hand)
        dk_ = max(dk_, g_)
        st_ = max(st_, 0.3 * g_)          # (as the wall's: the tower's, in `weather`)
        return st_, dk_, pl_ * (1.0 - g_ / 0.3)

    def weather_panel(first_, hand):
        if late:
            return
        for v in m.verts[first_:]:
            st_, dk_, pl_ = panel_weather(hand, v.x, v.z)
            stains[key(v)], dark[key(v)], pale[key(v)] = st_, dk_, pl_
    if fine:
        m.use(yard.half(PX[0]))
        for hand in (PORT, STBD):
            o = flat_n(hand)
            for k, paint in enumerate(() if late else ("code.red", "code.white", "code.blue")):
                xa_, xb_ = PX[0] + SW * k, PX[0] + SW * (k + 1)
                nx_, nz_ = 14, int(math.ceil((PZ[1] - PZ[0]) / 0.075))      # (fine enough to carry a weep 0.08 m to either side)
                grid = [wall(xa_ + (xb_ - xa_) * i / nx_, PZ[0] + (PZ[1] - PZ[0]) * j / nz_, hand) + o * 0.0015 for j in range(nz_ + 1) for i in range(nx_ + 1)]
                first_g = len(m.verts)
                m.add(grid, [(j * (nx_ + 1) + i, j * (nx_ + 1) + i + 1, (j + 1) * (nx_ + 1) + i + 1, (j + 1) * (nx_ + 1) + i) for j in range(nz_) for i in range(nx_)],
                      m.on_paint(paint), False, lambda q, oo=o: oo)
                weather_panel(first_g, hand)
            start, way = (xc + w_ / 2, -1.0) if hand == PORT else (xc - w_ / 2, 1.0)
            a0 = 0.0
            for ch in code:
                strokes_, wd_ = FRA_GLYPHS[ch]
                for k_s, stroke_line in enumerate(strokes_):
                    pts_ = [Vector((start + way * (a0 + s * high), 0.0, zc + (t - 0.5) * high)) for s, t in stroke_line]
                    closed_ = (pts_[0] - pts_[-1]).length < 1e-6
                    # (split where it turns sharply, each leg squared off past the corner and a hair prouder than the one
                    #  before: a strip carried round a sharp corner twists on its inner side and shows a dark tick)
                    legs_, cur_ = [], [pts_[0]]
                    for j_ in range(1, len(pts_)):
                        cur_.append(pts_[j_])
                        if j_ < len(pts_) - 1:
                            d0_, d1_ = (pts_[j_] - pts_[j_ - 1]).normalized(), (pts_[j_ + 1] - pts_[j_]).normalized()
                            if d0_.dot(d1_) < math.cos(math.radians(40.0)):
                                legs_.append(cur_)
                                cur_ = [pts_[j_]]
                    legs_.append(cur_)
                    for k_l, leg_ in enumerate(legs_):
                        leg_ = list(leg_)
                        if not closed_:
                            leg_[0] = leg_[0] - (leg_[1] - leg_[0]).normalized() * stroke * 0.5
                            leg_[-1] = leg_[-1] + (leg_[-1] - leg_[-2]).normalized() * stroke * 0.5
                        fine_ = [leg_[0]]
                        for a_, b_ in zip(leg_, leg_[1:]):
                            k_ = max(1, int(math.ceil((b_ - a_).length / 0.04)))
                            fine_ += [a_.lerp(b_, j / k_) for j in range(1, k_ + 1)]
                        n_f = len(fine_)
                        lt_, rt_ = [], []
                        for j_, q in enumerate(fine_):
                            if closed_ and j_ in (0, n_f - 1):
                                al_ = fine_[1] - fine_[-2]
                            else:
                                al_ = fine_[min(j_ + 1, n_f - 1)] - fine_[max(j_ - 1, 0)]
                            pp_ = Vector((-al_.z, 0.0, al_.x)).normalized() * stroke * 0.5
                            lt_.append(q + pp_)
                            rt_.append(q - pp_)
                        lift_ = 0.0035 + 0.0006 * (3 * k_s + k_l)
                        # (each piece of the strip cut at the stripes' edges, upright as they are: what lies over a stripe in that
                        #  stripe's `code.over` paint, so that in the coat of the panels no corner of one pokes over the next)
                        for j_ in range(n_f - 1):
                            quad_ = [lt_[j_], lt_[j_ + 1], rt_[j_ + 1], rt_[j_]]
                            for pa_, xa_, xb_ in bands_:
                                poly_ = clip_x(quad_, xa_, xb_)
                                if len(poly_) >= 3:
                                    vs_ = [wall(q.x, q.z, hand) + o * lift_ for q in poly_]
                                    first_g = len(m.verts)
                                    m.add(vs_, [(0, i_, i_ + 1) for i_ in range(1, len(vs_) - 1)], m.on_paint(pa_), True, lambda q_, oo=o: oo)
                                    weather_panel(first_g, hand)
                a0 += wd_ * high + gap

    # ---- plating: belts round it and upright seams, riveted; none across the panels (painted over, their seams would cross
    #  the stripes in grey)
    def on_panel(q, z_):
        return not late and PX[0] - 0.05 < q.x < PX[1] + 0.05 and abs(q.y) > HB - 0.05 and PZ[0] - 0.05 < z_ < PZ[1] + 0.05

    def rivet(q, out, z_):
        side = Z.cross(out)
        c2 = at(q, z_) + out * 0.006
        m.add([c2 - side * 0.009, c2 - Z * 0.009, c2 + side * 0.009, c2 + Z * 0.009], [(0, 1, 2, 3)], "seam", False, lambda w, o_=out: o_)

    def plate(plan_, z0, z1, belts, every=2.0, pitch=0.2, open_=False):
        total, where = walk(plan_)
        if open_:                                              # (a wall that ends on another: no leg back across to its start)
            last_ = Vector((plan_[-1][0] - plan_[0][0], plan_[-1][1] - plan_[0][1], 0.0)).length
            total -= last_
        marks_, s_ = [], 0.0
        for i in range(len(plan_) - (1 if open_ else 0)):
            a_, b_ = Vector((plan_[i][0], plan_[i][1], 0.0)), Vector((plan_[(i + 1) % len(plan_)][0], plan_[(i + 1) % len(plan_)][1], 0.0))
            leg_ = (b_ - a_).length
            k_ = max(1, int(math.ceil(leg_ / 0.3)))
            marks_ += [s_ + leg_ * j / k_ for j in range(k_)]
            s_ += leg_
        ring_ = []
        for s_ in marks_ + [total]:
            q, o1 = where(s_)
            o2 = where(s_ + 1e-4)[1]
            if ring_ and (ring_[-1][0] - q).length < 1e-4:    # (a leg of no length: no second point there)
                continue
            ring_.append((q, (o1 + o2).normalized()))
        for z_ in belts:
            run = []
            for q, o in ring_ + [(None, None)]:
                if q is not None and not on_panel(q, z_):
                    run.append((at(q, z_), o))
                    continue
                if len(run) > 1:
                    m.strip([p_ for p_, _ in run], [o_ for _, o_ in run], 0.011, "seam", 0.006)
                run = []
            for i in range(int(total / pitch)):
                q, out = where(i * pitch)
                for dz in (0.045, -0.045):
                    if not on_panel(q, z_ + dz):
                        rivet(q, out, z_ + dz)
        n_ = int(total / every)
        for i in range(n_):
            q, out = where((i + 0.5) * total / n_)
            if lean_of(q.x) > 0.02 or (not late and PX[0] - 0.1 < q.x < PX[1] + 0.1):
                continue
            m.strip([at(q, z0) + out * 0.0, at(q, z1)], [out, out], 0.011, "seam", 0.006)
            side = Z.cross(out)
            z_ = z0 + pitch * 0.5
            while z_ < z1:
                if all(abs(z_ - b) > 0.07 for b in belts):
                    rivet(q + side * 0.045, out, z_)
                z_ += pitch
    if fine:
        m.use(yard.half(X0))
        plate(plan, Z0 + 0.23, TOP - 0.24, [Z0 + 1.15, FLOOR - 0.06])
        m.use(yard.half(PA))
        plate([(XM - 0.06, hs)] + [q for q in splan if q[0] < XM - 0.07] + [(XM - 0.06, -hs)], Z0 + 0.23, PB - 0.22, [Z0 + 1.15], open_=True)
        # (the review of 2026-11-25: her nose plain between its belts, where her flat sides were plated. Upright butts on its own
        #  facets' edges, staggered strake by strake, riveted beside them)
        m.use(yard.half(X0))
        nose_i = [i for i in range(npl) if lean_of(pts[i].x) > 0.05 and not is_aft[i]]
        bands_n = [(Z0 + 0.23, Z0 + 1.15), (Z0 + 1.15, FLOOR - 0.06), (FLOOR - 0.06, TOP - 0.24)]
        for k_b, (za_, zb_) in enumerate(bands_n):
            for i in nose_i:
                way_ = (i * 7 + k_b * 3) % 9
                if way_ not in (0, 4):
                    continue
                q, o_ = pts[i], outs[i]
                m.strip([at(q, za_ + 0.035) + o_ * 0.002, at(q, zb_ - 0.035) + o_ * 0.002], [o_, o_], 0.011, "seam", 0.004)
                side_ = Z.cross(o_).normalized()
                z_ = za_ + 0.1
                while z_ < zb_ - 0.06:
                    c2 = at(q, z_) + o_ * 0.006 + side_ * 0.045
                    m.add([c2 - side_ * 0.009, c2 - Z * 0.009, c2 + side_ * 0.009, c2 + Z * 0.009], [(0, 1, 2, 3)], "seam", False, lambda w, oo=o_: oo)
                    z_ += 0.2

    # ---- the fairing's plating (the review of 2026-11-25: a plain sleeve): upright butts in each strake between its belts, two or
    #  three a strake and staggered, rivet rows along belts and butts; rungs up its after face; a row of drain holes low on its
    #  sides; and its weather: salt runs from its top and the periscopes' glands, short rust weeps from the collars
    fair_bands = [(TOP + 0.02, TOP + 0.6), (TOP + 0.6, TOP + 1.45), (TOP + 1.45, STOP - 0.12)]
    nfr = len(fair_ring(TOP))

    def fair_at(u, z):                                         # (a point on the fairing by its share round the ring, and its facing)
        ring_ = fair_ring(z)
        k = int(u * nfr) % nfr
        f_ = u * nfr - int(u * nfr)
        q = ring_[k].lerp(ring_[(k + 1) % nfr], f_)
        mid2 = sum(ring_, Vector()) / nfr
        return q, Vector((q.x - mid2.x, q.y, 0.0)).normalized()
    if fine and not late:
        m.use(yard.half(FA0))
        for k_b, (za_, zb_) in enumerate(fair_bands):
            for u in ((0.12, 0.31, 0.74), (0.2, 0.62, 0.88), (0.08, 0.4, 0.81))[k_b]:
                pa_, oa_ = fair_at(u, za_ + 0.03)
                pb_, ob_ = fair_at(u, zb_ - 0.03)
                m.strip([pa_ + oa_ * 0.003, pb_ + ob_ * 0.003], [oa_, ob_], 0.01, "seam", 0.004)
                n_r = max(2, int((zb_ - za_) / 0.18))
                for j in range(n_r):
                    z_ = za_ + 0.08 + (zb_ - za_ - 0.16) * j / max(1, n_r - 1)
                    q, o_ = fair_at(u, z_)
                    sd_ = Z.cross(o_).normalized()
                    c2 = q + o_ * 0.005 + sd_ * 0.04
                    m.add([c2 - sd_ * 0.008, c2 - Z * 0.008, c2 + sd_ * 0.008, c2 + Z * 0.008], [(0, 1, 2, 3)], "seam", False, lambda w, oo=o_: oo)
        for z_b in (TOP + 0.6, TOP + 1.45):                    # (rivets along its belts)
            for j in range(48):
                q, o_ = fair_at((j + 0.5) / 48.0, z_b + 0.04)
                c2 = q + o_ * 0.005
                sd_ = Z.cross(o_).normalized()
                m.add([c2 - sd_ * 0.008, c2 - Z * 0.008, c2 + sd_ * 0.008, c2 + Z * 0.008], [(0, 1, 2, 3)], "seam", False, lambda w, oo=o_: oo)
        # (rungs up its after face, from the bridge's top to its own)
        z_ = TOP + 0.25
        while z_ < STOP - 0.2:
            xb_ = FA1 + 0.08 * min(max((z_ - FLOOR) / (STOP - FLOOR), 0.0), 1.0)
            m.rod((xb_ + 0.01, 0.17, z_), (xb_ - 0.09, 0.17, z_), 0.013, "steel", sides=5)
            m.rod((xb_ + 0.01, -0.17, z_), (xb_ - 0.09, -0.17, z_), 0.013, "steel", sides=5)
            m.rod((xb_ - 0.09, 0.18, z_), (xb_ - 0.09, -0.18, z_), 0.013, "steel", sides=5)
            z_ += 0.3
        # (drain holes low along its sides, just over the bridge's top)
        for hand in (PORT, STBD):
            for xh_ in (4.55, 4.95, 5.35, 5.75):
                t_h = (TOP + 0.16 - FLOOR) / (STOP - FLOOR)
                hw_ = 0.6 - 0.17 * t_h
                slot(m, Vector((xh_, hand * (hw_ + 0.004), TOP + 0.16)), Vector((0.0, hand, 0.0)), 0.12, 0.06, lift=0.006, paint="hole")

    def fair_run(x_, hand, z_top, long, wide, kind, peak):
        """A run down one of the fairing's flat sides: salt (`kind` "salt", palest a quarter of the way down) or a rust weep."""
        nst = max(7, int(long / 0.1) + 1)
        ts = [k / (nst - 1.0) for k in range(nst)]
        ph_ = rng.uniform(0.0, 6.3)
        lines = []
        for f_ in W_ACROSS:
            row_ = []
            for t_ in ts:
                z_ = z_top - long * t_
                hw_ = 0.6 - 0.17 * min(max((z_ - FLOOR) / (STOP - FLOOR), 0.0), 1.0)
                w_ = wide * ((1.0 - 0.5 * t_) if kind == "salt" else (0.4 + 0.6 * smooth(t_ / 0.3)))
                row_.append(Vector((x_ + f_ * w_ + 0.02 * math.sin(t_ * long * 3.1 + ph_), hand * (hw_ + 0.003), z_)))
            lines.append(row_)
        m.use(yard.half(x_))
        got = m.bands(lines, [Vector((0.0, hand, 0.05)).normalized()] * nst, "upper", 0.002)
        for j, f_ in enumerate(W_ACROSS):
            for k, t_ in enumerate(ts):
                v = got[j][k]
                if kind == "salt":
                    along_ = (0.5 + 0.5 * t_ / 0.25) if t_ <= 0.25 else max(0.0, 1.0 - (t_ - 0.25) / 0.75) ** 1.3
                    pale[key(v)] = max(pale.get(key(v), 0.0), peak * along_ * W_CARRY[abs(f_)] ** 1.3)
                else:
                    s_ = W_CARRY[abs(f_)] * smooth(t_ / 0.3) * (1.0 - smooth((t_ - 0.35) / 0.65))
                    stains[key(v)], dark[key(v)] = 0.36 * peak * s_ ** 1.2, 0.07 * peak * s_
    if fine and not late:
        fr_ = random.Random(6577)
        for hand in (PORT, STBD):
            spots_f = fr_.sample([4.45, 4.62, 4.8, 4.97], fr_.choice((2, 3)))
            for k_f, xf_ in enumerate(sorted(spots_f)):
                if k_f == 0 and hand == STBD or k_f == 1 and hand == PORT:
                    fair_run(xf_, hand, STOP - 0.14, fr_.uniform(0.2, 0.45), 0.045, "rust", fr_.uniform(0.75, 0.95))
                else:
                    fair_run(xf_, hand, STOP - 0.14, fr_.uniform(0.6, 1.7), fr_.uniform(0.07, 0.1), "salt", fr_.uniform(0.38, 0.5))

    # ---- the two periscopes, housed in the fairing, their heads just over its top; the after telescopic mast abaft them
    tops = []
    for i, (px, rp, collar) in enumerate(((5.45, 0.07, 0.2), (4.85, 0.1, 0.24))):
        m.use(yard.half(px))
        m.lathe((px, 0, STOP - 0.02), Z, [(0.0, collar), (0.12, collar), (0.16, collar * 0.75), (0.24, collar * 0.7)], "upper", 16 if fine else 6)
        if fine:
            m.lathe((px, 0, STOP + 0.24), Z, [(0.0, rp + 0.05), (0.06, rp + 0.045), (0.09, rp + 0.02)], "steel", 12)
        head = STOP + (0.42 if i == 0 else 0.34)
        pn = m.part(f"periscope.{i + 1}", yard.half(px), (px, 0, STOP + 0.3), slide=(0, 0, 1), slide_limits=[0.0, 3.5], kind="slide",
                    note="a periscope: slides up out of its fairing, 3.2 m when raised" + (" (the attack periscope, forward)" if i == 0 else " (the search periscope)"))
        m.use(pn)
        m.rod((px, 0, FLOOR), (px, 0, head), rp, "steel", sides=10 if fine else 6)
        if fine:
            if i == 0:
                m.lathe((px, 0, head), Z, [(0.0, rp), (0.08, rp * 0.72), (0.3, rp * 0.6), (0.35, rp * 0.28)], "steel", 10)
                m.disc((px + rp * 0.62, 0, head + 0.22), (1, 0, 0), rp * 0.4, "glass", 8)
            else:
                m.lathe((px, 0, head), Z, [(0.0, rp), (0.06, rp * 1.08), (0.3, rp * 1.08), (0.36, rp * 0.45)], "steel", 12)
                m.disc((px + rp * 1.1, 0, head + 0.19), (1, 0, 0), rp * 0.5, "glass", 8)
        else:
            m.box((px + 0.03, 0, head + 0.15), (0.2, 0.18, 0.3), "steel")
        m.socket(f"periscope.{i + 1}", (px, 0, head + 0.3), (0, 0, 1), pn, "the periscope's head: its feather of spray starts here when she runs just under")
        tops.append(head)

    # ---- her two telescopic W/T masts, raised: the forward one at the bridge's front, the after one on the fairing's top
    masts, heads = [], {}
    for name, mx, z_foot, z_head, down in (() if late else (("mast.fore", 12.05, FLOOR, Z0 + 6.0, 2.3), ("mast.aft", 4.33, STOP - 0.3, Z0 + 6.8, 1.05))):
        m.use(yard.half(mx))
        if fine:
            m.lathe((mx, 0, (FLOOR if name == "mast.fore" else STOP) - 0.02), Z, [(0.0, 0.13), (0.1, 0.13), (0.14, 0.09), (0.3, 0.085)], "upper", 12)
        pn = m.part(name, yard.half(mx), (mx, 0.0, z_head), slide=(0, 0, -1), slide_limits=[0.0, down], kind="slide",
                    note=f"a telescopic W/T mast: 0 raised; plus lowers it into its tube, {down} housed")
        m.use(pn)
        m.lathe((mx, 0.0, z_foot), Z, [(0.0, 0.075), ((z_head - z_foot) * 0.55, 0.075), ((z_head - z_foot) * 0.56, 0.058), (z_head - z_foot, 0.05)], "upper",
                10 if fine else 5)
        if fine:
            m.lathe((mx, 0.0, z_head), Z, [(0.0, 0.055), (0.05, 0.055), (0.08, 0.02)], "steel", 8)
            m.rod((mx - 0.13, 0.0, z_head - 0.06), (mx + 0.13, 0.0, z_head - 0.06), 0.022, "steel", sides=5)       # (the cross-tree the wire rides on)
            for s_ in (-1.0, 1.0):
                m.rod((mx, s_ * 0.04, z_head - 0.5), (mx, s_ * 0.14, z_head - 0.5), 0.014, "steel", sides=4)
        masts.append((pn, down))
        heads[pn] = Vector((mx, 0.0, z_head - 0.03))

    if late:                  # (the refit of 1943: the SJ's mast at the bridge's after end, its bedspring turning on its head; the SD's
        #  pole over it, through the bedspring's hub)
        rx_ = XM + 0.3
        zr_ = STOP + 0.6      # (the second review of 2026-11-25: at TOP + 1.9 its bedspring swept through the periscope standards'
        #  heads; on its mast 0.6 m over the fairing's top it clears them, the SD's pole still over it)
        m.use(yard.half(rx_))
        m.lathe((rx_, 0.0, FLOOR - 0.02), Z, [(0.0, 0.11), (0.1, 0.11), (0.14, 0.08), (zr_ - FLOOR + 0.02, 0.07)], "upper", 10 if fine else 5)
        rn_ = m.part("radar.1", yard.half(rx_), (rx_, 0.0, zr_), axis=(0, 0, -1), kind="spin",
                     note="the SJ surface-search radar's bedspring: turns steadily, about a turn in six seconds")
        m.use(rn_)
        m.lathe((rx_, 0.0, zr_), Z, [(0.0, 0.09), (0.12, 0.09), (0.15, 0.06)], "upper", 10 if fine else 5)
        c_sj = Vector((rx_ + 0.16, 0.0, zr_ + 0.45))
        m.rod((rx_ + 0.05, 0.0, zr_ + 0.1), c_sj - X * 0.05 - Z * 0.12, 0.03, "upper", sides=6)
        aerial_frame(m, c_sj, 1.0, 0.5)
        if fine:                                               # (its lattice back: braces across behind the mattress)
            for s_ in (-1.0, 1.0):
                m.rod(c_sj + Vector((-0.06, s_ * 0.46, 0.21)), c_sj + Vector((-0.06, -s_ * 0.46, -0.21)), 0.012, "steel", sides=4)
            m.rod(c_sj + Vector((-0.06, 0.0, 0.22)), c_sj + Vector((-0.06, 0.0, -0.22)), 0.012, "steel", sides=4)
        rn2_ = m.part("radar.2", yard.half(rx_), (rx_, 0.0, zr_ + 0.9), kind="fixed", note="the SD air-search radar's pole aerial, over the SJ")
        m.use(rn2_)
        m.rod((rx_, 0.0, zr_ + 0.1), (rx_, 0.0, zr_ + 1.75), 0.03, "upper", sides=6)
        if fine:
            m.rod((rx_, -0.32, zr_ + 1.55), (rx_, 0.32, zr_ + 1.55), 0.014, "steel", sides=4)
            m.lathe((rx_, 0.0, zr_ + 1.75), Z, [(0.0, 0.035), (0.05, 0.035), (0.08, 0.01)], "steel", 6)
        m.use(yard.half(X0))

    # ---- on the bridge: the binocular sight's post at its front, the compass, a voicepipe, the hatch down into her; outside, a
    #  navigation light in its box on each side of the bridge
    xf_in = X0 - RAKE * (TOP - Z0) - 0.12
    LX = 7.55
    if fine:
        m.use(yard.half(X0))
        m.lathe((7.75, 0, FLOOR), Z, [(0.0, 0.38), (0.1, 0.38), (0.13, 0.33)], "upper", 16)                                    # (the hatch)
        m.lathe((7.75, 0, FLOOR + 0.1), Z, [(0.0, 0.03), (0.07, 0.03), (0.07, 0.13), (0.1, 0.13)], "steel", 10)
        m.lathe((10.7, 0.0, FLOOR), Z, [(0.0, 0.16), (0.82, 0.14), (0.86, 0.19), (1.0, 0.19), (1.12, 0.12)], "upper", 12)       # (the binnacle)
        m.lathe((10.7, 0.0, FLOOR + 1.0), Z, [(0.0, 0.17), (0.08, 0.08)], "brass", 12)
        sx_ = xf_in - 0.75
        m.rod((sx_, -0.35, FLOOR), (sx_, -0.35, FLOOR + 1.0), 0.05, "upper", sides=8)
        m.box((sx_, -0.35, FLOOR + 1.03), (0.16, 0.24, 0.07), "upper")
        for hand in (PORT, STBD):
            m.rod((sx_ - 0.13, -0.35 + hand * 0.07, FLOOR + 1.1), (sx_ + 0.17, -0.35 + hand * 0.07, FLOOR + 1.1), 0.045, "steel", rb=0.056, sides=8)
        m.rod((11.3, 0.45, FLOOR), (11.3, 0.45, FLOOR + 0.85), 0.04, "steel", sides=6)                                       # (a voicepipe)
        m.lathe((11.3, 0.45, FLOOR + 0.85), Z, [(0.0, 0.06), (0.08, 0.065), (0.1, 0.03)], "brass", 8)
        for hand in (PORT, STBD):
            o = flat_n(hand)
            q = wall(LX, TOP - 0.55, hand)
            m.box(q + o * 0.075, (0.3, 0.15, 0.24), "upper")
            m.box(q + o * 0.075 + Z * 0.13, (0.34, 0.19, 0.03), "upper")
            m.disc(q + o * 0.152 + X * 0.05, o, 0.05, "glass", 8)
    # ---- the after platform: the ladders up its port side and on to the bridge; the ensign's staff at its after end
    LADX = PA + 0.1
    m.use(yard.half(XM))
    if fine:
        ladder(m, (XM, 0.5, PLAT), TOP - 0.05, (-1, 0, 0), wide=0.38)
        ladder(m, (LADX, hs * sc(Z0) + 0.01, Z0), PB - 0.08, (0, 1, 0), wide=0.36)
    sx, sy = X1 + 0.32, -0.55
    m.rod((sx, sy, PLAT), (sx - 0.08, sy, PB + 1.9), 0.035, "upper", sides=5 if fine else 3)
    if fine:
        m.box((sx, sy - 0.06, PB - 0.15), (0.08, 0.12, 0.05), "upper")
    m.socket("ensign", (sx - 0.08, sy, PB + 1.75), (-1, 0, 0), yard.half(XM), "her ensign flies from a staff at the after end of her tower's platform")

    # ---- what weathers on its walls, laid on its flat sides only, each seven points across with soft shoulders and no
    #  edge, and none over another; none over the panels (`sov_tower`'s lessons)
    ACROSS = (1.0, 0.66, 0.33, 0.0, -0.33, -0.66, -1.0)

    def soft(u, shares_):
        u = min(abs(u), 1.0)
        k = min(int(u * 3.0), 2)
        return lerp(shares_[k], shares_[k + 1], u * 3.0 - k)

    def lay7(q, o, z_top, long, width, nst, half=HB):
        sd = Vector((-o.y, o.x, 0.0)).normalized()
        m.use(yard.half(q.x))
        ts = [n_ / (nst - 1.0) for n_ in range(nst)]
        lines = [[wall(q.x + sd.x * width(t_) * f_, z_top - long * t_, 1 if q.y > 0 else -1, half) for t_ in ts] for f_ in ACROSS]
        got = m.bands(lines, [flat_n(1 if q.y > 0 else -1)] * len(ts), "upper", 0.003)
        return [(t_, f_, got[j][n_]) for j, f_ in enumerate(ACROSS) for n_, t_ in enumerate(ts)]

    def tongue(q, o, z_top, long, wide, peak, hand, half=HB):
        ph_ = rng.uniform(0.0, 6.3)
        width = lambda t_: wide * (1.0 - 0.5 * t_ ** 1.3)
        along = lambda t_: peak * ((0.5 + 0.5 * t_ / 0.25) if t_ <= 0.25 else max(0.0, 1.0 - (t_ - 0.25) / 0.75) ** 1.3) * (0.85 + 0.15 * math.sin(t_ * 9.0 + ph_))
        shares_ = (1.0, 0.75, 0.3, 0.0)
        for t_, f_, v in lay7(q, o, z_top, long, width, 11, half):
            pale[key(v)] = max(pale.get(key(v), 0.0), along(t_) * soft(f_, shares_))
        runs[hand].append((q.x, wide, z_top - long))

    def weep(q, o, z_top, long, wide, rust_, hand, fade_in=0.18, keep=0.3, half=HB, held=False):
        """A rust weep down a flat side of hers (the review of 2026-11-25: ruled bars 47 levels darker, full width and strength from
        their heads). It fades in from nothing over its first min(0.35 m, 0.3 of its length) and spreads to its full width over
        its first 30%; across it seven lines carrying 1, 0.85, 0.45 and 0 of its core from its middle out; it wanders 3-5 cm as it
        runs; a brown 19-28 levels darker than her grey at its core. `keep`: the share of its length it holds before it dies.
        `held` (the second review of 2026-11-25: from the battle camera her tower was spotless, its weeps a few levels off the
        wall and a few centimetres across): a broad one, its core 0.25-0.35 m across (the inner shoulders at full strength, the
        outer at 0.7), held over most of its length, rust 0.45 as the 1.6th power of its strength and darkening 0.18 (at 0.6
        and 0.42 its core came out 45 levels under her light grey from the battle camera, a near-black dash; 25-30 now)."""
        ph_ = rng.uniform(0.0, 6.3)
        width = lambda t_: wide * (0.4 + 0.6 * smooth(t_ / 0.3)) * (1.0 - 0.25 * max(0.0, t_ - 0.3) / 0.7)
        carry_ = W_CARRY
        wc_, pw_ = WC, 1.2
        if held:
            width = lambda t_: wide * (0.45 + 0.55 * smooth(t_ / 0.25)) * (1.0 - 0.15 * max(0.0, t_ - 0.3) / 0.7)
            carry_ = {1.0: 0.0, 0.72: 0.7, 0.38: 1.0, 0.0: 1.0}
            wc_, pw_ = ((0.68, 0.52) if late else (0.45, 0.18)), 1.6
        fin = (min(0.25, 0.2 * long) if held else min(0.35, 0.3 * long)) / long
        strength = lambda t_: smooth(t_ / fin) * (1.0 - smooth((t_ - keep) / (1.0 - keep)))
        sd = Vector((-o.y, o.x, 0.0)).normalized()
        hand_ = 1 if q.y > 0 else -1
        nst = max(9, int(long / 0.1) + 1)
        ts = [n_ / (nst - 1.0) for n_ in range(nst)]
        m.use(yard.half(q.x))
        lines = [[wall(q.x + sd.x * width(t_) * f_ + 0.028 * math.sin(t_ * long * 2.3 + ph_) + 0.015 * math.sin(t_ * long * 5.9 + 2.0 * ph_),
                       z_top - long * t_, hand_, half) for t_ in ts] for f_ in W_ACROSS]
        got = m.bands(lines, [flat_n(hand_)] * len(ts), "upper", 0.003)
        for j, f_ in enumerate(W_ACROSS):
            for n_, t_ in enumerate(ts):
                s_ = carry_[abs(f_)] * strength(t_)
                v = got[j][n_]
                stains[key(v)], dark[key(v)] = wc_[0] * rust_ * s_ ** pw_, wc_[1] * rust_ * s_
        runs[hand].append((q.x, wide + 0.04, z_top - long))

    runs = {PORT: [], STBD: []}
    LIP = TOP - 0.26
    if fine:
        for hand in (PORT, STBD):
            own = random.Random(6151 + (7 if hand > 0 else 3))
            o = Vector((0.0, hand, 0.0))
            # (under the light on each side: one weeps long, over the stripes' after edge no, down the plain wall abaft them. The
            #  second review of 2026-11-25: a held one, broad, on both sides)
            weep(Vector((LX + own.uniform(-0.03, 0.03), hand * HB, 0.0)), o, TOP - 0.69, own.uniform(1.15, 1.6),
                 own.uniform(0.2, 0.24), own.uniform(0.88, 1.0), hand, fade_in=0.2, keep=0.72, held=True)
            # (abaft the light, under the fairing: broad salt runs from the lip, one of them on to the foot, and the weeps from the
            #  freeing ports at the bridge's floor, none over another)
            # (the review of 2026-11-25: two to four salt runs a side, unevenly spaced, each its own length, one or two on to her foot,
            #  and no weep hard beside one, which read as a darker flank to it)
            kinds = ["salt"] * own.choice((2, 3, 3)) + ["port", "port"]
            own.shuffle(kinds)
            to_foot = own.sample([k for k, kd in enumerate(kinds) if kd == "salt"], own.choice((1, 2)))
            wides = [(own.uniform(0.24, 0.3) if k in to_foot else own.uniform(0.18, 0.27)) if kd == "salt" else own.uniform(0.22, 0.26) for k, kd in enumerate(kinds)]
            gaps = [own.uniform(0.08, 0.5) + (0.22 if k + 1 < len(kinds) and kinds[k + 1] != kd else 0.0) for k, kd in enumerate(kinds)]
            room = (LX - 0.32) - (XM + 0.14)
            need = sum(2.0 * w2 for w2 in wides) + sum(gaps)
            if need > room:
                f_ = room / need
                wides = [w2 * f_ if kd == "salt" else w2 for w2, kd in zip(wides, kinds)]
                gaps = [g_ * f_ for g_ in gaps]
            x_ = XM + 0.14 + max(0.0, room - sum(2.0 * w2 for w2 in wides) - sum(gaps)) * own.uniform(0.0, 0.5)
            for k, kd in enumerate(kinds):
                wide = wides[k]
                xx = x_ + wide
                if xx + wide > LX - 0.3:
                    break
                q = Vector((xx, hand * HB, 0.0))
                if kd == "salt":
                    if k in to_foot:
                        tongue(q, o, LIP, LIP - (Z0 + 0.45 + own.uniform(0.0, 0.15)), wide, own.uniform(0.52, 0.64), hand)
                    else:
                        tongue(q, o, LIP, min(own.uniform(0.8, 2.3), LIP - (Z0 + 0.7)), wide, own.uniform(0.5, 0.7), hand)
                else:
                    slot(m.use(yard.half(xx)), wall(xx, FLOOR + 0.07, hand) + flat_n(hand) * 0.004, flat_n(hand), 0.17, 0.07, lift=0.006, paint="hole")
                    weep(q, o, FLOOR + 0.02, own.uniform(1.1, 1.6) if kinds.index("port") == k else own.uniform(0.8, 1.1), wide, own.uniform(0.85, 1.0), hand,
                         fade_in=0.15, keep=0.72, held=True)
                x_ = xx + wide + gaps[k]
            # (and one broad run between the light and the panels, short)
            xr_ = own.uniform(8.08, 8.18)       # (clear of the broad weep under the light)
            tongue(Vector((xr_, hand * HB, 0.0)), o, LIP, own.uniform(0.8, 1.5), 0.2, own.uniform(0.55, 0.65), hand)
            # (a weep from the scupper at the after platform's round end)
            xw_ = own.uniform(3.0, 3.35)
            t_ = math.asin(min(1.0, (PA - xw_) / (PA - X1)))
            q = Vector((xw_, hand * hs * math.cos(t_), 0.0))
            o_ = Vector((-math.sin(t_), hand * math.cos(t_), 0.0)).normalized()
            zq = PLAT + 0.05
            slot(m.use(yard.half(xw_)), at(q, zq) + o_ * 0.004, o_, 0.16, 0.08, lift=0.006, paint="hole")
            m.use(yard.half(xw_))
            long_ = own.uniform(0.7, 1.1)
            wd_ = own.uniform(0.07, 0.09)
            nst = 9
            sd = Vector((-o_.y, o_.x, 0.0))
            lines = [[at(q + sd * wd_ * (1.0 - 0.45 * (n_ / 8.0) ** 1.2) * f2, PLAT - long_ * n_ / 8.0) + o_ * 0.003 for n_ in range(nst)] for f2 in ACROSS]
            got = m.bands(lines, [o_] * nst, "upper", 0.003)
            for j, f2 in enumerate(ACROSS):
                for n_ in range(nst):
                    t2 = n_ / 8.0
                    s_ = soft(f2, (1.0, 0.85, 0.45, 0.0)) * smooth(t2 / 0.3) * (1.0 - smooth((t2 - 0.35) / 0.65))
                    v = got[j][n_]
                    stains[key(v)], dark[key(v)] = WC[0] * s_ ** 1.2, WC[1] * s_
        # (the fairing: salt dries on its top and its upper sides, the bloom of the spray over the bridge)
        for v in (frings[-2] + frings[-1] if frings else []):
            pale[key(v)] = max(pale.get(key(v), 0.0), 0.32 + 0.1 * math.sin(v.x * 3.1 + v.y * 5.0))

    # ---- the row of small round holes along its foot, and the rust that weeps from them (half none, most a faint run of a
    #  few centimetres, one or two each side long, out over the foot's curve, with a short dark patch on the fillet)
    holes = []
    if fine:
        hx_ = X1 + 0.9
        while hx_ < XS - 0.2:
            if not (XM - 0.3 < hx_ < XM + 0.3) and not (LADX - 0.18 < hx_ < LADX + 0.18):
                holes.append(hx_)
            hx_ += 0.45
        # (the review of 2026-11-25: half weep nothing; most a faint run a few centimetres long, narrower than the hole, fading in
        #  from nothing; one or two a side long, out over the foot's curve)
        longs = {hand: set(random.Random(83 + (5 if hand > 0 else 2)).sample(range(len(holes)), random.Random(97 + hand).choice((1, 2)))) for hand in (PORT, STBD)}
        mids = {PORT: set(), STBD: set()}
        prof_ = ((Z0 - 0.03, 0.13), (Z0 + 0.02, 0.065), (Z0 + 0.085, 0.024), (Z0 + 0.21, 0.0))

        def reach_at(z_):
            if z_ >= prof_[-1][0]:
                return 0.0
            for (za_, ra_), (zb_, rb_) in zip(prof_, prof_[1:]):
                if za_ <= z_ <= zb_:
                    return lerp(ra_, rb_, (z_ - za_) / (zb_ - za_))
            return prof_[0][1]
        for k_hole, hx_ in enumerate(holes):
            for hand in (PORT, STBD):
                if hx_ < PA:
                    t_ = math.asin(min(1.0, (PA - hx_) / (PA - X1)))
                    yw = hs * math.cos(t_)
                    o_ = Vector((-math.sin(t_), hand * math.cos(t_), 0.0)).normalized()
                elif hx_ < XM:
                    yw, o_ = hs, Vector((0.0, hand, 0.0))
                else:
                    yw, o_ = HB, Vector((0.0, hand, 0.0))
                yw *= sc(Z0 + 0.36)
                at_ = Vector((hx_, hand * yw, Z0 + 0.36))
                slot(m.use(yard.half(hx_)), at_, o_, 0.11, 0.11, lift=0.008, paint="hole")
                own = random.Random(int(hx_ * 131.0) + (5 if hand > 0 else 2) + 113)
                luck = own.random()
                big = k_hole in longs[hand]
                if big:
                    long_, wide_, rust_ = own.uniform(0.6, 0.9), own.uniform(0.07, 0.1), own.uniform(0.85, 1.0)
                elif k_hole in mids[hand]:
                    long_, wide_, rust_ = own.uniform(0.2, 0.35), own.uniform(0.045, 0.06), own.uniform(0.65, 0.9)
                elif luck < 0.5:
                    continue
                else:
                    long_ = own.uniform(0.05, 0.12) if luck > 0.85 else own.uniform(0.03, 0.08)
                    wide_, rust_ = own.uniform(0.016, 0.03), own.uniform(0.6, 0.9)
                zt_ = Z0 + 0.3
                if long_ > 0.15:
                    z_end = max(zt_ - long_, Z0 - 0.03)
                    zs_ = [zt_ - (zt_ - (Z0 + 0.21)) * a_ for a_ in (0.0, 0.3, 0.65, 1.0)] + [z_ for z_ in (Z0 + 0.15, Z0 + 0.085, Z0 + 0.05, Z0 + 0.02, Z0 - 0.005, Z0 - 0.03) if z_ > z_end + 0.01] + [z_end]
                    way = [(reach_at(z_), z_, (zt_ - z_) / long_) for z_ in zs_]
                else:
                    way = [(0.0, zt_ - long_ * t_, t_) for t_ in (0.0, 0.25, 0.5, 0.75, 1.0)]
                    way = [(max(0.0, 0.13 * (1.0 - (z_ - Z0) / 0.21)) if z_ < Z0 + 0.21 else 0.0, z_, t_) for _, z_, t_ in way]
                tp_ = (lambda q_, w0=0.05 / wide_, sw=way, z0_=zt_: lerp(w0, 1.0, min(1.0, (z0_ - sw[min(int(round(q_ * (len(sw) - 1))), len(sw) - 1)][1]) / 0.12)) * (1.0 - 0.3 * q_)) if big \
                    else (lambda q_: max(0.06, 1.0 - q_) ** 1.2)
                base_ = Vector((hx_, hand * yw, 0.0))
                got = m.ribbon([base_ + o_ * r_ + Z * z_ - Vector((0.0, hand * yw * (1.0 - sc(z_) / sc(Z0 + 0.36)), 0.0)) for r_, z_, _ in way], [o_] * len(way), wide_, "upper", 0.003,
                               taper=tp_, core=0.62 if big else 0.6)
                for i, (_, z_, s_) in enumerate(way):
                    fade = smooth(s_ / 0.35) * (1.0 - smooth((s_ - 0.35) / 0.65))
                    if long_ > 0.15:
                        fade = smooth(s_ / 0.25) * (1.0 - smooth((s_ - 0.45) / 0.55))
                    for j, (wet, black) in enumerate(((0.0, 0.0), (WC[0] * 0.83, WC[1] * 0.83), (WC[0] * 1.1, WC[1] * 1.1), (WC[0] * 0.83, WC[1] * 0.83), (0.0, 0.0))):
                        v = got[j][i]
                        stains[key(v)], dark[key(v)] = wet * rust_ * fade ** 1.2, black * rust_ * fade
                if long_ > 0.15:
                    reach_ = 0.18 + 0.5 * long_
                    for v in fillet:
                        if v.y * hand <= 0.0 or abs(v.x - hx_) > reach_:
                            continue
                        q_ = rust_ * (1.0 - abs(v.x - hx_) / reach_) ** 1.5 * min(1.0, max(0.0, 1.0 - (v.z - Z0) / 0.21))
                        stains[key(v)] = max(stains.get(key(v), 0.0), 0.32 * q_ ** 1.6)
                        dark[key(v)] = max(dark.get(key(v), 0.0), 0.06 + 0.2 * q_)

    # ---- salt: two or three uneven soft patches low along each side, over the holes and their weeps, each its own length and
    #  height, one fainter, clear of the long runs from the lip and of the panels
    if fine:
        for hand in (PORT, STBD):
            spans_ = [(X1 + 1.5, PX[0] - 0.15), (PX[1] + 0.15, XS - 0.15)]
            patches = []
            for xa_, xz_ in spans_:
                x_ = xa_ + rng.uniform(0.0, 0.6)
                while x_ < xz_ - 1.0:
                    long = min(rng.uniform(1.4, 3.2), xz_ - x_)
                    if long >= 1.0:
                        patches.append([x_, long, rng.uniform(0.62, 0.95)])
                    x_ += long + rng.uniform(0.6, 2.0)
            for xr_, wr_, zb_ in runs[hand]:
                if zb_ > Z0 + 1.25:
                    continue
                cut_ = []
                for xs_, long, top_h in patches:
                    a_, b_ = xr_ - wr_ - 0.15, xr_ + wr_ + 0.15
                    if xs_ + long <= a_ or xs_ >= b_:
                        cut_.append([xs_, long, top_h])
                        continue
                    if a_ - xs_ >= 0.9:
                        cut_.append([xs_, a_ - xs_, top_h])
                    if xs_ + long - b_ >= 0.9:
                        cut_.append([b_, xs_ + long - b_, top_h])
                patches = cut_
            faint = rng.randrange(max(1, len(patches)))
            for j, (xs_, long, top_h) in enumerate(patches):
                if xs_ < XM + 0.08 and xs_ + long > XM - 0.08:
                    a_len, b_len = (XM - 0.08) - xs_, xs_ + long - (XM + 0.08)
                    if a_len >= b_len:
                        long = a_len
                    else:
                        xs_, long = XM + 0.08, b_len
                if long < 0.9 or xs_ < PA + 0.02:
                    continue
                nst = max(4, int(long / 0.25))
                ph1, ph2 = rng.uniform(0.0, 6.3), rng.uniform(0.0, 6.3)
                peak = rng.uniform(0.16, 0.22) if j == faint else rng.uniform(0.3, 0.45)
                xs = [xs_ + long * k / nst for k in range(nst + 1)]
                tops_ = [Z0 + top_h + 0.1 * math.sin(xx * 1.9 + ph1) + 0.06 * math.sin(xx * 4.3 + ph2) for xx in xs]
                bot_ = Z0 + 0.46
                lines = [[wall(xx, bot_ + (tz - bot_) * f_, hand, hs if xx < XM else HB) for xx, tz in zip(xs, tops_)] for f_ in (1.0, 0.62, 0.28, 0.0)]
                m.use(yard.half(xs_))
                got = m.bands(lines, [flat_n(hand)] * len(xs), "upper", 0.003)
                for k, xx in enumerate(xs):
                    t_ = k / nst
                    v_ = peak * math.sin(math.pi * t_) ** 0.9 * (0.75 + 0.25 * math.sin(xx * 2.7 + ph2))
                    pale[key(got[1][k])], pale[key(got[2][k])] = 0.65 * v_, v_
    return {"x0": X0, "x1": X1, "half": HB, "top": TOP, "floor": FLOOR, "plat": PLAT, "pb": PB, "xm": XM, "hs": hs, "pa": PA, "stop": STOP,
            "heads": tops, "masts": masts, "mast_heads": heads, "code_box": code_box, "panel": PX, "ends": (X0 - 0.6, X1 + 0.8), "fair": None if late else (FA1, FA0),
            "panel_foot": panel_foot}


def fra_gun(yard, gx, gz):
    """Her 100 mm/45 on its open pedestal mounting (the historian, 2026-11-25): no shield; a round platform 2.6 m across let
    into the casing, a rim and bolts round it; a pedestal 0.9 m high and the carriage on it, the trunnions 1.4 m over the
    casing; the cradle about 1.6 m long with the recoil cylinder under the barrel and the run-out cylinder over it; the
    barrel 4.0 m from the breech's face to the muzzle, a slight swell at its muzzle and a tampion in it; the layer's seat,
    sight and handwheel to port, the trainer's to starboard; painted grey as her hull. A ready-use locker abaft the platform.
    `turret.A` trains (150 degrees each way: her tower stops it astern), `turret.A.gun.1` lifts (-5 to 40) and runs back;
    rests trained ahead, 2 degrees up. Returns (the turret, [its gun])."""
    m = yard.m
    fine = m.fine
    half = yard.half(gx)
    m.use(half)
    m.lathe((gx, 0, gz - 0.06), Z, [(0.0, 1.3), (0.08, 1.3), (0.1, 1.27)], "deck", 32 if fine else 8)
    if fine:
        m.lathe((gx, 0, gz + 0.02), Z, [(0.0, 1.31), (0.035, 1.31), (0.045, 1.25)], "upper", 32, caps=(False, False))
        for k in range(32):
            t = 2.0 * math.pi * k / 32
            c_ = Vector((gx + 1.18 * math.cos(t), 1.18 * math.sin(t), gz + 0.045))
            m.add([c_ - X * 0.02, c_ - Y * 0.02, c_ + X * 0.02, c_ + Y * 0.02], [(0, 1, 2, 3)], "seam", False, lambda w: Z)
        # (the ready-use locker abaft the platform: a lid, its hinges and two dogs)
        lx = gx - 1.75
        m.box((lx, 0.0, gz + 0.3), (0.62, 0.95, 0.6), "upper")
        m.box((lx, 0.0, gz + 0.615), (0.66, 0.99, 0.03), "upper")
        for s_ in (-0.3, 0.3):
            m.box((lx + 0.33, s_, gz + 0.45), (0.03, 0.06, 0.09), "steel")
            m.rod((lx - 0.33, s_ - 0.08, gz + 0.6), (lx - 0.33, s_ + 0.08, gz + 0.6), 0.02, "steel", sides=6)
    tname = m.part("turret.A", half, (gx, 0.0, gz + 0.45), axis=(0, 0, -1), limits=[-150, 150], kind="turn",
                   note="trains: plus turns it clockwise seen from above, so its bearing is its rest bearing plus the turn (0 ahead, 90 to starboard, 180 astern); rest bearing 0; about 12 degrees a second")
    m.parts[m.part_at[tname]].rest = 0.0
    m.parts[m.part_at[tname]].rate = 12.0
    m.use(tname)
    z = gz + 0.04
    tz = gz + 1.38                                                 # (the trunnions' height)
    m.lathe((gx, 0, z), Z, [(0.0, 0.52), (0.07, 0.52), (0.12, 0.34), (0.24, 0.26), (0.8, 0.23), (0.86, 0.34), (0.94, 0.34)], "upper", 20 if fine else 6)
    m.box((gx - 0.06, 0, z + 0.96), (0.82, 0.6, 0.08), "upper")
    for hand in (PORT, STBD):                                      # (its two cheeks, the trunnions in their heads)
        for yy, way in ((0.26, 1.0), (0.22, -1.0)):
            m.add([Vector((gx - 0.44, hand * yy, z + 0.92)), Vector((gx + 0.38, hand * yy, z + 0.92)), Vector((gx + 0.18, hand * yy, tz + 0.13)), Vector((gx - 0.16, hand * yy, tz + 0.13))],
                  [(0, 1, 2, 3)], "upper", False, lambda q, hh=hand, w_=way: Vector((0.0, hh * w_, 0.0)))
        m.box((gx + 0.01, hand * 0.24, tz + 0.13), (0.34, 0.04, 0.02), "upper")
        m.rod((gx, hand * 0.2, tz), (gx, hand * 0.32, tz), 0.085, "steel", sides=10 if fine else 6)
        if fine:
            w = Vector((gx - 0.26, hand * 0.54, z + 1.14))         # (the layer's handwheel to port, the trainer's to starboard)
            m.rod(w - Y * hand * 0.28, w, 0.022, "steel", sides=6)
            hoop(m, w, Y, 0.14, 0.014, "steel", sides=14)
            for a_ in (0.0, 120.0, 240.0):
                d = Vector((math.cos(math.radians(a_)), 0.0, math.sin(math.radians(a_))))
                m.rod(w, w + d * 0.13, 0.01, "steel", sides=4, caps=(False, False))
            m.rod(w + Vector((0.14, 0.0, 0.0)), w + Vector((0.14, hand * 0.08, 0.0)), 0.014, "steel", sides=5)
            seat = Vector((gx - 0.6, hand * 0.66, z + 0.7))
            m.rod(Vector((gx - 0.2, hand * 0.27, z + 0.95)), seat + Vector((0.08, 0.0, -0.03)), 0.025, "upper", sides=6)
            m.box(seat, (0.3, 0.28, 0.05), "rope")
            m.box(seat + Vector((-0.15, 0.0, 0.16)), (0.04, 0.26, 0.28), "rope")
    piv = Vector((gx, 0.0, tz))
    gname = m.part("turret.A.gun.1", tname, tuple(piv), axis=(0, -1, 0), limits=[-5, 40], slide=(-1, 0, 0), slide_limits=[0.0, 0.45], kind="turn",
                   note="a gun: plus lifts the muzzle; slides back along its own length when it fires")
    m.use(gname)
    e = math.radians(2.0)
    a = Vector((math.cos(e), 0.0, math.sin(e)))
    up = Vector((-math.sin(e), 0.0, math.cos(e)))
    sides = 20 if fine else 6
    m.lathe(piv - a * 0.66, a, [(0.0, 0.14), (0.04, 0.175), (1.56, 0.175), (1.6, 0.15)], "upper", sides)                    # (the cradle, 1.6 m)
    m.lathe(piv - a * 1.1, a, [(0.0, 0.16), (0.03, 0.2), (0.38, 0.2), (0.41, 0.18)], "upper", sides)                        # (the breech ring)
    m.box(piv - a * 1.0 - up * 0.02, (0.24, 0.3, 0.34), "steel", pitch=2.0)                                                  # (its block)
    # (the barrel: 4.0 m from the breech's face to the muzzle, a slight swell at its muzzle)
    m.lathe(piv + a * 0.94, a, [(0.0, 0.13), (1.0, 0.116), (1.03, 0.104), (1.76, 0.089), (1.84, 0.097), (1.94, 0.098), (1.96, 0.092)], "upper", sides,
            caps=(False, True))
    tip = piv + a * 2.9
    m.disc(tip + a * 0.002, a, 0.062, "muzzle", 12 if fine else 6)
    if fine:
        m.lathe(tip - a * 0.03, a, [(0.0, 0.05), (0.036, 0.05), (0.04, 0.03), (0.06, 0.012)], "brass", 12)                    # (the tampion and its knob)
        m.rod(piv - a * 0.5 - up * 0.21, piv + a * 0.92 - up * 0.21, 0.08, "upper", sides=10)       # (the recoil cylinder)
        m.rod(piv - a * 0.32 + up * 0.21, piv + a * 0.88 + up * 0.21, 0.064, "upper", sides=10)     # (the run-out cylinder)
        m.rod(piv - a * 1.05 + Y * 0.21 + up * 0.04, piv - a * 1.05 + Y * 0.38 - up * 0.1, 0.016, "steel", sides=5)     # (the breech lever)
        m.box(piv - a * 1.25 - up * 0.08, (0.08, 0.36, 0.05), "steel", pitch=2.0)                   # (the loading tray's lip)
        for hand in (PORT, STBD):                                  # (a sight each side on a bracket off the cradle, a shoulder rest behind it)
            sx = piv + Y * hand * 0.35 + up * 0.13
            m.box(piv + Y * hand * 0.24 + up * 0.09 + a * 0.05, (0.2, 0.14, 0.05), "upper", pitch=2.0)
            m.box(sx + a * 0.02, (0.36, 0.09, 0.15), "upper", pitch=2.0)
            m.rod(sx - a * 0.32 + up * 0.11, sx + a * 0.36 + up * 0.11, 0.033, "steel", sides=8)
            m.disc(sx + a * 0.365 + up * 0.11, a, 0.027, "glass", 8)
            m.lathe(sx - a * 0.32 + up * 0.11, -a, [(0.0, 0.035), (0.05, 0.046), (0.07, 0.046)], "rope", 8, caps=(False, True))
            rest = sx - a * 0.64 + Y * hand * 0.1 - up * 0.02
            m.rod(sx - a * 0.12 - up * 0.04, rest, 0.018, "steel", sides=5)
            m.box(rest - a * 0.02, (0.06, 0.07, 0.24), "rope", pitch=2.0)
    m.socket("muzzle.turret.A.1", tip, a, gname, "flash, smoke and the shell leave here")
    return tname, [gname]


def fra_hotchkiss(yard, x, floor, facing=180.0, lift=10.0):
    """Her twin 13.2 mm Hotchkiss on the tower's after platform (the historian, 2026-11-25): a pedestal on the platform's floor,
    the cradle on a yoke at its head, two guns side by side, each barrel 1.0 m long with its finned jacket and flash hider, a
    curved box magazine on top of each (the review of 2026-11-25: round pans were not the Hotchkiss's), leaning forward; the
    gunner's shoulder rests and spade grips, a ring sight. `aa.mount.1` trains (rest bearing
    astern), `aa.mount.1.gun` lifts (-10 to 85); its muzzles are the sockets aa.N. Returns (the mount, the gun)."""
    m = yard.m
    fine = m.fine
    half = yard.half(x)
    m.use(half)
    hz = floor + 0.95
    m.lathe((x, 0.0, floor), Z, [(0.0, 0.22), (0.03, 0.22), (0.05, 0.12), (0.2, 0.085), (0.88, 0.07), (0.9, 0.09), (0.94, 0.09)], "upper", 14 if fine else 6)
    pn = m.part("aa.mount.1", half, (x, 0.0, hz), axis=(0, 0, -1), limits=[-170, 170], kind="turn",
                note="the twin 13.2 mm's mount: trains (plus clockwise seen from above); rest bearing astern")
    m.use(pn)
    m.lathe((x, 0.0, hz - 0.02), Z, [(0.0, 0.09), (0.06, 0.09), (0.07, 0.1), (0.1, 0.1)], "upper", 12 if fine else 5)
    a_ = math.radians(facing)
    flat = Vector((math.cos(a_), math.sin(a_), 0.0))
    side = Vector((-math.sin(a_), math.cos(a_), 0.0))
    c = Vector((x, 0.0, hz + 0.24))
    m.box(Vector((x, 0.0, hz + 0.09)), (0.2, 0.36, 0.04), "upper", yaw=facing)
    for hand in (PORT, STBD):
        m.box(c - Z * 0.1 + side * hand * 0.17, (0.14, 0.02, 0.24), "upper", yaw=facing)
    gn = m.part("aa.mount.1.gun", pn, tuple(c), axis=tuple(-side), limits=[-10, 85], kind="turn",
                note="the twin 13.2 mm's cradle and guns: plus lifts the muzzles (10 degrees up at rest)")
    m.use(gn)
    e = math.radians(lift)
    f = (flat * math.cos(e) + Z * math.sin(e)).normalized()
    up = f.cross(side).normalized()
    if up.z < 0:
        up = -up
    m.rod(c + side * 0.16, c - side * 0.16, 0.016, "steel", sides=6)
    m.box(c - f * 0.05, (0.36, 0.24, 0.05), "gunmetal", yaw=facing, pitch=lift)                            # (the cradle)
    tips = []
    for s_ in (-1.0, 1.0):
        g = c + side * s_ * 0.085 + up * 0.06
        m.box(g - f * 0.08, (0.5, 0.08, 0.11), "gunmetal", yaw=facing, pitch=lift)                         # (the receiver)
        prof = [(0.0, 0.022), (0.08, 0.022)]
        if fine:
            for i in range(9):
                d = 0.09 + i * 0.03
                prof += [(d, 0.024), (d + 0.004, 0.036), (d + 0.014, 0.036), (d + 0.018, 0.024)]
        prof += [(0.4, 0.02), (0.88, 0.018), (0.885, 0.028), (1.0, 0.026)]
        m.lathe(g + f * 0.17, f, prof, "gunmetal", 10 if fine else 5, caps=(False, True))                 # (the barrel: 1.0 m)
        tip = g + f * 1.17
        m.disc(tip + f * 0.002, f, 0.014, "muzzle", 8)
        tips.append(tip)
        if fine:          # (its curved box magazine on top: 0.28 m tall, 0.16 fore and aft, 0.06 thick, curving forward as it rises)
            q_ = g - f * 0.05 + up * 0.06
            for k_, lean_ in enumerate((8.0, 17.0, 26.0)):
                d_ = up * math.cos(math.radians(lean_)) + f * math.sin(math.radians(lean_))
                m.box(q_ + d_ * 0.0475, (0.16 - 0.012 * k_, 0.06, 0.1), "gunmetal", yaw=facing, pitch=lift - lean_)
                q_ = q_ + d_ * 0.093
            m.rod(g - f * 0.34 + up * 0.01, g - f * 0.43 - up * 0.08, 0.013, "steel", sides=6)          # (its spade grip)
    if fine:
        ring = c + f * 0.32 + up * 0.3
        m.rod(c + f * 0.32 + up * 0.1, ring - up * 0.09, 0.008, "steel", sides=4)
        hoop(m, ring, f, 0.09, 0.006, "steel", sides=14)
        for s_ in (-1.0, 1.0):                                                                            # (the shoulder rests)
            r0 = c - f * 0.5 + side * s_ * 0.25
            m.rod(c - f * 0.2 + side * s_ * 0.12, r0, 0.014, "steel", sides=4)
            m.box(r0 - f * 0.02, (0.05, 0.07, 0.2), "rope", yaw=facing, pitch=lift)
    for tip in tips:
        k_ = sum(1 for sk in m.sockets if sk["name"].startswith("aa.")) + 1
        m.socket(f"aa.{k_}", tip, f, gn, "a 13.2 mm muzzle: flash and tracer start here")
    return pn, gn


def fra_bandstand(yard, x, floor, r=1.0, arc=(0.0, 360.0), trunk=None):
    """A railed bandstand for a 20 mm Oerlikon (France's boat as refitted in America in 1943, the review of 2026-11-25): its
    floor, a round trunk under it down to `trunk` (the casing) if given, and a rail ring `r` across its middle line, two rails
    on stanchions round `arc` (degrees from ahead, to port positive), open where it meets the tower."""
    m = yard.m
    fine = m.fine
    m.use(yard.half(x))
    if trunk is not None:
        m.lathe((x, 0.0, trunk - 0.05), Z, [(0.0, r * 0.95), (floor - trunk + 0.05, r * 0.95)], "upper", 28 if fine else 8, caps=(False, True))
        if fine:
            m.lathe((x, 0.0, floor - 0.04), Z, [(0.0, r * 0.98), (0.04, r * 0.98), (0.05, r * 0.95)], "upper", 28, caps=(False, False))
    m.disc((x, 0.0, floor + 0.004), Z, r * 0.9, "deck", 24 if fine else 8)
    a0, a1 = arc
    n = max(4, int(abs(a1 - a0) / 20.0)) if fine else 4
    rails = ([], [])
    for k in range(n + 1):
        a = math.radians(a0 + (a1 - a0) * k / n)
        q = Vector((x + r * math.cos(a), r * math.sin(a), floor))
        rails[0].append(q + Z * 1.0)
        rails[1].append(q + Z * 0.55)
        if k % 2 == 0 or k == n:
            m.rod(q, q + Z * 1.0, 0.022, "upper", sides=6 if fine else 4)
    for line in rails:
        for a_, b_ in zip(line, line[1:]):
            m.rod(a_, b_, 0.02, "upper", sides=6 if fine else 4, caps=(False, False))


def fra_mounts(yard):
    """Her two trainable tube mounts in her casing (the historian, 2026-11-25), not tube banks on her deck: each under a
    turntable flush with her casing's deck, 3.2 m across forward and 3.4 aft, its cover bolted down, its tubes lying fore and
    aft under it, stowed; they train about 100 degrees to either side to fire out through the openings in her casing's sides
    (`fra_windows`). The forward mount at 0.50-0.54 of her length, three 550 mm tubes; the after one at 0.74-0.79, two 550
    mm inboard and two 400 mm outboard. Parts `tubes.1` and `tubes.2` (rest bearing 0, muzzles forward), the sockets
    torpedo.tubes.N.k at their muzzles. The tubes are painted as her casing's greys, banded darker, so that the light through
    the opening shows them as grey cylinders in a dark recess (the review of 2026-11-25: in a dark grey, deep in the shadow of
    her deck, the windows read as black slabs). Returns [(the part, the count of its tubes)]."""
    m, h = yard.m, yard.h
    fine = m.fine
    got = []
    for name, f_, tubes in FRA_MOUNTS:
        xc = fra_x(f_)
        zd = h.deck_z(xc)
        zc_, zt_ = FraHull.BOOT + (zd - FraHull.BOOT) * FraHull.SH_SHARE, FraHull.BOOT + (zd - FraHull.BOOT) * 0.93
        za = (zc_ + zt_) * 0.5                                 # (the tubes' axis: the middle of the opening)
        R = 1.6 if name == "tubes.1" else 1.7
        e = h.side(xc, zd, PORT)[0]
        z_t = e.z + 0.02 + 0.22 * min(1.0, max(e.y - 0.35, e.y * 0.5) / 4.0) + 0.035     # (the turntable's top: just over the crown of her deck)
        tn = m.part(name, yard.half(xc), (xc, 0.0, z_t), axis=(0, 0, -1), limits=[-100, 100], kind="turn",
                    note="a trainable tube mount in her casing: trains out to fire through the openings in her casing's sides; plus turns it clockwise seen from above; rest bearing 0 (stowed fore and aft, muzzles forward)")
        m.parts[m.part_at[tn]].rest = 0.0
        m.use(tn)
        # (the turntable: a round cover, its rim standing a little over her deck, bolted; a hub in its middle)
        m.lathe((xc, 0.0, e.z - 0.03), Z, [(0.0, R), (z_t - e.z + 0.01, R), (z_t - e.z + 0.03, R - 0.04)], "deck", 40 if fine else 10, caps=(False, True))
        if fine:
            m.lathe((xc, 0.0, z_t), Z, [(0.0, 0.32), (0.03, 0.32), (0.045, 0.26)], "deck", 20)
            for k in range(36):
                t = 2.0 * math.pi * k / 36
                q = Vector((xc + (R - 0.12) * math.cos(t), (R - 0.12) * math.sin(t), z_t + 0.005))
                m.lathe(q, Z, [(0.0, 0.022), (0.012, 0.022), (0.018, 0.012)], "steel", 6)
            for k in range(8):                                 # (the cover's seams, out from its hub)
                t = 2.0 * math.pi * (k + 0.5) / 8
                d = Vector((math.cos(t), math.sin(t), 0.0))
                a_, b_ = Vector((xc, 0.0, z_t)) + d * 0.36, Vector((xc, 0.0, z_t)) + d * (R - 0.2)
                m.strip([a_, b_], [Z, Z], 0.01, "seam", 0.006)
        # (the pivot under it, and the cradle the tubes lie in, just under them; a dark web along its middle over the tubes, so
        #  that what is seen between and beyond them is the dark of the mount and not the sky through the other side's opening)
        r_top = max(r_ for _, r_, _ in tubes) + 0.03
        m.rod((xc, 0.0, z_t - 0.05), (xc, 0.0, za), 0.22, "tube_band", sides=12 if fine else 6)
        wide = max(abs(o_) + r_ for o_, r_, _ in tubes)
        m.box((xc, 0.0, za - r_top - 0.05), (2.4, 2.0 * wide, 0.06), "tube_band")
        if fine:
            long_w = max(lg_ for _, _, lg_ in tubes) * 0.5 - 0.35
            m.box((xc, 0.0, (za + r_top + zt_ - 0.04) * 0.5), (2.0 * long_w, 0.03, max(0.02, zt_ - 0.04 - za - r_top)), "hole")
            for s_ in (-1.0, 1.0):                             # (the cradle's two end frames, across under the tubes)
                m.box((xc + s_ * 1.6, 0.0, za - r_top + 0.02), (0.12, 2.0 * wide, 0.1), "tube_band")
        k_ = 0
        for off, r_, long in tubes:
            k_ += 1
            a0 = Vector((xc - long * 0.5, off, za))
            m.lathe(a0, X, [(0.0, r_ * 0.72), (0.07, r_ * 0.96), (0.15, r_ + 0.015), (0.48, r_ + 0.015), (0.52, r_), (long - 0.12, r_), (long - 0.12, r_ + 0.012)],
                    "tube", 18 if fine else 6, caps=(True, False))
            # (its muzzle ring and door: darker, and the bore's mouth dark)
            m.lathe(a0 + X * (long - 0.12), X, [(0.0, r_ + 0.03), (0.12, r_ + 0.03), (0.12, r_ - 0.02)], "tube_band", 18 if fine else 6, caps=(False, False))
            if fine:                                           # (bands round it every metre or so)
                for j in range(1, 6):
                    d = long * j / 6.0
                    m.lathe(a0 + X * (d - 0.05), X, [(0.0, r_ + 0.018), (0.1, r_ + 0.018)], "tube_band", 18, caps=(False, False))
                m.rod(a0 + X * 0.6 + Z * (r_ + 0.01), a0 + X * (long - 0.4) + Z * (r_ + 0.01), 0.022, "tube_band", sides=6)
            mz = Vector((xc + long * 0.5 + 0.003, off, za))
            m.disc(mz, X, r_ - 0.02, "muzzle", 14 if fine else 6)
            m.socket(f"torpedo.{tn}.{k_}", mz, (1, 0, 0), tn, "a torpedo leaves here, out through the opening in her casing's side, and splashes in abeam")
        got.append((tn, len(tubes)))
    return got


def fra_tail_faces(yard):
    """Her low tail overhangs: over its last metres the rows of her side lean aft as they rise (her counter), so that the skin's
    faces there look down and aft. `Model.skin` turns each face to look away from the line through its rings' middles, and
    there, above that line's first point, it turned them to look up and in (the review of 2026-11-25: her tail ended in a dark
    bevel, flat planes meeting at a hard line; they were faces turned inside out, folded 170 degrees against their
    neighbours). Each of her side's faces there is turned to look away from her middle line, as all the rest of her side do."""
    m, h = yard.m, yard.h
    skin_ = {m.paint_at[p] for p in ("hull", "hull.side", "boot", "antifoul") if p in m.paint_at}
    parts_ = {m.part_at[p] for p in ("aft", "fore") if p in m.part_at}
    turned = 0
    for k, f in enumerate(m.faces):
        if m.fpaint[k] not in skin_ or m.fpart[k] not in parts_:
            continue
        vs = [m.verts[j] for j in f]
        if max(v.x for v in vs) > h.x_aft + 3.0:
            continue
        mid = sum((Vector(v) for v in vs), Vector()) / len(vs)
        n = Vector()
        for i in range(len(vs)):
            a, b = vs[i], vs[(i + 1) % len(vs)]
            n += Vector(((a.y - b.y) * (a.z + b.z), (a.z - b.z) * (a.x + b.x), (a.x - b.x) * (a.y + b.y)))
        if n.length < 1e-12 or abs(mid.y) < 0.01:
            continue
        n.normalize()
        if n.y * mid.y < 0.0 and abs(n.y) > 0.1:
            m.faces[k] = tuple(reversed(f))
            turned += 1
    return turned


def fra_windows(yard, frames):
    """The openings in her casing's sides that her tube mounts train out through (the historian, 2026-11-25; the review of
    2026-11-25): at each mount, on each side, her side open from the crease at her casing's foot to just under her deck's edge
    over the whole sweep of the tubes (`fra_reach`: a 6.6 m tube swinging in a casing 3.4 m wide stood out through her
    plating for most of its train when the window was 2.4 m long), cut on her side's own rows and across her frames where the
    sweep ends. Each opening's edges are the plate's cut thickness in her casing's paint, a riveted doubling frame 8 cm wide
    round it on her side and its corners rounded; behind it a dark grey recess (`recess`, not the slots' unlit `hole`: the
    sea's light shows the tubes in it), its floor under the tubes, its roof under her deck, a bulkhead at each end beyond the
    tubes' reach. Returns [(x from, x to, z top, z foot)] of each, for the weathering to keep clear of."""
    m, h = yard.m, yard.h
    if not m.fine:
        return []
    skin_paints = {m.paint_at[p] for p in ("hull", "hull.side") if p in m.paint_at}
    seam_paint = m.paint_at.get("seam")
    halves = {m.part_at["fore"], m.part_at["aft"]}
    rows = lambda x_: (FraHull.BOOT + (h.deck_z(x_) - FraHull.BOOT) * FraHull.SH_SHARE, FraHull.BOOT + (h.deck_z(x_) - FraHull.BOOT) * 0.93)
    boxes, out = [], []
    for name, f_, tubes in FRA_MOUNTS:
        xc = fra_x(f_)
        r_max, S = fra_reach(tubes)
        boxes.append((xc - S, xc + S, xc, r_max))
    # (the faces of her side over the band of each opening: wholly inside it they go; across its end they are cut at the end)
    at_ = lambda q: (round(q.x, 4), round(q.y, 4), round(q.z, 4))
    new_pt = {}

    def cut_pt(a, b, x_):                                      # (the point where an edge crosses the end of an opening, shared by both faces on it)
        k_ = (min(a, b), max(a, b), round(x_, 4))
        if k_ not in new_pt:
            va, vb = m.verts[a], m.verts[b]
            t = (x_ - va.x) / (vb.x - va.x)
            m.verts.append(va.lerp(vb, t))
            m.vcoat.append(-1)
            m.vblend.append(0.0)
            m.vsoot.append(0.0)
            new_pt[k_] = len(m.verts) - 1
        return new_pt[k_]

    def clip(f, x_, keep_lo):                                  # (the part of a face on one side of x = x_, as a list of point numbers)
        res = []
        for i in range(len(f)):
            a, b = f[i], f[(i + 1) % len(f)]
            ia = (m.verts[a].x <= x_) == keep_lo
            ib = (m.verts[b].x <= x_) == keep_lo
            if ia:
                res.append(a)
            if ia != ib:
                res.append(cut_pt(a, b, x_))
        return res
    drop, add_faces, holes_ = set(), [], []                    # (holes_: what is cut away, as polygons of points, with its box)
    for i, f in enumerate(list(m.faces)):
        if m.fpart[i] not in halves or not (m.fpaint[i] in skin_paints or m.fpaint[i] == seam_paint):
            continue
        xs_ = [m.verts[j].x for j in f]
        cen = sum((m.verts[j] for j in f), Vector()) / len(f)
        if abs(cen.y) < 0.6:
            continue
        for k, (xa, xb, xc, r_max) in enumerate(boxes):
            if max(xs_) <= xa + 1e-4 or min(xs_) >= xb - 1e-4:
                continue
            zc_, zt_ = rows(cen.x)
            seam_ = m.fpaint[i] == seam_paint
            if seam_:
                if not (zc_ - 0.05 < cen.z < zt_ + 0.01):
                    break
            elif not (zc_ + 0.004 < cen.z < zt_ - 0.004):
                break
            drop.add(i)
            inner = list(f)
            for x_, lo_ in ((xa, True), (xb, False)):          # (what lies beyond each end stays, cut at the end)
                if min(m.verts[j].x for j in inner) < x_ < max(m.verts[j].x for j in inner):
                    kept = clip(inner, x_, lo_)
                    if len(kept) >= 3:
                        add_faces.append((tuple(kept), i))
                    inner = clip(inner, x_, not lo_)
                elif (max(m.verts[j].x for j in inner) <= x_ + 1e-4) == lo_:
                    add_faces.append((tuple(inner), i))
                    inner = []
                    break
            if inner and not seam_:
                holes_.append((inner, k, 1.0 if cen.y > 0 else -1.0))
            break
    keep = [i for i in range(len(m.faces)) if i not in drop]
    extra = [(f, m.fpaint[i], m.fpart[i], m.fsmooth[i]) for f, i in add_faces]
    for name_ in ("faces", "fpaint", "fpart", "fsmooth", "fcoat"):
        lst = getattr(m, name_)
        setattr(m, name_, [lst[i] for i in keep])
    for f, pa_, pt_, sm_ in extra:
        m.faces.append(f)
        m.fpaint.append(pa_)
        m.fpart.append(pt_)
        m.fsmooth.append(sm_)
        m.fcoat.append(False)
    # (the points of what was cut away that no face uses now: dropped, and the rest numbered afresh)
    used = sorted(set(j for f in m.faces for j in f))
    holes_pts = [[Vector(m.verts[j]) for j in poly] for poly, _, _ in holes_]
    if len(used) < len(m.verts):
        renum = {j: n_ for n_, j in enumerate(used)}
        m.verts = [m.verts[j] for j in used]
        for name_ in ("vcoat", "vblend", "vsoot"):
            lst = getattr(m, name_)
            setattr(m, name_, [lst[j] for j in used])
        m.faces = [tuple(renum[j] for j in f) for f in m.faces]
        m.lying = {renum[j]: v for j, v in m.lying.items() if j in renum}
    # (the edges round each opening: those of what was cut away that no other cut-away piece shares)
    edges = {}
    for poly, (_, k, hand) in zip(holes_pts, holes_):
        for a_, b_ in zip(poly, poly[1:] + poly[:1]):
            edges.setdefault(tuple(sorted((at_(a_), at_(b_)))), []).append((a_, b_, k, hand))
    rim = {}
    for users in edges.values():
        if len(users) == 1:
            a_, b_, k, hand = users[0]
            rim.setdefault((k, hand), []).append((a_, b_))
    INSET = 0.06
    for k, (xa, xb, xc, r_max) in enumerate(boxes):
        name, f_, tubes = FRA_MOUNTS[k]
        part = "fore" if xc > yard.break_x else "aft"
        zc0, zt0 = rows(xc)
        za = (zc0 + zt0) * 0.5
        r_top = max(r_ for _, r_, _ in tubes) + 0.03
        z_floor = min(zc0 - 0.02, za - r_top - 0.13)
        xw0, xw1 = xc - r_max - 0.05, xc + r_max + 0.05        # (the recess's bulkheads, clear of the tubes' reach)
        for hand in (PORT, STBD):
            inn = lambda q, hh=hand: Vector((q.x, q.y - hh * INSET, q.z))
            # (the plate's cut thickness round the opening, in her casing's paint, facing into the opening)
            for a_, b_ in rim.get((k, hand), []):
                mid_ = (a_ + b_) * 0.5
                zc_, zt_ = rows(mid_.x)
                aim = Vector((xc, mid_.y, (zc_ + zt_) * 0.5)) - mid_
                aim.y = 0.0
                if aim.length < 1e-6:
                    continue
                aim.normalize()
                m.use(yard.half(mid_.x))
                m.add([a_, b_, inn(b_), inn(a_)], [(0, 1, 2, 3)], "upper", False, lambda q, w=aim: w)
            # (the recess: its roof under her deck and its floor under the tubes, to its bulkheads; and from the sill down to the floor)
            m.use(part)
            xs = [xw0 + (xw1 - xw0) * i / 16.0 for i in range(17)]
            top = [inn(h.side(x_, rows(x_)[1], hand)[0]) for x_ in xs]
            sill = [inn(h.side(x_, rows(x_)[0], hand)[0]) for x_ in xs]
            m.add(sill + [Vector((q.x, q.y, z_floor)) for q in sill], [(i, i + 1, 17 + i + 1, 17 + i) for i in range(16)], "recess", False,
                  lambda q, hh=hand: Vector((0.0, -hh, 0.0)))
            if hand == PORT:
                top_p, sill_p = top, sill
        top_s = [Vector((q.x, -q.y, q.z)) for q in top_p]
        sill_s = [Vector((q.x, -q.y, q.z)) for q in sill_p]
        m.add(top_p + top_s, [(i, i + 1, 17 + i + 1, 17 + i) for i in range(16)], "recess", False, lambda q: -Z)
        m.add([Vector((q.x, q.y, z_floor)) for q in sill_p + sill_s], [(i, i + 1, 17 + i + 1, 17 + i) for i in range(16)], "recess", False, lambda q: Z)
        for j_, x_ in ((0, xw0), (16, xw1)):                   # (its bulkheads)
            ring_ = [Vector((x_, sill_p[j_].y, z_floor)), sill_p[j_], top_p[j_], top_s[j_], sill_s[j_], Vector((x_, sill_s[j_].y, z_floor))]
            m.add(ring_, [(0, 1, 4, 5), (1, 2, 3, 4)], "recess", False, lambda q, s_=(1.0 if j_ == 0 else -1.0): Vector((s_, 0.0, 0.0)))
        # (the doubling frame round each opening on her side, 8 cm wide and riveted, its corners rounded: a plate filling each
        #  corner of the cut outside a quarter round)
        for hand in (PORT, STBD):
            def on_side(x_, z_, off=0.0, hh=hand):
                p_, n_ = h.side(x_, z_, hh)
                return p_ + n_ * off, n_
            RC = 0.2
            for xe_, sx_ in ((xa, 1.0), (xb, -1.0)):
                for sz_, row_ in ((1.0, 0), (-1.0, 1)):
                    zz_ = rows(xe_)[row_]
                    cx_, cz_ = xe_ + sx_ * RC, zz_ + sz_ * RC
                    corner, n_c = on_side(xe_, zz_, 0.004)
                    pts_ = [corner]
                    for i in range(7):
                        a_ = math.radians(90.0 * i / 6.0)
                        px_ = cx_ - sx_ * RC * math.cos(a_)
                        pz_ = cz_ - sz_ * RC * math.sin(a_)
                        pts_.append(on_side(px_, pz_, 0.004)[0])
                    m.use(yard.half(xe_))
                    m.add(pts_, [(0, i, i + 1) for i in range(1, 7)], "upper", False, lambda q, w=n_c: w)
            # (the frame: along the top just over the opening, down each end just outside it; rivets along its middle)
            xs = [xa - 0.04 + (xb - xa + 0.08) * i / 40.0 for i in range(41)]
            line_ = [on_side(x_, rows(x_)[1] + 0.045, 0.008) for x_ in xs]
            m.use(yard.half(xc))
            m.strip([q for q, _ in line_], [n_ for _, n_ in line_], 0.04, "upper", 0.0)
            for xe_, sx_ in ((xa, -1.0), (xb, 1.0)):
                zc_, zt_ = rows(xe_)
                zs_ = [zc_ + 0.02 + (zt_ + 0.085 - zc_ - 0.02) * i / 8.0 for i in range(9)]
                line_ = [on_side(xe_ + sx_ * 0.045, z_, 0.008) for z_ in zs_]
                m.use(yard.half(xe_))
                m.strip([q for q, _ in line_], [n_ for _, n_ in line_], 0.04, "upper", 0.0)
                for z_ in zs_[1:-1:2]:
                    q_, n_ = on_side(xe_ + sx_ * 0.045, z_, 0.012)
                    m.disc(q_, n_, 0.011, "seam", 6)
            for x_ in xs[1:-1:3]:
                q_, n_ = on_side(x_, rows(x_)[1] + 0.045, 0.012)
                m.use(yard.half(x_))
                m.disc(q_, n_, 0.011, "seam", 6)
            # (and a sill plate along the tank's top just under the crease)
            line_ = [on_side(x_, rows(x_)[0] - 0.035, 0.008) for x_ in xs]
            m.use(yard.half(xc))
            m.strip([q for q, _ in line_], [n_ for _, n_ in line_], 0.03, "upper", 0.0)
        out.append((xa, xb, rows(xc)[1], rows(xc)[0]))
    return out


def fra_pocket(yard, anchor):
    """Her anchors' pockets, one each side at 0.03 of her length (the review of 2026-11-25: a rounded plaque with a light rim, a
    flat field and a flat black anchor 3 cm proud read from the battle camera as a road sign on her bow). A real recess 0.28 m
    deep, its mouth flush with her bow: her skin cut away on her side's own rows (0.34 to 0.6 of it, 0.69 m) and across her
    frames at its ends (0.86 m), its corners rounded by plates of her side's own paint; four inner walls, flat and painted by
    the way they face (the upper in shadow, `pocket.rim`; the lower lip lit, her side's paint; the ends `pocket`); its back
    `pocket`, the hawse pipe's dark round mouth at its top with a gunmetal lip; and housed in it a stockless anchor in
    `gunmetal`, solid: its shank 0.12 m square up into the hawse, its crown and two flukes 0.1 m thick filling the lower half.
    Returns {hand: (x from, x to, z of the lower lip, z of the upper)}, for the weathering to keep to."""
    m, h = yard.m, yard.h
    if not m.fine:
        return {}
    ax_, az_ = anchor
    skin_paints = {m.paint_at[p] for p in ("hull", "hull.side") if p in m.paint_at}
    fore = m.part_at["fore"]
    LO, HI, DEPTH = 0.34, 0.6, 0.28

    def row(x_, a_):
        return FraHull.BOOT + (h.deck_z(x_) - FraHull.BOOT) * a_
    in_band = [v for f, pa_, pt_ in zip(m.faces, m.fpaint, m.fpart) if pt_ == fore and pa_ in skin_paints for v in (m.verts[j] for j in f)
               if abs(v.x - ax_) < 1.5 and abs(v.y) > 0.1 and row(v.x, LO) - 0.01 < v.z < row(v.x, HI) + 0.01]
    xa, xb = ax_ - 0.44, ax_ + 0.42
    for _ in range(12):                                        # (its ends kept clear of her frames' points: else a sliver of a face is left)
        if any(abs(v.x - xa) < 0.03 for v in in_band):
            xa -= 0.01
        if any(abs(v.x - xb) < 0.03 for v in in_band):
            xb += 0.01
    at_ = lambda q: (round(q.x, 4), round(q.y, 4), round(q.z, 4))
    new_pt = {}

    def cut_pt(a, b, x_):
        k_ = (min(a, b), max(a, b), round(x_, 4))
        if k_ not in new_pt:
            va, vb = m.verts[a], m.verts[b]
            m.verts.append(va.lerp(vb, (x_ - va.x) / (vb.x - va.x)))
            m.vcoat.append(-1)
            m.vblend.append(0.0)
            m.vsoot.append(0.0)
            new_pt[k_] = len(m.verts) - 1
        return new_pt[k_]

    def clip(f, x_, keep_lo):
        res = []
        for i in range(len(f)):
            a, b = f[i], f[(i + 1) % len(f)]
            ia, ib = (m.verts[a].x <= x_) == keep_lo, (m.verts[b].x <= x_) == keep_lo
            if ia:
                res.append(a)
            if ia != ib:
                res.append(cut_pt(a, b, x_))
        return res
    drop, add_faces, holes_ = set(), [], []
    for i, f in enumerate(list(m.faces)):
        if m.fpart[i] != fore or m.fpaint[i] not in skin_paints:
            continue
        xs_ = [m.verts[j].x for j in f]
        if max(xs_) <= xa + 1e-4 or min(xs_) >= xb - 1e-4:
            continue
        cen = sum((m.verts[j] for j in f), Vector()) / len(f)
        if abs(cen.y) < 0.1 or not (row(cen.x, LO) + 0.004 < cen.z < row(cen.x, HI) - 0.004):
            continue
        drop.add(i)
        inner = list(f)
        for x_, lo_ in ((xa, True), (xb, False)):
            if min(m.verts[j].x for j in inner) < x_ < max(m.verts[j].x for j in inner):
                kept = clip(inner, x_, lo_)
                if len(kept) >= 3:
                    add_faces.append((tuple(kept), i))
                inner = clip(inner, x_, not lo_)
            elif (max(m.verts[j].x for j in inner) <= x_ + 1e-4) == lo_:
                add_faces.append((tuple(inner), i))
                inner = []
                break
        if inner:
            holes_.append((inner, 1.0 if cen.y > 0 else -1.0))
    keep = [i for i in range(len(m.faces)) if i not in drop]
    extra = [(f, m.fpaint[i], m.fpart[i], m.fsmooth[i]) for f, i in add_faces]
    for name_ in ("faces", "fpaint", "fpart", "fsmooth", "fcoat"):
        lst = getattr(m, name_)
        setattr(m, name_, [lst[i] for i in keep])
    for f, pa_, pt_, sm_ in extra:
        m.faces.append(f)
        m.fpaint.append(pa_)
        m.fpart.append(pt_)
        m.fsmooth.append(sm_)
        m.fcoat.append(False)
    holes_pts = [([Vector(m.verts[j]) for j in poly], hand) for poly, hand in holes_]
    used = sorted(set(j for f in m.faces for j in f))
    if len(used) < len(m.verts):
        renum = {j: n_ for n_, j in enumerate(used)}
        m.verts = [m.verts[j] for j in used]
        for name_ in ("vcoat", "vblend", "vsoot"):
            lst = getattr(m, name_)
            setattr(m, name_, [lst[j] for j in used])
        m.faces = [tuple(renum[j] for j in f) for f in m.faces]
        m.lying = {renum[j]: v for j, v in m.lying.items() if j in renum}
    # (the mouth: the edges of what was cut away that no other cut-away piece shares)
    edges = {}
    for poly, hand in holes_pts:
        for a_, b_ in zip(poly, poly[1:] + poly[:1]):
            edges.setdefault(tuple(sorted((at_(a_), at_(b_)))), []).append((a_, b_, hand))
    rims = {PORT: [], STBD: []}
    for users in edges.values():
        if len(users) == 1:
            a_, b_, hand = users[0]
            rims[hand].append((a_, b_))

    def obox(c, t_, u_, n_, half, paint):
        """A solid box on the axes t_, u_, n_ (half its size along each), flat-faced."""
        vs = [c + t_ * (sa * half[0]) + u_ * (sb * half[1]) + n_ * (sc * half[2]) for sa in (-1, 1) for sb in (-1, 1) for sc in (-1, 1)]
        m.add(vs, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], paint, False, lambda q, c=c: q - c)

    def slab(poly, base, t_, u_, n_, d0, d1, paint):
        """A flat plate: a polygon (along t_, u_ from base) d0 to d1 out along n_."""
        k_ = len(poly)
        vs = [base + t_ * a_ + u_ * b_ + n_ * d_ for d_ in (d0, d1) for a_, b_ in poly]
        mid_ = sum(vs, Vector()) / len(vs)
        faces_ = [tuple(range(k_)), tuple(range(k_, 2 * k_))] + [(i, (i + 1) % k_, k_ + (i + 1) % k_, k_ + i) for i in range(k_)]
        m.add(vs, faces_, paint, False, lambda q, c=mid_: q - c)
    out = {}
    m.use("fore")
    for hand in (PORT, STBD):
        segs = rims[hand]
        if not segs:
            continue
        pts_ = [q for s_ in segs for q in s_]
        c0 = sum(pts_, Vector()) / len(pts_)
        p_c, n_c = h.side(c0.x, c0.z, hand)
        u_ = (Z - n_c * Z.dot(n_c)).normalized()
        t_ = u_.cross(n_c).normalized()
        if t_.x < 0:
            t_ = -t_

        def inplane(q, p_c=p_c, n_c=n_c):
            d_ = q - p_c
            return d_ - n_c * d_.dot(n_c)

        def back(q, p_c=p_c, n_c=n_c):
            return p_c - n_c * DEPTH + inplane(q) * 0.9

        def wall_paint(mid, nrm):
            return "pocket.rim" if nrm.z < -0.55 else "hull" if nrm.z > 0.55 else "pocket"
        for a_, b_ in segs:                                    # (its walls: from each edge of the mouth back to the back)
            m.add([a_, b_, back(b_), back(a_)], [(0, 1, 2, 3)], wall_paint, False, lambda q, f=inplane: -f(q))
        # (its back: the mouth's own outline, in order, drawn in a little and set back)
        nxt = {}
        for a_, b_ in segs:
            nxt.setdefault(at_(a_), []).append(b_)
            nxt.setdefault(at_(b_), []).append(a_)
        loop, prev = [segs[0][0]], None
        while len(loop) < len(segs) + 1:
            here = loop[-1]
            cand = [q for q in nxt.get(at_(here), []) if prev is None or at_(q) != at_(prev)]
            if not cand:
                break
            prev = here
            loop.append(cand[0])
            if at_(cand[0]) == at_(loop[0]):
                break
        loop = loop[:-1] if at_(loop[-1]) == at_(loop[0]) else loop
        bk = [back(q) for q in loop]
        bc = sum(bk, Vector()) / len(bk)
        m.add(bk + [bc], [(i, (i + 1) % len(bk), len(bk)) for i in range(len(bk))], "pocket", False, lambda q, n=n_c: n)
        hw_b = max(abs((q - bc).dot(t_)) for q in bk)
        hh_b = max(abs((q - bc).dot(u_)) for q in bk)
        # (its corners rounded: a plate of her side's paint over each corner of the cut, outside a quarter round)
        RC = 0.11
        for xe_, sx_ in ((xa, 1.0), (xb, -1.0)):
            for a_r, sz_ in ((LO, 1.0), (HI, -1.0)):
                zz_ = row(xe_, a_r)
                cx_, cz_ = xe_ + sx_ * RC, zz_ + sz_ * RC
                corner, n_k = h.side(xe_, zz_, hand)
                pts_k = [corner + n_k * 0.004]
                for i in range(7):
                    a_ = math.radians(90.0 * i / 6.0)
                    q_, nq_ = h.side(cx_ - sx_ * RC * math.cos(a_), cz_ - sz_ * RC * math.sin(a_), hand)
                    pts_k.append(q_ + nq_ * 0.004)
                m.add(pts_k, [(0, i, i + 1) for i in range(1, 7)], "hull" if a_r == LO else "hull.side", False, lambda q, w=n_k: w)
        # (the hawse pipe's mouth at its top: dark, with a gunmetal lip)
        hz_ = hh_b - 0.11
        hc_ = bc + u_ * hz_
        m.disc(hc_ + n_c * 0.004, n_c, 0.085, "hole", 14)
        m.lathe(hc_, n_c, [(0.0, 0.1), (0.03, 0.1), (0.03, 0.085)], "gunmetal", 14, caps=(False, False))
        # (the anchor: shank, crown and flukes, its back against the back of the pocket)
        sb_ = -0.15
        obox(bc + u_ * ((hz_ + sb_) * 0.5) + n_c * 0.066, t_, u_, n_c, (0.06, (hz_ - sb_) * 0.5, 0.06), "gunmetal")
        obox(bc + u_ * (sb_ - 0.03) + n_c * 0.06, t_, u_, n_c, (min(0.17, hw_b * 0.45), 0.055, 0.05), "gunmetal")
        for s_ in (-1.0, 1.0):
            fl_ = [(s_ * 0.07, sb_ - 0.085), (s_ * min(0.3, hw_b - 0.06), sb_ + 0.0), (s_ * min(0.28, hw_b - 0.08), sb_ + 0.17), (s_ * 0.17, sb_ + 0.11)]
            if s_ < 0:
                fl_ = fl_[::-1]
            slab(fl_, bc, t_, u_, n_c, 0.012, 0.112, "gunmetal")
        out[hand] = (xa, xb, row(ax_, LO), row(ax_, HI))
    return out


def fra_planes(yard):
    """Her planes (the historian, 2026-11-25): the fore pair at 0.07-0.09 of her length, hinged low on her bow's flanks 0.45
    m over the water, each blade 2.0 m long and 1.0 m wide, housed folded up flat against her casing on the surface
    (`planes.bow.port`, `planes.bow.starboard`: plus swings each down and out, the angle returned rigs it out level; the
    pair tilts together on `planes.bow`); the after pair at 0.95-0.97 under water, 5.6 m from tip to tip, 1.2 m wide.
    Returns the angle that rigs a fore plane out."""
    m, h = yard.m, yard.h
    fine = m.fine
    px = fra_x(0.08)
    pz, span, chord = 0.45, 2.0, 1.0
    bow = m.part("planes.bow", yard.half(px), (px, 0, pz), axis=(0, -1, 0), limits=[-25, 25], kind="turn",
                 note="the fore planes, port and starboard together: plus turns their fore edges up (they work only rigged out: planes.bow.port, planes.bow.starboard)")
    rig = 80.0
    for hand, side_ in ((PORT, "port"), (STBD, "starboard")):
        p, n = h.side(px, pz, hand)
        q, _ = h.side(px, pz + span, hand)
        mid_z = pz + span * 0.5
        t_ = (h.side(px + 0.6, mid_z, hand)[0] - h.side(px - 0.6, mid_z, hand)[0]).normalized()
        hinge = p + n * 0.07
        rise = (q - p).normalized()
        rise = (rise - t_ * rise.dot(t_)).normalized()
        rig = 90.0 + math.degrees(math.atan2(-hand * rise.y, rise.z))
        m.use(yard.half(px))
        m.lathe((px, p.y - hand * 0.05, pz), (0, hand, 0), [(0.0, 0.17), (0.08, 0.17), (0.1, 0.13)], "upper", 16 if fine else 6)
        m.use(bow)
        m.rod((px, p.y - hand * 0.08, pz), hinge, 0.08, "steel", sides=12 if fine else 6)
        m.rod(hinge - t_ * 0.22, hinge + t_ * 0.22, 0.07, "steel", sides=12 if fine else 6)
        name = m.part(f"planes.bow.{side_}", bow, tuple(hinge), axis=tuple(-t_ * hand), limits=[0, 95], kind="turn",
                      note="a fore plane: housed folded up flat against her flank (0) on the surface; plus swings it down and out to dive (see the clips for the angle that rigs it out level)")
        m.use(name)
        root = hinge + rise * 0.05
        if fine:
            fin(m, root, rise, t_, span, chord, 0.1, "hull.side", tip=0.75, lead=0.5)
            m.rod(hinge + rise * 0.02 - t_ * 0.38, hinge + rise * 0.02 + t_ * 0.45, 0.042, "steel", sides=8)
        else:
            mid = hinge + rise * (span * 0.5 + 0.05)
            m.box(mid + X * 0.1, (chord, 0.1, span), "hull.side")
    sx, sz, chord = fra_x(0.96), -1.7, 1.2
    aft = m.part("planes.stern", yard.half(sx), (sx, 0, sz), axis=(0, -1, 0), limits=[-25, 25], kind="turn",
                 note="the after planes, port and starboard together: plus turns their fore edges up")
    m.use(aft)
    u = h.u_of(sx)
    for hand in (PORT, STBD):
        lo, hi = -1.0, 0.0
        for _ in range(24):
            w = (lo + hi) * 0.5
            if h.point(u, w, hand).z < sz:
                lo = w
            else:
                hi = w
        y0 = abs(h.point(u, (lo + hi) * 0.5, hand).y)
        out_ = 2.8 - y0
        if fine:
            fin(m, Vector((sx, hand * max(y0 - 0.12, 0.05), sz)), (0, hand, 0), X, out_ + 0.12, chord, 0.13, "antifoul", tip=0.72, lead=0.5)
        else:
            m.box((sx, hand * (y0 + out_ * 0.5 - 0.1), sz), (chord, out_, 0.13), "antifoul")
    return round(rig, 1)


def fra_tubes(yard, below):
    """Her four 550 mm bow tubes, two over two inside her hull: nothing shows but each muzzle's shutter, an oval outline in her
    skin 1.0 to 2.5 m under water. She has no stern tubes. Returns (bow, stern)."""
    m, h = yard.m, yard.h
    x_ = fra_x(0.018)
    u = h.u_of(x_)
    for k in range(4):
        hand = PORT if k % 2 == 0 else STBD
        zz = (-1.34, -2.16)[k // 2]
        p, n = below(u, zz, hand)
        m.use("fore")
        if m.fine:
            t = Z.cross(n).normalized()
            v = n.cross(t).normalized()
            if v.z < 0:
                v = -v
            ring = [p + n * 0.012 + t * (0.4 * math.cos(2 * math.pi * i / 22)) + v * (0.34 * math.sin(2 * math.pi * i / 22)) for i in range(23)]
            m.strip(ring, [n] * 23, 0.022, "seam", 0.0)
        m.socket(f"torpedo.bow.{k + 1}", p + X * 1.0, (1, 0, 0), "fore", "a torpedo leaves her bow here, under water: only a track of bubbles shows")
    return 4, 0


def fra_stern(yard):
    """Under her stern: two three-bladed screws 2.0 m across at 0.93 of her length on short shafts in bossings, a bracket each;
    her single balanced rudder 2.5 m tall at 0.985, above and abaft her after planes."""
    m, h = yard.m, yard.h
    fine = m.fine
    xs, zs, r = fra_x(0.93), -2.0, 1.0
    # (the shaft's line far enough out that the blades clear her skin)
    u = h.u_of(xs)
    reach = 0.0
    for zz in (zs - 0.9, zs - 0.45, zs, zs + 0.45, zs + 0.9):
        if zz > -0.1:
            continue
        lo, hi = -1.0, 0.0
        for _ in range(24):
            w = (lo + hi) * 0.5
            if h.point(u, w, PORT).z < zz:
                lo = w
            else:
                hi = w
        reach = max(reach, abs(h.point(u, (lo + hi) * 0.5, PORT).y) + math.sqrt(max(0.0, r * r - (zz - zs) ** 2)) * 0.98)
    yo = max(1.2, reach + 0.12)
    for k, hand in enumerate((PORT, STBD)):
        y = hand * yo
        m.use("aft")
        m.rod((xs + 5.5, hand * 0.8, zs + 0.4), (xs + 0.75, y, zs), 0.3, "antifoul", rb=0.18, sides=10 if fine else 6)     # (the bossing)
        m.rod((xs + 0.8, y, zs), (xs + 0.2, y, zs), 0.1, "steel", sides=8)
        for to in ((xs + 1.4, hand * 0.6, zs + 1.0), (xs + 1.3, hand * 0.45, zs - 0.4)):
            m.rod((xs + 0.95, y, zs), to, 0.08, "antifoul", sides=5)
        name = m.part(f"screw.{k + 1}", "aft", (xs, y, zs), axis=(1 if hand == PORT else -1, 0, 0), kind="spin",
                      note="a screw: turns while she is under way (outward-turning, about two turns a second at speed)")
        m.use(name)
        m.lathe((xs + 0.24, y, zs), -X, [(0.0, 0.2), (0.4, 0.16), (0.66, 0.04)], "brass", 10 if fine else 6)
        for b in range(3):
            ang = 2.0 * math.pi * b / 3.0 + 0.3 + k * 1.1
            along = Vector((0, math.cos(ang), math.sin(ang)))
            across = Vector((1, 0, 0)).cross(along)
            rings = []
            for sh, chord, twist in ((0.2, 0.28, 58.0), (0.47, 0.52, 40.0), (0.8, 0.46, 28.0), (1.0, 0.16, 22.0)):
                t = math.radians(twist) * (1 if hand == PORT else -1)
                flat = across * math.cos(t) + X * math.sin(t)
                upn = flat.cross(along)
                mid = Vector((xs, y, zs)) + along * r * sh
                rings.append([mid + flat * (math.cos(2 * math.pi * j / 6) * chord * r * 0.5) + upn * (math.sin(2 * math.pi * j / 6) * 0.035 * r) for j in range(6)])
            m.skin(rings, "brass", (True, True))
        m.socket(f"wash.{k + 1}", (xs - 1.0, y, 0.0), (-1, 0, 0), "ship", "over a screw: the churned water rises here")
    xl = fra_x(0.985)
    name = m.part("rudder", "aft", (xl, 0.0, 0.2), axis=(0, 0, -1), limits=[-35, 35], kind="turn", note="the rudder: plus is helm to starboard")
    m.use(name)
    plan = [(xl + 0.4, 0.0), (xl + 0.2, 0.12), (xl - 0.35, 0.13), (xl - 1.1, 0.025), (xl - 1.1, -0.025), (xl - 0.35, -0.13), (xl + 0.2, -0.12)]
    m.prism(plan, -2.45, -0.05, "antifoul", bottom=True, smooth=False)
    m.rod((xl, 0.0, -0.1), (xl, 0.0, 0.35), 0.08, "steel", sides=8)


def fra_bow(yard):
    """Her stem head (the historian, 2026-11-25): no net cutter; the jumping wire's fitting, a short post 0.3 m high on the
    edge of her casing at its head, 3.5 m over the water, with its shackle; a stem bar down her stem to the water. Returns
    the wire's end."""
    m, h = yard.m, yard.h
    fine = m.fine
    xs = fra_x(0.008)
    zs = yard.deck(xs) - 0.05
    m.use("fore")
    base = Vector((xs, 0.0, zs))
    top = Vector((xs - 0.06, 0.0, 3.5))
    m.rod(base, top, 0.06, "upper", rb=0.045, sides=8 if fine else 4)
    m.box((xs - 0.25, 0.0, zs + 0.03), (0.7, 0.1, 0.08), "upper", pitch=-4.0)
    if fine:
        m.rod(top + Vector((-0.05, 0, -0.04)), top + Vector((0.06, 0, 0.06)), 0.035, "steel", sides=6)
        pts_, nrm_ = [], []
        for k in range(9):
            z_ = 3.05 - 2.95 * k / 8.0
            x_ = _pchip(h.stem, z_)
            pts_.append(Vector((x_, 0.0, z_)))
            d_ = (_pchip(h.stem, z_ + 0.05) - _pchip(h.stem, z_ - 0.05)) / 0.1
            nrm_.append(Vector((1.0, 0.0, -d_)).normalized())
        m.strip(pts_, nrm_, 0.03, "steel", 0.008)
    return top + Vector((0.0, 0.0, 0.03))


def fra_deck(yard, crown, tw, anchor, gx, soot):
    """What stands on her casing (the historian, 2026-11-25): the inclined torpedo loading hatch at 0.12 of her length and a
    round access hatch at 0.22; the battery's ventilation mushroom at 0.58 and the engine room's hatch at 0.62; a small hatch
    and the capstan at 0.88; the small bollards and a fairlead each side at her stem head; her two anchors housed in their
    pockets, one each side at 0.03, 1.6 m over the water, their hawses on deck; low stanchions with a wire guard rail along
    both edges of her fore casing (0.10-0.30) and her after casing (0.55-0.72); and the two low louvred mufflers of her
    diesels on her casing's sides at the waterline, 0.82-0.86, sooty and rusty. `soot` gathers the points of what is
    sooted, with how much."""
    m, h = yard.m, yard.h
    fine = m.fine

    def hatch_long(x, y, long, wide, tilt):
        m_ = yard.on(x)
        z = crown(x)
        m_.box((x, y, z + 0.06), (long + 0.14, wide + 0.14, 0.12), "upper", pitch=tilt)
        m_.box((x, y, z + 0.13), (long, wide, 0.04), "deck", pitch=tilt)
        if fine:
            for s_ in (-0.3, 0.3):
                m_.rod((x - long * 0.5 - 0.02, y + s_, z + 0.12), (x - long * 0.5 + 0.12, y + s_, z + 0.12), 0.03, "steel", sides=6)
            m_.box((x + long * 0.35, y, z + 0.16), (0.04, 0.22, 0.04), "steel")

    def hatch_round(x, y, r=0.4):
        m_ = yard.on(x)
        z = crown(x)
        m_.lathe((x, y, z - 0.02), Z, [(0.0, r), (0.14, r), (0.17, r - 0.06)], "upper", 16 if fine else 6)
        if fine:
            m_.lathe((x, y, z + 0.13), Z, [(0.0, 0.03), (0.06, 0.03), (0.06, 0.12), (0.09, 0.12)], "steel", 10)
    hatch_long(fra_x(0.12), 0.0, 2.0, 0.8, 10.0)
    hatch_round(fra_x(0.22), 0.0)
    hatch_long(fra_x(0.62), 0.0, 1.5, 0.8, -6.0)
    hatch_round(fra_x(0.875), 0.0, 0.32)
    # the battery's ventilation mushroom: a stalk and a broad cap, its slot under the cap's rim
    vx = fra_x(0.58)
    m_ = yard.on(vx)
    z = crown(vx)
    m_.lathe((vx, 0.0, z - 0.02), Z, [(0.0, 0.2), (0.1, 0.2), (0.14, 0.15), (0.5, 0.15)], "upper", 14 if fine else 6)
    m_.lathe((vx, 0.0, z + 0.46), Z, [(0.0, 0.12), (0.03, 0.34), (0.09, 0.36), (0.14, 0.3), (0.18, 0.06)], "upper", 18 if fine else 6)
    if fine:
        m_.lathe((vx, 0.0, z + 0.44), Z, [(0.0, 0.16), (0.04, 0.16)], "black", 14, caps=(False, False))
    # the capstan
    cx = fra_x(0.89)
    yard.on(cx).lathe((cx, 0, crown(cx)), Z, [(0.0, 0.26), (0.08, 0.2), (0.28, 0.18), (0.32, 0.25), (0.38, 0.23)], "gunmetal", 14 if fine else 6)
    # the small bollards and the fairleads at her stem head
    xb = fra_x(0.05)
    yard.bollards(xb, 0.0, yard.deck(xb), k=0.32, sides=12 if fine else 6, paint="deck")
    if fine:
        xf = fra_x(0.065)
        for hand in (PORT, STBD):
            e = h.side(xf, h.deck_z(xf), hand)[0]
            m.use("fore")
            m.box((xf, hand * (abs(e.y) - 0.1), yard.deck(xf) + 0.07), (0.32, 0.08, 0.14), "deck")
            m.box((xf, hand * (abs(e.y) - 0.1), yard.deck(xf) + 0.15), (0.32, 0.18, 0.03), "deck")
    # her two anchors, housed in their pockets in her bows (`fra_pocket`: a recess cut in her skin, the anchor solid in it, its
    # shank up into the hawse) and their hawses on deck: a gunmetal collar round each pipe's mouth, dark only inside it (the
    # review of 2026-11-25: black discs with a dark steel ring read as rubber rings lying on her deck)
    ax_, az_ = anchor
    for hand in (PORT, STBD):
        p, n = h.side(ax_, az_, hand)
        m.use("fore")
        if fine:
            hx_ = ax_ - 0.35
            hy = hand * (h.half_at(hx_) - 0.3)
            zh_ = yard.deck(hx_)
            m.lathe((hx_, hy, zh_ - 0.02), Z, [(0.0, 0.2), (0.05, 0.2), (0.075, 0.17), (0.085, 0.125), (0.075, 0.11)], "gunmetal", 16, caps=(False, False))
            m.skin([[Vector((hx_ + 0.11 * math.cos(2.0 * math.pi * k / 14), hy + 0.11 * math.sin(2.0 * math.pi * k / 14), z_)) for k in range(14)]
                    for z_ in (zh_ - 0.06, zh_ + 0.075)], "pocket.rim", inside=True)                              # (the pipe, seen from inside)
            m.disc((hx_, hy, zh_ - 0.055), Z, 0.112, "hole", 14)
            m.rod((hx_ + 0.03, hy, zh_ - 0.05), (hx_ - 0.04, hy, zh_ + 0.05), 0.022, "gunmetal", sides=6)          # (a link of her cable in its mouth)
        else:
            slot(m, p, n, 0.88, 0.8, lift=0.012)
        yard.rust_at.append((p.x, p.y, p.z - 0.3, 1.5))
    # her guard rails: low stanchions and a wire, along both edges of her fore casing and her after casing
    yard.rails(fra_x(0.30), fra_x(0.10), inset=0.12, every=1.5, high=0.75)
    yard.rails(fra_x(0.72), fra_x(0.55), inset=0.12, every=1.5, high=0.75)
    # the mufflers of her diesels: low louvred boxes on her casing's sides at the waterline, sooty and rusty
    if fine:
        for hand in (PORT, STBD):
            xm_ = fra_x(0.84)
            p, n = h.side(xm_, 0.5, hand)
            yaw_ = math.degrees(math.atan2(n.y, n.x)) + 90.0
            t_ = Z.cross(n).normalized()
            m.use(yard.half(xm_))
            first = len(m.verts)
            m.box(p + n * 0.12 + Z * 0.0, (1.8, 0.26, 0.42), "upper", yaw=yaw_)
            m.box(p + n * 0.12 + Z * 0.22, (1.86, 0.3, 0.035), "upper", yaw=yaw_)
            for k in range(11):                                # (its louvres, each a slat leaning out)
                m.box(p + n * 0.255 + t_ * (-0.75 + k * 0.15) + Z * 0.0, (0.035, 0.03, 0.34), "steel", yaw=yaw_)
            for e in (-1.0, 1.0):                              # (its two brackets to her side)
                m.box(p + n * 0.05 + t_ * e * 0.8 - Z * 0.17, (0.08, 0.14, 0.08), "upper", yaw=yaw_)
            for v in m.verts[first:]:
                soot.append((v, 0.55 + 0.25 * math.sin(v.x * 4.0 + v.z * 7.0), 0.35))


def submarine(tag, fine=True, hull_hex=None, group=1, year=None, small_arms=True, radar=None, holes=None):
    """A submarine: a round hull low in the water under a narrow casing, a conning tower, a gun on deck, planes fore and aft.

    For Britain's T class (`tag` "UK") also: `group` 1 (the default: the bulbous bow, the tubes beside the tower firing
    forward, none aft) or 3 (a fine stem with the bow tubes in cheeks set back, the tubes abaft the tower firing aft, one
    in her stern); `year`, the year her fittings are of (1942 for Group 1, 1943 for Group 3 unless given): before 1942
    an open rail at the back of her bridge and a machine gun on each quarter (`small_arms` False: unshipped, as they
    often were), from 1942 the round bandstand with its Oerlikon; `radar` "286" (the fixed aerial some boats had from
    1942) or "291" (the turning one, from 1943, which is the default from 1943).

    For Japan's boat (`tag` "JAP"): `year` 1944 (and `radar` "22") gives her fit from mid 1944, `Submarine_JAP_1944`:
    the Type 22 radar's horns at her bridge's front, the E27's hoop, a single 25 mm on her bridge and another on her after
    casing, and more rust (`kd_late_fit`).

    For Italy's ocean boat (`tag` "ITA"), the Marconi class as built: her tall round-fronted tower (`ita_tower`), her
    100 mm/47 before it (`ita_gun`), her two twin 13.2 mm on the tower, raised for action; her coats by the month (the
    light grey of 1939-40 with her code letters, then the Atlantic dark grey).

    For the Soviet S class, Series IX-bis (`tag` "SOV"): her casing on saddle tanks (`SovHull`), her rounded raked fence
    stepping down abaft into the after gun deck with its 45 mm (`sov_tower`, `sov_45mm`), the 100 mm/51 before it
    (`sov_gun`), her two folding W/T masts with the jumping wire over their heads (`sov_masts`), her number on her fence;
    her coats by the month (the light grey she came into the war in, then her wartime grey).

    For France's 1,500-ton ocean boat, the Redoutable class (`tag` "FRA"): her casing on saddle tanks (`FraHull`), her
    stepped tower, the open bridge forward and the periscope fairing aft, with the twin 13.2 mm on its after platform
    (`fra_tower`, `fra_hotchkiss`), the 100 mm/45 well before it (`fra_gun`), her two trainable tube mounts in her casing
    firing out through the windows in its sides (`fra_mounts`, `fra_windows`), her telescopic masts with the jumping wire
    over their heads; her coats by the month (her pennant number, then none, then the tricolour panels of 1940-42).

    `holes`: rows of free-flooding holes along the plain boat's casing in place of her own (`rows` below: how each is
    written), for the boats of other navies that stand on her hull (navysubs.py)."""
    # the plain boat: 80 m by 7
    c = dict(name="Submarine", title="Submarine (our own model)", hull=dict(L=80.0, B=7.0, D=1.8, T=4.6, sheer=0.9, rake=2.5, counter=1.5, flare=0.0, fine=1.9, full=0.6, bilge=2.0, tumble=0.5, wl_fore=0.7),
             tower=(4.0, -4.5, 2.7), gun=14.0, gun_aft=None, aa=-6.5, tubes=(4, 2))
    if tag == "GER":      # 67 m by 6.2: a small tower with a railed gun platform abaft it, the gun before it
        c.update(name="Submarine_GER", title="Submarine, German layout (our own model)", hull=dict(L=67.0, B=6.2, D=1.5, T=4.7, sheer=0.8, rake=2.2, counter=1.4, flare=0.0, fine=1.9, full=0.6, bilge=2.0, tumble=0.48, wl_fore=0.7),
                 tower=(3.4, -3.2, 2.5), gun=11.5, aa=-5.4, tubes=(4, 1))
    elif tag == "USA":    # 95 m by 8.3: a long high casing, a tall narrow tower with its periscope shears, a gun abaft it
        c.update(name="Submarine_USA", title="Submarine, American layout (our own model)", hull=dict(L=95.0, B=8.3, D=2.4, T=4.6, sheer=1.4, rake=3.0, counter=1.6, flare=0.0, fine=1.8, full=0.62, bilge=2.0, tumble=0.56, wl_fore=0.7),
                 tower=(6.0, -5.0, 2.9), gun=None, gun_aft=-13.0, aa=8.2, tubes=(6, 4))
    elif tag == "UK":     # 83.8 m by 8.1, the T class: a swollen bow round two external tubes, saddle tanks, the 4-inch gun on a raised platform built onto her tower's front
        group = 1 if group == 1 else 3
        year = year or (1942 if group == 1 else 1943)
        name, title = (("Submarine_UK_G3", "Submarine, British layout, Group 3 (our own model)") if group != 1 else
                       ("Submarine_UK_1940", "Submarine, British layout, as in 1940-41 (our own model)") if year < 1942 else
                       ("Submarine_UK", "Submarine, British layout (our own model)"))
        c.update(name=name, title=title,
                 hull=dict(L=83.8, B=8.1, D=1.9, T=4.5, sheer=1.45, rake=2.8, counter=1.5, flare=0.0, fine=1.85, full=0.6, bilge=2.0, tumble=0.52, wl_fore=0.7),
                 tower=(10.9, -1.7, 2.28), gun=13.0, aa=-0.42, tubes=(10, 0) if group == 1 else (8, 3), bollards=(-4.19, -29.33), anchor=(38.55, 1.6))
    elif tag == "JAP":    # 109.3 m by 9.1, the Type C1 (I-16 class): a long slim needle, her casing rising forward to a high bow, a long low tower, the 14 cm gun abaft it
        c.update(name="Submarine_JAP" if (year or 1942) < 1944 else "Submarine_JAP_1944",
                 title="Submarine, Japanese layout (our own model)" if (year or 1942) < 1944 else "Submarine, Japanese layout, as from mid 1944 (our own model)",
                 hull=dict(L=KD_L, B=9.1, D=2.1, T=5.3, sheer=2.4, rake=2.25, counter=1.8, flare=0.0, fine=1.75, full=0.62, bilge=2.0, tumble=0.33, wl_fore=0.7),
                 tower=(kd_x(0.385), kd_x(0.48), 2.95), gun=None, gun_aft=kd_x(0.605), aa=0.0, tubes=(8, 0),
                 bollards=(kd_x(0.06), kd_x(0.12), kd_x(0.75), kd_x(0.905)), anchor=(kd_x(0.03), 2.5))
    elif tag == "ITA":    # 76.5 m by 6.8, the Marconi class: her casing rising to a high flared bow, the tall round-fronted tower, the 100 mm before it
        c.update(name="Submarine_ITA" if (year or 1941) < 1942 else "Submarine_ITA_1942",
                 title="Submarine, Italian layout (our own model)" if (year or 1941) < 1942 else "Submarine, Italian layout, her tower cut down, as from 1942 (our own model)",
                 hull=dict(L=ITA_L, B=6.7, D=1.9, T=4.72, sheer=1.0, sheer_aft=-0.7, rake=2.8, counter=1.5, flare=0.0, fine=1.85, full=0.6, bilge=2.0, tumble=0.46, wl_fore=0.7),
                 tower=(6.9, -4.6, 3.6), gun=ita_x(0.32), aa=0.0, tubes=(4, 4),
                 bollards=(ita_x(0.115), ita_x(0.2), ita_x(0.74), ita_x(0.9)), anchor=(ita_x(0.047), 1.65))
    elif tag == "SOV":    # 77.75 m by 6.4, the S class (Series IX-bis): her casing on saddle tanks, low in the water, the round-fronted raked fence
        #  stepping down abaft into the after gun deck, the 100 mm before it
        c.update(name="Submarine_SOV", title="Submarine, Soviet layout (our own model)",
                 hull=dict(L=SOV_L, B=6.4, D=1.6, T=4.0, sheer=1.1, rake=2.6, counter=1.4, flare=0.0, fine=1.9, full=0.6, bilge=2.0, tumble=0.5, wl_fore=0.7),
                 tower=(7.6, -4.6, 3.4), gun=sov_x(0.297), aa=-2.6, tubes=(4, 2),
                 bollards=(sov_x(0.115), sov_x(0.24), sov_x(0.72), sov_x(0.885)), anchor=(sov_x(0.093), 1.45))
    elif tag == "FRA":    # 92.3 m by 8.1, the Redoutable class: a very long low hull on saddle tanks, her bow upturned, her stepped tower with the
        #  open 100 mm well before it, the windows of her two trainable tube mounts in her casing's sides
        c.update(name="Submarine_FRA" if (year or 1940) < 1943 else "Submarine_FRA_1943",
                 title="Submarine, French layout (our own model)" if (year or 1940) < 1943 else "Submarine, French layout, as refitted in America in 1943 (our own model)",
                 hull=dict(L=FRA_L, B=8.1, D=2.0, T=4.5, sheer=1.2, rake=2.6, counter=1.4, flare=0.0, fine=1.9, full=0.6, bilge=2.0, tumble=0.5, wl_fore=0.7),
                 tower=(fra_x(0.355), fra_x(0.47), 3.4), gun=fra_x(0.28), aa=3.43, tubes=(4, 0),
                 bollards=(fra_x(0.11), fra_x(0.33), fra_x(0.70), fra_x(0.9)), anchor=(fra_x(0.03), 1.6))
    elif tag != "PLAIN":
        c.update(name=f"Submarine_{tag}", title=f"Submarine ({tag} paint; our own model)")
    uk = tag == "UK"
    jap = tag == "JAP"
    ita = tag == "ITA"
    fra = tag == "FRA"                                       # (France's boat: her weathering goes by the Soviet boat's, on her own lines; her own fittings)
    fra_late = fra and (year or 1940) >= 1943                # (France's boat as refitted in America in 1943: `Submarine_FRA_1943`)
    sov = tag in ("SOV", "FRA")
    itl = ita or sov                                         # (the Soviet boat's weathering goes by the Italian's lessons, on her own lines)
    fx = fra_x if fra else sov_x if sov else ita_x
    late = jap and (year or 1942) >= 1944                    # (Japan's boat from mid 1944: radar, the E27, two more 25 mm, more rust)
    cut = ita and (year or 1941) >= 1942                     # (Italy's boat from 1942: her tower cut down at Bordeaux, `ita_tower`)
    paints = livery(tag, "submarine", hull_hex)
    if jap:               # black all over, matt, no boot topping and no red to be seen; a deck of black steel, the walkways worn greyer
        paints.update({"hull": "1B1C1E", "upper": "1C1D1F", "deck": "202124", "roof": "1A1B1D", "door": "1E1F21", "seam": "131416", "boot": "19191B",
                       "antifoul": "221D1C", "steel": "2B2C2E", "brass": "6E6040", "bridge": "242528", "insulator": "7A6A58", "gunmetal": "1E1E1E",   # (her insulators brown porcelain: white they read as specks)
                       "muzzle": "8C8C88", "ghost": "161719", "black": "0A0A0B", "rope": "2A2724", "walk": "2E3033", "glass": "1A2228"})
    if uk:                # Admiralty dark grey 507A, matt (the boat's earlier coats go by the month: `schemes`, at the end)
        paints.update({"hull": "474D51", "upper": "4C5256", "deck": "404548", "roof": "3B4043", "door": "3D4245", "seam": "3A3F43", "boot": "141414",
                       "antifoul": "6B2A20", "steel": "2E3236", "brass": "8A7440", "bridge": "33373A", "insulator": "D8D4C4", "oerlikon": "5A5E60",
                       "glass.screen": "9AA7AE"})          # (her windscreen: pale, so that the sky shows in it and her bridge reads open)
    if ita:               # the Regia Marina's Atlantic dark grey, matt (her light grey of 1939-40 goes by the month: `schemes`, at the end)
        paints.update({"hull": "50565A", "upper": "545A5E", "deck": "3E4346", "roof": "4A5054", "door": "4A5054", "seam": "464B4F", "boot": "1C1C1C",
                       "antifoul": "2E3134", "steel": "2E3236", "brass": "8A7440", "bridge": "383D40", "insulator": "7A6A58", "gunmetal": "3A3D3F",
                       "code": "545A5E",      # (her code letters: painted out in her Atlantic grey; white in her light grey)
                       # (her insulators brown porcelain: white they read from the battle camera as floating specks, as the
                       #  Japanese boat's did. `hole`: the inside of a free-flooding hole, drawn unlit and dark, never with a
                       #  sheen, so that in her dark grey it reads as a hole and not a raised pad: the review of 2026-11-24.
                       #  `pocket`: the back of her anchor's pocket, darker than her side so that it reads as a recess)
                       "hole": "0B0B0C", "pocket": "26292B"})
    if sov:               # her wartime paint (the historian, 2026-11-25): the fleet's grey over what stands on her, her hull and saddle tanks a
        #  shade darker, her deck darker still, a near-black boot topping and red-brown anti-fouling; matt. No lighter tower. Her
        #  number white (`code`); her prewar light grey goes by the month: `schemes`, at the end
        paints.update({"hull": "454B55", "upper": "565E6A", "deck": "3E4448", "roof": "4E5560", "door": "4E5560", "seam": "4A5059", "boot": "1E2023",
                       "antifoul": "6B2F26", "steel": "2E3236", "brass": "8A7440", "bridge": "3A4046", "insulator": "7A6A58", "gunmetal": "4A5059",
                       "muzzle": "17181A", "code": "D6D2C6", "hole": "0B0B0C", "pocket": "24272C",
                       # (the review of 2026-11-25: her casing's side above the crease at its foot is the casing's grey, as her
                       #  tower is, and her tanks below it the darker hull grey; `hull.side` weathers as `hull`. Her number a dull
                       #  off-white, never paper white. `code.patch`: the panel under her number, her tower's own grey, which the
                       #  Baltic variant paints over with the number: `variants`, at the end)
                       "hull.side": "565E6A", "code.patch": "565E6A"})
    if fra:               # (the historian, 2026-11-25): the blue-grey over her tower, upper works and casing, her hull the same a shade darker, her
        #  walkway darker, a near-black boot topping and red-brown anti-fouling; her gun grey as her hull; matt. Her coats by the month
        #  (`schemes`, at the end): her pennant number white, then painted out, then (the last, her own paint here) the tricolour
        #  panels on her tower of 1940-42. `tube`: her mounts' tubes, seen in the windows of her casing
        paints.update({"hull": "7A848A", "upper": "7D878D", "deck": "656D72", "roof": "737D83", "door": "737D83", "seam": "6F787E", "boot": "1B1B1C",
                       "antifoul": "6B2A22", "steel": "2E3236", "brass": "8A7440", "bridge": "5E666B", "insulator": "7A6A58", "gunmetal": "7A8389",
                       "muzzle": "17181A", "hole": "0B0B0C", "pocket": "4F565A", "pocket.rim": "373C3E", "hull.side": "7D878D", "tube": "8A9398", "tube_band": "5E676C", "recess": "2E3438",
                       "code": "7D878D", "code.blue": "1F3F8F", "code.white": "CCC9BE", "code.red": "C0282D",
                       "code.over.blue": "1F3F8F", "code.over.white": "CCC9BE", "code.over.red": "C0282D"})
        # (the second review of 2026-11-25: her panels' white at E2DFD6 stood 55 levels over her wall, crisp and new; a dull, weathered
        #  white, CCC9BE, about 35 over it)
    if fra_late:          # (her American refit of 1943, the review of 2026-11-25: a dark grey, 4C5257, all over, matt; no panels, her number
        #  small and light on her tower; her Oerlikons a dark gunmetal)
        paints.update({"hull": "4C5257", "upper": "4C5257", "hull.side": "4C5257", "deck": "40464A", "roof": "464C51", "door": "464C51", "seam": "444A4F",
                       "bridge": "3C4145", "gunmetal": "4A5157", "pocket": "30353A", "pocket.rim": "26292C", "tube": "5E666B", "tube_band": "3A4045", "recess": "1F2427",
                       "code": "C9C7BE", "code.blue": "4C5257", "code.white": "4C5257", "code.red": "4C5257",
                       "code.over.blue": "C9C7BE", "code.over.white": "C9C7BE", "code.over.red": "C9C7BE", "oerlikon": "3E4448"})
    m = Model(c["name"], c["title"], "ship", paints, fine)
    if c["name"] == "Submarine_UK":       # (which of the T boats the game shows, by the battle's month: the last entry whose month has come)
        m.info.setdefault("file", {})["models"] = [{"model": "Submarine_UK_1940"}, {"from": "1942-01", "model": "Submarine_UK"}, {"from": "1943-01", "model": "Submarine_UK_G3"}]
    if c["name"] == "Submarine_JAP":      # (and of the Japanese boats: from mid 1944 her late fit)
        m.info.setdefault("file", {})["models"] = [{"model": "Submarine_JAP"}, {"from": "1944-06", "model": "Submarine_JAP_1944"}]
    if c["name"] == "Submarine_FRA":      # (and of the French: from the autumn of 1943 her fit as refitted in America)
        m.info.setdefault("file", {})["models"] = [{"model": "Submarine_FRA"}, {"from": "1943-09", "model": "Submarine_FRA_1943"}]
    if c["name"] == "Submarine_ITA":      # (and of the Italian: from 1942 her tower as cut down at Bordeaux)
        m.info.setdefault("file", {})["models"] = [{"model": "Submarine_ITA"}, {"from": "1942-01", "model": "Submarine_ITA_1942"}]
    h = (TBoatHull(group, **c["hull"]) if uk else KaidaiHull(**c["hull"]) if jap else ItaHull(**c["hull"]) if ita else FraHull(**c["hull"]) if fra else SovHull(**c["hull"]) if sov
         else Hull(**c["hull"]))
    L = h.L
    yard = Yard(m, h, break_x=-1.0)
    yard.soot_at, yard.rust_at = [], []
    stains, pale, dark = {}, {}, {}                          # (the rust, the dried salt and the darkening a streak's own points carry: see `streak` below)

    def key(v):
        return (round(v.x, 3), round(v.y, 3), round(v.z, 3))
    BOOT = 0.55                                              # (the top of her boot topping: her freeboard is too low for the ships' rule)
    ABOVE = [0.16, 0.33, 0.5, 0.67, 0.84, 1.0]               # (the rows of points up her side above the boot, as shares of it)
    FRAMES = 72
    if uk:                    # (rows close together over her saddle tanks' shoulder, one of them where it meets the casing; more frames: see TBoatHull)
        BOOT, FRAMES = TBoatHull.BOOT, 120
        # (0.12: a row through the knuckle of her bow; 0.84 and 0.92: the salt bloom along her casing's edge lies on these, down to
        #  just over her upper row of holes)
        ABOVE = [0.08, 0.12, 0.16, 0.24, 0.313, 0.38, 0.44, TBoatHull.SH_SHARE, 0.6, 0.733, 0.84, 0.92, 1.0]
    if jap:                   # (rows close together over the round of her hull, one on the crease at her casing's foot; frames crowd to her ends: see KaidaiHull)
        BOOT, FRAMES = KaidaiHull.BOOT, 150
        ABOVE = [0.07, 0.14, 0.21, 0.28, 0.34, KaidaiHull.CF, 0.5, 0.6, 0.7, 0.78, 0.86, 0.93, 1.0]
    if ita:                   # (frames enough for her fine raked bow; rows close enough that her weeps and her bloom end on them)
        BOOT, FRAMES = ItaHull.BOOT, 110
        ABOVE = [0.12, 0.24, 0.36, 0.48, 0.58, 0.68, 0.77, 0.86, 0.93, 1.0]
    if sov:                   # (rows close together over her saddle tanks' shoulder, one where it meets the casing's foot; frames crowd to her ends)
        BOOT, FRAMES = SovHull.BOOT, (164 if fra else 120)          # (France's: more, crowding toward her tail: `FraHull`)
        ABOVE = [0.04, 0.08, 0.14, 0.21, 0.28, 0.34, SovHull.SH_SHARE, 0.5, 0.6, 0.7, 0.78, 0.86, 0.93, 1.0]
    yard.hull("deck", frames=FRAMES if fine else 32, boot=BOOT, above=ABOVE if fine else ([0.2, TBoatHull.SH_SHARE, 1.0] if uk else [0.2, KaidaiHull.CF, 1.0] if jap else [0.08, SovHull.SH_SHARE, 1.0] if sov else None), tear=0.0,      # (her break is a clean cut still)
              side=(lambda mid: mid.z > BOOT + (h.deck_z(mid.x) - BOOT) * SovHull.SH_SHARE) if sov else None)      # (the Soviet boat: her casing's side, `hull.side`)
    if fra:
        fra_tail_faces(yard)              # (France's boat: her overhanging tail's faces, turned to look outward)
    windows = fra_windows(yard, FRAMES if fine else 32) if fra else []      # (France's boat: the windows of her tube mounts, cut in her skin)
    pockets = fra_pocket(yard, c["anchor"]) if fra else {}                   # (and her anchors' pockets, recessed in her bow)
    x0, x1, th = c["tower"]
    Z0 = yard.deck((x0 + x1) * 0.5)

    # ---- the conning tower: a rounded house; round its top the bridge screen, open abaft, and the bridge inside it
    half = min(1.25, h.half_at((x0 + x1) * 0.5) * 0.8) if not uk else 1.3       # (hers 2.6 m across at the bridge)
    rnd = half * 0.95
    if uk:                    # (her tower's front rakes back from her gun deck, 0.2 m in every metre, and her screen's front with it: one face about 12 degrees)
        rake = tboat_rake(x0, rnd)
        plan_ = Model.round_rect(x0, x1, -half, half, rnd, 6 if fine else 1)
        yard.on((x0 + x1) * 0.5).skin([[Vector((px + rake(px, z), py, z)) for px, py in plan_] for z in (Z0, 3.0, Z0 + th)], "upper", caps=(False, True), cap_paint="deck")
        t1 = Z0 + th
    elif jap:                 # (hers is built whole by kd_tower: her long low bridge, the step abaft it, its tail, her periscopes and light gun)
        tw = kd_tower(yard, Z0, (stains, pale, dark), random.Random(731))
        t1 = tw["top_a"]
    elif ita:                 # (hers is built whole by ita_tower: its round front, its fairwater and periscopes, its two Bredas, her code letters)
        tw = ita_tower(yard, Z0, (stains, pale, dark), random.Random(733), cut=cut)
        t1, half = tw["top"], tw["half"]
    elif fra:                 # (hers is built whole by fra_tower: its raked nose, the bridge, the periscope fairing, the after platform, her panels)
        tw = fra_tower(yard, Z0, (stains, pale, dark), random.Random(743), code="Q 168" if fra_late else FRA_CODE, late=fra_late)
        t1, half = tw["top"], tw["half"]
    elif sov:                 # (hers is built whole by sov_tower: its round raked front, its standards, the after gun deck, her number)
        tw = sov_tower(yard, Z0, (stains, pale, dark), random.Random(739))
        t1, half = tw["top"], tw["half"]
    else:
        t1 = yard.house(x0, x1, half, Z0, th, r=rnd, rail=False, walls=False, steps=6, smooth=True)
    xb = x1 + 0.9                                            # (the screen ends here: abaft it the tower's top is open)
    screen = 1.2
    if uk:                    # (her bridge runs back to 2 m abaft her middle; abaft it, a step down, the bandstand)
        xb, screen = x1 + 3.7, 1.4
    m.use(yard.half(x0))
    # (the screen follows the tower's own wall: along her port side, round her fore end, back down her starboard side)
    turn = ([(x0 - rnd + rnd * math.cos(math.radians(d)), (half - rnd) + rnd * math.sin(math.radians(d))) for d in (90, 75, 60, 45, 30, 15, 0)]
            + [(x0 - rnd + rnd * math.cos(math.radians(d)), -(half - rnd) + rnd * math.sin(math.radians(d))) for d in (0, -15, -30, -45, -60, -75, -90)])
    if fine and not (jap or itl):
        if uk:                # (her bridge's front rakes back over the gun platform: the screen's top is set back round its fore end, 0.3 m at most)
            line_ = [(xb, half)] + turn + [(xb, -half)]
            screen_wall(m, [(px + rake(px, t1), py) for px, py in line_], [(px + rake(px, t1 + screen), py) for px, py in line_], t1, t1 + screen, 0.06, "upper", lip=0.08)
        else:
            bulwark(m, [(xb, half)] + turn + [(xb, -half)], t1, t1 + screen, 0.06, "upper", lip=0.07)
        if tag == "GER":      # the spray deflector half way up her tower, round its fore end
            ledge(m, [(x0 - rnd - 0.7, half)] + turn + [(x0 - rnd - 0.7, -half)], Z0 + th * 0.56, 0.16, "upper")
        # her tower is plated: seams and rivets, small flooding holes above its foot, and the foot curving out to the casing
        plan = Model.round_rect(x0, x1, -half, half, rnd, 6)
        door = ((x1 + 1.75, x1 + 2.65),) if tag == "USA" else ()
        belts = [Z0 + th * 0.3, t1] + ([Z0 + th * 0.66] if tag != "GER" else [])
        plating(m, plan, Z0 + 0.24, t1 + screen - 0.22, belts, skip=door + (((x0 - rnd + 0.15, x0 + 1.0),) if uk else ()), rake=rake if uk else None)     # (her raked front: belts only)
        round_her, where = walk(plan)
        base_ring = [where(round_her * i / 72.0) for i in range(72)]
        first = len(m.verts)
        kf = 0.4 if uk else 1.0                               # (hers stands nearly flush with her casing's side: a small fillet)
        m.skin([[Vector((q.x + o.x * reach * kf, q.y + o.y * reach * kf, Z0 + up)) for q, o in base_ring] for reach, up in ((0.14, -0.03), (0.07, 0.02), (0.025, 0.09), (0.0, 0.22))],
               "upper", closed=True, smooth=True)
        for v in m.verts[first:]:                             # (rust gathers where the foot meets the casing)
            stains[key(v)] = (0.45 if uk else 0.6) * min(1.0, max(0.0, 1.0 - (v.z - Z0) / 0.24)) * (0.5 + 0.5 * math.sin(v.x * 2.3 + v.y * 1.7))
            if uk:            # (on her dark grey, rust without darkening is lighter than the paint: brown, not orange;
                dark[key(v)] = 0.8 * stains[key(v)]       # and her small fillet faces the sky, so rust and salt on it read as a pale pink line)
            pale[key(v)] = (0.16 if uk else 0.3) + 0.12 * math.sin(v.x * 1.1 + v.y * 2.9)       # (and salt dries on it: see the tower's bloom below)
        # The holes weep rust: down the wall under them and, the long ones, out over the curve of her tower's foot.
        # (The art director, 10:16 UTC on 18 November: one under every hole, all of a length and crisp, they read as
        # "little flowerpots", a dotted line. So: each narrower than its hole and tapering to nothing, a few holes
        # with none, most a short run, one or two long, soft at the edge like the weeps under her slots.)
        foot = [(0.0, 0.42), (0.0, 0.22), (0.025 * kf, 0.09), (0.07 * kf, 0.02), (0.14 * kf, -0.03)]      # (out from her wall, up from her casing)
        legs = [math.hypot(b_[0] - a_[0], b_[1] - a_[1]) for a_, b_ in zip(foot, foot[1:])]
        marks = [sum(legs[:i]) for i in range(len(foot))]

        def down_foot(long_):
            """Stations down that way, `long_` along it: [(out, up, (facing out, facing up), share of the way)]."""
            long_ = min(long_, marks[-1] - 0.01)
            ds = sorted(set([0.0, long_] + [d_ for d_ in marks if d_ < long_ - 0.012] + ([marks[1] + 0.006] if long_ > marks[1] + 0.03 else [])))
            for i in range(1, 5):                             # (the bends of the way, a station just past where the foot begins, and enough between to fade on)
                d_ = long_ * i / 5.0
                if all(abs(d_ - f_) > 0.02 for f_ in ds):
                    ds.append(d_)
            ds.sort()
            stations = []
            for d_ in ds:
                k = max(i for i in range(len(legs)) if marks[i] <= d_ + 1e-9)
                t_ = (d_ - marks[k]) / legs[k]
                (r0_, z0_), (r1_, z1_) = foot[k], foot[k + 1]
                n_ = Vector((-(z1_ - z0_), r1_ - r0_)) / legs[k]
                if t_ < 1e-6 and k > 0:                       # (at a bend: half way between the two facings)
                    n_ = (n_ + Vector((-(foot[k][1] - foot[k - 1][1]), foot[k][0] - foot[k - 1][0])) / legs[k - 1]).normalized()
                stations.append((r0_ + (r1_ - r0_) * t_, z0_ + (z1_ - z0_) * t_, n_, d_ / long_))
            return stations

        hx_ = x1 + rnd + 0.35
        hole_xs = []
        while hx_ < x0 - rnd - 0.1:
            if not any(a - 0.2 <= hx_ <= b + 0.2 for a, b in door):
                hole_xs.append(hx_)
            hx_ += 0.62
        # (Britain's boat, the review of 2026-11-24: her weeps under these holes had come out as a row of short orange
        #  carrots, one under seven holes in ten, all of a length and as wide as the hole, the "little flowerpots" again;
        #  on her dark grey a weep's edge that carries more rust than darkening is lighter than the paint and orange. So
        #  half her holes weep not at all, most of the rest a faint run of 3 to 8 cm, and one or two on each side the long
        #  run out over the curve of the foot; each far narrower than its hole, and brown: as dark at its edge as rusty.)
        longs = {hand: set(random.Random(53 + (5 if hand > 0 else 2)).sample(range(len(hole_xs)), min(len(hole_xs), 1 + (hand > 0))))
                 for hand in (PORT, STBD)} if uk else {}
        for k_hole, hx_ in enumerate(hole_xs):
            for hand in (PORT, STBD):
                slot(m, (hx_, hand * half, Z0 + 0.46), (0, hand, 0), 0.2, 0.07, lift=0.012)
                own = random.Random(int(hx_ * 131.0) + (5 if hand > 0 else 2) + 17 * len(tag))
                luck = own.random()
                if uk:
                    if k_hole in longs[hand]:
                        long_, wide_, rust_ = own.uniform(0.34, 0.48), own.uniform(0.045, 0.06), own.uniform(0.75, 1.0)
                    elif luck < 0.5:
                        continue
                    else:
                        long_ = own.uniform(0.09, 0.15) if luck > 0.88 else own.uniform(0.03, 0.08)
                        wide_, rust_ = own.uniform(0.03, 0.045), own.uniform(0.35, 0.65)
                    way = down_foot(long_)
                    profile = ((0.0, 0.0), (0.5, 0.45), (0.8, 0.75), (0.5, 0.45), (0.0, 0.0))
                else:
                    if luck < 0.3:
                        continue
                    way = down_foot(own.uniform(0.34, 0.5) if luck > 0.9 else own.uniform(0.2, 0.32) if luck > 0.7 else own.uniform(0.05, 0.19))
                    wide_, rust_ = own.uniform(0.05, 0.085), own.uniform(0.55, 1.0)
                    profile = ((0.0, 0.0), (0.9, 0.3), (1.0, 0.8), (0.9, 0.3), (0.0, 0.0))
                n_ = len(way)
                got = m.ribbon([(hx_, hand * (half + r_), Z0 + z_) for r_, z_, _, _ in way], [(0, hand * f_[0], f_[1]) for _, _, f_, _ in way], wide_, "upper", 0.003,
                               taper=lambda q_: max(0.06, (1.0 - way[min(int(round(q_ * (n_ - 1))), n_ - 1)][3]) ** (1.2 if uk else 0.8)), core=0.6)
                for i, (_, z_, _, s_) in enumerate(way):
                    fade = rust_ * (1.0 - s_) ** (1.2 if uk else 0.8)
                    for j, (wet, black) in enumerate(profile):
                        v = got[j][i]
                        # (over her tower's foot it lies on rusty, salted paint: its edge must carry the same)
                        under = 0.6 * min(1.0, max(0.0, 1.0 - z_ / 0.24)) * (0.5 + 0.5 * math.sin(v.x * 2.3 + v.y * 1.7)) if z_ < 0.24 else 0.0
                        stains[key(v)], dark[key(v)] = max(wet * fade, under), max(black * fade, (0.55 if uk else 0.0) * under)
                        if z_ < 0.2195:
                            pale[key(v)] = 0.3 + 0.12 * math.sin(v.x * 1.1 + v.y * 2.9)
    elif not (jap or itl):
        yard.house(x0, xb, half, t1, screen, r=rnd, top="deck", rail=False, walls=False)
    if uk:                    # her bridge and periscope standard, the gun platform before them and the bandstand abaft (tboat_bridge)
        mains, front7, back7 = tboat_bridge(yard, x0, x1, half, rnd, Z0, t1, screen, xb, turn, year, small_arms, radar)
        gx = stand = c["gun"]
    elif jap:                 # her 14 cm gun abaft her tower, stowed forward; her W/T masts, raised
        gx = stand = c["gun_aft"]
        tn, gs = kd_gun(yard, gx, yard.deck(gx) + 0.08)
        mains = [(tn, gs, gx, False)]
        masts = kd_masts(yard, Z0, tw)
        if late:
            kd_late_fit(yard, Z0, tw)
    elif ita:                 # her 100 mm/47 before her tower, open on its round platform (ita_gun); her Bredas stand on her tower (ita_tower)
        gx = stand = c["gun"]
        tn, gs = ita_gun(yard, gx, yard.deck(gx) + 0.04)
        mains = [(tn, gs, gx, False)]
    elif fra:                 # her 100 mm/45 well before her tower, open on its round platform (fra_gun); her twin 13.2 mm on the tower's after
        #  platform (fra_hotchkiss); her telescopic masts (fra_tower); her two trainable tube mounts in her casing (fra_mounts)
        gx = stand = c["gun"]
        tn, gs = fra_gun(yard, gx, yard.deck(gx) + 0.04)
        mains = [(tn, gs, gx, False)]
        if fra_late:          # (the refit of 1943: a 20 mm Oerlikon in a railed bandstand before her tower and another on its after
            #  platform in place of the twin 13.2 mm)
            xo_ = fra_x(0.35) + 0.25
            fra_bandstand(yard, xo_, Z0 + 0.95, r=1.0, arc=(-140.0, 140.0), trunk=yard.deck(xo_))
            oerlikon(yard, xo_ + 0.1, 0.0, Z0 + 0.95, facing=0.0, lift=12.0)
            fra_bandstand(yard, 3.65, tw["plat"], r=0.85, arc=(60.0, 300.0))
            oerlikon(yard, 3.65, 0.0, tw["plat"], facing=180.0, lift=12.0)
        else:
            fra_hotchkiss(yard, c["aa"], tw["plat"])
        masts, mast_heads = tw["masts"], tw["mast_heads"]
        mounts = fra_mounts(yard)
    elif sov:                 # her 100 mm/51 before her fence, open on its round platform (sov_gun); her 45 mm on the after gun deck; her W/T masts
        gx = stand = c["gun"]
        tn, gs = sov_gun(yard, gx, yard.deck(gx) + 0.04)
        mains = [(tn, gs, gx, False)]
        sov_45mm(yard, c["aa"], tw["plat"])
        # (her DShK on the bridge from 1942 (the review of 2026-11-25): at the main fence's after end, to port of the ensign's
        #  staff and of the post the jumping wire runs aft from, clear of the ladder's head)
        sov_dshk(yard, tw["xm"] + 0.35, 0.2, tw["floor"], tw["top"])
        m.info.setdefault("file", {})["fits"] = [{"part": "aa.mount.2", "from": "1942-01", "name": "DShK 12.7 mm machine gun on the bridge"}]
        masts, mast_heads = sov_masts(yard, Z0, tw)
    else:
        stand = x0 - 3.6
        m.lathe((stand, 0, t1), Z, [(0.0, 0.42), (1.7, 0.32)], "upper", 16 if fine else 6)
        scopes = []
        for i, (px, r_) in enumerate(((stand, 0.09), (stand - 1.0, 0.07))):
            pn = m.part(f"periscope.{i + 1}", yard.half(px), (px, 0, t1 + 0.4), slide=(0, 0, 1), slide_limits=[0.0, 4.2], kind="slide", note="a periscope: slides up out of its standard")
            m.use(pn)
            m.rod((px, 0, t1 - 2.2), (px, 0, t1 + 1.9 - i * 0.5), r_, "steel", sides=10 if fine else 6)
            if fine:              # its head: a slim neck with a small window looking ahead
                m.lathe((px, 0, t1 + 1.9 - i * 0.5), Z, [(0.0, r_), (0.1, r_ * 0.7), (0.34, r_ * 0.6), (0.37, r_ * 0.3)], "steel", 10)
                m.disc((px + r_ * 0.62, 0, t1 + 2.16 - i * 0.5), (1, 0, 0), r_ * 0.4, "glass", 8)
            else:
                m.box((px + 0.05, 0, t1 + 1.8 - i * 0.5), (0.2, 0.16, 0.22), "steel")
            m.socket(f"periscope.{i + 1}", (px, 0, t1 + 1.9 - i * 0.5), (0, 0, 1), pn, "the periscope's head: its feather of spray starts here when she runs just under")
            scopes.append(pn)
        m.use(yard.half(x1))
        if tag != "USA" and fine:   # the second periscope's own low standard
            m.lathe((stand - 1.0, 0, t1), Z, [(0.0, 0.26), (0.9, 0.2)], "upper", 12)
        if tag == "USA":          # the shears that carry her periscopes and aerials
            for dx in (0.0, -1.0):
                m.rod((stand + dx, 0.0, t1), (stand + dx, 0.0, t1 + 3.6), 0.2, "upper", sides=12 if fine else 6)
            m.box((stand - 0.5, 0, t1 + 3.3), (1.6, 0.5, 0.3), "upper")
        if fine:
            # on her bridge: the hatch down into her, the sight on its post; outside: lamps, the rungs up her side
            m.use(yard.half(x0))
            m.lathe((x0 - 2.3, 0, t1), Z, [(0.0, 0.36), (0.07, 0.36), (0.1, 0.3)], "upper", 14)
            m.lathe((x0 - 2.3, 0, t1 + 0.1), Z, [(0.0, 0.03), (0.07, 0.03), (0.07, 0.13), (0.1, 0.13)], "steel", 10)
            m.rod((x0 - 1.15, 0, t1), (x0 - 1.15, 0, t1 + 1.12), 0.06, "upper", sides=8)
            m.box((x0 - 1.15, 0, t1 + 1.15), (0.14, 0.26, 0.06), "upper")
            for hand in (PORT, STBD):
                m.rod((x0 - 1.29, hand * 0.07, t1 + 1.23), (x0 - 0.99, hand * 0.07, t1 + 1.23), 0.05, "steel", rb=0.062, sides=8)     # the glasses of her sight
                m.box((x0 - rnd - 0.5, hand * (half + 0.04), t1 + 0.55), (0.14, 0.08, 0.16), "steel")
                m.disc((x0 - rnd - 0.5, hand * (half + 0.085), t1 + 0.55), (0, hand, 0), 0.05, "glass", 8)
            rz = Z0 + 0.4
            while rz < t1 + screen - 0.1:
                m.rod((xb + 0.35, half + 0.06, rz), (xb + 0.7, half + 0.06, rz), 0.016, "steel", sides=4)
                m.rod((xb + 0.35, half + 0.06, rz), (xb + 0.35, half - 0.02, rz), 0.012, "steel", sides=3, caps=(False, False))
                m.rod((xb + 0.7, half + 0.06, rz), (xb + 0.7, half - 0.02, rz), 0.012, "steel", sides=3, caps=(False, False))
                rz += 0.3
            if tag == "GER":      # her direction-finding loop, on the starboard side of the bridge
                m.rod((x0 - 2.9, -(half - 0.03), t1 + screen - 0.05), (x0 - 2.9, -(half - 0.03), t1 + screen + 0.22), 0.03, "steel", sides=6)
                hoop(m, (x0 - 2.9, -(half - 0.03), t1 + screen + 0.44), Y, 0.22, 0.016, "steel")
            if tag == "USA":      # a door in each side of her fairwater
                for hand in (PORT, STBD):
                    m.box((x1 + 2.2, hand * (half + 0.02), Z0 + 0.92), (0.62, 0.05, 1.6), "door")
                    m.box((x1 + 2.0, hand * (half + 0.05), Z0 + 1.0), (0.08, 0.04, 0.08), "steel")
        # the gun platform abaft the tower (or before it), with its light gun
        ax = c["aa"]
        px0, px1 = (x1 + 0.3, x1 - 3.4) if ax < 0 else (x0 + 3.2, x0 - 0.3)
        plat = yard.house(px0, px1, half * 0.95, Z0, th * 0.42, r=half * 0.8, top="deck", rail=True, walls=False, steps=5, smooth=True)
        yard.light_gun((px0 + px1) * 0.5, 0.0, plat + 0.02, 1, tub=False, facing=180.0 if ax < 0 else 0.0, long=1.5, slim=True)

        # ---- the deck gun: an open mounting on its pedestal, on a round platform let into the casing
        mains = []
        gx = c["gun"] if c["gun"] is not None else c["gun_aft"]
        m.use(yard.half(gx))
        m.lathe((gx, 0, yard.deck(gx) - 0.05), Z, [(0.0, 1.3), (0.17, 1.3), (0.21, 1.24)], "deck", 20 if fine else 6)
        tn, gs = yard.turret("turret.A", gx, yard.deck(gx) + 0.16, 1.5, 1, 3.6, 0.0 if c["gun"] is not None else 180.0, 0.09, style="open", rate=12.0, elev=(-5, 35), rest_elev=2.0, floats=False)
        mains.append((tn, gs, gx, False))

    # ---- the planes fore and aft: each pair turns together
    if uk:                    # (her fore planes fold up against her casing on the surface: tboat_planes)
        tboat_planes(yard)
    elif jap:                 # (hers fold up flat against her bow's sides: kd_planes)
        jfolds = kd_planes(yard)
    elif ita:                 # (hers fold up against her casing on the surface: ita_planes)
        ita_planes(yard)
    elif fra:                 # (hers fold up flat against her casing on the surface: fra_planes)
        sov_rig = fra_planes(yard)
    elif sov:                 # (hers fold up flat against her bow's flanks on the surface: sov_planes)
        sov_rig = sov_planes(yard)
    else:
        for name, px, zz, span, chord, lim in (("planes.bow", h.frame_x(0.78), -1.3, 2.3, 1.7, 25), ("planes.stern", h.frame_x(-0.88), -2.2, 1.9, 1.6, 25)):
            pn = m.part(name, yard.half(px), (px, 0, zz), axis=(0, -1, 0), limits=[-lim, lim], kind="turn", note="diving planes, port and starboard together: plus turns their fore edges up")
            m.use(pn)
            for hand in (PORT, STBD):
                y0 = hand * max(h.half_water(h.u_of(px)) * 0.85, 0.3)
                plan = [(px + chord * 0.5, y0), (px + chord * 0.3, y0 + hand * span), (px - chord * 0.5, y0 + hand * span), (px - chord * 0.5, y0)]
                if hand == STBD:
                    plan = plan[::-1]
                m.prism(plan, zz - 0.07, zz + 0.07, "hull", bottom=True)

    # ---- torpedo tubes: the doors in her bows and stern, under water
    def below(u, zz, hand):
        """The skin's point and outward facing on frame u at a depth (`Hull.side` serves only above the waterline)."""
        lo, hi = -1.0, 0.0
        for _ in range(24):
            w = (lo + hi) * 0.5
            if h.point(u, w, hand).z < zz:
                lo = w
            else:
                hi = w
        w = (lo + hi) * 0.5
        q = h.point(u, w, hand)
        a = h.point(min(u + 0.01, 1.0), w, hand) - h.point(max(u - 0.01, -1.0), w, hand)
        b = h.point(u, min(w + 0.03, 0.0), hand) - h.point(u, max(w - 0.03, -1.0), hand)
        n = a.cross(b)
        if n.length < 1e-9:
            n = Vector((0, hand, 0))
        n.normalize()
        return q, (n if n.y * hand > 0 else -n)
    if uk:
        nb, ns = tboat_tubes(yard, h.group)
    elif jap:
        nb, ns = kd_tubes(yard), 0
    elif ita:
        nb, ns = ita_tubes(yard, below)
    elif fra:
        nb, ns = fra_tubes(yard, below)
    elif sov:
        nb, ns = sov_tubes(yard, below)
    else:
        nb, ns = c["tubes"]
        for k in range(nb):
            hand = PORT if k % 2 == 0 else STBD
            zz = -1.5 - (k // 2) * 1.1
            p, n = below(0.93, zz, hand)
            m.use("fore")
            m.disc(p + n * 0.02, n, 0.3, "black", 8, oval=1.6)
            m.socket(f"torpedo.bow.{k + 1}", p + X * 1.0, (1, 0, 0), "fore", "a torpedo leaves her bow here, under water: only a track of bubbles shows")
        for k in range(ns):
            hand = PORT if k % 2 == 0 else STBD
            zz = -1.6 - (k // 2) * 0.9
            p, n = below(-0.95, zz, hand)
            m.use("aft")
            m.disc(p + n * 0.02, n, 0.28, "black", 8, oval=1.4)
            m.socket(f"torpedo.stern.{k + 1}", p - X * 1.0, (-1, 0, 0), "aft", "a torpedo leaves her stern here")

    # ---- the casing: free-flooding holes along it, the slats of her deck, what stands on it; the jumping wires over
    # all, a few rails by the tower
    if fine:
        # (Germany's boats: two rows of slots, the lower one thinner spread; America's: a row of arched limber holes
        #  along the foot of the casing; the plain boat: one row of slots)
        #  Britain's T boats: a row of small slots high along the casing from end to end, and a row of big ones low down
        #  over the saddle tanks; neither where the gun platform, the bulges of the tubes or the folded fore planes are)
        rows = {"GER": ((0.28, 0.9, 0.0, False), (0.52, 1.8, 0.45, False)), "USA": ((0.56, 1.15, 0.0, True),)}.get(tag, holes or ((0.36, 1.1, 0.0, False),))
        if uk:
            clear_of = ((9.7, 14.5), (1.9, 8.7) if h.group == 1 else (-10.4, -3.6))
            rows = ((0.17, 1.0, 0.0, False, (0.35, 0.12), (-37.7, 36.9), clear_of + ((34.6, 37.3),)),
                    (0.323, 1.6, 0.0, False, (0.6, 0.22), (-16.8, 19.3), clear_of))
        if jap:               # (hers: two rows of small slots along her casing from end to end, staggered, and a row of bigger ones low on the round of
            #  her hull through her middle; none under her gun's platform, by her folded bow planes or where her bollards weep)
            #  (the review of 2026-11-24: stopped at f 0.88 they left her whole stern quarter a plain black shape, the toy-like end
            #  the bar forbids; so they run from f 0.965 to f 0.05, spaced wider where her casing narrows toward her ends)
            keep_jap = ((c["gun_aft"] - 2.15, c["gun_aft"] + 2.15), (46.4, 48.8)) + tuple((bx_ - 0.75, bx_ + 0.75) for bx_ in c["bollards"])
            # (and where her longest weeps run down from the two ends of her tower's foot: see below)
            tower_ends = (tw["x0"] - 0.5, tw["tail"] + 0.6)
            keep_jap += tuple((xe_ - 0.55, xe_ + 0.55) for xe_ in tower_ends)
            # (her big low slots keep further from them: there those weeps spread as they run down the round of her hull)
            keep_low = keep_jap + tuple((xe_ - 1.05, xe_ + 1.05) for xe_ in tower_ends)
            rows = ((0.17, 0.7, 0.0, False, (0.35, 0.12), (kd_x(0.965), kd_x(0.05)), keep_jap),
                    (0.36, 0.7, 0.35, False, (0.35, 0.12), (kd_x(0.965), kd_x(0.05)), keep_jap),
                    (0.6, 1.2, 0.0, False, (0.6, 0.2), (kd_x(0.75), kd_x(0.25)), keep_low))
        if itl:               # (hers: two rows of long low slots 0.15 m high, staggered; none by her bollards or the two ends of her tower's
            #  foot, where her longest weeps run, nor by her folded fore planes. Run on toward her stern: stopped short they
            #  leave her stern quarter a plain toy-like shape, as the Japanese boat's review found.)
            #  (The review of 2026-11-24: two rows of slots all alike at an exact 1.6 m pitch from end to end read from the
            #  battle camera as a punched strip, a railway carriage's windows. So they come in bays of four to seven holes with
            #  a gap of a pitch or two between bays, and gaps where her tanks end and where her longest weeps run; 0.75 m long
            #  through her middle, 0.48 m and closer together forward of f 0.2 and abaft f 0.8, where her casing narrows; the
            #  lower row only through her middle half, f 0.25 to 0.75, the upper on to her ends.)
            ita_mid = lambda x_: fx(0.8) <= x_ <= fx(0.2)
            ita_len = (lambda x_: 0.75 if ita_mid(x_) else 0.48) if ita else (lambda x_: 0.6 if ita_mid(x_) else 0.48) if fra else (lambda x_: 0.48 if ita_mid(x_) else 0.4)
            ita_long = {PORT: [c["bollards"][0] - 0.2, c["bollards"][3] + 0.15] + list(tw["ends"]),          # (where her longest weeps run down from
                        STBD: [c["bollards"][1] - 0.2, c["bollards"][2] + 0.15] + list(tw["ends"])}         #  her deck's edge: see the weeps below)
            keep_ita = tuple((bx_ - 0.75, bx_ + 0.75) for bx_ in c["bollards"]) + tuple((xe_ - 0.72, xe_ + 0.72) for xe_ in tw["ends"])
            if fra:           # (France's boat, the historian's numbers of 2026-11-25: slots 0.6 by 0.12 m; none by her mounts' windows, her housed
                #  fore planes, her anchors' pockets or over her diesels' mufflers)
                keep_ita += tuple((a_ - 0.4, b_ + 0.4) for a_, b_, _, _ in windows) + ((fx(0.1), fx(0.06)), (c["anchor"][0] - 0.8, c["anchor"][0] + 0.8),
                                                                                     (fx(0.865), fx(0.815)))
            if sov and not fra:  # (the Soviet boat, the historian's numbers of 2026-11-25: slots 0.48 by 0.12 m at a 0.62 m pitch just under
                #  her deck's edge, a second row through her middle; in bays of six to twelve with a gap of two or three pitches
                #  between bays, and none by her diesels' grilles on her casing's sides, her housed fore planes or her anchor's pocket)
                keep_ita += ((fx(0.625), fx(0.555)), (fx(0.095), fx(0.045)), (c["anchor"][0] - 0.75, c["anchor"][0] + 0.75))
            tank_ends = (fx(0.25), fx(0.75))
            rb_ = random.Random(4519 if ita else 4523)
            ita_bays = ([], [])
            x_, bay, want = fx(0.955), [], rb_.choice((5, 6, 7) if ita else (7, 9, 11))
            while x_ < fx(0.09 if ita else 0.1):
                pitch_ = (1.6 if ita_mid(x_) else 1.25) if ita else 0.82 if fra else 0.62
                blocked = any(a_ <= x_ <= b_ for a_, b_ in keep_ita) or any(abs(x_ - t_) < 0.55 for t_ in tank_ends)
                if blocked or len(bay) >= want:
                    if bay:
                        ita_bays[0].append(bay)
                    bay, want = [], (rb_.choice((4, 4, 5, 5, 6)) if ita_mid(x_) else rb_.choice((5, 6, 7))) if ita else rb_.choice((6, 8, 9, 10, 12))
                    x_ += pitch_ * (1 if blocked else rb_.choice((1, 1, 2) if ita else (2, 2, 3)))
                    continue
                bay.append(x_)
                x_ += pitch_
            if bay:
                ita_bays[0].append(bay)
            for bay in ita_bays[0]:   # (the lower row: half a pitch abaft each of the upper's but the last, through her middle half)
                lo_ = [(a_ + b_) * 0.5 for a_, b_ in zip(bay, bay[1:]) if tank_ends[1] + 0.3 < (a_ + b_) * 0.5 < tank_ends[0] - 0.3
                       and not any(a2 <= (a_ + b_) * 0.5 <= b2 for a2, b2 in keep_ita)]
                if lo_:
                    ita_bays[1].append(lo_)
            rows = (((0.28, 1.6, 0.0, False, (0.75, 0.15), (fx(0.955), fx(0.09)), keep_ita),
                     (0.5, 1.6, 0.8, False, (0.75, 0.15), (fx(0.75), fx(0.25)), keep_ita)) if ita else
                    ((0.15, 0.62, 0.0, False, (0.48, 0.12), (fx(0.955), fx(0.1)), keep_ita),
                     (0.27, 0.62, 0.31, False, (0.48, 0.12), (fx(0.75), fx(0.25)), keep_ita)))
            if fra:           # (hers: the upper row just under her deck's edge, the lower over her mounts' tubes' height)
                rows = ((0.12, 0.82, 0.0, False, (0.6, 0.12), (fx(0.955), fx(0.1)), keep_ita),
                        (0.26, 0.82, 0.41, False, (0.6, 0.12), (fx(0.75), fx(0.25)), keep_ita))

        def row_of(r_):
            """A row's (drop, every, start, arch, slot's length, slot's height, from, to, places it keeps clear of)."""
            drop, every, start, arch, *more = r_
            (long_, high_), (xlo, xhi), skips = more if more else ((0.46, 0.2) if arch else (0.44, 0.13), (-L * 0.43, L * 0.45), ())
            return drop, every, start, arch, long_, high_, xlo + start, xhi, skips

        def row_places(r_):
            """Where a row's holes are, from aft forward, the places it keeps clear of left out (Japan's boat: spaced wider
            where her casing narrows toward her ends)."""
            drop, every, start, arch, long_, high_, x, xhi, skips = row_of(r_)
            if itl:           # (Italy's boat and the Soviet: their bays, worked out above)
                return [x_ for bay in ita_bays[0 if r_ == rows[0] else 1] for x_ in bay]
            out = []
            while x < xhi:
                if not any(a_ <= x <= b_ for a_, b_ in skips):
                    out.append(x)
                x += every * (min(1.7, (1.5 / max(h.half_at(x), 0.5)) ** 0.8) if jap else 1.0)
            return out
        for r_ in rows:
            drop, every, start, arch, long_, high_, x, xhi, skips = row_of(r_)
            for x in row_places(r_):
                zz = yard.deck(x) * (1.0 - drop)
                for hand in (PORT, STBD):
                    p, n = h.side(x, zz, hand)
                    if itl:           # (hers shorter where her casing narrows; the inside of a hole drawn unlit, `hole`)
                        slot(yard.on(x), p, n, ita_len(x), high_, lift=0.02, paint="hole")
                    else:
                        slot(yard.on(x), p, n, long_, high_, arch=arch, lift=0.012 if jap else 0.02)
        fore_slots = []
        if fra:               # (France's boat, the historian: her fore casing has three and four rows of slots, the lowest about 1 m over the
            #  water, before her saddle tanks begin and clear of her housed fore planes; in bays, staggered)
            rf_ = random.Random(4547)
            for k_r, zr_ in enumerate((1.02, 1.38, 1.74)):
                for xa_, xz_ in ((fx(0.15) + 0.3, fx(0.102)), (fx(0.058), fx(0.04))):
                    x_ = xa_ + (0.41 if k_r % 2 else 0.0)
                    left = rf_.choice((3, 4, 5))
                    bay_f = len(fore_slots) + 1000 * k_r
                    while x_ < xz_:
                        if zr_ < yard.deck(x_) * (1.0 - 0.12) - 0.3 and left > 0:
                            for hand in (PORT, STBD):
                                p, n = h.side(x_, zr_, hand)
                                slot(yard.on(x_), p, n, 0.6 if x_ < fx(0.1) else 0.48, 0.12, lift=0.02, paint="hole")
                            fore_slots.append((x_, zr_, bay_f))
                            left -= 1
                            x_ += 0.82
                        else:
                            left = rf_.choice((3, 4, 5))
                            bay_f = len(fore_slots) + 1000 * k_r + 1
                            x_ += 0.82 * rf_.choice((1, 2))

        # She is the most streaked ship in the fleet (the art director, 08:15 UTC on 18 November): rust weeps down from
        # her slots, salt dries in pale runs under her deck's edge, along her casing and down her tower. A streak is a
        # ribbon lying on her skin in her skin's own paint, three points across: its middle points carry the rust or the
        # salt (most at its head), its edges none, so it fades away to either side; and it takes the skin's own shading
        # (`lay_on_skin` in rigid.py), so it has no outline. It must not lie across a ridge of the skin: a streak down
        # her side has its points at the heights of her side's own rows, a run along her side is laid on those rows and
        # frames themselves, and a run down her tower keeps within one flat of its wall.
        rng = random.Random(len(c["name"]) * 97 + 5)

        laid = {PORT: [], STBD: []}                           # (the streaks down each side so far: no two may overlap)
        for a_, b_, zt_, zb_ in windows:                       # (France's boat: her mounts' windows are cut in her skin)
            for hand_ in (PORT, STBD):
                laid[hand_].append(((a_ + b_) * 0.5, (b_ - a_) * 0.5 + 0.12, zt_ + 0.06, zb_ - 0.06))
        limbers = []                                          # (the Soviet boat: her tanks' limber holes and salt patches, of what is laid)
        SIDE = "hull.side" if sov else "hull"                 # (the skin her casing's side is: the Soviet boat's paler than her tanks)

        def soft_ribbon(m_, points, facings, half, taper, across=(0.3, 0.62), paint="hull"):
            """As `Model.ribbon` with a core, but seven points across rather than five: edge, outer and inner shoulder,
            middle, and so back out. What the middle and the shoulders carry gives a rounded profile with no edge to it
            (Japan's longest weeps: with five across, from the battle camera they read as flat bands with hard sides)."""
            pts = [Vector(p) for p in points]
            if len(pts) < 2:
                return [[] for _ in range(2 * len(across) + 3)]
            lines = [[] for _ in range(2 * len(across) + 3)]
            mid_ = len(across) + 1
            for k, (p, n) in enumerate(zip(pts, facings)):
                n = Vector(n).normalized()
                side = (pts[min(k + 1, len(pts) - 1)] - pts[max(k - 1, 0)]).cross(n)
                if side.length < 1e-9:
                    side = Y.copy()
                side.normalize()
                w = half * taper(k / (len(pts) - 1))
                for j, s_ in enumerate((1.0,) + tuple(reversed(across))):
                    lines[j].append(p + side * w * s_)
                    lines[-1 - j].append(p - side * w * s_)
                lines[mid_].append(p)
            return m_.bands(lines, facings, paint, 0.008)

        def streak(x_, z_top, hand, long, wide, rust=0.0, salt=0.0, floor=None, stop=None, end=None, cross=None, hold=False, dim=False, spread=None, seven=False,
                   fan=None, keep=None, broad=False, crease=None, grow=None, to_crease=False):
            """A weep down her side from z_top, `long` at most, `wide` to either side at its head. Rust has a dark
            brown core and a softer, more orange edge (the art director, 09:29 UTC on 18 November: about three times
            as far and twice as wide as first built, so the longest reach the dark band at her waterline; a weep that
            reaches it runs into it at part strength rather than dying above it). `stop`: the height of one of her
            side's own rows that it ends on, whatever `long` says (Britain's boats: a weep that ends between two rows
            lies across her skin's facets there and shows as a pale key); with `end`, it runs on into her dark band
            at that share of its strength and ends on the top of her boot topping. `cross` (Japan's boat): it runs on
            over the crease at her casing's foot, strong down her casing and then, from the crease, at that share of
            its strength there, dying away down the round of her hull to `stop`; `hold` (Japan's boat, her longest): it
            holds its strength down her casing to the crease and runs on down the round of her hull into her dark band.
            (The third review: below the crease the lower piece showed as a short broad orange tile on the sky-lit round.
            There it is narrowed to two fifths of its width at the crease and tapers to nothing over four stations or
            more, and it is darkened, a dark brown never lighter than her black. `dim`: a weep wholly on that round, so
            darkened all its length. `spread`: with `hold`, how far to either side it has spread at its foot. `seven`: seven
            points across, as `hold` has, for a rounded profile with no edge (Italy's bollard and hawse weeps).
            Italy's boat, the second review: `fan`, with `hold`, how far over her boot topping its foot begins to spread
            into her band (0.35 if not given); a `hold` that stops short of her band holds its strength over its first
            half and dies before its foot. `keep`: a weep that holds its strength over that share of its length before
            it dies. `broad`: seven across with the middle three at full strength, so the core reads as a band and not
            a thread from the battle camera.
            The Soviet boat, the third review: `crease`, for a weep that would run on over her tanks' crease, True to stop
            on it, False to run on over it as a small stain that dies at once; by lot if not given (stops five in six).
            `grow`: it starts at that share of `wide` under its hole and widens to `wide` by two fifths of its length.
            France's boat: `to_crease`, a weep that fades in over its first third and holds its strength down to where it stops (the
            crease at her casing's foot), from where a soft fan carries it on over her tank's top (`fra_fan`).)"""
            zd = h.side(x_, 99.0, hand)[0].z                 # (her deck's edge here)
            stain, nat_bot = False, None                      # (the Soviet boat: one that runs on over the crease unheld, and where it would have ended)
            if sov and rust and not (hold or dim) and h._saddle(h._f(x_)) > 0.35:
                # (the Soviet boat: on the tops of her saddle tanks, which face the sky, a weep spread over them read from the battle
                #  camera as an orange slash. The third review: two in three that ran on there for 0.25 m of drop, 0.8-1 m of the
                #  shallow sky-lit top, read as a row of thin orange slashes, all at one angle, like scratches. So five in six end on
                #  the crease; the rest run on over it as a small spreading stain that dies within 0.06 m of drop; only her held
                #  weeps cross her tanks into her band)
                zc0_ = BOOT + (zd - BOOT) * SovHull.SH_SHARE
                z_end_ = max(z_top - long, BOOT + 0.02 if floor is None else floor) if stop is None else stop
                if z_end_ < zc0_ - 0.02 < z_top - 0.1:
                    if crease if crease is not None else random.Random(int(x_ * 1000.0) + (3 if hand > 0 else 1)).random() < 0.85:
                        stop, end, floor = zc0_, None, None
                    else:
                        stain, nat_bot = True, z_end_
                        stop, end, floor = zc0_ - 0.055, None, None
            soft = bool(salt) and not rust                    # (salt alone: a broad, soft tongue; see below)
            if soft:
                wide *= 1.35
            low = BOOT + 0.02 if floor is None else floor
            z_bot = max(z_top - long, low) if stop is None else stop
            short_ok = itl and rust and not hold              # (Italy's boat: most of her weeps are a few centimetres long and narrow)
            if z_top - z_bot < (0.03 if short_ok else 0.1):
                return
            for xo, wo, zt, zb in laid[hand]:                 # (keep clear of the streaks beside it, where they pass each other)
                top = min(z_top, zt)
                if top > max(z_bot, zb):
                    wide = min(wide, abs(x_ - xo) - wo * (1.0 - 0.45 * (zt - top) / (zt - zb)) - 0.03)
            if wide < (0.02 if short_ok else 0.07):
                return
            st_k = 2.5                                        # (the Soviet boat: how far a stain under the crease spreads, against its width there)
            if stain:
                for xo, wo, zt, zb in laid[hand]:
                    if min(z_bot + 0.055, zt) > max(z_bot, zb):
                        st_k = min(st_k, max(1.0, (abs(x_ - xo) - wo - 0.03) / wide))
                laid[hand].append((x_, wide * st_k, z_bot + 0.055, z_bot))
            laid[hand].append((x_, wide, z_top, z_bot))
            runs_in = floor is None and z_top - long < low and stop is None
            heights = [BOOT + (zd - BOOT) * a for a in ABOVE]
            zs = [z_top] + [z for z in reversed(heights) if z_bot + 0.03 < z < z_top - 0.03] + [z_bot]
            shape = None
            if soft:
                # (salt dried under her deck's edge: the art director, 10:16 UTC on 18 November, "no straight sides,
                # tapered and faded so no trapezoid shows at any distance": a tongue that narrows to nothing, on more
                # stations than her side's own rows, each tongue its own shape; palest a quarter of the way down its
                # middle and thinning from there to nothing at its edge, or it reads as a white tooth)
                shape = random.Random(int(x_ * 100.0) + (7 if hand > 0 else 3)).uniform(0.6, 1.5)
                for i in range(1, 7):
                    z = z_top - (z_top - z_bot) * i / 7.0
                    if all(abs(z - z_) > 0.03 for z_ in zs):
                        zs.append(z)
                zs.sort(reverse=True)
            zc_ = BOOT + (zd - BOOT) * (KaidaiHull.CF if jap else SovHull.SH_SHARE if sov else TBoatHull.SH_SHARE)       # (Japan's boat: the crease at her casing's foot)
            on_round = bool(jap and rust and (cross is not None or hold) and z_bot < zc_ - 0.05 < z_top)
            spread = max(wide, spread or wide)
            if hold and on_round:     # (her longest spread as they run down the round of her hull: see below)
                laid[hand].append((x_, spread, zc_, z_bot))
            band_ita = BOOT + 0.35                           # (Italy's boat: the top of the dark band where the sea washes her)
            into_ = bool(hold and itl and z_bot < band_ita - 0.01)          # (one of hers that runs on into her band)
            fan_top = BOOT + (fan or 0.35)                   # (where its foot begins to spread)
            if sov and hold:          # (the Soviet boat's, the third review: from her tanks' crease, a soft brown fan down the whole tank side)
                fan_top = zc_
            if into_:                 # (hers spread as they run down into her band)
                laid[hand].append((x_, spread, fan_top + (0.02 if sov else 0.2), z_bot))
            if on_round:      # (more stations below the crease: one half way between each two of her rows there)
                below = [zc_] + [z for z in zs if z < zc_ - 1e-4]
                zs = [z for z in zs if z >= zc_ - 1e-4] + [z for a_, b_ in zip(below, below[1:]) for z in ((a_ + b_) * 0.5, b_)]
            if (jap or itl) and rust and not on_round and len(zs) < (5 if jap else 7):      # (a short one: stations enough that it tapers and fades smoothly)
                for i in range(1, 5 if jap else 7):
                    z = z_top - (z_top - z_bot) * i / (5.0 if jap else 7.0)
                    if all(abs(z - z_) > (0.02 if jap else 0.004) for z_ in zs):
                        zs.append(z)
                zs.sort(reverse=True)
            if sov and rust:          # (the Soviet boat's: stations near the head, where each fades in and widens; one half way down a stain)
                ref_ = z_top - (zc_ if stain or hold else z_bot)
                for t_ in (0.08, 0.17, 0.27, 0.4):
                    z = z_top - ref_ * t_
                    if z_bot + 0.01 < z and all(abs(z - z_) > 0.012 for z_ in zs):
                        zs.append(z)
                if stain:
                    zs.append(zc_ - 0.027)
                zs.sort(reverse=True)
            if itl and (hold or to_crease):          # (hers wander a little as they run down her side; France's 3-5 cm)
                ph_w = random.Random(int(x_ * 100.0) + (11 if hand > 0 else 5)).uniform(0.0, 6.3)
                aw_ = (0.028, 0.015) if fra else (0.045, 0.025)
                line = [h.side(x_ + aw_[0] * math.sin(z * 2.3 + ph_w) + aw_[1] * math.sin(z * 5.9 + 2.0 * ph_w), z, hand) for z in zs]
            else:
                line = [h.side(x_, z, hand) for z in zs]
            n_ = len(zs)
            # (Britain's boat, the review of 2026-11-24: on her dark grey the weeps came out as copper pinstripes, lighter
            #  than the paint, of one width all the way down. Hers narrow harder, die away before their foot, and are
            #  brown through and through: see the core and shoulders below)
            dry = bool((uk or jap or itl) and rust)
            taper = (lambda q_: 1.0 - (0.67 if jap else 0.7 if dry else 0.45) * q_) if shape is None else (lambda q_: max(0.05, ((zs[min(int(round(q_ * (n_ - 1))), n_ - 1)] - z_bot) / (z_top - z_bot)) ** shape))
            if hold:          # (her longest: they keep their width down her casing)
                taper = lambda q_: 1.0 - 0.3 * q_
            if hold and itl:  # (Italy's: a little narrower down her side, then spreading at their foot into her band, a soft fan;
                #  one that stops short of her band narrows to its foot)
                def taper(q_, zs=zs, n_=n_):
                    z = zs[min(int(round(q_ * (n_ - 1))), n_ - 1)]
                    if not into_:
                        return 1.0 - 0.4 * ((z_top - z) / max(z_top - z_bot, 0.05)) ** 1.5
                    if z >= fan_top:
                        tb_ = (z_top - z) / max(z_top - fan_top, 0.05)
                        if grow is not None:      # (the Soviet boat's from a slot: no wider than half the slot under it, widening)
                            return grow + (1.0 - grow) * smooth(tb_ / 0.4) if tb_ < 0.4 else 1.0 - 0.15 * (tb_ - 0.4) / 0.6
                        return 1.0 - 0.15 * tb_
                    if sov:   # (the Soviet boat's: at its full spread 0.2 m over her boot topping, so that the fan shows on her tank's
                        #  top over her dark band, not in it)
                        return lerp(0.85, spread / wide, min(1.0, (fan_top - z) / max(fan_top - BOOT - 0.2, 0.05)) ** 0.75)
                    return lerp(0.85, spread / wide, ((fan_top - z) / max(fan_top - z_bot, 0.05)) ** 0.7)
            if sov and rust and not hold:     # (the Soviet boat's, the third review: by height, not by station; `grow`: narrow under its
                #  hole, widening to its full width two fifths of the way down, then tapering out)
                def taper(q_, zs=zs, n_=n_, rb_=nat_bot if stain else z_bot):
                    t_ = (z_top - zs[min(int(round(q_ * (n_ - 1))), n_ - 1)]) / max(z_top - rb_, 0.02)
                    if fra and to_crease:     # (France's boat, the second review of 2026-11-25: tapered to a quarter of its width at
                        #  the crease, the fan under it began as a wider smear a gap below. Hers keep 0.85 of it down to the crease)
                        return (grow + (1.0 - grow) * smooth(t_ / 0.4) if grow is not None and t_ < 0.4 else 1.0 - 0.15 * max(0.0, t_ - (0.4 if grow is not None else 0.0)) / (0.6 if grow is not None else 1.0))
                    if grow is not None:
                        return grow + (1.0 - grow) * smooth(t_ / 0.4) if t_ < 0.4 else 1.0 - 0.75 * min(1.0, (t_ - 0.4) / 0.6) ** 1.2
                    return 1.0 - 0.7 * min(1.0, t_)
            # (her side has a sharp crease where her casing meets the top of her saddle tank, square across: a ribbon laid
            #  over it in one piece shares its points there between the two faces, so one of them is shaded with the
            #  other's facing; the face over the tank top came out tilted toward the sky, and the weep lighter than the
            #  paint whatever it carried. So it is laid in two pieces that meet on the crease, each shaded as its own
            #  face of her skin is)
            pieces = [(0, n_ - 1)]
            kc = next((k for k, z in enumerate(zs) if 0 < k < n_ - 1 and abs(z - zc_) < 1e-4), None) if uk or jap or sov else None
            if kc is not None:
                pieces = [(0, kc), (kc, n_ - 1)]
            broad = bool(itl and rust and (broad or (hold and not sov)))    # (Italy's: the middle three at full strength, a core 0.25-0.35 m across;
            #  the Soviet boat's longest soft, seven across with faint outer shoulders: the review of 2026-11-25 found them held bands)
            seven = hold or seven or broad
            nl_ = 7 if seven else 5
            got = [[None] * n_ for _ in range(nl_)]
            got_lo = [[[] for _ in range(n_)] for _ in range(nl_)]          # (Japan's boat: the piece below the crease, darkened)
            for a_, b_ in pieces:
                lo_piece = on_round and kc is not None and a_ == kc
                # (the Soviet boat: a piece over the crease lies on her casing's side, `hull.side`; one under it on her tank's top)
                pp_ = "hull.side" if sov and (zs[a_] + zs[b_]) * 0.5 > zc_ else "hull"
                # (her longest, below the crease: narrow, they showed as a thin straight orange line turning hard at the crease,
                #  the bent wire again. On that nearly flat shelf a weep spreads as it runs out and down, a broad soft brown
                #  fan, fainter as it spreads, that fades into her dark band)
                tp_ = ((lambda q_, w_=taper(kc / (n_ - 1)): 0.8 * w_ * (1.0 - q_ ** 0.7) + spread / wide * q_ ** 0.7) if lo_piece and hold
                       else (lambda q_, w_=taper(kc / (n_ - 1)): 0.4 * w_ * (1.0 - 0.9 * q_ ** 0.85)) if lo_piece
                       # (the Soviet boat's, below the crease, on the sky-lit top of her saddle tank: one that ran on there held its
                       #  width and its strength and read as a straight orange slash. It spreads there instead, a small soft stain)
                       else (lambda q_, w_=taper(kc / (n_ - 1)): w_ * (1.0 + (st_k - 1.0) * q_ ** 0.7)) if stain and kc is not None and a_ == kc
                       else (lambda q_, a_=a_, b_=b_: taper((a_ + q_ * (b_ - a_)) / (n_ - 1))))
                if seven:
                    sub = soft_ribbon(yard.on(x_), [q for q, _ in line[a_:b_ + 1]], [d for _, d in line[a_:b_ + 1]], wide, tp_,
                                      across=((0.55, 0.85) if hold else (0.5, 0.8)) if broad else (0.4, 0.72) if itl else (0.3, 0.62), paint=pp_)      # (Italy's: a broader core, or from the battle camera a thread)
                else:
                    sub = yard.on(x_).ribbon([q for q, _ in line[a_:b_ + 1]], [d for _, d in line[a_:b_ + 1]], wide, pp_, 0.008,
                                             taper=tp_, core=0.45 if soft or jap else 0.6)
                for j in range(nl_):
                    for k in range(a_, b_ + 1):
                        if lo_piece:
                            got_lo[j][k].append(sub[j][k - a_])
                            continue
                        if got[j][k] is None:
                            got[j][k] = []
                        got[j][k].append(sub[j][k - a_])
            for j in range(nl_):
                for k in range(n_):
                    if got[j][k] is None:
                        got[j][k] = []
            # (which lines across carry what share of the middle's: five across, a core and its shoulders; seven, a core,
            #  inner shoulders nearly as strong and outer ones faint)
            across_ = ((3, 1.0, 1.0), (2, 1.0, 0.0), (4, 1.0, 0.0), (1, 0.4, 0.0), (5, 0.4, 0.0)) if seven else ((2, 1.0, 1.0), (1, 1.0, 0.0), (3, 1.0, 0.0))
            if broad:         # (the second review of Italy's boat: with one point of seven at core strength only a core 0.15-0.2 m
                #  across showed, 2-3 pixels from the battle camera, and her longest read as ruled pinstripes)
                across_ = ((3, 1.0, 1.0), (2, 1.0, 1.0), (4, 1.0, 1.0), (1, 0.85, 0.0), (5, 0.85, 0.0))
            for k, z in enumerate(zs):
                fade = ((z - z_bot) / (z_top - z_bot)) ** (0.6 if shape is None else 1.2)
                if dry:
                    fade = max(0.0, ((z - z_bot) / (z_top - z_bot) - 0.15) / 0.85) ** 0.7
                    if jap:   # (hers hold their strength over the upper part and die before the foot: from the battle camera a weep
                        #  that fades all the way from its head does not read on her black)
                        fade = min(1.0, max(0.0, ((z - z_bot) / (z_top - z_bot) - 0.1) / 0.55)) ** 0.8
                    if jap and cross is not None and kc is not None:
                        # (the review of 2026-11-24: carried on over the crease at full strength, each weep made a hard L,
                        #  "like a bent orange wire". Down her casing it holds; at the crease it is already faint, and
                        #  below it a lower piece dies away within a metre)
                        fade = (0.45 + 0.55 * ((z - zc_) / (z_top - zc_)) ** 0.7 if k < kc else cross if k == kc
                                else cross * ((z - z_bot) / (zc_ - z_bot)) ** 0.9)
                    elif jap and hold and kc is not None:
                        fade = (0.8 + 0.2 * (z - zc_) / (z_top - zc_) if k < kc else 0.8 if k == kc
                                else 0.8 * ((z - z_bot) / (zc_ - z_bot)) ** 0.45)
                    if itl:   # (Italy's boat, the review of 2026-11-24: each began at full strength right under its hole's lip, a crisp
                        #  wedge. Now each fades in under the hole, is strongest a fifth of the way down and dies before its foot;
                        #  her longest hold their strength better down her side and run on into her band at half of it)
                        t_ = (z_top - z) / (z_top - z_bot)
                        if stain:                 # (the Soviet boat's that runs on over the crease: down her casing as if it ran its own length)
                            t_ = (z_top - max(z, zc_)) / (z_top - nat_bot)
                        # (the Soviet boat's: each fades in from nothing over its first third; the third review found them at
                        #  full strength 4-9 cm under the slot's lip, crisp orange tiles)
                        fin_ = smooth(t_ / 0.33)
                        if to_crease:
                            fade = smooth(t_ / 0.3) * (1.0 - 0.2 * t_)
                        elif hold and not into_ and sov:
                            fade = fin_ * (1.0 - smooth((t_ - 0.55) / 0.45))
                        elif hold and not into_:    # (the second review: all of a length and strength, deck edge to band, they read
                            #  as ruled frame ticks. Only two a side run on into her band; the rest hold over their first half and die)
                            fade = (0.72 + 0.28 * min(1.0, t_ / 0.1)) * (1.0 - smooth((t_ - 0.6) / 0.4))
                        elif hold and sov:        # (the Soviet boat's, the third review: none reached her band and nothing showed on her
                            #  tanks. Faded in over the first third of her casing, strong to the crease and on over it with no dying there,
                            #  down the whole tank side into her band)
                            if z >= fan_top:
                                tb_ = (z_top - z) / max(z_top - fan_top, 0.05)
                                fade = smooth(tb_ / 0.33) * (1.0 - 0.1 * tb_)
                            else:
                                fade = lerp(0.9, 0.6, ((fan_top - z) / max(fan_top - z_bot, 0.05)) ** 1.3)
                        elif hold:
                            if z >= fan_top:
                                tb_ = (z_top - z) / max(z_top - fan_top, 0.05)
                                fade = (0.72 + 0.28 * min(1.0, tb_ / 0.1)) * (1.0 - 0.3 * tb_ ** 1.3)
                            else:
                                fade = 0.7 * ((z - z_bot) / max(fan_top - z_bot, 0.05)) ** 0.8
                        elif keep is not None:    # (a long one from a slot: at strength over its first two thirds, then dying)
                            fade = (fin_ if sov else 0.6 + 0.4 * min(1.0, t_ / 0.1)) * (1.0 - smooth((t_ - keep) / (1.0 - keep)) if t_ > keep else 1.0)
                        else:
                            fade = (fin_ if sov else 0.35 + 0.65 * min(1.0, t_ / 0.2)) * max(0.0, 1.0 - max(0.0, t_ - 0.2) / 0.8) ** 1.1
                if runs_in and not itl:
                    fade = 0.4 + 0.6 * fade
                if end is not None:                           # (into her dark band at part strength, and on to her boot topping)
                    band_ = BOOT + (0.35 if uk or jap or itl else 0.8)
                    fade = (end + (1.0 - end) * ((z - band_) / max(z_top - band_, 0.05)) ** 0.6 if z >= band_
                            else end * ((z - z_bot) / (band_ - z_bot)) ** 0.8 if dry else end * (0.55 + 0.45 * (z - z_bot) / (band_ - z_bot)))
                    if itl and rust and keep is not None and z >= band_:     # (held at strength over its first two thirds, then down to `end`)
                        tb_ = (z_top - z) / max(z_top - band_, 0.05)
                        fade = lerp(1.0, end, smooth((tb_ - keep) / (1.0 - keep)))
                    if itl and rust:  # (faded in under its hole, as the rest)
                        fade *= (smooth if sov else lambda q_: 0.35 + 0.65 * min(1.0, q_))((z_top - z) / max((0.33 if sov else 0.15) * (z_top - z_bot), 0.02))
                if stain and z < zc_ - 1e-4:      # (the Soviet boat's that runs on over the crease unheld: dies within 0.06 m under it)
                    fade *= 1.0 - smooth((zc_ - z) / (zc_ - z_bot))
                if rust:
                    # (less than this and the core is as bright as her grey: orange, not dark brown. On Britain's dark grey,
                    #  rust 8A4E28 at strength is lighter than the paint, so there the shoulders carry nearly as much
                    #  darkening as rust, and the core is darker still: a brown a little warmer and darker than her grey)
                    #  On Japan's black any darkening only pulls the rust back to her paint (the soot is her black): there a weep is
                    #  lighter and warmer than the paint, a brown core with fainter shoulders and hardly any darkening)
                    #  (Italy's boat, the review of 2026-11-24: at 0.7 rust and 0.85 darkening her weeps read salmon pink on her
                    #  blue-grey, lighter than the paint. That was where each faded, along it and to either side: rust and darkening
                    #  faded alike, and on her grey a little rust with a little darkening is lighter and redder than the paint. Hers
                    #  lose their rust faster than their darkening (as the square of how far faded, near enough), so a weep is a
                    #  brown darker than the grey beside it all the way out to its edge and its foot; at its core 0.76 rust and 0.93
                    #  darkening, about 70,60,55 in a picture with the sky's sheen on it. All darkening and little rust reads as a
                    #  grey smudge: the sheen of the sky on a dark mark is bluish)
                    cw, cb, sw, sb = (0.8, 0.91, 0.54, 0.72) if itl else (0.8, 0.75, 0.5, 0.45) if uk else ((0.92, 0.14, 0.58, 0.07) if late else (0.84, 0.1, 0.5, 0.05)) if jap else (1.0, 0.82, 0.9, 0.3)
                    if jap and not uk:
                        cw, cb, sw, sb = (0.97, 0.12, 0.66, 0.06) if late else (0.92, 0.08, 0.6, 0.04)
                    if sov:       # (the Soviet boat, the review of 2026-11-25: at 0.8 rust and 0.91 darkening her weeps were grey smudges.
                        #  More rust, less darkening, on her redder rust: a brown darker than her grey)
                        cw, cb, sw, sb = SOV_WEEP
                    if hold:      # (her longest: a strong brown core, so that they read from the battle camera; as first built, the
                        #  pale orange band they made down her casing, darkened a little toward a rusty brown)
                        cw, cb, sw, sb = (1.0, 0.18, 0.76, 0.09) if late else (0.96, 0.16, 0.7, 0.08)
                        if itl:   # (on her dark grey: brown, darker than the paint)
                            cw, cb, sw, sb = (1.0, 0.52, 0.8, 0.4) if sov else (0.84, 0.92, 0.58, 0.74)
                    if fra and not dim:   # (France's boat: a brown 20-30 levels darker than her grey, never a ruled bar)
                        cw, cb, sw, sb = (FRA_HELD_LATE if fra_late else FRA_HELD) if hold or to_crease else (FRA_WEEP_LATE if fra_late else FRA_WEEP)
                    if sov and z < zc_ - 1e-4 and (hold or stain) and not (fra and h._saddle(h._f(x_)) < 0.35):    # (on the sky-lit tops of her saddle tanks: her held weeps carry on
                        #  (France's boat: only over her tanks; at her bow, where she has none, her hawse's weep stays brown)
                        #  over the crease as a soft brown fan into her band (the third review: rust 0.85-0.95, darkening 0.45-0.55); the
                        #  few others that run on there a small dark stain, little rust and more darkening, or they read as orange slashes)
                        cw, cb, sw, sb = ((0.5, 0.5, 0.36, 0.36) if fra else (0.92, 0.5, 0.72, 0.38)) if hold else (0.3, 0.6, 0.2, 0.42)
                    if dim:       # (on her black the darkening only takes the rust back toward her paint, so on the sky-lit round a weep
                        #  is mostly darkening with a little rust: a warm stain no lighter than her black)
                        cw, cb, sw, sb = (0.26, 0.8, 0.15, 0.5) if late else (0.22, 0.8, 0.13, 0.5)
                    for j, s_, mid_ in across_:               # (the core is dark brown out to its shoulders; from there to the edge it thins away)
                        w_, b_ = (cw, cb) if mid_ else (sw, sb)
                        for v in got[j][k]:
                            stains[key(v)], dark[key(v)] = s_ * w_ * rust * fade, s_ * b_ * rust * fade
                            if itl:
                                stains[key(v)] = w_ * rust * (s_ * fade) ** (1.2 if sov else 1.6)
                    if on_round:      # (below the crease, on the sky-lit round: darkened, never lighter than her black; her longest a
                        #  soft dark brown fan on down into her band, as the German boat's longest)
                        lw, lb, ls, lsb = (0.26, 0.8, 0.15, 0.5) if late else (0.22, 0.8, 0.13, 0.5)
                        thin_ = 1.0
                        if hold:
                            lw, lb, ls, lsb = (0.78, 0.38, 0.6, 0.27) if late else (0.72, 0.36, 0.55, 0.25)
                            thin_ = 1.0 - 0.3 * max(0, k - kc) / max(1, n_ - 1 - kc)
                        for j, s_, mid_ in across_:
                            w_, b_ = (lw, lb) if mid_ else (ls, lsb)
                            for v in got_lo[j][k]:
                                stains[key(v)], dark[key(v)] = s_ * w_ * rust * fade * thin_, s_ * b_ * rust * fade * thin_
                if salt:
                    if soft:
                        fade *= 0.55 + 0.45 * min(1.0, (z_top - z) / (0.25 * (z_top - z_bot)))
                    for v in got[2][k]:
                        pale[key(v)] = salt * fade
                    for v in got[1][k] + got[3][k]:
                        pale[key(v)] = (0.4 if soft else 0.75) * salt * fade
            return True                                       # (laid: a weep left out, too narrow beside another or too short, returns None)

        def row_at(x_, hand, share):
            """The height of one of her side's own rows (a share of it above her boot topping) here."""
            return BOOT + (h.side(x_, 99.0, hand)[0].z - BOOT) * share

        def fra_fan(x_, hand, w0, spread, run, rust, into=False, peak=1.0):
            """France's boat (the review of 2026-11-25): a weep that has come down her casing's side to the crease at its foot
            carried on over the sky-lit top of her saddle tank. Laid narrow there, down the slope, it read from the battle camera
            as a brown cord turning diagonal across her tank; so it runs straight down the skin on her frame at its own place,
            wandering 3-5 cm, and spreads within its first third into a soft fan `spread` to either side, seven points across with
            faint outer shoulders, fading in under the crease and out again over `run` metres of her skin (`into`: on into her
            band at part strength). Its points lie on her skin's own facets, between her side's own rows."""
            zd_ = h.side(x_, 99.0, hand)[0].z
            if h._saddle(h._f(x_)) < 0.35 or run < 0.2:
                return 0.0
            for xo, wo, zt, zb in laid[hand]:             # (keep clear of what is laid beside it)
                if zt > BOOT and zb < BOOT + (zd_ - BOOT) * SovHull.SH_SHARE:
                    spread = min(spread, abs(x_ - xo) - wo - 0.04)
            if spread < 0.14:
                return 0.0
            shares_ = [a_ for a_ in [0.0] + ABOVE if a_ <= SovHull.SH_SHARE + 1e-6][::-1]
            ph_ = random.Random(int(x_ * 100.0) + (13 if hand > 0 else 7)).uniform(0.0, 6.3)

            def way(xx):                                  # (her side's own rows here, from the crease down, and how far along the skin)
                pts_ = [h.side(xx, BOOT + (zd_ - BOOT) * a_, hand)[0] for a_ in shares_]
                ds_ = [0.0]
                for a_, b_ in zip(pts_, pts_[1:]):
                    ds_.append(ds_[-1] + (b_ - a_).length)
                return pts_, ds_

            def at_s(pts_, ds_, s_):
                s_ = min(max(s_, 0.0), ds_[-1])
                k = min(max(bisect.bisect_right(ds_, s_) - 1, 0), len(ds_) - 2)
                return pts_[k].lerp(pts_[k + 1], (s_ - ds_[k]) / max(ds_[k + 1] - ds_[k], 1e-6))
            pts0, ds0 = way(x_)
            run = min(run, ds0[-1] - 0.05)
            nst = max(8, int(run / 0.1) + 1)
            ss = [run * (k / (nst - 1.0)) ** 1.1 for k in range(nst)]
            across = (1.0, 0.72, 0.4, 0.0, -0.4, -0.72, -1.0)
            carry = (0.0, 0.45, 1.0, 1.0, 1.0, 0.45, 0.0)
            # (the second review of 2026-11-25: lens-shaped smears 3-4 m long with a blunt rounded end, starting a gap under the weep
            #  they continue, grey, read as skid marks or brush strokes. So it starts right on the crease at the weep's own width at
            #  its foot and at its strength there; it widens over its first third and holds that width; it is brown on the sky-lit
            #  top, rust above darkening (0.62 and 0.26 at its head, the rust as the 1.6th power of how strong it is there); and each
            #  of its seven lines dies at its own length over its last 40%, so that its foot is uneven and never a rounded end)
            wid = [lerp(w0, spread, smooth(s_ / max(run * 0.33, 0.05))) for s_ in ss]
            wan = [0.028 * math.sin(s_ * 2.3 + ph_) + 0.015 * math.sin(s_ * 5.9 + 2.0 * ph_) for s_ in ss]
            own_ = random.Random(int(x_ * 1000.0) + (17 if hand > 0 else 9))
            ends_ = [(own_.uniform(0.9, 1.0) if into else own_.uniform(0.66, 1.0)) if c_ > 0.5 else (own_.uniform(0.8, 0.95) if into else own_.uniform(0.5, 0.8))
                     for c_ in carry]
            cache = {}
            lines = []
            for f_ in across:
                row_ = []
                for k, s_ in enumerate(ss):
                    xx = x_ + wan[k] + f_ * wid[k]
                    kx = round(xx, 3)
                    if kx not in cache:
                        cache[kx] = way(xx)
                    row_.append(at_s(*cache[kx], s_ * ds_ratio(cache[kx][1], ds0)))
                lines.append(row_)
            nrm = [h.side(x_, q.z, hand)[1] for q in lines[3]]
            m.use(yard.half(x_))
            got = m.bands(lines, nrm, "hull", 0.006)
            for k, s_ in enumerate(ss):
                t_ = s_ / max(run, 0.05)
                for j in range(7):
                    sh_, e_ = carry[j], ends_[j]
                    if into:              # (on into her band at part strength, its foot as uneven)
                        fade = (1.0 - 0.45 * t_) * (1.0 - smooth((t_ - 0.8 * e_) / (0.2 * e_)))
                    else:
                        fade = 1.0 - smooth((t_ - 0.6 * e_) / (0.4 * e_))
                    w_, b_ = ((0.66, 0.6) if j == 3 else (0.5, 0.45)) if fra_late else ((0.62, 0.26) if j == 3 else (0.5, 0.2))
                    v = got[j][k]
                    stains[key(v)] = w_ * rust * peak * (sh_ * fade) ** 1.6
                    dark[key(v)] = b_ * rust * peak * sh_ * fade
            laid[hand].append((x_, spread, BOOT + (zd_ - BOOT) * SovHull.SH_SHARE, lines[3][-1].z))
            return run

        def ds_ratio(ds_, ds0_):
            """How far along her skin a fan's side line is against its middle line's (her tank's top narrows toward its ends)."""
            return ds_[-1] / max(ds0_[-1], 1e-6)
        SH = TBoatHull.SH_SHARE

        def tank_run(x_, z_top, hand, wide, rust):
            """A weep that runs on over the shoulder of her saddle tank (the review of 2026-11-24: laid evenly all the way
            into her band, they striped her tanks). Most die on the tank's round, on one of its own rows; about one in
            four runs on into her band at a third to a half of its strength."""
            if rng.random() < 0.27:
                streak(x_, z_top, hand, 9.0, wide, rust=rust, stop=BOOT, end=rng.uniform(0.3, 0.5))
            else:
                streak(x_, z_top, hand, 9.0, wide, rust=rust, stop=row_at(x_, hand, rng.choice((0.313, 0.38, 0.44))))
        bulges = (((1.5, 8.9),) if h.group == 1 else ((-10.4, -3.2),)) if uk else ((46.6, 48.6),) if jap else ()     # (the bulges round her tubes, over her casing's side; Japan's: her housed bow planes)
        if fra:               # (France's boat: the windows of her tube mounts, and her housed fore planes)
            bulges = tuple((a_ - 0.1, b_ + 0.1) for a_, b_, _, _ in windows) + ((fx(0.095), fx(0.065)),)
        if uk:
            # (hers come in clusters, two to four holes side by side and then bare plating for a few: about four holes in
            #  ten weep. A third run on over the shoulder of her saddle tank, down its side and into the dark band; the rest
            #  die on her casing, at its foot or half way down it. Every one ends on a row of her side's own.)
            lower_xs = []
            drop, every, start, arch, long_, high_, x, xhi, skips = row_of(rows[1])
            while x < xhi:
                if not any(a_ <= x <= b_ for a_, b_ in skips):
                    lower_xs.append(x)
                x += every
            for upper, r_ in zip((True, False), rows):
                drop, every, start, arch, long_, high_, xa_, xhi, skips = row_of(r_)
                for hand in (PORT, STBD):
                    x, left, gap = xa_, 0, rng.randint(0, 3)
                    while x < xhi:
                        here, x = x, x + every
                        if any(a_ <= here <= b_ for a_, b_ in skips):
                            continue
                        if left == 0:
                            if gap > 0:
                                gap -= 1
                                continue
                            left = rng.randint(2, 4)
                        left -= 1
                        if left == 0:
                            gap = rng.randint(2, 5)
                        if rng.random() < 0.1:
                            continue
                        wide = rng.uniform(0.1, 0.25) if upper else rng.uniform(0.15, 0.35)
                        xw = here + rng.uniform(-0.05, 0.05)
                        runs = rng.random() < (0.34 if upper else 0.6)
                        if upper and any(abs(xw - xl) < 0.35 + wide for xl in lower_xs):
                            continue                          # (it would run over a hole of her lower row)
                        if not upper and not runs:
                            continue                          # (under her lower row her casing ends at once: a weep from it runs on or there is none)
                        z_top = yard.deck(here) * (1.0 - drop) - (high_ * 0.5 - 0.005)
                        if runs:
                            tank_run(xw, z_top, hand, wide, rng.uniform(0.6, 1.0))
                        else:
                            streak(xw, z_top, hand, 9.0, wide, rust=rng.uniform(0.55, 1.0), stop=row_at(xw, hand, SH if rng.random() < 0.5 else 0.6))
        if jap:
            # (hers, by the same lessons: clusters of two to four holes weeping and then bare plating for a few, about four
            #  holes in ten; each narrower than its hole and tapering, no two alike. From her casing's two rows most die on
            #  her casing, on one of its own rows or on the crease at its foot; about one in five runs on down the round of
            #  her hull, some of those into the dark band at her waterline. From the big holes low on the round: a weep
            #  that ends on one of its rows, or runs into the band.)
            #  (The review of 2026-11-24: seen close they were orange pinstripes, one width top to bottom and all alike, and from
            #  the battle camera they hardly showed. So each is broad at its head, 0.13 to 0.22 m to either side under the casing's
            #  holes and 0.18 to 0.3 under the big ones, with a soft core, tapering to a third and dying before its foot; of every
            #  width and length; in clusters with bare plating between; one hole in two weeps near her bollards, her hawse and
            #  her tower's foot; and most from her casing stop at the crease at its foot, as on the T boat. The few that run on
            #  over it are faint below it and die within a metre: `cross` of `streak`.)
            low_xs = row_places(rows[2])
            crease = lambda x_, hand_: row_at(x_, hand_, KaidaiHull.CF)
            # (The third review: from the battle camera her rust hardly read, 96 warm pixels against the German boat's 1,926, and
            #  what showed was near her bow. Her longest, five or six a side spread along her: from a bollard forward and one
            #  aft, the two ends of her tower's foot, and an upper slot or two; each holds its strength down her casing to the
            #  crease and runs on down the round of her hull into her dark band, as the German boat's longest do, narrowed and
            #  darkened below the crease: `hold` of `streak`. Laid first, so the rest keep clear of them.)
            longest = {PORT: [], STBD: []}
            for hand in (PORT, STBD):
                spots_ = [(c["bollards"][1] - 0.2, True), (c["bollards"][2] - 0.2, True)] + [(xe_, True) for xe_ in tower_ends]
                ups_ = [xx for xx in row_places(rows[0]) if not any(abs(xx - xl) < 1.0 for xl in low_xs)]
                for target in (rng.uniform(22.0, 34.0), rng.uniform(-42.0, -31.0)):
                    spots_.append((min(ups_, key=lambda xx: abs(xx - target)), False))
                for xw, from_deck in spots_:
                    xw += rng.uniform(-0.04, 0.04)
                    z_top = yard.deck(xw) - 0.05 if from_deck else yard.deck(xw) * (1.0 - rows[0][0]) - (rows[0][4][1] * 0.5 - 0.005)
                    room = min([abs(xw - xl) for xl in low_xs] + [9.0]) - 0.38      # (clear of her big low slots)
                    streak(xw, z_top, hand, 9.0, rng.uniform(0.18, 0.24), rust=rng.uniform(0.9, 1.0), stop=BOOT, hold=True, spread=min(0.6, room))
                    longest[hand].append(xw)
            # (The third review: the tower's whole length was weeping, nearly every slot beside it, all of a size, lighter than her
            #  black: a dotted row of little lamps, "little flowerpots". Now only the last metre and a half at each end of its foot
            #  weeps one hole in two; abreast of it her slots take the same clusters and gaps as the rest of her, one in four of
            #  the lower row and hardly any of the upper. Every weep from her casing's holes is no wider at its head than its
            #  hole, 0.1 m at most to either side; most are short (0.1 to 0.4 m) and faint (0.3 to 0.5), one or two in a cluster
            #  long (0.5 to 1 m); two or three a side run on over the crease, `cross`.)
            hot = [(bx_ - 2.6, bx_ + 2.6) for bx_ in c["bollards"]] + [(tw["x0"] - 1.5, tw["x0"]), (tw["tail"], tw["tail"] + 1.5), (c["anchor"][0] - 3.5, 99.0)]
            for k_row, r_ in enumerate(rows):
                drop, every, start, arch, long_, high_, xa_, xhi, skips = row_of(r_)
                for hand in (PORT, STBD):
                    left, gap, size, longs_, crossed = 0, rng.randint(0, 5), 0, (), 0
                    for here in row_places(r_):
                        near = any(a_ <= here <= b_ for a_, b_ in hot)
                        abreast = tw["tail"] + 1.5 < here < tw["x0"] - 1.5
                        if near:
                            if rng.random() < (0.5 if not late else 0.3):     # (her late fit: a year more of war, more rust)
                                continue
                            long_one = rng.random() < 0.35
                        else:
                            if left == 0:
                                if gap > 0:
                                    gap -= 1
                                    continue
                                size = left = rng.randint(2, 4)
                                longs_ = set(rng.sample(range(size), 2 if size == 4 and rng.random() < 0.5 else 1))
                            long_one = (size - left) in longs_
                            left -= 1
                            if left == 0:
                                gap = rng.randint(3, 9)
                            if abreast and k_row < 2:
                                if rng.random() < (0.93 if k_row == 0 else 0.25):
                                    continue
                            elif rng.random() < (0.15 if k_row != 1 else 0.4) * (0.5 if late else 1.0):     # (her middle row: fewer, or the two rows read as one dotted line)
                                continue
                        xw = here + rng.uniform(-0.03, 0.03)
                        z_top = yard.deck(here) * (1.0 - drop) - (high_ * 0.5 - 0.005)
                        if k_row < 2:
                            wide = rng.uniform(0.08, 0.1) if long_one else rng.uniform(0.05, 0.085)
                            over_low = any(abs(xw - xl) < 0.3 + wide + 0.05 for xl in low_xs)
                            if long_one and crossed < 3 and not over_low and rng.random() < 0.3:      # (on over the crease: faint below it, narrowed and dying down the round)
                                crossed += 1
                                streak(xw, z_top, hand, 9.0, wide, rust=rng.uniform(0.7, 1.0), stop=row_at(xw, hand, 0.28), cross=rng.uniform(0.3, 0.4))
                            elif long_one:
                                streak(xw, z_top, hand, rng.uniform(0.5, 1.0), wide, rust=rng.uniform(0.8, 1.0), floor=crease(xw, hand))
                            else:
                                streak(xw, z_top, hand, rng.uniform(0.1, 0.4), wide, rust=rng.uniform(0.3, 0.5), floor=crease(xw, hand))
                        else:                                 # (the big holes low on the round: on that sky-lit face darkened, never lighter than her black)
                            wide = rng.uniform(0.1, 0.17)
                            if rng.random() < 0.35:
                                streak(xw, z_top, hand, 9.0, wide, rust=rng.uniform(0.6, 1.0), stop=BOOT, end=rng.uniform(0.3, 0.5), dim=True)
                            else:
                                ends = [a_ for a_ in (0.07, 0.14, 0.21) if row_at(xw, hand, a_) < z_top - 0.1] or [0.07]
                                streak(xw, z_top, hand, 9.0, wide, rust=rng.uniform(0.5, 0.9), stop=row_at(xw, hand, rng.choice(ends)), dim=True)
        if itl:
            # (hers by the T boat's lessons, and the Japanese boat's.) Her longest first, so the rest keep clear of them: six
            #  a side, from a bollard forward and one aft, the two ends of her tower's foot and two upper slots
            #  amidships; broad (0.22 to 0.3 m to either side), seven points across with the middle three at full strength,
            #  wandering a little (`hold` and `broad` of `streak`). (The review of 2026-11-24: from the battle camera she read
            #  new from the yard, the few weeps that showed thin straight lines of one width, the orange pinstripes the T boat's
            #  review ruled out. The second review: five or six a side all alike, equally strong, equally long, each from her
            #  deck's edge into her band with a core 2-3 pixels wide, read as ruled pinstripes or frame ticks.) So only the two
            #  at the ends of her tower's foot run on into her band at full strength, spreading over their last 0.4-0.5 m into
            #  a soft fan 0.6-0.8 m to either side; the others stop 40 to 75% of the way down to her boot topping, on one of
            #  her side's own rows, each its own strength, holding over their first half and dying before their foot.
            lower_xs = row_places(rows[1])
            up_xs = row_places(rows[0])
            drop0, high0 = rows[0][0], rows[0][4][1]
            ita_pair = []                                     # (where the shorter of each pair at her tower's foot runs)

            def ita_stop(xw_, hand_, z_top_, frac_):
                """The row of her side's own nearest to so far down from z_top toward her boot topping, over her band."""
                want_ = z_top_ - frac_ * (z_top_ - BOOT)
                at_ = [row_at(xw_, hand_, a_) for a_ in ABOVE[:-1]]
                at_ = [z for z in at_ if BOOT + 0.36 < z < z_top_ - 0.3] or [max(BOOT + 0.36, min(want_, z_top_ - 0.3))]
                return min(at_, key=lambda z: abs(z - want_))
            for hand in (PORT, STBD):
                ends_ = list(tw["ends"])
                spots_ = [(xx + rng.uniform(-0.05, 0.05), True, xx in ends_) for xx in ita_long[hand]]
                mids_ = [xx for xx in up_xs if (fx(0.74) < xx < fx(0.26) if sov else fx(0.7) < xx < fx(0.3)) and all(abs(xx - sx_) > 3.0 for sx_, _, _ in spots_)]
                targets_ = [rng.uniform(6.0, 16.0), rng.uniform(-15.0, -5.0)]
                if fra:       # (France's boat, the review of 2026-11-25: six to eight a side, each its own length: from two bollards, the
                    #  two ends of her tower's foot, one slot bay, and a lower corner of each of her mounts' windows; her hawse's below)
                    targets_ = [rng.choice(targets_)]
                if sov and not fra:       # (the Soviet boat, the third review: her held weeps from three slot bays a side, not two)
                    targets_.append(rng.choice((rng.uniform(15.5, 18.5), rng.uniform(-18.5, -15.5))))
                for target in targets_:
                    if sov:
                        mids_ = [xx for xx in mids_ if all(abs(xx - sx_) > 3.0 for sx_, _, _ in spots_)]
                    if mids_:
                        spots_.append((min(mids_, key=lambda xx: abs(xx - target)) + rng.uniform(-0.1, 0.1), False, False))
                if fra:
                    for a_w, b_w, zt_w, zb_w in windows:
                        spots_.append((a_w + 0.14 if rng.random() < 0.5 else b_w - 0.14, None, False))
                for xw, from_deck, into in spots_:
                    if fra:   # (hers: down her casing's side to the crease at its foot, faded in and holding; from there a soft fan
                        #  over her tank's top, the pair at her tower's foot on into her band, the rest dying on the tank, each its own
                        #  length. Where she has no tank, down her side to one of its rows as the Italian boat's)
                        zc_f = row_at(xw, hand, SovHull.SH_SHARE)
                        tank_f = h._saddle(h._f(xw)) > 0.35
                        if from_deck is None:             # (from a window's lower corner: the sill is at the crease)
                            fra_fan(xw, hand, rng.uniform(0.08, 0.11), rng.uniform(0.3, 0.42), rng.uniform(0.6, 1.3), rng.uniform(0.75, 0.95))
                            continue
                        z_top = yard.deck(xw) - 0.05 if from_deck else yard.deck(xw) * (1.0 - drop0) - (high0 * 0.5 - 0.005)
                        # (the second review of 2026-11-25: cores 0.15-0.2 m across, a few levels off her grey from the battle
                        #  camera. Now 0.25-0.3 m of core, the middle three points at strength)
                        wide_f = rng.uniform(0.26, 0.3) if into else rng.uniform(0.23, 0.28)
                        rust_f = rng.uniform(0.9, 1.0) if into else rng.uniform(0.75, 1.0)
                        if tank_f:
                            if streak(xw, z_top, hand, 9.0, wide_f, rust=rust_f, stop=zc_f, to_crease=True, seven=True, broad=True,
                                      grow=None if from_deck else rng.uniform(0.07, 0.09) / wide_f):
                                # (only under a weep that was laid: one left out left its fan a lone blob on her tank)
                                fra_fan(xw, hand, wide_f * 0.85, rng.uniform(0.5, 0.7) if into else rng.uniform(0.38, 0.52), 9.0 if into else rng.uniform(0.6, 1.5),
                                        rust_f, into=into)
                        else:
                            streak(xw, z_top, hand, 9.0, wide_f, rust=rust_f, hold=True, stop=ita_stop(xw, hand, z_top, rng.uniform(0.45, 0.85)))
                        if into:      # (and beside each, a little toward the tower's middle, a narrower, fainter one dying a third of the way)
                            xc_ = xw - math.copysign(rng.uniform(0.42, 0.55), xw - 8.0)
                            zc_top = yard.deck(xc_) - 0.05
                            streak(xc_, zc_top, hand, 9.0, rng.uniform(0.1, 0.13), rust=rng.uniform(0.45, 0.55), hold=True, stop=ita_stop(xc_, hand, zc_top, 0.3))
                            ita_pair.append(xc_)
                        continue
                    z_top = yard.deck(xw) - 0.05 if from_deck else yard.deck(xw) * (1.0 - drop0) - (high0 * 0.5 - 0.005)
                    if sov and not fra and not into:      # (the Soviet boat's held weeps, the third review: from the battle camera none reached her band
                        #  and nothing showed on her tanks. From two bollards and three slot bays a side as from her tower's foot: over the
                        #  crease and down the whole tank side into her band, each a soft brown fan 0.5-0.7 m to either side at its foot;
                        #  one from a slot no wider at its head than half the slot, widening under it. Not France's: on her light
                        #  blue-grey, down the sky-lit tops of her tanks, they read as long brown slashes, evenly spaced; hers stop on
                        #  her casing's side as the Italian boat's do, and only the pair at her tower's foot runs on into her band)
                        if from_deck:
                            streak(xw, z_top, hand, 9.0, rng.uniform(0.2, 0.26), rust=rng.uniform(0.78, 1.0), stop=BOOT, hold=True,
                                   spread=rng.uniform(0.5, 0.7))
                        else:
                            w_h = rng.uniform(0.16, 0.2)
                            streak(xw, z_top, hand, 9.0, w_h, rust=rng.uniform(0.8, 1.0), stop=BOOT, hold=True, spread=rng.uniform(0.5, 0.7),
                                   grow=rng.uniform(0.07, 0.09) / w_h)
                        continue
                    if into:          # (the pair at her tower's foot: on into her band, a soft fan at their foot; and beside each,
                        #  a little toward the tower's middle, a narrower, fainter one that dies a third of the way down: rust gathers there)
                        streak(xw, z_top, hand, 9.0, rng.uniform(0.25, 0.3), rust=rng.uniform(0.93, 1.0), stop=BOOT, hold=True,
                               spread=rng.uniform(0.5, 0.7) if sov else rng.uniform(0.6, 0.8), fan=rng.uniform(0.4, 0.5))
                        xc_ = xw - math.copysign(rng.uniform(0.4, 0.52), xw - 1.5)
                        zc_top = yard.deck(xc_) - 0.05
                        w_in, r_in, f_in = rng.uniform(0.15, 0.2), rng.uniform(0.65, 0.9), rng.uniform(0.28, 0.45)
                        if sov:       # (the review of 2026-11-25: the two side by side at one strength read as a held pair. The inner one
                            #  half the main one's width and strength, dying a third of the way down)
                            w_in, r_in, f_in = rng.uniform(0.125, 0.15), rng.uniform(0.47, 0.52), 0.33
                        streak(xc_, zc_top, hand, 9.0, w_in, rust=r_in, hold=True, stop=ita_stop(xc_, hand, zc_top, f_in))
                        ita_pair.append(xc_)
                    else:
                        streak(xw, z_top, hand, 9.0, rng.uniform(0.22, 0.28), rust=rng.uniform(0.6, 1.0), hold=True,
                               stop=ita_stop(xw, hand, z_top, rng.uniform(0.4, 0.75)))
            # The rest weep from her slots by bays: a short bay in three weeps nothing, a long one always weeps; in a bay about
            #  half the holes have no weep. One a bay is a long one, 0.9 to 1.6 m (and about half the other weeping holes of her
            #  upper row's bays, a quarter of her lower row's), 0.14-0.2 m to either side and at most 0.4 of its slot,
            #  broad-cored, at strength over its first two thirds before it dies: from her upper row three in five of those
            #  that would reach her band run on into it at part strength and the rest die on one of her side's rows over it,
            #  the lower row's all into it. Of the rest most are a middling run (0.3-0.6 m, fainter, broad-cored too) and a
            #  few a faint run of 3 to 15 cm no wider than the hole. (The review of 2026-11-24: one under nearly every hole, all
            #  the same short crisp wedge at full strength under the lip, they read as a dotted line of little flowerpots. The
            #  second review: at 0.6-1.2 m and 0.07-0.16 m they hardly registered from the battle camera, and between her
            #  longest her side read as clean grey: 15 to 20 brown runs a side should show.)
            if sov:           # (the Soviet boat: round limber holes along the tops of her saddle tanks, in runs, on the 0.21 row)
                rl_ = random.Random(6007)
                for hand in (PORT, STBD):
                    xh_ = fx(0.7) + rl_.uniform(0.0, 1.0)
                    while xh_ < fx(0.3):
                        if any(abs(xh_ - xl_) < 0.5 for xl_ in ita_long[hand]):
                            xh_ += 1.1
                            continue
                        for k_h in range(rl_.choice((4, 5, 6))):
                            xx_ = xh_ + 1.1 * k_h
                            if xx_ > fx(0.3) or any(abs(xx_ - xo) < wo + 0.14 and zb < 0.7 < zt for xo, wo, zt, zb in laid[hand]):
                                continue
                            p_, n_h = h.side(xx_, row_at(xx_, hand, 0.21), hand)
                            m.use(yard.half(xx_))
                            m.disc(p_ + n_h * 0.014, n_h, 0.08, "hole", 10)
                            laid[hand].append((xx_, 0.1, p_.z + 0.09, p_.z - 0.09))
                            limbers.append((xx_, 0.1, p_.z + 0.09, p_.z - 0.09))
                        xh_ += 1.1 * 6 + rl_.uniform(1.5, 4.0)

            def sov_bay(bay, k_row, drop, high_, hand, weeping, longs_, middling):
                """The Soviet boat's weeps from one bay of slots (the third review: most were flat-topped orange blocks with
                straight sides as wide as the slot, full strength right under its lip and all about one length, so that from
                the battle camera they read as a dotted row of orange tiles, "little flowerpots" again). A long one starts
                0.06-0.09 m to either side under its slot, widens to 0.11-0.15 m two fifths of the way down and tapers out; a
                middling one is 0.035-0.05 m to either side, soft, and about a third of them are left out; every one fades in
                over its first third; their lengths are spread from 0.1 to 1.6 m, and no two neighbours end alike (where her
                tanks' crease stops most of them, the one beside a weep that ends on it ends short of it)."""
                shorts_ = [k for k in weeping if k not in longs_ and k not in middling]
                middling = [k for k in middling if rng.random() > 0.33]
                if fra:       # (France's boat, the review of 2026-11-25: the short ones read as a dotted row of ticks; half of them go)
                    shorts_ = [k for k in shorts_ if rng.random() < 0.5]
                prev_ = None
                for k in sorted(longs_ + middling + shorts_):
                    here = bay[k]
                    sl_ = ita_len(here)
                    xw = here + rng.uniform(-0.25, 0.25) * sl_
                    z_top = yard.deck(here) * (1.0 - drop) - (high_ * 0.5 - 0.005)
                    zc_h = row_at(xw, hand, SovHull.SH_SHARE)
                    tank_ = h._saddle(h._f(xw)) > 0.35
                    kind = 0 if k in longs_ else 1 if k in middling else 2
                    span_ = ((0.5, 1.6), (0.1, 0.5), (0.03, 0.12))[kind]
                    for tries in range(8):
                        l_, on_ = rng.uniform(*span_), None
                        eff = min(l_, z_top - BOOT - 0.02)
                        if tank_ and z_top - l_ < zc_h - 0.02:
                            on_ = rng.random() < 0.85
                            eff = z_top - zc_h + (0.0 if on_ else 0.05)
                        if prev_ is None or abs(eff - prev_) > 0.25 * max(eff, prev_):
                            break
                        if tries >= 2 and kind < 2 and tank_:
                            span_ = (0.1, max(0.12, 0.8 * (z_top - zc_h)))
                    prev_ = eff
                    if kind == 0 and fra and tank_:   # (France's boat, the review of 2026-11-25: one long a bay, 0.8-1.5 m of her skin:
                        #  down her casing's side to the crease, and on over her tank's top as a small soft fan)
                        l_ = rng.uniform(0.8, 1.5)
                        wide, head = rng.uniform(0.14, 0.19), min(rng.uniform(0.06, 0.09), sl_ * 0.25)
                        rust_ = rng.uniform(0.85, 1.0)
                        if l_ - (z_top - zc_h) > 0.2:
                            if streak(xw, z_top, hand, 9.0, wide, rust=rust_, stop=zc_h, to_crease=True, seven=True, grow=head / wide):
                                fra_fan(xw, hand, wide * 0.85, rng.uniform(0.28, 0.42), max(0.45, l_ - (z_top - zc_h)), rust_ * 0.9)
                        else:
                            streak(xw, z_top, hand, l_, wide, rust=rust_, stop=max(z_top - l_, zc_h), keep=rng.uniform(0.62, 0.72), seven=True, grow=head / wide)
                    elif kind == 0:
                        wide, head = rng.uniform(0.11, 0.15), min(rng.uniform(0.06, 0.09), sl_ * 0.25)
                        rust_, keep_ = rng.uniform(0.85, 1.0), rng.uniform(0.62, 0.72)
                        if fra:
                            l_ = rng.uniform(0.8, 1.5)
                        if not tank_ and z_top - l_ < BOOT + 0.4:
                            if k_row == 1 or rng.random() < 0.6 or z_top - (BOOT + 0.36) < 0.45:     # (into her band at part strength)
                                streak(xw, z_top, hand, 9.0, wide, rust=rust_, stop=BOOT, end=rng.uniform(0.45, 0.6), keep=keep_, seven=True, grow=head / wide)
                            else:             # (or dying on one of her side's rows over it)
                                streak(xw, z_top, hand, 9.0, wide, rust=rust_, stop=ita_stop(xw, hand, z_top, rng.uniform(0.75, 1.0)), keep=keep_, seven=True,
                                       grow=head / wide)
                        else:
                            streak(xw, z_top, hand, l_, wide, rust=rust_, stop=max(z_top - l_, BOOT + 0.02), keep=keep_, seven=True, grow=head / wide, crease=on_)
                    elif kind == 1:
                        streak(xw, z_top, hand, l_, rng.uniform(0.035, 0.05), rust=rng.uniform(0.6, 0.85), stop=max(z_top - l_, BOOT + 0.02), keep=0.45, seven=True,
                               crease=on_)
                    else:
                        streak(xw, z_top, hand, l_, min(rng.uniform(0.025, 0.045), sl_ * 0.3), rust=rng.uniform(0.2, 0.5), stop=z_top - l_)
            for k_row, r_ in enumerate(rows):
                drop, every, start, arch, long_, high_, xa_, xhi, skips = row_of(r_)
                for hand in (PORT, STBD):
                    for bay in ita_bays[k_row]:
                        if rng.random() < (0.0 if len(bay) >= 4 else 0.3 if k_row == 0 else 0.4):     # (a long bay always weeps)
                            continue
                        idx_ = list(range(len(bay)))
                        rng.shuffle(idx_)
                        weeping = idx_[:max(1, (len(bay) + rng.randint(-1, 1)) // 2 + (len(bay) // 5 if sov else 0))]      # (the Soviet boat's a few more)
                        ends_ = fra and (bay[0] > fx(0.15) or bay[-1] < fx(0.8))
                        if ends_:
                            # (France's boat, the review of 2026-11-25: where her upper row runs alone toward her ends, one weep in two or
                            #  three holes and one long one a stretch)
                            weeping = idx_[:max(1, int(round(len(bay) / rng.uniform(2.0, 3.0))))]
                        longs_, middling = [], []
                        for j_, k in enumerate(weeping):       # (the first a long one nearly always, the rest by lot)
                            luck_ = rng.random()
                            if (j_ == 0 and (luck_ < 0.92 or ends_)) or (j_ > 0 and not ends_ and luck_ < (0.55 if k_row == 0 else 0.25)):
                                longs_.append(k)
                            elif luck_ < (0.85 if j_ > 0 else 1.0):
                                middling.append(k)
                        if sov:
                            sov_bay(bay, k_row, drop, high_, hand, weeping, longs_, middling)
                            continue
                        for k in weeping:
                            here = bay[k]
                            sl_ = ita_len(here)
                            xw = here + rng.uniform(-0.3, 0.3) * sl_
                            z_top = yard.deck(here) * (1.0 - drop) - (high_ * 0.5 - 0.005)
                            if k in longs_:
                                long, wide = rng.uniform(0.9, 1.6), (min(rng.uniform(0.17, 0.24), sl_ * 0.5) if sov else min(rng.uniform(0.14, 0.2), sl_ * 0.4))
                                rust_, keep_ = rng.uniform(0.85, 1.0), rng.uniform(0.62, 0.72)
                                if z_top - long < BOOT + 0.4:
                                    if k_row == 1 or rng.random() < 0.6 or z_top - (BOOT + 0.36) < 0.45:     # (into her band at part strength)
                                        streak(xw, z_top, hand, 9.0, wide, rust=rust_, stop=BOOT, end=rng.uniform(0.45, 0.6), keep=keep_, broad=True)
                                    else:             # (or dying on one of her side's rows over it)
                                        streak(xw, z_top, hand, 9.0, wide, rust=rust_, stop=ita_stop(xw, hand, z_top, rng.uniform(0.75, 1.0)), keep=keep_, broad=True)
                                else:
                                    streak(xw, z_top, hand, long, wide, rust=rust_, stop=z_top - long, keep=keep_, broad=True)
                            elif k in middling:
                                long = min(rng.uniform(0.3, 0.6), z_top - (BOOT + 0.4))
                                streak(xw, z_top, hand, long, min(rng.uniform(0.12, 0.17), sl_ * 0.36) if sov else min(rng.uniform(0.1, 0.14), sl_ * 0.3),
                                       rust=rng.uniform(0.6, 0.85), stop=z_top - long, keep=0.45, broad=True)
                            else:
                                long = rng.uniform(0.03, 0.15)
                                streak(xw, z_top, hand, long, min(rng.uniform(0.025, 0.075), sl_ * 0.3), rust=rng.uniform(0.2, 0.5), stop=z_top - long)
        if fra:               # (her fore casing's slots weep by bays as her side's do (the review of 2026-11-25: a weep under most holes, short
            #  and alike, read as dotted ticks): one hole in two or three weeps, one long a bay, the rest each its own length, every
            #  one faded in over its first third)
            fbays = {}
            for x_, zr_, b_ in fore_slots:
                fbays.setdefault(b_, []).append((x_, zr_))
            for b_, holes_ in sorted(fbays.items()):
                for hand in (PORT, STBD):
                    if len(holes_) < 3 and rng.random() < 0.4:
                        continue
                    pick = rng.sample(range(len(holes_)), max(1, int(round(len(holes_) / rng.uniform(2.0, 3.0)))))
                    prev_ = None
                    for j_, k in enumerate(pick):
                        x_, zr_ = holes_[k]
                        z_top = zr_ - 0.055
                        room = z_top - BOOT - 0.05
                        for _ in range(6):
                            long = min(rng.uniform(0.45, 1.1) if j_ == 0 else rng.uniform(0.12, 0.4), room)
                            if prev_ is None or abs(long - prev_) > 0.25 * max(long, prev_):
                                break
                        prev_ = long
                        if long < 0.08:
                            continue
                        streak(x_ + rng.uniform(-0.12, 0.12), z_top, hand, long, rng.uniform(0.07, 0.1) if j_ == 0 else rng.uniform(0.035, 0.05),
                               rust=rng.uniform(0.8, 1.0) if j_ == 0 else rng.uniform(0.55, 0.8), stop=z_top - long, keep=0.6 if j_ == 0 else 0.4, seven=True)
        for r_ in (rows if not (uk or jap or itl) else ()):
            drop, every, start, arch, long_, high_, x, xhi, skips = row_of(r_)
            drip, broad = (0.0 if arch else 0.06, 1.0) if len(r_) == 4 else (high_ * 0.5 - 0.005, long_ / 0.44)
            while x < xhi:
                for hand in (PORT, STBD):
                    if any(a_ <= x <= b_ for a_, b_ in skips):
                        continue
                    if rng.random() < (0.3 if holes else 0.76):   # (no two alike: some die half way down, most run into the dark band)
                        streak(x + rng.uniform(-0.06, 0.06), yard.deck(x) * (1.0 - drop) - drip, hand, rng.uniform(0.2, 1.5), rng.uniform(0.14, 0.3) * broad,
                               rust=rng.uniform(0.55, 1.0))
                x += every
        # Salt dries in a pale chalky bloom along her casing's edge: runs a few metres long, swelling and dying away,
        # laid on her side's own net of points: the three rows from her deck's edge down (above her slots, where no
        # rust runs: two things lying on her skin must never overlap, for neither can show through the other). Between
        # the runs a pale wedge here and there runs down from the deck's edge.
        ub = h.u_of(yard.break_x)
        net = sorted(set([u for u in (-1.0 + 2.0 * k / FRAMES for k in range(FRAMES + 1)) if abs(u - ub) > 0.6 / FRAMES] + [ub]))
        shares = [0.0] + ABOVE
        # (the lowest row the bloom may touch, where it has died away to nothing: the first one clear of her slots' tops)
        clear = (yard.deck(0.0) * (1.0 - min(r_[0] for r_ in rows)) + 0.1 - BOOT) / (yard.deck(0.0) - BOOT)
        low_row = min([j for j in range(1, len(shares)) if shares[j] >= clear - 0.005] + [len(shares) - 2], default=len(shares) - 2)
        low_row = min(low_row, len(shares) - 2)
        if uk:                # (hers lies on the three rows from her deck's edge down to just over her upper row of holes, and paler)
            low_row = shares.index(0.84)
        elif jap or itl:      # (Japan's boat and Italy's: the rows from her deck's edge down to the one just over her upper row of slots)
            low_row = shares.index(0.86)

        def knot(u, j, hand):
            zd = h.deck_z(h.frame_x(u) + h.lean(u))
            wt = min(BOOT / zd, 0.6)
            return h.point(u, wt + (1.0 - wt) * shares[j], hand)

        def knot_down(u, depth, hand):
            """The point on frame u so far below her deck's edge, on the frame's own line between two of its rows."""
            top = knot(u, len(shares) - 1, hand)
            zt_ = top.z - depth
            for j in range(len(shares) - 1, 0, -1):
                a_, b_ = knot(u, j, hand), knot(u, j - 1, hand)
                if b_.z <= zt_ + 1e-9:
                    return a_.lerp(b_, min(max((a_.z - zt_) / max(a_.z - b_.z, 1e-6), 0.0), 1.0))
            return knot(u, 0, hand)
        keep_clear = [(a_ - 0.5, b_ + 0.5) for a_, b_ in bulges] + [(bx - 0.75, bx + 0.6) for bx in c.get("bollards", ())]
        if jap:               # (and where her longest weeps begin at the ends of her tower's foot)
            keep_clear += [(xe_ - 0.5, xe_ + 0.5) for xe_ in tower_ends]
        if itl:               # (Italy's boat: where her longest weeps begin at her deck's edge, and the pairs at her tower's foot)
            keep_clear += [(xe_ - 0.5, xe_ + 0.5) for xe_ in ita_long[PORT] + ita_long[STBD]] + [(xe_ - 0.4, xe_ + 0.4) for xe_ in ita_pair]
        def lay_rows(hand, i, count, js, value, lift=0.008, paint=None):
            """A soft patch lying on her side's own net of points: frames net[i] to net[i + count], a place at each and
            one half way between each two, on the rows `js` (top first); value(place, row) -> the salt it carries. In the
            paint of the skin under it (the Soviet boat's tanks are not her casing's side)."""
            for part, keep in (("aft", lambda u: u <= ub), ("fore", lambda u: u >= ub)):
                lines, ks = [[] for _ in js], []
                for k in range(2 * count + 1):
                    ua, ub_ = net[min(i + k // 2, len(net) - 1)], net[min(i + (k + 1) // 2, len(net) - 1)]
                    if not (keep(ua) and keep(ub_)):
                        continue
                    for row, jj in zip(lines, js):
                        row.append((knot(ua, jj, hand) + knot(ub_, jj, hand)) * 0.5)
                    ks.append(k)
                if len(ks) > 1:
                    m.use(part)
                    got = m.bands(lines, [Vector((0.0, hand * 0.45, 0.9))] * len(ks), paint or SIDE, lift)
                    for r, row in enumerate(got):
                        for v, k in zip(row, ks):
                            val = value(k, r)
                            if val > 0.0:
                                pale[key(v)] = val

        if jap:               # (Japan's boat, the review of 2026-11-24: from the battle camera her weathering did not read)
            # A faint film of salt here and there low on the round of her hull: laid on her side's own rows from the 0.21
            # row (clear under her low row of big slots) down to the row over her waterline, between the weeps.
            #  (The third review: at 0.22 to 0.38 these were the brightest marks on her hull, a dashed white line along her
            #  waterline of one size and spacing ("road paint"), and seen close each was a blocky pale square, because each
            #  point drew its own strength. That strip stays wet under way; her salt is up on her casing and tower now. So
            #  these are a bare film (0.05 to 0.1), laid in runs of every length with gaps of every length under a slow
            #  swell 30 to 50 m long that leaves whole stretches of her clean; each patch's strength a smooth function of
            #  its place (nothing finer than 1.5 m), dying over two stations or more at each end and to nothing on its top
            #  and bottom rows; a quarter of them two or three times longer and fainter.)
            js = [shares.index(0.21) - k for k in range(4)]   # (the 0.21 row first; the first and the last carry none)
            for hand in (PORT, STBD):
                env_k, env_p = 2.0 * math.pi / rng.uniform(30.0, 50.0), rng.uniform(0.0, 6.3)
                i = min(k for k in range(len(net)) if h.frame_x(net[k]) > -40.0 + rng.uniform(0.0, 4.0))
                while i < len(net) - 2 and h.frame_x(net[i]) < 40.0:
                    lean_ = rng.random() < 0.25                # (a long faint one)
                    count = rng.randint(3, 9) * (rng.randint(2, 3) if lean_ else 1)
                    count = min(count, len(net) - 1 - i)
                    xa_, xz_ = h.frame_x(net[i]), h.frame_x(net[min(i + count, len(net) - 1)])
                    env = 0.5 + 0.5 * math.sin((xa_ + xz_) * 0.5 * env_k + env_p)
                    if env < 0.35 or count < 3:                # (a clean stretch of her)
                        i += rng.randint(1, 10)
                        continue
                    if any(a_ - 0.4 < xz_ and xa_ < b_ + 0.4 for a_, b_ in bulges) or any(
                            zb < row_at(xo, hand, 0.21) + 0.05 and xa_ - wo - 0.15 < xo < xz_ + wo + 0.15 for xo, wo, zt, zb in laid[hand]):
                        i += 1
                        continue
                    peak = rng.uniform(0.05, 0.1) * (0.6 if lean_ else 1.0) * env
                    p1, p2, p3, p4 = (rng.uniform(0.0, 6.3) for _ in range(4))
                    span_ = max(xz_ - xa_, 0.5)

                    def value(k, r, count=count, peak=peak, p1=p1, p2=p2, p3=p3, p4=p4, xa_=xa_, span_=span_):
                        if r in (0, 3):
                            return 0.0
                        n2 = 2.0 * count
                        if k < 2 or k > n2 - 2:                # (dies over two stations at each end)
                            return 0.0
                        t = (k - 2.0) / max(n2 - 4.0, 1.0)
                        xk = xa_ + span_ * k / n2
                        along = math.sin(math.pi * t) ** 1.3 * (0.65 + 0.35 * math.sin(xk * 1.7 + p1) * math.sin(xk * 3.9 + p4))
                        mid = 1.5 + 0.4 * math.sin(xk * 0.9 + p2)      # (it wanders up and down the round of her hull)
                        reach = 1.0 + 0.3 * math.sin(xk * 1.3 + p3)
                        return peak * along * max(0.0, 1.0 - abs(r - mid) / reach)
                    lay_rows(hand, i, count, js, value)
                    i += count + rng.randint(1, 10)
        if uk:
            # Salt dries in broad soft patches over the flat tops of her saddle tanks, a few metres long and each its own
            # shape: laid on her side's own rows from the foot of her casing down to the 0.24 row (above the seam along
            # the round of her tanks), clear of the weeps that run on over them and of the bulges round her tubes.
            js = [shares.index(SH) - k for k in range(5)]     # (the casing's foot first; the first and the last carry none)
            for hand in (PORT, STBD):
                i = min(k for k in range(len(net)) if h.frame_x(net[k]) > -19.0 + rng.uniform(0.0, 3.0))
                while i < len(net) - 2 and h.frame_x(net[i]) < 25.0:
                    count = rng.randint(4, 9)
                    xa_, xz_ = h.frame_x(net[i]), h.frame_x(net[min(i + count, len(net) - 1)])
                    if any(a_ - 0.4 < xz_ and xa_ < b_ + 0.4 for a_, b_ in bulges) or any(
                            zb < 1.12 and xa_ - wo - 0.15 < xo < xz_ + wo + 0.15 for xo, wo, zt, zb in laid[hand]):
                        i += 1
                        continue
                    peak = rng.uniform(0.2, 0.35)              # (at 0.45 to 0.75 they read from the battle camera as white glare)
                    p1, p2, p3 = (rng.uniform(0.0, 6.3) for _ in range(3))
                    holes = [rng.uniform(0.55, 1.0) for _ in range(5 * (2 * count + 1))]

                    def value(k, r, count=count, peak=peak, p1=p1, p2=p2, p3=p3, holes=holes):
                        if r in (0, 4):
                            return 0.0
                        t = k / (2.0 * count)
                        along = math.sin(math.pi * t) ** 0.7 * (0.75 + 0.25 * math.sin(7.0 * t + p1))
                        mid = 2.0 + 0.7 * math.sin(4.0 * t + p2)       # (it wanders up and down the round of the tank)
                        reach = 1.4 + 0.4 * math.sin(5.0 * t + p3)
                        return peak * along * max(0.0, 1.0 - abs(r - mid) / reach) * holes[5 * k + r]
                    lay_rows(hand, i, count, js, value)
                    i += count + rng.randint(2, 6)

            # Her plates' butts: upright seams on her own frames, the plates three and a half metres long and each strake's
            # butts half a plate from the next one's. Group 1's are riveted (a row of rivets either side), Group 3's welded
            # (a plain line). Clear of the weeps, the holes of her lower row and the bulges round her tubes.
            def at_z(line, zc):
                for a_, b_ in zip(line, line[1:]):
                    if b_.z > a_.z and a_.z - 1e-6 <= zc <= b_.z + 1e-6:
                        return a_.lerp(b_, (zc - a_.z) / (b_.z - a_.z))
                return None

            def butt(k, hand, strake):
                u = -1.0 + 2.0 * k / FRAMES
                line = [knot(u, j, hand) for j in range(len(shares))]
                xf = line[0].x
                s36, s77, sh = h.point(u, 0.36, hand).z, h.point(u, 0.766, hand).z, line[shares.index(SH)].z
                z_lo, z_hi = {"side": (BOOT + 0.03, s36 - 0.04), "top": (s36 + 0.04, sh - 0.025), "casing": (sh + 0.025, s77 - 0.04)}[strake]
                if z_hi - z_lo < 0.08 or any(zb < z_hi and zt > z_lo and abs(xf - xo) < wo + 0.08 for xo, wo, zt, zb in laid[hand]):
                    return False
                if strake == "casing" and any(abs(xf - xl) < 0.42 for xl in lower_xs):
                    return False
                pts = [at_z(line, z_lo)] + [q for q in line if z_lo + 0.015 < q.z < z_hi - 0.015] + [at_z(line, z_hi)]
                if any(q is None for q in pts):
                    return False
                nrm = [((pts[min(j_ + 1, len(pts) - 1)] - pts[max(j_ - 1, 0)]).cross(X) * hand).normalized() for j_ in range(len(pts))]
                m.use(yard.half(xf))
                m.strip(pts, nrm, 0.016 if h.group == 1 else 0.011, "seam", 0.012)
                laid[hand].append((xf, 0.03, z_hi, z_lo))
                if h.group == 1:
                    for a_, b_, na, nb_ in zip(pts, pts[1:], nrm, nrm[1:]):
                        t_ = (b_ - a_).normalized()
                        d_ = 0.07
                        while d_ < (b_ - a_).length - 0.03:
                            q = a_ + t_ * d_
                            n_ = na.lerp(nb_, d_ / (b_ - a_).length).normalized()
                            for dx in (-0.045, 0.045):
                                c_ = q + X * dx + n_ * 0.013
                                m.add([c_ - X * 0.014, c_ - t_ * 0.014, c_ + X * 0.014, c_ + t_ * 0.014], [(0, 1, 2, 3)], "seam", False, lambda w, o=n_: o)
                            d_ += 0.14
                return True

            # (what her plating's seams keep clear of, by hand: (x from, x to, z from, z to). The review of 2026-11-24:
            #  laid only over her middle, her forward 15 m and after 20 m were bare, and her bow seen close was a plain
            #  dark wall. Now from end to end, clear of her stem and bulb, the cheeks of Group 3's bow pair, her fore
            #  planes' glands and the blades housed over them, her anchor's recess, and Group 3's stern tube)
            fittings = [(40.6, 99.0, -9.0, 99.0), (-99.0, -40.5, -9.0, 99.0), (35.2, 36.9, 1.3, 99.0)]
            if h.group != 1:
                fittings += [(33.2, 40.3, -9.0, 1.2), (-99.0, -39.2, -9.0, 1.2)]
            fit_by = {PORT: fittings, STBD: fittings + [(37.85, 39.25, 1.15, 2.05)]}

            def butt_clear(k, hand, strake):
                u = -1.0 + 2.0 * k / FRAMES
                line = [knot(u, j, hand) for j in range(len(shares))]
                s36, s77, sh = h.point(u, 0.36, hand).z, h.point(u, 0.766, hand).z, line[shares.index(SH)].z
                z_lo, z_hi = {"side": (BOOT + 0.03, s36 - 0.04), "top": (s36 + 0.04, sh - 0.025), "casing": (sh + 0.025, s77 - 0.04)}[strake]
                xs_ = [q.x for q in line if z_lo - 0.1 < q.z < z_hi + 0.1] or [line[0].x]
                return not any(a_ < max(xs_) and min(xs_) < b_ and c_ < z_hi and z_lo < d_ for a_, b_, c_, d_ in fit_by[hand])

            def lay_butts():
                x_mid = h.frame_x(0.0)
                for hand in (PORT, STBD):
                    for strake, phase in (("side", 0.0), ("top", 1.75), ("casing", 0.0)):
                        used = set()
                        for n_ in range(-13, 14):
                            xt = x_mid + phase + 3.5 * n_
                            if not -40.5 < xt < 40.8 or any(a_ - 0.3 < xt < b_ + 0.3 for a_, b_ in bulges):
                                continue
                            k0 = int(round((h.u_of(xt) + 1.0) * FRAMES * 0.5))
                            for k in (k0, k0 + 1, k0 - 1, k0 + 2):
                                if 0 < k < FRAMES and k not in used and butt_clear(k, hand, strake) and butt(k, hand, strake):
                                    used.add(k)
                                    break

            def landing(hand, j, xa, xb):
                """A strake's landing down her bow: a seam along one of her side's own rows (so it lies across no ridge of
                her skin), broken wherever a weep or a fitting lies across it; riveted either side on Group 1."""
                run = []

                def flush(run):
                    if len(run) < 3:
                        return
                    pts, nrm = [q for q, _ in run], [n for _, n in run]
                    m.use(yard.half(pts[0].x))
                    m.strip(pts, nrm, 0.016 if h.group == 1 else 0.011, "seam", 0.012)
                    if h.group != 1:
                        return
                    d_ = 0.07                                 # (a rivet every 14 cm, either side of the landing)
                    for a_, b_, na, nb_ in zip(pts, pts[1:], nrm, nrm[1:]):
                        leg_ = (b_ - a_).length
                        t_ = (b_ - a_) / leg_
                        while d_ < leg_:
                            q = a_ + t_ * d_
                            n_ = na.lerp(nb_, d_ / leg_).normalized()
                            up_ = n_.cross(t_).normalized()
                            if up_.z < 0:
                                up_ = -up_
                            for dz in (-0.045, 0.045):
                                c_ = q + up_ * dz + n_ * 0.013
                                m.add([c_ - t_ * 0.014, c_ - up_ * 0.014, c_ + t_ * 0.014, c_ + up_ * 0.014], [(0, 1, 2, 3)], "seam", False, lambda w, o=n_: o)
                            d_ += 0.14
                        d_ -= leg_
                for k in range(1, FRAMES):
                    u = -1.0 + 2.0 * k / FRAMES
                    q = knot(u, j, hand)
                    if not xa <= q.x <= xb:
                        continue
                    a = knot(min(u + 0.01, 1.0), j, hand) - knot(max(u - 0.01, -1.0), j, hand)
                    b = knot(u, j + 1, hand) - knot(u, j - 1, hand)
                    n_ = a.cross(b).normalized()
                    if n_.y * hand < 0:
                        n_ = -n_
                    # (a weep or a run of salt breaks it; a butt (laid as 3 cm wide) meets it and does not)
                    if any(wo > 0.05 and zb - 0.03 < q.z < zt + 0.03 and abs(q.x - xo) < wo + 0.06 for xo, wo, zt, zb in laid[hand]) or any(
                            a_ - 0.1 < q.x < b_ + 0.1 and c_ - 0.06 < q.z < d_ + 0.06 for a_, b_, c_, d_ in fit_by[hand]):
                        flush(run)
                        run = []
                    else:
                        run.append((q, n_))
                flush(run)
        if sov:
            # (the Soviet boat, as the T boat: salt dries in broad soft patches over the tops of her saddle tanks, a few metres long
            #  and each its own shape, laid on her side's own rows from the foot of her casing down the round of her tanks, clear
            #  of the weeps that run on over them and of her limber holes)
            js = [shares.index(SovHull.SH_SHARE) - k for k in range(5)]
            for hand in (PORT, STBD):
                i = min(k for k in range(len(net)) if h.frame_x(net[k]) > fx(0.72) + rng.uniform(0.0, 3.0))
                while i < len(net) - 2 and h.frame_x(net[i]) < fx(0.3):
                    count = rng.randint(4, 9)
                    xa_, xz_ = h.frame_x(net[i]), h.frame_x(net[min(i + count, len(net) - 1)])
                    if any(zb < 0.9 and xa_ - wo - 0.15 < xo < xz_ + wo + 0.15 for xo, wo, zt, zb in laid[hand]):
                        i += 1
                        continue
                    peak = rng.uniform(0.2, 0.34)
                    p1, p2, p3 = (rng.uniform(0.0, 6.3) for _ in range(3))
                    holes = [rng.uniform(0.55, 1.0) for _ in range(5 * (2 * count + 1))]

                    def value(k, r, count=count, peak=peak, p1=p1, p2=p2, p3=p3, holes=holes):
                        if r in (0, 4):
                            return 0.0
                        t = k / (2.0 * count)
                        along = math.sin(math.pi * t) ** 0.7 * (0.75 + 0.25 * math.sin(7.0 * t + p1))
                        mid = 2.0 + 0.7 * math.sin(4.0 * t + p2)
                        reach = 1.4 + 0.4 * math.sin(5.0 * t + p3)
                        return peak * along * max(0.0, 1.0 - abs(r - mid) / reach) * holes[5 * k + r]
                    lay_rows(hand, i, count, js, value, paint="hull")
                    laid[hand].append(((xa_ + xz_) * 0.5, (xz_ - xa_) * 0.5, 0.86, 0.5))
                    limbers.append(((xa_ + xz_) * 0.5, (xz_ - xa_) * 0.5, 0.86, 0.5))      # (a seam may cross it: see her tanks' plating)
                    i += count + rng.randint(2, 6)
        bloomed = {PORT: [], STBD: []}
        bloom_runs = {PORT: [], STBD: []}                     # (and each run's strength: the Soviet boat's waterway carries it too)
        # (Britain's boat, the review of 2026-11-24: from the battle camera her bloom was a dashed line of near-white bars
        #  down both sides, of one length and spacing, straight along the deck's edge above and the 0.84 row below: the
        #  "road paint" the salt lesson forbids. So her runs are of every length, one frame to twelve, with gaps of one
        #  to eight; how much the deck's edge carries wanders; and so does how deep the bloom reaches: at some places it
        #  dies on the 0.84 row, at others it runs on toward the next row down, its lowest points laid part way down that
        #  flat of her skin (never across a ridge of it), and never where a weep from her upper holes begins.)
        uku = uk or jap or itl
        if uku:
            row_dn = low_row - 1
            weep_tops = {hand_: [(xo, wo) for xo, wo, zt, zb in laid[hand_] if zt > row_at(xo, hand_, shares[row_dn]) - 0.01] for hand_ in (PORT, STBD)}
        for hand in (PORT, STBD):
            i = 3
            while i < len(net) - 8:
                count = rng.randint(3, 8) if not uku else min(rng.randint(3, 12) if sov else rng.randint(1, 12) if uk or itl else rng.randint(3, 14), len(net) - 1 - i)       # (so many frames long, and not past her stem)
                peak = rng.uniform(0.45, 0.75) if not uku else rng.uniform(0.5, 0.7) if sov else rng.uniform(0.45, 0.65) if itl else rng.uniform(0.5, 0.75)     # (Italy's: at 0.3 to 0.5 it did not read from the battle camera)
                # (the Soviet boat, the third review: from the battle camera no bloom showed along her deck's edge. Stronger, evener
                #  along each run, and laid on the waterway along her deck's edge as well (below), so that it shows from above)
                swell = [rng.uniform(0.7 if sov else 0.45 if not uku else 0.3, 1.0) for _ in range(2 * count + 1)]
                ph3 = rng.uniform(0.0, 6.3)
                if uku and any(a_ < h.frame_x(net[min(i + count, len(net) - 1)]) and h.frame_x(net[i]) < b_ for a_, b_ in keep_clear):
                    i += rng.randint(1, 3)                    # (not over the bulges round her tubes, nor where the weeps under her bollards run)
                    continue
                bloomed[hand].append((h.frame_x(net[i]), h.frame_x(net[min(i + count, len(net) - 1)])))
                bloom_runs[hand].append((h.frame_x(net[i]), h.frame_x(net[min(i + count, len(net) - 1)]), peak))
                ph1, ph2 = (rng.uniform(0.0, 6.3), rng.uniform(0.0, 6.3)) if uku else (0.0, 0.0)
                for part, keep in (("aft", lambda u: u <= ub), ("fore", lambda u: u >= ub)):
                    lines, values, deep = [[] for _ in range(len(shares) - low_row + (1 if uku else 0))], [], []
                    for k in range(2 * count + 1):           # (a place at every frame and one half way between each two)
                        ua, ub_ = net[min(i + k // 2, len(net) - 1)], net[min(i + (k + 1) // 2, len(net) - 1)]
                        if not (keep(ua) and keep(ub_)):
                            continue
                        if jap:                                # (Japan's boat: at fixed depths under her deck's edge, so that at her high bow it is no
                            #  taller than amidships: the third review found a pale square there, 0.6 m deep on her 4.3 m side)
                            for row, dd in zip(lines, (0.0, 0.13, 0.26)):
                                row.append((knot_down(ua, dd, hand) + knot_down(ub_, dd, hand)) * 0.5)
                        else:
                            for row, jj in zip(lines, range(len(shares) - 1, low_row - 1, -1)):
                                row.append((knot(ua, jj, hand) + knot(ub_, jj, hand)) * 0.5)
                        along = max(0.0, math.sin(math.pi * k / (2 * count))) ** 0.6
                        if jap:                                # (each place's strength a smooth function of where it is, nothing finer than
                            #  1.5 m, and dying over two stations or more at each end: drawn place by place it broke up along her
                            #  mesh into blocky squares)
                            xk = lines[0][-1].x
                            along = max(0.0, math.sin(math.pi * k / (2 * count))) ** 1.4
                            values.append(peak * along * (0.65 + 0.35 * math.sin(xk * 1.7 + ph1) * math.sin(xk * 3.9 + ph3)))
                        else:
                            values.append(peak * swell[k] * along)
                        if uku:                                # (how far down toward the next row it reaches here: 0 dies on the 0.84 row)
                            xk = lines[0][-1].x
                            d_ = 0.85 * along * max(0.0, 0.65 * math.sin(xk * 1.9 + ph1) + 0.45 * math.sin(xk * 4.7 + ph2))
                            if sov:                            # (the Soviet boat's: its foot never a hard line along the tops of her slots)
                                d_ = max(d_, 0.35 * along)
                            if any(abs(xk - xo) < wo + 0.45 for xo, wo in weep_tops[hand]):
                                d_ = 0.0
                            # (a sliver at least, so that every point is in a face. Japan's boat: her upper slots are close under it, and in places
                            #  it runs down over them, never where a weep begins: the review of 2026-11-24 found it unread from the battle camera)
                            d_ = min(max(d_, 0.03), 0.85 if uk or itl else 0.6)
                            lo_ = (knot(ua, row_dn, hand) + knot(ub_, row_dn, hand)) * 0.5 if not jap else (knot_down(ua, 0.4, hand) + knot_down(ub_, 0.4, hand)) * 0.5
                            lines[-1].append(lines[-2][-1].lerp(lo_, d_))
                            deep.append(d_)
                    if len(values) > 1:
                        m.use(part)
                        got = m.bands(lines, [Vector((0, hand, 0))] * len(values), SIDE, 0.008)
                        if uku:                                # (the deck's edge, the 0.92 row, the 0.84 row, its lowest points: none)
                            for k, (value, d_) in enumerate(zip(values, deep)):
                                xk = got[0][k].x
                                pale[key(got[0][k])] = value * ((0.6 if sov else 0.45) + (0.3 if sov else 0.4) * (0.5 + 0.5 * math.sin(xk * 2.3 + ph2)))
                                pale[key(got[1][k])] = value
                                pale[key(got[2][k])] = value * (0.75 * min(1.0, max(0.0, d_ - 0.03) / 0.3) if jap else
                                                                0.35 + 0.4 * min(1.0, max(0.0, d_ - 0.03) / 0.3) if sov else 0.6 * max(0.0, d_ - 0.03) / 0.82)
                            continue
                        for n_, row in enumerate(got[:-1]):   # (most a little under the deck's edge, fading out down her side; the lowest row carries none)
                            share = (0.7, 1.0, 0.5, 0.25)[min(n_, 3)] if len(got) > 3 else (0.75, 1.0)[min(n_, 1)]
                            for v, value in zip(row, values):
                                pale[key(v)] = value * share
                i += count + (rng.randint(1, 3) if not uku else rng.randint(1, 8) if uk else rng.randint(2, 7) if sov else rng.randint(1, 5))
        x = -L * 0.46
        while x < L * 0.47 and not (jap or itl):
            for hand in (PORT, STBD):
                if rng.random() < (0.3 if itl else 0.5) and not any(a - 0.5 < x < b + 0.5 for a, b in bloomed[hand]) and not any(a_ - 0.5 < x < b_ + 0.5 for a_, b_ in bulges):
                    streak(x, yard.deck(x) - 0.03, hand, rng.uniform(0.3, 0.7), rng.uniform(0.12, 0.22), salt=rng.uniform(0.12, 0.24) if itl else rng.uniform(0.2, 0.38),
                           floor=yard.deck(x) * (1.0 - min(r_[0] for r_ in rows)) + 0.12)
            x += rng.uniform(0.35, 0.8)
        if jap or itl:
            # (Italy's boat, the review of 2026-11-24, as Japan's: from the battle camera no salt showed on her side but along her
            #  deck's edge. So she has these runs too, fainter on her grey.)
            # (The third review: her low salt sat in one pale band along her waterline, where the sea keeps her wet; salt dries
            #  where spray lands and dries out, up on her casing and her tower. So, besides the bloom under her deck's edge, six
            #  to ten runs a side down her casing's upright side from her deck's edge in the gaps of the bloom, stopping just over
            #  her upper row of slots: built as her tower's runs are, a ribbon with a core, broad and faint, palest a quarter of
            #  the way down and thinning to nothing at its foot and edges, each broken along its length by its own slow wander)
            for hand in (PORT, STBD):
                spans = sorted(bloomed[hand])
                gaps_ = [(a1 + 0.1, b0 - 0.1) for (a0, a1), (b0, b1) in zip(spans, spans[1:]) if b0 - a1 > 0.45]
                if jap:
                    gaps_ = [g_ for g_ in gaps_ if not (tw["tail"] - 0.5 < g_[1] and g_[0] < tw["x0"] + 0.5) and not any(a_ - 0.3 < g_[1] and g_[0] < b_ + 0.3 for a_, b_ in keep_clear)
                             and not (c["gun_aft"] - 2.3 < g_[1] and g_[0] < c["gun_aft"] + 2.3)]
                else:
                    gaps_ = [g_ for g_ in gaps_ if not any(a_ - 0.3 < g_[1] and g_[0] < b_ + 0.3 for a_, b_ in keep_clear) and fx(0.97) < g_[0] and g_[1] < fx(0.06)]
                rng.shuffle(gaps_)
                want, done = rng.randint(6, 10), []
                for g0, g1 in gaps_:
                    if len(done) >= want:
                        break
                    wide = min(rng.uniform(0.12, 0.2), (g1 - g0) * 0.5)
                    if wide < 0.08:
                        continue
                    xr = rng.uniform(g0 + wide, g1 - wide) if g1 - g0 > 2.0 * wide else (g0 + g1) * 0.5
                    if any(abs(xr - d_) < 3.0 for d_ in done):
                        continue
                    zd_ = h.side(xr, 99.0, hand)[0].z
                    z_lo = yard.deck(xr) * (1.0 - rows[0][0]) + rows[0][4][1] * 0.5 + 0.05      # (just over her upper row of slots)
                    if zd_ - 0.03 - z_lo < 0.15 or any(zb < zd_ and zt > z_lo and abs(xr - xo) < wo + wide + 0.05 for xo, wo, zt, zb in laid[hand]):
                        continue
                    done.append(xr)
                    laid[hand].append((xr, wide, zd_ - 0.02, z_lo))
                    nst = 8
                    zs_ = [zd_ - 0.02 - (zd_ - 0.02 - z_lo) * n_ / (nst - 1.0) for n_ in range(nst)]
                    pts_ = [h.side(xr, z, hand) for z in zs_]
                    q_ = [q for q, _ in pts_]
                    nn_ = [Vector(d) for _, d in pts_]
                    sides_ = [(q_[min(n_ + 1, nst - 1)] - q_[max(n_ - 1, 0)]).cross(nn_[n_]).normalized() for n_ in range(nst)]
                    ph_, peak = rng.uniform(0.0, 6.3), (rng.uniform(0.2, 0.32) if jap or sov else rng.uniform(0.15, 0.25))
                    widths = [wide * (1.0 if n_ / (nst - 1.0) < 0.6 else 1.0 - 0.75 * ((n_ / (nst - 1.0) - 0.6) / 0.4) ** 1.2) for n_ in range(nst)]
                    lines_ = [[q + s_ * w_ * f_ for q, s_, w_ in zip(q_, sides_, widths)] for f_ in (1.0, 0.66, 0.33, 0.0, -0.33, -0.66, -1.0)]
                    m.use(yard.half(xr))
                    got = m.bands(lines_, nn_, SIDE, 0.008)
                    for n_ in range(nst):
                        t_ = n_ / (nst - 1.0)
                        v_ = peak * ((0.55 + 0.45 * t_ / 0.25) if t_ <= 0.25 else (1.0 - (t_ - 0.25) / 0.75) ** 1.3) * (0.8 + 0.2 * math.sin(zs_[n_] * 9.0 + ph_))
                        for j, sh_ in enumerate((0.0, 0.3, 0.75, 1.0, 0.75, 0.3, 0.0)):
                            pale[key(got[j][n_])] = v_ * sh_
        bollards = c.get("bollards", (L * 0.36, L * 0.24, -L * 0.27, -L * 0.38))
        ax_, az_ = c.get("anchor", (L * 0.4, yard.deck(L * 0.4) * 0.5))
        for bx in bollards:                                                   # (under her bollards)
            for hand in (PORT, STBD):
                for d in (-0.2, 0.15):
                    if jap:           # (a broad one and, beside it, often a narrower, shorter one: most die at her casing's foot, a few run
                        #  on over it, faint)
                        if d > 0 and rng.random() < 0.3 or 46.3 < bx + d < 48.9:     # (none over her housed bow planes)
                            continue
                        if d < 0 and bx in (c["bollards"][1], c["bollards"][2]):      # (her longest is here already)
                            continue
                        xw, wide, rust = bx + d + rng.uniform(-0.06, 0.06), rng.uniform(0.15, 0.22) * (1.0 if d < 0 else 0.7), rng.uniform(0.7, 1.0)
                        luck = rng.random()
                        if luck < 0.25:
                            streak(xw, yard.deck(bx) - 0.05, hand, 9.0, wide, rust=rust, stop=row_at(xw, hand, rng.choice((0.28, 0.21))), cross=rng.uniform(0.25, 0.4))
                        else:
                            streak(xw, yard.deck(bx) - 0.05, hand, 9.0, wide, rust=rust, stop=row_at(xw, hand, KaidaiHull.CF if luck < 0.75 or d > 0 else 0.5))
                    elif itl:         # (one of the two, or none: two side by side read as a comb. The bollard her longest weep runs from on
                        #  this side has that one only; from most of the others a soft run that dies half way down her side, broad-cored)
                        if any(abs(bx + d - xl_) < 0.6 for xl_ in ita_long[hand]) or any(abs(bx - xl_) < 0.6 for xl_ in ita_long[hand]):
                            continue
                        if (d > 0) != (random.Random(int(bx * 100.0) + 7 * hand).random() < 0.5) or rng.random() < 0.2:
                            continue
                        xw, wide, rust = bx + d + rng.uniform(-0.05, 0.05), rng.uniform(0.12, 0.18), rng.uniform(0.65, 0.9)
                        streak(xw, yard.deck(bx) - 0.05, hand, 9.0, wide, rust=rust, stop=row_at(xw, hand, rng.choice((0.48, 0.58, 0.68))), seven=True, broad=not sov, keep=0.4)
                    elif not uk:
                        streak(bx + d, yard.deck(bx) - 0.05, hand, rng.uniform(0.9, 1.8), 0.18, rust=rng.uniform(0.75, 1.0))
                    elif not any(a_ - 0.3 < bx + d < b_ + 0.3 for a_, b_ in bulges):
                        runs = rng.random() < 0.5
                        xw, wide, rust = bx + d + rng.uniform(-0.05, 0.05), rng.uniform(0.13, 0.2), rng.uniform(0.75, 1.0)
                        if runs:
                            tank_run(xw, yard.deck(bx) - 0.05, hand, wide, rust)
                        else:
                            streak(xw, yard.deck(bx) - 0.05, hand, 9.0, wide, rust=rust, stop=row_at(bx + d, hand, SH))
        if not uk and not jap and not itl:
            for d in (-0.3, 0.0, 0.25):                                       # (and under her anchor's bed)
                streak(ax_ + d, az_ - 0.24, STBD, rng.uniform(0.8, 1.5), 0.14, rust=1.0)
        else:                 # (no two alike, and none over the caps or cheeks of her bow tubes below)
            if itl:           # (Italy's boat, the review of 2026-11-24: two thin parallel lines under her hawse. One clearly the longest,
                #  broad and held, from her pocket's lower lip into her band; one or two short faint ones beside it)
                lip_ = 0.42 if fra else 0.3                    # (France's boat: an anchor each side, her pockets a little larger)
                for hand_a in ((PORT, STBD) if fra else (STBD,)):
                    d0 = rng.uniform(-0.12, 0.12)
                    if fra and hand_a in pockets:              # (France's boat, the review of 2026-11-25: from the lower lip of her recessed
                        #  pocket, broad and brown, the longest weep on her bow; it had read as a grey shadow)
                        xa_p, xb_p, zlo_p, _ = pockets[hand_a]
                        d0 = (xa_p + xb_p) * 0.5 - ax_ + rng.uniform(-0.06, 0.06)
                        lip_ = az_ - zlo_p + 0.02
                        streak(ax_ + d0, az_ - lip_, hand_a, 9.0, rng.uniform(0.16, 0.19), rust=rng.uniform(0.92, 1.0), stop=BOOT, hold=True,
                               spread=rng.uniform(0.34, 0.42), broad=True)
                    else:
                        streak(ax_ + d0, az_ - lip_, hand_a, 9.0, rng.uniform(0.15, 0.19), rust=rng.uniform(0.85, 1.0), stop=BOOT, hold=True, spread=rng.uniform(0.28, 0.36))
                    for d in rng.sample((-0.4, -0.3, 0.3, 0.4), rng.randint(1, 2)):
                        long = rng.uniform(0.12, 0.35)
                        streak(ax_ + d0 + d, az_ - lip_ + 0.03 - rng.uniform(0.0, 0.04), hand_a, long, rng.uniform(0.05, 0.08), rust=rng.uniform(0.3, 0.55),
                               stop=az_ - lip_ - long, seven=True)
            elif jap:         # (the review of 2026-11-24: three alike, side by side, read as a comb. Two or three, each its own width, start
                #  and length, one clearly the longest)
                spots = [(-0.3, 0.07, 0.0), (0.02, 0.15, 0.05), (0.3, 0.1, 0.02)]
                longest = rng.randrange(3)
                if rng.random() < 0.4:
                    gone = (longest + rng.randint(1, 2)) % 3
                    spots.pop(gone)
                    longest -= 1 if gone < longest else 0      # (the longest keeps its place in the list)
                for k, (d, wide, down) in enumerate(spots):
                    d, zt_ = d + rng.uniform(-0.06, 0.06), az_ - 0.33 - down - rng.uniform(0.0, 0.03)
                    zs_ = [row_at(ax_ + d, STBD, a_) for a_ in ABOVE]
                    ends = [z for z in zs_ if 1.0 <= z <= zt_ - 0.2]
                    if not ends:
                        continue
                    stop_ = ends[0] if k == longest else rng.choice([z for z in ends if z > zt_ - 0.75] or ends[-1:])
                    streak(ax_ + d, zt_, STBD, 9.0, wide * rng.uniform(0.85, 1.2), rust=rng.uniform(0.75, 1.0) if k == longest else rng.uniform(0.5, 0.8), stop=stop_)
            else:
                for _ in range(rng.randint(2, 4)):
                    d, zt_ = rng.uniform(-0.5, 0.4), az_ - 0.33 - rng.uniform(0.0, 0.06)
                    # (down to a row over her bulb's knuckle on Group 1, over the cheek on Group 3: with 1.25 m as the
                    #  floor no row was ever found and her anchor's bed wept nothing)
                    ends = [z for z in (row_at(ax_ + d, STBD, a_) for a_ in ABOVE) if (0.5 if itl else 0.78 if h.group == 1 else 1.0) <= z <= zt_ - 0.2]
                    if ends:
                        streak(ax_ + d, zt_, STBD, 9.0, rng.uniform(0.07, 0.17), rust=rng.uniform(0.55, 1.0), stop=rng.choice(ends))
            # her plates' butts and the landings down her bow (laid last, so that they keep clear of every weep)
            if jap:           # (Japan's boat: upright seams on her own frames, her plates about 3.5 m long and each strake's butts half a
                #  plate from the next one's, in four strakes between her waterline, the seam low on the round of her hull, the crease
                #  at her casing's foot, the seam along her casing and her deck's edge; clear of the weeps, her slots and her gun's brackets)
                lat = {k_: row_places(rows[k_]) for k_ in (0, 1)}

                def near_slot(x_, k_):
                    return any(abs(x_ - xs_) < 0.175 + 0.06 for xs_ in lat[k_])

                def at_z(line, zc):
                    for a_, b_ in zip(line, line[1:]):
                        if b_.z > a_.z and a_.z - 1e-6 <= zc <= b_.z + 1e-6:
                            return a_.lerp(b_, (zc - a_.z) / (b_.z - a_.z))
                    return None

                def crosses(pts, x_, half_, z_a, z_b):
                    """Whether a line of points up her side (it leans with her frames toward her ends) passes within half_ of
                    the upright line x_ between the heights z_a and z_b."""
                    lo_, hi_ = max(min(z_a, z_b), pts[0].z), min(max(z_a, z_b), pts[-1].z)
                    if hi_ < lo_:
                        return False
                    for zz in (lo_, hi_, (lo_ + hi_) * 0.5):
                        q = at_z(pts, zz)
                        if q is not None and abs(q.x - x_) < half_:
                            return True
                    return False

                def rivets(pts, nrm):
                    """A rivet every 14 cm either side of a seam (her bow and her counter: the third review found them plain)."""
                    d_ = 0.07
                    for a_, b_, na, nb_ in zip(pts, pts[1:], nrm, nrm[1:]):
                        leg_ = (b_ - a_).length
                        if leg_ < 1e-6:
                            continue
                        t_ = (b_ - a_) / leg_
                        while d_ < leg_:
                            q = a_ + t_ * d_
                            n_ = na.lerp(nb_, d_ / leg_).normalized()
                            off = n_.cross(t_).normalized()
                            for s_ in (-0.045, 0.045):
                                c_ = q + off * s_ + n_ * 0.013
                                m.add([c_ - t_ * 0.013, c_ - off * 0.013, c_ + t_ * 0.013, c_ + off * 0.013], [(0, 1, 2, 3)], "seam", False, lambda w, o=n_: o)
                            d_ += 0.14
                        d_ -= leg_
                ends_ = abs                                   # (her bow and her counter: |x| over 44 m)

                def kd_butt(k, hand, strake):
                    u = -1.0 + 2.0 * k / FRAMES
                    line = [knot(u, j, hand) for j in range(len(shares))]
                    xf = line[0].x
                    s_lo, s_hi, zc = h.point(u, h.seams[0][0], hand).z, h.point(u, h.seams[1][0], hand).z, line[shares.index(KaidaiHull.CF)].z
                    z_lo, z_hi = {"low": (BOOT + 0.03, s_lo - 0.04), "round": (s_lo + 0.04, zc - 0.03), "casing": (zc + 0.03, s_hi - 0.04),
                                  "top": (s_hi + 0.04, line[-1].z - 0.05)}[strake]
                    if z_hi - z_lo < 0.1:
                        return False
                    pts = [at_z(line, z_lo)] + [q for q in line if z_lo + 0.015 < q.z < z_hi - 0.015] + [at_z(line, z_hi)]
                    if any(q is None for q in pts) or min(abs(q.y) for q in pts) < 0.2:
                        return False
                    # (clear of the weeps, her slots, her gun's brackets, her bow planes' housing and her anchor's pocket; at her
                    #  ends her frames lean with her stem and her counter, so each is tested where the butt passes it)
                    if any(crosses(pts, xo, wo + 0.08, zt, zb) for xo, wo, zt, zb in laid[hand]):
                        return False
                    if strake == "round" and any(crosses(pts, xl, 0.42, z_lo, z_hi) for xl in low_xs):
                        return False
                    for k_r in ((1,) if strake == "casing" else (0,) if strake == "top" else ()):
                        drop_, high_r = rows[k_r][0], rows[k_r][4][1]
                        if any(abs(xs_ - xf) < 3.0 and crosses(pts, xs_, 0.175 + 0.06, yard.deck(xs_) * (1.0 - drop_) - high_r, yard.deck(xs_) * (1.0 - drop_) + high_r)
                               for xs_ in lat[k_r]):
                            return False
                    if strake == "top" and any(abs(xf - gx - d_) < 0.2 for d_ in (-1.2, 0.0, 1.2)):
                        return False
                    if any(46.75 < q.x < 48.45 for q in pts) or (hand == STBD and any(crosses(pts, ax_, 0.65, az_ - 0.45, az_ + 0.45) for _ in (0,))):
                        return False
                    nrm = [((pts[min(j_ + 1, len(pts) - 1)] - pts[max(j_ - 1, 0)]).cross(X) * hand).normalized() for j_ in range(len(pts))]
                    m.use(yard.half(xf))
                    m.strip(pts, nrm, 0.014, "seam", 0.012)
                    if ends_(xf) > 44.0:
                        rivets(pts, nrm)
                    for a_, b_ in zip(pts, pts[1:]):         # (as a butt, 3 cm wide, along its lean: a landing meets it and is not broken)
                        laid[hand].append(((a_.x + b_.x) * 0.5, 0.03, max(a_.z, b_.z), min(a_.z, b_.z)))
                    return True
                for hand in (PORT, STBD):
                    for strake, phase in (("low", 0.0), ("round", 1.75), ("casing", 0.0), ("top", 1.75)):
                        used = set()
                        for n_ in range(-16, 17):
                            xt = h.frame_x(0.0) + phase + 3.5 * n_
                            # (the third review: her high bow, the largest face nearest the battle camera, and her stern quarter were
                            #  plain plates; now her plating runs from her counter to her stem)
                            if not -53.0 < xt < 53.5:
                                continue
                            k0 = int(round((h.u_of(xt) + 1.0) * FRAMES * 0.5))
                            for k in (k0, k0 + 1, k0 - 1, k0 + 2, k0 - 2, k0 + 3):
                                if 0 < k < FRAMES and k not in used and kd_butt(k, hand, strake):
                                    used.add(k)
                                    break

                def kd_landing(hand, at, xa, xb):
                    """A strake's landing at her bow or her counter, on from the plain seams of her middle body: a riveted seam
                    along her sheer, at(u) -> the point on frame u, broken wherever a weep, a slot or a fitting lies across it."""
                    run = []

                    def flush(run):
                        if len(run) < 3:
                            return
                        pts, nrm = [q for q, _ in run], [n for _, n in run]
                        m.use(yard.half(pts[0].x))
                        m.strip(pts, nrm, 0.016, "seam", 0.012)
                        rivets(pts, nrm)
                    for k in range(1, FRAMES):
                        u = -1.0 + 2.0 * k / FRAMES
                        q = at(u)
                        if not xa <= q.x <= xb:
                            continue
                        a = at(min(u + 0.01, 1.0)) - at(max(u - 0.01, -1.0))
                        n_ = a.cross(Z).normalized()
                        if n_.y * hand < 0:
                            n_ = -n_
                        bad = abs(q.y) < 0.1 or any(wo > 0.05 and zb - 0.03 < q.z < zt + 0.03 and abs(q.x - xo) < wo + 0.06 for xo, wo, zt, zb in laid[hand]) or (
                            46.75 < q.x < 48.45) or (hand == STBD and abs(q.x - ax_) < 0.65 and abs(q.z - az_) < 0.5) or any(
                            abs(q.x - xs_) < 0.175 + 0.06 and abs(q.z - yard.deck(xs_) * (1.0 - rows[k_r][0])) < rows[k_r][4][1] * 0.5 + 0.06
                            for k_r in (0, 1) for xs_ in lat[k_r] if abs(xs_ - q.x) < 0.5)
                        if bad:
                            flush(run)
                            run = []
                        else:
                            run.append((q, n_))
                    flush(run)
                for hand in (PORT, STBD):
                    for share in (h.seams[0][0], h.seams[1][0]):
                        kd_landing(hand, lambda u, sh_=share, hand_=hand: h.point(u, sh_, hand_), 48.45, 99.0)
                        kd_landing(hand, lambda u, sh_=share, hand_=hand: h.point(u, sh_, hand_), -99.0, -44.0)
                    # (and the line of her casing's foot, on its own row, where the crease along it dies away toward her ends)
                    jc_ = shares.index(KaidaiHull.CF)
                    kd_landing(hand, lambda u, hand_=hand: knot(u, jc_, hand_), 43.0, 99.0)
                    kd_landing(hand, lambda u, hand_=hand: knot(u, jc_, hand_), -99.0, -47.0)
            if itl:           # (Italy's boat: upright seams on her own frames, her plates 3.5 m long and each strake's butts half a plate
                #  from the next one's, in three strakes between her boot topping, her two seams and her deck's edge, riveted;
                #  clear of the weeps, her slots, her folded fore planes and her anchor's pocket)
                def at_z(line, zc):
                    for a_, b_ in zip(line, line[1:]):
                        if b_.z > a_.z and a_.z - 1e-6 <= zc <= b_.z + 1e-6:
                            return a_.lerp(b_, (zc - a_.z) / (b_.z - a_.z))
                    return None
                slot_at = [(row_of(r_), row_places(r_)) for r_ in rows]

                def ita_butt(k, hand, strake):
                    u = -1.0 + 2.0 * k / FRAMES
                    line = [knot(u, j, hand) for j in range(len(shares))]
                    xf = line[0].x
                    s_lo, s_hi = h.point(u, h.seams[0][0], hand).z, h.point(u, h.seams[1][0], hand).z
                    z_lo, z_hi = {"low": (BOOT + 0.03, s_lo - 0.04), "mid": (s_lo + 0.04, s_hi - 0.04), "top": (s_hi + 0.04, line[-1].z - 0.05)}[strake]
                    if z_hi - z_lo < 0.12:
                        return False
                    pts = [at_z(line, z_lo)] + [q for q in line if z_lo + 0.015 < q.z < z_hi - 0.015] + [at_z(line, z_hi)]
                    if any(q is None for q in pts) or min(abs(q.y) for q in pts) < 0.25:
                        return False
                    if any(zb < z_hi and zt > z_lo and abs(xf - xo) < wo + 0.08 for xo, wo, zt, zb in laid[hand]):
                        return False
                    for (drop_, every_, start_, arch_, long_s, high_s, *_), xs_all in slot_at:
                        zs_ = yard.deck(xf) * (1.0 - drop_)
                        if z_lo - high_s < zs_ < z_hi + high_s and any(abs(xs_ - xf) < long_s * 0.5 + 0.06 for xs_ in xs_all):
                            return False
                    if xf > fx(0.09 if ita else 0.035) or ((hand == STBD or fra) and abs(xf - ax_) < 0.8):
                        return False
                    if sov and strake != "top" and fx(0.86) < xf < fx(0.16):     # (the Soviet boat's saddle tanks: their own welded plating, below)
                        return False
                    if sov and (fx(0.1) < xf < fx(0.06) if fra else fx(0.088) < xf < fx(0.052)) and z_lo < (2.6 if fra else 2.4):     # (nor under her housed fore planes: their blades reach 2.3 m)
                        return False
                    if sov:                    # (her frames lean at the ends: a butt runs plumb up the plate, not along the lean)
                        xv_ = pts[len(pts) // 2].x
                        pts = [h.side(xv_, q.z, hand)[0] for q in pts]
                    nrm = [((pts[min(j_ + 1, len(pts) - 1)] - pts[max(j_ - 1, 0)]).cross(X) * hand).normalized() for j_ in range(len(pts))]
                    m.use(yard.half(xf))
                    m.strip(pts, nrm, 0.014, "seam", 0.012)
                    for a_, b_, na, nb_ in zip(pts, pts[1:], nrm, nrm[1:]):
                        leg_ = (b_ - a_).length
                        if leg_ < 1e-6:
                            continue
                        t_ = (b_ - a_) / leg_
                        d_ = 0.07
                        while d_ < leg_ - 0.03:
                            q = a_ + t_ * d_
                            n_ = na.lerp(nb_, d_ / leg_).normalized()
                            for dx in (-0.045, 0.045):
                                c_ = q + X * dx + n_ * 0.013
                                m.add([c_ - X * 0.013, c_ - t_ * 0.013, c_ + X * 0.013, c_ + t_ * 0.013], [(0, 1, 2, 3)], "seam", False, lambda w, o=n_: o)
                            d_ += 0.14
                    laid[hand].append((xf, 0.03, z_hi, z_lo))
                    return True
                for hand in (PORT, STBD):
                    for strake, phase in (("low", 0.0), ("mid", 1.75), ("top", 0.0)):
                        used = set()
                        for n_ in range(-12, 13):
                            xt = h.frame_x(0.0) + phase + 3.5 * n_
                            if not fx(0.97) < xt < fx(0.069 if ita else 0.035):
                                continue
                            k0 = int(round((h.u_of(xt) + 1.0) * FRAMES * 0.5))
                            for k in (k0, k0 + 1, k0 - 1, k0 + 2, k0 - 2):
                                if 0 < k < FRAMES and k not in used and ita_butt(k, hand, strake):
                                    used.add(k)
                                    break
                if sov:       # (the Soviet boat's saddle tanks, the review of 2026-11-25: close up one blank sheet with a row of limber
                    #  holes. Welded, so plain seams with no rivets, as Group 3's: a landing along two of her side's own rows over
                    #  the round of her tanks (0.14, at their shoulder, and 0.34, up on their tops) from 0.2 to 0.8 of her length,
                    #  and butts every 3.5 m in the three strakes between her boot topping, those landings and her casing's foot,
                    #  each strake's half a plate from the next one's; clear of the weeps and their fans, her limber holes and her
                    #  slots, as `laid` has them. A seam may cross a patch of salt: that is her skin's own points, under it)
                    salt_ = {e_ for e_ in limbers if e_[1] > 0.3}
                    holes_ = {e_ for e_ in limbers if e_[1] <= 0.3}
                    j14, j34, jc_ = shares.index(0.14), shares.index(0.34), shares.index(SovHull.SH_SHARE)
                    xt0_, xt1_ = fx(0.8), fx(0.2)

                    def tank_butt(k, hand, j_lo, j_hi):
                        u = -1.0 + 2.0 * k / FRAMES
                        if abs(u - ub) < 1.5 / FRAMES:
                            return False
                        line = [knot(u, j, hand) for j in range(len(shares))]
                        z_lo = BOOT + 0.03 if j_lo is None else line[j_lo].z + 0.03
                        z_hi = line[j_hi].z - (0.025 if j_hi == jc_ else 0.03)
                        pts = [at_z(line, z_lo)] + [q for q in line if z_lo + 0.015 < q.z < z_hi - 0.015] + [at_z(line, z_hi)]
                        if any(q is None for q in pts) or z_hi - z_lo < 0.05:
                            return False
                        xf = line[0].x
                        if any(zb < z_hi + 0.02 and zt > z_lo - 0.02 and abs(xf - xo) < wo + 0.08 for xo, wo, zt, zb in laid[hand] if (xo, wo, zt, zb) not in salt_):
                            return False
                        for (drop_, every_, start_, arch_, long_s, high_s, *_), xs_all in slot_at:
                            zs_ = yard.deck(xf) * (1.0 - drop_)
                            if z_lo - high_s < zs_ < z_hi + high_s and any(abs(xs_ - xf) < long_s * 0.5 + 0.06 for xs_ in xs_all):
                                return False
                        nrm = [((pts[min(j_ + 1, len(pts) - 1)] - pts[max(j_ - 1, 0)]).cross(X) * hand).normalized() for j_ in range(len(pts))]
                        m.use(yard.half(xf))
                        m.strip(pts, nrm, 0.012, "seam", 0.012)
                        laid[hand].append((xf, 0.03, z_hi, z_lo))
                        return True

                    def tank_bad(q, hand):
                        for e_ in laid[hand]:
                            xo, wo, zt, zb = e_
                            if e_ in salt_:
                                continue
                            if e_ in holes_:      # (a limber hole on the 0.21 row: only if its round reaches the landing)
                                if abs(q.x - xo) < 0.13 and abs(q.z - (zt + zb) * 0.5) < 0.1:
                                    return True
                            elif wo > 0.05 and zb - 0.03 < q.z < zt + 0.03 and abs(q.x - xo) < wo + 0.06:
                                return True
                        return any(abs(xs_ - q.x) < long_s * 0.5 + 0.06 and abs(q.z - yard.deck(xs_) * (1.0 - drop_)) < high_s * 0.5 + 0.06
                                   for (drop_, every_, start_, arch_, long_s, high_s, *_), xs_all in slot_at for xs_ in xs_all if abs(xs_ - q.x) < 0.5)

                    def tank_landing(hand, j):
                        run = []

                        def flush(run):
                            if len(run) < 3:
                                return
                            pts = [q for q, _ in run]
                            m.use(yard.half(pts[len(pts) // 2].x))
                            m.strip(pts, [n for _, n in run], 0.012, "seam", 0.012)
                        for u in net:
                            q = knot(u, j, hand)
                            if not xt0_ <= q.x <= xt1_:
                                flush(run)
                                run = []
                                continue
                            a = knot(min(u + 0.01, 1.0), j, hand) - knot(max(u - 0.01, -1.0), j, hand)
                            b = knot(u, j + 1, hand) - knot(u, j - 1, hand)
                            n_ = a.cross(b).normalized()
                            if n_.y * hand < 0:
                                n_ = -n_
                            if u == ub:           # (on her break's ragged line, where her skin's own row lies)
                                zd_ = h.deck_z(h.frame_x(u) + h.lean(u))
                                wt_ = min(BOOT / zd_, 0.6)
                                q = q + X * yard.jag_at(wt_ + (1.0 - wt_) * shares[j], hand)
                            if tank_bad(q, hand):
                                flush(run)
                                run = []
                            else:
                                run.append((q, n_))
                            if u == ub:           # (her two halves each their own piece, meeting at her break)
                                flush(run)
                                run = run[-1:]
                        flush(run)
                    for hand in (PORT, STBD):
                        for j_lo, j_hi, phase in ((None, j14, 0.0), (j14, j34, 1.75), (j34, jc_, 0.0)):
                            used = set()
                            for n_ in range(-12, 13):
                                xt = h.frame_x(0.0) + phase + 3.5 * n_
                                if not xt0_ + 0.3 < xt < xt1_ - 0.3:
                                    continue
                                k0 = int(round((h.u_of(xt) + 1.0) * FRAMES * 0.5))
                                for k in (k0, k0 + 1, k0 - 1, k0 + 2, k0 - 2):
                                    if 0 < k < FRAMES and k not in used and tank_butt(k, hand, j_lo, j_hi):
                                        used.add(k)
                                        break
                        for j in (j14, j34):
                            tank_landing(hand, j)
            if uk:
                lay_butts()
                for hand in (PORT, STBD):
                    if h.group == 1:                          # (under her bulb's knuckle, over her boot topping; and half way up her bow)
                        landing(hand, shares.index(0.08), 27.0, 40.9)
                    landing(hand, shares.index(SH), 26.0, 40.9)
        # salt down her tower from the screen's lip: each run within one flat of the wall
        plan = Model.round_rect(x0, x1, -half, half, rnd, 6)
        m.use(yard.half(x0))
        for i in range(len(plan) if not (jap or itl) else 0):          # (Japan's boat: kd_tower lays her tower's salt; Italy's, ita_tower)
            a, b = Vector((plan[i][0], plan[i][1], 0.0)), Vector((plan[(i + 1) % len(plan)][0], plan[(i + 1) % len(plan)][1], 0.0))
            leg = (b - a).length
            if leg < 0.2:
                continue
            out = Vector((b.y - a.y, a.x - b.x, 0.0)).normalized()
            if out.dot((a + b) * 0.5 - Vector(((x0 + x1) * 0.5, 0.0, 0.0))) < 0:
                out = -out
            last = -9.0
            for k in range(max(1, int(leg / 0.55))):
                if uk:        # (hers: seven in ten places bare, more runs toward her fore end; broad, soft, of every length, faint)
                    wide = min(rng.uniform(0.125, 0.225), leg * 0.5 - 0.03)
                    at_ = (k + rng.uniform(0.3, 0.7)) / max(1, int(leg / 0.55))
                    q = a + (b - a) * min(max(at_, (wide + 0.02) / leg), 1.0 - (wide + 0.02) / leg)
                    fore = min(max((q.x - x1) / (x0 - x1), 0.0), 1.0)
                    s_ = (q - a).length
                    if rng.random() < 0.86 - 0.3 * fore or q.x < xb + 0.25 or q.x > x0 - rnd - 0.1 or s_ - wide < last + 0.08 or wide < 0.07:
                        continue
                    last = s_ + wide
                    long, peak, top_ = rng.uniform(0.4, 2.0), rng.uniform(0.2, 0.3), t1 + screen - 0.24
                    got = m.ribbon([q + Z * (top_ - long * n_ / 8.0) for n_ in range(9)], [out] * 9, wide, "upper", 0.003,
                                   taper=lambda t_: 1.0 - 0.75 * t_ ** 1.3, core=0.5)
                    for n_ in range(9):       # (palest a quarter of the way down, thinning to nothing at its foot and edges)
                        t_ = n_ / 8.0
                        v_ = peak * ((0.5 + 0.5 * t_ / 0.25) if t_ <= 0.25 else (1.0 - (t_ - 0.25) / 0.75) ** 1.4)
                        pale[key(got[2][n_])] = v_
                        pale[key(got[1][n_])] = pale[key(got[3][n_])] = 0.45 * v_
                    continue
                wide = min(rng.uniform(0.08, 0.15), leg * 0.5 - 0.03)
                at_ = (k + rng.uniform(0.3, 0.7)) / max(1, int(leg / 0.55))
                q = a + (b - a) * min(max(at_, (wide + 0.02) / leg), 1.0 - (wide + 0.02) / leg)
                if rng.random() < 0.4 or q.x < xb + 0.25:     # (abaft the screen's end there is no lip to run down from)
                    continue
                long = rng.uniform(0.4, 1.2)
                top_ = t1 + screen - 0.24
                peak = rng.uniform(0.35, 0.6)
                mids = m.ribbon([q + Z * (top_ - long * n_ / 4.0) for n_ in range(5)], [out] * 5, wide, "upper", 0.003, taper=lambda t_: 1.0 - 0.6 * t_)
                for n_, v in enumerate(mids):
                    pale[key(v)] = peak * (1.0 - n_ / 4.0) ** 1.2
        # and a pale chalky bloom on the lower third of her tower, where the sea washes it and dries: soft lobes side by
        # side, strongest low down, each within one flat of the wall and, along her sides, between the weeps of rust
        # from the holes at her tower's foot
        holes, hx_ = [], x1 + rnd + 0.35
        while hx_ < x0 - rnd - 0.1:
            holes.append(hx_)
            hx_ += 0.62
        if uk:                # (hers: two or three broad uneven patches along each side, above the holes and their weeps, the top wandering)
            for hand in (PORT, STBD):
                xa_, xz_ = x1 + rnd + 0.1, x0 - rnd - 0.05          # (along her flat sides only; her gun platform hides her tower's front)
                n_p = rng.randint(2, 3)
                span = (xz_ - xa_) / n_p
                for j in range(n_p):
                    long = span * rng.uniform(0.6, 0.9)
                    xs_ = xa_ + span * j + rng.uniform(0.0, span - long)
                    steps = max(4, int(long / 0.25))
                    ph1, ph2, peak = rng.uniform(0.0, 6.3), rng.uniform(0.0, 6.3), rng.uniform(0.35, 0.6)
                    xs = [xs_ + long * k / steps for k in range(steps + 1)]
                    tops = [Z0 + th * (0.37 + 0.05 * math.sin(xx * 1.9 + ph1) + 0.03 * math.sin(xx * 4.3 + ph2)) for xx in xs]
                    bot_ = Z0 + 0.53
                    lines = [[Vector((xx, hand * half, bot_ + (tz - bot_) * f_)) for xx, tz in zip(xs, tops)] for f_ in (1.0, 0.62, 0.28, 0.0)]
                    m.use(yard.half(xs_))
                    got = m.bands(lines, [Vector((0.0, hand, 0.0))] * len(xs), "upper", 0.003)
                    for k, xx in enumerate(xs):
                        t_ = k / steps
                        v_ = peak * math.sin(math.pi * t_) ** 0.6 * (0.75 + 0.25 * math.sin(xx * 2.7 + ph2))
                        pale[key(got[1][k])], pale[key(got[2][k])] = 0.65 * v_, v_
        for i in range(len(plan) if not (uk or jap or itl) else 0):
            a, b = Vector((plan[i][0], plan[i][1], 0.0)), Vector((plan[(i + 1) % len(plan)][0], plan[(i + 1) % len(plan)][1], 0.0))
            leg = (b - a).length
            if leg < 0.2:
                continue
            out = Vector((b.y - a.y, a.x - b.x, 0.0)).normalized()
            if out.dot((a + b) * 0.5 - Vector(((x0 + x1) * 0.5, 0.0, 0.0))) < 0:
                out = -out
            if leg > 1.0:                                     # (a side of her tower: a lobe between each two holes)
                spots = [(a + (b - a) * ((hx + 0.31 - a.x) / (b.x - a.x)), 0.19) for hx in holes[:-1]
                         if not any(d0 - 0.25 <= hx + 0.31 <= d1 + 0.25 for d0, d1 in door)]
            else:
                spots = [((a + b) * 0.5, leg * 0.5 - 0.03)]
            for q, wide in spots:
                if rng.random() < 0.2 or (uk and q.x > x0 - 0.95):       # (her gun platform hides her tower's front)
                    continue
                top_, bot_ = Z0 + th * rng.uniform(0.2, 0.45), Z0 + 0.225
                peak = rng.uniform(0.3, 0.75)
                wide *= rng.uniform(0.7, 1.0)
                mids = m.ribbon([q + Z * (top_ + (bot_ - top_) * n_ / 4.0) for n_ in range(5)], [out] * 5, wide, "upper", 0.003)
                for n_, v in enumerate(mids):
                    pale[key(v)] = peak * (0.0, 0.45, 0.85, 1.0, 0.8)[n_]

        # her deck is laid in slats along her length: thin seams, a hand's breadth apart in life, here every 0.4 m
        def on_deck(u, y):
            e = h.point(u, 1.0, PORT)
            wide = max(e.y - 0.35, e.y * 0.5)
            if abs(y) > wide * 0.94:
                return None
            j = (1.0 - y / wide) * 3.0                      # (the deck is seven points across, flat between them)
            j0 = min(int(j), 5)

            def zj(jj):
                f = 1.0 - 2.0 * jj / 6.0
                return e.z + 0.02 + 0.22 * (1.0 - f * f) * min(1.0, wide / 4.0)
            return Vector((e.x, y, zj(j0) * (1.0 - (j - j0)) + zj(j0 + 1) * (j - j0)))
        ub = h.u_of(yard.break_x)
        if uk or jap or itl:  # (hers is steel: plates a metre and a half across and two metres long, their seams on the hull's own frames)
            us = sorted(set([-1.0 + 2.0 * i / FRAMES for i in range(FRAMES + 1)] + [ub]))
            hidden = lambda q: x1 - 0.2 < q.x < 14.4 and abs(q.y) < 1.65   # (her tower and her gun platform stand here)
            if itl:           # (Italy's boat: her tower, her gun's round platform)
                hidden = lambda q: (x1 - 0.3 < q.x < x0 + 0.3 and abs(q.y) < 1.45) or math.hypot(q.x - gx, q.y) < 1.45
            if fra:           # (France's boat: and her mounts' turntables, her gun's locker)
                hidden = lambda q, h0=hidden: h0(q) or any(math.hypot(q.x - fra_x(f_), q.y) < 1.85 for _, f_, _ in FRA_MOUNTS) or abs(q.x - (gx - 1.75)) < 0.45 and abs(q.y) < 0.6
            if jap:           # (Japan's boat: her tower and its tail, her gun's working platform)
                hidden = lambda q: (tw["tail"] - 0.3 < q.x < x0 + 0.3 and abs(q.y) < 1.45) or (gx - 2.05 < q.x < gx + 2.05 and abs(q.y) < 1.75)
            for y in (0.0, 0.62, -0.62):
                for part, sel in (("aft", [u for u in us if -0.97 <= u <= ub]), ("fore", [u for u in us if ub <= u <= 0.985])):
                    run = []
                    for u in sel + [None]:
                        q = on_deck(u, y) if u is not None else None
                        if q is not None and not hidden(q):
                            run.append(q)
                            continue
                        if len(run) > 1:
                            m.use(part)
                            m.strip(run, [Z] * len(run), 0.011, "seam", 0.012)
                        run = []
            last = -99.0
            for u in us:
                e = h.point(u, 1.0, PORT)
                if e.x - last < 1.95 or not -0.97 <= u <= 0.985:
                    continue
                last = e.x
                wide = max(e.y - 0.35, e.y * 0.5)
                run = [on_deck(u, wide * 0.93 * (1.0 - 2.0 * k / 8.0)) for k in range(9)]
                if any(q is None or hidden(q) for q in run):
                    continue
                m.use(yard.half(e.x))
                m.strip(run, [Z] * len(run), 0.011, "seam", 0.012)
            if jap or itl:    # (the review of 2026-11-24: from the battle camera her weathering did not read. The sea that comes over her
                #  high bow, and over her low after casing, runs aft along her deck and off it, and where it dries it leaves salt in
                #  long faint streaks along her: of every length, width and strength, wandering, none in line with the next, most on
                #  her forecastle; each within one flat of her deck, clear of her middle line's seam and of each other.
                #  Italy's boat, the same review: her deck one flat slate tone. Hers fewer and fainter, on her grey)
                rs = random.Random(5309 + len(c["name"]))
                taken = {}
                for _ in range(48 if jap else 40 if sov else 32):      # (the Soviet boat's more and stronger: the review of 2026-11-25)
                    fore = rs.random() < 0.62
                    if jap:
                        xa_ = rs.uniform(x0 + 1.5, 44.0) if fore else rs.uniform(-47.0, tw["tail"] - 0.8)
                    else:
                        xa_ = rs.uniform(x0 + 1.5, fx(0.03)) if fore else rs.uniform(fx(0.95), x1 - 0.8)
                    long_ = rs.uniform(1.8, 7.0)
                    hand, lane = rs.choice((PORT, STBD)), rs.choice((0, 2, 2))
                    s0 = (lane + rs.uniform(0.35, 0.65)) / 3.0      # (where across its flat, as a share of the deck's half breadth)
                    half_, peak = rs.uniform(0.08, 0.15), (rs.uniform(0.35, 0.6) if jap else rs.uniform(0.28, 0.45) if sov else rs.uniform(0.18, 0.34))
                    ph, wav = rs.uniform(0.0, 6.3), rs.uniform(0.4, 1.0)
                    if any(a_ - 1.2 < xa_ and xa_ - long_ < b_ + 1.2 for a_, b_ in taken.get((hand, lane), ())):
                        continue
                    pts_ = []
                    for u in us:
                        e = h.point(u, 1.0, PORT)
                        if not xa_ - long_ <= e.x <= xa_:
                            continue
                        wide = max(e.y - 0.35, e.y * 0.5)
                        room = wide / 6.0 - half_ - 0.02          # (how far it may wander and stay within its flat)
                        if room < 0.0:
                            break
                        y_ = hand * (s0 * wide + min(room, 0.12 * wav) * math.sin(e.x * 0.55 + ph))
                        if lane == 0 and abs(y_) - half_ < 0.05:
                            break
                        q = on_deck(u, y_)
                        if q is None or hidden(q):
                            break
                        pts_.append(q)
                    if len(pts_) < 3:
                        continue
                    taken.setdefault((hand, lane), []).append((xa_ - long_, xa_))
                    m.use(yard.half(pts_[0].x))
                    nst = len(pts_)
                    got = m.ribbon(pts_, [Z] * nst, half_, "deck", 0.004, taper=lambda t_: 0.3 + 0.7 * math.sin(math.pi * t_) ** 0.6, core=0.5)
                    for n_ in range(nst):
                        t_ = n_ / (nst - 1.0)
                        v_ = peak * math.sin(math.pi * t_) ** 0.8 * rs.uniform(0.6, 1.0)
                        pale[key(got[2][n_])] = v_
                        pale[key(got[1][n_])] = pale[key(got[3][n_])] = 0.45 * v_
                # (and on the flat margin outside her deck's own points, along her deck's edge where the sea runs off her, a line
                #  of dried salt: broken into runs of every length, its strength wandering along each; on the T boat's grey her
                #  deck's edge shows light of itself, on her black only the salt can show it)
                sel = [u for u in us if -0.97 <= u <= 0.985]
                for hand in ((PORT, STBD) if jap else ()):
                    i = rs.randint(0, 4)
                    while i < len(sel) - 3:
                        n_run = rs.randint(4, 18)
                        peak, ph = rs.uniform(0.4, 0.65), rs.uniform(0.0, 6.3)
                        pts_ = []
                        for u in sel[i:i + n_run]:
                            e = h.point(u, 1.0, PORT)
                            wide = max(e.y - 0.35, e.y * 0.5)
                            q = Vector((e.x, hand * (e.y + wide) * 0.5, e.z + 0.01))
                            if hidden(q) or abs(e.x - gx) < 2.3 or e.y - wide < 0.2:
                                break
                            pts_.append((q, e.y - wide))
                        i += max(len(pts_), 1) + rs.randint(1, 4)
                        if len(pts_) < 3:
                            continue
                        m.use(yard.half(pts_[0][0].x))
                        nst = len(pts_)
                        got = m.ribbon([q for q, _ in pts_], [Z] * nst, min(0.11, min(w_ for _, w_ in pts_) * 0.33), "hull", 0.004,
                                       taper=lambda t_: 0.4 + 0.6 * math.sin(math.pi * t_) ** 0.5, core=0.5)
                        for n_ in range(nst):
                            t_ = n_ / (nst - 1.0)
                            v_ = peak * math.sin(math.pi * t_) ** 0.6 * (0.65 + 0.35 * math.sin(pts_[n_][0].x * 1.3 + ph)) * rs.uniform(0.75, 1.0)
                            pale[key(got[2][n_])] = v_
                            pale[key(got[1][n_])] = pale[key(got[3][n_])] = 0.5 * v_
                # (the Soviet boat, the third review: from the battle camera the bloom under her deck's edge, on a strip of her side
                #  0.18 m deep over her slots, did not show at all. Each run of it lies on the waterway along her deck's edge as well,
                #  where the sea runs off her, so that from above it reads as a pale run along her deck's edge)
                for hand in ((PORT, STBD) if sov else ()):
                    for xa_, xb_, peak_ in bloom_runs[hand]:
                        for part, keep in (("aft", lambda u: u <= ub), ("fore", lambda u: u >= ub)):
                            pts_ = []
                            for u in sel + [None]:
                                e = h.point(u, 1.0, PORT) if u is not None else None
                                ok_ = e is not None and keep(u) and xa_ <= e.x <= xb_
                                if ok_:
                                    wide = max(e.y - 0.35, e.y * 0.5)
                                    q = Vector((e.x, hand * (e.y + wide) * 0.5, e.z + 0.01))
                                    ok_ = not hidden(q) and e.y - wide >= 0.2
                                if ok_:
                                    pts_.append((q, e.y - wide))
                                    continue
                                if len(pts_) >= 3:
                                    m.use(part)
                                    nst = len(pts_)
                                    got = m.ribbon([q_ for q_, _ in pts_], [Z] * nst, min(0.15, min(w_ for _, w_ in pts_) * 0.43), SIDE, 0.004,
                                                   taper=lambda t_: 0.45 + 0.55 * math.sin(math.pi * t_) ** 0.5, core=0.5)
                                    ph = rs.uniform(0.0, 6.3)
                                    for n_ in range(nst):
                                        t_ = n_ / (nst - 1.0)
                                        v_ = 0.95 * peak_ * math.sin(math.pi * t_) ** 0.6 * (0.75 + 0.25 * math.sin(pts_[n_][0].x * 1.3 + ph))
                                        pale[key(got[2][n_])] = v_
                                        pale[key(got[1][n_])] = pale[key(got[3][n_])] = 0.5 * v_
                                pts_ = []
        else:
            us = sorted(set([-1.0 + 2.0 * i / 72 for i in range(73)] + [ub]))
            for y in (0.0, 0.4, -0.4, 0.8, -0.8, 1.2, -1.2, 1.6, -1.6):
                for part, sel in (("aft", [u for u in us if -0.93 <= u <= ub]), ("fore", [u for u in us if ub <= u <= 0.95])):
                    run = []
                    for u in sel + [None]:
                        q = on_deck(u, y) if u is not None else None
                        if q is not None and not (x1 - 0.2 < q.x < x0 + 0.2 and abs(y) < half):
                            run.append(q)
                            continue
                        if len(run) > 1:
                            m.use(part)
                            m.strip(run, [Z] * len(run), 0.011, "seam", 0.012)
                        run = []
        # what stands on her deck: bollards fore and aft, a capstan, the hatches, her anchor in its bed
        for bx in bollards:
            for hand in (PORT, STBD):
                yard.bollards(bx, hand * ((h.half_at(bx) - 0.75) * 0.8 if not (uk or jap or itl) else h.half_at(bx) - 0.42), yard.deck(bx), k=0.5, sides=10 if not (uk or jap or itl) else 16,
                              paint="deck" if itl else "steel")      # (Italy's painted with her deck: grey in her peacetime coat)

        def crown(x_):                                        # (the deck's height on her middle line: it is cambered)
            return on_deck(h.u_of(x_), 0.0).z - 0.02
        if uk:                # (hers: tboat_deck)
            tboat_deck(yard, crown, c["anchor"])
        elif jap:             # (hers: kd_deck)
            kd_deck(yard, crown)
        elif ita:             # (hers: ita_deck)
            ita_deck(yard, crown, tw, c["anchor"])
        elif fra:             # (hers: fra_deck; and the soot and rust on her diesels' mufflers and on her side abaft them)
            fra_soot = []
            fra_deck(yard, crown, tw, c["anchor"], gx, fra_soot)
            for v, s_, r_ in fra_soot:
                dark[key(v)] = max(dark.get(key(v), 0.0), s_)
                stains[key(v)] = max(stains.get(key(v), 0.0), r_)
            # (the review of 2026-11-25: rust rings on her deck at the feet of her fittings, each its own strength, soft outward;
            #  points on her deck's own faces, seven across and flat between them, stood off it)
            ring_at = [(fra_x(0.12), 0.0, 0.62), (fra_x(0.22), 0.0, 0.42), (fra_x(0.62), 0.0, 0.52), (fra_x(0.875), 0.0, 0.34), (fra_x(0.58), 0.0, 0.22),
                       (fra_x(0.89), 0.0, 0.27), (gx, 0.0, 1.32)]
            ring_at += [(bx_, hand * (h.half_at(bx_) - 0.42), 0.3) for bx_ in bollards for hand in (PORT, STBD)]
            rr_ = random.Random(6133)
            for xr_, yr_, r0_ in ring_at:
                k_ = 28
                peak_ = rr_.uniform(0.3, 0.5)
                rows_ = []
                for dr_, sh_ in ((0.0, 1.0), (0.05, 0.6), (0.16, 0.0)):
                    row_ = []
                    for i in range(k_ + 1):
                        a_ = 2.0 * math.pi * i / k_
                        q_ = on_deck(h.u_of(xr_ + (r0_ + dr_) * math.cos(a_)), yr_ + (r0_ + dr_) * math.sin(a_))
                        row_.append(None if q_ is None else Vector((xr_ + (r0_ + dr_) * math.cos(a_), q_.y, q_.z + 0.006)))
                    rows_.append((row_, sh_))
                if any(q_ is None for row_, _ in rows_ for q_ in row_):
                    continue
                m.use(yard.half(xr_))
                first_r = len(m.verts)
                vs_ = [q_ for row_, _ in rows_ for q_ in row_]
                m.add(vs_, [(j * (k_ + 1) + i, j * (k_ + 1) + i + 1, (j + 1) * (k_ + 1) + i + 1, (j + 1) * (k_ + 1) + i) for j in range(2) for i in range(k_)],
                      m.on_paint("deck"), False, lambda q: Z)
                for j, (row_, sh_) in enumerate(rows_):
                    for i in range(k_ + 1):
                        v = m.verts[first_r + j * (k_ + 1) + i]
                        w_ = peak_ * sh_ * (0.75 + 0.25 * math.sin(i * 1.7 + xr_))
                        stains[key(v)], dark[key(v)] = w_, 0.25 * w_
            for hand in (PORT, STBD):     # (a soft sooty smudge down her side abaft each muffler, dying aft and toward its edges)
                xa_ = fra_x(0.84) - 0.8
                nst = 9
                xs_ = [xa_ - 3.4 * k / (nst - 1.0) for k in range(nst)]      # (the review of 2026-11-25: a tongue 2-4 m long)
                zc_m = BOOT + (h.deck_z(xa_) - BOOT) * SovHull.SH_SHARE - 0.03
                fz_ = (1.0, 0.8, 0.55, 0.3, 0.0)
                lines = [[h.side(x_, BOOT + 0.04 + (zc_m - BOOT - 0.04) * f_, hand)[0] for x_ in xs_] for f_ in fz_]
                m.use(yard.half(xa_))
                got = m.bands(lines, [h.side(x_, 0.6, hand)[1] for x_ in xs_], "hull", 0.006)
                for j, f_ in enumerate(fz_):
                    for k in range(nst):
                        t_ = k / (nst - 1.0)
                        v_ = (1.0 - t_) ** 1.3 * (0.6 + 0.4 * math.sin(math.pi * (0.25 + 0.75 * f_))) * (0.0 if j in (0, len(fz_) - 1) and k else 1.0)
                        if 0 < j < len(fz_) - 1 and k < nst - 1:
                            dark[key(got[j][k])] = 0.45 * v_
                            stains[key(got[j][k])] = 0.16 * v_
        elif sov:             # (hers: sov_deck)
            sov_deck(yard, crown, tw, c["anchor"], gx)
        else:
            cx = L * 0.41
            yard.on(cx).lathe((cx, 0, crown(cx)), Z, [(0.0, 0.26), (0.12, 0.2), (0.34, 0.2), (0.38, 0.27), (0.45, 0.25)], "steel", 12)
            for hx in ((gx + 5.0) if gx > 0 else (x0 + 7.5), x1 - (9.0 if gx > 0 else 4.5), -L * 0.33):
                if abs(hx - gx) < 2.2:
                    hx -= 3.0
                yard.on(hx).lathe((hx, 0, crown(hx)), Z, [(0.0, 0.4), (0.12, 0.4), (0.16, 0.34)], "upper", 14)
                m.lathe((hx, 0, crown(hx) + 0.16), Z, [(0.0, 0.03), (0.06, 0.03), (0.06, 0.13), (0.09, 0.13)], "steel", 10)
            p, n = h.side(L * 0.4, yard.deck(L * 0.4) * 0.5, STBD)
            slot(yard.on(L * 0.4), p, n, 0.9, 0.5, lift=0.015)
            m.box(p + n * 0.05, (0.7, 0.07, 0.1), "steel", yaw=math.degrees(math.atan2(n.y, n.x)) + 90.0)
            m.box(p + n * 0.05 - X * 0.3, (0.1, 0.07, 0.42), "steel", yaw=math.degrees(math.atan2(n.y, n.x)) + 90.0)
    if uk:                    # her jumping wires, the rails along her fore casing, her screws and rudder
        tboat_wires(yard, front7, back7)
        yard.rails(14.6, 20.95, inset=0.12, every=1.4, high=0.9)
        tboat_stern(yard)
        yard.fire_points += [((x0 + x1) * 0.5, 0.0, t1), (gx, 0.0, 4.0), (-14.0, 0.0, 2.0)]
    elif jap:                 # her jumping wires over her net cutter and her tower, her screws and rudder, the staff at her stern
        stem_top = kd_bow(yard)
        xs_ = kd_x(0.962)
        stern_top = Vector((xs_, 0.0, yard.deck(xs_) + 0.9))
        m.use("aft")
        m.rod(Vector((xs_ - 0.04, 0.0, yard.deck(xs_) - 0.05)), stern_top, 0.045, "upper", rb=0.03, sides=6 if fine else 4)
        yard.wire(stem_top, tw["fore_post"], 0.0125)
        yard.wire(tw["aft_post"], stern_top, 0.0125)
        if fine:              # (an insulator near each end of each span: the wires were her aerial too)
            for a_, b_ in ((stem_top, tw["fore_post"]), (tw["aft_post"], stern_top)):
                d_ = (b_ - a_).normalized()
                for q_ in (a_ + d_ * 1.6, b_ - d_ * 1.6):
                    yard.on(q_.x)
                    insulator(m, q_, d_)
        xe_ = kd_x(0.975)                                     # (the staff at her stern, unshipped in action: a fitting only)
        m.use("aft")
        m.rod(Vector((xe_, 0.0, yard.deck(xe_) - 0.05)), Vector((xe_ - 0.12, 0.0, yard.deck(xe_) + 2.5)), 0.03, "upper", sides=5 if fine else 3)
        if fine:              # (her stern light: a small lantern on the staff, its lens looking aft)
            lz_ = yard.deck(xe_) + 1.05
            lx_ = xe_ - 0.12 * 1.1 / 2.55 - 0.1
            m.box((lx_, 0.0, lz_), (0.13, 0.13, 0.17), "steel")
            m.box((lx_, 0.0, lz_ + 0.1), (0.17, 0.17, 0.025), "steel")
            m.box((lx_ + 0.07, 0.0, lz_), (0.04, 0.05, 0.05), "steel")
            m.disc((lx_ - 0.067, 0.0, lz_), (-1, 0, 0), 0.045, "glass", 8)
        kd_stern(yard)
        yard.fire_points += [((x0 + x1) * 0.5, 0.0, t1), (gx, 0.0, yard.deck(gx) + 1.2), (-24.0, 0.0, 2.0), (26.0, 0.0, 2.6)]
    elif ita:                 # her jumping wire from her net cutter over her tower to the post at her stern (her aerial too), her screws and rudder
        stem_top = ita_bow(yard)
        xs_ = ita_x(0.975)
        stern_top = Vector((xs_, 0.0, yard.deck(xs_) + 1.0))
        m.use("aft")
        m.rod(Vector((xs_ - 0.04, 0.0, yard.deck(xs_) - 0.05)), stern_top, 0.045, "upper", rb=0.03, sides=6 if fine else 4)
        yard.wire(stem_top, tw["fore_eye"], 0.0125)
        yard.wire(tw["aft_eye"], stern_top, 0.0125)
        if fine:              # (an insulator near each end of each span)
            for a_, b_ in ((stem_top, tw["fore_eye"]), (tw["aft_eye"], stern_top)):
                d_ = (b_ - a_).normalized()
                for q_ in (a_ + d_ * 1.4, b_ - d_ * 1.4):
                    yard.on(q_.x)
                    insulator(m, q_, d_)
        ita_stern(yard)
        # (her guard rails are rigged only in harbour: at sea the sockets along her casing's edges stand empty. The review of
        #  2026-11-24: a run of rail abaft her tower gave her the German boat's railed platform from the beam)
        yard.fire_points += [((x0 + x1) * 0.5, 0.0, t1), (gx, 0.0, yard.deck(gx) + 1.0), (-20.0, 0.0, 1.6), (22.0, 0.0, 2.2)]
    elif fra:                 # her jumping wire from her stem head over her two masts' heads to the post at her stern (her aerial too), each span its
        #  own part, taken in before her masts are housed (see her clips); her screws and rudder
        stem_top = fra_bow(yard)
        xs_ = fra_x(0.97)
        stern_top = Vector((xs_, 0.0, 2.0))
        m.use("aft")
        m.rod(Vector((xs_ - 0.03, 0.0, yard.deck(xs_) - 0.05)), stern_top, 0.045, "upper", rb=0.03, sides=6 if fine else 4)
        wires = []
        mf_, ma_ = (p_ for p_, _ in masts) if masts else (None, None)
        for name_, a_, b_ in ((("wire.1", stem_top, mast_heads[mf_]), ("wire.2", mast_heads[mf_], mast_heads[ma_]), ("wire.3", stern_top, mast_heads[ma_])) if masts else ()):
            if not fine:
                continue
            pn_ = m.part(name_, yard.half(a_.x), tuple(a_), kind="fixed",
                         note="a span of her jumping wire, her aerial too: taken in (scaled to nothing about its fixed end) before her masts are housed")
            m.use(pn_)
            m.rod(a_, b_, 0.0125, "rope", sides=3, caps=(False, False), smooth=False)
            d_ = (b_ - a_).normalized()
            for t_ in (0.1, 0.9):     # (an insulator near each end of each span)
                insulator(m, a_ + (b_ - a_) * t_, d_)
            wires.append(pn_)
        fra_stern(yard)
        yard.fire_points += [((x0 + x1) * 0.5, 0.0, t1), (gx, 0.0, yard.deck(gx) + 1.0), (-24.4, 0.0, 1.8), (-31.4, 0.0, 1.0), (26.0, 0.0, 2.4)]
    elif sov:                 # her jumping wire from her stem head over her two masts' heads and her fence to the post at her stern (her aerial too),
        #  each span its own part, taken in before her masts are housed (see her clips); her screws and rudder
        stem_top = sov_bow(yard)
        xs_ = sov_x(0.955)
        stern_top = Vector((xs_, 0.0, yard.deck(xs_) + 1.0))
        m.use("aft")
        m.rod(Vector((xs_ - 0.04, 0.0, yard.deck(xs_) - 0.05)), stern_top, 0.045, "upper", rb=0.03, sides=6 if fine else 4)
        if fine:              # (the socket of her stern's flagstaff, empty at sea, on her pointed casing's end)
            xe_ = sov_x(0.972)
            m.lathe((xe_, 0.0, yard.deck(xe_) - 0.02), Z, [(0.0, 0.07), (0.12, 0.06), (0.14, 0.045)], "upper", 10)
        mf_, ma_ = (p_ for p_, _ in masts)
        wires = []
        for name_, a_, b_ in (("wire.1", stem_top, mast_heads[mf_]), ("wire.2", tw["fore_eye"], mast_heads[mf_]),
                              ("wire.3", tw["aft_eye"], mast_heads[ma_]), ("wire.4", stern_top, mast_heads[ma_])):
            if not fine:
                continue
            pn_ = m.part(name_, yard.half(a_.x), tuple(a_), kind="fixed",
                         note="a span of her jumping wire, her aerial too: taken in (scaled to nothing about its fixed end) before her masts are housed")
            m.use(pn_)
            m.rod(a_, b_, 0.0125, "rope", sides=3, caps=(False, False), smooth=False)
            d_ = (b_ - a_).normalized()
            for t_ in (0.1, 0.9):     # (an insulator near each end of each span)
                insulator(m, a_ + (b_ - a_) * t_, d_)
            wires.append(pn_)
        sov_stern(yard)
        yard.fire_points += [((x0 + x1) * 0.5, 0.0, t1), (gx, 0.0, yard.deck(gx) + 1.0), (-20.0, 0.0, 1.6), (22.0, 0.0, 2.2)]
    else:
        bow_top = Vector((h.frame_x(1.0) + h.rake * 0.9, 0, yard.deck(L * 0.49) + 0.5))
        stern_top = Vector((-L * 0.48, 0, yard.deck(-L * 0.48) + 0.5))
        wire_top = Vector((stand, 0, t1 + (3.7 if tag == "USA" else 1.9)))
        yard.wire(bow_top, wire_top, 0.02)
        yard.wire(wire_top, stern_top, 0.02)
        m.use("fore")
        m.rod(bow_top - Z * 0.5, bow_top, 0.05, "upper", sides=4)
        m.use("aft")
        m.rod(stern_top - Z * 0.5, stern_top, 0.05, "upper", sides=4)
        yard.rails(x1 - 6.0, x0 + 6.0, inset=0.1, every=2.0, high=0.9)
        m.socket("ensign", (x1 - 0.2, 0, t1 + 1.6), (-1, 0, 0), yard.half(x1), "her ensign flies from a staff abaft the tower")
        m.rod((x1 - 0.2, 0, t1 - 0.3), (x1 - 0.4, 0, t1 + 1.8), 0.035, "upper", sides=4)
        yard.screws_and_rudder(screws=2, blades=3, r=0.95, rudders=1)
        yard.fire_points += [((x0 + x1) * 0.5, 0.0, t1), (gx, 0.0, yard.deck(gx) + 1.0)]
    sockets_common(yard)
    yard.rusty = 1.7                                         # (rustier than a ship of the line: see weather_for)
    m.info["rust"] = "8A4E28"                                # (her rust is fresh and orange-brown; a weep's core is darkened besides)
    if sov:                   # (on her blue-grey, darker than the Italian's, that rust read orange from the battle camera, lighter than the
        #  paint: hers is a darker brown, darker than her grey before any darkening)
        m.info["rust"] = "64391F"
        #  (the review of 2026-11-25: even so she read new from the yard, her weeps a grey smudge: a redder rust, more of it and
        #  less darkening (`SOV_WEEP`), so that a weep's core is a brown darker than her grey; her salt the chalky grey of the
        #  Japanese boat's)
        m.info["rust"], m.info["salt"] = "6E3A1C", "BEC0BB"
        if fra:               # (France's light blue-grey: that red rust read orange on her, lighter than her paint in the sun; hers is a
            #  dark brown, so that a weep is a brown darker than her grey and never an orange pinstripe)
            m.info["rust"] = "5E3F2A"
    if jap:                   # (on her black, rust shows brown and salt a soft grey)
        # (the review of 2026-11-24: with a grey-brown rust and a dark salt she read from the battle camera as a fresh
        #  paint-shop model, one clean black slab. Her rust is the spec's red-brown and her salt a pale chalky grey; and
        #  her black is matt: the pictures give her paints a rougher finish (`rough`, read by stage.ship_look), or the sky
        #  lay on her as a satin sheen)
        m.info["rust"], m.info["salt"], m.info["rough"] = "6E3B22", "BEC0BB", (0.8, 0.92)
    if itl:                   # (her paint matt: the period's, not a satin sheen)
        m.info["rough"] = (0.72, 0.88)
    m.info.setdefault("file", {})["rust"] = m.info["rust"]
    plain_weather = weather_for(yard)

    def jap_fade(x_):
        """How much her black has faded here (Japan's boat): broad uneven patches 4 to 12 m long, nothing finer than a
        few metres, so that a streak's edge, which carries this too, cannot be told from the skin under it."""
        return 0.055 + 0.065 * min(1.0, max(0.0, 0.5 + 0.35 * math.sin(x_ * 0.71 + 0.4) + 0.3 * math.sin(x_ * 0.29 + 2.2) + 0.2 * math.sin(x_ * 0.47 + 4.1)))

    def ita_fade(x_):
        """How much her dark grey has faded here (Italy's boat; the review of 2026-11-24 found her, from the battle camera,
        one even grey from stem to stern): broad uneven patches 4 to 12 m long, as Japan's black (`jap_fade`), fainter on
        her grey, which shows salt more starkly."""
        return 0.02 + 0.1 * smooth((0.2 + 0.35 * math.sin(x_ * 0.71 + 1.9) + 0.3 * math.sin(x_ * 0.29 + 0.6) + 0.2 * math.sin(x_ * 0.47 + 3.3)) / 0.5)

    def ita_grime(x_):
        """How much her grey is dulled here (Italy's boat): broad patches between the faded ones, where the grime of a
        patrol has stayed on her, so that from the battle camera her side is mottled, not one even grey."""
        return 0.14 * smooth((0.05 + 0.35 * math.sin(x_ * 0.53 + 0.7) + 0.3 * math.sin(x_ * 0.23 + 2.9) + 0.2 * math.sin(x_ * 0.91 + 1.2)) / 0.45)

    # (the Soviet boat: the rusty grime over the round of her saddle tanks, 0.25 to 0.6, in broad patches and streaked up and down
    #  her tanks, each frame its own; worked out on her side's own frames and drawn straight between them, as her skin draws it,
    #  so that a streak lying on her tank, whose edge carries this at its own place, cannot be told from the skin under it)
    grime_x = sorted(set(h.frame_x(u) for u in [-1.0 + 2.0 * k / FRAMES for k in range(FRAMES + 1)] if abs(u - h.u_of(yard.break_x)) > 0.6 / FRAMES)
                     | {yard.break_x}) if sov else [-1.0, 1.0]

    def grime_of(x_):
        patch_ = smooth((0.15 + 0.35 * math.sin(x_ * 0.37 + 1.1) + 0.3 * math.sin(x_ * 0.13 + 2.0) + 0.2 * math.sin(x_ * 0.83 + 0.3)) / 0.5)
        return 0.25 + 0.35 * patch_ * (0.5 + 0.5 * math.sin(x_ * 7.3) * math.sin(x_ * 2.1))
    grime_v = [grime_of(x_) for x_ in grime_x]

    def sov_grime(x_):
        i = min(max(bisect.bisect_right(grime_x, x_) - 1, 0), len(grime_x) - 2)
        return lerp(grime_v[i], grime_v[i + 1], min(max((x_ - grime_x[i]) / max(grime_x[i + 1] - grime_x[i], 1e-6), 0.0), 1.0))

    # (France's boat, the review of 2026-11-25: she read new from the yard, her casing's side one clean light grey. The grime of a
    #  patrol up her casing's side and her tanks' sides: broad patches 4-12 m long, 0.05 to 0.36 darkening with a little rust,
    #  streaked frame by frame as the Soviet boat's tanks are, and less toward her deck's edge; her fade stronger between them)
    def fra_patch(x_):
        return smooth((0.1 + 0.35 * math.sin(x_ * 0.61 + 2.3) + 0.3 * math.sin(x_ * 0.19 + 0.8) + 0.2 * math.sin(x_ * 1.07 + 4.0)) / 0.55)
    # (the second review of 2026-11-25: her bow quarter and her after casing still read clean from the battle camera, the grime of
    #  amidships dying out before them. Over both ends, patches of their own: dark grime 0.12-0.42 where `fra_endp` is high, a
    #  stronger fade where it is low)
    def fra_end(x_):
        return max(smooth((x_ - (fra_x(0.15) - 2.5)) / 4.0), smooth(((fra_x(0.8) + 2.5) - x_) / 4.0))

    def fra_endp(x_):
        return smooth((0.05 + 0.4 * math.sin(x_ * 0.83 + 0.6) + 0.3 * math.sin(x_ * 0.31 + 2.4) + 0.15 * math.sin(x_ * 1.9 + 1.0)) / 0.55)
    fra_gv = [max(0.1 + 0.26 * fra_patch(x_), fra_end(x_) * (0.12 + 0.3 * fra_endp(x_))) * (0.72 + 0.28 * math.sin(x_ * 7.3 + 1.1) * math.sin(x_ * 2.9 + 0.4))
              for x_ in grime_x] if fra else [0.0, 0.0]

    def fra_grime(x_):
        i = min(max(bisect.bisect_right(grime_x, x_) - 1, 0), len(grime_x) - 2)
        return lerp(fra_gv[i], fra_gv[i + 1], min(max((x_ - grime_x[i]) / max(grime_x[i + 1] - grime_x[i], 1e-6), 0.0), 1.0))

    # (and on her tanks: from the battle camera the sky-lit tops of her tanks are most of what shows of her hull, and an even brown
    #  grime there read as paint. Patchy: 0.14 to 0.74, from a lightly dirty grey to a dark brown, streaked frame by frame; at 0.06 her clean patches read new)
    fra_tv = [(0.14 + 0.6 * smooth((0.05 + 0.4 * math.sin(x_ * 0.43 + 0.9) + 0.3 * math.sin(x_ * 0.17 + 2.6) + 0.2 * math.sin(x_ * 0.97 + 0.2)) / 0.5))
              * (0.62 + 0.38 * math.sin(x_ * 7.3 + 0.5) * math.sin(x_ * 2.3 + 1.0)) for x_ in grime_x] if fra else [0.0, 0.0]

    def fra_tank(x_):
        i = min(max(bisect.bisect_right(grime_x, x_) - 1, 0), len(grime_x) - 2)
        return lerp(fra_tv[i], fra_tv[i + 1], min(max((x_ - grime_x[i]) / max(grime_x[i + 1] - grime_x[i], 1e-6), 0.0), 1.0))

    def weather(p, n_, paint, part):
        if paint.endswith(Model.ON):                          # (what lies on a skin weathers as the skin does, and carries its own besides)
            paint = paint[:-len(Model.ON)]
        if paint.startswith("code"):                          # (Italy's boat: her code letters weather as the tower they are painted on; France's panels too)
            paint = "upper"
        if paint == "hull.side":                              # (the Soviet boat: her casing's side weathers as her side)
            paint = "hull"
        if sov and paint == "seam" and BOOT - 0.05 < p.z < BOOT + (h.deck_z(p.x) - BOOT) * SovHull.SH_SHARE - 0.01:
            # (the Soviet boat: the welded seams on her saddle tanks weather as the plating under them, a little darker)
            w_, s_, sa_ = weather(p, n_, "hull", part)
            return w_, min(1.0, s_ + 0.12), sa_ * 0.6
        wear, soot = plain_weather(p, n_, paint, part)
        salt = 0.0
        if paint == "hull" or (paint == "boot" and p.z > BOOT - 0.02):
            # (her side's own weather is kept broad, nothing finer than a few metres: a streak's edge carries only this,
            #  worked out at its own place, and must not be told from the skin under it, whose points are a metre apart.
            #  The row of points along the top of her boot topping is shared by the faces above it, so it takes this too.)
            up = min(max((p.z - BOOT) / max(h.deck_z(p.x) - BOOT, 0.3), 0.0), 1.0)
            if uk or itl:     # (hers: little wear on her plating but for the weeps, and a dark band low on her upright side)
                # (the review of 2026-11-24: a band 0.8 m deep and rusty covered the sky-lit tops of her saddle tanks, and
                #  there it rendered lighter and warmer than her grey, as red anti-fouling riding above her waterline. A
                #  507A or black-green boat was one dark colour down to a black boot topping, the sea-washed strip darker,
                #  not pinker: so the band is 0.35 m deep, dark rather than rusty, and fades out where her skin faces up)
                wash = min(1.0, max(0.0, 1.0 - (p.z - BOOT) / 0.35)) * (1.0 - 0.8 * max(0.0, float(n_[2])))
                if fra:       # (hers, the review of 2026-11-25: a wet band visibly darker than her grey, its top soft, about 0.5 m up,
                    #  on over the foot of her tanks' round)
                    wash = (1.0 - smooth((p.z - BOOT) / 0.5)) * (1.0 - 0.55 * max(0.0, float(n_[2])))
                wear = (0.05 + 0.007 * math.sin(p.x * 0.45 + 1.3) + 0.004 * math.sin(p.x * 0.17 + 0.4)) * (1.0 - 0.3 * up)
                soot = max(0.05 + (ita_grime(p.x) * (1.0 - 0.4 * up) * (1.4 if sov else 1.0) if itl else 0.0), (0.62 if fra else 0.45 if sov else 0.8) * wash)
                wear = max(wear, (0.1 if fra else 0.26 if sov else 0.12) * wash, stains.get(key(p), 0.0))      # (France's light blue-grey: a rusty band read as red anti-fouling riding over her waterline; hers is dark, wet paint)
                if sov:       # (the Soviet boat, the review of 2026-11-25: more rust. A rusty grime over the round of her saddle tanks, as
                    #  the German boat's lower side, in broad patches streaked up and down; none up her casing's side but the weeps.
                    #  The third review: still one even grey with a faint brown gradient, half her visible hull. So 0.25-0.6, and
                    #  streaked frame by frame (`sov_grime`))
                    zc_w = BOOT + (h.deck_z(p.x) - BOOT) * SovHull.SH_SHARE
                    g_ = fra_tank(p.x) if fra else sov_grime(p.x)     # (France's light blue-grey: rust alone on her tanks' sky-lit tops reads pale
                    #  and pinkish from above; hers is a dull brown grime, darkened besides, her own dark brown rust)
                    wear = max(wear, g_ * smooth((zc_w - p.z) / 0.1) * (1.0 - 0.15 * float(max(0.0, n_[2]))))
                    # (and a little up her casing's foot, where the water lies on her tanks' tops and splashes: as streaked)
                    wear = max(wear, 0.5 * g_ * (1.0 - smooth((p.z - zc_w) / 0.16)) * (p.z >= zc_w))
                    if fra:
                        soot = max(soot, 0.42 * g_ * smooth((zc_w - p.z) / 0.1))
                if itl:       # (her grey faded besides, in broad uneven patches, palest toward her deck's edge, none in the lowest 0.4 m
                    #  of her side, where the sea keeps her wet. The Soviet boat's more, and grimier: the review of 2026-11-25 found
                    #  her new from the yard)
                    salt = ita_fade(p.x) * smooth((p.z - BOOT - 0.4) / 0.6) * (0.55 + 0.45 * up) * (1.5 if sov else 1.0)
                if fra:       # (her grime: up her casing's side and her tanks' sides, in broad patches streaked frame by frame, less toward
                    #  her deck's edge; and her fade stronger, where the grime is not)
                    zc_w = BOOT + (h.deck_z(p.x) - BOOT) * SovHull.SH_SHARE
                    g2_ = fra_grime(p.x) * (1.0 - 0.4 * min(1.0, max(0.0, (p.z - zc_w) / max(h.deck_z(p.x) - zc_w, 0.3)))) * smooth((p.z - BOOT - 0.05) / 0.25)
                    soot = max(soot, g2_)
                    wear = max(wear, 0.9 * g2_)
                    salt = (((1.1 if fra_late else 1.6) * ita_fade(p.x * 0.8 + 5.0) + fra_end(p.x) * 0.24 * (1.0 - fra_endp(p.x)))
                            * smooth((p.z - BOOT - 0.4) / 0.6) * (0.6 + 0.4 * up) * max(0.0, 1.0 - g2_ / (0.16 + 0.08 * fra_end(p.x))))
            elif jap:         # (hers: black, little wear on her plating but for the weeps; the band where the sea washes her a little
                #  rusty, brown on her black, and darkest of all her side.
                #  The review of 2026-11-24: at a quarter of this she read from the battle camera as one clean black slab,
                #  "new from the yard". So her black is faded besides, in broad uneven patches up her casing's side,
                #  palest at her deck's edge (`jap_fade`). The third review: a pale tide line along the top of her band read
                #  as a dashed white boot topping, the brightest mark on her hull, and she has none: black to the water. That
                #  strip stays wet under way; salt dries where spray lands and dries out, up on her casing and her tower)
                wash = min(1.0, max(0.0, 1.0 - (p.z - BOOT) / 0.4)) * (1.0 - 0.7 * max(0.0, float(n_[2])))
                wear = (0.035 + 0.01 * math.sin(p.x * 0.45 + 1.3) + 0.008 * math.sin(p.x * 0.17 + 0.4)) * (1.0 - 0.4 * up) * (1.5 if late else 1.0)
                soot = 0.05
                wear = max(wear, (0.33 if late else 0.25) * wash * (0.75 + 0.25 * math.sin(p.x * 0.21 + 2.1)), stains.get(key(p), 0.0))
                salt = jap_fade(p.x) * smooth((up - 0.4) / 0.6)
            else:
                wear = (0.14 + 0.07 * math.sin(p.x * 0.45 + 1.3) + 0.05 * math.sin(p.x * 0.17 + 0.4)) * (1.0 - 0.7 * up)
                soot = max(0.05, 0.5 * min(1.0, max(0.0, 1.0 - (p.z - BOOT) / 0.6)))      # the dark band where the sea washes her, fading up her side
                wear = max(wear, 0.25 * min(1.0, max(0.0, 1.0 - (p.z - BOOT) / 0.6)), stains.get(key(p), 0.0))      # (the band is rusty as well as dark)
            soot = max(soot, dark.get(key(p), 0.0))           # (a weep's dark brown core)
            salt = max(salt, min(0.75 if jap else 9.0, pale.get(key(p), 0.0) * (0.5 if uk else 0.6 if fra_late else 1.0 if sov else 0.9 if itl else 1.1 if jap else 1.0)))      # (as on her tower: her dark grey shows salt starkly; Italy's at half did not read;
            #  France's 1943 boat: at 1.0 the salt under her deck's edge read as a white line along her slots on her dark grey)
        elif paint == "boot":
            soot = max(soot, 0.25)
            if uk or jap or itl:     # (her boot topping stays nearly black low down, where the sea keeps washing it)
                wear = min(wear, 0.03 + 0.12 * min(1.0, max(0.0, (p.z - 0.2) / 0.2)))
        elif paint == "upper":                                # (her tower and what stands on her: even paint, but for the streaks and her tower's foot)
            wear, soot = max(0.02, stains.get(key(p), 0.0)), max(0.03, dark.get(key(p), 0.0))
            salt = pale.get(key(p), 0.0) * (0.6 if uk else 0.55 if fra_late else 0.95 if itl else 1.0)     # (her dark grey shows salt more starkly than the others' paint;
            #  France's 1943 boat too: at 0.95 the runs from her tower's lip read as three white bars on her dark grey)
            if jap and tw["tail"] - 0.4 < p.x < tw["x0"] + 0.6 and abs(p.y) < 1.7 and p.z > Z0 + 0.05:
                # (her tower faded over its upper half, palest at its top, in patches: the sun and the salt of a patrol)
                salt = max(salt, 1.15 * jap_fade(p.x * 1.6 + 7.0) * smooth((p.z - Z0 - 1.0) / 1.8))
            if itl and tw["x1"] - 0.4 < p.x < tw["x0"] + 0.6 and abs(p.y) < 1.7 and p.z > Z0 + 0.05:
                # (Italy's too: the review of 2026-11-24 found her tower spotless from the battle camera. Her code letters weather
                #  as the wall under them, by where they are, so painted out they are gone)
                salt = max(salt, ((0.03 + 1.0 * ita_fade(p.x * 1.6 + 7.0)) if sov else 1.2 * ita_fade(p.x * 1.6 + 7.0)) * smooth((p.z - Z0 - 1.0) / 1.8))      # (the Soviet boat's: her tower too was spotless; the third review: lightly, so that the runs from its lip show against it)
            if fra and tw["x1"] - 0.4 < p.x < tw["x0"] + 0.6 and abs(p.y) < 1.7 and Z0 - 0.1 < p.z < Z0 + 0.45 * (tw["top"] - Z0):
                # (France's boat, the second review of 2026-11-25: her tower one even tone from the battle camera. A broad, uneven grime
                #  over the lower third of its walls, 0.1-0.2 darker at their foot, its top wandering)
                hg_ = (tw["top"] - Z0) * (0.3 + 0.06 * math.sin(p.x * 1.3 + 0.7) + 0.04 * math.sin(p.x * 3.7 + 2.1 + p.y))
                g_ = (0.15 + 0.05 * math.sin(p.x * 0.9 + 1.7 + 0.6 * p.y) * math.sin(p.x * 2.6 + 0.3)) * (1.0 - smooth((p.z - Z0 - 0.3 * hg_) / (0.7 * hg_)))
                if abs(float(n_[2])) < 0.6:        # (and darker at its very foot, all round, as along her panels' foot: `panel_foot`)
                    g_ = max(g_, tw["panel_foot"](p.x, p.z, PORT if p.y * PORT > 0 else STBD))
                soot = max(soot, g_)
                wear = max(wear, 0.3 * g_)
                salt *= max(0.0, 1.0 - g_ / 0.2)
            if fra and tw["fair"] and tw["fair"][0] - 0.1 < p.x < tw["fair"][1] + 0.1 and abs(p.y) < 0.75 and p.z > tw["top"] - 0.05:
                # (France's boat, the review of 2026-11-25: her periscope fairing a plain clean sleeve. Faded over its upper half in
                #  patches, the grime of the bridge toward its foot)
                zt_ = (p.z - tw["top"]) / max(tw["stop"] - tw["top"], 0.5)
                salt = max(salt, (0.1 + 0.7 * ita_fade(p.x * 2.3 + p.y * 1.7 + 4.0)) * smooth((zt_ - 0.35) / 0.5))
                soot = max(soot, 0.1 * (1.0 - smooth(zt_ / 0.45)))
        elif paint == "deck" and jap:                         # (her walkways: worn greyer along her middle line, where her crew walk; and her
            #  deck faded along both its edges, where the salt dries, in broad uneven patches)
            salt = 0.06 + 0.16 * max(0.0, 1.0 - abs(p.y) / 0.6) * (0.6 + 0.4 * math.sin(p.x * 0.23 + 0.7))
            salt = max(salt, 0.04 + 1.15 * jap_fade(p.x) * smooth((abs(p.y) - (h.half_at(p.x) - 0.65)) / 0.5), pale.get(key(p), 0.0))
        elif paint == "deck" and sov:                         # (the Soviet boat, the review of 2026-11-25: her deck one even dark grey. A worn
            #  walkway along her middle line, greyer, wandering in strength; her deck faded along both its edges in broad patches;
            #  and the salt streaks along it)
            salt = 0.05 + 0.15 * max(0.0, 1.0 - abs(p.y) / 0.55) * (0.55 + 0.45 * math.sin(p.x * 0.23 + 0.7))
            salt = max(salt, 0.03 + 1.7 * ita_fade(p.x + 3.0) * smooth((abs(p.y) - (h.half_at(p.x) - 0.75)) / 0.5), pale.get(key(p), 0.0))
            wear = max(wear, 0.04 * smooth((abs(p.y) - (h.half_at(p.x) - 0.5)) / 0.4))      # (a little rust where her deck meets her side)
            if fra:           # (France's boat, the review of 2026-11-25: her walkway worn darker as well as greyer; the rust rings at her
                #  fittings' feet, laid on her deck)
                soot = max(soot, 0.07 * max(0.0, 1.0 - abs(p.y) / 0.5) * (0.6 + 0.4 * math.sin(p.x * 0.31 + 1.9)), dark.get(key(p), 0.0))
                wear = max(wear, stains.get(key(p), 0.0))
        elif paint == "deck" and itl:                         # (Italy's, the same review: one flat slate tone. Her walkway worn greyer along her
            #  middle line, her deck faded toward its edges in broad patches, and the salt streaks along it)
            salt = 0.025 + 0.07 * max(0.0, 1.0 - abs(p.y) / 0.6) * (0.6 + 0.4 * math.sin(p.x * 0.23 + 0.7))
            salt = max(salt, 0.02 + 0.9 * ita_fade(p.x + 3.0) * smooth((abs(p.y) - (h.half_at(p.x) - 0.7)) / 0.5), pale.get(key(p), 0.0) * 0.9)
        return wear, soot, salt
    m.weather = weather
    clips_for_ship(m, yard, mains, "submarine")

    # ---- her own clips: she dives, she comes up, she shows a periscope
    under = t1 + 5.0                       # how far down takes everything out of sight
    scope = t1 + 1.2                       # how far down leaves only a raised periscope showing
    if uk:                                 # (her standard is tall: 7.8 m, a radar mast over it; her periscope shows 2 m)
        under, scope = 10.6, 7.1
    elif jap:                              # (her search periscope's head stands 8 m over the water, housed; her attack periscope shows 1.6 m)
        under, scope = 9.6, tw["top_f"] + 1.5 - 0.7
    elif ita:                              # (her search periscope's head stands 7.8 m over the water, housed)
        under, scope = tw["heads"][0] + 2.6, tw["heads"][0] - 0.6
    elif sov:                              # (her attack periscope's head stands 6.4 m over the water, housed)
        under, scope = tw["heads"][0] + 2.6, tw["heads"][0] - 0.6
    rise = 3.2 if fra else 4.2             # (how far her periscope is raised: France's boat, 3.2 m)
    T = 16.0
    folds = []                             # (a T boat's fore planes: rigged out to dive, folded again on the surface)

    def dive_rot(t):
        return (0.0, -7.0 * math.sin(math.pi * smooth(t / T)) - 1.5 * smooth(t / 3.0) * (1 - smooth((t - T + 3.0) / 3.0)), 0.0)
    m.clips["dive"] = {"long": T, "loop": False, "after": "gone", "about": "she dives: bows down, the sea washes over her casing, the tower goes last; then nothing but a swirl",
                       "tracks": [{"part": "ship", "rot": quat_keys(T, dive_rot), "move": move_keys(T, lambda t: (0.0, 0.0, -under * smooth((t - 1.5) / (T - 1.5)) ** 1.3))},
                                  {"part": "planes.bow", "turn": [[0.0, 0.0], [1.5, -20.0], [T - 3.0, -20.0], [T, 0.0]]}, {"part": "planes.stern", "turn": [[0.0, 0.0], [1.5, 12.0], [T - 3.0, 12.0], [T, 0.0]]}],
                       "events": [{"t": 0.0, "fx": "", "socket": "wake.bow", "cue": "dive_alarm"}, {"t": 2.0, "fx": "vents_spray", "socket": "fire.1"}, {"t": T * 0.7, "fx": "steam_and_bubbles", "socket": "fire.1"}]}
    rig = 78.0 if ita else sov_rig if sov else 80.0            # (how far a folded fore plane swings to rig out)
    if uk or itl:
        folds = ["planes.bow.port", "planes.bow.starboard"]
        tracks = m.clips["dive"]["tracks"]
        tracks[1]["turn"] = [[0.0, 0.0], [2.0, 0.0], [3.0, -20.0], [T - 3.0, -20.0], [T, 0.0]]
        tracks += [{"part": f, "turn": [[0.0, 0.0], [2.0, rig], [T, rig]]} for f in folds]
    if ita:                                # (her Bredas housed before she dives: guns lifted upright, the mounts lowered, the lids shut;
        #  her tower cut down, the mounts are fixed in the open and only their guns are lifted)
        for n_ in (1, 2):
            tracks += [{"part": f"aa.mount.{n_}.guns", "turn": [[0.0, 0.0], [1.0, 62.0], [T, 62.0]]}]
            if not cut:
                tracks += [{"part": f"aa.mount.{n_}", "slide": [[0.0, 0.0], [1.0, 0.0], [2.6, 2.3], [T, 2.3]]},
                           {"part": f"aa.lid.{n_}", "turn": [[0.0, 0.0], [2.6, 0.0], [3.4, 100.0], [T, 100.0]]}]

    def up_rot(t):
        return (0.0, 9.0 * math.sin(math.pi * smooth(t / 12.0)), 0.0)
    m.clips["surface"] = {"long": 12.0, "loop": False, "about": "she comes up: the bows break out first in a smother of foam, then the tower, and she levels off (start her under: play 'dive' to its end first)",
                          "tracks": [{"part": "ship", "rot": quat_keys(12.0, up_rot), "move": move_keys(12.0, lambda t: (0.0, 0.0, -under * (1 - smooth(t / 9.0)) ** 1.4))},
                                     {"part": "planes.bow", "turn": [[0.0, 22.0], [8.0, 22.0], [12.0, 0.0]]}],
                          "events": [{"t": 2.5, "fx": "steam_and_bubbles", "socket": "wake.bow", "cue": "surfacing"}, {"t": 5.0, "fx": "steam_and_bubbles", "socket": "fire.1"}]}
    if uk or itl:
        m.clips["surface"]["tracks"][1]["turn"] = [[0.0, 22.0], [7.0, 22.0], [9.5, 0.0]]
        m.clips["surface"]["tracks"] += [{"part": f, "turn": [[0.0, rig], [9.5, rig], [12.0, 0.0]]} for f in folds]
    if ita:                                # (and her Bredas up again once her bridge is clear of the water)
        for n_ in (1, 2):
            if not cut:
                m.clips["surface"]["tracks"] += [{"part": f"aa.lid.{n_}", "turn": [[0.0, 100.0], [8.0, 100.0], [8.8, 0.0]]},
                                                 {"part": f"aa.mount.{n_}", "slide": [[0.0, 2.3], [8.8, 2.3], [10.6, 0.0]]}]
            m.clips["surface"]["tracks"] += [{"part": f"aa.mount.{n_}.guns", "turn": [[0.0, 62.0], [10.6, 62.0], [12.0, 0.0]]}]
    m.clips["periscope"] = {"long": 10.0, "loop": False, "after": "hold", "about": "running just under: she rises until only a periscope shows, raises it, and holds there (the feather at its head is the game's own effect)",
                            "tracks": [{"part": "ship", "move": [[0.0, 0.0, 0.0, -under], [6.0, 0.0, 0.0, -scope - rise + 0.9], [10.0, 0.0, 0.0, -scope - rise + 0.9]]},
                                       {"part": "periscope.1", "slide": [[0.0, 0.0], [5.0, 0.0], [8.0, rise], [10.0, rise]]}],
                            "events": [{"t": 7.0, "fx": "periscope_feather", "socket": "periscope.1"}]}
    m.clips["periscope"]["tracks"] += [{"part": f, "turn": [[0.0, rig], [10.0, rig]]} for f in folds]
    if ita:
        for n_ in (1, 2):
            m.clips["periscope"]["tracks"] += [{"part": f"aa.mount.{n_}.guns", "turn": [[0.0, 62.0], [10.0, 62.0]]}]
            if not cut:
                m.clips["periscope"]["tracks"] += [{"part": f"aa.mount.{n_}", "slide": [[0.0, 2.3], [10.0, 2.3]]}, {"part": f"aa.lid.{n_}", "turn": [[0.0, 100.0], [10.0, 100.0]]}]
    if jap:                   # (her bow planes rigged out to dive and housed again once she is up; her W/T masts housed before she dives
        #  and raised again on the surface)
        tracks = m.clips["dive"]["tracks"]
        tracks[1]["turn"] = [[0.0, 0.0], [2.0, 0.0], [3.0, -20.0], [T - 3.0, -20.0], [T, 0.0]]
        tracks += [{"part": f, "turn": [[0.0, 0.0], [2.0, a_], [T, a_]]} for f, a_ in jfolds]
        tracks += [{"part": f, "turn": [[0.0, 0.0], [1.8, a_], [T, a_]]} for f, a_ in masts]
        m.clips["surface"]["tracks"][1]["turn"] = [[0.0, 22.0], [7.0, 22.0], [9.5, 0.0]]
        m.clips["surface"]["tracks"] += [{"part": f, "turn": [[0.0, a_], [9.5, a_], [12.0, 0.0]]} for f, a_ in jfolds]
        m.clips["surface"]["tracks"] += [{"part": f, "turn": [[0.0, a_], [10.0, a_], [12.0, 0.0]]} for f, a_ in masts]
        m.clips["periscope"]["tracks"] += [{"part": f, "turn": [[0.0, a_], [10.0, a_]]} for f, a_ in jfolds + masts]
    if fra:                   # (her telescopic masts lowered before she dives, the jumping wire's spans taken in first, and raised again on the
        #  surface, the wire's spans rigged last; her tube mounts train out to either side and fire, as a destroyer's do)
        tracks = m.clips["dive"]["tracks"]
        tracks += [{"part": f, "slide": [[0.0, 0.0], [0.15, 0.0], [1.9, d_], [T, d_]]} for f, d_ in masts]
        tracks += [{"part": w_, "scale": [[0.0, 1.0], [0.1, 0.001], [T, 0.001]]} for w_ in wires]
        m.clips["surface"]["tracks"] += [{"part": f, "slide": [[0.0, d_], [10.0, d_], [11.85, 0.0]]} for f, d_ in masts]
        m.clips["surface"]["tracks"] += [{"part": w_, "scale": [[0.0, 0.001], [11.9, 0.001], [12.0, 1.0]]} for w_ in wires]
        m.clips["periscope"]["tracks"] += [{"part": f, "slide": [[0.0, d_], [10.0, d_]]} for f, d_ in masts]
        m.clips["periscope"]["tracks"] += [{"part": w_, "scale": [[0.0, 0.001], [10.0, 0.001]]} for w_ in wires]
        for side_, sgn in (("port", -1.0), ("starboard", 1.0)):
            tracks_, events_ = [], []
            for i, (tn_, n_) in enumerate(mounts):
                tracks_.append({"part": tn_, "turn": [[0.0, 0.0], [3.0, 90.0 * sgn], [3.0 + 0.5 * n_ + 1.0, 90.0 * sgn], [3.0 + 0.5 * n_ + 4.0, 0.0]]})
                for k in range(n_):
                    events_.append({"t": round(3.2 + i * 0.25 + k * 0.5, 2), "fx": "torpedo_launch", "socket": f"torpedo.{tn_}.{k + 1}", "cue": "torpedo_launch" if k == 0 else ""})
            m.clips[f"torpedoes.{side_}"] = {"long": max(tr["turn"][-1][0] for tr in tracks_), "loop": False,
                                             "about": f"she fires her tube mounts to {side_}: they train out through the windows in her casing's sides, each fish leaves with a puff and splashes in, they train back",
                                             "tracks": tracks_, "events": events_}
    if sov and not fra:       # (her W/T masts housed before she dives, the jumping wire's spans taken in first, and raised again on the
        #  surface, the wire's spans rigged last)
        tracks = m.clips["dive"]["tracks"]
        tracks += [{"part": f, "turn": [[0.0, 0.0], [0.15, 0.0], [1.9, a_], [T, a_]]} for f, a_ in masts]
        tracks += [{"part": w_, "scale": [[0.0, 1.0], [0.1, 0.001], [T, 0.001]]} for w_ in wires]
        m.clips["surface"]["tracks"] += [{"part": f, "turn": [[0.0, a_], [10.0, a_], [11.85, 0.0]]} for f, a_ in masts]
        m.clips["surface"]["tracks"] += [{"part": w_, "scale": [[0.0, 0.001], [11.9, 0.001], [12.0, 1.0]]} for w_ in wires]
        m.clips["periscope"]["tracks"] += [{"part": f, "turn": [[0.0, a_], [10.0, a_]]} for f, a_ in masts]
        m.clips["periscope"]["tracks"] += [{"part": w_, "scale": [[0.0, 0.001], [10.0, 0.001]]} for w_ in wires]
    for k_, (where, n_) in enumerate((("bow", nb), ("stern", ns))):
        if not n_:            # (a Group 1 T boat has no tube aft)
            continue
        m.clips[f"torpedoes.{where}"] = {"long": 1.0 + 0.8 * n_, "loop": False, "about": f"she fires her {where} tubes, one fish after another",
                                         "tracks": [], "events": [{"t": round(0.3 + 0.8 * k, 2), "fx": "torpedo_launch_submerged", "socket": f"torpedo.{where}.{k + 1}", "cue": "torpedo_launch" if k == 0 else ""} for k in range(n_)]}
    if uk:
        # Her coats by the month (the historian, 2026-11-24): black all over before the war and into it; then black
        # with a green cast, as the boats were in home waters; from the middle of 1942 the Admiralty's dark grey,
        # 507A, which is her own paint here. All matt. (What lies on a skin is painted as the skin: `Model.ON`.)
        def coat(hull_, upper_, deck_):
            sh = lambda hx_, k_: "".join(f"{max(0, min(255, round(int(hx_[i:i + 2], 16) * k_))):02X}" for i in (0, 2, 4))
            colours = {"hull": hull_, "upper": upper_, "deck": deck_, "roof": sh(upper_, 0.86), "door": sh(upper_, 0.92), "seam": sh(upper_, 0.8), "bridge": sh(deck_, 0.9)}
            for k_ in list(colours):
                if k_ + Model.ON in m.paints:
                    colours[k_ + Model.ON] = colours[k_]
            return colours
        m.info.setdefault("file", {})["schemes"] = [
            {"from": "1939-01", "name": "black, as she came into the war", "colours": coat("1B1D1C", "1E201F", "2A2C2B")},
            {"from": "1940-04", "name": "black with a green cast (home waters)", "colours": coat("1F2823", "222B26", "2C332F")},
            {"from": "1942-06", "name": "Admiralty dark grey 507A", "colours": {k_: m.paints[k_] for k_ in coat("000000", "000000", "000000")}}]
    if ita and not cut:
        # Her coats by the month (the historian, 2026-11-24): the light grey she came into the war in, her red anti-fouling
        # below the black boot topping and her two code letters white on her tower; from June 1940, Italy at war, the same
        # grey with her code letters painted out; from the winter of 1940-41, repainted at Bordeaux for the Atlantic, the dark
        # grey, which is her own paint here. All matt. (What lies on a skin is painted as the skin: `Model.ON`.) In her grey
        # her gun and the fittings painted with her are grey (the review of 2026-11-24: they had kept the Atlantic's near-black).
        def ita_coat(hull_, upper_, deck_, antifoul_, code_, gunmetal_):
            sh = lambda hx_, k_: "".join(f"{max(0, min(255, round(int(hx_[i:i + 2], 16) * k_))):02X}" for i in (0, 2, 4))
            colours = {"hull": hull_, "upper": upper_, "deck": deck_, "roof": sh(upper_, 0.88), "door": sh(upper_, 0.88), "seam": sh(upper_, 0.84),
                       "bridge": sh(deck_, 0.9), "antifoul": antifoul_, "code": code_, "gunmetal": gunmetal_, "pocket": sh(hull_, 0.48)}
            for k_ in list(colours):
                if k_ + Model.ON in m.paints:
                    colours[k_ + Model.ON] = colours[k_]
            return colours
        m.info.setdefault("file", {})["schemes"] = [
            {"from": "1939-06", "name": "light grey with her code letters, as she came into the war", "colours": ita_coat("9EA4A6", "A3A9AB", "8A9093", "7A2E26", "E8E4DA", "8E9496")},
            {"from": "1940-06", "name": "light grey, her code letters painted out", "colours": ita_coat("9EA4A6", "A3A9AB", "8A9093", "7A2E26", "A3A9AB", "8E9496")},
            {"from": "1941-01", "name": "Atlantic dark grey, her code letters painted out",
             "colours": ita_coat(m.paints["hull"], m.paints["upper"], m.paints["deck"], m.paints["antifoul"], m.paints["code"], m.paints["gunmetal"])}]
    if fra:
        # Her coats by the month (the historian, 2026-11-25): the blue-grey she came into the war in, her pennant number white high on
        # her tower; from September 1939 the same with her number painted out, as in many boats; from July 1940 (Vichy) the tricolour
        # panels on her tower's sides, her number gone, which is her own paint here. All matt. (What lies on a skin is painted as
        # the skin: `Model.ON`.) Not by the month: some boats wore a darker grey in 1940-42 (`variants`).
        def fra_coat(hull_, upper_, deck_, code_, panels):
            sh = lambda hx_, k_: "".join(f"{max(0, min(255, round(int(hx_[i:i + 2], 16) * k_))):02X}" for i in (0, 2, 4))
            colours = {"hull": hull_, "upper": upper_, "deck": deck_, "roof": sh(upper_, 0.92), "door": sh(upper_, 0.92), "seam": sh(upper_, 0.89),
                       "bridge": sh(deck_, 0.93), "pocket": sh(hull_, 0.65), "pocket.rim": sh(hull_, 0.45), "hull.side": upper_, "code": code_,
                       # (her mounts' tubes in her casing's greys, banded darker; the recess they lie in a dark grey; her fittings grey)
                       "tube": sh(upper_, 1.1), "tube_band": sh(upper_, 0.75), "recess": sh(hull_, 0.38), "gunmetal": sh(upper_, 0.97)}
            colours.update(dict(zip(("code.blue", "code.white", "code.red"), panels or (upper_, upper_, upper_))))
            colours.update(dict(zip(("code.over.blue", "code.over.white", "code.over.red"), panels or (code_, code_, code_))))      # (her number over the stripes)
            for k_ in list(colours):
                if k_ + Model.ON in m.paints:
                    colours[k_ + Model.ON] = colours[k_]
            return colours
        p_ = m.paints
        if fra_late:          # (her American refit of 1943: her dark grey is her own paint; some boats had their upper works near black)
            m.info.setdefault("file", {})["schemes"] = [
                {"from": "1943-01", "name": "dark grey all over, her number small and light on her tower (her American refit)",
                 "colours": {k_: v_ for k_, v_ in p_.items() if k_ in ("hull", "upper", "deck", "hull.side", "code")}}]
            sh_ = lambda hx_, k_: "".join(f"{max(0, min(255, round(int(hx_[i:i + 2], 16) * k_))):02X}" for i in (0, 2, 4))
            nb_ = {"upper": "2A2D30", "hull.side": "2A2D30", "roof": sh_("2A2D30", 0.95), "door": sh_("2A2D30", 0.95), "seam": sh_("2A2D30", 0.92),
                   "bridge": sh_("2A2D30", 0.9), "oerlikon": "26292B", "code.blue": "2A2D30", "code.white": "2A2D30", "code.red": "2A2D30"}
            for k_ in list(nb_):
                if k_ + Model.ON in m.paints:
                    nb_[k_ + Model.ON] = nb_[k_]
            m.info["file"]["variants"] = [{"name": "near-black upper works (some boats, 1943-45)", "colours": nb_}]
        else:
            m.info.setdefault("file", {})["schemes"] = [
                {"from": "1939-01", "name": "blue-grey, her pennant number white on her tower, as she came into the war", "colours": fra_coat(p_["hull"], p_["upper"], p_["deck"], "DCD9D0", None)},
                {"from": "1939-09", "name": "blue-grey, her pennant number painted out", "colours": fra_coat(p_["hull"], p_["upper"], p_["deck"], p_["upper"], None)},
                {"from": "1940-07", "name": "blue-grey with the tricolour panels on her tower (1940-42)",
                 "colours": fra_coat(p_["hull"], p_["upper"], p_["deck"], p_["upper"], (p_["code.blue"], p_["code.white"], p_["code.red"]))},
                # (the review of 2026-11-25: from the end of 1942, with France back in the war on the Allied side, the panels painted out)
                {"from": "1942-12", "name": "blue-grey, the tricolour panels painted out", "colours": fra_coat(p_["hull"], p_["upper"], p_["deck"], p_["upper"], None)}]
            # (the darker grey some boats wore in 1940-42, with the panels of those years: only from 1940-07 to 1942-11, `from` and
            #  `until`, so that it never shows the panels in her other coats nor light grey panels on a darker tower)
            dk_ = fra_coat("5A6368", "5D666B", "4E5559", "5D666B", (p_["code.blue"], p_["code.white"], p_["code.red"]))
            m.info.setdefault("file", {})["variants"] = [{"name": "darker grey (some boats, 1940-42)", "from": "1940-07", "until": "1942-11", "colours": dk_}]
    if sov and not fra:
        # Her coats by the month (the historian, 2026-11-25): the fleet's light grey all over as she came into the war, her deck and
        # boot topping as now and her number white; from the summer of 1941 her wartime grey, which is her own paint here, her
        # number white still. All matt. No lighter tower. (What lies on a skin is painted as the skin: `Model.ON`.)
        def sov_coat(hull_, upper_, deck_, gunmetal_, code_):
            sh = lambda hx_, k_: "".join(f"{max(0, min(255, round(int(hx_[i:i + 2], 16) * k_))):02X}" for i in (0, 2, 4))
            # (`hull.side`, her casing's side, and `code.patch`, the panel under her number, in the grey of her tower)
            colours = {"hull": hull_, "upper": upper_, "deck": deck_, "roof": sh(upper_, 0.88), "door": sh(upper_, 0.88), "seam": sh(upper_, 0.86),
                       "bridge": sh(deck_, 0.94), "gunmetal": gunmetal_, "pocket": sh(hull_, 0.53), "hull.side": upper_, "code.patch": upper_, "code": code_}
            for k_ in list(colours):
                if k_ + Model.ON in m.paints:
                    colours[k_ + Model.ON] = colours[k_]
            return colours
        m.info.setdefault("file", {})["schemes"] = [
            {"from": "1939-01", "name": "the fleet's light grey all over, her number white, as she came into the war", "colours": sov_coat("7C858C", "7C858C", "3E4448", "737C83", "E8E4DA")},
            {"from": "1941-07", "name": "her wartime grey, her hull and tanks darker, her number a dull white",
             "colours": sov_coat(m.paints["hull"], m.paints["upper"], m.paints["deck"], m.paints["gunmetal"], m.paints["code"])}]
        # (not by the month: some boats in the Baltic had their numbers painted out, some never did. The game may choose it for
        #  a boat; the panel and the strokes in a fresher grey than her tower, so the patch still shows faintly)
        out_ = {k_: "5E6672" for k_ in ("code", "code.patch") + tuple(k_ + Model.ON for k_ in ("code", "code.patch")) if k_ in m.paints}
        m.info.setdefault("file", {})["variants"] = [{"name": "number painted out (Baltic)", "colours": out_}]
    if cut:                   # (her tower cut down: the Atlantic dark grey only; the Metox's cross on her bridge from the autumn of 1942)
        m.info.setdefault("file", {})["fits"] = [{"part": "radar.1", "from": "1942-09", "name": "the Metox search receiver's aerial (a wooden cross)"}]
    return m, yard


# ==== the V&W destroyer (Destroyer_UK) =================================================================== (vw begin)
# Britain's convoy destroyer: our own model of a V&W of the Modified W group (Admiralty-built, BL 4.7-inch guns) in her
# Short Range Escort fit, from the historian's measurements of 2026-11-25 (95.1 m by 9.0; the class drawn at a third
# smaller than the plain Destroyer's 114 m and narrower, not that ship scaled). Chosen over the J/K/N because the brief
# asks for single 4.7-inch guns in open-backed shields (the J/K/N had three twin gunhouses and one funnel, close to the
# American and Japanese houses already in the set), because the V&Ws were the escort destroyers of the North Atlantic
# convoys and took the Hedgehog in place of A gun (the J/K/N stayed with the fleet and very rarely had one), and because
# the short-range fit keeps her classic profile: a short hull with a high forecastle, a tall British open bridge with
# the Type 271 lantern at its back, a tall thin fore funnel and a fat after funnel, both upright and uncapped, and a
# low wet quarterdeck full of depth charges. (The long-range conversion lost her fore funnel; it is not built.)
# Every dimension from the stem head: F(f) = (0.5 - f) * 95.1. Six fits, by the battle's month (her file's `models`):
#   Destroyer_UK_1939 (year 1939, to 1940-05): A, B, X and Y 4.7-inch, two 2-pounders between the funnels, both sets of
#     triple tubes, two throwers and two rails, no radar, no degaussing cable; Admiralty 507A dark grey, her pennant D78;
#   Destroyer_UK_1940 (year 1940, from 1940-05): as 1939, with the 12-pounder in place of the after tubes and the
#     degaussing cable; 507A, her pennant I78;
#   Destroyer_UK_1941 (year 1941, from 1941-06): Y gun landed for depth-charge stowage, four throwers, 20 mm guns in the
#     bridge wings, the Type 286 bedstead at her masthead, the director still at the back of her bridge; Western
#     Approaches;
#   Destroyer_UK_1942 (year 1942, from 1942-01): as 1941, with 20 mm in place of the 2-pounders between the funnels and
#     the Type 271 lantern in place of the director; Western Approaches;
#   Destroyer_UK (year 1943, from 1942-11): the Hedgehog in place of A gun, the Type 291 at her masthead; Western
#     Approaches, and the simplified Western Approaches from 1943-06 (`schemes`);
#   Destroyer_UK_1944 (year 1944, from 1944-06): as 1943, her forward tubes landed for a low platform with two more
#     20 mm; the Admiralty Standard Scheme.
VW_L = 95.1
# Her Western Approaches coat (our own pattern): white, with large angular panels of pale blue (B55) and pale
# sea-green breaking up her bow, her waist under the funnels and her quarter, stepping in height along her, the two
# sides unlike. Each panel is (its fore end, its after end, its top, paint), as the frigate's: an end is (x at the boot
# topping's top, how far it runs forward per metre up her side); a top is a row of her side's points
# (`WhalerHull.rows_z`: 0-9 up to the waist's sheer line, the first three close over her boot topping to carry the
# band the sea washes there, 10-14 up the forecastle's side; on her main deck 10-14 crowd under the deck's edge, so a
# top of 10 or more there is the whole side).
VW_PANELS = {
    PORT: [((44.6, 0.45), (40.6, -0.5), 13, "wa_blue"), ((40.6, -0.5), (33.0, 0.55), 8, "wa_blue"),
           ((26.0, -0.55), (17.5, 0.0), 14, "wa_green"), ((17.5, 0.0), (8.5, 0.6), 8, "wa_green"), ((8.5, 0.6), (1.6, -0.5), 5, "wa_green"),
           ((-12.0, -0.55), (-24.0, 0.5), 14, "wa_blue"), ((-24.0, 0.5), (-34.0, -0.5), 8, "wa_blue"), ((-34.0, -0.5), (-42.5, 0.45), 4, "wa_blue")],
    STBD: [((44.4, 0.5), (39.6, 0.0), 11, "wa_blue"), ((39.6, 0.0), (31.0, -0.55), 6, "wa_blue"),
           ((22.6, 0.6), (13.0, -0.5), 14, "wa_green"), ((13.0, -0.5), (3.6, 0.0), 7, "wa_green"),
           ((-6.0, 0.6), (-19.0, -0.6), 14, "wa_blue"), ((-19.0, -0.6), (-30.0, 0.5), 6, "wa_blue"), ((-30.0, 0.5), (-38.5, -0.45), 9, "wa_blue"),
           ((-38.5, -0.45), (-44.0, 0.4), 4, "wa_blue")],
}
# Her paints by coat. Her side's faces name the Western Approaches panel they lie in ("hull", "wa_blue", "wa_green") and,
# between F(0.14) and F(0.85), a suffix for the later panels: `_q` under a row about 0.8 m below the deck's edge (the
# simplified scheme's B55 panel and the Admiralty Standard's B20 panel both lie there), `_p` above it (the B20 panel
# only, which runs up to the deck's edge). So her file's `schemes` change only colours.
VW_WA = {"hull": "ECEEEA", "upper": "ECEEEA", "wa_blue": "8EAABE", "wa_green": "9FC2AD", "upper_b": "8EAABE", "upper_g": "9FC2AD",
         "hull_p": "ECEEEA", "wa_blue_p": "8EAABE", "wa_green_p": "9FC2AD", "hull_q": "ECEEEA", "wa_blue_q": "8EAABE", "wa_green_q": "9FC2AD",
         "deck": "4E555A", "boot": "1E1E1E", "antifoul": "7A2E26", "lino": "6B4A3A", "pennant": "1E1E1E", "float": "E0E0DA"}
VW_WA_SIMPLE = dict(VW_WA, **{"wa_blue": "ECEEEA", "wa_green": "ECEEEA", "upper_b": "ECEEEA", "upper_g": "ECEEEA",
                              "wa_blue_p": "ECEEEA", "wa_green_p": "ECEEEA", "hull_q": "8EAABE", "wa_blue_q": "8EAABE", "wa_green_q": "8EAABE"})
VW_STANDARD = dict(VW_WA, **{k_: "A2A8A6" for k_ in ("hull", "upper", "wa_blue", "wa_green", "upper_b", "upper_g", "float")},
                   **{k_: "3C5873" for k_ in ("hull_p", "wa_blue_p", "wa_green_p", "hull_q", "wa_blue_q", "wa_green_q")}, deck="3F4A55")
VW_507A = dict(VW_WA, **{k_: "4E555A" for k_ in ("hull", "upper", "wa_blue", "wa_green", "upper_b", "upper_g", "hull_p", "wa_blue_p",
                                                 "wa_green_p", "hull_q", "wa_blue_q", "wa_green_q", "float")},
               deck="3F4549", pennant="E6E6E2")
# her pennant: the flag superior (D to 1940-05, I after) and her number, in block letters on both bows and smaller on
# both quarters (each fit's file one pennant: D78 in 1939's, I78 after). A block letter's strokes in a box 0.62 wide
# and 1 high (the frigate's figures, and two letters more)
VW_PENNANT = {1939: "D78"}
VW_GLYPHS = {"I": [[(0.31, 0.0), (0.31, 1.0)]],
             "D": [[(0.0, 0.0), (0.0, 1.0), (0.36, 1.0), (0.54, 0.88), (0.62, 0.64), (0.62, 0.36), (0.54, 0.12), (0.36, 0.0), (0.0, 0.0)]]}


def vw_funnel(yard, fx, z, high, long, wide, name, coat, soot_reach=1.5, marks=None):
    """One of her two funnels: an upright oval (no rake, no cap: a thin lip at its top), sooted down from its top in
    uneven tongues and further down its after side, two seams round it and the butts of its plates staggered between
    them, a row of rivets beside each, a steam pipe up its after face, a grating over its mouth, a coaming at its
    foot, a faint rust run or two from its ladders' clamps. `coat(mid, n)` paints its wall (her Western Approaches
    patches); `marks(point, wear, soot)` records what a run carries (the ship's weather reads it)."""
    import escorts as E
    m = yard.on(fx)
    fine = m.fine
    n = 28 if fine else 12
    ts = (0.0, 0.2, 0.38, 0.55, 0.68, 0.78, 0.86, 0.92, 0.96, 1.0) if fine else (0.0, 0.5, 1.0)

    def ring(t, k=1.0, dz=0.0):
        return [Vector((fx + math.cos(2 * math.pi * i / n) * long * 0.5 * k, math.sin(2 * math.pi * i / n) * wide * 0.5 * k, z + high * t + dz)) for i in range(n)]
    rings = [ring(t) for t in ts]
    first = len(m.verts)
    m.skin(rings, coat, (False, False))
    from mathutils import noise

    def fsoot(q):
        """Her soot at a point of the funnel's wall: the top metre and a half, 1.5-2 m further down aft, in uneven
        tongues (about a metre either way)."""
        aft = min(max(0.5 - (q.x - fx) / long, 0.0), 1.0)
        nz_ = 0.65 * noise.noise(Vector((q.x * 0.9, q.y * 0.9, 4.2 + fx))) + 0.4 * noise.noise(Vector((q.x * 2.3, q.y * 2.3, 7.7 + fx)))
        reach = max(0.6, soot_reach + 1.75 * aft ** 1.2 + 1.1 * nz_) / high
        t = (q.z - z) / high
        return 0.98 * min(1.0, max(0.0, (t - (1.0 - reach)) / reach)) ** 0.45
    for i, t in enumerate(ts):                                   # her soot
        for j, q in enumerate(rings[i]):
            m.vsoot[first + i * n + j] = fsoot(q)
    top = rings[-1]
    lip = [ring(1.0, 1.06), ring(1.0, 1.06, 0.08), ring(1.0, 1.0, 0.1)]
    first = len(m.verts)
    m.skin([top] + lip, "upper", (False, False))
    for j in range(len(m.verts) - first):
        m.vsoot[first + j] = 0.97
    mouth = ring(1.0, 0.9, 0.1)
    m.add(lip[-1] + mouth, [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)], "black", False, lambda q: Z)
    low = ring(1.0, 0.9, -1.4)
    m.skin([low, mouth], "black", (True, False), inside=True, cap_paint="black")
    m.skin([ring(0.0, 1.12, -0.02), ring(0.0, 1.12, 0.22), ring(0.0, 1.0, 0.25)], "upper", (False, False))     # the coaming at its foot
    if fine:
        seam_in = {"upper_g": "fseam_g", "upper_b": "fseam_b"}
        v_seam = len(m.verts)
        nrm = [Vector((math.cos(2 * math.pi * i / n) / long, math.sin(2 * math.pi * i / n) / wide, 0.0)).normalized() for i in range(n)]

        def at_a(a_, t, k=1.004):
            return Vector((fx + math.cos(a_) * long * 0.5 * k, math.sin(a_) * wide * 0.5 * k, z + high * t))

        def n_a(a_):
            return Vector((math.cos(a_) / long, math.sin(a_) / wide, 0.0)).normalized()

        def rivet_(q, nq, paint_):
            m.lathe(q, nq, [(0.0, 0.017), (0.006, 0.017), (0.012, 0.007)], paint_, 5)
        for t in (0.3, 0.62):                                    # the seams round it, each darker than the patch it crosses, rivets above
            pts = ring(t, 1.004)
            segs = [seam_in.get(coat((pts[i] + pts[(i + 1) % n]) * 0.5, nrm[i]), "fseam") for i in range(n)]
            k0 = 0
            while k0 < n:
                k1 = k0
                while k1 + 1 < n and segs[k1 + 1] == segs[k0]:
                    k1 += 1
                idx = list(range(k0, k1 + 2))
                m.strip([pts[i % n] for i in idx], [nrm[i % n] for i in idx], 0.016, segs[k0], 0.006)
                k0 = k1 + 1
            per = math.pi * (long + wide) * 0.5
            nr = int(per / 0.16)
            for k in range(nr):
                a_ = 2 * math.pi * (k + 0.5) / nr
                q = at_a(a_, t, 1.0) + Z * 0.05
                rivet_(q + n_a(a_) * 0.004, n_a(a_), seam_in.get(coat(q, n_a(a_)), "fseam"))
        for b_, (t0, t1) in enumerate(((0.03, 0.3), (0.3, 0.62), (0.62, 0.97))):     # the butts of its plates, staggered band by band
            for k in range(3):
                a_ = 2 * math.pi * (k / 3.0 + 0.17 * b_ + 0.05)
                zs_ = [t0 + 0.012 + (t1 - t0 - 0.024) * i / 6.0 for i in range(7)]
                pts = [at_a(a_, t) for t in zs_]
                paint_ = seam_in.get(coat(pts[3], n_a(a_)), "fseam")
                m.strip(pts, [n_a(a_)] * len(pts), 0.014, paint_, 0.006)
                for i in range(int((t1 - t0) * high / 0.16)):
                    t = t0 + 0.04 + (i + 0.5) * 0.16 / high
                    if t < t1 - 0.03:
                        rivet_(at_a(a_ + 0.05 / (long * 0.5), t, 1.0) + n_a(a_) * 0.004, n_a(a_), paint_)
        for i in range(v_seam, len(m.verts)):                    # (sooted as the wall under them)
            m.vsoot[i] = fsoot(m.verts[i])
        r = 0.09 if wide < 2.0 else 0.12                         # the steam pipe up its after face, a little over its top
        px = fx - long * 0.5 - r - 0.08
        base, head = Vector((px, 0.0, z)), Vector((px, 0.0, z + high + 0.45))
        m.rod(base, head, r, "upper", sides=8)
        m.lathe(head - Z * 0.02, Z, [(0.0, r), (0.08, r * 1.5), (0.22, r * 1.5)], "black", 8)
        for share in (0.25, 0.5, 0.75):
            q = base.lerp(head, share * high / (high + 0.45))
            m.box(q + X * (r + 0.06), (r + 0.14, r * 2.4, 0.06), "upper")
        for j in range(-2, 3):                                   # a grating over the mouth
            span_ = wide * 0.82 * math.sqrt(max(0.05, 1.0 - (j * 0.3) ** 2))
            m.box((fx + j * long * 0.15, 0, z + high + 0.07), (0.07, span_, 0.05), "steel")
        for hand in (PORT, STBD):                                # a ladder up its side to the lip
            E_ = sys.modules[__name__]
            E_.ladder(m, Vector((fx + long * 0.12, hand * wide * 0.5 * math.sqrt(1.0 - 0.24 ** 2), z + 0.25)), z + high - 0.1,
                      (0.24 * wide / long, hand, 0), wide=0.34, off=0.12)
        if marks:
            # a faint rust run from a clamp of the ladder, beside it: on one side of each funnel, below its soot
            hand = PORT if (int(fx * 10) % 2) else STBD
            a0 = hand * math.acos(0.24) + hand * 0.2
            t_top = 0.44 + 0.06 * math.sin(fx)
            v_run = len(m.verts)
            n_ = 9
            span_ = 1.1 + 0.3 * math.cos(fx)
            rows_ = []
            for k in range(n_):
                d = span_ * k / (n_ - 1)
                w = 0.06 * (0.5 + 0.5 * smooth(d / (0.3 * span_))) * (1.0 - 0.35 * d / span_)
                da = 0.02 * math.sin(d * 4.0 + fx) * smooth(d / 0.25) / (long * 0.5)
                rows_.append([at_a(a0 + da + o * w / (long * 0.5), t_top - d / high, 1.0) for o in (-1.0, -0.72, -0.38, 0.0, 0.38, 0.72, 1.0)])
            paint_ = coat(rows_[2][3], n_a(a0))
            got = m.bands([[r_[j] for r_ in rows_] for j in range(7)], [n_a(a0)] * n_, paint_, 0.01)
            for k in range(n_):
                d = span_ * k / (n_ - 1)
                s_ = smooth(d / min(0.35, 0.3 * span_)) * (1.0 - d / span_) ** 0.7
                for j, sh_ in enumerate((0.0, 0.45, 0.85, 1.0, 0.85, 0.45, 0.0)):
                    marks(got[j][k], s_ * sh_)
            for i in range(v_run, len(m.verts)):
                m.vsoot[i] = fsoot(m.verts[i])
    m.socket(name, (fx, 0, z + high + 0.4), (-0.25, 0, 1), yard.half(fx), "the funnel's mouth: her smoke rises here, more when she works up speed")
    yard.soot_at.append((fx, 0, z + high, long))
    del E


def vw_gun(m, yard, gx, zt, letter, aft, fine, mains, stains, dark, part0=None):
    """A BL 4.7-inch Mk I gun of 45 calibres on its CP VI single mounting, trained ahead (`aft`: astern), standing on the
    platform at height zt: a bolted pedestal and training ring, the carriage and the cradle's cheeks, the open-backed
    shield (2.6 m across, 2.0 m high, its front sloped back, wings 1.6 m deep falling away aft, a short roof over its
    front, a rolled lip along its open edges, bolts along its joints and round the slot, a hinged shutter over each sight
    port), and the gun with 5.4 m of its barrel beyond the shield. It lifts to 30 degrees only: no anti-aircraft fire."""
    import escorts as E
    from mathutils import Matrix
    rot = Matrix.Rotation(math.radians(180.0 if aft else 0.0), 3, "Z")
    o = Vector((gx, 0.0, zt))
    _key = E._key

    def W(p):
        return o + rot @ Vector(p)
    lx, ly = rot @ X, rot @ Y
    yaw0 = 180.0 if aft else 0.0
    part0 = part0 or yard.half(gx)
    m.use(part0)
    m.lathe(o, Z, [(0.0, 0.72), (0.05, 0.72), (0.08, 0.6), (0.14, 0.55)], "upper", 32 if fine else 8)          # the pedestal's foot
    if fine:
        for k in range(12):
            a_ = 2 * math.pi * (k + 0.5) / 12
            q = o + Vector((math.cos(a_) * 0.66, math.sin(a_) * 0.66, 0.05))
            m.lathe(q, Z, [(0.0, 0.028), (0.014, 0.028), (0.028, 0.013)], "upper", 6)
    tn = m.part(f"turret.{letter}", part0, tuple(o), axis=(0, 0, -1), limits=[-150, 150], kind="turn",
                note="a 4.7-inch gun's mounting: trains; plus turns it clockwise seen from above, so its bearing is its rest bearing plus the turn "
                     f"(0 ahead, 90 to starboard, 180 astern); rest bearing {int(yaw0)}; about 10 degrees a second; "
                     + ("the bridge and the funnels mask it astern" if not aft else "the funnels and the bridge mask it ahead"))
    m.parts[m.part_at[tn]].rest, m.parts[m.part_at[tn]].rate = yaw0, 10.0
    m.use(tn)
    m.lathe(o + Z * 0.14, Z, [(0.0, 0.55), (0.03, 0.58), (0.1, 0.58), (0.14, 0.42), (0.68, 0.32), (0.74, 0.36)], "upper", 32 if fine else 8)   # the pedestal and its training ring
    if fine:
        E.eased_box(m, W((0.05, 0.0, 0.95)), lx, Z, (1.0, 0.84, 0.2), "upper", r=0.03, bevel=0.02)                   # the carriage
        for s in (-1, 1):
            E.eased_box(m, W((0.12, s * 0.33, 1.14)), lx, Z, (1.1, 0.08, 0.52), "upper", r=0.015, bevel=0.012)      # the cradle's cheeks
            m.lathe(W((0.36, s * 0.37, 1.16)), ly * s, [(0.0, 0.1), (0.05, 0.1), (0.06, 0.08)], "upper", 16)        # their trunnion bosses
    else:
        m.box(W((0.05, 0, 0.95)), (1.0, 0.84, 0.2), "upper", yaw=yaw0)
        for s in (-1, 1):
            m.box(W((0.12, s * 0.33, 1.14)), (1.1, 0.08, 0.52), "upper", yaw=yaw0)
    FX, ST, SC, HW, B_ = 0.95, 2.3, 2.15, 1.3, -0.65            # (the front's foot, the shield's top over the platform, where its chamfer begins, half its breadth, its wings' after edge)

    def front(y, zr):
        return W((FX - (zr - 0.3) / 2.0 * 0.3, y, zr))
    SW, S0, S1 = 0.2, 0.7, 1.72                                 # (the slot: half its width, its foot, its head)
    nf = rot @ Vector((1.0, 0.0, 0.3 / 2.0)).normalized()
    TH = 0.05

    def chamfer(y):
        return front(y, ST) - lx * 0.18
    for y0, y1, z0, z1 in ((SW, HW, 0.3, SC), (-HW, -SW, 0.3, SC), (-SW, SW, 0.3, S0), (-SW, SW, S1, SC)):
        E.plate(m, [front(y0, z0), front(y1, z0), front(y1, z1), front(y0, z1)], TH, "upper")
    E.plate(m, [front(HW, SC), front(-HW, SC), chamfer(-HW), chamfer(HW)], TH, "upper")
    for s in (-1, 1):
        E.plate(m, [front(s * HW, 0.3), front(s * HW, SC), chamfer(s * HW), W((0.1, s * HW, ST)), W((B_, s * HW, 1.55)), W((B_, s * HW, 0.3))], TH, "upper")
    E.plate(m, [chamfer(HW), chamfer(-HW), W((0.1, -HW, ST)), W((0.1, HW, ST))], TH, "upper")
    if fine:
        lip = []
        for s in (-1, 1):                                       # the rolled lip along the open edges
            back = [W((B_, s * (HW + 0.02), 0.3)), W((B_, s * (HW + 0.02), 1.55)), W((0.1, s * (HW + 0.02), ST))]
            for a, b in zip(back, back[1:]):
                m.rod(a, b, 0.032, "upper", sides=12)
            m.ball(back[1], 0.032, "upper", 12, 6)
            lip.append((s, back))
        m.rod(W((0.1, HW + 0.02, ST + 0.005)), W((0.1, -HW - 0.02, ST + 0.005)), 0.032, "upper", sides=12)
        for s in (-1, 1):
            m.ball(W((0.1, s * (HW + 0.02), ST + 0.005)), 0.032, "upper", 12, 6)
        out = nf * (TH * 0.5 + 0.02)                            # the slot's frame, proud of the front, and its dark lining
        for a, b in ((front(-SW - 0.04, S0 - 0.04), front(SW + 0.04, S0 - 0.04)), (front(SW + 0.04, S1 + 0.04), front(-SW - 0.04, S1 + 0.04)),
                     (front(SW + 0.04, S0 - 0.04), front(SW + 0.04, S1 + 0.04)), (front(-SW - 0.04, S1 + 0.04), front(-SW - 0.04, S0 - 0.04))):
            m.rod(a + out, b + out, 0.035, "upper", sides=4, smooth=False)
        for a, b in ((front(-SW, S0), front(SW, S0)), (front(SW, S0), front(SW, S1)), (front(SW, S1), front(-SW, S1)), (front(-SW, S1), front(-SW, S0))):
            E.plate(m, [a + nf * 0.03, b + nf * 0.03, b - nf * 0.16, a - nf * 0.16], 0.01, "black")

        def bolt(p, way):
            m.lathe(p, way, [(0.0, 0.026), (0.013, 0.026), (0.024, 0.012)], "upper", 6)
        for s in (-1, 1):                                       # bolts along the joint of the front and each side
            zr = 0.42
            while zr < SC - 0.05:
                bolt(front(s * HW, zr) - lx * 0.06 + ly * s * TH * 0.5, ly * s)
                zr += 0.17
        for zr in (S0 - 0.13, S1 + 0.13):                       # and round the slot
            for k in range(-2, 3):
                bolt(front(k * 0.13, zr) + nf * TH * 0.5, nf)
        for s in (-1, 1):
            zr = S0
            while zr < S1 + 0.01:
                bolt(front(s * (SW + 0.13), zr) + nf * TH * 0.5, nf)
                zr += 0.17
        for s in (-1, 1):                                       # the layer's (left) and trainer's (right) sight ports, shutters, telescopes, handwheels
            m.box(front(s * 0.72, 1.36) + nf * 0.03, (0.05, 0.22, 0.14), "black", yaw=yaw0)
            hinge = front(s * 0.72, 1.47) + nf * 0.04
            m.rod(hinge - ly * 0.14, hinge + ly * 0.14, 0.015, "upper", sides=6)
            lid = (nf * math.cos(math.radians(55.0)) + Z * math.sin(math.radians(55.0))).normalized()
            E.plate(m, [hinge - ly * 0.14, hinge + ly * 0.14, hinge + ly * 0.14 + lid * 0.22, hinge - ly * 0.14 + lid * 0.22], 0.02, "upper")
            m.rod(W((0.05, s * 0.72, 1.32)), front(s * 0.72, 1.36) - lx * 0.02, 0.05, "steel", sides=12)
            w_ = W((-0.2, s * 0.55, 1.05))
            m.rod(w_, w_ + ly * s * 0.14, 0.022, "steel", sides=6)
            m.lathe(w_ + ly * s * 0.14, ly * s, [(0.0, 0.19), (0.025, 0.19)], "steel", 20)
            m.box(front(s * 0.9, 1.25) - lx * 0.08, (0.08, 0.05, 1.7), "upper", yaw=yaw0, pitch=8.5 * (-1 if aft else 1))    # stiffeners inside its front
            seat = W((-0.55, s * 0.6, 0.62))                    # the layer's and trainer's seats on brackets
            m.rod(W((-0.25, s * 0.42, 0.95)), seat - Z * 0.02, 0.025, "upper", sides=8)
            m.lathe(seat - Z * 0.02, Z, [(0.0, 0.05), (0.02, 0.15), (0.05, 0.165), (0.07, 0.16)], "upper", 16)
        m.box(W((-0.45, 0.85, 0.6)), (0.42, 0.38, 0.55), "upper", yaw=yaw0)                                              # the fuze-setting tray
        # soot round the slot, on the front's face: a frame of ribbon, darkest at the slot
        ring = []
        for wd, ht in ((SW + 0.1, 0.1), (SW + 0.26, 0.24), (SW + 0.46, 0.4)):
            loop = [(-wd, S0 - ht), (0.0, S0 - ht), (wd, S0 - ht), (wd, (S0 + S1) * 0.5), (wd, S1 + ht), (0.0, S1 + ht), (-wd, S1 + ht), (-wd, (S0 + S1) * 0.5), (-wd, S0 - ht)]
            ring.append([front(y_, z_) + nf * TH * 0.5 for y_, z_ in loop])
        got = m.bands(ring, [nf] * len(ring[0]), "upper", 0.012)
        for row, val in zip(got, (0.42, 0.18, 0.0)):
            for v in row:
                dark[_key(v)] = val
        # rust along the open edges and the foot of the side plates, on their outer faces
        for s, back in lip:
            edge = [W((B_ + 0.02, s * (HW + TH * 0.5), 0.32)), W((B_ + 0.05, s * (HW + TH * 0.5), 1.52)), W((0.07, s * (HW + TH * 0.5), ST - 0.03))]
            lines_ = [edge, [p + lx * 0.07 - Z * 0.03 for p in edge], [p + lx * 0.18 - Z * 0.08 for p in edge]]
            got = m.bands(lines_, [ly * s] * len(edge), "upper", 0.012)
            for row, (wv, dv) in zip(got, ((0.55, 0.15), (0.22, 0.05), (0.0, 0.0))):
                for v in row:
                    stains[_key(v)], dark[_key(v)] = wv, dv
            foot = [W((x_, s * (HW + TH * 0.5), 0.33)) for x_ in (B_ + 0.02, -0.15, 0.35, 0.85)]
            lines_ = [foot, [p + Z * 0.06 for p in foot], [p + Z * 0.18 for p in foot]]
            got = m.bands(lines_, [ly * s] * len(foot), "upper", 0.012)
            for row, (wv, dv) in zip(got, ((0.5, 0.12), (0.2, 0.04), (0.0, 0.0))):
                for v in row:
                    stains[_key(v)], dark[_key(v)] = wv, dv
    # the gun: 45 calibres, 5.4 m of it beyond the shield; the breech ring, a plain chase, its cradle, recoil cylinder
    # and run-out spring case
    piv = W((0.38, 0.0, 1.16))
    gn = m.part(f"turret.{letter}.gun.1", tn, tuple(piv), axis=tuple(-ly), limits=[-10, 30], slide=tuple(-lx), slide_limits=[0.0, 0.55], kind="turn",
                note="a gun: plus lifts the muzzle (-10 to 30 degrees: a low-angle gun, it cannot fire at aircraft); slides back along its own length when it fires")
    m.use(gn)
    e = math.radians(3.0)
    ax = (lx * math.cos(e) + Z * math.sin(e)).normalized()
    m.lathe(piv - ax * 0.5, ax, [(0.0, 0.19), (0.42, 0.19), (0.47, 0.15), (1.4, 0.13), (5.8, 0.098), (5.86, 0.104), (5.95, 0.104)], "upper", 24 if fine else 6, caps=(True, False))
    tip = piv + ax * 5.45
    m.disc(tip, ax, 0.104, "upper", 24 if fine else 6)
    m.disc(tip + ax * 0.005, ax, 0.062, "black", 20 if fine else 6)
    upg = ax.cross(ly).normalized()
    if upg.z < 0:
        upg = -upg
    m.rod(piv - ax * 0.55 - upg * 0.26, piv + ax * 1.45 - upg * 0.26, 0.105, "upper", sides=20 if fine else 5)          # the recoil cylinder under it
    m.box(piv - ax * 0.55, (0.32, 0.42, 0.42), "steel", yaw=yaw0, pitch=3.0 if not aft else -3.0)                      # the breech block
    if fine:
        m.rod(piv - ax * 0.45 + upg * 0.23, piv + ax * 1.15 + upg * 0.23, 0.068, "upper", sides=16)                     # the run-out spring case over it
        m.box(piv - ax * 1.0 - upg * 0.06, (0.62, 0.28, 0.06), "steel", yaw=yaw0, pitch=3.0 if not aft else -3.0)        # the loading tray
        m.lathe(piv - ax * 0.7 - ly * 0.12, -ly, [(0.0, 0.07), (0.06, 0.07)], "steel", 10)                              # the firing lever's boss
    m.socket(f"muzzle.turret.{letter}.1", tip, ax, gn, "flash, smoke and the shell leave here")
    mains.append((tn, [gn], gx, aft))
    m.use(part0)
    del E
    return tn


def vw_destroyer(fine=True, year=1943):
    """A V&W destroyer in her convoy-escort fit (see the notes above `VW_L`). `year`: 1939, 1940, 1941, 1942, 1943 or 1944,
    her fit."""
    import escorts as E
    import merchants as MER
    from mathutils import Matrix, noise
    S = sys.modules[__name__]
    _dark, _key, plate, eased_box, charge, carley = E._dark, E._key, E.plate, E.eased_box, E.charge, E.carley
    bitts, mushroom, cowl_vent, wall_scuttle, inclined_ladder = E.bitts, E.mushroom, E.cowl_vent, E.wall_scuttle, E.inclined_ladder
    uk = True
    hedgehog = year >= 1943                                  # (A gun landed for the Hedgehog from 1942-11)
    gun_y = year <= 1940                                     # (Y gun landed for depth-charge stowage in 1941)
    grey = year <= 1940
    coat0 = VW_507A if grey else VW_STANDARD if year >= 1944 else VW_WA
    # (the coats her file shows, and so the tone her weather is laid for: on her dark greys and her B20 a weep is
    #  darkening with little rust, on her white and light greys a brown run; README, "Destroyer_UK")
    COATS_ = [VW_507A] if grey else [VW_STANDARD] if year >= 1944 else [VW_WA, VW_WA_SIMPLE] if year == 1943 else [VW_WA]
    TONE = "dark" if grey else "std" if year >= 1944 else "white"
    paints = livery("UK", "destroyer")
    paints.update(coat0)
    paints.update({"charge": "2E3236", "gear": "4A4F52", "bright": "9EA19C", "chain": "2B2826", "anchor": "2C2725",
                   "grabline": "4A463C", "steel": "3A3D40", "glass.lantern": "5F7368", "mat": "8C8670", "spigot": "3A3A3A",
                   "canvas": "6B6A5E", "dodger": "B4AE98"})          # (the canvas dodger on her bridge's rails: a weathered pale canvas)
    paints["roof"], paints["door"], paints["deck_seam"] = _dark(paints["upper"], 0.8), _dark(paints["upper"], 0.82), _dark(paints["deck"], 0.8)
    SEAM_OF = {"hull": "seam", "wa_blue": "seam_b", "wa_green": "seam_g", "hull_p": "seam_p", "wa_blue_p": "seam_bp", "wa_green_p": "seam_gp",
               "hull_q": "seam_q", "wa_blue_q": "seam_bq", "wa_green_q": "seam_gq"}

    def seams_for(coat):
        """Her scribed seams, a tenth darker than the plate they lie on (faint on the white, or she reads like a blueprint)."""
        got_ = {s_: _dark(coat[k_], 0.9 if k_ in ("hull", "wa_blue", "wa_green") or coat[k_] in ("ECEEEA", "8EAABE", "9FC2AD") else 0.84)
                for k_, s_ in SEAM_OF.items()}
        for k_, s_ in (("upper", "fseam"), ("upper_b", "fseam_b"), ("upper_g", "fseam_g")):   # (her funnels' seams: darker)
            got_[s_] = _dark(coat[k_], 0.8)
        return got_
    paints.update(seams_for(paints))
    name = "Destroyer_UK" if year == 1943 else f"Destroyer_UK_{year}"
    title = "Destroyer, British layout (our own model)" if year == 1943 else f"Destroyer, British layout, {year} fit (our own model)"
    m = Model(name, title, "ship", paints, fine)
    L = VW_L

    def F(f):                                                # (a place along her as a share of her length from the stem head)
        return (0.5 - f) * L
    # her lines: 95.1 m by 9.0, the forecastle deck 5.6 m over the waterline at the stem head, 5.1 at A gun and 4.9 at
    # its break (f 0.28), the main deck 2.9 amidships and 2.6 at the stern; a nearly upright stem (1.2 m of rake from
    # the forefoot to the stem head, with the forefoot cut back), a fine entry (`fine`, `full`), flare forward, a
    # rounded counter overhanging 1.6 m, and a twin-screw run
    lines = dict(L=L, B=9.0, D=2.9, T=3.3, step_at=F(0.28), step=2.0, sheer=0.62, sheer_aft=-0.3, rake=1.2, counter=1.6, flare=0.55,
                 fine=2.8, full=0.55, bilge=3.0, wl_fore=0.6)
    shape_kw = dict(sheer_pow=4.5, trim=0.04, forefoot=0.35, boot_top=0.52, lower=(0.04, 0.085, 0.14, 0.2, 0.28, 0.42, 0.56, 0.68, 0.84, 1.0),
                    upper=(0.2, 0.4, 0.6, 0.8, 1.0), blend=8.0)
    hull_kw = dict(stem_pow=1.0, rise=0.55, aft_pow=3.5, aft_full=0.45)
    h = E.FrigateHull(**lines, **hull_kw, **dict(shape_kw, **({} if fine else {"lower": (0.5, 1.0), "upper": (0.5, 1.0)})))
    hp = h if fine else E.FrigateHull(**lines, **hull_kw, **shape_kw)     # (her panels' tops are rows of the fine hull's side)
    ZB = h.boot_top
    BX = 1.0                                                 # (her back breaks abaft her after funnel, between boiler and engine rooms)
    SB = h.step_at                                           # (the break of her forecastle)
    yard = Yard(m, h, break_x=BX)
    yard.soot_at, yard.rust_at = [], []
    FRAMES = 176 if fine else 48
    f0 = len(m.faces)
    yard.hull("deck", frames=FRAMES)
    f1 = len(m.faces)
    boot_i, hull_i0 = m.paint_at["boot"], m.paint_at["hull"]
    for i in range(f0, f1):                                  # (her close rows over the boot topping are her side's, not it)
        if m.fpaint[i] == boot_i and min(m.verts[j].z for j in m.faces[i]) > ZB - 0.005:
            m.fpaint[i] = hull_i0
    us = E.hull_frames(h, FRAMES, BX)
    TOP = len(hp.rows_z(0.0)) - 1                            # (the row at the deck's edge)
    P0, P1 = F(0.13), F(0.85)                                # (the later coats' hull panel: its squared ends, the fore one abaft her pennant)
    panels = VW_PANELS
    ends = {}                     # (each panel end: its x, its slope, and the rows between which it is an edge: None, her boot topping)
    for hand in (PORT, STBD):
        by_end = {}
        for e0, e1, k, paint_ in panels[hand]:
            for e in (e0, e1):
                by_end.setdefault(e, []).append((k, paint_))
        ends[hand] = []
        for e, sides_ in by_end.items():
            ks = [k for k, _ in sides_]
            same = len(sides_) == 2 and sides_[0][1] == sides_[1][1]
            ends[hand].append((e[0], e[1], min(ks) if same else None, max(ks)))
        ends[hand] += [(P0, 0.0, None, TOP), (P1, 0.0, None, TOP)]
    def deck(x):
        return yard.deck(x)

    def zdeck(u):
        return h.deck_z(h.frame_x(u) + h.lean(u))

    def uw(x, z, hand=PORT):
        """The frame and the share of her freeboard of a place on her side."""
        u = h.u_of(x)
        for _ in range(6):
            w = min(max(z / max(zdeck(u), 0.1), 0.0), 1.0)
            u = min(max(u + (x - h.point(u, w, hand).x) / h.Lwl * 2.0, -1.0), 1.0)
        return u, min(max(z / max(zdeck(u), 0.1), 0.0), 1.0)

    def qrow(u):
        """The row of her side nearest 0.8 m under the deck's edge at frame u: the top of the simplified Western Approaches
        panel, and where her `_q` faces end and her `_p` faces begin."""
        rows = hp.rows_z(u)
        target = zdeck(u) - 0.8
        return min(rows, key=lambda r_: abs(r_ - target))

    def panel(u, z, hand, x=None):
        """The paint of her side at frame u, so high (x: the place's own x, if known): the Western Approaches panel's
        (or her white's), with `_p` where the Admiralty Standard panel lies too."""
        if not uk or z <= ZB:
            return "hull"
        if x is None:
            x = h.point(u, min(max(z / max(zdeck(u), 0.1), 0.0), 1.0), hand).x
        dz, rows = z - ZB, hp.rows_z(u)
        got = "hull"
        for (x0, s0), (x1, s1), k, paint in panels[hand]:
            if x1 + s1 * dz <= x < x0 + s0 * dz and z < rows[k]:
                got = paint
                break
        if P1 <= x < P0:
            return got + ("_q" if z < qrow(u) - 1e-4 else "_p")
        return got

    def panel_at(x, z, hand):
        return panel(uw(x, z, hand)[0], z, hand, x)
    seam_of = SEAM_OF

    # ---- her coat: her side's faces cut along every panel's ends (a sloping line across her rows: whole faces would
    # lay it as a stair), then each face painted as the panel it lies in
    def cut_side(fids, d_of):
        """Cuts each face numbered in `fids` that crosses the line where d_of(point) is 0 into the piece on either
        side; a point made on an edge is shared by both faces along it. Returns the numbers of the new faces."""
        made, born = {}, []
        for i in fids:
            f = m.faces[i]
            ds = [d_of(m.verts[j]) for j in f]
            if min(ds) > -1e-6 or max(ds) < 1e-6:
                continue
            pos, neg = [], []
            for a in range(len(f)):
                ja, jb, da, db = f[a], f[(a + 1) % len(f)], ds[a], ds[(a + 1) % len(f)]
                if da >= -1e-6:
                    pos.append(ja)
                if da <= 1e-6:
                    neg.append(ja)
                if (da > 1e-6 and db < -1e-6) or (da < -1e-6 and db > 1e-6):
                    key_ = (min(ja, jb), max(ja, jb))
                    if key_ not in made:
                        made[key_] = len(m.verts)
                        m.verts.append(m.verts[ja].lerp(m.verts[jb], da / (da - db)))
                        m.vcoat.append(-1)
                        m.vblend.append(0.0)
                        m.vsoot.append(0.0)
                    pos.append(made[key_])
                    neg.append(made[key_])
            if len(pos) < 3 or len(neg) < 3:
                continue
            m.faces[i] = tuple(pos)
            m.faces.append(tuple(neg))
            for name_ in ("fpaint", "fpart", "fsmooth", "fcoat"):
                getattr(m, name_).append(getattr(m, name_)[i])
            born.append(len(m.faces) - 1)
        return born
    if uk:
        side_i = {m.paint_at[k_] for k_ in ("hull", "boot", "antifoul")}
        side = [i for i in range(f0, f1) if m.fpaint[i] in side_i and max(m.verts[j].z for j in m.faces[i]) > ZB - 0.01]
        for hand in (PORT, STBD):
            for ex, es, _, _ in ends[hand]:
                if ex in (P0, P1) and hand == STBD:
                    continue                                 # (the B20 panel's ends are cut once, on both sides)
                side += cut_side(side, lambda q, ex=ex, es=es: q.x - ex - es * (q.z - ZB))
        hull_i = m.paint_at["hull"]
        for i in side:
            if m.fpaint[i] != hull_i:
                continue
            vs = [m.verts[j] for j in m.faces[i]]
            mid = sum(vs, Vector()) / len(vs)
            if abs(mid.y) < 0.2:
                continue
            hand = PORT if mid.y > 0 else STBD
            p = panel_at(mid.x, mid.z, hand)
            if p != "hull":
                m.fpaint[i] = m.paint_at[p]
    # ---- what her side carries: rust weeps, dried salt, the darkening of a weep's core (see `streak`)
    stains, pale, dark = {}, {}, {}
    laid = {PORT: [], STBD: []}
    blocked = {PORT: [], STBD: []}                           # (what lies on her side that is no one weep: the fans from her hawse pipes)
    rng = random.Random(7811)
    # (where each ribbon on her side and on her houses' walls lies, and what it carries: her scribed seams and rivets
    #  stand a few millimetres proud of the skin and can show through a ribbon, so where one lies they take what it
    #  carries there, `foot_at`, and read as seams in the rust, not as pale scratches through it)
    lying_on = {}

    def note_foot(key_, grid, uv=None):
        """Records a ribbon's footprint: `grid` is its lines across, each a list of points along it, in (x, z) on a
        side (key ("side", hand)) or a wall (key ("wall", hand, y)), or in uv(point) (key ("drum",): round the X gun's
        drum, `drum_uv`); what it carries is read from stains, dark, pale."""
        cells = lying_on.setdefault(key_, {})
        for j in range(len(grid) - 1):
            for k in range(len(grid[j]) - 1):
                quad = (grid[j][k], grid[j + 1][k], grid[j + 1][k + 1], grid[j][k + 1])
                vals = [(stains.get(_key(q), 0.0), dark.get(_key(q), 0.0), pale.get(_key(q), 0.0)) for q in quad]
                for t in ((0, 1, 2), (0, 2, 3)):
                    tri = [uv(quad[i]) if uv else (quad[i].x, quad[i].z) for i in t]
                    if abs((tri[1][0] - tri[0][0]) * (tri[2][1] - tri[0][1]) - (tri[2][0] - tri[0][0]) * (tri[1][1] - tri[0][1])) < 1e-10:
                        continue
                    xs_, zs_ = [q[0] for q in tri], [q[1] for q in tri]
                    entry = (tri, [vals[i] for i in t], min(xs_), max(xs_), min(zs_), max(zs_))
                    for bx in range(int(math.floor(min(xs_) / 0.5)), int(math.floor(max(xs_) / 0.5)) + 1):
                        for bz in range(int(math.floor(min(zs_) / 0.5)), int(math.floor(max(zs_) / 0.5)) + 1):
                            cells.setdefault((bx, bz), []).append(entry)

    def foot_at(key_, x, z):
        """What the ribbons recorded under `key_` carry at (x, z): (wear, soot, salt), the most of any; None outside them."""
        cells = lying_on.get(key_)
        if not cells:
            return None
        best = None
        for tri, vals, x0, x1, z0, z1 in cells.get((int(math.floor(x / 0.5)), int(math.floor(z / 0.5))), ()):
            if not (x0 - 1e-4 <= x <= x1 + 1e-4 and z0 - 1e-4 <= z <= z1 + 1e-4):
                continue
            (ax, az), (bx, bz), (cx, cz) = tri
            d = (bx - ax) * (cz - az) - (cx - ax) * (bz - az)
            l1 = ((x - ax) * (cz - az) - (cx - ax) * (z - az)) / d
            l2 = ((bx - ax) * (z - az) - (x - ax) * (bz - az)) / d
            l0 = 1.0 - l1 - l2
            if min(l0, l1, l2) < -1e-4:
                continue
            got = tuple(l0 * vals[0][i] + l1 * vals[1][i] + l2 * vals[2][i] for i in range(3))
            best = got if best is None else tuple(max(a_, b_) for a_, b_ in zip(best, got))
        return best

    # (a weep, the review of 2026-11-25 (round 1: ruled brown bars, orange pinstripes on her B20, claw marks under her
    #  hawse), by the Escort_JAP's rules: seven points across, carrying 0, .45, .85, 1, .85, .45, 0 of its core's
    #  strength from edge to edge, so a broad core with soft shoulders; its head fading in over min(0.35 m, 0.3 of its
    #  length) and full width only after its first 30%; wandering 3-5 cm as it falls; each its own length, shoulders
    #  and foot. What it carries is set by the paint under it (`stain_of`): darkening with little rust on her dark
    #  greys and her B20, where rust reads orange; a brown core 30-45 levels under the paint on her white and light
    #  greys)
    O7 = (-1.0, -0.72, -0.38, 0.0, 0.38, 0.72, 1.0)
    B20_ = {"hull_p", "wa_blue_p", "wa_green_p", "hull_q", "wa_blue_q", "wa_green_q",
            "seam_p", "seam_bp", "seam_gp", "seam_q", "seam_bq", "seam_gq"}

    def key_of(paint_):
        """A paint's colours in every coat of this fit's file: two paints with one key look alike in all of them."""
        return tuple(c_.get(paint_, paint_) for c_ in COATS_)

    def dark_paint(paint_):
        """Whether a paint of her side is dark in this fit's coats (her 507A; her B20 panel in the Admiralty Standard)."""
        return TONE == "dark" or (TONE == "std" and paint_ in B20_)

    def band_core(dark_):
        """(wear, soot) at the heart of the band the sea washes over her boot topping: wet dark paint, 30-45 levels
        under her white, never red."""
        if dark_:
            return 0.05, 0.56
        return (0.14, 0.52) if TONE == "white" else (0.11, 0.5)

    def stain_of(paint_, s, kind="weep"):
        """(wear, soot) a weep of strength s (its core about 1) carries over a paint of her side."""
        if s <= 0.0:
            return 0.0, 0.0
        if kind == "band":
            w_, k_ = band_core(dark_paint(paint_))
            return w_ * s, k_ * s
        if dark_paint(paint_):                                   # (a core of rust 0.4 as its 1.6th power, darkened 0.46)
            return 0.23 * s, 0.46 * s
        return 0.62 * s, (0.08 if TONE == "white" else 0.11) * s  # (a core of rust 0.74 as its 1.6th power: brown, not grey)

    def streak(x_, z_top, hand, long, wide, rust=1.0, floor=None, slant=0.0, kind="weep", fan_foot=False, salt=0.0):
        """A weep down her side from z_top, `long` at most (to `floor`, or on into the band at her waterline), `wide` to
        either side once full. kind "rise": a tongue of the band licking up her side, widest and strongest at its
        foot, carrying the band's own darkness where the band has none. `fan_foot`: it spreads as it runs into the
        band. Where it crosses the top of a panel it is laid in two lengths, each in the paint under it; it never lies
        across a panel's end where this fit's coats show one, nor over another weep (`laid`) or a fan (`blocked`).
        Whether it was laid."""
        if not fine:
            return False
        low = ZB + 0.02 if floor is None else floor
        z_bot = max(z_top - long, low)
        span = z_top - z_bot
        if span < 0.25:
            return False
        rise = kind == "rise"
        runs_in = floor is None and z_top - long <= low + 1e-6
        r_ = random.Random(int(x_ * 997.0) + int(z_top * 131.0) + (5 if hand > 0 else 11))
        amp, lam, ph = r_.uniform(0.03, 0.05), r_.uniform(0.9, 1.7), r_.uniform(0.0, 6.28)
        sh0, sh1 = r_.uniform(0.38, 0.52), r_.uniform(0.78, 0.9)     # (its own shoulders)
        foot_share = r_.uniform(0.55, 0.85)                          # (how wide its foot is, as a share)
        head = min(0.35, 0.3 * span)
        scale = [1.0]

        def xc(z):
            d = z_top - z
            return x_ - slant * d + amp * math.sin(6.283 * d / lam + ph) * smooth(d / 0.3)

        def width(z):
            d = min(max(z_top - z, 0.0), span)
            if rise:
                return wide * scale[0] * (0.3 + 0.7 * (d / span) ** 0.8)
            grow = 0.45 + 0.55 * smooth(d / (0.3 * span))
            tail = 1.0 - (1.0 - foot_share) * max(0.0, (d - 0.3 * span) / (0.7 * span))
            spread = 1.0 + 0.9 * smooth((ZB + 0.5 - z) / 0.5) if fan_foot else 1.0
            return wide * scale[0] * grow * tail * spread

        def strength(z):
            d = min(max(z_top - z, 0.0), span)
            if rise:
                return (d / span) ** 0.8 * smooth(d / head) * (1.0 - band_at(xc(z), z, band_seed(hand)))
            fin = smooth(d / head)
            fout = max(0.0, 1.0 - (d / span) ** 1.8) ** 0.8
            return fin * ((0.55 + 0.45 * fout) if runs_in else fout)
        n_ = max(4, int(span / 0.11) + 1)
        zs = [z_top - span * k / (n_ - 1) for k in range(n_)]
        rows = h.rows_z(h.u_of(x_))
        zs = [z for z in zs if all(abs(z - r) > 0.03 for r in rows) or z in (z_top, z_bot)]
        zs = sorted(set(zs + [r for r in rows if z_bot + 0.03 < r < z_top - 0.03]), reverse=True)
        # (clear of the weeps already laid: made narrower, or left out)
        for fo, wo, zt, zb in laid[hand]:
            top, bot = min(z_top, zt), max(z_bot, zb)
            if top <= bot:
                continue
            for i in range(6):
                z = top + (bot - top) * i / 5.0
                room = abs(xc(z) - fo(z)) - wo - 0.04
                need = width(z)
                if room < need:
                    scale[0] *= max(room, 0.0) / max(need, 1e-6)
        if wide * scale[0] < (0.08 if not rise else 0.12):
            return False
        for zt, zb, edges in blocked[hand]:
            top, bot = min(z_top, zt), max(z_bot, zb)
            for i in range(6 if top > bot else 0):
                z = top + (bot - top) * i / 5.0
                lo_, hi_ = edges(z)
                if xc(z) + width(z) > lo_ - 0.06 and xc(z) - width(z) < hi_ + 0.06:
                    return False
        mids = [(a_ + b_) * 0.5 for a_, b_ in zip(zs, zs[1:])]
        kinds = [panel_at(xc(z), z, hand) for z in mids]
        if TONE != "dark":                                       # (a panel's end under it, where her coats show one)
            for z, k_ in zip(mids, kinds):
                for o in (-1.0, 1.0):
                    if key_of(panel_at(xc(z) + o * (width(z) + 0.08), z, hand)) != key_of(k_):
                        return False
        wmax = max(width(z) for z in zs)
        laid[hand].append((xc, wmax, z_top, z_bot))
        cols, nrm = [], []
        for z in zs:
            c, w = xc(z), width(z)
            cols.append([h.side(c + o * w, z, hand)[0] for o in O7])
            nrm.append(h.side(c, z, hand)[1])
        nz = len(zs)
        got = [[None] * nz for _ in range(7)]
        a = 0
        for k in range(1, nz):
            if k < nz - 1 and key_of(kinds[k]) == key_of(kinds[a]):
                continue
            seg = list(range(a, k + 1))
            run = yard.on(x_).bands([[cols[i][j] for i in seg] for j in range(7)], [nrm[i] for i in seg], kinds[a], 0.016 if not rise else 0.014)
            for j in range(7):
                for ii, i in enumerate(seg):
                    got[j][i] = run[j][ii]
            a = k
        shares = (0.0, sh0, sh1, 1.0, sh1, sh0, 0.0)
        for i, z in enumerate(zs):
            s = rust * strength(z)
            paint_ = kinds[min(i, nz - 2)]
            for j in range(7):
                w_, k_ = stain_of(paint_, s * shares[j], "band" if rise else "weep")
                stains[_key(got[j][i])], dark[_key(got[j][i])] = w_, k_
                if salt:
                    pale[_key(got[j][i])] = salt * strength(z) * shares[j]
        note_foot(("side", hand), got)
        return True

    def deck_at(x, y):
        """Her deck's height at a place on it, its camber and all (as `Yard.hull` lays it)."""
        e = h.point(uw(x, h.deck_z(x))[0], 1.0, PORT)
        half = max(e.y - 0.35, e.y * 0.5)
        t = min(abs(y) / half, 1.0)
        return e.z + 0.02 + 0.22 * (1.0 - t * t) * min(1.0, half / 4.0)

    half_cache = {}

    def half_near(x):
        """Her deck's half breadth near x (kept by the quarter metre: `half_at` is slow, and asked often)."""
        k_ = int(math.floor(x * 4.0))
        if k_ not in half_cache:
            half_cache[k_] = h.half_at((k_ + 0.5) / 4.0)
        return half_cache[k_]

    def deck_near(x, y):
        """Her deck's height at (x, y), near enough for grime: `deck_at`'s camber on `h.deck_z`, without its search."""
        half = max(half_near(x) - 0.35, 0.5)
        t = min(abs(y) / half, 1.0)
        return h.deck_z(x) + 0.02 + 0.22 * (1.0 - t * t) * min(1.0, half / 4.0)

    def in_part(part, fn, *a, **kw):
        """Builds a fitting with `fn` and gives all it made (faces and sockets) to `part`: a fitting she had from some
        month on (her file's `fits`)."""
        f0_, s0_ = len(m.faces), len(m.sockets)
        got_ = fn(*a, **kw)
        pi_ = m.part_at[part]
        for i_ in range(f0_, len(m.faces)):
            m.fpart[i_] = pi_
        for s_ in m.sockets[s0_:]:
            s_["part"] = pi_
        return got_
    feet = []                                                # (what stands on her decks: rust and dirt gather at its foot)

    # ---- her lighter weapons, made here (the frigate's and the corvette's are other marks) ----------------------
    def two_pounder(x, y, z, facing):
        """A single 2-pounder Mk II on its pedestal (the "pom-pom" of 1939-41): a squat pedestal, the cradle on its
        trunnions, the gun's box-like body with the belt box on its left, a fat water jacket round the first metre of
        its barrel and a flash cone at its muzzle, a small shield across its front, the layer's and trainer's sights
        and shoulder pieces behind; trained out on `facing` (plus to starboard) and a little lifted. Its muzzle is an
        `aa.N` socket."""
        m_ = yard.on(x)
        a = math.radians(facing)
        f = Vector((math.cos(a), -math.sin(a), 0.0))
        s = Vector((math.sin(a), math.cos(a), 0.0))
        el = math.radians(15.0)
        g = (f * math.cos(el) + Z * math.sin(el)).normalized()
        up = s.cross(g)
        if up.z < 0:
            up = -up
        o = Vector((x, y, z))
        m_.lathe(o, Z, [(0.0, 0.42), (0.05, 0.42), (0.1, 0.32), (0.18, 0.26), (0.72, 0.22), (0.78, 0.3), (0.86, 0.3)], "upper", 20 if fine else 6)
        if fine:
            for k in range(8):
                b_ = 2 * math.pi * (k + 0.5) / 8
                m_.lathe(o + Vector((math.cos(b_) * 0.37, math.sin(b_) * 0.37, 0.05)), Z, [(0.0, 0.025), (0.012, 0.025), (0.024, 0.012)], "upper", 6)
        tr = o + Z * 1.12                                            # (the trunnions)
        m_.box(o + Z * 0.95, (0.62, 0.62, 0.16), "upper", yaw=-facing)
        for hand in (-1, 1):
            m_.box(tr + s * hand * 0.27 - Z * 0.1, (0.42, 0.07, 0.34), "upper", yaw=-facing)                     # the cradle's cheeks
        body = tr + g * 0.05
        eased_box(m_, body, g, up, (0.95, 0.3, 0.38), "steel", r=0.03, bevel=0.02)                              # the gun's body
        eased_box(m_, body + s * 0.3 + up * 0.04 - g * 0.05, g, up, (0.5, 0.26, 0.34), "steel", r=0.02, bevel=0.015)   # the belt box, on its left
        m_.lathe(body + g * 0.45, g, [(0.0, 0.08), (0.04, 0.085), (0.96, 0.085), (1.0, 0.06)], "steel", 16 if fine else 6)   # the water jacket
        m_.lathe(body + g * 1.45, g, [(0.0, 0.03), (0.3, 0.028), (0.32, 0.04), (0.5, 0.072), (0.52, 0.06)], "steel", 14 if fine else 6)  # barrel and flash cone
        if fine:
            for t in (0.15, 0.55, 0.9):
                m_.lathe(body + g * (0.45 + t), g, [(0.0, 0.094), (0.04, 0.094)], "steel", 16, caps=(False, False))   # the jacket's bands
            # the small shield, two plates angled back from its middle, a slot for the barrel
            for hand in (-1, 1):
                p0 = o + f * 0.55 + s * hand * 0.06
                p1 = o + f * 0.38 + s * hand * 0.55
                for z0_, z1_ in ((0.62, 1.02), (1.24, 1.5)):
                    plate(m_, [p0 + Z * z0_, p1 + Z * z0_, p1 + Z * z1_, p0 + Z * z1_], 0.025, "upper")
                plate(m_, [p0 + s * hand * 0.12 + Z * 1.02, p1 + Z * 1.02, p1 + Z * 1.24, p0 + s * hand * 0.12 + Z * 1.24], 0.025, "upper")
                m_.rod(p1 + Z * 0.62, p1 + Z * 1.5, 0.02, "upper", sides=6)
            m_.rod(o + f * 0.5 + Z * 0.62, o + f * 0.5 + Z * 0.3, 0.035, "upper", sides=6)                     # (its strut)
            for hand in (-1, 1):                                                                                # sights and shoulder pieces
                sp = tr + s * hand * 0.42 + up * 0.32
                m_.rod(sp - g * 0.2, sp + g * 0.25, 0.012, "steel", sides=4)
                S.hoop(m_, sp + g * 0.25 + up * 0.05, g, 0.09, 0.008, "steel", sides=12)
                m_.rod(tr + s * hand * 0.3 - g * 0.3, tr + s * hand * 0.48 - g * 0.62 - Z * 0.12, 0.02, "steel", sides=4)
                m_.box(tr + s * hand * 0.5 - g * 0.66 - Z * 0.12, (0.08, 0.2, 0.16), "steel", yaw=-facing)
                seat = o + s * hand * 0.55 - f * 0.45
                m_.rod(o + s * hand * 0.2 - f * 0.1 + Z * 0.7, seat + Z * 0.52, 0.025, "upper", sides=6)
                m_.lathe(seat + Z * 0.5, Z, [(0.0, 0.05), (0.02, 0.13), (0.05, 0.14), (0.07, 0.13)], "upper", 12)
        n_ = sum(1 for sk in m.sockets if sk["name"].startswith("aa.")) + 1
        m.socket(f"aa.{n_}", body + g * 1.97, g, yard.half(x), "a 2-pounder's muzzle: its tracer starts here")
        feet.append((x, y, 0.45, 0.0))

    def twelve_pounder(gx, zt):
        """The 12-pounder 12 cwt high-angle gun that took her after tubes' place in 1940, on its bandstand: a pedestal,
        a short cradle with its recoil cylinders, a 3-inch barrel 2.8 m long, a small shield, the sights and hand wheels
        either side; it trains (`turret.Q`) and lifts to 80 degrees, her one gun that can fire at aircraft before the
        20 mm came."""
        m.use(yard.half(gx))
        o = Vector((gx, 0.0, zt))
        m.lathe(o, Z, [(0.0, 0.5), (0.05, 0.5), (0.1, 0.4), (0.16, 0.32)], "upper", 24 if fine else 8)
        tn = m.part("turret.Q", yard.half(gx), tuple(o), axis=(0, 0, -1), limits=[-165, 165], kind="turn",
                    note="the 12-pounder's mounting amidships: trains; plus turns it clockwise seen from above; rest bearing 0; about 15 degrees a second")
        m.parts[m.part_at[tn]].rest, m.parts[m.part_at[tn]].rate = 0.0, 15.0
        m.use(tn)
        m.lathe(o + Z * 0.16, Z, [(0.0, 0.32), (0.05, 0.34), (0.1, 0.25), (0.7, 0.2), (0.76, 0.24)], "upper", 20 if fine else 6)
        m.box(o + Z * 0.86, (0.5, 0.56, 0.16), "upper")
        for s in (-1, 1):
            m.box(o + Vector((0.05, s * 0.24, 1.0)), (0.5, 0.06, 0.36), "upper")
        piv = o + Vector((0.08, 0.0, 1.05))
        if fine:
            for s in (-1, 1):                                       # the shield: a front plate with a slot and two bent wings
                plate(m, [o + Vector((0.62, s * 0.12, 0.55)), o + Vector((0.62, s * 0.62, 0.55)), o + Vector((0.6, s * 0.62, 1.55)), o + Vector((0.6, s * 0.12, 1.55))], 0.03, "upper")
                plate(m, [o + Vector((0.62, s * 0.62, 0.55)), o + Vector((0.3, s * 0.78, 0.55)), o + Vector((0.3, s * 0.78, 1.4)), o + Vector((0.6, s * 0.62, 1.55))], 0.03, "upper")
                m.rod(o + Vector((0.55, s * 0.62, 0.5)), o + Vector((0.2, s * 0.3, 0.86)), 0.025, "upper", sides=6)
                w_ = o + Vector((-0.15, s * 0.42, 0.85))           # the layer's and trainer's hand wheels and sights
                m.rod(w_, w_ + Y * s * 0.12, 0.02, "steel", sides=6)
                m.lathe(w_ + Y * s * 0.12, Y * s, [(0.0, 0.16), (0.02, 0.16)], "steel", 16)
                m.rod(o + Vector((-0.05, s * 0.36, 1.2)), o + Vector((0.35, s * 0.36, 1.25)), 0.04, "steel", sides=10)
                seat = o + Vector((-0.5, s * 0.5, 0.55))
                m.rod(o + Vector((-0.15, s * 0.25, 0.75)), seat, 0.025, "upper", sides=6)
                m.lathe(seat, Z, [(0.0, 0.05), (0.02, 0.13), (0.05, 0.14), (0.07, 0.13)], "upper", 12)
            plate(m, [o + Vector((0.62, -0.12, 0.55)), o + Vector((0.62, 0.12, 0.55)), o + Vector((0.62, 0.12, 0.85)), o + Vector((0.62, -0.12, 0.85))], 0.03, "upper")
            m.box(o + Vector((-0.4, -0.55, 0.5)), (0.35, 0.3, 0.4), "upper")                       # the fuze setter
        gn = m.part("turret.Q.gun.1", tn, tuple(piv), axis=(0, -1, 0), limits=[-10, 80], slide=(-1, 0, 0), slide_limits=[0.0, 0.3], kind="turn",
                    note="the 12-pounder: plus lifts the muzzle (-10 to 80 degrees: it can fire at aircraft); slides back when it fires")
        m.use(gn)
        e = math.radians(8.0)
        ax = Vector((math.cos(e), 0.0, math.sin(e)))
        m.lathe(piv - ax * 0.55, ax, [(0.0, 0.13), (0.3, 0.13), (0.34, 0.08), (1.0, 0.07), (3.1, 0.055), (3.14, 0.062), (3.2, 0.062)], "upper", 20 if fine else 6, caps=(True, False))
        tip = piv + ax * 2.65
        m.disc(tip, ax, 0.062, "upper", 20 if fine else 6)
        m.disc(tip + ax * 0.005, ax, 0.038, "black", 16 if fine else 6)
        upg = Vector((-math.sin(e), 0.0, math.cos(e)))
        for s in (-1, 1):
            m.rod(piv - ax * 0.3 - upg * 0.14 + Y * s * 0.09, piv + ax * 0.9 - upg * 0.14 + Y * s * 0.09, 0.055, "upper", sides=14 if fine else 5)   # the recoil cylinders
        m.box(piv - ax * 0.45, (0.3, 0.28, 0.28), "steel", pitch=8.0)                                       # the breech
        m.socket("muzzle.turret.Q.1", tip, ax, gn, "flash, smoke and the shell leave here")
        mains.append((tn, [gn], gx, False))
        m.use(yard.half(gx))
        return tn

    def triple_tubes(name, x, zd, long=7.4):
        """Her triple 21-inch torpedo tubes on the middle line: a plated drum a metre high, the turntable on it, three
        tubes side by side on their saddle, banded, breech doors with their handles at the after ends and a dark bore
        at the muzzles, the impulse chambers over the breeches, the trainer's seat and sighting hood at the after end.
        They train out abeam to fire (`tubes.N`, its sockets `torpedo.tubes.N.k`); at rest their muzzles point ahead."""
        m.use(yard.half(x))
        zt = zd + 1.0
        m.lathe((x, 0, zd - 0.02), Z, [(0.0, 1.12), (0.06, 1.12), (0.1, 1.02), (1.0, 1.02)], "upper", 32 if fine else 10)
        if fine:
            S.plating_line(m, [(x + 1.03 * math.cos(math.radians(a)), 1.03 * math.sin(math.radians(a))) for a in range(-180, 181, 15)], zd + 0.1, zt - 0.08, [], every=1.2)
            m.box((x - 1.04, 0.0, zd + 0.5), (0.05, 0.55, 0.7), "door")
        tn = m.part(name, yard.half(x), (x, 0.0, zt), axis=(0, 0, -1), limits=[-110, 110], kind="turn",
                    note="torpedo tubes: train out abeam to fire; plus turns them clockwise seen from above; rest bearing 0 (muzzles ahead)")
        m.parts[m.part_at[tn]].rest = 0.0
        m.use(tn)
        m.lathe((x, 0, zt), Z, [(0.0, 1.25), (0.1, 1.25), (0.14, 1.1)], "upper", 32 if fine else 10)                # the turntable
        zt_ = zt + 0.62
        m.box((x + 0.2, 0, zt + 0.25), (2.2, 2.3, 0.3), "upper")                                                       # the saddle
        for dx_ in (-2.6, 2.4):
            m.box((x + dx_, 0, zt + 0.32), (0.25, 2.25, 0.45), "upper")                                              # (the cradles at each end)
        for k in range(3):
            yk = (k - 1) * 0.72
            a_ = Vector((x - long * 0.5, yk, zt_))
            m.lathe(a_, X, [(0.0, 0.0), (0.0, 0.33), (0.12, 0.35), (0.22, 0.33), (0.3, 0.31), (long - 0.15, 0.31), (long - 0.1, 0.34), (long, 0.34)],
                    "upper", 20 if fine else 6, caps=(False, False))
            m.disc(a_ + X * (long + 0.005), X, 0.27, "black", 16 if fine else 6)
            m.socket(f"torpedo.{name}.{k + 1}", a_ + X * long, (1, 0, 0), tn, "a torpedo leaves here and splashes in abeam")
            if fine:
                for t in (1.6, 3.2, 4.8, 6.3):                                                                       # its bands
                    m.lathe(a_ + X * t, X, [(0.0, 0.33), (0.08, 0.33)], "upper", 20, caps=(False, False))
                m.disc(a_ - X * 0.005, -X, 0.33, "upper", 20)                                                         # the breech door
                m.rod(a_ - X * 0.04 + Vector((0, -0.18, 0.12)), a_ - X * 0.04 + Vector((0, 0.18, -0.12)), 0.02, "steel", sides=6)
                m.lathe(a_ - X * 0.01, -X, [(0.0, 0.08), (0.06, 0.08)], "steel", 10)
                m.lathe(a_ + X * 0.55 + Z * 0.28, Z, [(0.0, 0.11), (0.22, 0.11), (0.26, 0.07)], "upper", 12)               # its impulse chamber
        if fine:
            for t in (1.6, 4.8):                                                                                       # straps across the three
                m.box((x - long * 0.5 + t, 0, zt_ + 0.33), (0.1, 1.9, 0.05), "upper")
            hood = Vector((x - long * 0.5 - 0.55, 0.0, zt + 0.15))                                                     # the trainer's position
            m.box(hood + Z * 0.05, (0.9, 1.0, 0.1), "upper")
            m.box(hood + Vector((0.1, 0.0, 0.95)), (0.5, 0.7, 0.5), "upper")
            m.box(hood + Vector((0.36, 0.0, 1.02)), (0.04, 0.4, 0.1), "glass")
            m.rod(hood + Vector((0.1, 0.0, 0.1)), hood + Vector((0.1, 0.0, 0.7)), 0.06, "upper", sides=8)
            m.lathe(hood + Vector((-0.25, 0.0, 0.45)), Z, [(0.0, 0.05), (0.02, 0.14), (0.05, 0.15), (0.07, 0.14)], "upper", 12)
            m.rod(hood + Vector((-0.1, 0.0, 0.1)), hood + Vector((-0.25, 0.0, 0.45)), 0.03, "upper", sides=6)
            for s in (-1, 1):
                m.rod(hood + Vector((0.4, s * 0.45, 0.1)), hood + Vector((0.4, s * 0.45, 1.0)), 0.02, "upper", sides=4)
        m.use(yard.half(x))
        return tn
    deck_blocks = []                                         # (what her deck's seams and paths go round: ("box", x0, x1, y0, y1) or ("disc", x, y, r))
    GUN_RINGS = []                                           # (the platforms her gun crews' feet wore: (x, z, r0, r1))
    lockers_at = []                                          # (her ready-use lockers, for her deck's grime)

    def locker(x, y, long=0.95, wide=0.62, high=0.9, z=None, part=None):
        """A ready-use ammunition locker: a steel box, its lid hinged aft with a lip round it, two hasps on its front."""
        z_ = deck_at(x, y) - 0.02 if z is None else z
        if part:
            m.use(part)
        else:
            yard.on(x)
        m.box((x, y, z_ + high * 0.5), (long, wide, high), "upper")
        if fine:
            m.box((x, y, z_ + high + 0.025), (long + 0.05, wide + 0.06, 0.05), "upper")
            m.rod((x - long * 0.5 - 0.03, y - wide * 0.5, z_ + high + 0.04), (x - long * 0.5 - 0.03, y + wide * 0.5, z_ + high + 0.04), 0.018, "upper", sides=6)
            for s in (-0.25, 0.25):
                m.box((x + long * 0.5 + 0.01, y + s * wide, z_ + high - 0.08), (0.02, 0.05, 0.12), "steel")
            m.box((x, y, z_ + 0.03), (long + 0.06, wide + 0.06, 0.06), "upper")                 # (its foot flat)
        if z is None:
            feet.append((x, y, 0.55, 0.28))
            deck_blocks.append(("box", x - long * 0.5 - 0.05, x + long * 0.5 + 0.05, y - wide * 0.5 - 0.05, y + wide * 0.5 + 0.05))

    # ---- the forecastle: jackstaff, hawse pipes and anchors, two cable holders, the breakwater ----------------
    m.use("fore")
    jx = F(0.008)
    m.rod((jx, 0, deck(jx) - 0.05), (jx + 0.25, 0, deck(jx) + 2.4), 0.045, "upper", rb=0.03, sides=8)
    m.lathe((jx, 0, deck(jx) - 0.05), Z, [(0.0, 0.11), (0.12, 0.09), (0.16, 0.06)], "upper", 10 if fine else 5)
    m.socket("jack", (jx + 0.25, 0, deck(jx) + 2.4), (1, 0, 0), "fore", "the jack flies from the staff on her stem head")
    xh, cx_h = F(0.045), F(0.06)                             # (the hawse pipes' mouths on deck; the cable holders)
    hawse = []
    holders = []
    for hand in (PORT, STBD):
        yh = hand * 0.95
        zh = deck_at(xh, yh)
        m.lathe((xh, yh, zh - 0.1), Z, [(0.0, 0.32), (0.14, 0.32), (0.17, 0.24)], "steel", 20 if fine else 6)      # the hawse pipe's mouth on deck
        m.disc((xh, yh, zh + 0.075), Z, 0.23, "black", 16 if fine else 6)
        deck_blocks.append(("disc", xh, yh, 0.36))
        # the cable holder: a drum on an upright spindle with its whelps worn bright, a brake wheel on a pillar beside it,
        # and the navel pipe abaft it down to the cable locker
        hc = Vector((cx_h, hand * 0.85, deck_at(cx_h, 0.85) - 0.02))
        holders.append(hc)
        m.lathe(hc, Z, [(0.0, 0.56), (0.06, 0.56), (0.1, 0.44), (0.16, 0.37), (0.19, 0.42), (0.43, 0.42), (0.46, 0.37), (0.52, 0.3),
                        (0.64, 0.3), (0.7, 0.22), (0.74, 0.0)], "gear", 28 if fine else 8)
        if fine:
            for k in range(9):
                a = 2 * math.pi * (k + 0.5) / 9
                m.box(hc + Vector((math.cos(a) * 0.43, math.sin(a) * 0.43, 0.31)), (0.06, 0.13, 0.22), "bright", yaw=math.degrees(a))
            for k in range(10):
                a = 2 * math.pi * k / 10
                m.lathe(hc + Vector((math.cos(a) * 0.5, math.sin(a) * 0.5, 0.06)), Z, [(0.0, 0.03), (0.02, 0.03), (0.035, 0.015)], "gear", 6)
            post = hc + Vector((-0.75, hand * 0.45, 0.0))                                           # its brake's pillar and hand wheel
            m.lathe(post, Z, [(0.0, 0.14), (0.06, 0.1), (0.9, 0.07), (0.95, 0.09)], "gear", 12)
            m.lathe(post + Z * 0.96, Z, [(0.0, 0.24), (0.035, 0.24)], "gear", 20, caps=(False, False))
            for k in range(4):
                a = math.pi * 0.5 * k
                m.rod(post + Z * 0.975, post + Vector((math.cos(a) * 0.23, math.sin(a) * 0.23, 0.975)), 0.016, "gear", sides=4)
        np_ = Vector((cx_h - 0.95, hand * 0.7, deck_at(cx_h - 0.95, 0.7) - 0.02))
        m.lathe(np_, Z, [(0.0, 0.27), (0.1, 0.27), (0.13, 0.2)], "steel", 20 if fine else 6)               # the navel pipe
        m.disc(np_ + Z * 0.135, Z, 0.17, "black", 16 if fine else 6)
        deck_blocks.append(("disc", cx_h, hand * 0.85, 0.62))
        deck_blocks.append(("disc", np_.x, np_.y, 0.3))
        deck_blocks.append(("disc", cx_h - 0.75, hand * 1.3, 0.2))
        feet.append((cx_h, hand * 0.85, 0.6, 0.0))
        # the cable: from the hawse pipe aft over the holder's drum and down the navel pipe, link by link
        runs_ = [(Vector((xh - 0.24, yh, zh + 0.12)), hc + Vector((0.4, 0.0, 0.33))), (hc + Vector((-0.4, 0.0, 0.33)), np_ + Vector((0.1, 0.0, 0.14)))]
        for a_, b_ in runs_:
            if fine:
                nl = max(2, int((a_ - b_).length / 0.11))
                d_ = (b_ - a_).normalized()
                yaw = math.degrees(math.atan2(d_.y, d_.x))
                pitch = math.degrees(math.asin(max(-1.0, min(1.0, d_.z))))
                for k in range(nl + 1):
                    p = a_.lerp(b_, k / nl)
                    p.z = max(p.z, deck_at(p.x, p.y) + 0.06)
                    m.box(p, (0.16, 0.1, 0.035) if k % 2 else (0.16, 0.035, 0.1), "chain", yaw=yaw, pitch=pitch)
            else:
                m.box((a_ + b_) * 0.5, ((a_ - b_).length, 0.12, 0.1), "chain", yaw=math.degrees(math.atan2(b_.y - a_.y, b_.x - a_.x)))
        # on her bow, 1.3 m under the deck's edge: the hawse hole with its bolster, and the stockless anchor housed in it
        xb_h = F(0.03)
        p, n = h.side(xb_h, deck(xb_h) - 1.3, hand)
        m.lathe(p - n * 0.04, n, [(0.0, 0.4), (0.11, 0.4), (0.14, 0.3)], "upper", 24 if fine else 6)
        m.disc(p + n * 0.145, n, 0.29, "black", 20 if fine else 6)
        along = Vector((n.y * -hand, n.x * hand, 0.0)).normalized() if abs(n.z) < 0.99 else X
        down = n.cross(along).normalized()
        if down.z > 0:
            down = -down
        E.stockless_anchor(m, p + n * 0.14, n, down, along, fine)
        hawse.append((p, n, down, along))
        yard.rust_at.append((p.x, p.y, p.z, 3.0))
    # the breakwater: a V of plate across her, its point forward, stiffened behind, limber holes at its foot
    xb = F(0.095)
    span = min(2.5, h.half_at(xb - 1.0) - 0.35)
    for hand in (PORT, STBD):
        a_ = Vector((xb + 0.35, 0.0, deck_at(xb + 0.35, 0.0) - 0.05))
        b_ = Vector((xb - 1.0, hand * span, deck_at(xb - 1.0, span) - 0.05))
        plate(m, [a_, b_, b_ + Z * 0.72, a_ + Z * 0.78], 0.04, "upper")
        if fine:
            for t in (0.2, 0.45, 0.7, 0.92):
                c = a_.lerp(b_, t)
                m.box((c.x - 0.16, c.y, c.z + 0.36), (0.32, 0.04, 0.66), "upper", yaw=math.degrees(math.atan2(b_.y - a_.y, b_.x - a_.x)) + 90.0)
            for t in (0.33, 0.58, 0.83):
                c = a_.lerp(b_, t)
                m.box((c.x + 0.025, c.y, c.z + 0.1), (0.03, 0.22, 0.1), "black", yaw=math.degrees(math.atan2(b_.y - a_.y, b_.x - a_.x)))
            m.rod(a_ + Z * 0.78, b_ + Z * 0.72, 0.03, "upper", sides=8)                                   # its rolled top edge
    deck_blocks.append(("box", xb - 1.15, xb + 0.5, -span - 0.1, span + 0.1))
    # bollards, a hatch to the cable locker
    for bx_, by in ((F(0.075), 1.8), (F(0.25) - 0.6, 3.6)):
        for hand in (PORT, STBD):
            y_ = hand * min(by, h.half_at(bx_) - 0.6)
            E.bitts(yard, bx_, y_, deck_at(bx_, y_) - 0.02, k=0.72)
            feet.append((bx_, y_, 0.64, 0.3))
    hx_ = F(0.085) + 0.25
    zh_ = deck_at(hx_, 0.0) - 0.02
    m.use("fore")
    m.box((hx_, 0, zh_ + 0.2), (0.9, 1.0, 0.4), "upper")
    m.box((hx_, 0, zh_ + 0.43), (0.96, 1.06, 0.06), "roof")
    if fine:
        for s in (-1, 1):
            m.box((hx_ + s * 0.49, 0, zh_ + 0.36), (0.04, 0.05, 0.12), "steel")
            m.rod((hx_ - 0.52, s * 0.3 - 0.08, zh_ + 0.44), (hx_ - 0.52, s * 0.3 + 0.08, zh_ + 0.44), 0.02, "steel", sides=6)
    feet.append((hx_, 0.0, 0.5, 0.3))
    deck_blocks.append(("box", hx_ - 0.55, hx_ + 0.55, -0.6, 0.6))

    # ---- A position: the 4.7-inch on a low ring (to 1942-10), or the Hedgehog behind its screen (from 1942-11) ---
    mains = []
    gxA = F(0.12)
    if not hedgehog:
        ztA = deck(gxA) + 0.4
        m.use("fore")
        m.lathe((gxA, 0, deck(gxA) - 0.3), Z, [(0.0, 1.75), (ztA - deck(gxA) + 0.3, 1.75)], "upper", 40 if fine else 10, caps=(False, False))
        m.disc((gxA, 0, ztA), Z, 1.75, "deck", 40 if fine else 10)
        if fine:
            m.lathe((gxA, 0, ztA - 0.02), Z, [(0.0, 1.8), (0.04, 1.8)], "upper", 40, caps=(False, False))                  # its rim
            for s in (-1, 1):                                                                                                # its step, abaft
                m.box((gxA - 1.85, s * 0.5, deck(gxA - 1.85) + 0.1), (0.3, 0.55, 0.2), "upper")
            S.plating_line(m, [(gxA + 1.76 * math.cos(math.radians(a)), 1.76 * math.sin(math.radians(a))) for a in range(-180, 181, 15)],
                           deck(gxA) + 0.02, ztA - 0.04, [], every=1.3)
        vw_gun(m, yard, gxA, ztA, "A", False, fine, mains, stains, dark)
        GUN_RINGS.append((gxA, ztA, 1.15, 1.7))
        deck_blocks.append(("disc", gxA, 0.0, 1.85))
        deck_blocks.append(("box", gxA - 2.05, gxA - 1.6, -0.85, 0.85))
        yard.fire_points.append((gxA, 0.0, ztA))
    else:
        # the Hedgehog: twenty-four bombs on their spigots in four rows of six on a bed tilted forward, on a low steel
        # base on the forecastle deck, a splinter screen a metre high round its sides and back; its bomb lockers beside it
        hx = gxA
        zP = deck(hx) + 0.12
        m.use("fore")
        m.prism(Model.round_rect(hx + 1.5, hx - 1.4, -1.45, 1.45, 0.3, 3 if fine else 1), zP - 0.3, zP, "upper", top_paint="deck")
        hh_line = [(hx + 1.55, 1.55), (hx - 1.1, 1.55), (hx - 1.38, 1.45), (hx - 1.5, 1.1), (hx - 1.55, 0.0), (hx - 1.5, -1.1), (hx - 1.38, -1.45),
                   (hx - 1.1, -1.55), (hx + 1.55, -1.55)]
        S.bulwark(m, hh_line, deck(hx) - 0.05, zP + 1.0, 0.05, "upper", lip=0.04)
        if fine:
            S.plating_line(m, hh_line, deck(hx) + 0.05, zP + 0.95, [zP + 0.45], every=1.15)
            for s in (-1, 1):                                                                       # stays behind the screen
                for x_ in (hx - 0.9, hx + 0.2, hx + 1.2):
                    m.box((x_, s * 1.47, zP + 0.42), (0.05, 0.12, 0.8), "upper")
        deck_blocks.append(("box", hx - 1.65, hx + 1.65, -1.65, 1.65))
        feet.append((hx, 0.0, 0.0, 0.0))
        m.box((hx + 0.1, 0, zP + 0.12), (1.5, 1.2, 0.24), "upper")
        m.box((hx + 0.1, 0, zP + 0.55), (0.9, 0.8, 0.7), "upper")                                  # (the pedestal)
        tilt = math.radians(15.0)
        cf, cu = Vector((math.cos(tilt), 0.0, -math.sin(tilt))), Vector((math.sin(tilt), 0.0, math.cos(tilt)))    # (the bed's ways: along it, up off it)
        cc = Vector((hx + 0.1, 0.0, zP + 1.08))
        for s in (-1, 1):
            m.box((hx + 0.1, s * 1.33, zP + 0.66), (0.42, 0.13, 0.84), "upper")                     # the trunnion standards
            m.lathe((hx + 0.1, s * 1.27, cc.z), Y * s, [(0.0, 0.13), (0.14, 0.13), (0.16, 0.1)], "upper", 14 if fine else 6)
        if fine:
            eased_box(m, cc, cf, cu, (1.6, 2.45, 0.1), "upper", r=0.03, bevel=0.02)                # the spigot bed's plate
            m.rod(cc - Y * 1.3, cc + Y * 1.3, 0.07, "upper", sides=12)                              # its trunnion shaft
            for k in range(3):                                                                       # its webs under the plate
                eased_box(m, cc - cu * 0.16 + cf * ((k - 1) * 0.55), cf, cu, (0.08, 2.3, 0.22), "upper", r=0.01, bevel=0.01)
        else:
            m.box(cc, (1.6, 2.45, 0.1), "upper", pitch=-15.0)
        for row in range(4):                                         # (row 0 the aftmost)
            beam_c = cc + cf * ((row - 1.5) * 0.4) + cu * 0.11
            if fine:
                eased_box(m, beam_c, cf, cu, (0.16, 2.35, 0.12), "steel", r=0.015, bevel=0.01)       # the row's cross-beam
            el = math.radians(66.0 - row * 3.0)                      # (the after rows steeper)
            for col in range(6):
                yc = (col - 2.5) * 0.38
                fan = math.radians((col - 2.5) * 1.0)                # (the slight fan of the pattern, outward)
                way = Vector((math.cos(el) * math.cos(fan), math.cos(el) * math.sin(fan), math.sin(el))).normalized()
                base = beam_c + Y * yc + cu * 0.06
                m.rod(base, base + way * 0.5, 0.032, "spigot", sides=8 if fine else 4)               # the spigot
                if fine:
                    m.lathe(base, way, [(0.0, 0.07), (0.04, 0.07), (0.05, 0.04)], "spigot", 10)       # its foot on the beam
                    m.lathe(base + way * 0.04, way, [(0.0, 0.03), (0.02, 0.085), (0.1, 0.085), (0.12, 0.045), (0.55, 0.043)], "spigot", 10)   # the tail's ring and tube
                    m.lathe(base + way * 0.5, way, [(0.0, 0.05), (0.06, 0.082), (0.16, 0.09), (0.42, 0.088), (0.56, 0.065), (0.64, 0.03), (0.67, 0.0)], "charge", 12)
                else:
                    m.rod(base + way * 0.45, base + way * 1.1, 0.09, "charge", sides=4)
        m.socket("hedgehog", cc + cu * 1.0 + cf * 0.2, (math.cos(math.radians(45.0)), 0, math.sin(math.radians(45.0))), "fore",
                 "the Hedgehog: twenty-four bombs are thrown from here in a ripple, to fall in a ring about 40 m across some 180-200 m ahead")
        for hand in (PORT, STBD):                                    # its bomb lockers, one each side of it
            locker(hx - 0.1, hand * 2.05, long=1.3, wide=0.55, high=0.85)
        yard.fire_points.append((hx, 0.0, zP))
    for hand in (PORT, STBD):                                        # the A gun's (or the Hedgehog's) ready-use lockers, abaft it
        locker(F(0.12) - 2.2, hand * 2.4)

    # ---- B gun's bandstand, the lower bridge behind it, the wheelhouse on that and the open compass platform over
    # all: the British destroyer's tall narrow bridge ---------------------------------------------------------------
    bs0, b0, b1 = F(0.15), F(0.21), 22.9                         # (the bandstand's front, the lower bridge's front, its after end)
    zB = 7.1                                                     # (the bandstand's deck and the lower bridge's roof)
    zf = deck(b0) - 0.04
    BH, SH = 2.9, 2.6                                            # (the lower bridge's half breadth, the bandstand's)

    def band_paint(mid, n_):
        return "upper"                                           # (her bridge and houses stay white in the Western Approaches coat)
    m.use("fore")
    yard.house(bs0, b0 + 0.02, SH, zf - 0.08, zB - zf + 0.08, paint=band_paint, r=1.2, top="deck", rail=False, walls=False, square=(False, True),
               steps=8 if fine else 1, part="fore")
    yard.house(b0 + 0.05, b1, BH, zf - 0.04, zB - zf + 0.04, paint=band_paint, r=0.4, top="deck", rail=False, walls=False, square=(True, False),
               part="fore")
    deck_blocks.append(("box", b1 - 0.1, bs0 + 0.1, -BH - 0.1, BH + 0.1))
    holes_w = []                                                 # (scuttles and ports in her houses' walls: (x, y, z, hand, wall key))
    doors_w = []                                                 # (doors in her houses' walls: (x, y, z of the drip moulding, hand, wall key))
    if fine:
        S.plating(m, Model.round_rect(bs0, b0, -SH, SH, 1.2, 8), zf + 0.05, zB - 0.06, [zf + 1.1], every=1.4)
        S.plating(m, Model.round_rect(b0, b1, -BH, BH, 0.4, 3), zf + 0.05, zB - 0.06, [zf + 1.1], every=1.4, skip=((b0 - 0.1, b0 + 0.1),))
        for hand in (PORT, STBD):
            for sx in (26.3, 25.1):                              # (the lower bridge's scuttles: the captain's sea cabin, the W/T office)
                E.wall_scuttle(m, (sx, hand * BH, zf + 1.45), (0, hand, 0), band_paint(Vector((sx, hand * BH, zf + 1.45)), Vector((0, hand, 0))), r=0.15)
                holes_w.append((sx, hand * BH, zf + 1.22, hand, ("lower", hand)))
            dx = b1 + 0.75
            m.box((dx, hand * (BH + 0.02), zf + 0.98), (0.75, 0.05, 1.85), "door")
            m.box((dx - 0.3, hand * (BH + 0.05), zf + 1.0), (0.08, 0.04, 0.08), "steel")
            m.box((dx, hand * (BH + 0.03), zf + 1.94), (0.95, 0.07, 0.06), "upper")                   # its drip moulding
            doors_w.append((dx, hand * BH, zf + 1.92, hand, ("lower", hand)))
            for sx in (31.6, 29.4):                              # (the bandstand's sides: the shell room's vents)
                m.box((sx, hand * (SH + 0.03), zf + 1.55), (0.5, 0.05, 0.3), "black")
                for k in range(3):
                    m.box((sx, hand * (SH + 0.05), zf + 1.45 + k * 0.1), (0.52, 0.04, 0.03), band_paint(Vector((sx, hand * SH, 6.0)), Vector((0, hand, 0))))
                holes_w.append((sx, hand * SH, zf + 1.38, hand, ("band", hand)))
    # B gun, superfiring over A, and rails round the bandstand's edge
    gxB = F(0.18)
    vw_gun(m, yard, gxB, zB, "B", False, fine, mains, stains, dark, part0="fore")
    GUN_RINGS.append((gxB, zB, 1.15, 1.7))
    yard.fire_points.append((gxB, 0.0, zB))
    if fine:
        m.use("fore")
        arc_b = [(bs0 - 1.2 + 1.08 * math.cos(math.radians(a)), (SH - 1.2) + 1.08 * math.sin(math.radians(a))) for a in range(90, -1, -15)]
        edge_b = [(b0 + 0.2, SH - 0.12)] + arc_b + [(q[0], -q[1]) for q in reversed(arc_b)] + [(b0 + 0.2, -SH + 0.12)]
        S.railing(m, [(q[0], q[1], zB) for q in edge_b], high=1.0, every=1.2)
        for hand in (PORT, STBD):
            locker(b0 + 0.75, hand * 1.75, z=zB, part="fore")
            locker(b0 + 0.75, hand * 0.85, z=zB, part="fore")
        for hand in (PORT, STBD):                                 # rails along the lower bridge's roof beside the wheelhouse
            S.railing(m, [(b0 + 0.1, hand * (BH - 0.1), zB), (b1 + 0.1, hand * (BH - 0.1), zB)], high=1.0, every=1.3)

    # the wheelhouse on the lower bridge's roof: six square windows across its front, two down each side, a door aft
    w0, w1, WH = 27.2, 24.2, 2.4
    t1 = 9.0                                                     # (its roof: the compass platform's floor)

    def wheel_paint(mid, n_):
        return "upper"
    yard.house(w0, w1, WH, zB, t1 - zB - 0.25, paint=wheel_paint, r=0.9, top="deck", rail=False, walls=False, square=(False, True),
               steps=8 if fine else 1, part="fore")
    if fine:
        S.plating(m, Model.round_rect(w0, w1, -WH, WH, 0.9, 8), zB + 0.08, t1 - 0.32, [], every=1.2)
        spots = [(w0 + 0.02, y_, 0.0) for y_ in (-1.25, -0.75, -0.25, 0.25, 0.75, 1.25)]
        for hand in (PORT, STBD):
            for sx in (w0 - 1.25, w0 - 2.0):
                spots.append((sx, hand * (WH + 0.02), hand * 90.0))
        for wx_, wy_, wa in spots:
            c_ = Vector((wx_, wy_, zB + 1.15))
            ang = math.radians(wa)
            across = Vector((-math.sin(ang), math.cos(ang), 0.0))
            m.box(c_, (0.06, 0.38, 0.38), "glass", yaw=wa)
            for dz_ in (0.23, -0.23):
                m.box(c_ + Z * dz_, (0.08, 0.48, 0.06), "upper", yaw=wa)
            for s_ in (-1, 1):
                m.box(c_ + across * s_ * 0.22, (0.08, 0.06, 0.52), "upper", yaw=wa)
            if wa:
                holes_w.append((wx_, wy_, zB + 0.9, 1 if wy_ > 0 else -1, ("wheel", 1 if wy_ > 0 else -1)))
        m.box((w0 + 0.05, 0, zB + 1.43), (0.12, 2.9, 0.06), "upper")                                  # the hood over the front windows
        for hand in (PORT, STBD):
            m.box((w1 + 0.55, hand * (WH + 0.02), zB + 0.92), (0.7, 0.05, 1.5), "door")
            m.box((w1 + 0.3, hand * (WH + 0.05), zB + 0.95), (0.08, 0.04, 0.08), "steel")
            doors_w.append((w1 + 0.55, hand * WH, zB + 1.68, hand, ("wheel", hand)))
            m.box((w1 + 0.55, hand * (WH + 0.03), zB + 1.7), (0.88, 0.07, 0.06), "upper")
    # the compass platform: wider than the wheelhouse, its front round and overhanging, a screen with a glass
    # deflector round its front, a canvas dodger on the rails along its sides; at its after corners (from 1941) a 20 mm
    # gun in a tub on each wing; on its after middle the director (1940) or the Type 271 office and lantern (from 1942)
    PR, PH = 2.1, 3.25
    pf = w0 + 0.6                                                # (its front)
    pcx = pf - PR
    arc_p = [(pcx + PR * math.cos(math.radians(a)), (PH - PR) + PR * math.sin(math.radians(a))) for a in range(90, -1, -10)]
    arc_s = [(pcx + PR * math.cos(math.radians(a)), -(PH - PR) - PR * math.sin(math.radians(a))) for a in range(0, 91, 10)]
    pa = 23.5                                                    # (its after end, over the lower bridge's roof)
    plan = [(pa, PH)] + arc_p + arc_s + [(pa, -PH)]
    m.use("fore")
    m.prism(plan, t1 - 0.25, t1, "upper", top_paint="lino")
    WX = pa + 0.85                                               # (the wings' tubs' middle)
    wings = year >= 1941
    if fine:
        for hand in (PORT, STBD):                                # its brackets under the overhang
            for x_ in (pf - 0.5, (pf + pa) * 0.5, pa + 0.3):
                y_ = hand * (PH - 0.25)
                foot_y = hand * (WH if x_ > w1 + 0.2 else BH) * 0.98
                m.rod((x_, foot_y, t1 - 1.25 if x_ > w1 + 0.2 else zB), (x_, y_, t1 - 0.26), 0.06, "upper", sides=8)
        for x_ in (pa + 0.2,):                                   # its posts aft, on the lower bridge's roof
            for s in (-1, 1):
                m.rod((x_, s * 1.4, zB), (x_, s * 1.4, t1 - 0.25), 0.08, "upper", sides=12)
                feet.append((x_, s * 1.4, 0.0, 0.0))
        S.plating_line(m, plan + [plan[0]], t1 - 0.24, t1 - 0.01, [], every=1.3)
        # the screen round the platform's front, its glass deflector on top; then the dodger's rails to its after end
        xs0 = WX + 0.84 if wings else pcx - 0.3                  # (where the screen's straight sides end aft: at the tubs, from 1941)
        line = [(xs0, PH)] + arc_p + arc_s + [(xs0, -PH)]
        S.bulwark(m, line, t1, t1 + 1.2, 0.06, "upper", lip=0.06)
        S.plating_line(m, line, t1 + 0.05, t1 + 1.0, [t1 + 0.62], every=1.25)
        S.bulwark(m, [(q[0], q[1]) for q in line[1:-1]], t1 + 1.2, t1 + 1.38, 0.025, "glass")
        for hand in (PORT, STBD):
            if not wings:                                       # (1940: the canvas dodger on rails along its sides, aft of the screen)
                x_end = pa + 0.15
                S.railing(m, [(xs0 - 0.05, hand * (PH - 0.05), t1), (x_end, hand * (PH - 0.05), t1)], high=1.1, every=1.0)
                m.box(((xs0 - 0.05 + x_end) * 0.5, hand * (PH - 0.03), t1 + 0.68), (xs0 - 0.05 - x_end - 0.04, 0.05, 0.82), "dodger")
                for k in range(1, 4):
                    x_ = x_end + (xs0 - 0.05 - x_end) * k / 4
                    m.box((x_, hand * (PH - 0.03), t1 + 0.68), (0.03, 0.07, 0.84), "rope")
            else:                                               # (from 1941: rails from the tub round the platform's after corner)
                S.railing(m, [(WX - 0.84, hand * (PH - 0.05), t1), (pa + 0.12, hand * (PH - 0.05), t1)], high=1.05, every=1.0)
            m.lathe((xs0, hand * PH, t1 + 1.25), Z, [(0.0, 0.05), (0.2, 0.05)], "steel", 6)                  # the signal lamps on the screen's ends
            m.lathe((xs0, hand * PH, t1 + 1.45), X, [(0.0, 0.14), (0.32, 0.16), (0.36, 0.12)], "steel", 10)
            S.railing(m, [(pa + 0.12, hand * (PH - 0.2), t1), (pa + 0.12, hand * 2.3, t1)], high=1.05, every=1.0)
            S.ladder(m, (pa - 0.12, hand * 2.0, zB), t1, (-1, 0, 0), wide=0.45)                              # up from the lower bridge's roof
            inclined_ladder(m, (b1 - 1.5, hand * 2.3, deck_at(b1 - 1.5, 2.3)), (b1 - 0.05, hand * 2.3, zB), wide=0.55)   # up from the forecastle
            deck_blocks.append(("box", b1 - 1.65, b1, hand * 2.3 - 0.35, hand * 2.3 + 0.35))
        # the binnacle, the pelorus, the voice pipes
        m.lathe((pcx + 0.9, 0, t1), Z, [(0.0, 0.25), (0.9, 0.18), (0.95, 0.27), (1.15, 0.27), (1.3, 0.12)], "brass", 12)
        m.box((pcx + 0.9, 0, t1 + 0.9), (0.18, 0.75, 0.18), "upper")
        for s in (-0.55, 0.55):
            m.lathe((pcx + 1.15, s * 2.6, t1), Z, [(0.0, 0.16), (1.0, 0.12), (1.05, 0.2), (1.15, 0.2)], "brass", 10)
            m.rod((pcx + 1.7, s, t1), (pcx + 1.7, s, t1 + 1.05), 0.045, "brass", sides=6)
            m.lathe((pcx + 1.7, s, t1 + 1.05), -X, [(0.0, 0.045), (0.12, 0.1)], "brass", 8, caps=(False, False))
    if wings:
        for hand in (PORT, STBD):                                # the wings' tubs, each under its bracket, a 20 mm gun in it
            wy = hand * (PH + 0.15)
            m.tub((WX, wy, t1 - 0.25), 0.82, 1.35, "upper", sides=24 if fine else 8, floor="lino")
            m.rod((WX, hand * (BH + 0.02), zB - 1.0), (WX, wy + hand * 0.3, t1 - 0.27), 0.07, "upper", sides=8)       # its bracket
            if fine:
                S.plating_line(m, [(WX + 0.82 * math.cos(math.radians(a)), wy + 0.82 * math.sin(math.radians(a))) for a in range(0, 361, 15)],
                               t1 - 0.2, t1 + 1.05, [], every=1.0)
                m.lathe((WX, wy, t1 - 0.25), -Z, [(0.0, 0.82), (0.06, 0.82), (0.25, 0.5), (0.3, 0.0)], "upper", 24)       # its floor's dished underside
            E.oerlikon(yard, WX, wy, t1 - 0.2, -hand * 60.0, fine)          # (at rest trained out on the bow)
    # on the platform's after middle: to 1941 the director (a squat tower carrying the rangefinder director); from 1942
    # the Type 271 office and its lantern, a glazed drum that does not turn (`radar.1`)
    lx = pa + 1.05
    if year <= 1941:
        m.use("fore")
        yard.house(lx + 0.9, lx - 0.9, 0.9, t1, 1.4, r=0.25, rail=False, walls=False, part="fore", top="upper")
        if fine:
            S.plating(m, Model.round_rect(lx + 0.9, lx - 0.9, -0.9, 0.9, 0.25, 3), t1 + 0.08, t1 + 1.32, [], every=1.0)
            m.box((lx - 0.92, 0, t1 + 0.6), (0.05, 0.55, 1.0), "door")
        dz0 = t1 + 1.4
        m.lathe((lx, 0, dz0), Z, [(0.0, 0.75), (0.08, 0.75), (0.12, 0.6)], "upper", 24 if fine else 8)
        m.box((lx + 0.05, 0, dz0 + 0.42), (1.3, 1.25, 0.6), "upper")                               # the director's hood
        m.box((lx + 0.05, 0, dz0 + 0.76), (1.36, 1.3, 0.08), "roof")
        m.rod((lx - 0.1, -1.35, dz0 + 0.45), (lx - 0.1, 1.35, dz0 + 0.45), 0.09, "upper", sides=14)     # its rangefinder's arms
        for s in (-1, 1):
            m.box((lx - 0.1, s * 1.38, dz0 + 0.45), (0.26, 0.12, 0.26), "upper")
            m.lathe((lx + 0.04, s * 1.38, dz0 + 0.45), X, [(0.0, 0.07), (0.03, 0.07)], "glass", 10)
        if fine:
            for s in (-1, 1):
                m.box((lx + 0.71, s * 0.35, dz0 + 0.55), (0.04, 0.3, 0.12), "glass")
    else:
        lo_ = yard.house(lx + 0.95, lx - 0.95, 1.05, t1, 1.0, r=0.3, rail=False, walls=False, part="fore", top="deck")
        if fine:
            S.plating(m, Model.round_rect(lx + 0.95, lx - 0.95, -1.05, 1.05, 0.3, 3), t1 + 0.1, lo_ - 0.06, [], every=1.0)
            m.box((lx, -1.07, t1 + 0.5), (0.6, 0.05, 0.6), "door")
            m.box((lx, -1.085, t1 + 0.5), (0.66, 0.02, 0.66), "upper")
            m.box((lx, -1.1, t1 + 0.5), (0.56, 0.02, 0.56), "door")
            for dx_, dz_ in ((0.24, 0.0), (-0.24, 0.0), (0.0, 0.24), (0.0, -0.24)):
                m.box((lx + dx_, -1.115, t1 + 0.5 + dz_), (0.05 if dx_ else 0.08, 0.03, 0.08 if dx_ else 0.05), "steel")
            for dz_ in (0.18, -0.18):
                m.rod((lx + 0.31, -1.1, t1 + 0.5 + dz_ - 0.05), (lx + 0.31, -1.1, t1 + 0.5 + dz_ + 0.05), 0.018, "steel", sides=6)
        rn = m.part("radar.1", "fore", (lx, 0, lo_), kind="fixed",
                    note="the Type 271 radar lantern: a glazed drum that does not turn, at the back of the compass platform")
        m.use(rn)
        m.lathe((lx, 0, lo_), Z, [(0.0, 1.0), (0.3, 1.0)], "upper", 28 if fine else 10, caps=(True, False))
        m.lathe((lx, 0, lo_ + 0.3), Z, [(0.0, 0.95), (1.62, 0.95)], "glass.lantern", 28 if fine else 10, caps=(False, False))
        m.lathe((lx, 0, lo_ + 1.92), Z, [(0.0, 1.0), (0.12, 1.0), (0.16, 1.03), (0.24, 0.92), (0.32, 0.72), (0.4, 0.44), (0.46, 0.14), (0.48, 0.0)],
                "upper", 28 if fine else 10, caps=(False, False))
        if fine:
            for k in range(10):                                     # the frame's posts between the panes, and its middle bar
                a = 2 * math.pi * (k + 0.5) / 10
                c = Vector((lx + math.cos(a) * 0.97, math.sin(a) * 0.97, 0))
                m.rod(c + Z * (lo_ + 0.28), c + Z * (lo_ + 1.94), 0.032, "upper", sides=4)
            m.lathe((lx, 0, lo_ + 1.1), Z, [(0.0, 0.97), (0.05, 0.97)], "upper", 28, caps=(False, False))
            m.lathe((lx, 0, lo_ + 2.38), Z, [(0.0, 0.08), (0.16, 0.06), (0.18, 0.1)], "upper", 8)
        m.use("fore")
    m.use("fore")
    yard.fire_points.append((25.4, 0.0, zB))

    # ---- the foremast, stepped close abaft the bridge and raked 3 degrees aft: a pole with a topmast, its crow's nest
    # and signal yard; the Type 286 bedstead at its head (1941-42) or the Type 291's small turning array (from 1942-11)
    mx = F(0.265) + 0.1
    mz = deck(mx) - 0.05
    MT = 21.5                                                    # (its truck, over the waterline)
    rake_ = math.radians(3.0)
    max_ = Vector((-math.sin(rake_), 0.0, math.cos(rake_)))     # (up the mast)

    def on_mast(z):
        return Vector((mx, 0.0, mz)) + max_ * ((z - mz) / math.cos(rake_))
    m.use("fore")
    m.lathe(on_mast(mz), max_, [(0.0, 0.22), (0.35, 0.21), (9.4, 0.17), (9.8, 0.13), (16.0, 0.08)], "upper", 14 if fine else 6)
    m.lathe(on_mast(mz), max_, [(0.0, 0.36), (0.25, 0.28), (0.3, 0.22)], "upper", 14 if fine else 6)                   # its coat at the deck
    feet.append((mx, 0.0, 0.3, 0.25))
    deck_blocks.append(("disc", mx, 0.0, 0.42))
    yz = 15.5
    yc_ = on_mast(yz) - X * 0.16
    m.rod(yc_ + Y * 2.6, yc_ - Y * 2.6, 0.06, "upper", rb=0.06, sides=6)                                               # the signal yard
    m.tub(on_mast(14.0) - Z * 0.95, 0.6, 1.0, "upper", sides=16 if fine else 6, floor="deck")                         # the crow's nest
    if fine:
        m.box(yc_ + X * 0.06, (0.22, 0.4, 0.32), "upper")
        for s in (-1, 1):
            for k_ in range(3):
                q_ = yc_ + Y * s * (0.9 + 0.7 * k_)
                m.rod(q_ - Z * 0.02, q_ - Z * 0.5, 0.012, "rope", sides=3)                                             # signal halyards' blocks
                m.box(q_ - Z * 0.52, (0.06, 0.05, 0.08), "steel")
        sl_ = on_mast(12.6)
        m.lathe(sl_ + X * 0.22, X, [(0.0, 0.14), (0.3, 0.14)], "steel", 10)                                          # the steaming light
        m.box(sl_ + X * 0.16, (0.24, 0.22, 0.22), "upper")
        m.lathe(on_mast(14.0) - Z * 0.97, Z, [(0.0, 0.63), (0.06, 0.63)], "upper", 16, caps=(False, False))
        for k in range(4):
            a = math.pi * 0.5 * k + math.pi / 4
            q_ = on_mast(13.05)
            m.rod(on_mast(12.45) + Vector((math.cos(a) * 0.2, math.sin(a) * 0.2, 0)), q_ + Vector((math.cos(a) * 0.55, math.sin(a) * 0.55, 0)), 0.03, "upper", sides=4)
        for s in (-1, 1):                                                                       # the rungs up her mast's after side
            rail0, rail1 = on_mast(mz + 0.4) - X * 0.25 + Y * s * 0.17, on_mast(13.0) - X * 0.16 + Y * s * 0.17
            m.rod(rail0, rail1, 0.018, "upper", sides=4)
        k = 0
        while mz + 0.6 + k * 0.32 < 12.9:
            q_ = on_mast(mz + 0.6 + k * 0.32) - X * (0.25 - 0.09 * (k * 0.32) / (12.9 - mz))
            m.rod(q_ - Y * 0.17, q_ + Y * 0.17, 0.014, "upper", sides=4)
            k += 1
        m.lathe(on_mast(MT - 0.02), Z, [(0.0, 0.1), (0.1, 0.1), (0.14, 0.05)], "upper", 10)                           # the truck
    if year >= 1941:                                             # (her 1940 fit had no radar: no part for it)
        rd = m.part("radar.2", "fore", tuple(on_mast(MT - 1.4)), axis=(0, 0, -1), kind="spin" if hedgehog else "fixed",
                    note=("the Type 291 air-warning aerial: a small array of crossed dipoles turning at the masthead" if hedgehog else
                          "the Type 286 air-warning aerial: a fixed bedstead of dipoles across the masthead, looking ahead") + " (from 1941)")
        m.use(rd)
        if hedgehog:                                             # the 291: a frame 1.8 m across of two rows of dipoles, back to back
            c_ = on_mast(MT - 1.4)
            m.lathe(c_ - Z * 0.3, Z, [(0.0, 0.12), (0.3, 0.1), (0.35, 0.14), (0.45, 0.14)], "steel", 10)
            m.rod(c_ + Z * 0.25 + Y * 0.9, c_ + Z * 0.25 - Y * 0.9, 0.03, "steel", sides=6)
            m.rod(c_ + Z * 0.85 + Y * 0.9, c_ + Z * 0.85 - Y * 0.9, 0.03, "steel", sides=6)
            for s in (-1, 1):
                m.rod(c_ + Z * 0.2 + Y * s * 0.9, c_ + Z * 0.9 + Y * s * 0.9, 0.025, "steel", sides=4)
            for k in range(4):
                yk = (k - 1.5) * 0.45
                for zk in (0.4, 0.7):
                    m.rod(c_ + Vector((0.12, yk - 0.18, zk)), c_ + Vector((0.12, yk + 0.18, zk)), 0.012, "steel", sides=4)       # (its dipoles, ahead)
                    m.rod(c_ + Vector((-0.12, yk - 0.18, zk)), c_ + Vector((-0.12, yk + 0.18, zk)), 0.012, "steel", sides=4)     # (and its reflector's, behind)
                m.rod(c_ + Vector((0.0, yk, 0.25)), c_ + Vector((0.0, yk, 0.85)), 0.012, "steel", sides=4)
        else:                                                    # the 286 bedstead: a frame 2.4 by 1.0 m of dipoles, ahead of the mast
            c_ = on_mast(MT - 2.2) + X * 0.35
            for zz in (0.0, 1.0):
                m.rod(c_ + Z * zz + Y * 1.2, c_ + Z * zz - Y * 1.2, 0.03, "steel", sides=6)
            for s in (-1, 0, 1):
                m.rod(c_ + Y * s * 1.2, c_ + Y * s * 1.2 + Z * 1.0, 0.025, "steel", sides=4)
            for zz in (0.25, 0.5, 0.75):
                for k in range(4):
                    yk = (k - 1.5) * 0.6
                    m.rod(c_ + Vector((0.08, yk - 0.24, zz)), c_ + Vector((0.08, yk + 0.24, zz)), 0.012, "steel", sides=4)
            m.rod(on_mast(MT - 2.0), c_ + Z * 0.5, 0.03, "steel", sides=4)
            m.rod(on_mast(MT - 1.5), c_ + Z * 1.0, 0.025, "steel", sides=4)
    m.use("fore")
    for hand in (PORT, STBD):                                    # two shrouds a side to the deck's edge, with their rigging screws
        for sx in (0.7, -0.9):
            foot = Vector((mx + sx, hand * (h.half_at(mx + sx) - 0.12), deck(mx + sx)))
            yard.wire(tuple(on_mast(15.2) + Y * hand * 0.13), foot + Z * 0.45, 0.022)
            if fine:
                m.rod(foot, foot + Z * 0.46, 0.035, "steel", sides=4)
                m.box(foot + Z * 0.04, (0.18, 0.1, 0.08), "steel")

    # ---- the break of her forecastle: a bulkhead with a door each side, ladders down to the main deck -----------
    zfb = deck(SB + 0.3) - 0.02                                  # (the forecastle deck at the break)
    zm = deck(SB - 0.3) - 0.02                                   # (the main deck under it)
    hb_ = h.half_at(SB + 0.1) - 0.05
    m.use(yard.half(SB))
    m.box((SB - 0.06, 0, (zm + zfb) / 2 + 0.05), (0.12, 2 * hb_, zfb - zm + 0.1), "upper")
    if fine:
        S.plating_line(m, [(SB - 0.12, -hb_), (SB - 0.12, hb_)], zm + 0.1, zfb - 0.06, [zm + 1.0], every=1.5)
        for hand in (PORT, STBD):
            m.box((SB - 0.13, hand * 1.6, zm + 0.97), (0.05, 0.72, 1.85), "door")
            m.box((SB - 0.16, hand * 1.35, zm + 1.2), (0.04, 0.08, 0.08), "steel")
            m.box((SB - 0.14, hand * 1.6, zm + 1.93), (0.07, 0.9, 0.06), "upper")
            inclined_ladder(m, (SB - 1.45, hand * 3.3, zm), (SB - 0.05, hand * 3.3, zfb), wide=0.55)
            deck_blocks.append(("box", SB - 1.6, SB + 0.05, hand * 3.3 - 0.35, hand * 3.3 + 0.35))
            S.railing(m, [(SB + 0.15, hand * 0.6, zfb), (SB + 0.15, hand * 2.95, zfb)], high=1.0, every=1.0)
    yard.rails(SB + 0.25, F(0.015), inset=0.2, every=1.6, high=1.0)            # the guard rails along the forecastle's edge: no bulwark

    # ---- amidships: the boiler-room casing with her two funnels on it (the fore one tall and thin, the after one
    # broad and lower: an Admiralty-built ship's), the gun platform between them, cowl vents, the boats abreast -----
    m.use("fore")
    c0, c1, CH = 17.9, 1.8, 1.45                                 # (the casing's fore and after ends, its half breadth)
    Zc = deck(10.0) - 0.04
    ct = yard.house(c0, c1, CH, Zc, 1.04, paint="upper", r=0.5,
                    rail=False, walls=False, part="fore")
    deck_blocks.append(("box", c1 - 0.1, c0 + 0.1, -CH - 0.1, CH + 0.1))
    if fine:
        S.plating(m, Model.round_rect(c0, c1, -CH, CH, 0.5, 3), Zc + 0.1, ct - 0.06, [], every=1.3)
        for hand in (PORT, STBD):
            for dx_ in (c0 - 1.2, c1 + 1.0):
                m.box((dx_, hand * (CH + 0.02), Zc + 0.5), (0.6, 0.05, 0.7), "door")                 # hatch doors into the boiler rooms
                m.box((dx_, hand * (CH + 0.03), Zc + 0.88), (0.72, 0.06, 0.05), "upper")
                doors_w.append((dx_, hand * CH, Zc + 0.86, hand, ("casing", hand)))

    def funnel_coat(fx_, kind):
        """Her funnels' Western Approaches patches: the fore funnel pale green over its lower half to port; the after
        funnel a pale blue panel over the fore half of its lower two thirds."""
        top_ = 11.6 if kind == 1 else 11.0

        def coat(mid, n_):
            # (each edge runs along her funnel's own rows or round it: a sloping edge across its faces would lay a stair)
            t_ = (mid.z - ct) / (top_ - ct)
            if kind == 1 and mid.y > -0.35 and t_ < 0.55:
                return "upper_g"
            if kind == 2 and mid.x > fx_ - 0.35 and t_ < 0.68:
                return "upper_b"
            return "upper"
        return coat
    fx1, fx2 = F(0.33), F(0.44)
    def funnel_mark(v_, s_):
        """A funnel's rust run: faint; darkening with little rust on her dark grey."""
        stains[_key(v_)], dark[_key(v_)] = (0.14 * s_, 0.36 * s_) if TONE == "dark" else (0.3 * s_, 0.07 * s_)
    vw_funnel(yard, fx1, ct, 11.6 - ct, 2.6, 1.7, "funnel.1", funnel_coat(fx1, 1), soot_reach=1.4, marks=funnel_mark)
    vw_funnel(yard, fx2, ct, 11.0 - ct, 4.2, 2.3, "funnel.2", funnel_coat(fx2, 2), soot_reach=1.6, marks=funnel_mark)
    yard.fire_points.append((fx1 - 1.6, 0.0, ct))
    yard.fire_points.append((fx2 + 2.4, 0.0, ct))
    # the gun platform between the funnels, 2.2 m over the main deck on four pillars: two 2-pounders en echelon (port
    # forward, starboard aft) to 1941, two 20 mm guns from 1942; ready-use lockers; a ladder up from the deck
    px0, px1, PHW = 13.6, 8.4, 2.0
    zpl = deck(11.0) + 2.2
    m.use("fore")
    m.prism(Model.round_rect(px0, px1, -PHW, PHW, 0.5, 4 if fine else 1), zpl - 0.2, zpl, "upper", top_paint="deck")
    for sx_ in (px0 - 0.3, px1 + 0.3):
        for s in (-1, 1):
            m.rod((sx_, s * 1.8, deck_at(sx_, 1.8) - 0.02), (sx_, s * 1.8, zpl - 0.19), 0.09, "upper", sides=14 if fine else 4)
            feet.append((sx_, s * 1.8, 0.13, 0.2))
            deck_blocks.append(("disc", sx_, s * 1.8, 0.16))
    if fine:
        S.plating_line(m, [(q[0], q[1]) for q in Model.round_rect(px0, px1, -PHW, PHW, 0.5, 4)] + [Model.round_rect(px0, px1, -PHW, PHW, 0.5, 4)[0]],
                       zpl - 0.19, zpl - 0.01, [], every=1.2)
        for s in (-1, 1):                                        # diagonal stays between its pillars
            m.rod((px0 - 0.3, s * 1.8, deck(px0) + 0.4), (px1 + 0.3, s * 1.8, zpl - 0.45), 0.04, "upper", sides=6)
        S.railing(m, [(px1 + 0.12, -PHW + 0.1, zpl), (px0 - 0.12, -PHW + 0.1, zpl), (px0 - 0.12, -0.42, zpl)], high=1.0, every=1.2)
        S.railing(m, [(px0 - 0.12, 0.42, zpl), (px0 - 0.12, PHW - 0.1, zpl), (px1 + 0.12, PHW - 0.1, zpl), (px1 + 0.12, -PHW + 0.1, zpl)], high=1.0, every=1.2)
        inclined_ladder(m, (px0 + 0.85, 0.0, ct), (px0 - 0.05, 0.0, zpl), wide=0.55)                    # (up from the casing's top)
    for hand, gx_ in ((PORT, px0 - 1.3), (STBD, px1 + 1.3)):
        gy_ = hand * 0.9
        if year <= 1941:
            two_pounder(gx_, gy_, zpl, -hand * 70.0)
        else:
            m.use("fore")
            m.tub((gx_, gy_, zpl), 0.85, 1.05, "upper", sides=24 if fine else 8, floor="deck")
            E.oerlikon(yard, gx_, gy_, zpl, -hand * 80.0, fine)
        locker(gx_ + (-1.25 if hand == PORT else 1.25), hand * 1.25, long=0.7, wide=0.5, high=0.7, z=zpl, part="fore")
    yard.fire_points.append((11.0, 0.0, zpl))
    # cowl vents on the casing, two forward of the platform and two abaft the after funnel, their mouths turned aft
    # and forward
    for cx_, cy_, hh, fac in ((14.3, 0.8, 1.25, 0.0), (2.55, 0.85, 1.3, 180.0)):
        for hand in (PORT, STBD):
            E.cowl_vent(yard, cx_, hand * cy_, ct - 0.02, hh, 0.3, fac)
    for vx_ in (F(0.29),):                                       # mushroom vents on the main deck by the break
        for hand in (PORT, STBD):
            E.mushroom(yard, vx_, hand * 2.6, deck_at(vx_, 2.6) - 0.02, r=0.3, high=0.85)
            feet.append((vx_, hand * 2.6, 0.25, 0.25))
            deck_blocks.append(("disc", vx_, hand * 2.6, 0.32))
    def boat(x, hand, long, beam, motor):
        """A boat on her chocks abreast the funnel, swung inboard, in her ship's grey under a dark canvas cover (the
        review of 2026-11-24: both had read as cream capsules, round-ended and covered in one smooth dome). The whaler
        is double-ended, fine at both ends, with her stem and sternpost standing over the gunwale; the motor boat has a
        square transom and her engine house standing through her covers. Each cover lies a hand below the gunwale and
        sags between the crutches of its ridge pole; her gunwale and rubbing strake stand proud and dark. Two radial
        davits at the deck's edge lean in over her, the falls down to her slings, gripes over her."""
        m_ = yard.on(x)
        zd = deck(x)
        y = hand * (h.half_at(x) - 0.55 - beam * 0.5)
        z = zd + 0.55
        depth = 0.78 if not motor else 0.95
        n_st = 17 if fine else 5
        ts = [-0.5 + (0.5 - 0.5 * math.cos(math.pi * k / (n_st - 1))) for k in range(n_st)]     # (closer at her ends)

        def half_w(t):
            if motor and t < 0:                                  # (her transom: square, 0.7 of her beam)
                return beam * 0.5 * lerp(1.0, 0.7, (-t / 0.5) ** 2)
            if motor:
                return beam * 0.5 * max(0.03, 1.0 - abs(t / 0.5) ** 2.0) ** 0.6
            return beam * 0.5 * max(0.02, 1.0 - abs(t / 0.5) ** 1.8) ** 0.9

        def sheer_of(t):
            return 0.14 * (abs(t) / 0.5) ** 2 if not motor else 0.12 * max(0.0, t / 0.5) ** 2 + 0.03 * max(0.0, -t / 0.5) ** 2

        def gunwale(t, side):
            return Vector((x + t * long, y + side * half_w(t), z + depth + sheer_of(t)))
        rings = []
        for t in ts:
            w = half_w(t)
            rings.append([Vector((x + t * long, y + w * c, z + (depth + sheer_of(t)) * s_)) for c, s_ in
                          ((1, 1.0), (0.97, 0.62), (0.82, 0.28), (0.48, 0.06), (0, 0.0), (-0.48, 0.06), (-0.82, 0.28), (-0.97, 0.62), (-1, 1.0))])
        m_.skin(rings, "upper", (bool(motor), False), closed=False)
        if not motor:
            m_.skin(rings[::-1], "upper", (False, False), closed=False, inside=True)            # (her inside, seen at her bare ends)
        # her cover: under the gunwale by a hand, over a ridge pole on two or three crutches, sagging between them
        drop = 0.07
        if motor:
            spans = [(-0.47, -0.14, (-0.47, -0.3, -0.14)), (0.2, 0.44, (0.2, 0.44))]
        else:
            spans = [(-0.43, 0.43, (-0.4, 0.0, 0.4))]
        covers = []
        for t0, t1, crutches in spans:
            nt = 13 if fine else 3
            rows = []
            for i in range(nt):
                t = t0 + (t1 - t0) * i / (nt - 1)
                cs = sorted(crutches)
                j = max(0, min(len(cs) - 2, max(k for k in range(len(cs)) if cs[k] <= t + 1e-9) if t >= cs[0] else 0))
                q = min(max((t - cs[j]) / max(cs[j + 1] - cs[j], 1e-6), 0.0), 1.0)
                sag = 0.07 * math.sin(math.pi * q) ** 1.5
                w = half_w(t) - 0.03
                edge_z = z + depth + sheer_of(t) - drop
                ridge_z = edge_z + min(0.24, 0.13 * beam) - sag
                row = []
                for c in (-1.0, -0.66, -0.33, 0.0, 0.33, 0.66, 1.0) if fine else (-1.0, 0.0, 1.0):
                    lift_ = (1.0 - abs(c)) ** 0.75
                    row.append(Vector((x + t * long, y + c * w, edge_z + (ridge_z - edge_z) * lift_ - 0.025 * (1.0 - lift_) * abs(c) * (1.0 - abs(c)) * 4.0)))
                rows.append(row)
            m_.sheet(rows, "canvas", Z)
            covers.append((t0, t1, rows))
            if fine:
                for tc in crutches:                              # (the crutches: their heads show through the cover)
                    m_.rod((x + tc * long, y, z + depth * 0.4), (x + tc * long, y, z + depth + sheer_of(tc) - drop + min(0.24, 0.13 * beam) + 0.015), 0.025, "gear", sides=6)

        def cover_z(t, c):
            for t0, t1, rows in covers:
                if t0 <= t <= t1:
                    i = min(int((t - t0) / (t1 - t0) * (len(rows) - 1) + 0.5), len(rows) - 1)
                    row = rows[i]
                    j = min(int((c + 1.0) / 2.0 * (len(row) - 1) + 0.5), len(row) - 1)
                    return row[j].z
            return z + depth + sheer_of(t)
        if fine:
            # her gunwale and rubbing strake: tubes along her, proud and dark
            def tube(path, r, paint, sides=6):
                rings_ = []
                for k, p in enumerate(path):
                    d = (path[min(k + 1, len(path) - 1)] - path[max(k - 1, 0)]).normalized()
                    a_ = d.cross(Z).normalized() if abs(d.z) < 0.95 else X
                    b_ = a_.cross(d).normalized()
                    rings_.append([p + (a_ * math.cos(2 * math.pi * j / sides) + b_ * math.sin(2 * math.pi * j / sides)) * r for j in range(sides)])
                m_.skin(rings_, paint, (True, True))
            t_lo = ts[0] if motor else ts[1]
            gts = [t for t in ts if t_lo <= t <= ts[-2]]
            for side in (-1.0, 1.0):
                tube([gunwale(t, side) + Z * 0.015 for t in gts], 0.032, "gear")
                tube([gunwale(t, side) - Z * 0.2 + Vector((0, side * 0.035, 0)) for t in gts], 0.028, "gear")
            if not motor:                                        # her stem and sternpost, standing over the gunwale
                for t, way in ((0.5, 1.0), (-0.5, -1.0)):
                    foot = Vector((x + t * long - way * 0.06, y, z + 0.05))
                    head = Vector((x + t * long + way * 0.02, y, z + depth + sheer_of(t) + 0.12))
                    m_.rod(foot, head, 0.035, "upper", sides=6)
                    m_.ball(head, 0.036, "gear", 8, 4)
                for t in (-0.18, 0.12):                          # (her thwarts' knees just showing at the gunwale)
                    for side in (-1.0, 1.0):
                        m_.box(gunwale(t, side) - Vector((0, side * 0.05, 0.05)), (0.06, 0.05, 0.1), "gear")
            else:                                                # her transom's capping, dark
                tube([gunwale(-0.5, -1.0) + Z * 0.015, gunwale(-0.5, 1.0) + Z * 0.015], 0.032, "gear")
            if motor:                                            # her engine house, standing through her covers, and its windows
                ex_ = x + 0.03 * long
                ez0 = z + depth - 0.1
                m_.box((ex_, y, ez0 + 0.34), (long * 0.3, beam * 0.62, 0.68), "upper")
                m_.box((ex_, y, ez0 + 0.7), (long * 0.32, beam * 0.68, 0.05), "roof")
                for s_ in (-1, 1):
                    for dx_ in (-0.32, 0.32):
                        m_.box((ex_ + dx_ * long * 0.3, y + s_ * beam * 0.312, ez0 + 0.45), (long * 0.08, 0.03, 0.2), "glass")
                m_.box((ex_ + long * 0.152, y, ez0 + 0.45), (0.03, beam * 0.4, 0.2), "glass")
                m_.rod((ex_ - 0.17 * long, y + beam * 0.2, ez0 + 0.6), (ex_ - 0.17 * long, y + beam * 0.2, ez0 + 1.05), 0.05, "steel", sides=6)    # her exhaust
            for t in (-0.3, 0.3):                                # her chocks
                m_.box((x + t * long, y, zd + 0.25), (0.3, beam * 0.8, 0.5), "upper")
        else:
            if motor:
                m_.box((x + 0.03 * long, y, z + depth + 0.24), (long * 0.3, beam * 0.62, 0.68), "upper")
        y_post = hand * (h.half_at(x) - 0.25)
        apart = long * 0.72
        top_ = z + depth + 1.3
        for dxs in (-0.5, 0.5):
            dx_ = x + dxs * apart
            R = abs(y_post - y)
            pts = [Vector((dx_, y_post, zd - 0.02)), Vector((dx_, y_post, top_ - R))]
            for k in range(1, 7 if fine else 3):
                aa = math.radians(90.0 * k / (6 if fine else 2))
                pts.append(Vector((dx_, y_post - hand * (R - R * math.cos(aa)), top_ - R + R * math.sin(aa))))
            for p, q in zip(pts, pts[1:]):
                m_.rod(p, q, 0.09, "upper", sides=10 if fine else 4)
            if fine:
                m_.box((dx_, y_post, zd + 0.06), (0.42, 0.42, 0.12), "upper")
                head = pts[-1]
                m_.box(head - Z * 0.2, (0.12, 0.1, 0.18), "steel")
                t_sl = (dx_ - dxs * 0.25 - x) / long
                sling = Vector((dx_ - dxs * 0.25, y, cover_z(t_sl, 0.0) + 0.06))
                m_.rod(head - Z * 0.28, sling, 0.018, "rope", sides=3, caps=(False, False), smooth=False)
                m_.box(sling, (0.12, 0.08, 0.16), "steel")
        if fine:                                                 # her gripes over the cover
            for t in (-0.22, 0.22):
                arc = [Vector((x + t * long, y + hand * (half_w(t) + 0.02) * (1.0 - j / 3.0), 0)) for j in range(7)]
                arc = [Vector((q.x, q.y, cover_z(t, (q.y - y) / max(half_w(t), 0.05)) + 0.02 if abs(q.y - y) < half_w(t) - 0.02
                               else z + depth + sheer_of(t) + 0.05)) for q in arc]
                for a, b in zip(arc, arc[1:]):
                    m_.rod(a, b, 0.014, "rope", sides=3, caps=(False, False), smooth=False)
                m_.rod(arc[0], Vector((arc[0].x, arc[0].y, zd + 0.02)), 0.014, "rope", sides=3, caps=(False, False), smooth=False)
                m_.rod(arc[-1], Vector((arc[-1].x, y - hand * beam * 0.55, zd + 0.02)), 0.014, "rope", sides=3, caps=(False, False), smooth=False)
        feet.append((x, y, 0.0, 0.0))
        return y
    BOATS = ((5.2, STBD, 8.2, 1.85, False), (5.0, PORT, 7.6, 2.0, True))      # (the 27 ft whaler to starboard, the 25 ft motor boat to port)
    for bx_, bh_, bl_, bb_, mot_ in BOATS:
        by_ = boat(bx_, bh_, bl_, bb_, mot_)
        deck_blocks.append(("box", bx_ - bl_ * 0.5, bx_ + bl_ * 0.5, by_ - bb_ * 0.5, by_ + bb_ * 0.5))

    # ---- abaft the funnels: the triple torpedo tubes, the torpedo davit's stump, the searchlight tower, the
    # 12-pounder on its bandstand, the mainmast --------------------------------------------------------------------
    tx_ = F(0.52)
    if year <= 1943:
        tubes_ = [triple_tubes("tubes.1", tx_, deck(tx_) - 0.02)]
        feet.append((tx_, 0.0, 1.15, 0.3))
        deck_blocks.append(("disc", tx_, 0.0, 1.2))
    else:
        # (1944: the forward tubes landed for a low platform with two more 20 mm in tubs, a ladder up its after edge)
        tubes_ = []
        pz0, pz1, PLL, PLW = deck(tx_) - 0.02, deck(tx_) + 0.95, 1.6, 2.15
        m.use(yard.half(tx_))
        m.prism(Model.round_rect(tx_ + PLL, tx_ - PLL, -PLW, PLW, 0.35, 3 if fine else 1), pz0, pz1, "upper", top_paint="deck")
        if fine:
            S.plating(m, Model.round_rect(tx_ + PLL, tx_ - PLL, -PLW, PLW, 0.35, 3), pz0 + 0.08, pz1 - 0.06, [], every=1.2)
            S.railing(m, [(tx_ - PLL + 0.12, -0.4, pz1), (tx_ - PLL + 0.12, -PLW + 0.12, pz1), (tx_ + PLL - 0.12, -PLW + 0.12, pz1),
                          (tx_ + PLL - 0.12, PLW - 0.12, pz1), (tx_ - PLL + 0.12, PLW - 0.12, pz1), (tx_ - PLL + 0.12, 0.4, pz1)], high=1.0, every=1.0)
            inclined_ladder(m, (tx_ - PLL - 0.95, 0.0, deck(tx_ - PLL - 0.95)), (tx_ - PLL + 0.05, 0.0, pz1), wide=0.55)
        for hand in (PORT, STBD):
            m.use(yard.half(tx_))
            m.tub((tx_ + 0.1, hand * 1.0, pz1), 0.85, 1.05, "upper", sides=24 if fine else 8, floor="deck")
            E.oerlikon(yard, tx_ + 0.1, hand * 1.0, pz1, -hand * 50.0, fine)
        locker(tx_ - 1.0, 0.0, long=0.7, wide=0.5, high=0.7, z=pz1, part=yard.half(tx_))
        feet.append((tx_, 0.0, 0.0, 0.0))
        deck_blocks.append(("box", tx_ - PLL - 1.1, tx_ + PLL + 0.1, -PLW - 0.1, PLW + 0.1))
    yard.fire_points.append((tx_, 0.0, deck(tx_)))
    sx_ = F(0.55)                                                # (the stump of her torpedo davit, by the port deck edge)
    sy_ = h.half_at(sx_) - 0.55
    m.use(yard.half(sx_))
    m.lathe((sx_, sy_, deck_at(sx_, sy_) - 0.02), Z, [(0.0, 0.32), (0.06, 0.32), (0.1, 0.18), (1.6, 0.15), (1.7, 0.17), (1.75, 0.12)], "upper", 14 if fine else 6)
    if fine:
        m.rod((sx_, sy_, deck_at(sx_, sy_) + 1.7), (sx_ - 0.6, sy_ - 0.35, deck_at(sx_, sy_) + 2.15), 0.09, "upper", sides=10)
        m.box((sx_ - 0.62, sy_ - 0.36, deck_at(sx_, sy_) + 2.05), (0.12, 0.1, 0.16), "steel")
    feet.append((sx_, sy_, 0.35, 0.25))
    deck_blocks.append(("disc", sx_, sy_, 0.36))
    # the searchlight tower: a plated trunk with a ladder up its after face, a square platform at 5.6 m with rails,
    # the 20-inch searchlight on its pedestal
    slx, ST_ = -7.1, 0.35                                        # (a slim trunk: her tubes' trainer's hood clears its fore face, and in
    zs0, zsl = deck(slx) - 0.03, 5.6                             #  1939 the after tubes' muzzles its after face)
    m.use(yard.half(slx))
    yard.house(slx + ST_, slx - ST_, ST_, zs0, zsl - 0.2 - zs0, r=0.1, rail=False, walls=False, top="upper", part=yard.half(slx))
    m.prism(Model.round_rect(slx + 1.5, slx - 1.5, -1.5, 1.5, 0.25, 3 if fine else 1), zsl - 0.2, zsl, "upper", top_paint="deck")
    if fine:
        S.plating(m, Model.round_rect(slx + ST_, slx - ST_, -ST_, ST_, 0.1, 3), zs0 + 0.1, zsl - 0.3, [zs0 + 1.3], every=1.2)
        for s in (-1, 1):
            for x_ in (slx + 0.28, slx - 0.28):                  # its brackets under the platform, out to its sides
                m.rod((x_, s * (ST_ + 0.02), zsl - 1.2), (x_, s * 1.35, zsl - 0.21), 0.05, "upper", sides=6)
        S.railing(m, [(slx - 0.32, 1.38, zsl), (slx - 1.38, 1.38, zsl), (slx - 1.38, -1.38, zsl), (slx + 1.38, -1.38, zsl), (slx + 1.38, 1.38, zsl),
                      (slx + 0.32, 1.38, zsl)], high=1.0, every=0.95)
        S.ladder(m, (slx, 1.56, deck_at(slx, 1.56) - 0.02), zsl - 0.02, (0, 1, 0), wide=0.45)      # (up its port side, clear of the tubes)
        m.box((slx, -ST_ - 0.02, zs0 + 0.95), (0.5, 0.05, 1.6), "door")
    lt = Vector((slx + 0.2, 0.0, zsl))
    m.lathe(lt, Z, [(0.0, 0.32), (0.05, 0.32), (0.1, 0.18), (0.7, 0.15)], "upper", 14 if fine else 6)
    for s in (-1, 1):
        m.box(lt + Vector((0, s * 0.42, 0.95)), (0.12, 0.06, 0.55), "upper")
    m.lathe(lt + Vector((-0.45, 0, 1.05)), X, [(0.0, 0.0), (0.0, 0.34), (0.1, 0.38), (0.75, 0.38), (0.8, 0.4), (0.86, 0.4)], "upper", 24 if fine else 8)
    m.disc(lt + Vector((0.415, 0, 1.05)), X, 0.36, "glass", 24 if fine else 8)
    if fine:
        m.lathe(lt + Vector((-0.3, 0, 1.42)), Z, [(0.0, 0.1), (0.18, 0.08), (0.24, 0.12), (0.28, 0.0)], "upper", 10)      # its chimney
        m.rod(lt + Vector((-0.45, 0, 1.05)), lt + Vector((-0.75, 0, 0.95)), 0.03, "steel", sides=6)                       # its training handle
    feet.append((slx, 0.0, 0.45, 0.25))
    deck_blocks.append(("box", slx - 0.45, slx + 0.45, -0.45, 1.85))
    # the 12-pounder: on a plated bandstand 1.4 m high, rails round its edge, a ladder up its after side, lockers
    gq = F(0.62)
    zq = deck(gq) + 1.4
    RQ = 1.65
    if year <= 1939:
        # (her fit to 1940-05: the after tubes here, as built; a little forward of the 12-pounder's place and 0.4 m
        #  shorter over their saddle, so that their muzzles clear the searchlight's trunk and the trainer's hood her
        #  mainmast, stepped aft against the deckhouse in this fit)
        tq = gq + 0.3
        tubes_.append(triple_tubes("tubes.2", tq, deck(tq) - 0.02, long=7.0))
        feet.append((tq, 0.0, 1.15, 0.3))
        deck_blocks.append(("disc", tq, 0.0, 1.2))
        yard.fire_points.append((tq, 0.0, deck(tq)))
    if year >= 1940:
        m.use(yard.half(gq))
        m.lathe((gq, 0, deck(gq) - 0.05), Z, [(0.0, RQ), (zq - deck(gq) + 0.05, RQ)], "upper", 40 if fine else 10, caps=(False, False))
        m.disc((gq, 0, zq), Z, RQ, "deck", 40 if fine else 10)
        if fine:
            m.lathe((gq, 0, zq - 0.02), Z, [(0.0, RQ + 0.05), (0.04, RQ + 0.05)], "upper", 40, caps=(False, False))
            S.plating_line(m, [(gq + (RQ + 0.005) * math.cos(math.radians(a)), (RQ + 0.005) * math.sin(math.radians(a))) for a in range(-180, 181, 12)],
                           deck(gq) + 0.05, zq - 0.06, [deck(gq) + 0.7], every=1.2)
            S.railing(m, [(gq + (RQ - 0.08) * math.cos(math.radians(a)), (RQ - 0.08) * math.sin(math.radians(a)), zq) for a in range(-155, 156, 20)], high=0.9, every=0.8)
            S.ladder(m, (gq - RQ - 0.05, 0.0, deck(gq)), zq, (-1, 0, 0), wide=0.45)
            m.box((gq + 0.9, 0, deck(gq) + 0.75), (0.05, 0.6, 1.2), "door")                                         # (into the bandstand's magazine)
        twelve_pounder(gq, zq)
        GUN_RINGS.append((gq, zq, 0.8, 1.45))
        deck_blocks.append(("disc", gq, 0.0, RQ + 0.1))
        deck_blocks.append(("box", gq - RQ - 0.4, gq - RQ + 0.1, -0.35, 0.35))
        feet.append((gq, 0.0, 0.0, 0.0))
        yard.fire_points.append((gq, 0.0, zq))
        for hand in (PORT, STBD):
            locker(gq - 0.2, hand * 2.6, long=0.8, wide=0.55, high=0.8)
    # the mainmast: a short pole carrying her W/T aerials' spreader; from 1943-06 an HF/DF birdcage on its head
    # (`radar.3`, her file's `fits`)
    mmx = F(0.655) if year >= 1940 else F(0.67) + 0.3
    mmz = deck(mmx) - 0.03
    m.use(yard.half(mmx))
    m.lathe((mmx, 0, mmz), Z, [(0.0, 0.17), (0.3, 0.16), (8.0, 0.12), (12.1 - mmz + 3.0, 0.07)], "upper", 12 if fine else 6)
    m.lathe((mmx, 0, mmz), Z, [(0.0, 0.3), (0.22, 0.24), (0.26, 0.17)], "upper", 12 if fine else 6)
    m.rod((mmx - 0.12, 1.8, 12.6), (mmx - 0.12, -1.8, 12.6), 0.05, "upper", rb=0.05, sides=6)
    feet.append((mmx, 0.0, 0.25, 0.25))
    deck_blocks.append(("disc", mmx, 0.0, 0.35))
    # the gaff on the mast's after side at 12 m: a spar 2.2 m long raked up 30 degrees, its jaw round the mast, a block
    # at its peak and the ensign's halyard down to a cleat on the mast; at sea the White Ensign flies from its peak
    gj = Vector((mmx - 0.11, 0.0, 12.0))
    ga = Vector((-math.cos(math.radians(30.0)), 0.0, math.sin(math.radians(30.0))))
    gp = gj + ga * 2.2
    m.rod(gj, gp, 0.045, "upper", rb=0.03, sides=8 if fine else 4)
    if fine:
        for s in (-1, 1):                                        # (its jaw: two cheeks either side of the mast)
            m.box((mmx + 0.02, s * 0.12, 12.0), (0.32, 0.03, 0.12), "upper", pitch=-30.0)
        m.lathe(gp, ga, [(0.0, 0.03), (0.04, 0.045), (0.08, 0.0)], "upper", 8)
        blk = gp + Vector((0.0, 0.0, -0.13))                    # (the peak block, hung under its end)
        m.rod(gp - Z * 0.02, blk, 0.012, "steel", sides=4)
        m.lathe(blk - Z * 0.06, Z, [(0.0, 0.0), (0.02, 0.05), (0.1, 0.05), (0.12, 0.0)], "steel", 8)
        cleat = Vector((mmx - 0.15, 0.0, mmz + 1.3 if year >= 1940 else 6.2))
        m.rod(blk - Z * 0.06 + X * 0.03, cleat + X * 0.02, 0.008, "rope", sides=3, caps=(False, False), smooth=False)
        m.rod(blk - Z * 0.06 - X * 0.03, cleat - X * 0.02 + Z * 0.08, 0.008, "rope", sides=3, caps=(False, False), smooth=False)
        m.box(cleat, (0.05, 0.18, 0.04), "steel")
    m.socket("ensign", tuple(blk - Z * 0.12 if fine else gp), (-1, 0, 0), yard.half(mmx),
             "the White Ensign flies from the peak of the gaff on her mainmast (at sea; in harbour from the staff on her stern)")
    if fine:
        m.box((mmx - 0.08, 0, 12.6), (0.2, 0.34, 0.26), "upper")
        for s in (-1, 1):
            m.lathe((mmx - 0.12, s * 1.75, 12.6), Y * s, [(0.0, 0.06), (0.1, 0.06)], "steel", 6)       # (the aerials' insulators)
        m.lathe((mmx, 0, 14.98), Z, [(0.0, 0.09), (0.08, 0.09), (0.12, 0.04)], "upper", 10)
        for hand in (PORT, STBD):
            foot = Vector((mmx - 0.9, hand * (h.half_at(mmx - 0.9) - 0.12), deck(mmx - 0.9)))
            yard.wire((mmx, hand * 0.1, 12.4), foot + Z * 0.45, 0.02)
            m.rod(foot, foot + Z * 0.46, 0.035, "steel", sides=4)
            k = 0
        while mmz + 0.5 + k * 0.32 < 12.3:                       # its rungs
            q_ = Vector((mmx - 0.2, 0.0, mmz + 0.5 + k * 0.32))
            m.rod(q_ - Y * 0.16, q_ + Y * 0.16, 0.014, "upper", sides=4)
            k += 1
        for s in (-1, 1):
            m.rod((mmx - 0.2, s * 0.16, mmz + 0.3), (mmx - 0.2, s * 0.16, 12.3), 0.016, "upper", sides=4)
    hf = None
    if hedgehog:
        hf = m.part("radar.3", yard.half(mmx), (mmx, 0, 15.0), kind="fixed",
                    note="the HF/DF birdcage (FH4) on the mainmast's head: fitted from 1943-06 (her file's `fits`)")
        m.use(hf)
        m.lathe((mmx, 0, 14.95), Z, [(0.0, 0.06), (1.95, 0.045)], "upper", 8 if fine else 4)
        if fine:
            for zc_, r_ in ((15.6, 0.48), (16.15, 0.5), (16.7, 0.48)):
                S.hoop(m, (mmx, 0, zc_), Z, r_, 0.018, "upper", sides=16)
            for k in range(8):
                a = 2 * math.pi * k / 8
                m.rod((mmx + math.cos(a) * 0.48, math.sin(a) * 0.48, 15.6), (mmx + math.cos(a) * 0.48, math.sin(a) * 0.48, 16.7), 0.012, "upper", sides=3)
                m.rod((mmx + math.cos(a) * 0.08, math.sin(a) * 0.08, 15.6), (mmx + math.cos(a) * 0.48, math.sin(a) * 0.48, 15.6), 0.012, "upper", sides=3)
        else:
            m.lathe((mmx, 0, 15.6), Z, [(0.0, 0.48), (1.1, 0.48)], "upper", 6)
        m.use(yard.half(mmx))

    # ---- the after deckhouse with X gun on its roof facing aft, Carley floats on its sides ----------------------
    ah0, ah1, AH = F(0.67), F(0.77), 2.3
    Za = deck(-21.0) - 0.04
    za_top = 5.1

    def aft_paint(mid, n_):
        return "upper"
    m.use("aft")
    yard.house(ah0, ah1, AH, Za, za_top - Za, paint=aft_paint, r=0.5, top="deck", rail=False, walls=False, part="aft")
    deck_blocks.append(("box", ah1 - 0.1, ah0 + 0.1, -AH - 0.1, AH + 0.1))
    floats_x = (-18.3, -20.6, -22.9)
    if fine:
        S.plating(m, Model.round_rect(ah0, ah1, -AH, AH, 0.5, 3), Za + 0.1, za_top - 0.06, [Za + 1.15], every=1.35)
        for hand in (PORT, STBD):
            m.box((ah0 - 0.85, hand * (AH + 0.02), Za + 0.98), (0.75, 0.05, 1.85), "door")
            m.box((ah0 - 0.6, hand * (AH + 0.05), Za + 1.0), (0.08, 0.04, 0.08), "steel")
            m.box((ah0 - 0.85, hand * (AH + 0.03), Za + 1.94), (0.95, 0.07, 0.06), "upper")
            doors_w.append((ah0 - 0.85, hand * AH, Za + 1.92, hand, ("after", hand)))
            for sx in (-24.3, -25.15):
                E.wall_scuttle(m, (sx, hand * AH, Za + 1.55), (0, hand, 0), aft_paint(Vector((sx, hand * AH, 4.0)), Vector((0, hand, 0))), r=0.14)
                holes_w.append((sx, hand * AH, Za + 1.33, hand, ("after", hand)))
            for fx_ in floats_x:
                carley(m, (fx_, hand * (AH + 0.13), Za + 1.1), (0, hand, 0), long=2.0, wide=0.95,
                       wall_paint=aft_paint(Vector((fx_, hand * AH, 4.0)), Vector((0, hand, 0))))
            m.box((ah1 - 0.02, hand * 1.2, Za + 0.98), (0.05, 0.75, 1.85), "door")                     # (a door in its after end)
            S.railing(m, [(ah0 - 0.12, -0.95 if hand == PORT else -1.65, za_top), (ah0 - 0.12, hand * (AH - 0.1), za_top), (ah1 + 0.12, hand * (AH - 0.1), za_top),
                          (ah1 + 0.12, hand * 0.3, za_top)], high=1.0, every=1.3)
        inclined_ladder(m, (ah0 + 1.3, -1.3, deck_at(ah0 + 1.3, 1.3)), (ah0 - 0.05, -1.3, za_top), wide=0.55)        # (up its fore end, to starboard)
    deck_blocks.append(("box", ah0, ah0 + 1.45, -1.65, -0.95))
    locker(ah0 - 1.6, 1.4, z=za_top, part="aft")
    locker(ah0 - 1.6, -1.4, z=za_top, part="aft")
    gxX = F(0.73)
    vw_gun(m, yard, gxX, za_top, "X", True, fine, mains, stains, dark, part0="aft")
    GUN_RINGS.append((gxX, za_top, 1.15, 1.7))
    yard.fire_points.append((gxX, 0.0, za_top))
    yard.fire_points.append((-18.0, 0.0, Za + 0.3))

    # ---- the quarterdeck: throwers at the deck's edges with their reload racks, Y gun (1940) or a stowage rack of
    # charges in its place (from 1941), the hatches, the two rails over her counter, the smoke canister --------------
    TX = [F(0.80), F(0.86)] if year >= 1941 else [F(0.80)]
    for hand in (PORT, STBD):
        for k, tx in enumerate(reversed(TX)):                    # (named from aft, as the frigate's and the corvette's are)
            E.thrower(yard, tx, hand, "depth.thrower." + ("port" if hand == PORT else "starboard") + ("" if k == 0 else f".{k + 1}"), fine)
            feet.append((tx, hand * (h.half_at(tx) - 0.7), 0.45, 0.3))
            feet.append((tx + 0.9, hand * (h.half_at(tx) - 0.85), 0.07, 0.22))
    if year >= 1941:
        RACKS = [(F(0.78) - 0.2, TX[0] + 0.75), (TX[0] - 0.75, TX[1] + 0.75), (TX[1] - 0.75, F(0.895) + 0.3)]
    else:
        RACKS = [(F(0.78) - 0.2, TX[0] + 0.75), (TX[0] - 0.75, F(0.87))]
    for hand in (PORT, STBD):
        for r0, r1 in RACKS:
            E.rack(yard, r0, r1, hand, fine)
            ya_ = hand * (h.half_at((r0 + r1) * 0.5) - 0.42)
            deck_blocks.append(("box", r1 - 0.1, r0 + 0.1, ya_ - 0.25, ya_ + 0.25))
    gxY = F(0.84)
    if gun_y:
        ztY = deck(gxY) + 0.4
        m.use("aft")
        m.lathe((gxY, 0, deck(gxY) - 0.3), Z, [(0.0, 1.75), (ztY - deck(gxY) + 0.3, 1.75)], "upper", 40 if fine else 10, caps=(False, False))
        m.disc((gxY, 0, ztY), Z, 1.75, "deck", 40 if fine else 10)
        if fine:
            m.lathe((gxY, 0, ztY - 0.02), Z, [(0.0, 1.8), (0.04, 1.8)], "upper", 40, caps=(False, False))
            for s in (-1, 1):
                m.box((gxY + 1.85, s * 0.5, deck(gxY + 1.85) + 0.1), (0.3, 0.55, 0.2), "upper")
        vw_gun(m, yard, gxY, ztY, "Y", True, fine, mains, stains, dark, part0="aft")
        GUN_RINGS.append((gxY, ztY, 1.15, 1.7))
        deck_blocks.append(("disc", gxY, 0.0, 1.85))
        deck_blocks.append(("box", gxY + 1.6, gxY + 2.05, -0.85, 0.85))
        yard.fire_points.append((gxY, 0.0, ztY))
    else:
        # the stowage rack in Y gun's place: a steel frame on the middle line, two rows of six charges lying athwart
        # her in each of two tiers, chocked, with a tarpaulin rolled along its top
        m.use("aft")
        zr_ = deck(gxY) - 0.02
        for s in (-1, 1):
            for zz in (0.06, 0.55, 1.04):
                m.box((gxY, s * 0.38, zr_ + zz), (3.3, 0.06, 0.05), "upper")
            for k in range(5):
                m.box((gxY - 1.6 + k * 0.8, s * 0.38, zr_ + 0.55), (0.06, 0.06, 1.1), "upper")
        for k in range(5):
            m.box((gxY - 1.6 + k * 0.8, 0.0, zr_ + 0.06), (0.06, 0.82, 0.05), "upper")
        for tier in (0, 1):
            for k in range(6):
                cx = gxY + (k - 2.5) * 0.53
                E.charge(m, (cx, 0.0, zr_ + 0.33 + tier * 0.49), Y, sides=12 if fine else 6)
        if fine:
            m.rod((gxY - 1.6, 0.0, zr_ + 1.18), (gxY + 1.6, 0.0, zr_ + 1.18), 0.09, "canvas", sides=10)
        feet.append((gxY, 0.0, 0.0, 0.0))
        deck_blocks.append(("box", gxY - 1.75, gxY + 1.75, -0.55, 0.55))
        yard.fire_points.append((gxY, 0.0, zr_ + 0.5))

    def hatch(cx_, cy_, long_, wide_, high_, n_dogs):
        m.use(yard.half(cx_))
        zh = deck_at(cx_, cy_) - 0.02
        m.box((cx_, cy_, zh + high_ * 0.5), (long_, wide_, high_), "upper")                                    # the coaming
        m.box((cx_, cy_, zh + high_ + 0.03), (long_ + 0.1, wide_ + 0.1, 0.06), "roof")                         # the lid
        if fine:
            m.box((cx_, cy_, zh + 0.06), (long_ + 0.08, wide_ + 0.08, 0.04), "upper")
            for k in range(n_dogs):
                t = (k + 0.5) / n_dogs - 0.5
                for s in (-1, 1):
                    q = Vector((cx_ + t * long_ * 0.9, cy_ + s * (wide_ * 0.5 + 0.035), zh + high_ - 0.04))
                    m.box(q, (0.05, 0.04, 0.12), "steel")
                    m.box(q + Vector((0.0, s * 0.01, 0.08)), (0.09, 0.05, 0.03), "steel")
            for s in (-1, 1):
                q = Vector((cx_ + s * (long_ * 0.5 + 0.035), cy_, zh + high_ - 0.04))
                m.box(q, (0.04, 0.05, 0.12), "steel")
            for t in (-0.3, 0.3):
                q = Vector((cx_ - long_ * 0.5 - 0.06, cy_ + t * wide_, zh + high_ + 0.02))
                m.rod(q - Y * 0.08, q + Y * 0.08, 0.025, "steel", sides=8)
            m.box((cx_ + long_ * 0.3, cy_, zh + high_ + 0.08), (0.05, 0.3, 0.03), "steel")
        feet.append((cx_, cy_, max(long_, wide_) * 0.5 + 0.05, 0.3))
        deck_blocks.append(("box", cx_ - long_ * 0.5 - 0.1, cx_ + long_ * 0.5 + 0.1, cy_ - wide_ * 0.5 - 0.1, cy_ + wide_ * 0.5 + 0.1))

    def escape(cx_, cy_):
        m.use(yard.half(cx_))
        zh = deck_at(cx_, cy_) - 0.02
        m.lathe((cx_, cy_, zh), Z, [(0.0, 0.36), (0.04, 0.36), (0.06, 0.3), (0.28, 0.3)], "upper", 20 if fine else 8)
        m.lathe((cx_, cy_, zh + 0.28), Z, [(0.0, 0.34), (0.04, 0.34), (0.06, 0.3), (0.09, 0.0)], "roof", 20 if fine else 8)
        if fine:
            m.rod((cx_, cy_, zh + 0.37), (cx_, cy_, zh + 0.45), 0.02, "steel", sides=6)
            m.lathe((cx_, cy_, zh + 0.45), Z, [(0.0, 0.15), (0.025, 0.15)], "steel", 14, caps=(False, False))
            for k in range(3):
                a_ = math.radians(120.0 * k)
                m.rod((cx_, cy_, zh + 0.46), (cx_ + 0.15 * math.cos(a_), cy_ + 0.15 * math.sin(a_), zh + 0.46), 0.012, "steel", sides=4)
            m.rod((cx_ - 0.36, cy_ - 0.1, zh + 0.25), (cx_ - 0.36, cy_ + 0.1, zh + 0.25), 0.022, "steel", sides=6)
        feet.append((cx_, cy_, 0.4, 0.25))
        deck_blocks.append(("disc", cx_, cy_, 0.42))
    hatch(F(0.785), 0.0, 1.45, 1.15, 0.38, 4)                    # (the depth-charge magazine, close abaft the deckhouse)
    hatch(F(0.925), 0.0, 0.95, 0.95, 0.32, 3)                    # (the steering gear, between the rails)
    escape(F(0.815), -1.5)
    escape(F(0.885), 1.6)
    if gun_y:
        escape(F(0.81), 1.5)

    # her two rails: open troughs sloping down aft over her counter, 1.4 m either side of her middle line, each with
    # a row of charges and a hinged trap at its end
    def edge_x(y):
        """How far aft her deck reaches at y out from her middle line."""
        x = -L * 0.5
        while x < -L * 0.4 and h.half_at(x) < abs(y) + 1e-3:
            x += 0.05
        return x
    m.use("aft")
    RY = 1.4
    xa = F(0.90)
    xr_end = edge_x(RY) - 0.35
    for k, hand in enumerate((PORT, STBD)):
        y = hand * RY
        A = Vector((xa, y, deck(xa) + 0.7))
        B = Vector((xr_end, y, deck(edge_x(RY) + 0.05) + 0.12))
        run = B - A
        up = run.cross(Y).normalized()
        if up.z < 0:
            up = -up
        hw = 0.37
        plate(m, [A + Y * hw, B + Y * hw, B - Y * hw, A - Y * hw], 0.04, "upper")
        for s in (-1, 1):
            plate(m, [A + Y * s * hw, B + Y * s * hw, B + Y * s * hw + up * 0.24, A + Y * s * hw + up * 0.24], 0.03, "upper")
        legs = 6 if fine else 2
        for i in range(legs + 1):
            p = A.lerp(B, i / legs)
            if h.half_at(p.x) < RY + hw + 0.2:
                continue
            zd = deck_at(p.x, p.y)
            for s in (-1, 1):
                m.rod(Vector((p.x, y + s * (hw - 0.05), zd - 0.02)), p + Y * s * (hw - 0.05) - up * 0.02, 0.045, "upper", sides=6 if fine else 4)
            feet.append((p.x, y, 0.1, 0.18))
        m.box(B + up * 0.2 - run.normalized() * 0.05, (0.06, hw * 2, 0.35), "steel", pitch=-math.degrees(math.atan2(run.z, -run.x)))   # the trap at its end
        if fine:
            m.rod(A + up * 0.5 + Y * hw, A + up * 0.5 - Y * hw, 0.03, "upper", sides=6)                                           # the stop at its head
            m.rod(B + up * 0.38 - run.normalized() * 0.3, B + up * 0.9 - run.normalized() * 0.5, 0.025, "steel", sides=6)          # the trap's lever
        n = int((run.length - 0.85) / 0.75) + 1 if fine else 3
        for i in range(n):
            t = (0.4 + i * 0.75) / run.length
            if t > 0.95:
                break
            charge(m, A.lerp(B, t) + up * 0.245, Y, sides=12 if fine else 6)
        m.socket(f"depth.{k + 1}", B + up * 0.3, (-1, 0, 0), "aft", "a depth charge rolls off the stern here, from her rail's trap, outboard of her counter")
        deck_blocks.append(("box", xr_end - 0.1, xa + 0.2, y - 0.5, y + 0.5))
    # the smoke-making apparatus on the middle line between the rails: a canister on its stand, its valve and pipe
    smx = F(0.96)
    zsm = deck_at(smx, 0.0) - 0.02
    m.use("aft")
    m.box((smx, 0, zsm + 0.08), (0.9, 0.7, 0.16), "steel")
    m.lathe((smx, 0, zsm + 0.16), Z, [(0.0, 0.3), (0.06, 0.3), (0.08, 0.27), (0.78, 0.27), (0.82, 0.22), (0.9, 0.12)], "steel", 20 if fine else 6)
    if fine:
        m.lathe((smx, 0, zsm + 1.06), Z, [(0.0, 0.05), (0.1, 0.05), (0.12, 0.09), (0.15, 0.09)], "steel", 8)
        m.rod((smx - 0.1, 0, zsm + 0.95), (smx - 0.55, 0, zsm + 0.75), 0.03, "steel", sides=6)
        for zz in (0.35, 0.65):
            m.lathe((smx, 0, zsm + zz), Z, [(0.0, 0.29), (0.04, 0.29)], "steel", 20, caps=(False, False))
    feet.append((smx, 0.0, 0.35, 0.25))
    deck_blocks.append(("box", smx - 0.55, smx + 0.55, -0.45, 0.45))
    yard.fire_points.append((F(0.9), 0.0, deck(F(0.9)) + 0.4))
    # the guard rails along the main deck's edges, no bulwark; bollards and fairleads
    yard.rails(F(0.995), SB - 0.25, inset=0.2, every=1.5, high=1.0)
    for bx_, by in ((F(0.37), 4.0), (F(0.6) + 1.6, 4.0), (F(0.915), 2.6), (F(0.94), 2.3)):
        for hand in (PORT, STBD):
            y_ = hand * min(by, h.half_at(bx_) - 0.6)
            E.bitts(yard, bx_, y_, deck_at(bx_, y_) - 0.02, k=0.72)
            feet.append((bx_, y_, 0.64, 0.3))
    ports, gaps = [], []                                         # (no bulwark: no freeing ports, no gaps for the throwers)
    QE = edge_x(3.0) + 0.6                                       # (where her scuppers end aft)

    # ---- staffs, scuttles, her two screws and her rudder, bilge keels ---------------------------------------
    ex = F(0.994)
    m.use("aft")
    m.rod((ex, 0, deck(ex) - 0.05), (ex - 0.5, 0, deck(ex) + 4.0), 0.05, "upper", rb=0.035, sides=8)
    m.lathe((ex, 0, deck(ex) - 0.05), Z, [(0.0, 0.12), (0.12, 0.1), (0.16, 0.06)], "upper", 10 if fine else 5)
    # (the ensign staff: a fitting only; at sea her ensign flies from the gaff, `ensign`)
    holes = []
    scuppers = []                                                # (the slots at her deck's edge: (x, hand))
    def scuttles(x_hi, x_lo, drop, every):
        """A row of scuttles each side, so far below the deck's edge: the glass in a rim proud of her side, a rigol
        over it to shed the water off her side, both in the paint of the panel they are cut through."""
        if not fine:
            return
        x = x_hi
        while x >= x_lo - 1e-6:
            for hand in (PORT, STBD):
                z = deck(x) - drop
                if z < 1.4 or abs(x - SB) < 0.8 or abs(x - BX) < 1.6:
                    continue
                p, n = h.side(x, z, hand)
                paint = panel_at(x, z, hand)
                holes.append((x, z, hand))
                m.use(yard.half_of(p, hand))
                m.lathe(p - n * 0.02, n, [(0.0, 0.25), (0.05, 0.25), (0.066, 0.2)], paint, 20, caps=(False, True))
                m.disc(p + n * 0.068, n, 0.165, "glass", 20)
                arc = []
                for a in (25.0, 62.0, 90.0, 118.0, 155.0):
                    q, nq = h.side(x + math.cos(math.radians(a)) * 0.36, z + math.sin(math.radians(a)) * 0.36, hand)
                    arc.append(q + nq * 0.012)
                for a, b in zip(arc, arc[1:]):
                    m.rod(a, b, 0.024, paint, sides=4, caps=(False, False), smooth=False)
            x -= every
    scuttles(F(0.125), F(0.27), 1.2, 2.6)                       # (one row of them, 1.2 m under the deck's edge, 2.6 m apart)
    scuttles(F(0.3), F(0.8), 1.2, 2.6)

    def twin_screws():
        """Under her counter: two three-bladed screws 2.9 m across, turning outward, each on its shaft led out of her
        bottom in a bossing and held by an A-bracket just ahead of it; her skeg on the middle line, and one rudder
        behind it, hung from her counter."""
        m.use("aft")
        r = 1.45
        xs = h.frame_x(-0.885)
        ys = 2.15
        zc = 0.0
        for dy in [d / 10.0 for d in range(-12, 13)]:
            zb = h.bottom_z(xs, ys + dy)
            if zb is not None:
                zc = min(zc, zb - math.sqrt(max(r * r - dy * dy, 0.0)) - 0.28)
        for k, hand in enumerate((PORT, STBD)):
            y = hand * ys
            # the shaft, from where it leaves her bottom to the screw's boss, in its bossing where it leaves her
            x_out = xs + 1.0
            while x_out < xs + 14.0:
                zb = h.bottom_z(x_out, ys)
                if zb is not None and zb < zc - 0.15:
                    break
                x_out += 0.25
            m.rod((x_out + 1.5, y, zc + 0.08), (xs + 0.35, y, zc), 0.15, "antifoul", sides=12 if fine else 5)
            m.lathe((x_out + 1.8, y, zc + 0.1), -X, [(0.0, 0.05), (0.6, 0.36), (2.2, 0.32), (3.0, 0.18)], "antifoul", 14 if fine else 6)
            # the A-bracket: two struts up into her bottom from a boss just ahead of the screw
            bx_ = xs + 1.05
            m.lathe((bx_ + 0.45, y, zc), -X, [(0.0, 0.2), (0.15, 0.26), (0.75, 0.26), (0.9, 0.2)], "antifoul", 14 if fine else 6)
            for out_ in (0.45, -0.55):
                yt = y + hand * out_ * 1.6
                zt = h.bottom_z(bx_, yt)
                if zt is None:
                    zt = -0.6
                c0_, c1_ = Vector((bx_, y, zc)), Vector((bx_ + 0.3, yt, zt + 0.25))
                plate(m, [c0_ + X * 0.3, c0_ - X * 0.3, c1_ - X * 0.35, c1_ + X * 0.35], 0.11, "antifoul")
            name_ = m.part(f"screw.{k + 1}", "aft", (xs, y, zc), axis=(1 if hand == PORT else -1, 0, 0), kind="spin",
                           note="a screw: turns while she is under way (outward-turning, about three turns a second at full speed)")
            m.use(name_)
            m.lathe((xs + 0.42, y, zc), -X, [(0.0, 0.27), (0.55, 0.25), (0.95, 0.06)], "brass", 16 if fine else 6)
            for b in range(3):
                a = 2.0 * math.pi * b / 3 + 0.3
                along = Vector((0, math.cos(a), math.sin(a)))
                across = X.cross(along)
                rings = []
                for sh, chord, twist in ((0.2, 0.3, 58.0), (0.45, 0.48, 42.0), (0.75, 0.46, 30.0), (0.93, 0.3, 24.0), (1.0, 0.1, 22.0)):
                    tw = math.radians(twist) * (1 if hand == PORT else -1)
                    flat = across * math.cos(tw) + X * math.sin(tw)
                    upv = flat.cross(along)
                    mid = Vector((xs, y, zc)) + along * r * sh
                    nb = 8 if fine else 4
                    rings.append([mid + flat * (math.cos(2 * math.pi * j / nb) * chord * r * 0.5) + upv * (math.sin(2 * math.pi * j / nb) * 0.028 * r) for j in range(nb)])
                m.skin(rings, "brass", (True, True))
            m.socket(f"wash.{k + 1}", (xs - 1.0, y, 0.0), (-1, 0, 0), "ship", "over a screw: the churned water rises here")
            m.use("aft")
        # her skeg, a thin fin down her middle line from amidships aft to the rudder's heel, and the rudder
        xr = xs - r - 0.7
        x0 = h.frame_x(-0.5)
        kz0, kz1 = -h.keel(-0.5), zc - r - 0.05
        top0, top1 = -h.keel(-0.5) + 0.4, (h.bottom_z(xr + 1.0, 0.05) or -1.2) + 0.3
        for s in (-1, 1):
            m.add([Vector((x0, s * 0.2, top0)), Vector((xr + 1.0, s * 0.2, top1)), Vector((xr + 1.0, s * 0.2, kz1)), Vector((x0, s * 0.2, kz0))], [(0, 1, 2, 3)], "antifoul", False, lambda q, s=s: Y * s)
        m.add([Vector((x0, 0.2, kz0)), Vector((xr + 1.0, 0.2, kz1)), Vector((xr + 1.0, -0.2, kz1)), Vector((x0, -0.2, kz0))], [(0, 1, 2, 3)], "antifoul", False, lambda q: -Z)
        m.add([Vector((xr + 1.0, 0.2, top1)), Vector((xr + 1.0, -0.2, top1)), Vector((xr + 1.0, -0.2, kz1)), Vector((xr + 1.0, 0.2, kz1))], [(0, 1, 2, 3)], "antifoul", False, lambda q: -X)
        top = (h.bottom_z(xr, 0.05) or -1.2) + 0.15
        name_ = m.part("rudder", "aft", (xr + 0.25, 0.0, top), axis=(0, 0, -1), limits=[-35, 35], kind="turn", note="the rudder: plus is helm to starboard")
        m.use(name_)
        long = 2.5
        plan = [(xr + 0.6, 0.0), (xr + 0.25, 0.21), (xr - long * 0.5, 0.15), (xr - long + 0.6, 0.05), (xr - long + 0.6, -0.05), (xr - long * 0.5, -0.15), (xr + 0.25, -0.21)]
        m.prism(plan, kz1 + 0.1, top, "antifoul", bottom=True, smooth=fine)
        m.rod((xr + 0.25, 0, top - 0.1), (xr + 0.25, 0, top + 1.0), 0.15, "antifoul", sides=10 if fine else 5)
        m.use("aft")
    twin_screws()
    for hand in (PORT, STBD):                                    # her bilge keels, from 0.35 of her length to 0.65
        pts = []
        for i in range(21):
            x = F(0.35) + (F(0.65) - F(0.35)) * i / 20
            u = h.u_of(x)
            p = h.point(u, -0.45, hand)
            q = h.point(u, -0.4, hand) - h.point(u, -0.5, hand)
            n_ = Vector((0, q.z, -q.y)).normalized() * hand * -1.0
            if n_.y * hand < 0:
                n_ = -n_
            n_ = (n_ - Z * 0.35).normalized()
            deep = 0.45 * min(1.0, i / 3.0, (20 - i) / 3.0) + 0.02
            pts.append((p, p + n_ * deep))
        for (a0, a1), (b0_, b1_) in zip(pts, pts[1:]):
            m.use(yard.half(a0.x))
            m.add([a0, b0_, b1_, a1], [(0, 1, 2, 3)], "antifoul", False, lambda q, hand=hand: Vector((0, hand, -0.4)))
            m.add([a0, b0_, b1_, a1], [(0, 3, 2, 1)], "antifoul", False, lambda q, hand=hand: Vector((0, -hand, 0.4)))
    # her pennant: on both bows, and smaller on both quarters, low enough on her quarter that its top clears her
    # degaussing cable by 0.15 m. To 1940-05 her flag superior was D (her 1939 fit's file), then I
    GL = dict(E.GLYPHS, **VW_GLYPHS)

    def pennant_(text, xc, high, below):
        """Her pennant in block letters on both sides, its middle at xc and `below` under the deck's edge, `high` tall."""
        stroke = high * 0.13
        adv, w = [], 0.0
        for ch in text:
            adv.append(w)
            w += (0.36 if ch == " " else 0.62 + 0.24) * high
        w -= 0.24 * high
        zc = h.deck_z(xc) - below
        m.use(yard.half(xc))
        jobs = [(ch, a0, "pennant") for ch, a0 in zip(text, adv)]
        for hand in (PORT, STBD):
            start = xc + w / 2 if hand == PORT else xc - w / 2
            way = -1.0 if hand == PORT else 1.0
            for ch, a0, paint_ in jobs:
                for line in GL.get(ch, []):
                    pts = [Vector((start + way * (a0 + s * high), 0.0, zc + (t - 0.5) * high)) for s, t in line]
                    closed = len(pts) > 2 and (pts[0] - pts[-1]).length < 1e-6

                    def reach(j, pts=pts, closed=closed):
                        # (how far a stroke runs past its point j: half its width at an open end or a sharp corner,
                        #  less where the line bends gently, or the strokes of a curve stand out from it as teeth)
                        if j in (0, len(pts) - 1):
                            if not closed:
                                return stroke * 0.5
                            pa, pb, pc = pts[-2], pts[0], pts[1]
                        else:
                            pa, pb, pc = pts[j - 1], pts[j], pts[j + 1]
                        turn = math.acos(max(-1.0, min(1.0, (pb - pa).normalized().dot((pc - pb).normalized()))))
                        return stroke * 0.5 * min(math.tan(turn * 0.5), 1.0)
                    for i_, (a, b) in enumerate(zip(pts, pts[1:])):
                        d = (b - a).normalized()
                        a, b = a - d * reach(i_), b + d * reach(i_ + 1)
                        k = max(2, int((b - a).length / 0.08) + 1) if fine else 2
                        ps, ns = [], []
                        for i in range(k):
                            q = a.lerp(b, i / (k - 1))
                            p, n = h.side(q.x, q.z, hand)
                            ps.append(p)
                            ns.append(n)
                        m.strip(ps, ns, stroke * 0.5, paint_, 0.016)
        return w, zc
    avoid = []                                                   # (her pennant's letters: no weep runs under them)
    for xc_, hi_, bl_ in ((F(0.098), 1.3, 2.0), (F(0.92), 0.85, 1.12)):
        w_, zc_ = pennant_(VW_PENNANT.get(year, "I78"), xc_, hi_, bl_)
        for hand in (PORT, STBD):
            avoid.append((xc_ - w_ * 0.5 - 0.2, xc_ + w_ * 0.5 + 0.2, zc_ - hi_ * 0.5 - 0.25, zc_ + hi_ * 0.5 + 0.15, hand))

    # her degaussing cable (from 1940): a cased cable clamped along her side half a metre under the deck's edge, on
    # the forecastle's side and the main deck's; in the paint of the panel it crosses
    if fine and year >= 1940:
        for hand in (PORT, STBD):
            for xa_, xb_ in ((F(0.045), SB + 0.4), (SB - 0.4, F(0.975))):
                n_ = max(2, int(abs(xa_ - xb_) / 0.35))
                pts_ = []
                for k in range(n_ + 1):
                    x_ = xa_ + (xb_ - xa_) * k / n_
                    z_ = h.deck_z(x_) - 0.5
                    p_, nn_ = h.side(x_, z_, hand)
                    pts_.append((p_ + nn_ * 0.045, nn_, panel_at(x_, z_, hand), x_))
                for a_, b_ in zip(pts_, pts_[1:]):
                    yard.on(a_[3])
                    m.rod(a_[0], b_[0], 0.042, a_[2], sides=6, caps=(False, False))
                for a_ in pts_[1:-1:4]:
                    yard.on(a_[3])
                    m.box(a_[0] - a_[1] * 0.01, (0.06, 0.14, 0.13), a_[2], yaw=math.degrees(math.atan2(a_[1].y, a_[1].x)))
    # ---- her side's plating: strakes scribed along her (by height, with her sheer), their butts staggered strake by
    # strake every 2.8 m, a faint row of rivets beside every seam; each in a shade of the paint it lies on, a tenth
    # darker, so that it shows close to and is gone from the battle's distance
    ub = h.u_of(BX)
    SEAMS = ((-1.95, False), (-0.75, False), (0.35, True), (1.65, True))   # (how far over the waist's sheer line; True: on the forecastle's side only)

    def side_normal(u, w, hand):
        a = h.point(min(u + 0.01, 1.0), w, hand) - h.point(max(u - 0.01, -1.0), w, hand)
        b = h.point(u, min(w + 0.05, 1.0), hand) - h.point(u, max(w - 0.05, 0.0), hand)
        n = a.cross(b).normalized()
        return n if n.y * hand > 0 else -n

    def seam_z(u, off):
        return h.waist_z(h.frame_x(u) + h.lean(u)) + off

    def on_frame(u, z, hand):
        zd = h.deck_z(h.frame_x(u) + h.lean(u))
        p = h.point(u, z / zd, hand)
        if abs(u - ub) < 1e-9:
            p = p + X * yard.jag_at(z / zd, hand)
        return p, side_normal(u, z / zd, hand)

    def rivet(p, n, paint):
        across = Z.cross(n).normalized()
        up = n.cross(across).normalized()
        c, st = p + n * 0.008, 0.013
        m.add([c - across * st, c - up * st, c + across * st, c + up * st], [(0, 1, 2, 3)], paint, False, lambda q, o=n: o)

    def holes_near(x, z0, z1, hand, gap=0.5):
        return any(hd_ == hand and abs(hx_ - x) < gap and z0 - 0.42 < hz < z1 + 0.42 for hx_, hz, hd_ in holes)
    if fine:
        for hand in (PORT, STBD):
            for off, fc in SEAMS:
                for part, sel in (("aft", [u for u in us if u <= ub]), ("fore", [u for u in us if u >= ub])):
                    m.use(part)
                    good = [ZB + 0.2 < seam_z(u, off) < h.deck_z(h.frame_x(u) + h.lean(u)) - 0.25 and -0.97 < u < 0.95
                            and (not fc or h.frame_x(u) + h.lean(u) > h.step_at + 0.01) for u in sel]
                    i = 0
                    while i < len(sel):
                        if not good[i]:
                            i += 1
                            continue
                        j = i
                        while j + 1 < len(sel) and good[j + 1]:
                            j += 1
                        run = sel[i:j + 1]

                        def seam_paint(u):
                            return panel(u, seam_z(u, off), hand, on_frame(u, seam_z(u, off), hand)[0].x)
                        fine_run = [run[0]]
                        for a_, b_ in zip(run, run[1:]):
                            pa_, pb_ = seam_paint(a_ + (b_ - a_) * 0.02), seam_paint(b_ - (b_ - a_) * 0.02)
                            if pa_ != pb_:                    # (it crosses a panel's end here: find where)
                                lo_, hi_ = a_, b_
                                for _ in range(14):
                                    mid_ = (lo_ + hi_) * 0.5
                                    lo_, hi_ = (mid_, hi_) if seam_paint(mid_) == pa_ else (lo_, mid_)
                                fine_run.append((lo_ + hi_) * 0.5)
                            fine_run.append(b_)
                        run = fine_run
                        segp = [seam_of[seam_paint((a_ + b_) * 0.5)] for a_, b_ in zip(run, run[1:])]
                        k0 = 0
                        for k1 in range(1, len(segp) + 1):
                            if k1 < len(segp) and segp[k1] == segp[k0]:
                                continue
                            got_ = [on_frame(u, seam_z(u, off), hand) for u in run[k0:k1 + 1]]
                            m.strip([q[0] for q in got_], [q[1] for q in got_], 0.016, segp[k0], 0.011)
                            for a_, b_ in zip(run[k0:k1], run[k0 + 1:k1 + 1]):
                                nr = max(1, int(abs(h.frame_x(b_) - h.frame_x(a_)) / 0.2 + 0.5))
                                for t in range(nr):
                                    u = a_ + (b_ - a_) * (t + 0.5) / nr
                                    if abs(h.frame_x(u) - BX) > 1.2:
                                        rivet(*on_frame(u, seam_z(u, off) + 0.045, hand), segp[k0])
                            k0 = k1
                        i = j + 1
            # the butts: upright seams across each strake, a row of rivets abaft each
            for x in [-40.6 + 0.4 * (hand > 0) + 2.8 * i for i in range(30)]:
                if h.half_water(h.u_of(x)) < 1.5:
                    continue
                zl, zd = h.waist_z(x), h.deck_z(x)
                bounds = [ZB] + [zl + off for off, fc in SEAMS if (not fc or x > h.step_at) and ZB + 0.2 < zl + off < zd - 0.25] + [zd]
                for j in range(len(bounds) - 1):
                    if (int(round((x + 40.6) / 2.8)) + j) % 2:
                        continue
                    z0, z1 = bounds[j] + 0.03, bounds[j + 1] - 0.03
                    if z1 - z0 < 0.4 or abs(x - h.step_at) < 0.6 or abs(x - BX) < 3.0 or holes_near(x, z0, z1, hand):
                        continue
                    m.use(yard.half(x))
                    nz_ = max(2, int((z1 - z0) / 0.28) + 1)
                    zs_ = [z0 + (z1 - z0) * t / (nz_ - 1) for t in range(nz_)]
                    zs_ = sorted(set(zs_ + [z_ for z_ in h.rows_z(h.u_of(x)) if z0 + 0.03 < z_ < z1 - 0.03]))    # (a panel's top is a row)
                    kinds_ = [seam_of[panel_at(x, (a_ + b_) * 0.5, hand)] for a_, b_ in zip(zs_, zs_[1:])]
                    k0 = 0
                    for k1 in range(1, len(kinds_) + 1):
                        if k1 < len(kinds_) and kinds_[k1] == kinds_[k0]:
                            continue
                        got_ = [h.side(x, z, hand) for z in zs_[k0:k1 + 1]]
                        m.strip([q[0] for q in got_], [q[1] for q in got_], 0.016, kinds_[k0], 0.011)
                        k0 = k1
                    z = z0 + 0.1
                    while z < z1 - 0.05:
                        rivet(*h.side(x - 0.045, z, hand), seam_of[panel_at(x, z, hand)])
                        z += 0.2

    # ---- weathering. A V&W on the convoys was as rust-streaked as a Flower: a broad fan of rust from each hawse pipe,
    # held runs from her forecastle's break, her throwers' places, her davits' feet, her stern's fairleads and a
    # scupper or two, groups of runs from her deck's edge with bare plating between, a few from her scuttles; the
    # dark band the sea washes over her boot topping, ragged with tongues; broad patches of fade and grime; on her
    # dark paints a bloom of dried salt under the deck's edge
    def band_seed(hand):
        return 3.1 if hand > 0 else 7.7

    def band_along(x, seed):
        fwd = smooth((x - F(0.30)) / 12.0)
        aft = smooth((F(0.86) - x) / 7.0)
        base = 0.8 + 0.2 * max(fwd, 0.85 * aft)
        g = 0.5 + 0.5 * noise.noise(Vector((x * 0.16, seed, 17.0)))
        return min(1.0, max(0.68, base * (0.85 + 0.3 * g)))

    def band_at(x, z, seed):
        """The band at her waterline, 0..1: full over her boot topping's top for 0.15-0.2 m, its top soft and
        wandering between 0.35 and 0.5 m up (the review of round 1: no band showed at all)."""
        dz = z - ZB
        along = band_along(x, seed)
        if dz <= 0.0:
            return along
        full = 0.17 + 0.03 * noise.noise(Vector((x * 0.5, seed, 9.0)))
        top = 0.42 + 0.08 * noise.noise(Vector((x * 0.21, seed, 11.0))) + 0.04 * noise.noise(Vector((x * 0.7, seed, 13.0)))
        return along * (1.0 - smooth((dz - full) / max(top - full, 0.08)))
    # broad patches on her side, 4-12 m long, none in its lowest 0.4 m: paint faded by sun and salt, and grime
    side_patches = {PORT: [], STBD: []}
    for hand in (PORT, STBD):
        x = 46.0 - rng.uniform(1.0, 5.0)
        while x > -46.0:
            long_ = rng.uniform(4.0, 12.0)
            kind_ = "grime" if rng.random() < 0.55 else "fade"
            val_ = rng.uniform(0.14, 0.3) if kind_ == "grime" else rng.uniform(0.02, 0.12)
            side_patches[hand].append((x - long_, x, rng.uniform(0.6, 1.6), rng.uniform(0.0, 1.0), kind_, val_))
            x -= long_ + rng.uniform(2.0, 8.0)

    def patch_at(x, z, hand, dark_):
        """(wear, soot, salt) the patches give her side at (x, z)."""
        dz = z - ZB
        if dz < 0.4:
            return 0.0, 0.0, 0.0
        low = smooth((dz - 0.4) / 0.35)
        w_, s_, f_ = 0.0, 0.0, 0.0
        zd = h.deck_z(x)
        for x0, x1, soft, top_, kind_, val_ in side_patches[hand]:
            if not (x0 - 0.1 < x < x1 + 0.1):
                continue
            a_ = smooth((x - x0) / soft) * smooth((x1 - x) / soft)
            up_ = smooth((zd - 0.25 - top_ * 1.2 - z) / 0.5)
            v_ = val_ * a_ * up_ * low * (0.75 + 0.25 * noise.noise(Vector((x * 0.6, z * 0.9, 61.0 + hand))))
            if kind_ == "grime":
                w_, s_ = max(w_, v_ * (0.15 if dark_ else 0.35)), max(s_, v_ * (0.55 if dark_ else 0.5))
            else:
                f_ = max(f_, v_)
        return w_, s_, f_

    def clear_of(x0_, x1_, z_top, z_bot, hand):
        """How far down a weep from z_top may run before it would reach something that must not be under it."""
        for ax0, ax1, az0, az1, ah in avoid:
            if ah == hand and ax0 < max(x0_, x1_) and min(x0_, x1_) < ax1 and az0 < z_top:
                if z_top < az1 + 0.05:
                    return z_top
                z_bot = max(z_bot, az1 + 0.05)
        return z_bot

    def weep(x_, z_top, hand, long, wide, rust=1.0, slant=0.0, fan_foot=False):
        """A weep (`streak`) that stops short of what must not be under it (`avoid`)."""
        z_bot = clear_of(x_ - wide - slant * long, x_ + wide, z_top, z_top - long, hand)
        if z_top - z_bot < 0.25:
            return False
        if z_bot > z_top - long + 1e-6:
            return streak(x_, z_top, hand, z_top - z_bot, wide, rust, floor=z_bot - 0.001, slant=slant)
        return streak(x_, z_top, hand, long, wide, rust, slant=slant, fan_foot=fan_foot)

    def fan(p, hand, rust=1.0):
        """The rust from a hawse pipe and the anchor housed in it: one broad soft fan from under the hawse's lip, a
        core about 0.3 m across widening to 0.5-0.8 m to either side at its foot in the band, its strands only a
        change of a quarter in its strength (the review of round 1: strands of unlike strength read as claw marks).
        Laid on her side's own net, in each row's paint; no weep is laid over it (`blocked`)."""
        z0, span = p.z - 0.3, p.z - 0.3 - ZB
        r_ = random.Random(31 if hand > 0 else 37)
        foot_w = r_.uniform(0.72, 0.95)                          # (its soft edge outside that: what shows is 0.5-0.8 m)
        stems = {}

        def stem_x(z):
            zk = round(z, 2)
            if zk not in stems:
                best = -1e9
                for i in range(60):
                    u_ = 0.86 + 0.14 * i / 59
                    q_ = h.point(u_, min(zk / max(zdeck(u_), 0.1), 1.0), hand)
                    if abs(q_.y) > 0.03:
                        best = max(best, q_.x)
                stems[zk] = best
            return stems[zk]

        def edges(z):
            dz_ = max(0.0, z0 - z)
            c_ = p.x - 0.16 * dz_
            w_ = 0.17 + (foot_w - 0.17) * smooth(dz_ / span) ** 0.85
            return c_ - w_, min(c_ + w_, stem_x(z) - 0.4)
        fr = [u for u in us if u > 0.6]

        def at_frame(u, r):
            z = ZB if r < 0 else h.rows_z(u)[r]
            return h.point(u, z / zdeck(u), hand)

        def at(u, r, tz=None):
            i = max(0, min(len(fr) - 2, max(k for k in range(len(fr)) if fr[k] <= u + 1e-12) if u >= fr[0] else 0))
            ua, ub_ = fr[i], fr[i + 1]
            s_ = min(max((u - ua) / (ub_ - ua), 0.0), 1.0)

            def on(uu):
                q_ = at_frame(uu, r)
                return q_ if tz is None else q_.lerp(at_frame(uu, r + 1), tz)
            return on(ua).lerp(on(ub_), s_)
        um = h.u_of(p.x - 0.4)
        rz = h.rows_z(um)
        rh = max(r for r in range(len(rz)) if rz[r] < z0)
        tz = (z0 - rz[rh]) / (rz[rh + 1] - rz[rh]) if rh + 1 < len(rz) else 0.0
        rows_ = [(rh, tz)] + [(r, None) for r in range(rh, -2, -1)]
        lo_, hi_ = 1.0, -1.0
        for r, t_ in rows_:
            for u in [fr[0] + (1.0 - fr[0]) * i / 199 for i in range(200)]:
                q_ = at(u, r, t_)
                e0, e1 = edges(q_.z)
                if e0 - 0.2 <= q_.x <= e1 + 0.2:
                    lo_, hi_ = min(lo_, u), max(hi_, u)
        ia = max(0, max(k for k in range(len(fr)) if fr[k] <= lo_))
        ib = min(len(fr) - 1, min(k for k in range(len(fr)) if fr[k] >= hi_))
        cols = []
        for k in range(ia, ib):
            for j in range(4):
                cols.append(fr[k] + (fr[k + 1] - fr[k]) * j / 4.0)
        cols.append(fr[ib])
        grid = [[at(u, r, t_) for r, t_ in rows_] for u in cols]
        normals = [h.side(sum(edges(q_.z)) * 0.5, q_.z, hand)[1] for q_ in grid[len(grid) // 2]]
        # (laid in lengths down her rows, each in the paint of the rows it covers: a panel's top is a row)
        mid_c = grid[len(grid) // 2]
        band_paint = [panel_at(sum(edges((a_.z + b_.z) * 0.5)) * 0.5, (a_.z + b_.z) * 0.5, hand) for a_, b_ in zip(mid_c, mid_c[1:])]
        got = [[None] * len(rows_) for _ in grid]
        a = 0
        nb = len(band_paint)
        for k in range(1, nb + 1):
            if k < nb and key_of(band_paint[k]) == key_of(band_paint[a]):
                continue
            run = yard.on(p.x).bands([col[a:k + 1] for col in grid], normals[a:k + 1], band_paint[a], 0.016)
            for c_, line in enumerate(run):
                for ii, v_ in enumerate(line):
                    got[c_][a + ii] = v_
            a = k
        extent = sorted((min(line[k].z for line in got), min(line[k].x for line in got), max(line[k].x for line in got)) for k in range(len(rows_)))

        def bounds(z):
            for (za, a0, a1), (zb, b0, b1) in zip(extent, extent[1:]):
                if za <= z <= zb:
                    return min(a0, b0), max(a1, b1)
            return min(e[1] for e in extent), max(e[2] for e in extent)
        blocked[hand].append((z0 + 0.05, ZB, bounds))
        phase, waves = r_.uniform(0.0, 6.28), r_.uniform(2.2, 3.0)
        jit = [r_.uniform(0.9, 1.1) for _ in range(9)]

        def strand(q):
            j_ = min(max(q, 0.0), 1.0) * 8.0
            k_ = min(int(j_), 7)
            return (1.0 + 0.25 * math.sin(6.28 * waves * q + phase)) * (jit[k_] + (jit[k_ + 1] - jit[k_]) * (j_ - k_))

        def across(t):                                           # (0, .45, .85, 1 of its strength from edge to middle)
            t = min(abs(t), 1.0)
            for (ta, va), (tb, vb) in (((0.0, 1.0), (0.38, 0.85)), ((0.38, 0.85), (0.72, 0.45)), ((0.72, 0.45), (1.0, 0.0))):
                if t <= tb:
                    return va + (vb - va) * (t - ta) / (tb - ta)
            return 0.0
        for c_, line in enumerate(got):
            for k, v_ in enumerate(line):
                dz = max(0.0, z0 - v_.z)
                e0, e1 = edges(v_.z)
                q = (v_.x - e0) / max(e1 - e0, 0.05)
                sep = smooth(dz / 1.2)
                fade = smooth(dz / 0.35) * (0.72 + 0.28 * max(0.0, 1.0 - dz / span) ** 0.8)
                val = rust * fade * across(2.0 * q - 1.0) * ((1.0 - sep) + sep * strand(q)) if 0.0 < q < 1.0 else 0.0
                w_, k_ = stain_of(band_paint[min(k, nb - 1)], val)
                stains[_key(v_)], dark[_key(v_)] = w_, k_
        note_foot(("side", hand), [list(col) for col in got])
    if fine:
        for (p, n, down, along), hand in zip(hawse, (PORT, STBD)):
            fan(p, hand)
            # (one or two short faint runs beside it, where the cable and the flukes chafe her flare: the fan the longest)
            weep(p.x - rng.uniform(1.5, 1.9), p.z + rng.uniform(-0.2, 0.15), hand, rng.uniform(0.7, 1.1), 0.13, rust=rng.uniform(0.5, 0.62), slant=0.05)
            if rng.random() < 0.6:
                weep(p.x - rng.uniform(2.9, 3.6), p.z + rng.uniform(-0.3, 0.2), hand, rng.uniform(0.6, 1.0), 0.12, rust=rng.uniform(0.45, 0.58), slant=0.05)

        def hole_clear(x, z_top, z_bot, hand, wide):
            """(z_bot, wide) for a weep from z_top: it stops over the rigol of a scuttle it would cross, and passes one
            beside it no nearer than the rigol's end."""
            for hx_, hz, hd_ in holes:
                if hd_ != hand or not (z_bot - 0.45 < hz < z_top + 0.3):
                    continue
                d = abs(hx_ - x)
                if d < wide + 0.42:
                    if d > 0.56:
                        wide = d - 0.42
                    else:
                        z_bot = max(z_bot, hz + 0.5)
            return z_bot, wide

        def edge_weep(x, z_top, hand, slant=0.0, long_=None, wide=None, rust=None, fan_foot=False):
            """A weep from her deck's edge: by the review of round 1 more long broad runs and fewer ticks (over half
            of them 1.2-2.6 m and broad, the rest 0.6-1.1 m); whether it was laid."""
            if long_ is None:
                if rng.random() < 0.58:
                    wide, long_ = rng.uniform(0.17, 0.25), rng.uniform(1.2, 2.6)
                else:
                    wide, long_ = rng.uniform(0.13, 0.17), rng.uniform(0.6, 1.1)
            z_bot, wide = hole_clear(x, z_top, z_top - min(long_, z_top - ZB), hand, wide)
            if wide < 0.1 or z_top - z_bot < 0.4:
                return False
            if z_bot > ZB + 0.04:
                long_ = min(long_, z_top - z_bot)
            return weep(x, z_top, hand, long_, wide, rust=rust or rng.uniform(0.82, 1.0), slant=slant, fan_foot=fan_foot)
        # her scuppers along the quarterdeck: dark slots at the deck's edge, unevenly spaced
        x = SB - 1.2
        while x > QE + 1.0:
            near_port = any(abs(x - px_) < 0.55 for px_, _ in ports)
            if not near_port and not any(g1 - 0.25 < x < g0 + 0.25 for g0, g1 in gaps):
                for hand in (PORT, STBD):
                    zd = h.deck_z(x)
                    pp, nn = h.side(x, zd - 0.16, hand)
                    S.slot(yard.on(x), pp, nn, 0.3, 0.09, lift=0.012)
                    scuppers.append((x, hand))
            r_ = rng.random()
            x -= 1.0 if r_ < 0.25 else (rng.uniform(4.0, 5.5) if r_ > 0.85 else rng.uniform(1.7, 3.3))
        # her forecastle's long edge: a scupper every few metres; where one would come over a scuttle close under the
        # edge, half way between two
        for hand in (PORT, STBD):
            x = SB + 2.4 + rng.uniform(0.0, 0.8)
            while x < F(0.1):
                zd = h.deck_z(x)
                row_ = sorted(hx_ for hx_, hz, hd_ in holes if hd_ == hand and zd - 1.62 < hz < zd + 0.42 and abs(hx_ - x) < 4.0)
                xs_ = x
                if any(abs(hx_ - x) < 0.6 for hx_ in row_):
                    mids_ = [(a_ + b_) * 0.5 for a_, b_ in zip(row_, row_[1:]) if b_ - a_ > 1.4]
                    xs_ = min(mids_, key=lambda q_: abs(q_ - x)) if mids_ else None
                if xs_ is not None and abs(xs_ - SB) > 1.0 and not holes_near(xs_, h.deck_z(xs_) - 1.2, h.deck_z(xs_), hand, gap=0.6):
                    zd = h.deck_z(xs_)
                    pp, nn = h.side(xs_, zd - 0.16, hand)
                    S.slot(yard.on(xs_), pp, nn, 0.26, 0.08, lift=0.012)
                    scuppers.append((xs_, hand))
                x += rng.uniform(2.2, 4.2)
        # her held runs, five to seven a side, each its own (0.22-0.3 m to either side, 1.5-3 m long): the break of
        # her forecastle, her throwers' places, her stern's fairleads, her davits' feet, a scupper; two a side run on
        # into the band and spread there. A held run that cannot lie at its place (a panel's end, a scuttle) moves
        # along a little to where it can
        davit_x = {PORT: [], STBD: []}
        for bx_, bh_, bl_, bb_, mot_ in BOATS:
            davit_x[bh_] += [bx_ + bl_ * 0.36, bx_ - bl_ * 0.36]
        for hand in (PORT, STBD):
            held = [(SB + 0.35, 0.04)]
            held += [(tx + rng.choice((-0.3, 0.32)), 0.06) for tx in TX]
            held.append((F(0.965) + rng.uniform(-0.2, 0.2), 0.08))
            held += [(dx_ + rng.uniform(-0.15, 0.15), 0.12) for dx_ in davit_x[hand]]
            sc_ = [x_ for x_, hd_ in scuppers if hd_ == hand and x_ < SB - 4.0]
            if sc_:
                held.append((rng.choice(sc_), 0.24))
            into = set(rng.sample(range(len(held)), 2))
            for i, (hx0, below) in enumerate(held):
                for dx_ in (0.0, 0.3, -0.3, 0.6, -0.6, 0.9, -0.9):
                    x_ = hx0 + dx_
                    zt_ = h.deck_z(x_) - below - rng.uniform(0.0, 0.08)
                    long_ = zt_ - ZB + 0.3 if i in into else rng.uniform(1.5, min(3.0, zt_ - ZB - 0.2))
                    if edge_weep(x_, zt_, hand, slant=0.06 * smooth((x_ - 38.0) / 6.0), long_=long_, wide=rng.uniform(0.22, 0.3),
                                 rust=rng.uniform(0.95, 1.12), fan_foot=i in into):
                        break
        for hand in (PORT, STBD):
            # every other place along her deck's edge the water leaves her: her scuppers and her rails' stanchions
            # (x, the weep's head, its slant), from her stem aft; in groups of two to four with bare plating between
            srcs = []
            for x, hd_ in scuppers:
                if hd_ == hand:
                    srcs.append((x + rng.uniform(-0.05, 0.05), h.deck_z(x) - rng.uniform(0.2, 0.3), 0.06 * smooth((x - 38.0) / 6.0)))
            x = F(0.06)
            while x > F(0.97):
                if rng.random() < 0.3:
                    srcs.append((x, h.deck_z(x) - rng.uniform(0.05, 0.3), 0.06 * smooth((x - 38.0) / 6.0)))
                x -= rng.uniform(1.4, 3.0)
            srcs.sort(key=lambda s_: -s_[0])
            want, done, bare_to, skipped = rng.randint(2, 4), 0, (srcs[0][0] - rng.uniform(0.0, 5.0) if srcs else 0.0), True
            for x, zt_, sl_ in srcs:
                if bare_to is not None:
                    if x > bare_to:
                        continue                                 # (bare plating between the groups)
                    bare_to, want, done = None, rng.randint(2, 4), 0
                if not skipped and rng.random() < 0.4:
                    skipped = True
                    continue                                     # (in a group, every second or third source has none)
                skipped = False
                if edge_weep(x, zt_, hand, sl_):
                    done += 1
                    if done >= want:
                        bare_to = x - rng.uniform(3.0, 7.0)
        # under her scuttles, the kaibokan's rule: half have none; the rest each its own length and strength, no two
        # neighbours alike; each narrower than the hole it comes from
        for hand in (PORT, STBD):
            row = sorted(((x, z) for x, z, hd_ in holes if hd_ == hand), key=lambda q_: -q_[0])
            last = None
            for x, z in row:
                if rng.random() < 0.5:
                    last = None
                    continue
                for _ in range(4):
                    long_ = rng.choice((rng.uniform(0.35, 0.6), rng.uniform(0.7, 1.1), rng.uniform(1.2, 1.8)))
                    if last is None or abs(long_ - last) > 0.3:
                        break
                last = long_
                weep(x + rng.uniform(-0.03, 0.03), z - 0.28, hand, long_, rng.uniform(0.1, 0.15), rust=rng.uniform(0.6, 0.88),
                     slant=0.06 * smooth((x - 38.0) / 6.0))
        # the band's top edge, ragged: tongues of it licking up her side between the feet of her weeps, of mixed reach
        for hand in (PORT, STBD):
            x = -41.5 + rng.uniform(0.0, 1.2)
            while x < 42.5:
                reach_ = rng.choice((rng.uniform(0.5, 0.8), rng.uniform(0.5, 0.8), rng.uniform(0.8, 1.2), rng.uniform(1.2, 1.7)))
                streak(x, ZB + reach_, hand, reach_, rng.uniform(0.2, 0.42), rust=rng.uniform(0.7, 1.0) * band_along(x, band_seed(hand)), kind="rise")
                x += rng.uniform(0.7, 2.2)
        # salt on her dark paints (her 507A, her B20 panel): a chalky bloom dried under the deck's edge, the
        # submarine's: runs of 3-14 of her frames with gaps of 1-8, each swelling and dying away smoothly, its foot
        # wandering part way down to her next row but one, palest 0.3-0.42, no two runs alike (the review of round 1:
        # short even runs read as dashes); clear of the weeps from her deck's edge, her scuppers, the rigols over her
        # scuttles, her panels' ends, her break and her forecastle's step
        def bloom_net(u, hand):
            """Her side's points at frame u for the bloom: the deck's edge, the first row under it (one or two of hers
            crowd within a few centimetres of the edge abaft the forecastle) and the one under that."""
            rz = h.rows_z(u)
            zd = rz[TOP]
            j1 = max(j for j in range(TOP) if rz[j] < zd - 0.08)
            w_ = zdeck(u)
            return [h.point(u, min(z_ / w_, 1.0), hand) for z_ in (zd, rz[j1], rz[j1 - 1])]

        def lay_bloom(hand):
            x_lo, x_hi = (P1 + 0.7, P0 - 0.7) if TONE == "std" else (F(0.93), F(0.07))
            frames_ = sorted((h.point(u, 1.0, hand).x, u) for u in us)
            frames_ = [(x_, u) for x_, u in frames_ if x_lo < x_ < x_hi and abs(x_ - SB) > 1.0 and abs(x_ - BX) > 1.7]
            stops = []
            for fo, wo, zt, zb in laid[hand]:
                if zt > h.deck_z(fo(zt)) - 1.1:
                    stops.append((fo(zt) - wo - 0.3, fo(zt) + wo + 0.3))
            stops += [(x_ - 0.4, x_ + 0.4) for x_, hd_ in scuppers if hd_ == hand]
            for zt, zb, edges in blocked[hand]:
                lo_, hi_ = edges(zt - 0.1)
                stops.append((lo_ - 0.3, hi_ + 0.3))
            if TONE == "std":
                for ex_ in (P0, P1):
                    stops.append((ex_ - 0.6, ex_ + 0.6))
            free = [not any(a_ < x_ < b_ for a_, b_ in stops) for x_, _ in frames_]
            i = rng.randint(0, 3)
            while i < len(frames_) - 1:
                count = rng.randint(3, 14)
                j = i
                while j < len(frames_) and j - i <= count and free[j] and (j == i or frames_[j][0] - frames_[j - 1][0] < 1.2):
                    j += 1
                if j - i < 4:
                    i += 1
                    continue
                run = frames_[i:j]
                n_ = len(run) - 1
                peak = rng.uniform(0.3, 0.42)
                ph1, ph2, ph3 = (rng.uniform(0.0, 6.3) for _ in range(3))
                f1, f2 = rng.uniform(1.2, 2.2), rng.uniform(3.5, 5.5)
                lines, values, facing = [[] for _ in range(5)], [], []
                for k in range(2 * n_ + 1):
                    a_, b_ = bloom_net(run[k // 2][1], hand), bloom_net(run[(k + 1) // 2][1], hand)
                    e_, r1, r2 = ((p_ + q_) * 0.5 for p_, q_ in zip(a_, b_))
                    x_ = e_.x
                    along = smooth(min(k, 2 * n_ - k) / max(1.6, 0.5 * n_))       # (swelling and dying away)
                    d_ = 0.12 + 0.7 * along * (0.55 + 0.3 * math.sin(x_ * f1 + ph1) + 0.15 * math.sin(x_ * f2 + ph2))
                    if any(hd_ == hand and abs(hx_ - x_) < 0.62 and hz > r2.z - 0.45 for hx_, hz, hd_ in holes):
                        d_ = min(d_, max(0.05, (0.5 - (e_.z - r1.z)) / max(r1.z - r2.z, 0.05)))     # (clear of a scuttle's rigol)
                    d_ = min(max(d_, 0.05), 0.9)
                    lines[0].append(e_)
                    lines[1].append(e_.lerp(r1, 0.45))
                    lines[2].append(r1)
                    lines[3].append(r1.lerp(r2, d_ * 0.55))
                    lines[4].append(r1.lerp(r2, d_))
                    values.append(peak * along * (0.8 + 0.2 * math.sin(x_ * 1.3 + ph3)))
                    facing.append(h.side(x_, lines[1][-1].z, hand)[1])
                paints_ = [panel_at(q_.x, q_.z, hand) for q_ in lines[1] + lines[4]]
                if len({key_of(p_) for p_ in paints_}) != 1:
                    i += 1
                    continue
                m.use(yard.half(run[0][0]))
                got = m.bands(lines, facing, paints_[0], 0.016)
                for k, v_ in enumerate(values):
                    xk = got[0][k].x
                    pale[_key(got[0][k])] = v_ * (0.5 + 0.3 * (0.5 + 0.5 * math.sin(xk * 2.3 + ph2)))
                    pale[_key(got[1][k])] = v_
                    pale[_key(got[2][k])] = v_ * 0.7
                    pale[_key(got[3][k])] = v_ * 0.3
                    pale[_key(got[4][k])] = 0.0
                note_foot(("side", hand), got)
                i = j - 1 + rng.randint(1, 8)
        if TONE != "white":
            for hand in (PORT, STBD):
                lay_bloom(hand)

    # ---- her decks: steel plates about 1.8 by 6 m, their seams scribed dark; paths worn dark fore and aft and round
    # her guns; rust and dirt along her waterways and at the foot of every fitting
    def deck_ok(x, y):
        if abs(x - BX) < 1.3 or abs(x - h.step_at) < 0.15 or abs(y) > h.half_at(x) - 0.42:
            return False
        for o in blocks:
            if o[0] == "box" and o[1] - 0.08 < x < o[2] + 0.08 and o[3] - 0.08 < y < o[4] + 0.08:
                return False
            if o[0] == "disc" and (x - o[1]) ** 2 + (y - o[2]) ** 2 < (o[3] + 0.08) ** 2:
                return False
        return True

    def deck_runs(xy):
        """The open stretches of a line over her deck: never across a fitting, her break or the forecastle's step."""
        runs_, cur = [], []
        for q in xy:
            if deck_ok(*q) and (not cur or (cur[-1][0] - h.step_at) * (q[0] - h.step_at) > 0) and (not cur or (cur[-1][0] - BX) * (q[0] - BX) > 0):
                cur.append(q)
            else:
                if len(cur) > 1:
                    runs_.append(cur)
                cur = [q] if deck_ok(*q) else []
        if len(cur) > 1:
            runs_.append(cur)
        return runs_

    def deck_band(xy, half, values, paint="deck", lift=0.008):
        """A ribbon lying on her deck along a line of (x, y), five points across: `values` (wear, soot) at its middle,
        a share of them on its shoulders, none at its edges; it comes and goes along its length."""
        for run in deck_runs(xy):
            pts = [Vector((x, y, deck_at(x, y))) for x, y in run]
            m.use(yard.half(run[0][0]))
            got = m.ribbon(pts, [Z] * len(pts), half, paint, lift, core=0.5)
            for k, q in enumerate(run):
                g = 0.65 + 0.35 * noise.noise(Vector((q[0] * 0.45, q[1] * 0.45, 31.0)))
                ends_ = min(1.0, k / 1.5, (len(run) - 1 - k) / 1.5)
                for j, share in ((2, 1.0), (1, 0.55), (3, 0.55)):
                    v = got[j][k]
                    stains[_key(v)], dark[_key(v)] = values[0] * g * share * ends_, values[1] * g * share * ends_
    if fine:
        blocks = list(deck_blocks)
        for fx_, fy_, fr_, _ in feet:
            blocks.append(("disc", fx_, fy_, fr_ + 0.05))
        # the plates' seams: along her at 1.8 m apart, across her every 6 m, staggered row by row
        for y in (-4.5, -2.7, -0.9, 0.9, 2.7, 4.5):
            xy = [(x / 4.0, y) for x in range(int(47.0 * 4), int(-47.4 * 4), -2)]
            for run in deck_runs(xy):
                m.use(yard.half(run[0][0]))
                m.strip([Vector((x, y_, deck_at(x, y_))) for x, y_ in run], [Z] * len(run), 0.012, "deck_seam", 0.006)
        for r_, (ya, yb) in enumerate(((-6.0, -4.5), (-4.5, -2.7), (-2.7, -0.9), (-0.9, 0.9), (0.9, 2.7), (2.7, 4.5), (4.5, 6.0))):
            for i in range(16):
                x = -46.0 + 6.0 * i + 3.0 * (r_ % 2)
                xy = [(x, ya + (yb - ya) * t / 6.0) for t in range(7)]
                for run in deck_runs(xy):
                    m.use(yard.half(x))
                    m.strip([Vector((x_, y_, deck_at(x_, y_))) for x_, y_ in run], [Z] * len(run), 0.012, "deck_seam", 0.006)
        # the paths her men wore: on the forecastle from the bridge round the guns to the windlass, along the waist
        # each side of her casings, down the quarterdeck between her racks
        for hand in (PORT, STBD):                                # (the review of round 1: darker, and broader)
            deck_band([(x / 2.0, hand * 3.4) for x in range(int(33.5 * 2), int((SB + 0.6) * 2), -1)], 0.5, (0.08, 0.3))
            deck_band([(x / 2.0, hand * 2.05) for x in range(int((SB - 1.7) * 2), int(-15.6 * 2), -1)], 0.5, (0.08, 0.3))
            deck_band([(x / 2.0, hand * 3.0) for x in range(int(-15.6 * 2), int(-26.4 * 2), -1)], 0.5, (0.08, 0.32))
            deck_band([(x / 2.0, hand * 1.9) for x in range(int(-26.0 * 2), int(-37.5 * 2), -1)], 0.5, (0.08, 0.3))
        deck_band([(x / 2.0, 0.0) for x in range(int((SB - 0.6) * 2), int(17.9 * 2), -1)], 0.55, (0.08, 0.3))
        # rust and dirt in her waterways: along the inside of the deck's edge, all round her. A fitting that stands at
        # the edge (a thrower, its davit, a rack, a bollard, a ready locker) sends its rust and dirt out to the
        # waterway as a tongue of it, and a scupper draws a little in: laid in the waterway's own ribbon, which widens
        # and darkens there (two things lying on her deck must not overlap, so such a fitting has no ring of its own)
        edge_src = {PORT: [], STBD: []}
        at_edge = set()
        for i_, (fx_, fy_, fr_, ext) in enumerate(feet):
            if fr_ <= 0.0 or ext <= 0.0 or abs(fy_) < 0.5:
                continue
            inner_ = h.half_at(fx_) - 0.76
            if abs(fy_) + fr_ + ext > inner_ - 0.02:
                at_edge.add(i_)
                edge_src[PORT if fy_ > 0 else STBD].append((fx_ - 0.15 * rng.random(), fr_ + 0.35, max(0.2, inner_ - (abs(fy_) - fr_) + 0.12), 1.0))
        for x_s, hd_ in scuppers:
            edge_src[hd_].append((x_s, 0.3, 0.22, 0.55))
        for r0, r1 in RACKS:
            for hd_ in (PORT, STBD):                             # (from under her racks)
                for _ in range(rng.choice((1, 2))):
                    edge_src[hd_].append((rng.uniform(r1 + 0.3, r0 - 0.3), rng.uniform(0.3, 0.5), rng.uniform(0.35, 0.6), 0.85))

        def tongue_at(x, hd_):
            reach_, strong = 0.0, 0.0
            for xs, ws, rch, st in edge_src[hd_]:
                b_ = max(0.0, 1.0 - ((x - xs) / ws) ** 2) ** 1.5
                reach_, strong = max(reach_, rch * b_), max(strong, st * b_)
            return reach_, strong
        for hand in (PORT, STBD):
            for x0_, x1_ in ((45.0, SB + 0.4), (SB - 0.4, -46.6)):
                n_ = int((x0_ - x1_) / 0.25)
                xs_ = [x0_ - (x0_ - x1_) * t / n_ for t in range(n_ + 1)]
                xs_ = [x for x in xs_ if half_near(x) > 1.2]
                segs, cur = [], []
                for x in xs_:
                    if abs(x - BX) < 1.3:
                        if len(cur) > 1:
                            segs.append(cur)
                        cur = []
                    else:
                        cur.append(x)
                if len(cur) > 1:
                    segs.append(cur)
                for seg in segs:
                    tb = [tongue_at(x, hand) for x in seg]
                    lines_ = []                                  # (rust and grime strongest in its last 0.2 m, at the edge)
                    for off_ in (lambda t_: 0.06, lambda t_: 0.22, lambda t_: 0.45 + 0.5 * t_, lambda t_: 0.85 + t_):
                        lines_.append([Vector((x, hand * (half_near(x) - off_(t_)), 0.0)) for x, (t_, _) in zip(seg, tb)])
                    lines_ = [[Vector((p_.x, p_.y, deck_at(p_.x, p_.y))) for p_ in line] for line in lines_]
                    m.use(yard.half(seg[0]))
                    got = m.bands(lines_, [Z] * len(seg), "deck", 0.008)
                    for k, x in enumerate(seg):
                        # (in runs of a few metres with cleaner gaps between, never one even stripe; a tongue keeps its own)
                        g = 0.72 + 0.32 * noise.noise(Vector((x * 0.4, hand * 3.0, 41.0)))
                        bb = tb[k][1]
                        g *= max(0.35 + 0.65 * smooth((noise.noise(Vector((x * 0.3, hand * 5.0, 43.0))) + 0.15) / 0.3), bb)
                        stains[_key(got[0][k])], dark[_key(got[0][k])] = 0.62 * g * (1.0 + 0.15 * bb), 0.22 * g + 0.1 * bb
                        stains[_key(got[1][k])], dark[_key(got[1][k])] = 0.56 * g * (1.0 + 0.2 * bb), 0.2 * g + 0.1 * bb
                        stains[_key(got[2][k])], dark[_key(got[2][k])] = 0.32 * g * (0.55 + 0.45 * bb), 0.12 * g * (0.45 + 0.4 * bb) + 0.08 * bb
                        stains[_key(got[3][k])], dark[_key(got[3][k])] = 0.0, 0.0
        # at the foot of every other fitting on her decks
        for i_, (fx_, fy_, fr_, ext) in enumerate(feet):
            if fr_ <= 0.0 or ext <= 0.0 or i_ in at_edge:
                continue
            loops = []
            for rr in (fr_, fr_ + ext * 0.6, fr_ + ext * 1.5):
                loops.append([Vector((fx_ + math.cos(2 * math.pi * k / 14) * rr, fy_ + math.sin(2 * math.pi * k / 14) * rr, 0.0)) for k in range(15)])
            loops = [[Vector((q.x, q.y, deck_at(q.x, q.y))) for q in loop] for loop in loops]
            m.use(yard.half(fx_))
            got = m.bands(loops, [Z] * 15, "deck", 0.009)
            for row, (wv, dv) in zip(got, ((0.64, 0.22), (0.34, 0.12), (0.0, 0.0))):
                for v in row:
                    stains[_key(v)], dark[_key(v)] = wv, dv
        # the lanes trodden fore and aft inboard of her throwers and racks, where her depth-charge crews worked
        lane_blocks = [(fx_, fy_, fr_ + ext + 0.45) for fx_, fy_, fr_, ext in feet if fr_ > 0.0]
        for hand in (PORT, STBD):
            run_, lanes_ = [], []
            for xk in range(int(-25.9 * 2), int(-37.6 * 2), -1):
                q = (xk / 2.0, hand * (half_near(xk / 2.0) - 1.75))
                if any((q[0] - bx_) ** 2 + (q[1] - by_) ** 2 < br_ ** 2 for bx_, by_, br_ in lane_blocks):
                    if len(run_) > 2:
                        lanes_.append(run_)
                    run_ = []
                else:
                    run_.append(q)
            if len(run_) > 2:
                lanes_.append(run_)
            for r_ in lanes_:
                deck_band(r_, 0.36, (0.06, 0.3))
        # round her guns, on their platforms: worn by the crews' feet
        for cx_, cz_, r0_, r1_ in GUN_RINGS:
            loops = [[Vector((cx_ + math.cos(2 * math.pi * k / 32) * rr, math.sin(2 * math.pi * k / 32) * rr, cz_)) for k in range(33)]
                     for rr in (r0_, (r0_ + r1_) * 0.5, r1_)]
            m.use(yard.half(cx_))
            got = m.bands(loops, [Z] * 33, "deck", 0.008)
            for row, (wv, dv) in zip(got, ((0.0, 0.0), (0.06, 0.22), (0.0, 0.0))):
                for v in row:
                    stains[_key(v)], dark[_key(v)] = wv, dv
    # ---- her houses: brown runs down their flanks, broad patches of fade and grime, grime at their feet
    walls_laid = {}
    wall_fields = {}                                             # (each flank's patches: key -> [(x0, x1, z0, z1, soft, kind, value)])

    def wall_field(key_, x, z):
        """(wear, soot, salt) a flank's broad patches give it at (x, z)."""
        w_, s_, f_ = 0.0, 0.0, 0.0
        for x0, x1, z0, z1, soft, kind_, val_ in wall_fields.get(key_, ()):
            a_ = smooth((x - x0) / soft) * smooth((x1 - x) / soft) * smooth((z - z0) / 0.3) * smooth((z1 - z) / 0.3)
            if a_ <= 0.0:
                continue
            v_ = val_ * a_ * (0.8 + 0.2 * noise.noise(Vector((x * 0.9, z * 1.3, 71.0))))
            if kind_ == "grime":
                w_, s_ = max(w_, v_ * (0.15 if TONE == "dark" else 0.32)), max(s_, v_ * (0.55 if TONE == "dark" else 0.5))
            else:
                f_ = max(f_, v_)
        return w_, s_, f_

    def wall_weep(x, y, hand, z_top, z_bot, wide, rust, paint, key_):
        """A run down a wall that faces outboard, by the kaibokan's rules (the review of round 1: ruled brown bars):
        seven points across carrying 0, .45, .85, 1 of its core from edge to middle; its head fading in over
        min(0.35 m, 0.3 of its length), full width only after its first 30%, narrowing to its own share at its
        foot; wandering 3-5 cm; on her white and light grey a core 30-45 levels under the paint (rust 0.45-0.6, as
        its 1.6th power), on her dark grey darkening with little rust. It carries the flank's patches under it, so
        its edges are the wall's own."""
        if not fine or z_top - z_bot < 0.2:
            return False
        z_foot = deck_near(x, y) + 0.36
        to_foot = z_bot < z_foot + 0.02
        z_bot = max(z_bot, z_foot)                               # (clear of the grime at a wall's foot: two things never overlap)
        if z_top - z_bot < 0.2:
            return False
        laid_w = walls_laid.setdefault(key_, [])
        for xo, wo, zt, zb in laid_w:
            if min(z_top, zt) > max(z_bot, zb):
                wide = min(wide, abs(x - xo) - wo - 0.05)
        if wide < 0.05:
            return False
        laid_w.append((x, wide, z_top, z_bot))
        span = z_top - z_bot
        r_ = random.Random(int(x * 613.0) + int(z_top * 97.0) + int(abs(y) * 31.0))
        amp, lam, ph = r_.uniform(0.03, 0.05), r_.uniform(0.7, 1.4), r_.uniform(0.0, 6.28)
        sh0, sh1, foot_share = r_.uniform(0.38, 0.52), r_.uniform(0.78, 0.9), r_.uniform(0.45, 0.8)
        head = min(0.35, 0.3 * span)
        n_ = max(5, int(span / 0.1) + 1)
        zs = [z_top - span * k / (n_ - 1) for k in range(n_)]
        rows = []
        for z in zs:
            d = z_top - z
            c = x + amp * math.sin(6.283 * d / lam + ph) * smooth(d / 0.25)
            w = wide * (0.45 + 0.55 * smooth(d / (0.3 * span))) * (1.0 - (1.0 - foot_share) * max(0.0, (d - 0.3 * span) / (0.7 * span)))
            rows.append([Vector((c + o * w, y, z)) for o in O7])
        m_ = yard.on(x)
        got = m_.bands([[row[j] for row in rows] for j in range(7)], [Vector((0, hand, 0))] * n_, paint, 0.012)
        shares = (0.0, sh0, sh1, 1.0, sh1, sh0, 0.0)
        for k, z in enumerate(zs):
            d = z_top - z
            s = rust * smooth(d / head) * (max(0.0, 1.0 - (d / span) ** 1.8) ** 0.8 * (0.6 if to_foot else 1.0) + (0.4 if to_foot else 0.0))
            for j in range(7):
                v = got[j][k]
                fw, fs, ff = wall_field(key_, v.x, v.z)
                sj = s * shares[j] / max(rust, 1e-6)            # (its profile, 0..1)
                if TONE == "dark":
                    ww, ws = 0.22 * sj * rust / 0.55, 0.45 * sj * rust / 0.55
                else:
                    ww, ws = rust ** 1.6 * sj, 0.1 * sj
                stains[_key(v)], dark[_key(v)], pale[_key(v)] = fw + ww * (1.0 - fw), fs + ws * (1.0 - fs), ff * (1.0 - sj)
        note_foot(("wall", hand, round(abs(y), 2)), got)
        return True
    if fine:
        def plan_of(x0, x1, half, r, steps, square):
            plan = Model.round_rect(x0, x1, -half, half, r, steps)
            if (square[0] or square[1]) and len(plan) > 4:
                n = steps + 1
                fore, rear = max(x0, x1), min(x0, x1)
                c = [plan[i * n:(i + 1) * n] for i in range(4)]
                if square[0]:
                    c[0], c[3] = [(fore, half)], [(fore, -half)]
                if square[1]:
                    c[1], c[2] = [(rear, half)], [(rear, -half)]
                plan = [q for corner in c for q in corner]
            return plan

        def foot_grime(plan, closed, paint_of, mid_z, skip=None, hgt=0.3):
            n = len(plan)
            cx_ = sum(q[0] for q in plan) / n
            cy_ = sum(q[1] for q in plan) / n
            edges_ = [(k, (k + 1) % n) for k in range(n if closed else n - 1)]
            edges_ = [(a_, b_) for a_, b_ in edges_ if not (skip and skip(plan[a_], plan[b_]))]

            def nrm(a_, b_):
                d_ = Vector((plan[b_][0] - plan[a_][0], plan[b_][1] - plan[a_][1], 0.0))
                v_ = Vector((d_.y, -d_.x, 0.0)).normalized()
                mid_ = Vector(((plan[a_][0] + plan[b_][0]) * 0.5 - cx_, (plan[a_][1] + plan[b_][1]) * 0.5 - cy_, 0.0))
                return v_ if v_.dot(mid_) > 0 else -v_
            runs_, cur_, last = [], [], None
            for a_, b_ in edges_:
                nv = nrm(a_, b_)
                mid_ = Vector(((plan[a_][0] + plan[b_][0]) * 0.5, (plan[a_][1] + plan[b_][1]) * 0.5, mid_z))
                p_ = paint_of(mid_, nv)
                if cur_ and (p_ != last or cur_[-1][1] != a_):
                    runs_.append((last, cur_))
                    cur_ = []
                cur_.append((a_, b_, nv))
                last = p_
            if cur_:
                runs_.append((last, cur_))
            for paint_, run in runs_:
                idx = [run[0][0]] + [e[1] for e in run]
                fac = []
                for i, j in enumerate(idx):
                    ns_ = [e[2] for e in run if j in (e[0], e[1])]
                    fac.append(sum(ns_, Vector()).normalized())
                foot = [Vector((plan[j][0], plan[j][1], deck_near(plan[j][0], plan[j][1]) - 0.01)) for j in idx]
                lines_ = [[q + Z * dz_ for q in foot] for dz_ in (0.0, hgt * 0.4, hgt)]
                m.use(yard.half(foot[0].x))
                got = m.bands(lines_, fac, paint_, 0.018)
                for k, q in enumerate(foot):
                    g_ = 0.8 + 0.2 * noise.noise(Vector((q.x * 0.8, q.y * 0.8, 29.0)))
                    for row, (wv, sv) in zip(got, ((0.06, 0.15), (0.03, 0.08), (0.0, 0.0))):
                        stains[_key(row[k])], dark[_key(row[k])] = wv * g_, sv * g_
        # her houses' flanks: broad patches of fade and grime on each, laid as a net of points over it (a flank is
        # one face, and a patch must come and go across it); under half her scuttles, ports and vents a run, each its
        # own length, no two neighbours alike; from the gutter of each roof two to four runs between what stands on
        # the wall, some to its foot; from the ends of some doors' drip mouldings. Every flank is white in all her
        # coats but the grey: paint "upper"
        flanks = {}                                              # (each flank: its x from and to, its y, its top, its foot)
        for hand in (PORT, STBD):
            flanks.update({("lower", hand): (b1 + 0.2, b0 - 0.2, BH, zB, zf), ("band", hand): (b0 + 0.3, bs0 - 1.2, SH, zB, zf),
                           ("wheel", hand): (w1 + 0.15, w0 - 0.9, WH, t1 - 0.25, zB), ("after", hand): (ah1 + 0.5, ah0 - 0.5, AH, za_top, Za),
                           ("casing", hand): (c1 + 0.5, c0 - 0.5, CH, ct, Zc)})
        for key_, (xa_, xb_, hy_, zt_, zft_) in flanks.items():
            hand = key_[1]
            z0_ = deck_near(xa_, hand * hy_) + 0.38
            z1_ = zt_ - 0.06
            if z1_ - z0_ < 0.5 or xb_ - xa_ < 1.0:
                continue
            fl_ = []
            x = xa_ + rng.uniform(0.0, 1.0)
            while x < xb_ - 1.0:
                long_ = min(rng.uniform(1.6, 4.5), xb_ - x)
                kind_ = "grime" if rng.random() < 0.6 else "fade"
                fl_.append((x, x + long_, z0_ + rng.uniform(0.0, 0.2), z1_ - rng.uniform(0.0, 0.6), rng.uniform(0.4, 0.9), kind_,
                            rng.uniform(0.14, 0.3) if kind_ == "grime" else rng.uniform(0.04, 0.12)))
                x += long_ + rng.uniform(0.6, 2.5)
            wall_fields[key_] = fl_
            nx_ = max(2, int((xb_ - xa_) / 0.4) + 1)
            nz_ = max(2, int((z1_ - z0_) / 0.3) + 1)
            lines_ = [[Vector((xa_ + (xb_ - xa_) * i / (nx_ - 1), hand * hy_, z0_ + (z1_ - z0_) * k / (nz_ - 1))) for i in range(nx_)] for k in range(nz_)]
            m.use(yard.half((xa_ + xb_) * 0.5))
            got = m.bands(lines_, [Vector((0, hand, 0))] * nx_, "upper", 0.004)
            for row in got:
                for v in row:
                    stains[_key(v)], dark[_key(v)], pale[_key(v)] = wall_field(key_, v.x, v.z)
            note_foot(("wall", hand, round(hy_, 2)), got)
        busy = {}                                                # (what stands on a flank, that no run may cross: (x0, x1, z0, z1))
        for hand in (PORT, STBD):
            for fx_ in floats_x:
                busy.setdefault(("after", hand), []).append((fx_ - 1.08, fx_ + 1.08, Za + 0.55, Za + 1.65))
            for wx_, wy_, wz_, wh_, wk_ in holes_w:
                if wh_ == hand:
                    busy.setdefault(wk_, []).append((wx_ - 0.3, wx_ + 0.3, wz_ - 0.05, wz_ + 0.6))
            for dx_, dy_, dz_, dh_, dk_ in doors_w:
                if dh_ == hand:
                    busy.setdefault(dk_, []).append((dx_ - 0.5, dx_ + 0.5, dz_ - 2.0, dz_ + 0.08))

        def own_length(last, lo, hi):
            """A run's length between lo and hi, unlike its neighbour's."""
            for _ in range(6):
                got_ = rng.uniform(lo, hi)
                if last is None or abs(got_ - last) > 0.25 * (hi - lo) + 0.1:
                    return got_
            return got_
        for hand in (PORT, STBD):
            last = None
            for wx_, wy_, wz_, wh_, wk_ in sorted(holes_w, key=lambda q_: -q_[0]):    # under half her scuttles, ports and vents
                if wh_ != hand or rng.random() < 0.5:
                    last = None
                    continue
                zf_ = flanks[wk_][4]
                long_ = own_length(last, 0.4, 1.5)
                last = long_
                to_foot = rng.random() < 0.3
                wall_weep(wx_ + rng.uniform(-0.03, 0.03), wy_, hand, wz_ - 0.02, zf_ if to_foot else wz_ - long_,
                          rng.uniform(0.09, 0.13), rng.uniform(0.45, 0.6), "upper", wk_)
            for dx_, dy_, dz_, dh_, dk_ in doors_w:              # from the ends of her doors' drip mouldings
                if dh_ != hand:
                    continue
                for e_ in (-0.5, 0.5):
                    if rng.random() < 0.45:
                        wall_weep(dx_ + e_, dy_, hand, dz_, dz_ - own_length(None, 0.5, 1.3), 0.1, rng.uniform(0.45, 0.58), "upper", dk_)
            for key_, (xa_, xb_, hy_, zt_, zft_) in flanks.items():    # from each roof's gutter, between what stands on the wall
                if key_[1] != hand:
                    continue
                n_runs = rng.randint(2, 4) if xb_ - xa_ > 3.0 else rng.randint(1, 2)
                last = None
                for _ in range(n_runs):
                    for _try in range(8):
                        x_ = rng.uniform(xa_, xb_)
                        if not any(b0_ - 0.15 < x_ < b1_ + 0.15 for b0_, b1_, z0_, z1_ in busy.get(key_, ())):
                            break
                    else:
                        continue
                    long_ = own_length(last, 0.6, 1.8)
                    last = long_
                    z_bot = zft_ if rng.random() < 0.4 else max(zft_, zt_ - long_)
                    for b0_, b1_, z0_, z1_ in busy.get(key_, ()):
                        if b0_ - 0.2 < x_ < b1_ + 0.2:
                            z_bot = max(z_bot, z1_ + 0.05)
                    wall_weep(x_, hand * hy_, hand, zt_ - rng.uniform(0.04, 0.12), z_bot, rng.uniform(0.12, 0.17), rng.uniform(0.48, 0.6), "upper", key_)
        # grime at the foot of her houses' walls, where they meet her deck, over its lowest 0.2-0.3 m
        foot_grime(plan_of(bs0, b0, SH, 1.2, 8, (False, True)), True, lambda q, n_: "upper", (zf + zB) * 0.5,
                   skip=lambda a_, b_: abs(a_[0] - b0) < 0.01 and abs(b_[0] - b0) < 0.01)
        foot_grime(plan_of(b0, b1, BH, 0.4, 3, (True, False)), True, lambda q, n_: "upper", (zf + zB) * 0.5,
                   skip=lambda a_, b_: abs(a_[0] - b0) < 0.01 and abs(b_[0] - b0) < 0.01)
        foot_grime(plan_of(c0, c1, CH, 0.5, 3, (False, False)), True, lambda q, n_: "upper", Zc + 0.5, hgt=0.22)
        foot_grime(plan_of(ah0, ah1, AH, 0.5, 3, (False, False)), True, lambda q, n_: "upper", (Za + za_top) * 0.5)
    yard.fire_points.sort(key=lambda q: -q[0])                   # (her fire.N run from her bow to her stern)
    S.sockets_common(yard)
    m.info["rust"] = "8A4E28"
    m.info.setdefault("file", {})["rust"] = m.info["rust"]
    seams_ = tuple(SEAM_OF.values())
    hullish = tuple(SEAM_OF) + ("boot",) + seams_
    wall_keys = [k_ for k_ in lying_on if k_[0] == "wall"]

    def weather(p, n_, paint, part):
        if paint.endswith(Model.ON):
            paint = paint[:-len(Model.ON)]
        k = _key(p)
        salt = 0.0
        seed = 3.1 if p.y >= 0 else 7.7
        if paint == "boot" and p.z < ZB - 0.01:
            # (her boot topping: black, a little faded)
            wear, soot = 0.02, 0.22
        elif paint in hullish and n_[2] > 0.6 and p.z > h.deck_z(p.x) - 0.15:
            # (her waterway, the strip of her side's paint along the deck's edge: rust and dirt lie where the water does,
            #  in uneven runs of a few frames with gaps between; on her dark paints little rust)
            g = 0.5 + 0.5 * noise.noise(Vector((p.x * 0.35, seed, 41.0)))
            run_ = smooth((noise.noise(Vector((p.x * 0.42, seed, 57.0))) + 0.05) / 0.3)
            if dark_paint(paint):
                wear, soot = 0.04 + 0.16 * g * run_, 0.12 + 0.16 * g * run_
            else:
                wear, soot = (0.14 + 0.32 * g) * (0.25 + 0.75 * run_), 0.1 + 0.08 * g
            wear, soot = max(wear, stains.get(k, 0.0)), max(soot, dark.get(k, 0.0))
        elif paint in hullish:
            # (her side's own weather, broad, nothing finer than a few metres, so that a weep's edge, which carries
            #  only this, cannot be told from the skin under it): a dinginess in soft patches, more toward her bow and
            #  her waterline; the band the sea washes over her boot topping (`band_at`), wet dark paint, never red; her
            #  patches of fade and grime (`patch_at`); then what lies on her (a weep's rust and darkening, salt) laid
            #  over it
            dk_ = dark_paint(paint)
            hand_ = PORT if p.y > 0 else STBD
            zd = max(h.deck_z(p.x), 0.5)
            up = min(max((p.z - ZB) / max(zd - ZB, 0.3), 0.0), 1.0)
            dim = 0.09 + 0.05 * noise.noise(Vector((p.x * 0.2, p.z * 0.3, seed))) + 0.04 * smooth((p.x - 10.0) / 32.0)
            dim *= 1.0 - 0.4 * up
            b = band_at(p.x, p.z, seed)
            bw, bs = band_core(dk_)
            atb = smooth((p.z - ZB) / 0.08)                       # (no rust in the band where it meets her boot topping)
            if dk_:
                wear = (0.02 * (1.0 - b) + bw * b) * atb
                soot = 0.8 * dim * (1.0 - b) + bs * b
            else:
                wear = (dim * (1.0 - b) + bw * b) * (0.3 + 0.7 * atb)
                soot = 0.45 * dim * (1.0 - b) + bs * b
            gw, gs, gf = patch_at(p.x, p.z, hand_, dk_)
            wear, soot, salt = wear + gw * (1.0 - wear), soot + gs * (1.0 - soot), gf
            st_w, st_s, st_f = stains.get(k, 0.0), dark.get(k, 0.0), pale.get(k, 0.0)
            if paint in seams_:
                # (a seam or a rivet where a weep, a fan or a tongue of the band lies takes what it carries there; on a
                #  house's wall, what the runs and patches there carry)
                got_ = foot_at(("side", hand_), p.x, p.z)
                if got_ is None:
                    for key_ in wall_keys:
                        if key_[1] == hand_ and abs(abs(p.y) - key_[2]) < 0.04:
                            got_ = foot_at(key_, p.x, p.z)
                            if got_ is not None:
                                break
                if got_ is not None:
                    st_w, st_s, st_f = max(st_w, got_[0]), max(st_s, got_[1]), max(st_f, got_[2])
            wear, soot, salt = wear + st_w * (1.0 - wear), soot + st_s * (1.0 - soot), max(salt, st_f)
        elif paint == "boot":
            wear, soot = 0.02, 0.22
        elif paint == "antifoul":
            wear = 0.12 * max(0.0, noise.noise(Vector((p.x * 0.2, p.y * 0.5, p.z * 0.5))))
            soot = 0.0
        elif paint == "deck":
            # (a worked deck: broad darker patches, soot 0.1 to 0.2 where her men and their gear stand most, between
            #  cleaner stretches; bleached by the sea in broad patches of its own)
            pt = smooth((noise.noise(Vector((p.x * 0.11, p.y * 0.2, 3.0))) + 0.12) / 0.45)
            soot = 0.05 + 0.03 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.3, p.y * 0.3, 0.0)))) + 0.13 * pt
            wear = 0.06 * max(0.0, noise.noise(Vector((p.x * 0.15, p.y * 0.12, 1.7))))
            salt = 0.12 + 0.1 * noise.noise(Vector((p.x * 0.1, p.y * 0.12, 5.0))) - 0.05 * pt
            # (rust where her deck's paint has worn through, in broad patches 2-5 m across: most along her edges, about
            #  her forecastle's cable gear and on her quarterdeck among the racks; a sixth of her deck or so, with clean
            #  grey between)
            hf = abs(p.y) / max(half_near(p.x), 0.5)
            nz_ = noise.noise(Vector((p.x * 0.22, p.y * 0.45, 77.0))) + 0.5 * noise.noise(Vector((p.x * 0.6, p.y * 0.9, 79.0)))
            bias = 0.2 * smooth((hf - 0.5) / 0.4) + 0.1 * smooth((p.x - 38.0) / 4.0) + 0.15 * smooth((-30.0 - p.x) / 4.0)
            rp = smooth((nz_ + bias - 0.28) / 0.2)
            wear, soot, salt = max(wear, 0.52 * rp), soot + 0.05 * rp, salt * (1.0 - 0.6 * rp)
            wear, soot = max(wear, stains.get(k, 0.0)), max(soot, dark.get(k, 0.0))
        elif paint == "lino":
            # (her corticene: no salt, or pale salt over its red-brown reads pink)
            soot = 0.06 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.3, p.y * 0.3, 0.0))))
            wear, salt = 0.0, 0.02
        else:
            # (her houses and fittings: broad, for the same reason as her side; and grime at the foot of every wall
            #  where it meets her deck, over its lowest 0.3 m; then what lies on them, laid over it)
            soot = 0.035 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.07, p.y * 0.1, p.z * 0.1))))
            wear = 0.03 + 0.03 * noise.noise(Vector((p.x * 0.07, p.y * 0.1, p.z * 0.1 + 9.0)))
            if abs(n_[2]) < 0.5 and p.z < h.deck_z(p.x) + 0.6 and paint not in ("glass", "glass.lantern", "black", "brass"):
                dzl = p.z - deck_near(p.x, p.y)
                if -0.1 < dzl < 0.3:
                    gr = 0.75 + 0.25 * noise.noise(Vector((p.x * 0.9, p.y * 0.9, 23.0)))
                    soot = max(soot, 0.18 * gr * (1.0 - max(dzl, 0.0) / 0.3) ** 1.3)
                    wear = max(wear, 0.08 * gr * (1.0 - max(dzl, 0.0) / 0.3) ** 2)
            st_w, st_s = stains.get(k, 0.0), dark.get(k, 0.0)
            wear, soot, salt = wear + st_w * (1.0 - wear), soot + st_s * (1.0 - soot), pale.get(k, 0.0)
        return wear, soot, salt
    m.weather = weather
    S.clips_for_ship(m, yard, mains, "destroyer")

    # ---- her own clips: a spread of torpedoes to either side, a pattern of depth charges, a Hedgehog salvo ----------
    for side, sgn in (("port", -1.0), ("starboard", 1.0)) if tubes_ else ():
        tracks, events = [], []
        for i, tn in enumerate(tubes_):
            tracks.append({"part": tn, "turn": [[0.0, 0.0], [2.6, 90.0 * sgn], [2.6 + 0.5 * 3 + 1.0, 90.0 * sgn], [2.6 + 0.5 * 3 + 3.6, 0.0]]})
            for k in range(3):
                events.append({"t": round(2.8 + i * 1.8 + k * 0.5, 2), "fx": "torpedo_launch", "socket": f"torpedo.{tn}.{k + 1}", "cue": "torpedo_launch" if k == 0 else ""})
        if len(tubes_) > 1:                                      # (her two sets fire one after the other)
            for i, tr in enumerate(tracks):
                tr["turn"] = [[t_ + (i * 1.8 if j_ > 0 else 0.0), a_] for j_, (t_, a_) in enumerate(tr["turn"])]
        m.clips[f"torpedoes.{side}"] = {"long": max(tr["turn"][-1][0] for tr in tracks), "loop": False,
                                        "about": f"she fires her torpedoes to {side}: the tubes train out, each fish leaves with a puff and splashes in, the tubes train back",
                                        "tracks": tracks, "events": events}
    ev = [{"t": 0.0, "fx": "depth_charge", "socket": "depth.1", "cue": "depth_charge_roll"}, {"t": 0.3, "fx": "depth_charge", "socket": "depth.2"},
          {"t": 0.6, "fx": "depth_charge", "socket": "depth.thrower.port", "cue": "depth_charge_thrower"}, {"t": 0.6, "fx": "depth_charge", "socket": "depth.thrower.starboard"}]
    if year >= 1941:
        ev += [{"t": 1.1, "fx": "depth_charge", "socket": "depth.thrower.port.2"}, {"t": 1.1, "fx": "depth_charge", "socket": "depth.thrower.starboard.2"}]
    ev += [{"t": 1.6, "fx": "depth_charge", "socket": "depth.1", "cue": "depth_charge_roll"}, {"t": 1.9, "fx": "depth_charge", "socket": "depth.2"},
           {"t": 2.8, "fx": "depth_charge", "socket": "depth.1"}, {"t": 3.6, "fx": "depth_charge", "socket": "depth.2", "cue": "depth_charge_roll"}]
    for t_ in (6.0, 6.8, 7.7):
        ev.append({"t": t_, "fx": "depth_charge_burst", "socket": "wake.stern", "cue": "depth_charge"})
    n_dc = sum(1 for e_ in ev if e_["fx"] == "depth_charge")
    m.clips["depth_charges"] = {"long": 9.0, "loop": False,
                                "about": f"a {n_dc}-charge pattern: charges roll off both rails over the stern, the throwers fire in pairs, one each side; "
                                         "the sea heaves white astern some seconds after", "tracks": [], "events": ev}
    if hedgehog:
        ev = [{"t": 0.0, "fx": "gun_smoke", "socket": "hedgehog", "cue": "depth_charge_thrower"}]
        for k_ in range(6):                                      # (a pair of spigots' bombs at a time, front row first)
            ev.append({"t": 0.25 * k_, "fx": "muzzle_flash_small", "socket": "hedgehog"})
        m.clips["hedgehog"] = {"long": 2.0, "loop": False, "about": "the Hedgehog fires: its twenty-four bombs leave the spigots in a ripple, row by row, "
                                                                    "in under a second and a half (they burst only on a hit)",
                               "tracks": [], "events": ev}

    # ---- her coats and her fits by the month (her file's `schemes`, `fits` and `models`; README, "Decks by the month")
    def coat(colours):
        c_ = dict(colours)
        c_.update(seams_for(c_))
        c_["roof"], c_["door"], c_["deck_seam"] = _dark(c_["upper"], 0.8), _dark(c_["upper"], 0.82), _dark(c_["deck"], 0.8)
        out = {k_: v_ for k_, v_ in c_.items() if k_ in m.paints}
        for k_ in list(out):
            if k_ + Model.ON in m.paints:
                out[k_ + Model.ON] = out[k_]
        return out
    file_ = m.info.setdefault("file", {})
    # (each fit's file its own coats, so that her weather suits them: README, "Destroyer_UK")
    if year == 1939:
        file_["schemes"] = [{"from": "1939-09", "name": "Admiralty 507A dark grey, her pennant D78 in white", "colours": coat(VW_507A)}]
    elif year == 1940:
        file_["schemes"] = [{"from": "1939-09", "name": "Admiralty 507A dark grey, her pennant I78 in white", "colours": coat(VW_507A)}]
    elif year == 1943:
        file_["schemes"] = [
            {"from": "1939-09", "name": "Western Approaches: white, with pale blue and green panels", "colours": coat(VW_WA)},
            {"from": "1943-06", "name": "the simplified Western Approaches: white, one pale blue panel along her side", "colours": coat(VW_WA_SIMPLE)}]
    elif year >= 1944:
        file_["schemes"] = [{"from": "1939-09", "name": "Admiralty Standard: G45 light grey, a B20 blue panel along her side", "colours": coat(VW_STANDARD)}]
    else:
        file_["schemes"] = [{"from": "1939-09", "name": "Western Approaches: white, with pale blue and green panels", "colours": coat(VW_WA)}]
    file_["models"] = [{"model": "Destroyer_UK_1939"}, {"from": "1940-05", "model": "Destroyer_UK_1940"}, {"from": "1941-06", "model": "Destroyer_UK_1941"},
                       {"from": "1942-01", "model": "Destroyer_UK_1942"}, {"from": "1942-11", "model": "Destroyer_UK"},
                       {"from": "1944-06", "model": "Destroyer_UK_1944"}]
    fits_ = []
    if hedgehog and hf is not None and year == 1943:
        fits_.append({"part": "radar.3", "from": "1943-06", "name": "the HF/DF birdcage on her mainmast"})
    if fits_:
        file_["fits"] = fits_
    if year in (1940, 1941, 1942, 1944):
        file_["year"] = year
    file_["year_note"] = {1939: "her fit of 1939-09 to 1940-04 (both sets of tubes, her pennant D78)",
                          1940: "her fit of 1940-05 to 1941-05 (the 12-pounder in place of the after tubes, her pennant I78)",
                          1941: "her fit of 1941-06 to 1941-12 (Y gun landed, the Type 286, 20 mm in the bridge wings)",
                          1942: "her fit of 1942-01 to 1942-10 (20 mm between the funnels, the Type 271 lantern)",
                          1943: "her fit from 1942-11: the Hedgehog in A gun's place; her file's `models` show the other fits",
                          1944: "her fit from 1944-06 (the forward tubes landed for two more 20 mm; the Admiralty Standard Scheme)"}[year]
    return m, yard
# ==== the V&W destroyer ================================================================================== (vw end)



BUILDERS = {
    "Battleship_UK": lambda fine: battleship("UK", fine),
    "Battleship_GER": lambda fine: battleship("GER", fine),
    "Battleship_USA": lambda fine: battleship("USA", fine),
    "Battleship_JAP": lambda fine: battleship("JAP", fine),
    "Battleship_ITA": lambda fine: battleship("ITA", fine),
    "Battleship_FRA": lambda fine: battleship("FRA", fine),
    "Battleship": lambda fine: battleship("PLAIN", fine),
    "Cruiser_UK": lambda fine: cruiser("UK", fine),
    "Cruiser_GER": lambda fine: cruiser("GER", fine),
    "Cruiser_USA": lambda fine: cruiser("USA", fine),
    "Cruiser_JAP": lambda fine: cruiser("JAP", fine),
    "Cruiser_ITA": lambda fine: cruiser("ITA", fine),
    "Cruiser": lambda fine: cruiser("PLAIN", fine),
    "Destroyer": lambda fine: destroyer("PLAIN", fine),
    "Destroyer_GER": lambda fine: destroyer("GER", fine),
    "Destroyer_USA": lambda fine: destroyer("USA", fine),
    "Destroyer_JAP": lambda fine: destroyer("JAP", fine),
    "Destroyer_UK": lambda fine: vw_destroyer(fine),
    "Destroyer_UK_1939": lambda fine: vw_destroyer(fine, year=1939),
    "Destroyer_UK_1940": lambda fine: vw_destroyer(fine, year=1940),
    "Destroyer_UK_1941": lambda fine: vw_destroyer(fine, year=1941),
    "Destroyer_UK_1942": lambda fine: vw_destroyer(fine, year=1942),
    "Destroyer_UK_1944": lambda fine: vw_destroyer(fine, year=1944),
    "Carrier": lambda fine: carrier("PLAIN", fine),
    "Carrier_USA": lambda fine: carrier("USA", fine),
    "Carrier_JAP": lambda fine: carrier("JAP", fine),
    "Submarine": lambda fine: submarine("PLAIN", fine),
    "Submarine_GER": lambda fine: submarine("GER", fine),
    "Submarine_USA": lambda fine: submarine("USA", fine),
    "Submarine_UK": lambda fine: submarine("UK", fine),
    "Submarine_UK_1940": lambda fine: submarine("UK", fine, year=1941),
    "Submarine_UK_G3": lambda fine: submarine("UK", fine, group=3, year=1943, radar="291"),
    "Submarine_JAP": lambda fine: submarine("JAP", fine),
    "Submarine_JAP_1944": lambda fine: submarine("JAP", fine, year=1944, radar="22"),
    "Submarine_ITA": lambda fine: submarine("ITA", fine),
    "Submarine_ITA_1942": lambda fine: submarine("ITA", fine, year=1942),
    "Submarine_SOV": lambda fine: submarine("SOV", fine),
    "Submarine_FRA": lambda fine: submarine("FRA", fine),
    "Submarine_FRA_1943": lambda fine: submarine("FRA", fine, year=1943, radar="SJ"),
}

# American wooden decks were stained dark blue for the war (the art director, 2026-11-18; pale wood was the peacetime
# deck): by the month, as an aircraft's coats are. A ship's file lists such coats under `schemes`, each
# {from: YYYY-MM, name, colours (only the paints that change)}; the game paints her in the last one whose month has come.
DECK_STAIN = {"USA": ("1941-12", "decks stained dark blue", "3E4B5C")}


def _by_month(build, tag):
    def made(fine):
        m, yard = build(fine)
        when, name, stain = DECK_STAIN[tag]
        names = list(m.paints)
        used = {names[p] for p in m.fpaint}
        if "planks" in used:
            colours = {"planks": stain}
            if "flight" in used and m.paints["flight"] == m.paints["planks"]:
                colours["flight"] = stain                # (a carrier's lifts and round-downs, planked as her deck is)
            m.info.setdefault("file", {})["schemes"] = [{"from": when, "name": name, "colours": colours}]
        return m, yard
    return made


for _name in list(BUILDERS):
    if _name.rpartition("_")[2] in DECK_STAIN:
        BUILDERS[_name] = _by_month(BUILDERS[_name], _name.rpartition("_")[2])


def in_month(m, month=None, variant=None):
    """For the pictures: paints a ship as she is in a month (YYYY-MM); with no month, in her last coat. A part her
    file's `fits` says came later than the month (and what hangs from it) is left out. `variant`: the name of one of
    her file's `variants` (paints the game may choose for a boat whatever the month), laid over the coat."""
    coats = [c for c in m.info.get("file", {}).get("schemes", []) if month is None or c["from"] <= month]
    if coats:
        m.paints.update(coats[-1]["colours"])
    for v_ in m.info.get("file", {}).get("variants", []):
        if variant is not None and v_["name"] == variant:
            if month is not None and (month < v_.get("from", "0000-00") or month > v_.get("until", "9999-99")):
                continue          # (a variant of some years only: its `from` and `until`)
            m.paints.update(v_["colours"])
    later = {m.part_at[f["part"]] for f in m.info.get("file", {}).get("fits", []) if month is not None and month < f["from"] and f["part"] in m.part_at}
    if later:
        def gone(i):
            while i >= 0:
                if i in later:
                    return True
                i = m.parts[i].parent
            return False
        keep = [k for k, pi in enumerate(m.fpart) if not gone(pi)]
        for name in ("faces", "fpaint", "fpart", "fsmooth", "fcoat"):
            setattr(m, name, [getattr(m, name)[k] for k in keep])
    return m


# the ships of a convoy and a landing (merchants.py) are built with this file's pieces, so they are brought in last
import merchants  # noqa: E402

BUILDERS.update(merchants.BUILDERS)

# the sub hunters (escorts.py): corvettes, frigates, escort destroyers and escort ships, built with this file's pieces
import escorts  # noqa: E402

BUILDERS.update(escorts.BUILDERS)
