"""The fine merchantmen (see fineships.py, which writes them out): the freighter, the tanker, the troopship.

Their hulls, islands, masts, hatches and guns stand where the plain models' do (merchants.py). Their two guns, bow and
stern, are the plain models' own mountings on platforms of the same height, and nobody stands at them here: the battle
puts its own crews there.
"""
import math

import fineships as fs  # noqa: I001  (bpy first: mathutils comes with it)
import merchants as mer
import shipfit as fit
from finebig import alley, deckhouse, edge_rail, gangway, sides, storey, tub_on
from fineships import Ship
from mathutils import Vector
from rigid import PORT, STBD, X, Y, Z, lerp
from shipfit import Frame, _offset, man, rail, rpoly, rr, sym


def ship(name, title, hull, bx, hull_hex, upper=None, deck="5C4E48", more=None, deck_paint="deck"):
    c = mer.paints_for(hull_hex, upper, deck)
    c.update({"boat": "C9C6BC", "bag": "8A8272", "crate": "9A8058", "tarp": "4A4F45", "float": "B8A98A"})
    c.update(more or {})
    return Ship(name, title, "merchant", "PLAIN", dict(hull, rows=(1.4, 2.0, 2.6), upper=3), break_x=bx, colours=c, deck=deck_paint, frames=130)


# ---- cargo gear ------------------------------------------------------------------------------------------------------------
def hatch(S, x, long, wide, z, high=1.0, nets=True):
    """A cargo hatch: a steel coaming with its stays and its rolled edge, the boards' ridge under the tarpaulin, the
    tarpaulin's skirt wedged behind battens all round, three locking bars over it. Returns the height of its top."""
    m = S.m
    S.on(x)
    F = Frame(m, (x, 0, z))
    a, b = long / 2, wide / 2
    pl = rr(a, -a, -b, b, .12, 1)
    F.slab(pl, -.05, high - .3, "upper")
    F.slab(_offset(pl, .07), high - .42, high - .3, "upper", bottom=True)
    n, k = 10, 6
    h = lambda s, t: high + .06 + .20 * (1 - (2 * t - 1) ** 2) + .025 * math.sin(s * long * 2.1) * (1 - (2 * t - 1) ** 2)
    rows = [[F.p((lerp(-a - .03, a + .03, i / n), lerp(-b - .03, b + .03, j / k), h(i / n, j / k))) for j in range(k + 1)] for i in range(n + 1)]
    m.sheet(rows, "tarp", Z)
    F.loft([[(*q, high - .34) for q in _offset(pl, .045)], [(*q, high + .05) for q in _offset(pl, .04)]], "tarp", (False, False))
    for s in (-1, 1):
        F.bar((-a, s * (b + .07), high - .16), (a, s * (b + .07), high - .16), .05, .09, "steel")
        F.bar((s * (a + .07), -b, high - .16), (s * (a + .07), b, high - .16), .05, .09, "steel")
        for i in range(int(long / 1.1)):
            xx = lerp(-a + .5, a - .5, i / max(1, int(long / 1.1) - 1))
            F.plate([(xx, s * b, high - .42), (xx, s * (b + .2), high - .42), (xx, s * (b + .24), 0), (xx, s * b, 0)], .05, "upper")
            F.box((xx + .4, s * (b + .1), high - .16), (.16, .1, .16), "crate", top=(.6, .9))
        for i in range(max(2, int(wide / 1.4))):
            yy = lerp(-b + .5, b - .5, i / max(1, int(wide / 1.4) - 1))
            F.plate([(s * a, yy, high - .42), (s * (a + .2), yy, high - .42), (s * (a + .24), yy, 0), (s * a, yy, 0)], .05, "upper")
    for t in (.2, .5, .8):
        xx = lerp(-a, a, t)
        pts = [(xx, s * b * w, high + .10 + .20 * (1 - w * w)) for s, w in ((-1, 1.02), (-1, .5), (-1, 0), (1, .5), (1, 1.02))]
        for p, q in zip(pts, pts[1:]):
            F.bar(p, q, .09, .03, "steel")
    return z + high + .24


def winch(S, x, y, z, yaw=0.0, hand=True):
    """A steam cargo winch: bed, side frames, the wire on its barrel, gear wheels, warping ends, two slanted cylinders."""
    F = Frame(S.on(x), (x, y, z), yaw)
    F.box((0, 0, .1), (1.9, 1.7, .2), "steel")
    for s in (-1, 1):
        F.plate([(.55, s * .62, .2), (-.75, s * .62, .2), (-.3, s * .62, 1.12), (.22, s * .62, 1.12)], .09, "upper")
        F.lathe((0, s * .70, .8), (0, s, 0), [(0, .1), (.05, .2), (.1, .16), (.32, .15), (.38, .24), (.42, .24)], "steel", 12)
        F.lathe((-.75, s * .4, .42), (1, 0, .36), [(0, .17), (.5, .17), (.52, .08), (.75, .06)], "upper", 10)
    F.lathe((0, -.58, .8), (0, 1, 0), [(0, .36), (.05, .36), (.06, .22)], "steel", 14, (True, False))
    F.lathe((0, -.52, .8), (0, 1, 0), [(0, .25), (.9, .25)], "rope", 14, (False, False))
    F.lathe((0, .38, .8), (0, 1, 0), [(0, .22), (.01, .5), (.10, .5), (.12, .2)], "steel", 18)
    F.lathe((-.52, .39, .62), (0, 1, 0), [(0, .2), (.09, .2)], "steel", 12)
    F.pipe([(-.9, -.75, .2), (-.9, -.75, 1.15), (-.7, -.75, 1.25)], .03, "steel", 5)
    if hand:
        man(F.sub((-1.35, -.7, 0)), "haul")


def boom(S, foot, tip, r=.15):
    """A derrick boom with its gooseneck, its band and head block, the hook hanging or hauled in."""
    m = S.m
    foot, tip = Vector(foot), Vector(tip)
    d = tip - foot
    L = d.length
    m.lathe(foot, d, [(0, r * .75), (L * .06, r * .85), (L * .45, r), (L * .94, r * .7), (L, r * .6)], "upper", 10)
    m.lathe(foot - Z * .22, Z, [(0, r * 1.1), (.36, r * 1.1)], "steel", 10)
    F = Frame(m, tip)
    F.lathe((0, -.07, -.16), (0, 1, 0), [(0, .15), (.14, .15)], "steel", 10)
    F.box((0, 0, .12), (.2, .16, .14), "steel")


def cargo_mast(S, x, z, high, fore=None, aft=None, half=3.0, top_mast=True, crew=True, rest=True, nest=False):
    """A mast between two hatches on its house: crosstree and topmast, a derrick to each side over each hatch lying in its
    crutch, topping lifts, runners and guys, the winches on their platform, shrouds with ratlines. Returns the masthead."""
    m, y = S.m, S.y
    S.on(x)
    top = z
    pl = rr(x + 2.2, x - 2.2, -half, half, .35, 3)
    top = z + 2.4
    fit.house(m, 0, 0, 0, z, 2.4, plan=pl, on=S.D)
    for hand in (PORT, STBD):
        fit.dress(m, x + 1.9, x - 1.9, hand * half, z + .1, 2.3, hand, 41, doors=(.5,), scuttles=False)
        fit.ladder(Frame(m, (x + 2.2, hand * (half - .7), z)), (0, 0, 0), 2.4, .4)
        for way, reach in ((1, fore), (-1, aft)):
            if reach:
                winch(S, x + way * 1.25, hand * (half - 1.15), top, 180 if way > 0 else 0, hand == PORT and crew)
    F = Frame(m, (0, 0, 0))
    r = .36
    m.lathe((x, 0, top - .05), Z, [(0, r * 1.35), (.25, r * 1.35), (.3, r), (high * .55, r * .84), (high * .60, r * .9), (high * .62, r * .5)], "upper", 14)
    cross = top + high * .58
    F.slab(rr(x + .55, x - .55, -1.75, 1.75, .2, 2), cross - .06, cross + .06, "upper", "deck", bottom=True)
    for s in (-1, 1):
        F.bar((x, s * .2, cross - 1.0), (x, s * 1.6, cross - .08), .1, .12, "upper")
        F.lathe((x, s * 1.55, cross + .06), (0, 0, 1), [(0, .06), (.8, .05)], "upper", 8)
    q = [Vector((*v, cross + .06)) for v in rr(x + .5, x - .5, -1.7, 1.7, .18, 1)]
    rail(m, q + [q[0]], .9, 1.2, 2)
    head = Vector((x - .1, 0, top + high))
    m.lathe((x - .1, 0, cross - .6), Z, [(0, .19), (high * .25, .15), (high * .42 + .6, .05)], "upper", 12)
    for t in (.80, .92):
        F.lathe((x + .12, 0, top + high * t), (0, 0, 1), [(0, .05), (.03, .1), (.24, .1), (.28, .04)], "lamp", 8)
    m.lathe((x - .1, -high * .16, top + high * .86), Y, [(0, .03), (high * .16, .07), (high * .32, .03)], "upper", 8)
    ends = [Vector((x - .1, s * high * .15, top + high * .86)) for s in (-1, 1)]
    for i in range(int(high * .56 / .36)):                      # rungs
        zz = top + .5 + i * .36
        F.pipe([(x - r * .8, -.18, zz), (x - r - .16, -.18, zz), (x - r - .16, .18, zz), (x - r * .8, .18, zz)], .014, "steel", 3)
    for way, reach in ((1.0, fore), (-1.0, aft)):
        if not reach:
            continue
        for hand in (PORT, STBD):
            S.on(x)
            foot = Vector((x + way * .75, hand * 1.25, top + .95))
            m.lathe((foot.x, foot.y, top - .03), Z, [(0, .24), (.75, .2), (.95, .15)], "steel", 10)
            tip = foot + Vector((way * reach * .96, hand * (1.3 if hand > 0 else 1.0), reach * (.20 if hand > 0 else .34)))
            boom(S, foot, tip)
            w = lambda a, b, rr_=.017: m.rod(a, b, rr_, "rope", sides=3, caps=(False, False), smooth=False)
            c = Vector((x, hand * 1.5, cross))
            w(c, tip)
            w(c - Z * .3 + X * way * .1, tip.lerp(foot, .02), .012)
            e = min(S.edge(tip.x) - .4, abs(tip.y) + 5)
            w(tip, Vector((tip.x - way * 1.6, hand * e, S.D(tip.x, e) + .9)), .012)
            w(tip, Vector((x + way * 1.4, hand * (half - 1.1), top + .8)), .012)
            if hand > 0:
                w(tip - Z * .3, tip - Z * 2.2, .012)
                G = Frame(m, tip - Z * 2.3)
                G.box((0, 0, 0), (.14, .2, .36), "steel")
                G.pipe([(0, 0, -.18), (0, 0, -.36), (.11, 0, -.46), (.18, 0, -.34)], .028, "steel", 5)
            else:                                               # its crutch
                p = tip.lerp(foot, .12)
                if p.z - S.D(p.x, p.y) < 4.5:
                    for s in (-.5, .5):
                        m.rod((p.x + s * .9, p.y, S.D(p.x, p.y)), (p.x, p.y, p.z - .12), .05, "upper", sides=6)
    e = S.edge(x) - .3
    for hand in (PORT, STBD):                                    # shrouds and ratlines
        foot = [Vector((x + dx, hand * (S.edge(x + dx) - .3), S.D(x + dx, e) + 1.0)) for dx in (-1.8, -.6, .6, 1.8)]
        h0 = Vector((x, hand * .3, cross - .35))
        for f in foot:
            m.rod(f, h0, .02, "rope", sides=3, caps=(False, False), smooth=False)
            m.rod(f - Z * .75, f, .035, "steel", sides=5)
        for i in range(1, 16):
            t = i / 19
            m.rod(foot[0].lerp(h0, t), foot[-1].lerp(h0, t), .012, "rope", sides=3, caps=(False, False), smooth=False)
    if nest:
        fit.tub(m, (x + .5, 0, cross + 1.6), .6, 1.0, 16, ribs=0, shelf=.3)
        man(Frame(m, (x + .55, 0, cross + 1.62)), "look")
    S.ends = ends
    return head


