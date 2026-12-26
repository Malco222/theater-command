"""The Soviet navy's fine ships (see fineships.py, which writes them out): the old battleship with her four turrets of
three on one level, the cruiser with her turrets of three and her four-legged mast, the big destroyer with a raked
rounded bridge. Our own models, from published measurements of the types; no name, no number, and her paint never
depends on the year.
"""
import math

import finebig as big  # noqa: I001  (it brings bpy, and mathutils with it)
import fineships as fs
import shipfit as fit
from finebig import aa, alley, back_ladders, deck_boats, deckhouse, flags, light, light_on, lights, lookouts, ring_plan, sides, storey, tub_on
from fineships import Ship
from mathutils import Vector
from rigid import PORT, STBD, Y, Z, lerp
from shipfit import Frame, man, rail, rpoly, rr, sym

GREYS = {"hull": "565E66", "upper": "6C757C", "deck": "484D51", "planks": "8E8069", "roof": "555D63", "door": "5C656C", "boat": "7C858B", "bag": "4A4C48", "plane": "5E6B5C"}


def legs_mast(S, xt, z0, zt, foot, top, floors, cabin=None):
    """A mast of four legs, braced, with round platforms at `floors` (shares of its height) and a ladder up its middle.
    `cabin`: two shares between which it is walled in. Returns the half breadth between the legs at a share."""
    m = S.m
    S.on(xt)
    F = Frame(m, (0, 0, 0))
    half = lambda t: lerp(foot, top, t)
    at = lambda sx, sy, t: Vector((xt + sx * half(t), sy * half(t), lerp(z0, zt, t)))
    corners = ((1, 1), (-1, 1), (-1, -1), (1, -1))
    for sx, sy in corners:
        m.rod(at(sx, sy, 0) - Z * .05, at(sx, sy, 1), .27, "upper", rb=.2, sides=12)
        m.lathe(at(sx, sy, 0) - Z * .05, Z, [(0, .42), (.16, .42), (.2, .3)], "upper", 12)
    levels = [0.0, *floors, 1.0]
    for t0, t1 in zip(levels, levels[1:]):
        for a, b in zip(corners, corners[1:] + corners[:1]):
            m.rod(at(*a, t1), at(*b, t1), .1, "upper", sides=8)
            if not cabin or not (cabin[0] - .01 <= t0 and t1 <= cabin[1] + .01):
                m.rod(at(*a, t0 + .02), at(*b, t1 - .02), .055, "upper", sides=6)
                m.rod(at(*b, t0 + .02), at(*a, t1 - .02), .055, "upper", sides=6)
    for i, t in enumerate(floors):
        z = lerp(z0, zt, t)
        r = half(t) * 1.42 + 1.05
        fit.gallery(m, ring_plan(xt, r, 28), z, 1.04, screen=i % 2 == 0, ribs=1.4)
        for sx, sy in corners:
            a = at(sx, sy, max(t - .07, 0.0))
            o = Vector((sx, sy, 0)).normalized()
            F.bar(a, Vector((xt, 0, z - .12)) + o * (r - .2), .08, .1, "upper")
        for hand in (PORT, STBD):
            man(Frame(m, (xt + r * .55, hand * r * .62, z), 45 * hand), "look")
            man(Frame(m, (xt - r * .5, hand * r * .66, z), 130 * hand), "look" if i % 2 else "ease")
        if i + 1 < len(floors) and not (cabin and cabin[0] - .01 <= t < cabin[1] - .01):
            fit.ladder(Frame(m, (xt - half(t) * .4, .3, z), 180), (0, 0, 0), lerp(z0, zt, floors[i + 1]) - z, .4)
    if cabin:
        a, b = (lerp(z0, zt, t) for t in cabin)
        w = half(cabin[1]) - .05
        p = rr(xt + w, xt - w, -w, w, .5, 3)
        fit.house(m, 0, 0, 0, a, b - a - .1, plan=p, roof="roof", lip=.04)
        fit.windows(m, fit.band_of(p, xt - .2), a + 1.25, .5, .6, .08, .16, centre=(xt, 0))
        for hand in (PORT, STBD):
            fit.door(Frame(m, (xt - .5, hand * w, a), 90 * hand), (0, 0, 0), .62, 1.55, .2)
    return half