def posts(S, x, z, high, apart, reach=None, way=-1.0):
    """A pair of derrick posts, tied at their heads, each with its boom; their heads are the holds' ventilators."""
    m = S.m
    S.on(x)
    for hand in (PORT, STBD):
        m.lathe((x, hand * apart, z - .05), Z, [(0, .46), (.2, .46), (.24, .34), (high * .9, .28), (high, .3), (high + .1, .44), (high + .35, .44), (high + .5, .2)], "upper", 14)
        if reach:
            foot = Vector((x + way * .55, hand * apart, z + 1.1))
            tip = foot + Vector((way * reach * .94, -hand * apart * .4, reach * .34))
            boom(S, foot, tip, .13)
            m.rod((x, hand * apart, z + high), tip, .017, "rope", sides=3, caps=(False, False), smooth=False)
            m.rod(tip, (tip.x, tip.y, tip.z - 1.6), .012, "rope", sides=3, caps=(False, False), smooth=False)
            Frame(m, tip - Z * 1.7).box((0, 0, 0), (.14, .2, .34), "steel")
        for i in range(int(high / .4)):
            zz = z + .4 + i * .4
            Frame(m, (x, hand * apart, 0)).pipe([(.26, -.16, zz), (.44, -.16, zz), (.44, .16, zz), (.26, .16, zz)], .012, "steel", 3)
    m.lathe((x, -apart, z + high * .93), Y, [(0, .13), (apart * 2, .13)], "upper", 10)


def stand(S, x, z, r, high, wall=.48, open_to=None):
    """The platform of a gun at bow or stern: the height the plain model gives it, a flared drum, brackets, its screen."""
    m = S.m
    S.on(x)
    m.lathe((x, 0, z - .06), Z, [(0, r * .52), (high * .7, r * .52), (high + .1, r * .86)], "upper", 28, (False, False))
    for k in range(8):
        t = 2 * math.pi * (k + .5) / 8
        F = Frame(m, (x, 0, z), math.degrees(t))
        F.plate([(r * .5, 0, high * .2), (r * .5, 0, high + .02), (r * .95, 0, high + .02)], .05, "upper")
    fit.tub(m, (x, 0, z + high + .2), r, wall, 28, floor="deck", shelf=.22, open_to=open_to, gap=36)
    fit.ladder(Frame(m, (x + (-r if open_to == 180 else r), .3, z), 180 if open_to == 180 else 0), (-.1, 0, 0), high + .3, .4)
    for k in range(5):                                           # ready-use lockers inside its screen
        t = math.radians((180 if open_to != 180 else 0) + (k - 2) * 26 + (180 if open_to == 180 else 0))
        G = Frame(m, (x + math.cos(t) * (r - .22), math.sin(t) * (r - .22), z + high + .22), math.degrees(t))
        if k != 2:
            G.box((0, 0, .24), (.26, .5, .46), "ammo", top=(.85, .92))
    return z + high + .22


def light_tub(S, x, y, z, bearing, r=1.15, up=0.0, edge=None):
    for hand in (PORT, STBD):
        zt = tub_on(S, x, hand * y, z, r, edge, None, .95, open_to=-hand * 90 if bearing < 95 else -hand * 60, gap=50, up=up, sides_=20)
        fit.oerlikon(S.y, x, hand * y, zt, hand * bearing, 24, 2, room=r)


def boats(S, x, y, z, long, out=1.35, high=3.5, covers=(True, False), lift=.95):
    for hand, cov in zip((PORT, STBD), covers):
        F = Frame(S.on(x), (x, hand * y, z), 0 if hand > 0 else 180)
        fit.davits(F, (0, 0, 0), long, high, out, lift, 2.2)
        G = F if hand > 0 else F.sub((0, out, lift), 180)
        fit.boat(G, (0, out, lift) if hand > 0 else (0, 0, 0), long, 2.2, 1.05, "whaler", cover=cov)


def step_wall(S, x):
    """The bulkhead where the deck steps up to a forecastle or a poop: doors, scuttles, ladders, a rail along the top."""
    m, h = S.m, S.h
    a, b = h.deck_z(x + .3), h.deck_z(x - .3)
    face = 1.0 if a < b else -1.0
    lo, hi = min(a, b), max(a, b)
    S.on(x - face * .3)
    half = h.half_at(x) - .12
    m.box((x + face * .02, 0, (lo + hi) / 2), (.1, 2 * half, hi - lo), "upper")
    w1 = h.half_at(x - face * 1.25) - .1                    # (the deck behind her edge, level to the wall)
    m.prism([(x + face * .05, half), (x - face * 1.25, w1), (x - face * 1.25, -w1), (x + face * .05, -half)][::int(face)], hi - .12, hi + .012, "upper", top_paint="deck")
    B = Frame(m, (x + face * .07, 0, S.D(x + face * .4)), 0 if face > 0 else 180)
    for s in (-1, 1):
        fit.door(B, (0, s * half * .4, .0), .7, 1.62, .25, ajar=105 if s > 0 else 0)
        for t in (.16, .62):
            fit.scuttle(B, (0, s * half * t, 1.55), .17, 12)
        fit.pipe_run(B, (0, s * .3, 2.0), (0, s * (half - .4), 2.0), 2, .035)
        yy = s * (half - .75)
        fit.stairs(m, (x + face * 2.1, yy, S.D(x + face * 2.1, yy)), (x + face * .02, yy, hi + .06), .6)
    fit.hose(B, (0, half * .27, 1.0))
    rail(m, [(x - face * .15, -(half - 1.2), S.D(x - face * .3, half - 1)), (x - face * .15, 0, S.D(x - face * .3)), (x - face * .15, half - 1.2, S.D(x - face * .3, half - 1))], 1.02, 1.6, 3)


def bulwark(S, x0, x1, high=1.05):
    """A well deck's bulwark: her side carried up, freeing ports with their bars, stays inside, a broad capping rail."""
    mer.bulwark(S.y, x0, x1, high, 2.0)
    m = S.m
    fore, rear = max(x0, x1), min(x0, x1)
    n = int((fore - rear) / 1.6)
    for hand in (PORT, STBD):
        for k in range(n):
            x = lerp(rear, fore, (k + .5) / n)
            e = S.h.half_at(x)
            z = S.h.deck_z(x)
            F = Frame(S.on(x), (x, hand * (e - .06), z), -90 * hand)
            F.plate([(0, 0, 0), (.42, 0, 0), (.08, 0, high - .02), (0, 0, high - .02)], .04, "upper")
        P = [Vector((lerp(rear, fore, k / 24), hand * (S.h.half_at(lerp(rear, fore, k / 24)) - .03), S.h.deck_z(lerp(rear, fore, k / 24)) + high + .05)) for k in range(25)]
        for a, b in zip(P, P[1:]):
            S.on((a.x + b.x) / 2)
            Frame(m, (0, 0, 0)).bar(a, b, .24, .06, "upper")


def windlass(S, x, k=1.0):
    F = S.F(x, 0)
    F.box((0, 0, .12), (2.0 * k, 3.6 * k, .24), "steel")
    for s in (-1, 1):
        for y in (.35, 1.45):
            F.plate([(.7 * k, s * y * k, .2), (-.8 * k, s * y * k, .2), (-.3 * k, s * y * k, 1.35 * k), (.3 * k, s * y * k, 1.35 * k)], .12, "upper")
        F.lathe((0, s * .5 * k, .85 * k), (0, s, 0), [(0, .3 * k), (.08, .55 * k), (.18, .55 * k), (.3, .34 * k), (.42, .34 * k), (.54, .55 * k), (.64, .55 * k), (.72, .3 * k)], "steel", 16)
        F.lathe((0, s * 1.52 * k, .85 * k), (0, s, 0), [(0, .2 * k), (.1, .34 * k), (.2, .26 * k), (.55, .24 * k), (.66, .38 * k), (.72, .38 * k)], "steel", 14)
        F.lathe((-.9 * k, s * .9 * k, .5), (1, 0, .3), [(0, .22), (.6, .22), (.62, .1), (.9, .08)], "upper", 12)
    F.lathe((0, -.3 * k, .85 * k), (0, 1, 0), [(0, .72 * k), (.1, .72 * k), (.12, .3 * k), (.48, .3 * k), (.5, .72 * k), (.6, .72 * k)], "steel", 20)


def anchors(S, x_hawse, x_wind, spread, k=.8):
    h = S.h
    for hand in (PORT, STBD):
        S.m.use("fore")
        y0 = hand * min(spread, h.half_at(x_hawse) * .5)
        F = S.F(x_hawse, y0)
        F.pipe([(math.cos(2 * math.pi * i / 12) * .44, math.sin(2 * math.pi * i / 12) * .38, .05) for i in range(12)], .1, "steel", 6, closed=True)
        F.disc((0, 0, .035), (0, 0, 1), .4, "black", 12)
        fit.chain(S.m, [(x_hawse - .1, y0, 0), (x_wind + .6, hand * .9, 0)], S.D, .34)
        p, n = h.side(x_hawse + 1.2, h.deck_z(x_hawse) - 1.7, hand)
        fit.anchor(S.m, p, n, k)
        S.y.rust_at.append((p.x, p.y, p.z - .3, 4.5))


def bridge(S, plan1, z, plan_nav, plan_wheel, wing_half, x_mast, mast_high, yards=((.72, .32),), high1=2.4, win1=True, crowd=True):
    """A merchantman's bridge: the officers' house, over it the navigating bridge from side to side with its canvas
    dodger, the wheelhouse of wood and glass, the open monkey island on that with the standard compass."""
    m = S.m
    x0 = max(q[0] for q in plan1)
    z1 = storey(S, plan1, z, high1, win=(1.2, .66, .8) if win1 else None, win_x=x0 - .9, dress=None)
    hh = max(q[1] for q in plan1)
    sides(S, x0 - 1.0, min(q[0] for q in plan1) + .8, hh, z, high1, 3, (), (.2, .75))
    S.on(x0)
    m.prism(plan_nav, z1 + .02, z1 + .17, "upper", top_paint="planks", bottom=True, smooth=True)
    zf = z1 + .17
    e = [Vector((*q, zf)) for q in _offset(plan_nav, -.08)]
    xb = max(q[0] for q in plan_wheel)
    fr = sorted((q for q in e if q.x > xb - 2.6), key=lambda q: math.atan2(q.y, q.x - (xb - 2.7)))
    fit.bulwark(m, fr, 1.12, "upper", centre=(xb - 2.4, 0, zf), ribs=1.2)
    bk = sorted((q for q in e if q.x <= xb - 2.6), key=lambda q: math.atan2(q.y, -(q.x - (xb - 2.5))))
    if len(bk) > 1:
        rail(m, [fr[0]] + ([q for q in bk]) + [fr[-1]] if (fr[0] - bk[0]).length < (fr[0] - bk[-1]).length else [fr[-1]] + bk + [fr[0]], 1.05, 1.5, 3)
    # the wheelhouse: planked, big windows all round its front, boxes of sand against its sides
    z2 = storey(S, plan_wheel, zf, 2.3, win=(1.02, .84, .78), win_x=xb - 2.2, roof="planks", rails=True, paint=None) if False else storey(S, plan_wheel, zf, 2.3, win=(1.02, .84, .78), win_x=xb - 2.2, roof="planks", rails=True)
    hw = max(q[1] for q in plan_wheel)
    F = Frame(m, (0, 0, 0))
    for hand in (PORT, STBD):
        fit.door(Frame(m, (xb - 3.0, hand * hw, zf), 90 * hand), (0, 0, 0), .66, 1.75, .12, ajar=105 if hand > 0 else 0)
        for k in range(4):                                       # plastic armour slabs and sandbags against the wheelhouse
            F.box((xb - 4.0 - k * .62, hand * (hw + .16), zf + .52), (.58, .26, 1.0), "bag", top=(.96, .8))
        G = Frame(m, (xb - 1.2, hand * (wing_half - 1.1), zf), 55 * hand)
        fit.glasses(G, (.42, 0, 0), 1.22, 1.0)
        man(G.sub((-.08, 0, 0)), "look")
        fit.lamp(Frame(m, (xb - 1.9, hand * (hw + 1.2), zf), 70 * hand), (0, 0, 0), .18, 1.3)
        F.box((xb - 1.1, hand * (wing_half + .03), zf + .5), (.8, .06, .42), "red" if hand > 0 else "upper")    # her side lamps' boards
        for dx in (-.35, .35):
            F.bar((xb - 1.1 + dx, hand * (wing_half - .25), zf + .3), (xb - 1.1 + dx, hand * (wing_half + .04), zf + .3), .06, .05, "upper")
        fit.lifebuoy(Frame(m, (xb - 2.0, hand * (wing_half - .16), zf), -90 * hand), (0, 0, .62), .36)
        F.rod((xb - 2.2, hand * (wing_half - .7), S.D(xb - 2.2, wing_half - .7) if False else z), (xb - 2.2, hand * (wing_half - .7), z1), .07, "upper", sides=8)
        F.rod((xb - .2, hand * (wing_half - .7), z), (xb - .2, hand * (wing_half - .7), z1), .07, "upper", sides=8)
        fit.stairs(m, (min(q[0] for q in plan1) - 1.7, hand * (hh - .5), z), (min(q[0] for q in plan1) - .05, hand * (hh - .5), z1 + .1), .55)
    man(Frame(m, (xb - .55, 2.0, zf), 10), "ease", hat="cap")
    # the monkey island
    fit.compass(Frame(m, (xb - 1.6, 0, z2)), (0, 0, 0), 1.3)
    man(Frame(m, (xb - 2.4, .9, z2), 15), "look")
    fit.flagbag(Frame(m, (min(q[0] for q in plan_wheel) + .7, 1.3, z2), 0), (0, 0, 0), 1.3, 2, 4)
    head, ends = fit.mast(S.y, x_mast, z2, mast_high, lean=0.0, yards=yards, r=.13, ladder_=False)
    for i in range(3):
        m.rod((x_mast, .6 + i * .3, z2 + .9), ends[-1] + Vector((0, -.35 * i if ends[-1].y > 0 else .35 * i, 0)), .008, "rope", sides=3, caps=(False, False), smooth=False)
    return z1, zf, z2, head


def draped_tank(S, x, y, z, yaw=0):
    """A tank under its tarpaulin, chained down to the hatch: tracks showing below the canvas, the gun's length under it."""
    F = Frame(S.on(x), (x, y, z), yaw)
    for s in (-1, 1):
        F.slab([(2.5, s * 1.08 + .28), (-2.5, s * 1.08 + .28), (-2.5, s * 1.08 - .28), (2.5, s * 1.08 - .28)], .0, .55, "steel", top=[(2.9, s * 1.08 + .28), (-2.9, s * 1.08 + .28), (-2.9, s * 1.08 - .28), (2.9, s * 1.08 - .28)])
        for k in range(5):
            F.lathe((-1.9 + k * .95, s * 1.36, .3), (0, s, 0), [(0, .27), (.05, .27)], "steel", 10)
        for xx in (-2.2, 2.2):
            F.rod((xx, s * 1.3, .5), (xx * 1.35, s * 2.0, .0), .02, "steel", sides=4)
    pro = ((3.0, 1.45, .5, .9), (2.5, 1.5, .5, 1.15), (1.5, 1.52, .5, 1.45), (.9, 1.5, .5, 2.2), (-.6, 1.5, .5, 2.25), (-1.3, 1.5, .5, 1.5), (-2.7, 1.48, .5, 1.35), (-3.05, 1.4, .5, 1.0))
    rows = []
    for i, (xx, w, z0, z1) in enumerate(pro):
        j = .05 * math.sin(i * 2.3)
        rows.append([(xx, w + j, z0), (xx, w * .98, lerp(z0, z1, .55) + j), (xx, w * (.66 if z1 > 2 else .86), z1), (xx, 0, z1 + .08), (xx, -w * (.66 if z1 > 2 else .86), z1), (xx, -w * .98, lerp(z0, z1, .55) - j), (xx, -w - j, z0)])
    F.loft(rows, "tarp", (True, True), True)
    F.lathe((.8, 0, 1.9), (1, 0, .02), [(0, .22), (2.2, .16), (2.9, .13)], "tarp", 10)
    for xx in (-2.0, -.9, .6, 1.9):
        F.pipe([(xx, 1.56, .55), (xx, 1.5, 1.2), (xx, .9, 2.32 if -1.2 < xx < 1.0 else 1.55), (xx, -.9, 2.32 if -1.2 < xx < 1.0 else 1.55), (xx, -1.5, 1.2), (xx, -1.56, .55)], .018, "rope", 4)