# =========================================================================================================================
# The cruiser
# =========================================================================================================================
def bridge_sov(S, x, z, high, k):
    """Hers: a round-fronted block with the armoured conning tower standing up through its fore end, the wheelhouse over
    it with wings to her side, and behind them the mast of four legs with the great director at its head."""
    m, y = S.m, S.y
    q = S.q or 1.0
    P = lambda a, b, h, nose=.42: rpoly(sym([(x + a, h * nose, 1.7), (x + a - h * .62, h, 1.7), (x + b, h, .5)]), 1.0, 6)
    z1 = storey(S, P(6.4 * q, -9.2 * q, 4.05 * q), z, 2.4, dress=(x + 2.6 * q, x - 8.6 * q, 4.05 * q), doors=(.25, .72), seed=41)
    z2 = storey(S, P(5.4 * q, -7.4 * q, 3.35 * q), z1, 2.35, walk=(1.0, (125, 235), True), dress=(x + 2.0 * q, x - 6.8 * q, 3.35 * q), doors=(.4,), seed=44)
    lookouts(S, ((x + 2.6 * q, 3.7 * q, 60), (x - .6 * q, 3.95 * q, 88)), z1)
    # the wheelhouse, its wings, the open bridge on its roof
    pw = rpoly(sym([(x + 5.9 * q, 1.2 * q, 1.6), (x + 4.2 * q, 3.0 * q, 1.8), (x - .7 * q, 3.0 * q, .5)]), 1.0, 6)
    z3 = storey(S, pw, z2, 2.3, under=True, win=(1.12, .68, .64), win_x=x + 1.4 * q, dress=(x + 1.0 * q, x - .5 * q, 3.0 * q), doors=(.5,), seed=47, roof="deck")
    w = min(S.half - .35, 8.2 * q)
    for hand in (PORT, STBD):
        fit.wing(m, x + 2.7 * q, x - .5 * q, 2.7 * q, w, z2 + .1, hand, z_foot=z1 + .2)
        G = Frame(m, (x + 1.7 * q, hand * (w - .95), z2 + .1), 60 * hand)
        fit.glasses(G, (.42, 0, 0), 1.22, 1.35)
        man(G.sub((-.08, 0, 0)), "look")
        G = Frame(m, (x + .3 * q, hand * (w - 1.9), z2 + .1), 90 * hand)
        fit.lamp(G, (.35, 0, 0), .2, 1.3)
        man(G.sub((-.25, 0, 0)), "point")
    fit.gallery(m, fit._offset(pw, .3), z3 + .03, 1.14, screen=True, open_=(150, 210))
    for hand in (PORT, STBD):
        man(Frame(m, (x + 4.2 * q, hand * 1.35, z3 + .03), 15 * hand), "look")
        man(Frame(m, (x + 1.7 * q, hand * 2.5 * q, z3 + .03), 75 * hand), "look")
    fit.compass(Frame(m, (x + 4.7 * q, 0, z3 + .03)), (0, 0, 0))
    # the conning tower, and the sights on its head behind the men of the open bridge
    xc = x + 1.4 * q
    fit.column(m, xc, z3, z3 + 1.5, 1.2 * q, 1.1 * q, rings=(.94,))
    fit.director(y, "director.conn", xc, z3 + 1.5, 1.9 * q, r=1.05 * q, high=1.15, style="drum")
    # the mast of four legs
    S.on(x)
    xt = x - 4.1 * q
    zt = z + high - 1.8
    half = legs_mast(S, xt, z2, zt, 2.45 * q, 1.35 * q, (.30, .56, .80), cabin=(.30, .56))
    back_ladders(S, ((x - 9.2 * q, 1.2, z, z1), (x - 7.4 * q, -1.2, z1, z2)))
    fit.ladder(Frame(m, (xt - half(.1) * .6, -.4, z2), 180), (0, 0, 0), lerp(z2, zt, .30) - z2, .4)
    for hand in (PORT, STBD):                                    # two great lights on her lowest platform
        fit.searchlight(Frame(m, (xt - .3, hand * (half(.3) * 1.42 + .25), lerp(z2, zt, .30)), 90 * hand), (0, 0, 0), .52, 8, .7)
    zf = storey(S, ring_plan(xt, 2.35 * q, 28), zt, 1.8, under=True, win=(.75, .55, .62), win_x=xt - .4, roof="roof", seed=9)
    fit.column(m, xt, zf, zf + .5, 1.75 * q, 1.7 * q)
    dn = fit.director(y, "director.fore", xt, zf + .5, 3.0 * q, r=1.7 * q, high=1.75, style="drum")
    fit.director(y, "director.fore.2", xt, zf + .5 + 2.15, 1.9 * q, r=1.1 * q, high=1.0, style="drum", parent=dn, hoods=False)
    # her topmast stands on the mast's after side
    S.on(x)
    mx = xt - 2.6 * q
    zb = lerp(z2, zt, .56)
    F = Frame(m, (0, 0, 0))
    F.box((mx + .8 * q, 0, zb + .12), (2.0 * q, .42, .28), "upper")
    F.box((mx + .8 * q, 0, zt - .6), (2.2 * q, .36, .24), "upper")
    head, ends = fit.mast(y, mx, zb, zt - zb + 9.5 * q, lean=.03, yards=((.58, .28), (.80, .17)), r=.24 * q)
    flags(S, x - 7.9 * q, 2.8 * q, z1, ends)
    S.head = head