def crate(S, x, y, z, long, wide, high):
    F = Frame(S.on(x), (x, y, z))
    F.box((0, 0, high / 2 + .1), (long, wide, high), "crate")
    for k in range(int(long / 1.5) + 1):
        xx = lerp(-long / 2 + .1, long / 2 - .1, k / int(long / 1.5))
        for s in (-1, 1):
            F.bar((xx, s * (wide / 2 + .03), .1), (xx, s * (wide / 2 + .03), high + .1), .16, .06, "crate", up=(0, 1, 0))
        F.bar((xx, -wide / 2, high + .13), (xx, wide / 2, high + .13), .16, .06, "crate")
        F.box((xx, 0, .04), (.16, wide + .2, .12), "crate")
    for s in (-1, 1):
        for zz in (.35, high - .1):
            F.bar((-long / 2, s * (wide / 2 + .04), zz), (long / 2, s * (wide / 2 + .04), zz), .06, .14, "crate")
        for xx in (-long * .3, long * .3):
            F.rod((xx, s * wide / 2, high + .16), (xx, s * (wide / 2 + .75), -.1), .018, "rope", sides=4)
    for t in (-long * .3, long * .3):
        F.rod((t, -wide / 2, high + .18), (t, wide / 2, high + .18), .018, "rope", sides=4)


def cargo_raft(S, x, y, z, hand):
    """A great box raft on its slanting skids at the shrouds, ready to slide."""
    F = Frame(S.on(x), (x, y, z), 90 * hand)
    for s in (-1, 1):
        F.bar((-.9, s * .9, 1.9), (.8, s * .9, .15), .1, .12, "upper")
        F.rod((-.9, s * .9, 0), (-.9, s * .9, 1.9), .06, "upper", sides=6)
    G = F.sub((-.05, 0, 1.22), 0, -46)
    G.box((0, 0, .14), (2.0, 2.6, .1), "float")
    G.box((0, 0, -.14 + .02), (2.0, 2.6, .1), "float")
    for k in range(6):
        G.box((-.9 + k * .36, 0, .22), (.22, 2.6, .05), "float")
    for s in (-1, 1):
        for t in (-.6, .2):
            G.lathe((t, s * 1.15, .02), (1, 0, 0), [(0, .13), (.7, .13)], "steel", 10)


def finish(S, guns, sockets=True, jack=None, ens=None):
    S.y.fire_points += guns
    return S.done(1.75, .28)


# =========================================================================================================================
def freighter():
    """The three-island cargo steamer: a forecastle, the bridge island with her tall funnel, a poop; four hatches, a mast
    with its derricks between each pair; crated aircraft and tanks under canvas on deck; her boats swung out."""
    L = 134.0
    S = ship("Freighter", "Freighter (our own model)", dict(L=L, B=17.4, D=3.4, T=7.4, sheer=1.0, sheer_aft=.7, rake=1.6, counter=5.5, flare=.2, fine=2.8, full=.62, bilge=6.0, step_at=49.0, step=2.5, step_aft_at=-52.0, step_aft=-2.5, wl_fore=.72),
             7.4, "575D61", "7B8286")
    m, y, h = S.m, S.y, S.h
    Z0 = y.deck(0.0)
    ix0, ix1 = 18.0, -14.0
    hw = min(h.half_at(ix0), h.half_at(ix1)) - .02
    Zb = Z0 - .3 + 2.8
    p = rr(ix0, ix1, -hw, hw, .5, 3)
    deckhouse(S, p, Z0 - .3, 2.8, ground=True, paint="hull", roof="deck")
    for x in [ix1 + 1.6 + 2.2 * i for i in range(14)]:
        for hand in (PORT, STBD):
            fit.scuttle(Frame(S.on(x), (x, hand * hw, Zb - 1.2), 90 * hand), (0, 0, 0), .19, 12)
    for face, x in ((0, ix0), (180, ix1)):
        B = Frame(S.on(x), (x, 0, S.D(x)), face)
        for s in (-1, 1):
            fit.door(B, (0, s * 5.2, 0), .72, 1.65, .25, ajar=100 if s * x > 0 else 0)
            fit.scuttle(B, (0, s * 3.4, 1.5), .19)
            fit.scuttle(B, (0, s * 1.8, 1.5), .19)
            way = 1 if face == 0 else -1
            fit.stairs(m, (x + way * 2.2, s * 6.9, S.D(x + way * 2.2, 6.9)), (x + way * .04, s * 6.9, Zb + .02), .6)
    edge_rail(S, p, Zb, boxes=((ix0 - .6, ix0 + .6, 6.4, 7.5), (ix0 - .6, ix0 + .6, -7.5, -6.4), (ix1 - .6, ix1 + .6, 6.4, 7.5), (ix1 - .6, ix1 + .6, -7.5, -6.4)))
    # the bridge
    P1 = rr(17.0, 9.2, -6.4, 6.4, .6, 4)
    nav = rpoly([(17.6, 2.5, .6), (17.0, hw - .3, .4), (13.0, hw, .3), (12.0, hw, .3), (11.8, 6.2, .2), (8.8, 6.2, .4), (8.8, -6.2, .4), (11.8, -6.2, .2), (12.0, -hw, .3), (13.0, -hw, .3), (17.0, -hw + .3, .4), (17.6, -2.5, .6)], .3, 3)
    wheel = rpoly(sym([(16.1, 2.4), (15.6, 3.5), (10.5, 3.7)]), .4, 3)
    t1, zf, t2, sig = bridge(S, P1, Zb, nav, wheel, hw, 11.6, 6.0)
    light_tub(S, 9.0, hw - 1.3, Zb, 60, 1.15, up=1.4)
    for hand in (PORT, STBD):
        S.on(10)
        fit.raft(Frame(m, (13.0, hand * 6.5, Zb + 1.25)), (0, 0, 0), 2.4, 1.15, .15, tilt=-hand * 84, legs=False)
    posts(S, 8.0, Zb, 9.5, 3.4, 7.0, -1.0)
    hatch(S, 3.4, 5.2, 5.6, Zb - .02, .8)
    winch(S, 6.7, 1.6, Zb, 0, True)
    winch(S, 6.7, -1.6, Zb, 0, False)
    # the engineers' house, funnel, boats
    c0, c1 = .2, -13.4
    pc = rr(c0, c1, -5.6, 5.6, .6, 4)
    Zc = deckhouse(S, pc, Zb, 2.4, roof="planks")
    sides(S, c0 - .8, c1 + .8, 5.6, Zb, 2.4, 12, (), (.15, .45, .85))
    edge_rail(S, pc, Zc, boxes=((-7, 1, 4.6, 6), (-7, 1, -6, -4.6), (-13.2, -6.6, 4.6, 6), (-13.2, -6.6, -6, -4.6)))
    fx = -5.4
    fit.house(m, fx + 3.0, fx - 3.6, 2.7, Zc, 1.3, r=.5)
    fit.funnel(y, fx, Zc + 1.3, 10.5, 4.4, 3.8, .04, .14, "US", n=36, platform=.62)
    S.on(fx)
    G = Frame(m, (fx - 5.6, 0, Zc))                              # the engine-room skylight, its lids propped open
    G.box((0, 0, .4), (2.2, 2.4, .8), "upper")
    for s in (-1, 1):
        for xx in (-.55, .55):
            G.box((xx, s * .62, 1.0), (.95, 1.1, .07), "upper", roll=s * -22)
            for q in (-.22, .22):
                G.disc((xx + q, s * .64, 1.05), (0, s * .37, .93), .16, "glass", 10)
    for cx, cy in ((fx + 3.9, 1.7), (fx + 3.9, -1.7), (fx - 4.0, 2.5), (fx - 4.0, -2.5)):
        fit.cowl(Frame(S.on(cx), (cx, cy, Zc)), (0, 0, 0), .5, 2.7 if cx > fx else 2.2, 16)
    for bx_ in (-3.0, -10.0):
        boats(S, bx_, 4.55, Zc, 6.6, covers=(bx_ < -5, bx_ > -5))
    for hand in (PORT, STBD):
        man(Frame(m, (-6.5, hand * 5.2, Zc), 90 * hand), "stand")
        man(Frame(m, (-1.6, hand * (hw - .5), Zb), 90 * hand), "rail")
        man(Frame(m, (6.0, hand * (hw - .9), Zb), 140 * hand), "ease")
        for q, xx in enumerate((-4.0, -9.0, 4.5)):
            fit.locker(Frame(S.on(xx), (xx, hand * (hw - .8), Zb)), (0, 0, 0), (1.4, .5, .7))
    # ---- the well decks
    tops = {}
    for hx, long, wide in ((41.0, 9.5, 6.4), (24.3, 10.4, 7.0), (-21.6, 10.4, 7.0), (-41.2, 9.6, 6.4)):
        tops[hx] = hatch(S, hx, long, wide, y.deck(hx) - .07 + .15)
    fore_head = cargo_mast(S, 33.0, y.deck(33.0) + .1, 17.5, 9.4, 9.8, nest=True)
    main_head = cargo_mast(S, -31.3, y.deck(-31.3) + .1, 17.5, 9.8, 9.4)
    bulwark(S, 18.15, 48.9)
    bulwark(S, -51.9, -14.15)
    for hand in (PORT, STBD):
        for vx in (46.9, 19.9, -16.2, -48.4):
            fit.cowl(S.F(vx, hand * (h.half_at(vx) - 2.0)), (0, 0, 0), .44, 2.2, 14)
        for rx in (29.2, -27.6):
            cargo_raft(S, rx, hand * (h.half_at(rx) - 1.5), S.D(rx, 6), hand)
        for x in (38.0, 21.6, -24.8, -44.0):
            F = S.F(x, hand * (h.half_at(x) - .95))
            F.lathe((0, 0, 0), (0, 0, 1), [(0, .29), (.88, .29)], "steel", 12)
            F.lathe((.66, 0, 0), (0, 0, 1), [(0, .29), (.88, .29)], "steel", 12)
        crate(S, 24.3, hand * 1.8, tops[24.3] - .02, 9.0, 3.0, 2.5)
        for x, yaw, pose in ((44.4, 160, "haul"), (28.8, 20, "point"), (-19.0, 90, "ease"), (-37.4, 180, "haul"), (-46.6, 90, "stand")):
            man(S.F(x, hand * (h.half_at(x) - 2.6), None, yaw * hand), pose)
    draped_tank(S, -18.6, 0.0, tops[-21.6] - .1)
    draped_tank(S, -25.0, 0.0, tops[-21.6] - .1)
    # ---- forecastle and poop
    step_wall(S, 49.0)
    step_wall(S, -52.0)
    anchors(S, L * .472, 60.2, 1.6)
    windlass(S, 60.2, .9)
    gz = stand(S, 53.6, y.deck(53.6), 2.3, 1.2, open_to=180)
    mer.gun(y, "turret.A", 53.6, gz, 2.2, 3.2, .076, 0.0, (-5, 80))
    p0, p1 = -53.6, -57.6
    ph = min(3.6, h.half_at(p1) - 1.1)
    pp = rr(p0, p1, -ph, ph, .5, 4)
    Zp = deckhouse(S, pp, y.deck(p0), 2.3, ground=True)
    sides(S, p0 - .5, p1 + .5, ph, y.deck(p0), 2.3, 9, (), (.5,))
    edge_rail(S, pp, Zp, gaps=((-55.6, ph - 1.1, 1.5), (-55.6, 1.1 - ph, 1.5)))
    light_tub(S, -55.6, ph - 1.1, Zp, 125, 1.15, edge=ph)
    sx = -61.6
    gz = stand(S, sx, y.deck(sx), 2.6, 1.3, open_to=0)
    mer.gun(y, "turret.Y", sx, gz, 2.8, 4.4, .1, 180.0, (-5, 35))
    S.deck_rails(49.3, L * .49)
    S.deck_rails(-L * .488, -52.3)
    S.scuttles(50.5, 62.5, 1.3, 2.4, .18, low=2)
    S.scuttles(-63.0, -53.0, 1.3, 2.4, .18, low=2)
    S.bitts((L * .43, 47.0, 20.5, -16.5, -49.8, -L * .45), .85, 1.0)
    for hand in (PORT, STBD):
        fit.reel(S.F(51.6, hand * 4.0), (0, 0, 0), .5, .9)
        fit.mushroom(S.F(57.0, hand * 2.6), (0, 0, 0), .34, .9)
        fit.mushroom(S.F(-59.0, hand * 3.4), (0, 0, 0), .3, .8)
        man(S.F(58.4, hand * 2.0, None, 20 * hand), "haul")
        man(S.F(-53.0, hand * 5.0, None, 100 * hand), "stand")
    fit.dc_rack(S.F(-65.4, 0), (0, 0, 0), 2, .24, .7) if False else None
    gangway(S, 0.0, 1.9, 8.5)
    S.cable(-62, 62, .5, .06)
    ens, jack = S.staffs(5.0, -L * .492, off=.62)
    S.wires([(fore_head, jack - Z * .2, 0), (fore_head - Z * .3, sig - Z * .1, .6), (sig - Z * .1, main_head - Z * .3, 1.6), (main_head, ens + Z * 4.5, 0)])
    S.screws(1, 4, 2.6)
    return finish(S, [(41.0, 0.0, tops[41.0]), (13.0, 0.0, t2), (fx + 3.0, 0.0, Zc + 1.3), (-21.6, 0.0, tops[-21.6] + 1.5), ((p0 + p1) / 2, 0.0, Zp)])


# =========================================================================================================================
def pipes(S, x0, x1, ys):
    """Cargo pipes along the deck on their chairs, with flanges, bends and valves."""
    m = S.m
    for part, a, b in mer.split(S.y, x0, x1):
        n = max(1, int((a - b) / 6.0))
        xs = [lerp(b, a, k / n) for k in range(n + 1)]
        for yy, r in ys:
            m.use(part)
            F = Frame(m, (0, 0, 0))
            F.pipe([(x, yy, S.D(x, yy) + .55) for x in xs], r, "upper", 10)
            for x in xs[1:]:
                z = S.D(x, yy)
                F.box((x - .5, yy, z + .25), (.16, r * 2.6, .5), "steel", top=(.8, .8))
                m.lathe((x - .09, yy, z + .55), X, [(0, r * 1.55), (.2, r * 1.55)], "upper", 12)
        m.use(part)


def valve(F, at, r=.24, high=.7):
    a = Vector(at)
    F.lathe(a, (0, 0, 1), [(0, .13), (.2, .15), (.3, .05), (high, .04)], "steel", 6, (False, False))
    F.pipe([a + Vector((math.cos(2 * math.pi * i / 10) * r, math.sin(2 * math.pi * i / 10) * r, high)) for i in range(10)], .025, "red", 3, closed=True)
    for i in range(2):
        t = math.pi * i / 2
        F.rod(a + Vector((math.cos(t) * r, math.sin(t) * r, high)), a + Vector((-math.cos(t) * r, -math.sin(t) * r, high)), .014, "red", sides=4)


def catwalk(S, x0, z0, x1, z1, wide=1.3):
    """The gangway from island to island over the tank deck, on its trestles, railed, with pipes slung under it."""
    m = S.m
    zf = lambda x: lerp(z0, z1, (x - x0) / (x1 - x0))
    for part, a, b in mer.split(S.y, x0, x1):
        m.use(part)
        F = Frame(m, (0, 0, 0))
        F.slab([(a, wide / 2), (b, wide / 2), (b, -wide / 2), (a, -wide / 2)], 0, .001, "planks") if False else None
        n = max(1, int((a - b) / 3.2))
        xs = [lerp(b, a, k / n) for k in range(n + 1)]
        for p, q in zip(xs, xs[1:]):
            F.bar((p, 0, zf(p) - .03), (q, 0, zf(q) - .03), wide, .06, "planks", up=(0, 0, 1))
            for s in (-1, 1):
                F.bar((p, s * wide / 2, zf(p) - .1), (q, s * wide / 2, zf(q) - .1), .07, .16, "upper")
        for k, x in enumerate(xs):
            if b + .5 < x < a - .5:
                g = S.D(x)
                for s in (-1, 1):
                    F.rod((x, s * wide * .62, g - .04), (x, s * wide * .42, zf(x) - .1), .06, "upper", sides=8)
                if zf(x) - g > 1.5:
                    F.rod((x, -wide * .6, g + .3), (x, wide * .44, zf(x) - .4), .03, "upper", sides=5)
                    F.rod((x, wide * .6, g + .3), (x, -wide * .44, zf(x) - .4), .03, "upper", sides=5)
        for s in (-1, 1):
            rail(m, [Vector((x, s * (wide / 2 - .04), zf(x))) for x in (xs[0] + .1, (xs[0] + xs[-1]) / 2, xs[-1] - .1)], 1.0, 1.9, 3)
        F.pipe([(xs[0], wide * .3, zf(xs[0]) - .28), (xs[-1], wide * .3, zf(xs[-1]) - .28)], .06, "upper", 8)


def tank_lid(S, x, y):
    """The lid of a tank: a round trunk, the lid with its dogs and wheel, a sighting port, its vent pipe with the gooseneck."""
    F = S.F(x, y)
    F.lathe((0, 0, -.05), (0, 0, 1), [(0, .74), (.1, .74), (.12, .64), (.62, .64), (.64, .74), (.72, .74), (.78, .62), (.84, .2)], "upper", 18, (False, True))
    for k in range(4):
        t = 2 * math.pi * k / 4
        F.box((math.cos(t) * .72, math.sin(t) * .72, .68), (.14, .1, .24), "steel", yaw=math.degrees(t))
    F.pipe([(math.cos(2 * math.pi * i / 10) * .2, math.sin(2 * math.pi * i / 10) * .2, .95) for i in range(10)], .022, "red", 3, closed=True)
    F.rod((0, 0, .78), (0, 0, .95), .03, "steel", sides=6)
    F.rod((-.2, 0, .95), (.2, 0, .95), .016, "red", sides=4)
    F.pipe([(1.1, 0, -.03), (1.1, 0, 1.55), (1.1, .2, 1.8), (1.1, .46, 1.62)], .07, "upper", 7)
    F.lathe((1.1, 0, -.03), (0, 0, 1), [(0, .16), (.06, .16)], "upper", 10)