def cruiser_sov():
    """Three houses of three guns; the round bridge under its four-legged mast; two funnels far apart with the aircraft
    between them; six single high-angle guns round the after one, torpedo tubes in bays under the deck."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        big.cross_catapult(S, .4, A, dict(span=11.0, biplane=True, paint="plane"), 15.0, (-6.0, 5.3, 7.0, 8.4, 24))
        big.davit_boats(S, 8.4, 5.4, A, ("motor", "whaler"), 8.0)
        deck_boats(S, ((-37.0, 2.0, 8.4, "motor", False), (-37.0, -2.0, 8.4, "motor", True)), A)
        for hand in (PORT, STBD):
            fit.raft(Frame(S.on(17.4), (17.6, hand * 3.3, Z2)), (0, 0, 0), 2.2, 1.0, .14, stack=2)
            fit.raft(Frame(S.on(-19.4), (-19.4, hand * 3.2, Z2)), (0, 0, 0), 2.2, 1.0, .14, stack=3)
            fit.cowl(Frame(S.on(8.0), (8.2, hand * 1.2, Z2)), (0, 0, 0), .4, 1.8)
            fit.cowl(Frame(S.on(-9.0), (-9.0, hand * 1.2, Z2)), (0, 0, 0), .4, 1.8)
            man(Frame(S.m, (6.4, hand * 4.6, A), 30 * hand), "ease")
            man(Frame(S.m, (15.4, hand * 3.5, Z2), 90 * hand), "stand")
        alley(S, 37.0, -8.0, S.h1, 2, 4.6)
        alley(S, -18.0, -44.0, S.h1, 5, 4.5, skip=((-37.2, -19.4),))
    L = dict(style="ITA", bridge=bridge_sov, more=more, wells=((6.0, -5.6),), tube_style="UK", tube_lift=.62, tube_core=1.1, tube_crew=False, funnel_style="ITA", deck="deck", funnel={1: dict(size=(9.0, 6.4, 4.2, .13))},
             colours=GREYS,
             aa=[("s100", -21.6, 6.5, "A", 85, dict(pillar=True)), ("s100", -28.2, 6.5, "A", 92, dict(pillar=True)), ("s100", -34.8, 6.3, "A", 100, dict(pillar=True)), ("s37", 26.6, 6.3, "A", 75), ("s37", 21.6, 6.3, "A", 86), ("s37", 16.6, 6.3, "A", 90),
                 ("s37", -30.6, 3.2, "2", 110), ("s12", 40.0, 2.6, "A", 40), ("s45", -72.0, 4.2, "D", 130, dict(bare=True)), ("s45", 80.0, 2.3, "D", 45, dict(bare=True))])
    return big.capital("cruiser", "SOV", L)


# =========================================================================================================================
# The battleship
# =========================================================================================================================
def casemate(S, i, x, z, swing, ahead, abaft):
    """Gun i in her side, on each hand, one of her second battery: an armored drum that turns in her side between two collars
    faired into the plating over and under it, the dark port in the drum, the gun through it with its canvas about it. It rests
    `swing` degrees from abeam toward her bow, and turns from `abaft` degrees behind abeam to `ahead` before it."""
    m, N = S.m, 26
    lip, drum, within, foot_r = 1.84, 1.70, .9, 1.3
    for hand in (PORT, STBD):
        p, n = S.h.side(x, z, hand)
        half = S.y.half_of(p, hand)
        m.use(half)
        yaw = math.degrees(math.atan2(n.y, n.x))
        o = Vector((n.x, n.y, 0)).normalized()
        c = p - o * within
        ring = lambda r, up, at=c: [at + Vector((r * math.cos(2 * math.pi * k / N), r * math.sin(2 * math.pi * k / N), up)) for k in range(N)]
        for up, foot, deep in ((1, .68, 1.2), (-1, -.54, 1.7)):
            # (her side leans: what the collar draws in to is her plating at that height)
            rows = [ring(lip, foot), ring(lip, foot + up * .2)]
            for t in (.15, .4, .7, 1.0):
                h = foot + up * (.2 + deep * t)
                there = S.h.side(x, z + h, hand)[0]
                k = t * t * (3 - 2 * t)
                rows.append(ring(lip * (1 - k) + foot_r * k, 0, (c + Vector((0, 0, h))).lerp(Vector((there.x, there.y, c.z + h)) - o * (foot_r + .06), k)))
            m.skin(rows, "hull", (False, False), True)
            rim = ring(lip, foot) + ring(drum - .06, foot)
            m.add(rim, [(k, (k + 1) % N, N + (k + 1) % N, N + k) for k in range(N)], "hull", False, lambda q, up=up: Vector((0, 0, -up)))
        # (plus turns it clockwise seen from above: toward her bow on the port side, toward her stern on the other)
        rest = yaw - swing * hand
        name = f"sec.{'P' if hand == PORT else 'S'}{i}"
        fore, back = ahead - swing, -abaft - swing
        m.part(name, half, c, axis=(0, 0, -1), limits=[back, fore] if hand == PORT else [-fore, -back], kind="turn", note="trains: plus turns it clockwise seen from above")
        m.parts[m.part_at[name]].rest = -rest % 360
        m.parts[m.part_at[name]].rate = 12.0
        m.use(name)
        G = Frame(m, c, rest)
        # (rings of points in the open, too: the shade is kept point by point, and what is seen of the drum is not as dark as its ends)
        G.lathe((0, 0, 0), (0, 0, 1), [(d, drum) for d in (-.8, -.53, -.4, .05, .54, .67, .9)], "hull", N, (False, False))
        G.box((drum - .06, 0, .05), (.2, .80, .92), "black")
        for s in (-1, 1):
            G.box((drum - .02, s * .45, .05), (.2, .11, 1.12), "hull")
        for s in (-1, 1):
            G.box((drum - .02, 0, .05 + s * .51), (.2, .9, .10), "hull")
        fit.gun(S.y, G, name, 1, (.55, 0, .05), 5.0, .12, (-5, 15), rest=3.0, bag=(.62, .33), port=drum - .55 + .05)


def battleship_sov():
    """The old battleship, rebuilt: four houses of three great guns along one level deck, two of them amidships between her
    funnels; the fat round foremast hung with platforms, the fore funnel swept back from it; sixteen guns in her sides,
    open 76 mm guns on the roofs of her end turrets; boats and two cranes about the after funnel."""
    size, lng, bore = 10.8, 12.0, .305
    guns = [(56.0, False, 3), (14.0, False, 3), (-21.0, False, 3), (-59.5, False, 3)]
    hull = dict(L=185.0, B=26.9, D=6.7, T=9.0, sheer=2.1, rake=6.0, counter=4.5, flare=.4, fine=1.9, full=.64, rows=(1.8, 2.8, 3.8), upper=4)
    S = Ship("Battleship_SOV", "Battleship, Soviet layout (our own model)", "battleship", "SOV", hull, break_x=1.2, colours=GREYS, deck="planks", frames=150)
    m, y = S.m, S.y
    S.c = dict(guns=guns, gun_size=size, gun_long=lng, bore=bore, hull=hull, funnels=[27.0, -8.6], funnel=(12.4, 6.4, 5.0, .2), belt=False)
    S.k, S.bb, S.style, S.q, S.stack = 1.0, True, "SOV", None, 1
    S.h1, S.h2 = 7.2, 5.0
    Z0 = y.deck(0.0)
    # ---- the four turrets
    for (gx, _, n), letter, rest in zip(guns, "ABXY", (0.0, 180.0, 180.0, 180.0)):
        def crown(F, at, tn=f"turret.{letter}", rest=rest):
            for dx, dy in ((1.1, -2.7), (1.1, 2.7), (-3.4, 0.0)):
                light_on(S, "s76", F.p((at[0] + dx, dy, at[2] - .06)), rest, None, tn)
        a = 135 if letter == "B" else 145
        fit.heavy_turret(y, f"turret.{letter}", gx, y.deck(gx), size, n, lng, bore, 0.0, rest, "SOV", limits=(-a, a), rate=4.0, top_gun=crown if letter in "AY" else None, floats=letter in "BX")
        y.fire_points.append((gx, 0.0, y.deck(gx) + size * .4))
    S.front, S.back = guns[0][0] - size * .98, guns[-1][0] + size * .98
    F0 = Frame(m, (0, 0, 0))

    # ---- the fore island: a long house, the conning tower, the bridge, the great round mast, the fore funnel
    zd = y.deck(34.0)
    A = zd + 2.75
    p1 = rpoly(sym([(46.2, 2.8), (42.8, 7.2), (25.6, 7.2), (23.6, 4.4)]), 1.6, 6)
    deckhouse(S, p1, zd, A - zd, ground=True)
    sides(S, 42.4, 26.2, 7.2, zd, A - zd, 5, (), (.22, .7), ground=True)
    xc = 41.4
    S.on(xc)
    fit.column(m, xc, A - .1, A + 4.7, 2.5, 2.35, rings=(.5, .97), sides=36)
    G = Frame(m, (xc, 0, A))
    for a in range(-110, 111, 22):
        t = math.radians(a)
        G.box((math.cos(t) * 2.38, math.sin(t) * 2.38, 4.0), (.12, .62, .15), "black", yaw=a)
    fit.director(y, "director.conn", xc, A + 4.7, 3.2, r=1.7, high=1.4, style="drum")
    b1 = storey(S, rpoly(sym([(38.6, 3.0, 1.2), (37.2, 5.0, 1.2), (30.9, 5.0)]), .7, 5), A, 2.5, dress=(36.6, 31.2, 5.0), doors=(.35,), seed=71)
    p3 = rpoly(sym([(38.9, 2.2, 1.4), (37.2, 4.4, 1.4), (31.2, 4.4)]), .7, 5)
    b2 = storey(S, p3, b1, 2.35, walk=(1.0, (120, 240), True), win=(1.15, .68, .7), win_x=36.0, dress=(35.8, 31.6, 4.4), doors=(.45,), seed=74)
    lookouts(S, ((35.6, 5.0, 75), (33.0, 5.0, 95)), b1)
    for hand in (PORT, STBD):                                    # the bridge's wings, standing on struts from the house below
        fit.wing(m, 37.0, 34.0, 4.1, 10.6, b2 + .1, hand, z_foot=A + .2)
        G = Frame(m, (36.0, hand * 9.5, b2 + .1), 65 * hand)
        fit.glasses(G, (.42, 0, 0), 1.22, 1.35)
        man(G.sub((-.08, 0, 0)), "look")
        G = Frame(m, (34.9, hand * 7.6, b2 + .1), 92 * hand)
        fit.lamp(G, (.35, 0, 0), .2, 1.3)
        man(G.sub((-.25, 0, 0)), "point")
    fit.gallery(m, fit._offset(p3, .45), b2 + .04, 1.14, screen=True, open_=(150, 210))
    for hand in (PORT, STBD):
        man(Frame(m, (37.7, hand * 1.2, b2 + .04), 12 * hand), "look")
        man(Frame(m, (36.8, hand * 3.5, b2 + .04), 55 * hand), "stand", hat="cap")
    fit.compass(Frame(m, (38.0, 0, b2 + .04)), (0, 0, 0))
    xt = 34.0
    zt = b2 + 13.4
    r = lambda zz: lerp(1.85, 1.5, (zz - b2) / (zt - b2))
    S.on(xt)
    fit.column(m, xt, b2 - .05, zt, 1.85, 1.5, rings=(.02, .98), sides=36)
    for i, (up, out, cab) in enumerate(((3.0, 1.65, 2.35), (6.1, 1.5, 2.2), (9.4, 1.35, 0.0))):
        zz = b2 + up
        fit.gallery(m, ring_plan(xt, r(zz) + out, 32), zz, 1.05, screen=i != 2, ribs=1.3)
        big.brackets_round(S, xt, zz, r(zz) * .97, r(zz) + out - .2, 10, 1.3)
        if cab:                                                  # a closed cabin round the pipe, its front glazed
            p = [(xt + math.cos(t) * cab * (1.0 if math.cos(t) > -.2 else .92), math.sin(t) * cab) for t in [2 * math.pi * j / 30 for j in range(30)]]
            fit.house(m, 0, 0, 0, zz, 2.05, plan=p, roof="roof", lip=.12, foot=False)
            fit.windows(m, fit.band_of(p, xt + .3), zz + 1.1, .52, .6, .08, .14, centre=(xt, 0))
            fit.door(Frame(m, (xt - cab * .92, 0, zz), 180), (0, 0, 0), .62, 1.55, .2)
        for a in (40, 95, 150):
            for hand in (PORT, STBD):
                t = math.radians(a * hand)
                R = r(zz) + out - .55
                if a == 95 and i < 2:
                    fit.searchlight(Frame(m, (xt + math.cos(t) * (R + .02), math.sin(t) * (R + .02), zz), a * hand), (0, 0, 0), .42 if i else .5, 8, .66)
                else:
                    man(Frame(m, (xt + math.cos(t) * R, math.sin(t) * R, zz), a * hand), "look")
    F0.pipe([(xt - 1.9, .5, b2), (xt - 1.55, .5, zt - .6)], .07, "upper", 6)
    F0.pipe([(xt - 1.9, .75, b2), (xt - 1.55, .72, zt - .6)], .05, "upper", 6)
    back_ladders(S, ((30.95, 1.4, A, b1), (31.25, -1.4, b1, b2), (xt - 1.83, -.35, b2, b2 + 3.0), (xt - 1.7, -.35, b2 + 5.1, b2 + 6.1), (xt - 1.6, -.35, b2 + 8.15, b2 + 9.4), (xt - 1.52, -.35, b2 + 9.4, zt)))
    zf = storey(S, ring_plan(xt, 2.75, 32), zt, 2.05, under=True, win=(.95, .55, .64), win_x=xt - .4, roof="roof", seed=11)
    fit.column(m, xt, zf, zf + .5, 1.95, 1.9)
    dn = fit.director(y, "director.fore", xt, zf + .5, 4.0, r=1.95, high=1.8, style="drum")
    fit.director(y, "director.fore.2", xt, zf + .5 + 2.2, 2.3, r=1.25, high=1.1, style="drum", parent=dn, hoods=False)
    S.on(xt)
    mx = xt - 3.3
    zb = b2 + 6.1
    F0.box((mx + .8, 0, zb + .14), (2.0, .45, .3), "upper")
    F0.box((mx + .8, 0, zt - .5), (2.4, .4, .26), "upper")
    head, ends = fit.mast(y, mx, zb, zt - zb + 11.5, lean=.02, yards=((.60, .30), (.80, .17)), r=.27)
    flags(S, 32.2, 3.6, b1, ends)
    S.head = head
    # the fore funnel, swept back from the mast
    pf = rpoly(sym([(30.6, 2.2), (29.8, 3.1), (24.6, 3.1), (23.9, 2.2)]), 1.0, 4)
    S.on(27.0)
    fit.house(m, 0, 0, 0, A, 1.7, plan=pf)
    fit.funnel(y, 27.0, A + 1.7, 13.2, 6.2, 4.7, .24, .09, "UK", n=44, platform=.42)
    y.fire_points += [(35.0, 0.0, A + 3.0), (29.0, 0.0, A)]
    lights(S, 29.0, 5.6, A + 4.4, .72, 88, foot=A)
    aa(S, "s37", 26.0, 6.2, A, 88, 7.2)
    aa(S, "s37", 32.2, 7.4, A, 84, 7.2)
    big.edge_rail(S, p1, A, gaps=[(xx, hand * yy, 1.95) for xx, yy in ((26.0, 6.2), (32.2, 7.4)) for hand in (PORT, STBD)])
    for hand in (PORT, STBD):
        light(S, "s12", 43.4, hand * 4.6, A + .02, 40 * hand)
        fit.raft(Frame(S.on(38.6), (39.4, hand * 5.9, A)), (0, 0, 0), 2.5, 1.2, .16, stack=3)
        man(Frame(m, (36.6, hand * 6.3, A), 80 * hand), "ease")

    # ---- the after funnel between the two middle turrets, in the six metres between B's muzzles and the back of X, her boats and cranes about it
    zd = y.deck(-8.4)
    q2 = rpoly(sym([(-5.5, 2.3), (-6.3, 3.2), (-11.1, 3.2), (-11.9, 2.3)]), .8, 4)
    S.on(-8.6)
    fit.house(m, 0, 0, 0, zd, 2.7, plan=q2, on=S.D)
    for hand in (PORT, STBD):
        fit.dress(m, -6.4, -11.0, hand * 3.2, zd + .15, 2.5, hand, 81, doors=(.3,))
        G = Frame(m, (0, 0, 0))
        fit.crane(G, (-12.6, hand * 8.9, S.D(-12.6, 8.9)), 10.0, 12.5, 18 * hand, 34)
        fit.cowl(Frame(m, (-6.7, hand * 2.65, zd + 2.7)), (0, 0, 0), .4, 2.1)
        fit.cowl(Frame(m, (-10.5, hand * 2.65, zd + 2.7)), (0, 0, 0), .4, 2.1)
        man(S.F(-4.8, hand * 7.2, None, 150 * hand), "point")
        man(S.F(-10.8, hand * 7.6, None, 20 * hand), "haul")
    fit.funnel(y, -8.6, zd + 2.7, 13.4, 5.6, 4.6, .04, .09, "UK", n=44, platform=.4)
    y.fire_points.append((-5.8, 0.0, zd + 2.7))
    deck_boats(S, ((-7.8, 5.0, 9.6, "motor", False), (-7.8, -5.0, 9.6, "motor", True), (-4.0, 9.0, 8.6, "whaler", True), (-4.0, -9.0, 8.6, "whaler", False)), S.D(-6.4, 7.0))

    # ---- the after island, clear of X's muzzles: a house, the after control on it, the mainmast before it
    zd = y.deck(-45.5)
    A3 = zd + 2.7
    p4 = rpoly(sym([(-40.7, 3.0), (-42.2, 5.7), (-48.6, 5.7), (-49.9, 3.0)]), 1.3, 5)
    deckhouse(S, p4, zd, A3 - zd, ground=True)
    sides(S, -42.4, -48.4, 5.7, zd, A3 - zd, 15, (), (.4,), ground=True)
    big.after_control(S, -46.0, A3, 6.6, .86, 3.6)
    S.aft_x = -46.0
    main, _ = fit.mast(y, -41.7, A3, 25.0, lean=.03, yards=((.66, .17),), r=.3, gaff=(.5, 2.8))
    S.main = main
    m.socket("ensign", (main.x - 2.0, 0, main.z - 6.0), (-1, 0, 0), y.half(-41.7), "the battle ensign flies from the mainmast's gaff")
    aa(S, "s37", -44.8, 5.0, A3, 95, 5.7)
    big.edge_rail(S, p4, A3, gaps=[(-44.8, hand * 5.0, 1.95) for hand in (PORT, STBD)])
    y.fire_points.append((-45.6, 0.0, A3))

    # ---- the guns in her sides, eight to a side in pairs
    casing = ((61.0, 26), (53.6, 12), (37.0, 22), (30.0, 6), (-14.0, 4), (-21.4, -10), (-40.0, -8), (-47.4, -24))
    for i, (x, swing) in enumerate(casing):
        # (a gun stops short of where its neighbor's barrel, seven meters off, may lie)
        casemate(S, i + 1, x, 4.25, swing, 45 if i % 2 else 60, 60 if i % 2 else 45)
    # ---- what lies along her open deck, her ends
    alley(S, 45.0, 24.0, 7.4, 2, 5.0)
    alley(S, 22.0, 2.0, 9.7, 5, 5.2)
    alley(S, -15.0, -37.0, 9.7, 1, 5.2)
    alley(S, -40.5, -50.0, 5.9, 3, 5.0)
    big.ends_of_ship(S, dict(no_scuttles=[(x - 2.3, x + 2.3) for x, _ in casing]))
    S.screws(4, 3, 2.3)
    return S.done(1.05)


# =========================================================================================================================
# The destroyer
# =========================================================================================================================
def destroyer_sov():
    """The big Soviet destroyer: four single guns in shields, two forward and two aft; a raked, round-fronted bridge with her
    director over it and a tripod close abaft; two raked funnels; two banks of three tubes; rails for mines along her
    quarterdeck."""
    S = Ship("Destroyer_SOV", "Destroyer, Soviet layout (our own model)", "destroyer", "SOV",
             dict(L=112.8, B=10.4, D=3.3, T=3.7, step_at=13.4, step=2.3, sheer=2.2, rake=6.5, counter=2.4, flare=.65, fine=1.72, full=.72, rows=(1.4, 2.0, 2.6), upper=4), break_x=-1.8, colours=GREYS)
    m, y = S.m, S.y
    Z0 = y.deck(0.0)
    zb = y.deck(30.6) + 2.3
    S.on(30)
    F0 = Frame(m, (0, 0, 0))
    fit.house(m, 0, 0, 0, y.deck(18.0) - .1, zb - y.deck(18.0) + .1, plan=rpoly(sym([(33.7, 2.0, 1.0), (28.6, 3.25, 3.0), (14.5, 3.25, 1.0)]), 1.0, 6), on=S.D)
    for hand in (PORT, STBD):
        fit.dress(m, 27.6, 15.4, hand * 3.25, y.deck(21) + .05, 2.3, hand, 113 + hand, doors=(.12, .5, .85))
        rail(m, [(27.0, hand * 3.1, zb), (29.0, hand * 3.0, zb), (32.8, hand * 2.1, zb), (33.5, hand * 1.4, zb)], 1.0, 1.4, 3)
        rail(m, [(14.7, hand * 3.1, zb), (16.7, hand * 3.1, zb)], 1.0, 1.1, 3)
    for letter, gx, up, bear in (("A", 38.6, 0.0, 0.0), ("B", 30.6, 2.3, 0.0)):
        fit.shield_gun(y, f"turret.{letter}", gx, y.deck(gx), up, bear, .13, 6.4, S=3.1, style="UK", crew=6)
    S.on(38.6)
    m.lathe((38.6, 0, y.deck(38.6) - .05), Z, [(0, 1.35), (.3, 1.35)], "upper", 28)
    # ---- the bridge: round-fronted, each storey set back from the one below it
    x0 = 26.6
    S.on(x0)
    R = lambda a, b, h: rpoly(sym([(x0 - a, h * .35, 1.5), (x0 - a - h * .7, h, 1.7), (x0 - b, h, .4)]), 1.0, 6)
    pb = R(0.0, 9.6, 2.95)
    z2, _ = fit.house(m, 0, 0, 0, zb, 2.3, plan=pb)
    pl = rpoly(sym([(x0 + .5, 1.0, 1.4), (x0 - 1.3, 3.0, .8), (x0 - 2.0, 4.75, .5), (x0 - 4.4, 4.75, .5), (x0 - 5.2, 3.1, .5), (x0 - 9.4, 3.1, .3)]), .6, 4)
    m.prism(pl, z2 - .1, z2 + .03, "upper", top_paint="deck", bottom=True)
    zf = z2 + .03
    e = [Vector((*v, zf)) for v in fit._offset(pl, -.05)]
    fr = sorted((v for v in e if v.x > x0 - 5.3), key=lambda v: math.atan2(v.y, v.x - (x0 - 5.3)))
    fit.bulwark(m, fr, 1.12, centre=(x0 - 5, 0, zf), ribs=1.0)
    rail(m, [(x0 - 5.4, 3.0, zf), (x0 - 9.3, 3.0, zf), (x0 - 9.3, -3.0, zf), (x0 - 5.4, -3.0, zf)], 1.0, 1.4, 3)
    pw = R(.35, 5.4, 2.3)
    z3, _ = fit.house(m, 0, 0, 0, zf, 2.25, plan=pw, roof="deck")
    fit.windows(m, fit.band_of(pw, x0 - 3.0), zf + 1.15, .64, .66, .1, .2, centre=(x0 - 3, 0))
    for hand in (PORT, STBD):
        fit.dress(m, x0 - 2.6, x0 - 9.2, hand * 2.95, zb, 2.3, hand, 123 + hand, doors=(.3, .8))
        fit.door(Frame(m, (x0 - 4.4, hand * 2.3, zf), 90 * hand), (0, 0, 0), .66, 1.6, .2, ajar=95 if hand > 0 else 0)
        for xx in (x0 - 2.4, x0 - 4.1):
            F0.bar((xx, hand * 2.9, zb + .8), (xx, hand * 4.5, z2 - .1), .08, .1, "upper")
        fit.glasses(Frame(m, (x0 - 2.5, hand * 4.15, zf), 50 * hand), (0, 0, 0), 1.25, 1.4)
        man(Frame(m, (x0 - 2.95, hand * 3.8, zf), 50 * hand), "look")
        man(Frame(m, (x0 - 3.9, hand * 3.4, zf), 90 * hand), "ease", hat="cap")
        fit.lamp(Frame(m, (x0 - 5.0 + .5, hand * 4.2, zf), 80 * hand), (0, 0, 0), .17, 1.3)
        fit.ladder(Frame(m, (x0 - 9.6, hand * 1.6, zb), 180), (0, 0, 0), 2.35, .42)
        light(S, "s12", x0 - 7.6, hand * 2.1, zf, hand * 75)
        fit.raft(Frame(m, (x0 - 7.0, hand * 3.02, zb + 1.2)), (0, 0, 0), 2.1, 1.0, .14, tilt=-hand * 84, legs=False)
    rail(m, [(x0 - 5.3, -2.15, z3), (x0 - 2.4, -2.15, z3), (x0 - 1.0, -1.4, z3), (x0 - .55, 0, z3), (x0 - 1.0, 1.4, z3), (x0 - 2.4, 2.15, z3), (x0 - 5.3, 2.15, z3)], .95, 1.2, 2)
    man(Frame(m, (x0 - 1.3, .8, z3), 10), "look")
    man(Frame(m, (x0 - 1.4, -.8, z3), -30), "look", hat="cap")
    fit.compass(Frame(m, (x0 - 1.0, 0, z3)), (0, 0, 0), 1.1)
    xd = x0 - 4.1
    m.lathe((xd, 0, z3 - .04), Z, [(0, 1.3), (.75, 1.2), (.8, 1.35), (.9, 1.35)], "upper", 26, (False, True))
    fit.director(y, "director.fore", xd, z3 + .86, 2.1, style="drum", r=1.25, high=1.5)
    y.fire_points.append((23.0, 0.0, zb))
    # her tripod, a light's platform on it
    S.on(17.6)
    head, ends = fit.mast(y, 17.9, zb, 17.4, lean=.09, legs=2.7, spread=1.9, yards=((.63, .27), (.82, .16)), r=.25)
    G = Frame(m, (17.9 - .55, 0, zb + 6.4))
    G.slab(rr(1.9, -.5, -1.05, 1.05, .3, 3), 0, .08, "upper", "deck", bottom=True)
    rail(m, [G.p((a, b, .08)) for a, b in ((-.4, .95), (1.8, .95), (1.8, -.95), (-.4, -.95))], .95, 1.0, 2)
    fit.searchlight(G.sub((1.1, 0, .08)), (0, 0, 0), .46, 6, .55)
    for s in (-1, 1):
        G.bar((1.5, s * .7, 0), (.2, s * .1, -1.6), .08, .08, "upper")
        fit.flagbag(Frame(m, (x0 - 8.6, s * 2.5, zf), 90 * s), (0, 0, 0), 1.3, 2, 5 + s)
        fit.halyards(m, (x0 - 8.6, s * 2.5, zf + 1.05), [v + Vector((-.05, -s * .5 * i, 0)) for v in ends if v.y * s > 0 and v.z < zb + 12.5 for i in range(4)])
    S.head = head
    for hand in (PORT, STBD):                                    # her two 45 mm guns at the forecastle's after end
        light(S, "s45", 15.8, hand * 4.0, S.D(15.8, 4.0), hand * 70)
    fs.forecastle_break(S, 13.4, (-2.4, 2.4))
    # ---- funnels
    z = fs.funnel_house(S, 7.4, 11.0, 3.9, 2.3, 1.35, 25)
    fit.funnel(y, 7.4, z, 7.9, 5.0, 3.1, .15, .10, "ITA")
    y.fire_points.append((10.0, 0.0, Z0 + 1.3))
    z = fs.funnel_house(S, -9.0, -5.9, -12.2, 2.2, 1.35, 26)
    fit.funnel(y, -9.0, z, 7.2, 4.4, 2.9, .15, .10, "ITA", platform=.44)
    y.fire_points.append((-6.0, 0.0, Z0 + 1.3))
    fs.hung_boats(S, 8.6, 3.75, ("motor", "whaler"), 7.0)
    # ---- the tubes; the 76 mm guns on their round stands abaft the second funnel
    for i, tx in enumerate((-1.1, -19.6)):
        fit.tube_bank(y, f"tubes.{i + 1}", tx, Z0 + .05, 3, 7.4, .31, .74, .95, "GER")
    fs.side_gun(S, -13.9, 3.0, Z0 + 1.5, 1.7, lambda x, yy, zz, b: light(S, "s76", x, yy, zz, b, 1.7), face=95)
    # ---- the after house, the light's stand, the guns aft
    zh = fs.after_house(S, -24.6, -35.4, 2.7, Z0 + 2.3, 151, doors=(.12, .5, .9), rails_=((-25.0, -28.4), (-33.6, -35.0)))
    for letter, gx, up in (("X", -31.0, 2.3), ("Y", -42.4, 0.0)):
        fit.shield_gun(y, f"turret.{letter}", gx, y.deck(gx), up, 180.0, .13, 6.4, S=3.1, style="UK", crew=6)
    S.on(-42.4)
    m.lathe((-42.4, 0, y.deck(-42.4) - .05), Z, [(0, 1.35), (.3, 1.35)], "upper", 28)
    fs.light_tower(S, -26.2, zh, 2.6, .46)
    for hand in (PORT, STBD):
        light(S, "s37", -26.6, hand * 2.75, tub_on(S, -26.6, hand * 2.75, zh, 1.35, 2.7, open_to=-hand * 90), hand * 95, 1.35)
    main, _ = fit.mast(y, -24.0, S.D(-24.0), 12.0, lean=.02, yards=((.84, .15),), r=.19)
    y.fire_points.append((-30.0, 0.0, zh))
    # ---- her quarterdeck: mine rails, depth charges, hatches
    m.use("aft")
    for hand in (PORT, STBD):
        for off in (-.5, .5):
            pts = [(xx, hand * (min(3.35, S.edge(xx) - 1.15) + off)) for xx in (-37.0, -41.0, -45.0, -48.6)]
            F0.pipe([(a, b, S.D(a, b) + .07) for a, b in pts], .05, "steel", 5)
        for xx in (-38.0, -40.0, -42.0, -44.0, -46.0, -48.0):
            b = hand * min(3.35, S.edge(xx) - 1.15)
            F0.bar((xx, b - .62, S.D(xx, b) + .03), (xx, b + .62, S.D(xx, b) + .03), .1, .05, "steel")
        fit.reel(S.F(-49.8, hand * 1.9), (0, 0, 0), .36, .6)
        fit.mushroom(S.F(44.2, hand * 1.4), (0, 0, 0), .26, .7)
        fit.reel(S.F(34.8, hand * 2.7), (0, 0, 0), .4, .7)
        fit.raft(S.F(-22.0, hand * (S.edge(-22) - .85), None, 0), (0, 0, .1), 2.0, .95, .13, stack=2)
        fit.locker(S.F(-15.9, hand * (S.edge(-15.9) - .7), None, 90), (0, 0, 0), (.55, 1.2, .8))
        man(S.F(-36.6, hand * 2.2, None, 160 * hand), "ease")
    fit.hatch(S.F(-46.8, 0), (0, 0, 0), .9, .8, .42)
    fs.stern_charges(S, -54.0, 5, 1.2, guns=(-38.6,), thrower_at=-38.6, stow=0)
    fs.deck_litter(S, ((11.8, 10.8), (-9.0, -11.0)), seed=35)
    fs.forecastle(S, 50.8, 46.0, 43.2, .64, hatch_x=48.4, bitts_=(48.4, 27.4, -12.4, -36.0, -48.0), bw_half=2.9)
    S.deck_rails(13.8, 54.4)
    S.deck_rails(-54.2, 13.0, gaps=((-55.2, -52.9),))
    S.scuttles(15, 46, 1.2, 2.2)
    S.scuttles(17, 45, 3.4, 2.2, low=2.4)
    S.scuttles(-49, 12, 1.05, 2.5, low=1.4, skip=((-20, 10),))
    S.cable(-52, 12.6, .46)
    S.prop_guards(-47.5)
    ens, jack = S.staffs()
    S.screws(2, 3, 1.5)
    top = S.head
    S.wires([(top - Z * .3, jack - Z * .1, 0), (top - Z * 3.13 + Y * .9, main - Z * 1.92 + Y * .9, .7), (top - Z * 3.13 - Y * .9, main - Z * 1.92 - Y * .9, .7), (main - Z * .2, ens + Z * 4.0, .6)])
    return S.done(1.25)


SOVIET = {"Battleship_SOV": battleship_sov, "Cruiser_SOV": cruiser_sov, "Destroyer_SOV": destroyer_sov}