def tanker():
    """The tanker: low in the water, her bridge on an island amidships, engines and funnel aft; pipes, valves and tank lids
    the length of her deck, the gangway over them from end to end."""
    L = 152.0
    S = ship("Tanker", "Tanker (our own model)", dict(L=L, B=20.6, D=2.6, T=8.8, sheer=1.3, sheer_aft=.8, rake=2.0, counter=6.0, flare=.22, fine=2.8, full=.62, bilge=6.0, step_at=60.0, step=2.6, step_aft_at=-37.0, step_aft=-2.6, wl_fore=.72),
             -2.0, "50565A", "767D81", "5A4640")
    m, y, h = S.m, S.y, S.h
    Z0 = y.deck(0.0)
    ix0, ix1 = 15.0, 2.0
    hw = min(h.half_at(ix0), h.half_at(ix1)) - .02
    Zb = Z0 - .3 + 2.9
    p = rr(ix0, ix1, -hw, hw, .5, 3)
    deckhouse(S, p, Z0 - .3, 2.9, ground=True, paint="hull")
    for x in [ix1 + 1.4 + 2.05 * i for i in range(6)]:
        for hand in (PORT, STBD):
            fit.scuttle(Frame(S.on(x), (x, hand * hw, Zb - 1.2), 90 * hand), (0, 0, 0), .19, 12)
    for face, x in ((0, ix0), (180, ix1)):
        B = Frame(S.on(x), (x, 0, S.D(x)), face)
        for s in (-1, 1):
            fit.door(B, (0, s * 4.0, 0), .72, 1.65, .25, ajar=100 if s * x > 0 else 0)
            for q in (2.2, 5.8, 7.4):
                fit.scuttle(B, (0, s * q, 1.5), .19)
            way = 1 if face == 0 else -1
            fit.stairs(m, (x + way * 2.3, s * 8.6, S.D(x + way * 2.3, 8.6)), (x + way * .04, s * 8.6, Zb + .02), .6)
    gaps = [(x - .6, x + .6, a, b) for x in (ix0, ix1) for a, b in ((8.1, 9.1), (-9.1, -8.1), (-.8, .8))]
    edge_rail(S, p, Zb, boxes=gaps)
    P1 = rr(14.0, 3.2, -6.6, 6.6, .6, 4)
    nav = rpoly([(14.6, 2.5, .6), (14.1, hw - .3, .4), (10.4, hw, .3), (9.4, hw, .3), (9.2, 6.6, .2), (5.2, 6.6, .4), (5.2, -6.6, .4), (9.2, -6.6, .2), (9.4, -hw, .3), (10.4, -hw, .3), (14.1, -hw + .3, .4), (14.6, -2.5, .6)], .3, 3)
    wheel = rpoly(sym([(13.2, 2.6), (12.7, 3.8), (6.4, 4.0)]), .4, 3)
    t1, zf, t2, sig = bridge(S, P1, Zb, nav, wheel, hw, 7.4, 9.0, ((.7, .24),))
    light_tub(S, 7.2, hw - 1.2, Zb, 65, 1.15, up=1.35)
    boats(S, 4.7, hw - 2.6, Zb, 5.6, out=1.5, high=3.3, covers=(True, True)) if False else None
    for hand in (PORT, STBD):
        S.on(9)
        fit.raft(Frame(m, (9.6, hand * 6.7, Zb + 1.25)), (0, 0, 0), 2.4, 1.15, .15, tilt=-hand * 84, legs=False)
        fit.raft(Frame(m, (6.6, hand * 6.7, Zb + 1.25)), (0, 0, 0), 2.4, 1.15, .15, tilt=-hand * 84, legs=False)
        man(Frame(m, (12.6, hand * (hw - .5), Zb), 90 * hand), "rail")
        man(Frame(m, (3.4, hand * 7.4, Zb), 170 * hand), "ease")
    # ---- the tank deck
    zfc, zpp = h.deck_z(60.4) + .02, h.deck_z(-37.4) + .02
    catwalk(S, 60.0, zfc, ix0, Zb)
    catwalk(S, ix1, Zb, -37.0, zpp)
    ys = ((1.6, .2), (2.2, .16), (-1.65, .2), (-2.25, .13), (2.75, .1))
    pipes(S, 58.0, ix0 + .5, ys)
    pipes(S, ix1 - .5, -35.5, ys)
    for lx in (54.0, 46.0, 38.0, 30.0, 22.0, -12.5, -20.0, -27.5, -34.0):
        for yy in (-7.3, -4.5, 4.5, 7.3):
            if abs(yy) <= h.half_at(lx) - 1.3:
                tank_lid(S, lx, yy)
        F = S.F(lx - 3.4, 0)
        for yy, r in ys[:4]:
            if lx - 3.4 > -35.0:
                valve(Frame(S.on(lx - 3.4), (lx - 3.4, yy, S.D(lx - 3.4, yy))), (0, 0, .55 + r), .22, .55)
        for hand in (PORT, STBD):                                # the lines that cross to each side's tanks
            G = Frame(S.on(lx - 2.6), (0, 0, 0))
            G.pipe([(lx - 2.6, hand * 1.7, S.D(lx, 2) + .5), (lx - 2.6, hand * 3.4, S.D(lx, 3) + .34), (lx - 2.6, hand * min(6.6, h.half_at(lx) - 1.8), S.D(lx, 6) + .34)], .09, "upper", 9)
            valve(Frame(S.on(lx - 2.6), (lx - 2.6, hand * 3.9, S.D(lx, 4))), (0, 0, .4), .2, .55)
            valve(Frame(S.on(lx - 2.6), (lx - 2.6, hand * 5.9, S.D(lx, 6))), (0, 0, .4), .2, .55) if h.half_at(lx) > 7.8 else None
        del F
    S.on(-6)
    F = Frame(m, (0, 0, 0))
    for px in (-5.2, -6.2, -7.2):                                # the manifold: three lines from side to side, valves, blank flanges
        zz = y.deck(px) + 1.0
        e = h.half_at(px) - .7
        F.lathe((px, -e, zz), (0, 1, 0), [(0, .34), (.06, .34), (.08, .19), (2 * e - .08, .19), (2 * e - .06, .34), (2 * e, .34)], "upper", 14)
        for yy in (-6.6, -4.0, 4.0, 6.6):
            valve(Frame(m, (px, yy, zz - .05)), (0, 0, .15), .26, .75)
            F.rod((px, yy + .7, S.D(px, yy)), (px, yy + .7, zz - .1), .08, "steel", sides=8)
            F.lathe((px, yy - .12, zz), (0, 1, 0), [(0, .3), (.05, .3), (.07, .24), (.17, .24), (.19, .3), (.24, .3)], "upper", 12)
    posts(S, -9.6, y.deck(-9.6), 9.0, 6.4, 6.5, 1.0)
    winch(S, -11.2, 4.4, S.D(-11.2, 4.4), 180)
    winch(S, -11.2, -4.4, S.D(-11.2, 4.4), 180, False)
    bulwark(S, ix0 + .15, 59.9, .9)
    bulwark(S, -36.9, ix1 - .15, .9)
    for x, k, yaw, pose in ((49.6, .5, 90, "haul"), (34.0, .62, 20, "point"), (25.6, .3, 90, "haul"), (-8.6, .3, 90, "haul"), (-16.6, .66, 170, "ease"), (-31.0, .4, 60, "stand")):
        for hand in (PORT, STBD):
            man(S.F(x, hand * h.half_at(x) * k, None, yaw * hand), pose)
    man(Frame(S.on(40), (40.0, .2, lerp(zfc, Zb, (40 - 60) / (15 - 60))), 180), "stand")
    man(Frame(S.on(-24), (-24.0, -.2, lerp(Zb, zpp, (-24 - 2) / (-39))), 0), "stand")
    for hand in (PORT, STBD):
        for x in (57.0, 18.6, -1.0, -35.4):
            fit.cowl(S.F(x, hand * (h.half_at(x) - 1.9)), (0, 0, 0), .36, 1.7, 12)
        for rx in (27.0, -23.6):
            cargo_raft(S, rx, hand * (h.half_at(rx) - 1.45), S.D(rx, 8), hand)
        for x in (43.0, -30.6):
            fit.hose(Frame(S.on(x), (x, hand * (h.half_at(x) - .5), S.D(x, 8)), -90 * hand), (0, 0, .5), .28)
    # ---- forecastle
    step_wall(S, 60.0)
    step_wall(S, -37.0)
    anchors(S, L * .474, 69.6, 1.7)
    windlass(S, 69.6, .95)
    fh0 = cargo_head = fit.mast(y, 61.6, y.deck(61.6), 15.5, lean=0, yards=((.7, .16),), r=.3, nest=.55)[0]
    tip = Vector((54.6, 1.6, y.deck(61.6) + 4.2))
    S.on(61.6)
    boom(S, (61.0, .5, y.deck(61.6) + 1.2), tip, .13)
    m.rod(tip, (61.6, 0, y.deck(61.6) + 10), .016, "rope", sides=3, caps=(False, False))
    gz = stand(S, 65.6, y.deck(65.6), 2.3, 1.1, open_to=180)
    mer.gun(y, "turret.A", 65.6, gz, 2.2, 3.2, .076, 0.0, (-5, 80))
    # ---- the poop
    q0, q1 = -39.5, -62.0
    qh = min(6.8, h.half_at(q1) - 1.0)
    Zp = h.deck_z(q0 - 1.0) + .02
    p1 = rr(q0, q1, -qh, qh, .9, 4)
    Z1 = deckhouse(S, p1, Zp - .1, 2.6, ground=True, roof="planks")
    sides(S, q0 - 1.2, q1 + 1.2, qh, Zp, 2.5, 7, (), (.2, .5, .8), ground=True)
    p2 = rr(q0 - 1.6, q1 + 6.0, -(qh - 2.6), qh - 2.6, .7, 4)
    Z2 = storey(S, p2, Z1, 2.3, win=(1.15, .66, .74), win_x=q0 - 2.6)
    sides(S, q0 - 2.8, q1 + 7.0, qh - 2.6, Z1, 2.3, 17, (), (.3, .75))
    edge_rail(S, p2, Z2)
    fx = -50.2
    S.on(fx)
    fit.house(m, fx + 3.4, fx - 3.6, 2.9, Z2, 1.2, r=.5)
    fit.funnel(y, fx, Z2 + 1.2, 9.0, 5.2, 4.2, .05, .14, "US", n=36, platform=.6)
    main_head = fit.mast(y, q0 - 2.6, Z2, 14.0, lean=0, yards=((.7, .2),), r=.24, gaff=(.5, 2.2))[0]
    for cx, cy in ((fx + 4.4, 1.6), (fx + 4.4, -1.6), (fx - 4.6, 1.8), (fx - 4.6, -1.8)):
        fit.cowl(Frame(S.on(cx), (cx, cy, Z2)), (0, 0, 0), .5, 2.5, 16)
    G = Frame(m, (q1 + 3.0, 0, Z1))
    G.box((0, 0, .4), (2.4, 2.4, .8), "upper")
    for s in (-1, 1):
        for xx in (-.6, .6):
            G.box((xx, s * .62, 1.0), (1.0, 1.1, .07), "upper", roll=s * -22)
            G.disc((xx, s * .64, 1.05), (0, s * .37, .93), .17, "glass", 10)
    for bx_ in (-44.6, -53.4):
        boats(S, bx_, qh - 1.5, Z1, 7.0, covers=(bx_ < -50, bx_ > -50))
    edge_rail(S, p1, Z1, gaps=((q1 + 1.6, qh - 1.3, 1.5), (q1 + 1.6, 1.3 - qh, 1.5)), boxes=((-57.4, -40.6, 5.0, 8), (-57.4, -40.6, -8, -5.0)))
    light_tub(S, q1 + 1.6, qh - 1.3, Z1, 125, 1.15, edge=qh)
    for hand in (PORT, STBD):
        fit.raft(Frame(m, (q0 - 8.0, hand * (qh - 2.5), Z1 + 1.25)), (0, 0, 0), 2.4, 1.15, .15, tilt=-hand * 84, legs=False)
        man(Frame(m, (-49.0, hand * (qh - .9), Z1), 90 * hand), "stand")
        man(S.F(-64.6, hand * 3.6, None, 100 * hand), "ease")
        fit.reel(S.F(63.0, hand * 4.2), (0, 0, 0), .5, .9)
        fit.mushroom(S.F(67.6, hand * 3.0), (0, 0, 0), .32, .9)
        fit.mushroom(S.F(-65.8, hand * 2.4), (0, 0, 0), .32, .9)
        man(S.F(68.4, hand * 2.4, None, 10 * hand), "haul")
    sx = -69.4
    gz = stand(S, sx, y.deck(sx), 2.7, 1.3, open_to=0)
    mer.gun(y, "turret.Y", sx, gz, 2.8, 4.4, .1, 180.0, (-5, 35))
    S.deck_rails(60.3, L * .49)
    S.deck_rails(-L * .488, -37.3)
    S.scuttles(61.5, 71.0, 1.3, 2.4, .18, low=2)
    S.scuttles(-70.0, -38.5, 1.3, 2.4, .18, low=2)
    S.bitts((L * .44, 57.0, 18.0, -4.0, -33.0, -L * .455), .85, 1.0)
    S.cable(-70, 70, .5, .06)
    ens, jack = S.staffs(5.0, -L * .492, off=.62)
    S.wires([(fh0, jack - Z * .2, 0), (fh0 - Z * .3, sig - Z * .1, 1.6), (sig - Z * .1, main_head - Z * .3, 1.6), (main_head, ens + Z * 4.5, .4)])
    S.screws(1, 4, 2.8)
    return finish(S, [(42.0, 0.0, y.deck(42.0) + .6), (9.0, 0.0, t2), (-20.0, 0.0, y.deck(-20.0) + .6), (fx + 3.5, 0.0, Z2 + 1.2), (sx + 5.0, 0.0, y.deck(sx + 5.0))])


# =========================================================================================================================
def ports(S, x0, x1, half, z, every=2.3, wide=1.25, high=.95):
    """The big square windows of a liner's promenade, each in its frame."""
    x = min(x0, x1) + 1.4
    while x < max(x0, x1) - 1.2:
        for hand in (PORT, STBD):
            F = Frame(S.on(x), (x, hand * half, z), 90 * hand)
            F.box((.02, 0, 0), (.05, wide, high), "glass")
            for s in (-1, 1):
                F.box((.04, s * (wide / 2 + .04), 0), (.08, .09, high + .16), "upper")
                F.box((.04, 0, s * (high / 2 + .04)), (.08, wide, .09), "upper")
        x += every


def soldiers(S, x, y, z, n, seed=0):
    """A knot of troops along a rail."""
    import random
    rg = random.Random(seed)
    for i in range(n):
        F = Frame(S.on(x), (x + (i - n / 2) * .72 + rg.random() * .25, y + rg.random() * .25, z), (90 if y > 0 else -90) + rg.uniform(-50, 50))
        man(F, rg.choice(("rail", "stand", "ease", "stand", "point")), i % 3 != 0)


def troopship():
    """A liner taken up for trooping: a high side with three rows of scuttles, a house three decks high with its promenade,
    two great funnels, boats under davits the length of her boat deck, troops along her rails."""
    L = 192.0
    S = ship("Troopship", "Troopship (our own model)", dict(L=L, B=24.6, D=9.4, T=8.4, sheer=2.4, sheer_aft=.9, rake=5.5, counter=7.5, flare=.4, fine=2.3, full=.62, bilge=5.0, wl_fore=.6), -1.0, "6C747A", None, "5E564E", deck_paint="planks")
    m, y, h = S.m, S.y, S.h
    Z0 = y.deck(0.0)
    a0, a1 = 50.0, -58.0
    hw = min(h.half_at(a0), h.half_at(a1)) - .05
    pa = rpoly(sym([(a0, hw * .55), (a0 - 4.0, hw), (a1 + 2.6, hw), (a1, hw * .75)]), 2.0, 5)
    Za = deckhouse(S, pa, Z0 - .35, 3.05, ground=True, roof="planks")
    ports(S, a0 - 5.0, a1 + 3.0, hw, Za - 1.35)
    b0, b1 = 48.0, -52.0
    hb = hw - 3.4
    pb = rpoly(sym([(b0, hb * .5), (b0 - 3.0, hb), (b1 + 2.2, hb), (b1, hb * .75)]), 1.8, 5)
    Zb = deckhouse(S, pb, Za, 2.6, roof="planks")
    sides(S, b0 - 3.8, b1 + 3.0, hb, Za, 2.6, 5, (), (.25, .75))
    S.on(48)
    fit.windows(m, fit.band_of(pb, b0 - 2.6), Za + 1.25, .8, .9, .1, .2, centre=(40, 0))
    c0, c1 = 39.0, -42.0
    hc = 5.4
    pc = rr(c0, c1, -hc, hc, 1.2, 5)
    Zc = deckhouse(S, pc, Zb, 2.5)
    sides(S, c0 - 1.6, c1 + 1.6, hc, Zb, 2.5, 21, (), (.2, .7))
    # ---- the bridge on the fore end of the boat deck
    w0, w1 = 47.0, 41.0
    nav = rpoly([(w0 + .7, 3.0, .6), (w0 + .1, hw - 1.1, .4), (w0 - 3.0, hw - .8, .3), (w0 - 4.0, hw - .8, .3), (w0 - 4.2, 6.6, .2), (w1 - .6, 6.6, .4), (w1 - .6, -6.6, .4), (w0 - 4.2, -6.6, .2), (w0 - 4.0, -hw + .8, .3), (w0 - 3.0, -hw + .8, .3), (w0 + .1, -hw + 1.1, .4), (w0 + .7, -3.0, .6)], .3, 3)
    S.on(w0)
    m.prism(nav, Zb + .04, Zb + .2, "upper", top_paint="planks", bottom=True)
    zf = Zb + .2
    e = [Vector((*q, zf)) for q in _offset(nav, -.08)]
    fr = sorted((q for q in e if q.x > w0 - 4.1), key=lambda q: math.atan2(q.y, q.x - (w0 - 4.2)))
    fit.bulwark(m, fr, 1.14, centre=(w0 - 4, 0, zf), ribs=1.2)
    wh = rpoly(sym([(w0 - .8, 3.4), (w0 - 1.8, 5.6), (w1 + .2, 6.2)]), .6, 4)
    t2 = storey(S, wh, zf, 2.5, win=(1.1, .9, .85), win_x=w0 - 3.4, roof="planks", rails=True)
    fit.compass(Frame(m, (w0 - 3.0, 0, t2)), (0, 0, 0), 1.3)
    F = Frame(m, (0, 0, 0))
    for hand in (PORT, STBD):
        G = Frame(m, (w0 - 1.6, hand * (hw - 2.2), zf), 55 * hand)
        fit.glasses(G, (.42, 0, 0), 1.22, 1.1)
        man(G.sub((-.08, 0, 0)), "look")
        fit.lamp(Frame(m, (w0 - 2.8, hand * (hw - 3.2), zf), 75 * hand), (0, 0, 0), .2, 1.35)
        man(Frame(m, (w0 - 3.2, hand * (hw - 3.4), zf), 75 * hand), "point")
        man(Frame(m, (w0 - 2.4, hand * 2.4, t2), 20 * hand), "look", hat="cap")
        for xx in (w0 - .8, w0 - 3.4):
            F.rod((xx, hand * (hw - 1.4), Za), (xx, hand * (hw - 1.4), Zb + .05), .1, "upper", sides=10)
        fit.flagbag(Frame(m, (w1 + .8, hand * 3.4, t2), 90 * hand), (0, 0, 0), 1.7, 2, 4)
    S.on(w1)
    sig, ends = fit.mast(y, w1 + 1.0, t2, 7.6, lean=0, yards=((.7, .34),), r=.16, ladder_=False)
    for e_ in ends:
        hand = 1 if e_.y > 0 else -1
        fit.halyards(m, (w1 + .8, hand * 3.4, t2 + 1.0), [e_ + Vector((0, -hand * .4 * i, 0)) for i in range(4)])
    # ---- funnels, ventilators, skylights
    funnels = (14.0, -15.0)
    for fx in funnels:
        S.on(fx)
        fit.house(m, fx + 5.6, fx - 5.8, 3.9, Zc, 1.4, r=1.0, steps=5)
        fit.funnel(y, fx, Zc + 1.4, 11.5, 8.6, 6.2, .08, .12, "US", n=44, platform=.6)
        for cx, cy, hh in ((fx + 7.6, 2.4, 3.0), (fx + 7.6, -2.4, 3.0), (fx - 8.0, 2.8, 2.7), (fx - 8.0, -2.8, 2.7), (fx + 9.6, 1.2, 2.3), (fx + 9.6, -1.2, 2.3)):
            fit.cowl(Frame(S.on(cx), (cx, cy, Zc)), (0, 0, 0), .6, hh, 16)
    for sx_ in (30.0, -1.6, -32.0):
        G = Frame(S.on(sx_), (sx_, 0, Zc))
        G.box((0, 0, .45), (3.8, 2.6, .9), "upper")
        for s in (-1, 1):
            for xx in (-1.25, 0, 1.25):
                G.box((xx, s * .68, 1.1), (1.1, 1.15, .07), "upper", roll=s * -20)
                for q in (-.25, .25):
                    G.disc((xx + q, s * .70, 1.15), (0, s * .34, .94), .17, "glass", 10)
    gaps = []
    for gx in (36.0, -3.2, -39.0):
        light_tub(S, gx, hc - .9, Zc, 80, 1.2, edge=hc)
        gaps += [(gx, s * (hc - .3), 1.7) for s in (-1, 1)]
    edge_rail(S, pc, Zc, gaps=gaps)
    light_tub(S, b1 + 3.2, hb - 1.3, Zb, 130, 1.2, edge=hb)
    edge_rail(S, pb, Zb, gaps=[(b1 + 3.2, s * (hb - 1.0), 1.7) for s in (-1, 1)], boxes=((w1 - .8, w0 + 2, -20, 20),))
    # ---- her boats, nested under their davits all along
    nb = 9
    for k in range(nb):
        boats(S, lerp(38.0, -47.0, k / (nb - 1.0)), hw - 2.0, Za, 8.0, out=1.7, high=3.9, covers=(k % 2 == 0, k % 3 != 1), lift=1.1)
    edge_rail(S, pa, Za, boxes=((-52, 43, hw - 1, hw + 1), (-52, 43, -hw - 1, 1 - hw)))
    for hand in (PORT, STBD):
        for k in range(8):
            rx = lerp(34.0, -37.0, k / 7.0)
            fit.raft(Frame(S.on(rx), (rx, hand * (hc + .1), Zb + 1.25)), (0, 0, 0), 2.4, 1.2, .15, tilt=-hand * 84, legs=False)
        for k in range(8):
            x = lerp(33.0, -42.0, k / 7.0)
            rail(m, [(x + 1.1, hand * (hw - .16), Za), (x - 1.1, hand * (hw - .16), Za)], 1.02, 1.1, 3)
        soldiers(S, 44.6, hand * (hw - .9), Za, 5, 3)
        soldiers(S, -55.0, hand * (hw - 1.2), Za, 4, 4)
        soldiers(S, 21.0, hand * (hb - .7), Zb, 5, 5)
        soldiers(S, -8.0, hand * (hb - .7), Zb, 6, 6)
        soldiers(S, -28.0, hand * (hb - .7), Zb, 5, 7)
    # ---- the fore deck and the after deck
    tops = {}
    for hx, long, wide in ((74.0, 8.0, 6.0), (58.0, 9.0, 7.0), (-65.5, 8.0, 7.0), (-79.0, 7.0, 6.0)):
        tops[hx] = hatch(S, hx, long, wide, y.deck(hx) + .1, 1.1)
    fore_head = cargo_mast(S, 66.2, y.deck(66.2) + .1, 22.0, 7.6, 8.0, half=2.8, nest=True)
    main_head = cargo_mast(S, -72.4, y.deck(-72.4) + .1, 20.0, 7.0, 6.4, half=2.8)
    S.ground_tackle(L * .462, 85.6, 2.0, .85, 2.2, .36)
    fit.breakwater(m, h, 78.6, h.half_at(78.6) * .8, .95, 2.0, S.D)
    gz = stand(S, 81.6, y.deck(81.6), 2.4, 1.2, open_to=180)
    mer.gun(y, "turret.A", 81.6, gz, 2.2, 3.2, .076, 0.0, (-5, 80))
    d0, d1 = -84.0, -87.2
    dh = min(3.6, h.half_at(d1) - 1.3)
    pd = rr(d0, d1, -dh, dh, .5, 4)
    Zd = deckhouse(S, pd, y.deck(d0) - .05, 2.3, ground=True)
    sides(S, d0 - .4, d1 + .4, dh, y.deck(d0), 2.3, 2, (), (.5,))
    edge_rail(S, pd, Zd)
    sx = -90.6
    gz = stand(S, sx, y.deck(sx), 2.7, 1.3, open_to=0)
    mer.gun(y, "turret.Y", sx, gz, 3.0, 4.8, .12, 180.0, (-5, 35))
    for hand in (PORT, STBD):
        yy = h.half_at(-60.2) - 2.0
        fit.tub(S.on(-60.2), (-60.2, hand * yy, S.D(-60.2, yy)), 1.2, 1.0, 20, open_to=-hand * 90)
        fit.oerlikon(y, -60.2, hand * yy, S.D(-60.2, yy) + .03, hand * 110, 24, 2, room=1.2)
        for vx in (53.4, 62.5, -61.9, -76.0):
            fit.cowl(S.F(vx, hand * (h.half_at(vx) - 2.2)), (0, 0, 0), .5, 2.6, 14)
        soldiers(S, 56.0, hand * (h.half_at(56) - .75), S.D(56, 9), 5, 11)
        soldiers(S, 70.0, hand * (h.half_at(70) - .8), S.D(70, 8), 4, 12)
        soldiers(S, -67.0, hand * (h.half_at(-67) - .8), S.D(-67, 9), 5, 13)
        fit.reel(S.F(76.6, hand * 5.6), (0, 0, 0), .5, .9)
        fit.locker(S.F(60.0, hand * 5.8), (0, 0, 0), (1.5, .6, .8))
        fit.raft(S.F(-70.6, hand * (h.half_at(-70.6) - 1.9)), (0, 0, .05), 2.4, 1.2, .15, stack=3)
        man(S.F(88.0, hand * 1.4, None, 30 * hand), "haul")
    S.deck_rails(-L * .488, L * .475, every=2.1)
    for drop in (1.6, 4.0, 6.4):
        S.scuttles(-L * .44 + drop, L * .43 - drop * 1.2, drop, 2.7, .19, low=1.8)
    S.bitts((L * .44, 55.0, -61.0, -L * .46), .95, 1.1)
    gangway(S, 20.0, 1.0, 9.5)
    S.cable(-88, 86, .7, .07)
    ens, jack = S.staffs(5.6, -L * .493, off=.62)
    S.wires([(fore_head, jack - Z * .2, 0), (fore_head - Z * .3, sig - Z * .1, 1.0), (sig - Z * .1, main_head - Z * .3, 3.0), (main_head, ens + Z * 5, 0)], .02)
    S.screws(2, 4, 2.6)
    return finish(S, [(66.0, 0.0, y.deck(66.0) + 2.4), (44.0, 0.0, t2), (funnels[0] + 6.0, 0.0, Zc + 1.4), (funnels[1] + 6.0, 0.0, Zc + 1.4), (-72.0, 0.0, y.deck(-72.0) + 2.4)])


MERCHANTS = {"Freighter": freighter, "Tanker": tanker, "Troopship": troopship}
