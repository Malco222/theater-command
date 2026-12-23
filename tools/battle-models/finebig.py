"""The fine cruisers and battleships (see fineships.py, which writes them out).

Each keeps the layout of the plain model of the same name (ships.battleship, ships.cruiser): her length and beam, where
her turrets, tubes, funnels and bridge stand. What is built there is new, and every navy builds it her own way: the
bridge, the funnels' caps, the gun houses, the light guns, the boats, the aircraft, the masts.
"""
import math

import fineships as fs  # noqa: I001  (bpy first: mathutils comes with it)
import shipfit as fit
from fineships import HANDS, Ship
from mathutils import Vector
from rigid import PORT, STBD, X, Y, Z, lerp
from shipfit import Frame, _offset, man, rail, rpoly, rr, sym

# ---- plans ---------------------------------------------------------------------------------------------------------------


def cut(plan, x, fore=True):
    """The part of a plan ahead (or abaft) of x."""
    out = []
    n = len(plan)
    ins = lambda q: q[0] >= x if fore else q[0] <= x
    for i in range(n):
        a, b = plan[i], plan[(i + 1) % n]
        if ins(a):
            out.append(a)
        if ins(a) != ins(b):
            t = (x - a[0]) / (b[0] - a[0])
            out.append((x, a[1] + (b[1] - a[1]) * t))
    clean = []
    for q in out:
        if not clean or math.dist(q, clean[-1]) > .01:
            clean.append(q)
    return clean


def near_any(p, spots):
    return any((p.x - x) ** 2 + (p.y - y) ** 2 < r * r for x, y, r in spots)


def edge_rail(S, plan, z, gaps=(), high=1.02, inset=.14, step=2.1, boxes=(), wires=3):
    """Guard rails along a roof's edge, left out near the places in `gaps` (x, y, radius) and inside `boxes` (x0, x1, y0, y1)."""
    e = [Vector((*q, z)) for q in _offset(plan, -inset)]
    P = []
    for a, b in zip(e, e[1:] + e[:1]):
        n = max(1, int(round((b - a).length / step)))
        P += [a.lerp(b, k / n) for k in range(n)]
    ok = [not near_any(p, gaps) and not any(x0 <= p.x <= x1 and y0 <= p.y <= y1 for x0, x1, y0, y1 in boxes) for p in P]
    n = len(P)
    if all(ok):
        S.on(P[0].x)
        rail(S.m, P + [P[0]], high, 9.0, wires, on=lambda q: S.y.half(q.x))
        return
    s = next(i for i in range(n) if not ok[i])
    run = []
    for k in range(1, n + 1):
        i = (s + k) % n
        if ok[i]:
            run.append(P[i])
        else:
            if len(run) > 1:
                rail(S.m, run, high, 9.0, wires, on=lambda q: S.y.half(q.x))
            run = []


def deckhouse(S, plan, z, high, roof="deck", ground=False, lip=.09, taper=0.0, foot=True, paint="upper"):
    """A house of any plan, built in two where it crosses the place her back breaks."""
    bx = S.y.break_x
    lo, hi = min(q[0] for q in plan), max(q[0] for q in plan)
    halves = [plan] if not lo < bx - .3 < bx + .3 < hi else [cut(plan, bx, True), cut(plan, bx, False)]
    for p in halves:
        S.on(sum(q[0] for q in p) / len(p))
        fit.house(S.m, 0, 0, 0, z, high, plan=p, roof=roof, on=S.D if ground else None, lip=lip, taper=taper, foot=foot, paint=paint)
    return z + high


def sides(S, x0, x1, y, z, high, seed=0, skip=(), doors=(.3, .8), ground=False, piece=14.0, **k):
    """Dresses both straight sides of a house from x0 (fore) to x1 (aft), a piece at a time, leaving out the places in
    `skip` (x0, x1)."""
    runs, a = [], x0
    for s0, s1 in sorted(skip, key=lambda q: -max(q)):
        s0, s1 = max(s0, s1), min(s0, s1)
        if s0 < a and s0 > x1:
            runs.append((a, s0))
        a = min(a, s1)
    runs.append((a, x1))
    n = 0
    for a, b in runs:
        if a - b < 1.6:
            continue
        c = max(1, int(round((a - b) / piece)))
        for i in range(c):
            p, q = lerp(a, b, i / c), lerp(a, b, (i + 1) / c)
            n += 1
            for hand in (PORT, STBD):
                S.on((p + q) / 2)
                zz = S.D((p + q) / 2, y) if ground else z
                fit.dress(S.m, p - .2, q + .2, hand * y, zz + .04, high - (zz - z) - .02, hand, seed + 11 * n + (3 if hand > 0 else 0), doors=doors if p - q > 4 else doors[:1], **k)


def pillar(S, x, y, z0, z1, r, flare=1.0, door_to=None, sides_=26):
    """The round pillar a mounting stands on, from the deck to its foot ring; it widens under the mounting by `flare`."""
    m = S.m
    S.on(x)
    h = z1 - z0
    r0 = r / flare
    pro = [(-.08, r0 * 1.04), (.1, r0 * 1.04), (.12, r0)]
    pro += [(h * .55, r0), (h * .82, r), (h, r)] if flare > 1.02 else [(h * .5, r0), (h, r0)]
    m.lathe((x, y, z0), Z, pro, "upper", sides_, (False, True))
    if door_to is not None and h > 1.9:
        t = math.radians(door_to)
        fit.door(Frame(m, (x + math.cos(t) * r0, y + math.sin(t) * r0, z0), door_to), (-.04, 0, 0), .66, 1.55)


def tub_on(S, x, y, z, r, edge=None, foot=None, high=1.05, open_to=None, gap=44, up=0.0, sides_=24):
    """A gun tub at a deck's edge (or `up` above it on a drum): where it stands out over the edge at half breadth `edge`
    a cone runs down under it to the wall, or a pillar to `foot`. Returns its floor's height."""
    m = S.m
    S.on(x)
    if up > .05:
        m.lathe((x, y, z - .04), Z, [(0, r * .78), (up * .55, r * .78), (up + .04, r * .98)], "upper", sides_, (False, False))
        fit.tub(m, (x, y, z + up), r, high, sides_, open_to=open_to, gap=gap, shelf=.22)
        return z + up + .03
    over = edge is not None and abs(y) + r > edge + .15
    if over and foot is not None:
        m.lathe((x, y, foot - .06), Z, [(0, r * .55), ((z - foot) * .5, r * .55), (z - foot - .1, r * .96)], "upper", sides_, (False, False))
    elif over:
        hand = 1 if y > 0 else -1
        d = min(1.7, (abs(y) + r - edge) * 1.25)
        top = [(x + math.cos(t) * r, y + math.sin(t) * r) for t in [2 * math.pi * k / sides_ for k in range(sides_)]]
        c = Vector((x, hand * edge, z - d))
        rows = [[Vector((lerp(c.x, a, k), max(abs(lerp(c.y, b, k)), edge - .1) * hand, lerp(c.z, z - .12, k))) for a, b in top] for k in (.12, .5, 1.0)]
        m.skin(rows, "upper", (False, True), True)
    fit.tub(m, (x, y, z), r, high, sides_, open_to=open_to, gap=gap, shelf=.14 if over else 0.0)
    return z + .03


def lockers(S, x, y, z, r, n=3, start=150, spread=60):
    """Ready-use ammunition lockers round the inside of a tub."""
    F = Frame(S.on(x), (x, y, z))
    for k in range(n):
        t = math.radians(start + (k - (n - 1) / 2) * spread / max(1, n - 1) if n > 1 else start)
        F.sub((math.cos(t) * (r - .26), math.sin(t) * (r - .26), 0), math.degrees(t)).box((0, 0, .32), (.32, .62, .6), "upper", top=(.86, .94))


# ---- each navy's light guns ------------------------------------------------------------------------------------------------
def light(S, kind, x, y, z, bearing, r=None, m=None, F=None):
    """A light mounting by its short name, in a tub of radius r (or on a turret: `F`, the frame it stands in)."""
    y_, k = S.y, dict(room=r)
    if kind == "jp3":
        fit.type96(y_, x, y, z, bearing, 3, 24, **k)
    elif kind == "jp2":
        fit.type96(y_, x, y, z, bearing, 2, 28, **k)
    elif kind == "jp1":
        fit.type96(y_, x, y, z, bearing, 1, 32, **k)
    elif kind == "bof4":
        fit.bofors(y_, x, y, z, bearing, 4, 18, ammo_ring=r or 0, room=r)
    elif kind == "bof2":
        fit.bofors(y_, x, y, z, bearing, 2, 20, ammo_ring=r or 0, room=r)
    elif kind == "20":
        fit.oerlikon(y_, x, y, z, bearing, 24, 2, room=r)
    elif kind == "g37":                                      # the German 3.7 cm twin: long barrels, a broad shield
        fit.flak(y_, x, y, z, bearing, 2, 2.9, .046, .34, 1.9, 1.35, 20, 4, base=.8, **k)
    elif kind == "g20":                                      # the four-barrelled 2 cm
        fit.flak(y_, x, y, z, bearing, 4, 1.6, .03, .3, 1.7, 1.2, 24, 3, rows=2, base=.7, **k)
    elif kind == "g1":
        fit.flak(y_, x, y, z, bearing, 1, 1.7, .03, .3, 1.1, 1.3, 26, 3, base=.5, drum=True, **k)
    elif kind == "pom8":                                     # the eight-barrelled pom-pom
        fit.flak(y_, x, y, z, bearing, 8, 1.75, .05, .3, 0, 1.45, 18, 5, rows=2, base=1.15, **k)
    elif kind == "pom4":
        fit.flak(y_, x, y, z, bearing, 4, 1.75, .05, .3, 0, 1.4, 20, 4, rows=2, base=.95, **k)
    elif kind == "i37":
        fit.flak(y_, x, y, z, bearing, 2, 2.3, .045, .3, 1.7, 1.35, 20, 4, base=.75, **k)
    elif kind == "i20":
        fit.flak(y_, x, y, z, bearing, 2, 1.7, .03, .24, 1.2, 1.3, 26, 3, base=.55, drum=True, **k)
    elif kind == "f37":
        fit.flak(y_, x, y, z, bearing, 2, 2.0, .045, .3, 1.5, 1.35, 22, 4, base=.8, **k)
    elif kind == "f13":                                      # the French four-barrelled 13.2 mm
        fit.flak(y_, x, y, z, bearing, 4, 1.35, .022, .24, 1.3, 1.2, 26, 3, rows=2, base=.6, **k)
    elif kind == "20x2":                                     # two 20 mm side by side (on a turret's roof)
        for o in (-.95, .95):
            t = math.radians(bearing + 90)
            fit.oerlikon(y_, x + math.cos(t) * o, y + math.sin(t) * o, z, bearing, 24, 2)
    elif kind == "g105":                                     # the German 10.5 cm twin in its open shield
        fit.flak(y_, x, y, z, bearing, 2, 4.6, .085, .66, 2.7, 1.75, 16, 5, base=1.35, **k)
    elif kind == "i90":                                      # Italian and French single high-angle guns in deep shields
        fit.flak(y_, x, y, z, bearing, 1, 3.7, .075, .7, 2.3, 1.6, 18, 5, base=1.1, **k)
    elif kind == "f100":
        fit.flak(y_, x, y, z, bearing, 2, 3.6, .08, .62, 2.4, 1.6, 18, 5, base=1.2, **k)
    elif kind == "p40":
        fit.bofors(y_, x, y, z, bearing, 2, 20, ammo_ring=r or 0, room=r)
    elif kind == "s100":                                     # the Soviet single 100 mm high-angle gun in its deep shield
        fit.flak(y_, x, y, z, bearing, 1, 4.7, .078, .7, 2.6, 1.7, 16, 5, base=1.15, **k)
    elif kind == "s76":                                      # the single 76 mm, open, on its pedestal
        fit.flak(y_, x, y, z, bearing, 1, 3.7, .058, .5, 0, 1.45, 24, 4, base=.85, **k)
    elif kind == "s45":                                      # the short 45 mm, open
        fit.flak(y_, x, y, z, bearing, 1, 1.8, .04, .3, 0, 1.3, 24, 3, base=.55, **k)
    elif kind == "s37":                                      # the 37 mm automatic gun
        fit.flak(y_, x, y, z, bearing, 1, 2.5, .036, .34, 0, 1.35, 24, 4, base=.7, **k)
    elif kind == "s12":                                      # the heavy machine gun on its post
        fit.flak(y_, x, y, z, bearing, 1, 1.05, .018, .2, 0, 1.35, 28, 1, base=.36, **k)
    else:
        raise KeyError(kind)


ROOM = {"jp3": 1.6, "jp2": 1.45, "jp1": 1.2, "bof4": 2.55, "bof2": 2.05, "20": 1.3, "g37": 1.75, "g20": 1.5, "g1": 1.2, "pom8": 2.3, "pom4": 1.8, "i37": 1.7, "i20": 1.35, "f37": 1.65, "f13": 1.4, "p40": 2.0, "20x2": 1.95, "g105": 2.45, "i90": 2.1, "f100": 2.3, "s100": 2.4, "s76": 1.9, "s45": 1.45, "s37": 1.7, "s12": 1.05}


def aa(S, kind, x, y, z, bearing, edge=None, foot=None, up=0.0, r=None, boxed=True):
    """A light gun on each side of her, in its tub at a deck's edge."""
    r = r or ROOM[kind]
    for hand in (PORT, STBD):
        inward = -hand * 90
        zt = tub_on(S, x, hand * y, z, r, edge, foot, open_to=inward, up=up)
        light(S, kind, x, hand * y, zt, hand * bearing, r)
        if boxed and r > 1.5:
            lockers(S, x, hand * y, zt, r, 2, start=inward + (62 if bearing < 90 else -62) * hand, spread=30)


# ---- the levels of a bridge ------------------------------------------------------------------------------------------------
def storey(S, plan, z, high, win=None, walk=None, rails=None, doors=(), dress=None, under=False, roof="deck", seed=0, foot=True, lip=.09, taper=0.0, win_x=None, eyebrow=.24):
    """One storey of a bridge tower. `win` (height above its floor, height of the panes, pane width): the band of windows
    round its front, from `win_x` forward; `walk` (how far out, open bearings, screen): a gallery round its foot; `rails`:
    rails round its roof; `dress` (x0, x1, y): the straight stretch of its sides, for doors and pipes; `under`: it stands
    out over the storey below and wants a floor of its own. Returns the height of its roof."""
    m = S.m
    S.on(sum(q[0] for q in plan) / len(plan))
    if under:
        m.prism(_offset(plan, .04), z - .1, z + .02, "upper", bottom=True, smooth=True)
    if walk:
        d, open_, screen = walk
        fit.gallery(m, _offset(plan, d), z + .02, 1.08, screen=screen, open_=open_, brackets=plan if d > .7 else None)
    z1, top = fit.house(m, 0, 0, 0, z, high, plan=plan, roof=roof, foot=foot and not under, lip=lip, taper=taper)
    if win:
        b = fit.band_of(plan, win_x if win_x is not None else min(q[0] for q in plan))
        fit.windows(m, b, z + win[0], win[1], win[2], .1, eyebrow, centre=(sum(q[0] for q in plan) / len(plan), 0))
    if dress:
        x0, x1, y = dress
        for hand in (PORT, STBD):
            fit.dress(m, x0, x1, hand * y, z + .02, high, hand, seed + (5 if hand > 0 else 0), doors=doors, things=high > 1.9)
    if rails:
        e = [Vector((*q, z1)) for q in _offset(plan, -.12)]
        rail(m, e + [e[0]], 1.0, 1.5, 3)
    return z1


def lookouts(S, spots, z, big=True):
    """Men at the great glasses along a gallery: (x, y, turn)."""
    for i, (x, y, yaw) in enumerate(spots):
        for hand in (PORT, STBD):
            S.on(x)
            G = Frame(S.m, (x, hand * y, z), yaw * hand)
            fit.glasses(G, (.42, 0, 0), 1.22, 1.35 if big else 1.0)
            man(G.sub((-.08, 0, 0)), "look")


def lamps(S, x, y, z, yaw=80):
    for hand in (PORT, STBD):
        S.on(x)
        G = Frame(S.m, (x, hand * y, z), yaw * hand)
        fit.lamp(G, (.35, 0, 0), .2, 1.3)
        man(G.sub((-.25, 0, 0)), "point")


def lights(S, x, y, z, r=.6, yaw=80, crew=True, foot=None):
    """A great searchlight on each side, on a small round platform."""
    for hand in (PORT, STBD):
        S.on(x)
        if foot is not None:
            fs.platform(S, x, hand * y, z, 1.15, foot, .95, open_to=-hand * 90, gap=60, waist=.5)
        fit.searchlight(Frame(S.m, (x, hand * y, z + .03), yaw * hand), (0, 0, 0), r, 8, .75)
        if crew:
            man(Frame(S.m, (x - .1, hand * (y - r - .22), z + .03), yaw * hand), "ease")


# =========================================================================================================================
# Bridges. Each takes the ship, the middle of the bridge, the deck it stands on and how much smaller than a battleship's it
# is; each leaves S.head (the foremast's head), S.bag (where the flags are) and the yard ends.
# =========================================================================================================================
def flags(S, x, y, z, ends, wide=1.9, n=5):
    for hand in (PORT, STBD):
        S.on(x)
        fit.flagbag(Frame(S.m, (x, hand * y, z), 90 * hand), (0, 0, 0), wide, 2, 3 + hand)
        near = [e for e in ends if e.y * hand > 0]
        if near:
            e = min(near, key=lambda q: q.z)
            fit.halyards(S.m, (x, hand * y, z + 1.05), [e + Vector((-.05, -hand * .55 * i, 0)) for i in range(n)])
        man(Frame(S.m, (x - .3, hand * (y - .95), z), 90 * hand), "haul")
        man(Frame(S.m, (x + .8, hand * (y - .9), z), 60 * hand), "point")


def bridge_jp(S, x, z, high, k):
    """Japan's: a mass of storeys, each a little different from the one below, galleries and shields hung all over it, the
    compass bridge with its broad band of windows near the top, on its roof the high-angle director and the great
    rangefinder, the main director over all; a tripod mast close abaft."""
    m, y = S.m, S.y
    q = S.q or 1.0 + (k - .66) * .9
    P = lambda a, b, h, nose=.45, r=.8: rpoly(sym([(x + a, h * nose), (x + a - h * .55, h), (x + b, h)]), r, 3)
    z1 = storey(S, P(6.4 * q, -8.6 * q, 4.5 * q), z, 2.3, dress=(x + 2.6 * q, x - 8.0 * q, 4.5 * q), doors=(.25, .75), seed=3, win=(1.2, .55, .7), win_x=x + 3.8 * q)
    p2 = P(5.2 * q, -7.6 * q, 3.9 * q)
    z2 = storey(S, p2, z1, 2.25, walk=(.95, (120, 240), True), dress=(x + 2.2 * q, x - 7.0 * q, 3.9 * q), doors=(.3, .8), seed=8)
    lookouts(S, ((x + 1.0, 4.35 * q, 70), (x - 2.0, 4.35 * q, 90)), z1)
    p3 = P(4.8 * q, -6.4 * q, 3.5 * q)
    z3 = storey(S, p3, z2, 2.2, walk=(1.0, None, True), dress=(x + 2.0 * q, x - 5.8 * q, 3.5 * q), doors=(.5,), seed=12, win=(1.15, .6, .66), win_x=x + 2.4 * q)
    lookouts(S, ((x + 3.2, 3.4 * q, 40), (x + .4, 4.0 * q, 80), (x - 2.4, 4.0 * q, 100)), z2)
    for hand in (PORT, STBD):                                    # signal lamps and small lights on sponsons at the after corners
        fs.platform(S, x - 6.2 * q, hand * 4.9 * q, z2 + .0, 1.2, z1 - .3, .95, open_to=-hand * 90, gap=70, waist=.45)
        fit.searchlight(Frame(m, (x - 6.2 * q, hand * 4.9 * q, z2 + .03), 85 * hand), (0, 0, 0), .52, 6, .7)
    p4 = P(5.6 * q, -5.0 * q, 4.0 * q, .5, 1.6)                  # the compass bridge: it stands out over all below it
    z4 = storey(S, p4, z3, 2.25, under=True, win=(1.05, .82, .62), win_x=x - 1.6 * q, dress=(x - 1.9 * q, x - 4.6 * q, 4.0 * q), doors=(.5,), seed=15, roof="canvas", eyebrow=.34)
    F0 = Frame(m, (0, 0, 0))
    S.on(x)
    for hand in (PORT, STBD):                                    # its struts
        for a in (4.4 * q, 1.4 * q, -2.6 * q):
            F0.bar((x + a - .5, hand * 3.3 * q * (.62 if a > 4 * q else 1), z3 - 1.7), (x + a, hand * 3.85 * q * (.62 if a > 4 * q else 1), z3 - .08), .09, .11, "upper")
    p5 = rpoly(sym([(x + 3.6 * q, 1.4 * q), (x + 2.4 * q, 2.9 * q), (x - 4.4 * q, 2.9 * q)]), .6, 3)
    z5 = storey(S, p5, z4, 1.9, walk=(.75, None, True), dress=(x + 1.2 * q, x - 4.0 * q, 2.9 * q), doors=(.6,), seed=21)
    lookouts(S, ((x + 2.2, 2.75 * q, 45), (x - .8, 3.3 * q, 85)), z4)
    # on the roof: the high-angle director forward, a wide platform with the great rangefinder, the main director's drum
    fit.gallery(m, _offset(rpoly(sym([(x + 3.4 * q, 1.6 * q), (x + 2.2 * q, 3.2 * q), (x - 4.6 * q, 3.2 * q)]), 1.0, 4), .1), z5 + .05, 1.0, screen=False)
    fit.column(m, x - 1.4 * q, z5, z5 + 2.2, 1.75 * q, 1.55 * q, rings=(.94,))
    fit.director(y, "director.fore", x - 1.4 * q, z5 + 2.2, 3.1 * q, r=1.5 * q, high=1.75, style="drum")
    S.on(x)
    G = Frame(m, (x + 1.9 * q, 0, z5 + .05))
    G.lathe((0, 0, -.03), (0, 0, 1), [(0, .8), (.7, .75), (.75, 1.05), (1.5, 1.0), (1.72, .7)], "upper", 22)
    G.lathe((.1, -1.75, 1.2), (0, 1, 0), [(0, .16), (.3, .2), (.35, .13), (3.15, .13), (3.2, .2), (3.5, .16)], "upper", 12)
    for hand in (PORT, STBD):
        man(Frame(m, (x + 1.5 * q, hand * 1.9 * q, z5 + .05), 30 * hand), "look")
        man(Frame(m, (x - 3.8 * q, hand * 2.3 * q, z5 + .05), 120 * hand), "look")
    # ladders up the back of it
    B = Frame(m, (x, 0, 0), 180)
    for z0, zz, a, yy in ((z, z1, 8.6, 1.2), (z1, z2, 7.6, -1.4), (z2, z3, 6.4, 1.3), (z3, z4, 5.0, -1.2), (z4, z5, 4.4, 1.0)):
        fit.ladder(Frame(m, (x - a * q, yy, z0), 180), (0, 0, 0), zz - z0 + .05, .42)
    # the mast
    mx = x - 9.6 * q
    top = 38.5 - z + (5 if k > .9 else 0)
    S.on(mx)
    head, ends = fit.mast(y, mx, z, top - 2.0, lean=.05, legs=leg_room(S, mx, 4.4 * q), spread=2.7 * q, yards=((.60, .24), (.78, .15)), r=.34 * q, nest=None)
    c = Vector((mx - .9, 0, z + top * .46))
    G = Frame(m, c)
    G.slab(rr(2.2, -1.0, -1.5, 1.5, .4, 3), 0, .08, "upper", "deck", bottom=True)
    e = [G.p((a, b, .08)) for a, b in rr(2.1, -.9, -1.4, 1.4, .4, 2)]
    rail(m, e + [e[0]], .95, 1.0, 2)
    for hand in (PORT, STBD):
        G.lathe((1.7, hand * .9, .08), (0, 0, 1), [(0, .3), (1.1, .28), (1.2, .1)], "upper", 12)
        for zz in (.45, .9):
            G.lathe((1.9, hand * .9, zz), (1, 0, 0), [(0, .08), (.25, .1), (.75, .24), (.76, .2), (.4, .08)], "upper", 12, (False, False))
    S.on(mx)
    G = Frame(m, head)
    fit.mattress(Frame(m, head + Vector((.35, 0, -1.6))), 2.4, 1.6, 6, 4)
    flags(S, x - 7.2 * q, 3.4 * q, z1, ends)
    S.head = head
    return z5


def back_ladders(S, levels):
    """Ladders up the back of a tower: (x of the wall, y, from, to)."""
    for x, y, z0, z1 in levels:
        S.on(x)
        fit.ladder(Frame(S.m, (x, y, z0), 180), (0, 0, 0), z1 - z0 + .05, .42)


def ring_plan(x, r, n=24, ax=1.0, y=0.0):
    return [(x + math.cos(2 * math.pi * i / n) * r * ax, y + math.sin(2 * math.pi * i / n) * r) for i in range(n)]


def brackets_round(S, x, z, r0, r1, n=6, drop=1.1, start=30):
    F = Frame(S.on(x), (x, 0, 0))
    for i in range(n):
        t = math.radians(360 / n * i + start)
        F.bar((math.cos(t) * r0, math.sin(t) * r0, z - drop), (math.cos(t) * r1, math.sin(t) * r1, z - .1), .08, .1, "upper")


def leg_room(S, mx, want):
    """How far abaft a mast's foot its legs may stand, clear of the funnel behind it."""
    f, b = S.c["funnels"][0], S.c["funnel"][1]
    return max(1.4, min(want, mx - (f + b * .62) - .5))


def bridge_us(S, x, z, high, k):
    """America's: an enclosed pilot house with an open bridge round its front, the flag bridge over it; abaft it the tall
    smooth tower with its platforms, the box-shaped main director and its aerial on top; dual-purpose directors before
    and abaft; a pole mast up the tower's back with the great bedstead aerial."""
    m, y = S.m, S.y
    q = S.q or 1.0 + (k - .66) * .9
    P = lambda a, b, h, nose=.6, r=.9: rpoly(sym([(x + a, h * nose), (x + a - h * .42, h), (x + b, h)]), r, 4)
    w1 = min(4.4 * q, S.inner - .62)
    z1 = storey(S, P(6.2 * q, -9.4 * q, w1), z, 2.45, dress=(x + 3.0 * q, x - 8.8 * q, w1), doors=(.2, .7), seed=4)
    if w1 < 4.3 * q:                                             # (its roof still as broad as the storey over it needs)
        m.prism(P(6.2 * q, -9.4 * q, 4.4 * q), z1 - .1, z1 + .015, "upper", top_paint="deck", bottom=True)
    p2 = P(4.9 * q, -6.8 * q, 3.7 * q)
    z2 = storey(S, p2, z1, 2.4, walk=(1.35, (125, 235), True), dress=(x + 1.2 * q, x - 6.2 * q, 3.7 * q), doors=(.45,), seed=9, win=(1.25, .62, .7), win_x=x + .6 * q)
    lookouts(S, ((x + 3.4 * q, 3.9 * q, 40), (x + .4, 4.4 * q, 80)), z1)
    lamps(S, x - 3.6 * q, 4.3 * q, z1, 95)
    p3 = P(3.7 * q, -5.8 * q, 3.0 * q, .6, .7)
    fit.gallery(m, _offset(p2, .5), z2 + .02, 1.15, screen=True, open_=(150, 210))       # the open flag bridge
    z3 = storey(S, rpoly(sym([(x + 1.4 * q, 1.4 * q), (x + .6 * q, 2.3 * q), (x - 5.6 * q, 2.3 * q)]), .6, 4), z2, 2.3, win=(1.15, .6, .7), win_x=x - .4 * q, dress=(x - .8 * q, x - 5.2 * q, 2.3 * q), doors=(.6,), seed=14)
    S.on(x)
    for hand in (PORT, STBD):
        man(Frame(m, (x + 3.4 * q, hand * 1.5, z2 + .02), 15 * hand), "look")
        man(Frame(m, (x + 1.4 * q, hand * 3.0 * q, z2 + .02), 60 * hand), "stand", hat="cap")
        man(Frame(m, (x - 2.2 * q, hand * 3.1 * q, z2 + .02), 95 * hand), "look")
        fit.compass(Frame(m, (x + 3.7 * q, hand * .55, z2 + .02)), (0, 0, 0))
    # the forward dual-purpose director stands on the flag plot's roof
    xd = x - .6 * q
    fit.column(m, xd, z3, z3 + 1.1, 1.5 * q, 1.45 * q)
    fit.director_us(y, "director.ha.1", xd, z3 + 1.1, 0.0, .86 * q)
    # the tower
    xt = x - 7.0 * q
    zt = z + high + 1.4
    S.on(xt)
    T = lambda t: rr(xt - lerp(2.1, 1.5, t) * q, xt + lerp(2.1, 1.5, t) * q, -lerp(1.9, 1.35, t) * q, lerp(1.9, 1.35, t) * q, lerp(.75, .55, t) * q, 4)
    m.skin([[Vector((*v, lerp(z - .05, zt, t))) for v in T(t)] for t in (0, .1, .3, .5, .7, .9, 1.0)], "upper", (False, True), True)
    F = Frame(m, (0, 0, 0))
    for hand in (PORT, STBD):                                    # cable trunks and pipes up its sides, doors on the platforms
        for dx, r in ((-.75, .07), (-.5, .05), (.55, .09)):
            F.pipe([(xt + dx * lerp(1, .75, t) * q, hand * (lerp(1.9, 1.35, t) * q + r + .02), lerp(z, zt, t)) for t in (0, .48, .5, .74, .76, .97)], r, "upper", 6)
        for t in (.52, .78):
            fit.door(Frame(m, (xt + .02, hand * (lerp(1.9, 1.35, t) * q + .0), lerp(z, zt, t - .02)), 90 * hand), (0, 0, 0), .6, 1.5, .2)
    for t, r, scr in ((.50, 3.0 * q, True), (.76, 2.7 * q, True), (.985, 2.9 * q, False)):
        zz = lerp(z, zt, t)
        fit.gallery(m, ring_plan(xt, r, 26), zz, 1.02, screen=scr, ribs=1.3)
        brackets_round(S, xt, zz, lerp(2.15 * q, 1.5 * q, t), r - .3, 8)
        for hand in (PORT, STBD):
            if t < .6:
                fit.searchlight(Frame(m, (xt - .8, hand * (r - .75), zz), 75 * hand), (0, 0, 0), .5, 8, .65)
                fit.searchlight(Frame(m, (xt + 1.0, hand * (r - .85), zz), 60 * hand), (0, 0, 0), .34, 8, .6)
            else:
                man(Frame(m, (xt + .5, hand * (r - .5), zz), 70 * hand), "look")
                man(Frame(m, (xt - 1.3, hand * (r - .75), zz), 130 * hand), "look")
    back_ladders(S, ((xt - 2.05 * q, .4, z, lerp(z, zt, .5)), (xt - 1.75 * q, -.4, lerp(z, zt, .5), lerp(z, zt, .985))))
    # the main director: a box with its rangefinder, the fire-control aerial on its roof
    dn = fit.director(y, "director.fore", xt + .2, zt, 2.9 * q, r=1.55 * q, high=1.8, style="box")
    m.use(dn)
    zr = zt + .26 + 1.8
    m.socket  # noqa: B018
    rn = m.part("radar.fore", dn, (xt + .2, 0, zr), axis=(0, 0, -1), kind="fixed", note="the fire-control aerial on the director")
    m.use(rn)
    G = Frame(m, (xt + .2, 0, zr))
    G.box((0, 0, .35), (.7, 1.1, .7), "upper", top=(.8, .9))
    G.slab(rr(.75, -.35, -1.55 * q, 1.55 * q, .25, 3), .62, 1.62, "upper", "roof", top=rr(.62, -.3, -1.5 * q, 1.5 * q, .22, 3), bottom=True, bevel=.06)
    G.box((.78, 0, 1.12), (.04, 2.6 * q, .7), "canvas")
    # the after dual-purpose director, between the tower and the funnel
    S.on(xt)
    xa = xt - 3.9 * q
    fit.column(m, xa, z, z + 5.4, 1.5 * q, 1.4 * q)
    for zz in (z + 4.0,):
        fit.gallery(m, ring_plan(xa, 2.15 * q, 22), zz, 1.0, screen=False)
    fit.director_us(y, "director.ha.2", xa, z + 5.4, 180.0, .86 * q)
    # the mast, up the tower's back
    S.on(xt)
    zb = lerp(z, zt, .76)
    F = Frame(m, (0, 0, 0))
    mx = xt - 2.2 * q
    F.box((mx + .4, 0, zb + .1), (1.6, .5, .3), "upper")
    F.box((mx + .5, 0, zb + 3.0), (1.6, .34, .26), "upper")
    head, ends = fit.mast(y, mx, zb, 12.5 * q + 1.5, lean=.02, yards=((.52, .36), (.78, .2)), r=.26 * q)
    S.on(mx)
    F.slab(rr(mx + 1.0, mx - 1.0, -.8, .8, .3, 3), head.z - .5, head.z - .42, "upper", "deck", bottom=True)
    fit.spin_radar(y, "radar.air", (head.x, 0, head.z - .4), "mattress", 4.4 * q, 3.4 * q)
    for hand in (PORT, STBD):
        e = max((e for e in ends if e.y * hand > 0), key=lambda e: abs(e.y))
        S.on(mx)
        m.lathe(e + Z * .02, Z, [(0, .03), (.5, .03), (.52, .2), (.62, .2)], "upper", 10)
        fit.mattress(Frame(m, e - Y * hand * 1.6 + Z * .55 + X * .1), .9, .7, 3, 3)
    flags(S, x - 8.3 * q, 3.6 * q, z1, ends)
    S.head = head + Z * .2


def bridge_ger(S, x, z, high, k):
    """Germany's: the round armoured conning tower with its rangefinder, the bridge with its wings standing out to the
    ship's side, behind them the tower mast, platforms round it, the foretop broad at its head under the great director
    and its aerial; a pole mast at its back."""
    m, y = S.m, S.y
    q = S.q or 1.0 + (k - .66) * .85
    z1 = storey(S, rpoly(sym([(x + 5.6 * q, 2.6 * q), (x + 3.6 * q, 4.5 * q), (x - 9.0 * q, 4.5 * q)]), 1.0, 4), z, 2.45, dress=(x + 2.6 * q, x - 8.2 * q, 4.5 * q), doors=(.25, .7), seed=6)
    # the bridge deck: wings to her side
    w = min(S.half - .6, 9.4 * q)
    pl = [(x + 5.4 * q, 1.8 * q, .5), (x + 3.6 * q, 3.7 * q, .4), (x + 2.8 * q, w - .5, .3), (x + 1.6 * q, w, .4), (x - .6 * q, w, .5), (x - 1.6 * q, 4.0 * q, .4), (x - 7.6 * q, 4.0 * q, .6)]
    plan = rpoly(sym(pl), .5, 2)
    S.on(x)
    m.prism(plan, z1 + .02, z1 + .16, "upper", top_paint="deck", bottom=True)
    zf = z1 + .16
    c = Vector((x - 1.0, 0, zf))
    n = len(plan)
    e = [Vector((*v, zf)) for v in _offset(plan, -.05)]
    fr = [v for v in e if v.x > x - 1.7 * q]
    fr.sort(key=lambda v: math.atan2(v.y, v.x - (x - 1.7 * q)))
    fit.bulwark(m, fr, 1.12, centre=c, ribs=1.1)
    rail(m, [(x - 1.7 * q, 3.9 * q, zf), (x - 7.5 * q, 3.9 * q, zf), (x - 7.5 * q, -3.9 * q, zf), (x - 1.7 * q, -3.9 * q, zf)], 1.0, 1.5, 3)
    F0 = Frame(m, (0, 0, 0))
    for hand in (PORT, STBD):
        for a in (2.3 * q, .8 * q, -.6 * q):
            F0.bar((x + a, hand * 4.4 * q, z + .5), (x + a, hand * (w - .7), z1 - .02), .1, .14, "upper")
        F0.rod((x + .9 * q, hand * (w - .5), S.D(x, w - .5)) if w > S.h1 + 1 else (x + .9 * q, hand * (w - .5), S.A), (x + .9 * q, hand * (w - .5), z1), .11, "upper", sides=10)
    lookouts(S, ((x + 2.2 * q, w - 1.3, 45), (x + .4 * q, w - 1.1, 85), (x + 4.0 * q, 2.6 * q, 30)), zf)
    lamps(S, x - .4 * q, w - 2.4, zf, 95)
    # the wheelhouse behind the conning tower
    pw = rpoly(sym([(x + 1.6 * q, 2.6 * q), (x + .9 * q, 3.2 * q), (x - 6.6 * q, 3.2 * q)]), .6, 4)
    z2 = storey(S, pw, zf, 2.35, win=(1.2, .62, .72), win_x=x - 1.4 * q, dress=(x - 1.8 * q, x - 6.2 * q, 3.2 * q), doors=(.5,), seed=17, rails=True)
    for hand in (PORT, STBD):
        man(Frame(m, (x + .6 * q, hand * 2.2 * q, z2), 45 * hand), "look")
    # the conning tower and its rangefinder
    xc = x + 3.4 * q
    fit.column(m, xc, z - .1, zf + 2.6, 1.95 * q, 1.85 * q, rings=(.98,))
    G = Frame(m, (xc, 0, zf))
    for a in range(-100, 101, 25):
        t = math.radians(a)
        G.box((math.cos(t) * 1.87 * q, math.sin(t) * 1.87 * q, 1.75), (.12, .5, .14), "black", yaw=a)
    fit.director(y, "director.conn", xc, zf + 2.6, 2.9 * q + (k > .9) * .8, r=1.5 * q, high=1.35, style="drum")
    # the tower mast
    S.on(x)
    xt = x - 2.8 * q
    zt = z + high + .2
    T = lambda t: rr(xt + lerp(2.5, 1.55, t) * q, xt - lerp(2.5, 1.5, t) * q, -lerp(2.35, 1.5, t) * q, lerp(2.35, 1.5, t) * q, lerp(1.2, .9, t) * q, 5)
    rows = [[Vector((*v, lerp(z2 - .05, zt - 1.6, t))) for v in T(t)] for t in (0, .08, .3, .5, .7, .9, 1.0)]
    m.skin(rows, "upper", (False, True), True)
    for t, d, scr in ((.36, 1.25, True), (.68, 1.15, True)):
        zz = lerp(z2, zt - 1.6, t)
        g = _offset(T(t), d)
        fit.gallery(m, g, zz, 1.05, screen=scr, ribs=1.3)
        for i in range(3, len(g), 6):
            a = Vector((*T(t)[i], zz - 1.0))
            F0.bar(a, Vector((*_offset(T(t), d - .25)[i], zz - .1)), .08, .1, "upper")
        for hand in (PORT, STBD):
            yy = lerp(2.35, 1.5, t) * q + d - .55
            if t < .5:
                fs.platform(S, xt - .6, hand * (yy + 1.15), zz + .02, 1.35, zz - 1.6, .95, open_to=-hand * 90, gap=80, waist=.35)
                fit.searchlight(Frame(m, (xt - .6, hand * (yy + 1.15), zz + .05), 85 * hand), (0, 0, 0), .72, 6, .85)
            man(Frame(m, (xt + 1.4 * q, hand * yy * .92, zz), 45 * hand), "look")
            man(Frame(m, (xt - 1.9 * q, hand * yy * .92, zz), 140 * hand), "look")
    # the foretop
    pf = rpoly(sym([(xt + 2.8 * q, 1.5 * q), (xt + 1.8 * q, 2.9 * q), (xt - 1.9 * q, 2.9 * q), (xt - 2.7 * q, 1.9 * q)]), .7, 4)
    zf2 = storey(S, pf, zt - 1.7, 1.75, under=True, win=(.75, .5, .7), win_x=xt - .2 * q, rails=True, roof="roof", walk=(.7, None, False))
    fit.column(m, xt, zf2, zf2 + .7, 1.7 * q, 1.6 * q)
    dn = fit.director(y, "director.fore", xt, zf2 + .7, 3.7 * q + (k > .9) * 1.2, r=1.7 * q, high=1.9, style="drum")
    m.use(dn)
    H = Frame(m, (xt, 0, zf2 + .7 + 2.2))
    H.lathe((-.1, 0, -.1), (0, 0, 1), [(0, 1.0 * q), (.5, .95 * q), (.55, .7 * q)], "upper", 20)
    fit.mattress(H.sub((.75 * q, 0, 1.35)), 3.8 * q, 1.7 * q, 8, 4)
    for hand in (PORT, STBD):
        H.bar((-.3, hand * .6 * q, .4), (.7 * q, hand * .9 * q, 1.3), .08, .08, "upper")
    S.on(x)
    man(Frame(m, (xt - 1.5 * q, 1.9 * q, zf2), 120), "look")
    man(Frame(m, (xt + 1.5 * q, -1.9 * q, zf2), -40), "look")
    back_ladders(S, ((xt - 2.3 * q, .5, z2, lerp(z2, zt - 1.6, .36)), (xt - 2.1 * q, -.5, lerp(z2, zt - 1.6, .36), lerp(z2, zt - 1.6, .68)), (xt - 1.8 * q, .4, lerp(z2, zt - 1.6, .68), zt - 1.7)))
    # the pole mast at its back
    mx = xt - 3.5 * q
    zb = lerp(z2, zt - 1.6, .36)
    F0.box((mx + .8 * q, 0, zb + .15), (2.0 * q, .45, .3), "upper")
    F0.box((mx + .9 * q, 0, zt - .9), (1.7 * q, .4, .26), "upper")
    head, ends = fit.mast(y, mx, zb, zt - zb + 9.5 * q, lean=.015, yards=((.62, .28), (.84, .15)), r=.27 * q)
    flags(S, x - 6.4 * q, 3.3 * q, zf, ends)
    S.head = head


def bridge_uk(S, x, z, high, k):
    """Britain's: a slab-sided block four storeys high, flat-fronted, its compass platform open to the sky behind a
    wedge of glass, high-angle directors on its after corners, the main director on its roof; a tripod foremast abaft."""
    m, y = S.m, S.y
    q = S.q or 1.0 + (k - .66) * 1.0
    P = lambda a, b, h, r=.45, nose=.72: rpoly(sym([(x + a, h * nose), (x + a - h * .24, h), (x + b, h)]), r, 3)
    n = max(2, int(round((high - 5.6) / 2.4)))
    zz, h = z, 4.7 * q
    a = 5.4 * q
    for i in range(n):
        top = i == n - 1
        p = P(a, -8.6 * q + i * .7, h)
        z1 = storey(S, p, zz, 2.4, dress=(x + a - h * .3 - .3, x - 8.0 * q + i * .7, h), doors=(.62,) if i == 0 else (.2, .75) if i % 2 == 0 else (.5,), seed=20 + i, win=(1.2, .62, .74) if top or i == 0 else None, win_x=x + a - h * .3, walk=(1.0, (100, 260), True) if i == n - 2 and i > 0 else None)
        if i == n - 2:
            lookouts(S, ((x + 1.6 * q, h + .55, 70), (x - 1.2 * q, h + .55, 95)), zz) if i > 0 else None
        zz = z1
        if not top:
            a -= .15
            h -= .12
    # the compass platform: open, a wedge-fronted screen with glass over it, wings to each side
    zc = zz
    w = h + 1.5
    pl = [(x + a + .5, 1.2 * q, .2), (x + a - .8 * q, h + .1, .3), (x + a - 1.4 * q, w, .3), (x + a - 4.6 * q, w, .4), (x + a - 5.0 * q, h + .05, .2), (x - 3.6 * q, h + .05, .3)]
    plan = rpoly(sym(pl), .3, 2)
    S.on(x)
    m.prism(plan, zc + .02, zc + .15, "upper", top_paint="deck", bottom=True)
    zf = zc + .15
    e = [Vector((*v, zf)) for v in _offset(plan, -.04)]
    fr = sorted((v for v in e if v.x > x - 3.5 * q), key=lambda v: math.atan2(v.y, v.x - (x - 3.5 * q)))
    fit.bulwark(m, fr, 1.2, centre=(x - 2, 0, zf), ribs=1.0)
    gl = [v for v in fr if v.x > x + a - 1.2 * q]
    fit.windows(m, [(v.x + .03, v.y) for v in gl], zf + 1.22, .42, .6, .06, 0.0, centre=(x - 2, 0), sill=False)
    F0 = Frame(m, (0, 0, 0))
    for hand in (PORT, STBD):
        for b in (-1.8 * q, -4.2 * q):
            F0.bar((x + a + b, hand * h, zc - 1.3), (x + a + b, hand * (w - .25), zc), .09, .12, "upper")
        man(Frame(m, (x + a - 1.6 * q, hand * 1.5, zf), 10 * hand), "look")
        man(Frame(m, (x + a - 3.0 * q, hand * (w - 1.0), zf), 85 * hand), "look")
        fit.glasses(Frame(m, (x + a - 1.0 * q, hand * 2.4 * q, zf), 40 * hand), (0, 0, 0), 1.3, 1.3)
        man(Frame(m, (x + a - 4.3 * q, hand * 1.4, zf), 150 * hand), "ease", hat="cap")
    fit.compass(Frame(m, (x + a - .8 * q, 0, zf)), (0, 0, 0))
    lamps(S, x + a - 4.0 * q, w - .95, zf, 90)
    # the main director on its trunk behind, the high-angle directors at the after corners
    xd = x + a - 6.6 * q
    fit.column(m, xd, zf - .1, zf + 2.6, 1.5 * q, 1.4 * q, rings=(.95,))
    fit.director(y, "director.fore", xd, zf + 2.6, 2.6 * q + (k > .9) * .6, r=1.45 * q, high=1.7, style="box")
    G = Frame(m, (0, 0, 0))
    m.use("director.fore")
    G = Frame(m, (xd + .2, 0, zf + 2.6 + .26 + 1.7))
    for hand in (PORT, STBD):                                    # two long narrow troughs: her gunnery aerial
        G.lathe((.2, -1.9 * q, .28 + .34 * (hand > 0)), (0, 1, 0), [(0, .16), (3.8 * q, .16)], "upper", 10)
    G.box((0, 0, .2), (.4, .5, .5), "upper")
    S.on(x)
    for hand, i in ((STBD, 1), (PORT, 2)):
        yy, xh = hand * (h - .9 * q), x - 6.0 * q
        zd = zz
        m.lathe((xh, yy, zd - .05), Z, [(0, 1.15 * q), (1.5, 1.05 * q), (1.55, 1.35 * q), (1.65, 1.35 * q)], "upper", 24, (False, True))
        dn = m.part(f"director.ha.{i}", "fore", (xh, yy, zd + 1.65), axis=(0, 0, -1), kind="turn", note="a high-angle director: turns with the guns it serves")
        m.use(dn)
        H = Frame(m, (xh, yy, zd + 1.65))
        H.lathe((0, 0, -.03), (0, 0, 1), [(0, 1.0 * q), (.15, 1.0 * q), (.17, 1.15 * q), (1.0, 1.15 * q), (1.03, 1.05 * q)], "upper", 24, (False, True))
        H.slab(rr(.8 * q, -.75 * q, -.8 * q, .8 * q, .3, 3), 1.0, 1.7, "upper", "roof", top=rr(.6 * q, -.7 * q, -.7 * q, .7 * q, .25, 3), bevel=.06)
        H.lathe((.1, -1.75 * q, 1.35), (0, 1, 0), [(0, .13), (.05, .2), (.45, .2), (.5, .12), (3.0 * q, .12), (3.05 * q, .2), (3.45 * q, .2), (3.5 * q, .13)], "upper", 12)
        for s in (-1, 1):
            H.pipe([(.5, s * .5 * q, 1.7), (.62, s * .5 * q, 2.0), (.62, -s * .02, 2.0)], .03, "upper", 5)
            man(H.sub((-.35 * q, s * .42 * q, .75)), "look")
        S.on(x)
    back_ladders(S, [(x - 8.6 * q + i * .7, 1.6 if i % 2 else -1.6, z + 2.4 * i, z + 2.4 * i + 2.4) for i in range(n)])
    edge_rail(S, P(a, -8.6 * q + (n - 1) * .7, h), zz, boxes=((x - 3.6 * q, x + 12, -20, 20),))
    # the tripod
    mx = x - 10.8 * q
    head, ends = fit.mast(y, mx, z, high + 12.5 + (4 if k > .9 else 0), lean=.02, legs=-3.0 * q, spread=2.6 * q, yards=((.60, .26), (.80, .17)), r=.36 * q, nest=.48)
    fit.spin_radar(y, "radar.fore", head - Z * .1, "ladder" if k < .9 else "mattress", 3.2 * q, 1.9)
    flags(S, x - 7.4 * q, h - 1.0, z + 2.4, ends)
    S.head = head


def bridge_ita(S, x, z, high, k):
    """Italy's: a round tower of narrowing drums, the bridge's broad wings low on it, a glazed admiral's storey, galleries
    round it, three directors one over another at its head."""
    m, y = S.m, S.y
    q = S.q or 1.0 + (k - .66) * .9
    z1 = storey(S, rpoly(sym([(x + 6.0 * q, 1.9 * q, 2.0), (x + 3.6 * q, 4.3 * q, 2.0), (x - 8.0 * q, 4.3 * q)]), 1.2, 6), z, 2.4, dress=(x + 1.6 * q, x - 7.2 * q, 4.3 * q), doors=(.25, .75), seed=5)
    r2 = 3.5 * q
    xt = x + .4 * q
    z2 = storey(S, ring_plan(xt, r2, 32), z1, 2.35, win=(1.2, .66, .66), win_x=xt - .2, walk=(1.1, (130, 230), True), seed=8)
    w = min(S.half - .4, 8.8 * q)
    for hand in (PORT, STBD):                                    # the wings
        fit.wing(m, xt + 1.7 * q, xt - 1.5 * q, r2 * .8, w, z2 + .14, hand, z_foot=z1 + .3)
        lookouts_at = Frame(m, (xt + .4, hand * (w - 1.0), z2 + .14), 70 * hand)
        fit.glasses(lookouts_at, (.42, 0, 0), 1.22, 1.35)
        man(lookouts_at.sub((-.08, 0, 0)), "look")
        G = Frame(m, (xt - .8 * q, hand * (w - 2.0), z2 + .14), 85 * hand)
        fit.lamp(G, (.35, 0, 0), .2, 1.3)
        man(G.sub((-.25, 0, 0)), "point")
        man(Frame(m, (xt + 1.0, hand * r2 * .98, z2 + .14), 40 * hand), "stand", hat="cap")
    r3 = 3.0 * q
    zt = z + high
    z3 = storey(S, ring_plan(xt, r3, 32), z2 + .02, 2.4, win=(1.2, .7, .62), win_x=xt - .4, seed=11)
    fit.gallery(m, ring_plan(xt, r3 + .9, 30), z3 + .02, 1.05, screen=True, ribs=1.4)
    z4 = storey(S, ring_plan(xt, 2.4 * q, 28), z3, max(2.2, (zt - z3) * .42), seed=2, win=(1.2, .5, .7), win_x=xt)
    fit.gallery(m, ring_plan(xt, 2.4 * q + 1.0, 28), z4 + .02, 1.0, screen=True, ribs=1.4)
    brackets_round(S, xt, z4, 2.4 * q, 2.4 * q + .8, 8)
    brackets_round(S, xt, z3, r3, r3 + .7, 10)
    for zz, r in ((z3, r3 + .35), (z4, 2.4 * q + .5)):
        for t in (30, 80, 140):
            for hand in (PORT, STBD):
                a = math.radians(t * hand)
                man(Frame(m, (xt + math.cos(a) * r, math.sin(a) * r, zz + .02), t * hand), "look")
    lights(S, xt - 1.1, math.sqrt((2.4 * q + .5) ** 2 - 1.21), z4 + .05, .5, 100, crew=False)
    fit.column(m, xt, z4, zt, 1.9 * q, 1.7 * q, rings=(.0, .96))
    dn = fit.director(y, "director.fore", xt, zt, 3.0 * q + (k > .9) * .6, r=1.65 * q, high=1.35, style="drum")
    m.use(dn)
    d2 = fit.director(y, "director.fore.2", xt, zt + 1.75, 2.3 * q, r=1.3 * q, high=1.15, style="drum", parent=dn) if S.stack > 1 else dn
    if S.stack > 2:
        fit.director(y, "director.fore.3", xt, zt + 1.75 + 1.5, 1.5 * q, r=1.0 * q, high=1.0, style="drum", parent=d2, hoods=False)
    S.on(x)
    back_ladders(S, ((xt - r3, .6, z2, z3), (xt - 2.4 * q, -.6, z3, z4), (xt - 1.75 * q, .3, z4, zt)))
    mx = x - 7.4 * q
    head, ends = fit.mast(y, mx, z1, zt - z1 + 9.0, lean=.03, legs=leg_room(S, mx, 3.0 * q), spread=2.2 * q, yards=((.62, .24), (.82, .14)), r=.28 * q)
    flags(S, x - 5.6 * q, 3.3 * q, z1, ends)
    S.head = head


def bridge_fra(S, x, z, high, k):
    """France's: a tall tower of storeys with rounded fronts, a broad bridge half way up it, open platforms over that, and
    at its head the directors in a stack; the aerials on a light pole behind."""
    m, y = S.m, S.y
    q = S.q or 1.0 + (k - .66) * .9
    P = lambda a, b, h, nose=.4: rpoly(sym([(x + a, h * nose, 1.8), (x + a - h * .55, h, 1.8), (x + b, h, .6)]), 1.0, 5)
    z1 = storey(S, P(6.4 * q, -8.6 * q, 4.6 * q), z, 2.5, dress=(x + 2.4 * q, x - 8.0 * q, 4.6 * q), doors=(.25, .75), seed=7)
    z2 = storey(S, P(4.8 * q, -6.6 * q, 3.6 * q), z1, 2.4, dress=(x + 1.4 * q, x - 6.0 * q, 3.6 * q), doors=(.4,), seed=12)
    w = min(S.half - .4, 9.2 * q)
    pw = P(5.4 * q, -5.6 * q, 3.7 * q, .5)
    z3 = storey(S, pw, z2, 2.4, under=True, win=(1.15, .72, .66), win_x=x + .4 * q, dress=(x + 0 * q, x - 5.0 * q, 3.7 * q), doors=(.35,), seed=15)
    for hand in (PORT, STBD):
        fit.wing(m, x + 2.4 * q, x - 2.4 * q, 3.6 * q, w, z2 + .1, hand, z_foot=z1 + .2)
        G = Frame(m, (x + 1.2 * q, hand * (w - 1.1), z2 + .1), 65 * hand)
        fit.glasses(G, (.42, 0, 0), 1.22, 1.35)
        man(G.sub((-.08, 0, 0)), "look")
        G = Frame(m, (x - 1.2 * q, hand * (w - 1.3), z2 + .1), 95 * hand)
        fit.lamp(G, (.35, 0, 0), .2, 1.3)
        man(G.sub((-.25, 0, 0)), "point")
    fit.gallery(m, _offset(pw, .5), z3 + .04, 1.15, screen=True, open_=(150, 210))
    for hand in (PORT, STBD):
        man(Frame(m, (x + 4.2 * q, hand * 1.3, z3 + .04), 15 * hand), "look")
        man(Frame(m, (x + 1.4 * q, hand * 3.4 * q, z3 + .04), 70 * hand), "look")
        man(Frame(m, (x - 3.0 * q, hand * 3.3 * q, z3 + .04), 110 * hand), "ease")
    fit.compass(Frame(m, (x + 4.4 * q, 0, z3 + .04)), (0, 0, 0))
    zt = z + high + .4
    xt = x - .4 * q
    z4 = storey(S, rpoly(sym([(xt + 2.8 * q, 1.2 * q, 1.4), (xt + 1.4 * q, 2.6 * q, 1.4), (xt - 3.4 * q, 2.6 * q, .8)]), 1.0, 5), z3, 2.3, win=(1.1, .6, .62), win_x=xt + .4, seed=18, dress=(xt + .2 * q, xt - 2.8 * q, 2.6 * q), doors=(.5,))
    r = 2.0 * q
    fit.column(m, xt, z4, zt, r, 1.75 * q, rings=(.0, .97), sides=30)
    mid = (z4 + zt) / 2
    if zt - z4 > 3.4:
        fit.gallery(m, ring_plan(xt, r + 1.2, 28), mid, 1.02, screen=True, ribs=1.3)
        brackets_round(S, xt, mid, r * .96, r + 1.0, 8)
        lights(S, xt - .6, r + .75, mid, .5, 85, crew=False)
        for t in (35, 140):
            for hand in (PORT, STBD):
                a = math.radians(t * hand)
                man(Frame(m, (xt + math.cos(a) * (r + .6), math.sin(a) * (r + .6), mid), t * hand), "look")
    fit.gallery(m, _offset(rpoly(sym([(xt + 2.8 * q, 1.2 * q), (xt + 1.4 * q, 2.6 * q), (xt - 3.4 * q, 2.6 * q)]), 1.0, 4), .25), z4 + .03, 1.0, screen=False)
    dn = fit.director(y, "director.fore", xt, zt, 3.4 * q + (k > .9) * .9, r=1.9 * q, high=1.7, style="drum")
    d2 = fit.director(y, "director.fore.2", xt, zt + 2.12, 2.7 * q, r=1.55 * q, high=1.4, style="drum", parent=dn) if S.stack > 1 else dn
    if S.stack > 2:
        fit.director(y, "director.fore.3", xt, zt + 2.12 + 1.8, 1.9 * q, r=1.2 * q, high=1.2, style="drum", parent=d2, hoods=False)
    S.on(x)
    back_ladders(S, ((x - 6.6 * q, 1.0, z1, z2), (x - 5.6 * q, -1.0, z2, z3), (xt - 3.4 * q, 1.0, z3, z4), (xt - r + .06, .2, z4, zt)))
    mx = x - 7.6 * q
    head, ends = fit.mast(y, mx, z1, zt - z1 + 8.5, lean=.02, legs=leg_room(S, mx, 2.6 * q), spread=2.0 * q, yards=((.66, .24), (.84, .14)), r=.27 * q)
    flags(S, x - 7.6 * q, 3.6 * q, z1, ends)
    S.head = head


def bridge_plain(S, x, z, high, k):
    """A plain bridge, no navy's own: three storeys, windows round the uppermost, an open top with the director, a tripod."""
    m, y = S.m, S.y
    q = S.q or 1.0 + (k - .66) * .9
    P = lambda a, b, h: rpoly(sym([(x + a, h * .6), (x + a - h * .4, h), (x + b, h)]), .8, 4)
    zz = z
    n = max(2, int((high - 3.4) / 2.4))
    for i in range(n):
        a, b, h = (5.6 - .5 * i) * q, (-8.0 + .8 * i) * q, (4.4 - .35 * i) * q
        top = i == n - 1
        zz0 = zz
        zz = storey(S, P(a, b, h), zz, 2.4, dress=(x + a - h * .45 - .3, x + b + .6, h), doors=(.8,) if i == 0 else (.5,), seed=30 + i, win=(1.2, .64, .72) if top else None, win_x=x + a - h * .5, walk=(1.05, (120, 240), True) if i else None)
        if i:
            lookouts(S, ((x + 1.6 * q, h + .6, 70), (x - 1.4 * q, h + .6, 95)), zz0)
    fit.gallery(m, _offset(P(a, b, h), .35), zz + .02, 1.12, screen=True, open_=(150, 210))
    for hand in (PORT, STBD):
        man(Frame(m, (x + 3.2 * q, hand * 1.3, zz + .02), 15 * hand), "look")
        man(Frame(m, (x + .8 * q, hand * (h - .3), zz + .02), 80 * hand), "look")
    fit.compass(Frame(m, (x + a - .7, 0, zz + .02)), (0, 0, 0))
    lamps(S, x - 1.6 * q, h - .55, zz + .02, 90)
    fit.column(m, x - 2.4 * q, zz, zz + 2.4, 1.5 * q, 1.4 * q, rings=(.95,))
    fit.director(y, "director.fore", x - 2.4 * q, zz + 2.4, 2.7 * q, r=1.45 * q, high=1.6, style="drum")
    back_ladders(S, [(x + (-8.0 + .8 * i) * q, 1.4 if i % 2 else -1.4, z + 2.4 * i, z + 2.4 * i + 2.4) for i in range(n)])
    mx = x - 9.4 * q
    head, ends = fit.mast(y, mx, z, high + 12.0, lean=.03, legs=leg_room(S, mx, 3.6 * q), spread=2.5 * q, yards=((.60, .25), (.80, .16)), r=.31 * q, nest=.5)
    flags(S, x - 7.0 * q, 3.2 * q, z + 2.4, ends)
    S.head = head


# ---- what hangs about amidships --------------------------------------------------------------------------------------------
def derrick(S, foot, tip, topping, r=.16):
    """A long boom at a mast's foot with its topping lift, guys, its block hanging: for aircraft and boats."""
    m = S.m
    foot, tip, topping = Vector(foot), Vector(tip), Vector(topping)
    S.on(foot.x)
    d = tip - foot
    m.lathe(foot, d, [(0, r * .7), (d.length * .4, r), (d.length * .7, r * .9), (d.length, r * .55)], "upper", 10)
    m.lathe(foot - Z * .35, Z, [(0, r * 1.6), (.6, r * 1.6)], "steel", 10)
    for s in (-.09, .09):
        m.rod(tip + Y * s, topping + Y * s, .014, "rope", sides=3, caps=(False, False))
    m.rod(tip, tip - Z * 2.4, .013, "rope", sides=3, caps=(False, False))
    F = Frame(m, tip - Z * 2.6)
    F.box((0, 0, 0), (.16, .22, .42), "steel")
    F.pipe([(0, 0, -.2), (0, 0, -.42), (.12, 0, -.52), (.2, 0, -.4)], .03, "steel", 5)


def boom(S, x0, x1, drop=.9):
    """The boat boom stowed along her side."""
    for hand in (PORT, STBD):
        a, na = S.h.side(x0, S.h.deck_z(x0) - drop, hand)
        b, nb = S.h.side(x1, S.h.deck_z(x1) - drop, hand)
        S.on((x0 + x1) / 2)
        S.m.lathe(a + na * .3, (b + nb * .3) - (a + na * .3), [(0, .07), ((b - a).length * .5, .11), ((b - a).length, .06)], "upper", 8)
        for t in (.03, .5, .95):
            p = (a + na * .3).lerp(b + nb * .3, t)
            q, n = S.h.side(p.x, p.z, hand)
            S.m.rod(q - n * .05, p + n * .12, .05, "upper", sides=5)


def gangway(S, x, drop=.5, long=8.0):
    """An accommodation ladder hoisted flat along her side, under its little davit."""
    for hand in (PORT, STBD):
        S.on(x)
        z = S.h.deck_z(x) - drop
        a, n = S.h.side(x - long / 2, z, hand)
        b, _ = S.h.side(x + long / 2, z, hand)
        F = Frame(S.m, (0, 0, 0))
        o = n * .22
        for dz in (0, -.62):
            F.bar(a + o + Z * dz, b + o + Z * dz, .07, .1, "upper")
        for i in range(int(long / .5)):
            p = (a + o).lerp(b + o, (i + .5) / int(long / .5))
            F.bar(p, p - Z * .62, .05, .05, "upper", up=(1, 0, 0))
        for t in (.1, .9):
            p = a.lerp(b, t)
            F.bar(p - n * .05, p + n * .3, .1, .1, "upper")


def alley(S, x0, x1, y_wall, seed=0, every=5.2, skip=()):
    """What lies along the open deck between a house and the rail: lockers, reels, rolled hoses, ventilators, floats, men."""
    n = int((x0 - x1) / every)
    kinds = ("lock", "vent", "man", "reel", "raft", "bits", "man2", "box", "vent2")
    for i in range(n):
        x = lerp(x0, x1, (i + .5) / n)
        if any(a <= x <= b for a, b in skip):
            continue
        for hand in (PORT, STBD):
            w = kinds[(i * 2 + seed + (3 if hand > 0 else 0)) % len(kinds)]
            e = S.edge(x)
            yo = hand * (e - .85)
            yi = hand * (y_wall + .55)
            if abs(yo) < abs(yi) + .4:
                yo = hand * (e - .7)
            F = S.F(x, yo)
            if w == "lock":
                fit.locker(F, (0, 0, 0), (1.5, .55, .75))
            elif w == "vent":
                fit.mushroom(S.F(x, yi), (0, 0, 0), .3, .95)
                fit.mushroom(S.F(x + .9, yi), (0, 0, 0), .22, .7)
            elif w == "vent2":
                fit.cowl(S.F(x, yi), (0, 0, 0), .32, 1.7)
            elif w == "reel":
                fit.reel(F, (0, 0, 0), .42, .75)
            elif w == "raft":
                fit.raft(F, (0, 0, .05), 2.3, 1.1, .15, stack=2)
            elif w == "bits":
                fit.bitts(F, (0, 0, 0), .75)
            elif w == "box":
                F.box((0, 0, .3), (.9, .6, .6), "upper", top=(.9, .9))
                F.box((1.0, 0, .22), (.6, .55, .44), "ammo", top=(.94, .94))
            elif w == "man":
                man(S.F(x, hand * (e - .55), None, 90 * hand), "rail")
            else:
                man(S.F(x, yo, None, 170 if i % 2 else 10), "ease" if i % 3 else "haul")


def davit_boats(S, x, y, z, kinds=("motor", "motor"), long=8.4, high=4.0, out=1.7, lift=1.25, covers=(False, True)):
    for hand, kind, cov in zip((PORT, STBD), kinds, covers):
        F = Frame(S.on(x), (x, hand * y, z), 0 if hand > 0 else 180)
        fit.davits(F, (0, 0, 0), long, high, out, lift)
        G = F if hand > 0 else F.sub((0, out, lift), 180)
        fit.boat(G, (0, out, lift) if hand > 0 else (0, 0, 0), long, 2.3 if kind == "motor" else 2.1, 1.0, kind, cover=cov)


def deck_boats(S, spots, z):
    """Boats on their chocks: (x, y, length, kind, covered)."""
    for x, y, long, kind, cov in spots:
        fit.chocked(Frame(S.on(x), (0, 0, 0)), (x, y, z), long, long * .27, 1.05 if long < 10 else 1.25, kind, cov)


def row20(S, x0, n, y, z, bearing=80, pitch=2.35, floor=False, kind="20"):
    """A row of single light guns behind one long splinter shield, along each side."""
    m = S.m
    x1 = x0 - (n - 1) * pitch
    for hand in (PORT, STBD):
        S.on((x0 + x1) / 2)
        plan = [(x0 + 1.25, hand * (y - 1.25)), (x0 + 1.25, hand * (y + .7)), (x0 + .7, hand * (y + 1.2)), (x1 - .7, hand * (y + 1.2)), (x1 - 1.25, hand * (y + .7)), (x1 - 1.25, hand * (y - 1.25))]
        if floor:
            m.prism(plan, z - .14, z + .02, "upper", top_paint="deck", bottom=True)
            F = Frame(m, (0, 0, 0))
            for k in range(n + 1):
                xx = lerp(x0 + .9, x1 - .9, k / n)
                F.bar((xx, hand * S.h1, z - 1.1), (xx, hand * (y + 1.0), z - .12), .08, .1, "upper")
        P = []
        for a, b in zip(plan, plan[1:]):
            c = max(1, int(math.dist(a, b) / 1.6))
            P += [Vector((lerp(a[0], b[0], i / c), lerp(a[1], b[1], i / c), z + .02)) for i in range(c)]
        P.append(Vector((*plan[-1], z + .02)))
        fit.bulwark(m, P, 1.08, centre=((x0 + x1) / 2, hand * (y - 1.6), z), ribs=1.3)
        for k in range(n):
            light(S, kind, x0 - k * pitch, hand * y, z + .02, hand * (bearing - (k % 2) * 8))
    return [((x0 + x1) / 2 - s * (n - 1) * pitch / 2, hand * (y + .4), 2.3) for s in (-1, 0, 1) for hand in (PORT, STBD)]


def cross_catapult(S, x, z, plane, long=18.0, cranes=None, turn=90.0):
    """The catapult athwart her in the well between the funnels, the machine on it, the cranes that lift it aboard."""
    fit.catapult(S.y, x, 0.0, z, long, turn, plane, men=False)
    m = S.m
    S.on(x)
    man(Frame(m, (x + 3.4, -3.6, z), 120), "point")
    man(Frame(m, (x - 3.2, 3.8, z), -40), "ease")
    man(Frame(m, (x - 3.0, -4.6, z), 60), "haul")
    if cranes:
        cx, cy, high, reach, yaw = cranes
        for hand in (PORT, STBD):
            fit.crane(Frame(S.on(cx), (0, 0, 0)), (cx, hand * cy, z), high, reach, yaw * hand, 30)


def after_catapults(S, x, tail_plane, long=17.0, both=True):
    """The catapults on her quarterdeck and the crane at her stern."""
    e = S.edge(x) * .55
    for hand in ((PORT, STBD) if both else (PORT,)):
        fit.catapult(S.y, x, hand * e if both else 0.0, S.D(x, e), long, 180.0 - hand * 12.0, tail_plane if hand == PORT else None)
    xc = -S.h.L * .474
    fit.crane(S.F(xc, 0), (0, 0, 0), 8.0, 9.5, 28, 34)


def after_control(S, x, z, high, k, arm, tall=2.35, seed=60, half=4.2):
    """The after control station: a house of two storeys, the upper one with a look-out band and a gallery; the director."""
    m, y = S.m, S.y
    h = half * k
    p1 = rpoly(sym([(x + 5.0 * k, h * .8), (x + 3.8 * k, h), (x - 3.0 * k, h), (x - 4.4 * k, h * .6)]), .9 * k + .2, 4)
    lo = min(tall, high * .6)
    z1 = storey(S, p1, z, lo, dress=(x + 3.4 * k, x - 2.6 * k, h), doors=(.3,), seed=seed)
    r = max(1.6, arm * .42)
    fit.column(m, x, z1, z + high, r * 1.12, r, rings=(.0, .96))
    e = [(x + math.cos(t) * (r + 1.05), math.sin(t) * (r + 1.05)) for t in [2 * math.pi * i / 24 for i in range(24)]]
    if high - lo > 2.2:
        zg = z + high - 1.35
        fit.gallery(m, e, zg, 1.0, screen=True, ribs=1.4)
        F = Frame(m, (x, 0, 0))
        for i in range(6):
            t = math.radians(60 * i + 30)
            F.bar((math.cos(t) * r, math.sin(t) * r, zg - 1.0), (math.cos(t) * (r + .9), math.sin(t) * (r + .9), zg - .12), .07, .09, "upper")
        for hand in (PORT, STBD):
            man(Frame(m, (x - .7, hand * (r + .5), zg), 140 * hand), "look")
        fit.ladder(Frame(m, (x + r, 0, z1), 0), (0, 0, 0), zg - z1 + .1, .4)
    edge_rail(S, p1, z1)
    for hand in (PORT, STBD):
        man(Frame(m, (x + 3.6 * k, hand * h * .55, z1), 30 * hand), "stand")
    fit.director(y, "director.aft", x, z + high, arm, bearing=180.0, r=r * .92, high=1.6 if arm < 3.5 else 2.0)
    return z1


# =========================================================================================================================
# The ship round them
# =========================================================================================================================
def spec_of(kind, tag):
    """The layout of the plain model, as ships.py hands it to its own builder."""
    import ships
    keep = ships.capital
    ships.capital = lambda **c: c
    try:
        return getattr(ships, kind)(tag)
    finally:
        ships.capital = keep


def capital(kind, tag, L):
    """A cruiser or a battleship. `L` is what is her own: colours, bridge, light guns, boats, where the deck lies open for
    aircraft."""
    c = spec_of(kind, tag)
    bb = c["cls"] == "battleship"
    k, half = c.get("k", 1.0), c["hull"]["B"] / 2
    houses, aft_high = c.get("houses", (2.9, 2.8)), c.get("aft_high", 5.5)
    fun = c["funnels"]
    fh, fl, fw, flean = c["funnel"]
    bx = (fun[0] + fun[-1]) * .5 - 2.0 if len(fun) > 1 else fun[0] - fl * .9
    S = Ship(c["name"], c["title"], c["cls"], tag, dict(c["hull"], rows=(1.8, 2.8, 3.8), upper=4), break_x=bx, colours=L.get("colours"), deck=L.get("deck", "planks"), line=L.get("line"), two_tone=L.get("two_tone", False), frames=int(max(120, min(170, c["hull"]["L"] * .7))))
    m, y = S.m, S.y
    S.c, S.k, S.bb, S.style = c, k, bb, L["style"]
    S.q, S.stack = L.get("q"), L.get("stack", 1)
    Z0 = y.deck(0.0)
    Z1 = Z0 + houses[0]
    Z2 = Z1 + houses[1]
    A = Z1 - .42                                             # (the shelter deck: the secondary guns' pivots lie just over it)
    S.Z0, S.A, S.Z2 = Z0, A, Z2
    size, lng, bore = c["gun_size"], c["gun_long"], c["bore"]
    # ---- the big guns
    fore, after = [g for g in c["guns"] if g[0] > 0], [g for g in c["guns"] if g[0] <= 0]
    lf, la = ("A", "B", "C", "D"), ("X", "Y", "Z")
    import ships
    lf, la = ships.LETTERS_FORE, ships.LETTERS_AFT
    names = [lf[i] for i in range(len(fore))] + ([la[i] for i in range(len(after))] if len(after) > 1 else ["Y"] * len(after))
    for (gx, up, barrels), letter in zip(fore + after, names):
        rz = size * .34 if up else 0.0
        tops = L.get("top_guns") if up else None
        def crown(F, at, tops=tops, up_x=gx, tn=f"turret.{letter}"):
            kind_, r = tops
            p = F.p(at)
            fit.tub(m, tuple(p), r, 1.0, 22, floor="roof", open_to=180 if up_x > 0 else 0, gap=40)
            light_on(S, kind_, p, 0 if up_x > 0 else 180, r, tn)
        rest = L.get("rest_at", {}).get(letter, 0.0 if gx > 0 else 180.0)
        under = not up and any(g[1] and (g[0] > 0) == (gx > 0) and abs(g[0]) < abs(gx) for g in c["guns"])
        fit.heavy_turret(y, f"turret.{letter}", gx, y.deck(gx), size, barrels, lng, bore, rz, rest, L["style"], limits=(-145 + rest, 145 + rest) if gx > 0 else (-145, 145), rate=5.0 if bb else 7.0, top_gun=crown if tops else None, floats=L.get("floats", True), rails=not under)
        y.fire_points.append((gx, 0.0, y.deck(gx) + rz + size * .4))
    front = min(g[0] for g in fore) - size * .98
    back = (max(g[0] for g in after) + size * .98) if after else -S.h.L * .3
    S.front, S.back = front, back
    h1, h2 = half * .66, half * .46
    S.h1, S.h2 = h1, h2
    # ---- where the smaller turrets stand
    ns = c["side_turrets"]
    secs = []
    for i in range(ns):
        sx = lerp(front - 9.0 * k, back + 9.0 * k, i / (ns - 1) if ns > 1 else .5)
        ahead = sx > (front + back) * .5
        up = (i % 2 == (0 if ahead else 1)) and ns >= 4
        secs.append((sx, half * (.6 if up else .7), up, ahead, i + 1))
    ss = c.get("sec_size", 5.0)
    S.inner = min([sy - ss * .5 for sx, sy, up, *_ in secs if up and abs(sx - L.get("bridge_at", c["tower_at"])) < 9 * k + ss] or [99.0])     # (how wide the bridge may be between the upper guns)
    # ---- the shelter deck, open at the sides where the torpedo tubes swing
    tx = (front + back) * .5 - 14.0 * k
    ty = max(h1 - 1.0, half - 5.2)
    tubes = c.get("tubes", 0)
    bay = 4.7
    nose = L.get("nose", 5.0 * k)
    p1 = rpoly(sym([(front, h1 * .42), (front - nose, h1), (back + nose * .8, h1), (back, h1 * .5)]), 1.6 * k + .4, 5)
    if tubes:
        f1 = [q for q in cut(p1, tx + bay)]
        a1 = [q for q in cut(p1, tx - bay, False)]
        deckhouse(S, f1, Z0, A - Z0, ground=True)
        deckhouse(S, a1, Z0, A - Z0, ground=True)
        core = L.get("tube_core", 2.0)                          # (half the breadth of the house between the two banks: their breeches come within it on a narrow ship)
        deckhouse(S, rr(tx + bay + .1, tx - bay - .1, -core, core, 0), Z0, A - Z0 - .1, ground=True, lip=0)
        S.on(tx)
        m.prism(rr(tx + bay, tx - bay, -h1, h1, 0), A - .16, A, "upper", top_paint="deck", bottom=True)
        F0 = Frame(m, (0, 0, 0))
        for hand in (PORT, STBD):
            F0.bar((tx + bay, hand * (h1 - .1), A - .26), (tx - bay, hand * (h1 - .1), A - .26), .2, .3, "upper")
            for yy in (h1 * .45, h1 * .75):
                F0.bar((tx + bay, hand * yy, A - .22), (tx - bay, hand * yy, A - .22), .12, .16, "upper")
        for hand, side in HANDS:
            fit.tube_bank(y, f"tubes.{side}", tx, Z0 + .1, tubes, 7.0, .30, .70, L.get("tube_lift", .9), L.get("tube_style", L["style"]), rest=90.0 * -hand, y=hand * ty, limits=(-50, 50), crew=L.get("tube_crew", True), shield=min(.95, A - Z0 - .72 - L.get("tube_lift", .9) - .30))
    else:
        deckhouse(S, p1, Z0, A - Z0, ground=True)
    skip = [(sx + ss * .55, sx - ss * .55) for sx, *_ in secs] + ([(tx + bay, tx - bay)] if tubes else [])
    sides(S, front - nose - .8, back + nose * .8 + .8, h1, Z0, A - Z0, 5, skip, (.25, .7), ground=True)
    # ---- the second storey, open where the aircraft are
    f2 = L.get("fore2", front - 3.0 * k)
    p2 = rpoly(sym([(f2, h2 * .55), (f2 - 3.0 * k, h2), (L.get("aft2", back + 7.0 * k) + 2.2 * k, h2), (L.get("aft2", back + 7.0 * k), h2 * .7)]), 1.4 * k + .3, 5)
    parts2 = [p2]
    for w0, w1 in L.get("wells", ()):
        w0, w1 = max(w0, w1), min(w0, w1)
        parts2 = [q for p in parts2 for q in ((cut(p, w0), cut(p, w1, False)) if min(v[0] for v in p) < w1 < w0 < max(v[0] for v in p) else (p,))]
    for p in parts2:
        deckhouse(S, p, A, Z2 - A)
        x0, x1 = max(v[0] for v in p), min(v[0] for v in p)
        close = [(sx + ss * .6, sx - ss * .6) for sx, sy, *_ in secs if sy - ss * .5 < h2 + .9]      # (nothing hung or railed where a gun house stands against it)
        sides(S, min(x0, front - 6.0 * k) - .6, max(x1, back + 8.6 * k) + .6, h2, A, Z2 - A, 31, list(L.get("skip2", ())) + close, (.2, .75))
        edge_rail(S, p, Z2, gaps=list(L.get("gaps2", ())) + [(sx, hand * sy, ss * .72) for sx, sy, up, *_ in secs if up for hand in (PORT, STBD)], boxes=[(tower_x - 9.8, tower_x + 9, -h2 - 1, h2 + 1) for tower_x in (c["tower_at"],)])
    S.parts2, S.p1 = parts2, p1
    # ---- the bridge
    L["bridge"](S, L.get("bridge_at", c["tower_at"]), Z2, L.get("bridge_high", c["tower_high"]), k)
    # ---- the funnels on their casings
    for i, fx in enumerate(fun):
        o = L.get("funnel", {}).get(i, {})
        a, b, w, le = o.get("size", (fh, fl, fw, flean))
        S.on(fx)
        zf = Z2
        if any(w1 < fx < w0 for w0, w1 in L.get("wells", ())):
            zf = A
        q = rpoly(sym([(fx + b * .62, w * .5), (fx + b * .5, w * .75), (fx - b * .5, w * .75), (fx - b * .62, w * .5)]), .8 * k + .2, 4)
        fit.house(m, 0, 0, 0, zf, Z2 + 1.6 - zf, plan=q)
        for hand in (PORT, STBD):
            fit.dress(m, fx + b * .42, fx - b * .42, hand * w * .75, zf + .05, Z2 + 1.55 - zf, hand, 70 + i, doors=(), scuttles=False)
            fit.mushroom(Frame(m, (fx - b * .56, hand * w * .3, Z2 + 1.6)), (0, 0, 0), .24, .6)
        fit.funnel(y, fx, Z2 + 1.6, a, b, w, le, o.get("cap", .12), L.get("funnel_style", L["style"]), n=44, platform=o.get("platform", .5))
    # ---- the after control, the mainmast
    aft_x = back + 9.0 * k
    S.aft_x = aft_x
    after_control(S, aft_x, Z2, aft_high, k, 4.0 if bb else 3.0)
    mx = aft_x + 9.0 * k
    tri = c.get("mainmast") == "tripod"
    S.on(mx)
    zm = L.get("mast_z", Z2)
    mh = c["tower_high"] * (1.0 if tri else .95) + L.get("mast_more", 0.0) + Z2 - zm
    main, ends = fit.mast(y, mx, zm, mh, lean=.05, legs=(-3.2 * k - .8) if tri else 0.0, spread=2.2 * k + .4, yards=((.70, .16),), r=.30 * (k * .5 + .5), gaff=(.52, 2.8))
    S.main = main
    m.socket("ensign", (main.x - 2.0, 0, main.z - c["tower_high"] * .25), (-1, 0, 0), y.half(mx), "the battle ensign flies from the mainmast's gaff")
    # ---- the smaller turrets, each on its round pillar from the deck
    spots = [(sx, hand * sy, ss * .72) for sx, sy, *_ in secs for hand in (PORT, STBD)]
    for sx, sy, up, ahead, i in secs:
        zs = Z1 + (2.6 if up else 0.0) - .4
        for hand in (PORT, STBD):
            pillar(S, sx, hand * sy, S.D(sx, sy), zs, ss * .49, 1.0, door_to=None)
            if up:
                pillar(S, sx, hand * sy, A, zs, ss * .49, 1.0, door_to=90 * hand)
            fit.house_twin_dp(y, f"sec.{'P' if hand == PORT else 'S'}{i}", sx, zs, ss, 0.0, hand * sy, 0.0 if ahead else 180.0, (-150, 30) if (hand == PORT) == ahead else (-30, 150), (-5, 80), 8.0,
                              c.get("sec_bore", .1), c.get("sec_long", 5.6), L.get("sec_style", L["style"]), open_=L.get("sec_open", False), crew=5 if L.get("sec_open", False) else 0)
    # ---- the light guns
    for g in L.get("aa", ()):
        kind_, gx, gy, lev, brg = g[:5]
        o = g[5] if len(g) > 5 else {}
        z = {"A": A, "2": Z2}.get(lev, None)
        edge = {"A": h1, "2": h2}.get(lev)
        if z is None:                                       # on the open deck
            z = S.D(gx, gy)
            if o.get("bare"):
                for hand in (PORT, STBD):
                    light(S, kind_, gx, hand * gy, z, hand * brg)
                continue
        aa(S, kind_, gx, gy, z, brg, edge, up=o.get("up", 0.0), foot=(S.D(gx, gy) if lev == "A" else A) if o.get("pillar") else None)
        if lev == "A":
            spots += [(gx, hand * gy, ROOM[kind_] + .25) for hand in (PORT, STBD)]
    L["more"](S, spots)
    reach = ss * .3 + c.get("sec_long", 5.6)                 # (no rail where a level gun would lie on it)
    under = [(sx - .1, sx + reach + .4, hand * sy - 1.5, hand * sy + 1.5) if ahead else (sx - reach - .4, sx + .1, hand * sy - 1.5, hand * sy + 1.5) for sx, sy, up, ahead, _ in secs if not up for hand in (PORT, STBD)]
    edge_rail(S, p1, A, gaps=spots, boxes=list(L.get("boxes1", ())) + under)
    # ---- forecastle, quarterdeck, sides
    ends_of_ship(S, L)
    S.screws(c.get("screws", 4), 3 if tag in ("JAP", "UK", "GER") else 4, 2.4 if bb else 2.0)
    for fx in fun:
        y.fire_points.append((fx + 8.0, 0.0, Z2 + 1.0))
    y.fire_points.append((c["tower_at"] - 4.0, 0.0, Z2 + 3.0))
    y.fire_points.append((aft_x - 6.0, 0.0, Z2))
    return S.done(L.get("rusty", .95))


def light_on(S, kind, p, bearing, r, part):
    """A light mounting standing on a turret's roof, in the turret's own part."""
    S.y.half = lambda x: part
    S.y.on = lambda x: S.m                                   # (every fitting asks the yard which half it is in: here it is the turret)
    try:
        light(S, kind, p.x, p.y, p.z + .03, bearing, r)
    finally:
        del S.y.on, S.y.half


def ends_of_ship(S, L):
    """Her forecastle and quarterdeck: anchors, cables, breakwater, hatches, ventilators, bitts, reels, hands at work; the
    rails, scuttles, cable and booms along her sides."""
    h, m, k, bb = S.h, S.m, S.k, S.bb
    LL = h.L
    a = max(g[0] for g in S.c["guns"]) + S.c["gun_size"] * 1.05
    z = min(g[0] for g in S.c["guns"]) - S.c["gun_size"] * 1.05
    q = .95 if bb else .72
    tip = max(g[0] for g in S.c["guns"]) + S.c["gun_size"] * .3 + S.c["gun_long"] * 1.22
    xh, xc = LL * .452, min(max(LL * .39, a + 6.5 * k + 2, tip + 1.4), LL * .452 - 1.7)
    S.ground_tackle(xh, xc, 2.3 if bb else 1.7, q, 2.4 if bb else 2.0, .42 if bb else .32)
    if bb and S.c["hull"].get("sheer", 0) > 0:
        pass
    bw = a + 2.2
    g0 = max(S.c["guns"])[0]
    size = S.c["gun_size"]
    room = S.y.deck(g0) + .45 + .15 * size + (bw - g0 - .3 * size) * .052 - S.c["bore"] - .2 - S.D(bw)    # (under her level guns)
    fit.breakwater(m, h, bw, h.half_at(bw) * .82, max(.35, min(1.15 if bb else .95, room)), 2.6 if bb else 2.0, S.D)
    for hand in (PORT, STBD):
        fit.reel(S.F(lerp(a, xc, .30), hand * h.half_at(lerp(a, xc, .3)) * .72), (0, 0, 0), .5, .9)
        fit.mushroom(S.F(lerp(a, xc, .55), hand * max(h.half_at(lerp(a, xc, .55)) * .4, 2.1)), (0, 0, 0), .32, .8)
        fit.mushroom(S.F(xc - 1.9, hand * h.half_at(xc) * .62), (0, 0, 0), .28, .75)
        fit.mushroom(S.F(xh + 2.6, hand * .8), (0, 0, 0), .24, .65)
        man(S.F(xc - 1.1, hand * 1.4, None, -30 * hand), "haul")
        man(S.F(lerp(a, xc, .75), hand * h.half_at(xc) * .7, None, 80 * hand), "ease")
        man(S.F(xh - 1.5, hand * (h.half_at(xh) - .6), None, 80 * hand), "rail")
    fit.hatch(S.F(lerp(a, xc, .62) + .4, 0), (0, 0, 0), 1.3, 1.2, .5)
    fit.hatch(S.F(xc + 1.7, 0), (0, 0, 0), 1.0, .9, .42)
    bt = [LL * .435, LL * .30, -LL * .30, -LL * .445]
    S.bitts([x for x in bt if not any(abs(x - s[0]) < 3 for s in L.get("clear", ()))], .95 if bb else .8, 1.1)
    # the quarterdeck
    if L.get("quarter", True) and z > -LL * .42:
        for hand in (PORT, STBD):
            x = lerp(z, -LL * .47, .32)
            fit.reel(S.F(x, hand * h.half_at(x) * .62), (0, 0, 0), .5, .9)
            fit.mushroom(S.F(x + 1.8, hand * h.half_at(x) * .35), (0, 0, 0), .34, .85)
            x = lerp(z, -LL * .47, .62)
            fit.mushroom(S.F(x, hand * h.half_at(x) * .45), (0, 0, 0), .28, .7)
            man(S.F(x + 1.5, hand * h.half_at(x) * .72, None, 100 * hand), "ease")
            man(S.F(x - 2.2, hand * h.half_at(x - 2.2) * .5, None, 200 * hand), "haul")
            man(S.F(lerp(z, -LL * .47, .12), hand * h.half_at(z) * .8, None, 90 * hand), "rail")
            fit.dress  # noqa: B018  (nothing hangs aft)
        fit.hatch(S.F(lerp(z, -LL * .47, .2), 1.6), (0, 0, 0), 1.6, 1.2, .5)
        fit.hatch(S.F(lerp(z, -LL * .47, .5), -1.4), (0, 0, 0), 1.3, 1.1, .5, open_=True)
        fit.capstan(S.F(lerp(z, -LL * .47, .72), 0), (0, 0, 0), .5, .95)
    S.deck_rails(-LL * .488, LL * .478, every=2.2)
    belt = (S.back - 6, S.front + 6) if S.c.get("belt", True) else None
    none = tuple(L.get("no_scuttles", ()))                   # (where guns stand in her side)
    D = S.c["hull"]["D"]
    S.scuttles(-LL * .43, LL * .43, 1.3, 2.6, .17, low=2.2, skip=none)
    S.scuttles(-LL * .40 + 1.2, LL * .42, 3.5, 2.6, .17, low=2.4, skip=((belt,) if belt else ()) + none)
    if D + S.c["hull"].get("sheer", 0) > 9:
        S.scuttles(LL * .2, LL * .42, 5.7, 2.6, .17, low=2.8)
    if L.get("cable", True):
        S.cable(-LL * .47, LL * .44, .62, .07)
    boom(S, LL * .16, LL * .16 - (15 if bb else 11), .5)
    gangway(S, -LL * .19, .45, 9.0 if bb else 7.5)
    ens, jack = S.staffs(4.6 if not bb else 5.6, ensign=False)
    top, main = S.head, S.main
    S.wires([(top - Z * .3, jack - Z * .1, 0), (top - Z * .6 + Y * .15, main - Z * .3 + Y * .35, 1.0), (top - Z * .6 - Y * .15, main - Z * .3 - Y * .35, 1.0),
             (top - Z * 1.4 + Y * .1, main - Z * 1.3 + Y * .2, 1.1), (main - Z * .2, ens + Z * 4.0, .8)], .02)


# =========================================================================================================================
# Japan's heavy cruiser
# =========================================================================================================================
def cruiser_jap():
    """Five houses of two guns, three of them forward; a great stepped bridge; two raked funnels; torpedo tubes in bays under
    the shelter deck; an open deck for seaplanes abaft the funnels with a catapult to each side; brown linoleum, dark grey."""
    def more(S, spots):
        m, A, Z2 = S.m, S.A, S.Z2
        # boats at davits abreast the forefunnel
        for bx_, kinds, lng_ in ((21.0, ("motor", "motor"), 8.6), (11.0, ("whaler", "whaler"), 8.2)):
            davit_boats(S, bx_, 6.35, A, kinds, lng_)
        # the lights' tower between the funnels, two more abreast the second
        fs.light_tower(S, 3.6, Z2, 5.6, .72, two=True, base=1.5)
        # the aircraft deck: rails let into it, trolleys, a turntable; catapults on their pillars at her sides
        for hand in (PORT, STBD):
            pillar(S, -22.0, hand * 7.7, S.D(-22, 7.7), A + .02, 1.75)
            fit.catapult(S.y, -22.0, hand * 7.7, A + .02, 17.0, 0.0, dict(span=11.0, biplane=True, red=True, paint="plane") if hand == PORT else None, men=False)
            spots.append((-22.0, hand * 6.83, 9.2))
            man(Frame(m, (-14.6, hand * 5.6, A), 150 * hand), "point")
            man(Frame(m, (-27.6, hand * 5.2, A), 20 * hand), "ease")
        F = Frame(S.on(-20), (0, 0, A))
        for yy in (-.5, .5):
            F.bar((-12.2, yy - 1.2, .05), (-29, yy - 1.2, .05), .07, .08, "steel")
        F.bar((-15.4, -6.2, .05), (-15.4, 6.0, .05), .08, .08, "steel")
        F.bar((-16.4, -6.2, .05), (-16.4, 6.0, .05), .08, .08, "steel")
        F.lathe((-15.9, -1.2, 0), (0, 0, 1), [(0, 1.5), (.07, 1.45)], "steel", 26)
        for xx in (-15.4, -18.4):
            F.box((xx, -1.2, .37), (.5, 3.2, .56), "steel")
        fit.seaplane(Frame(m, (-17.4, -1.2, A + .42)), (0, 0, 0), 11.0, False, True, "plane", red=True)
        derrick(S, (-30.2, 0, Z2 + 1.1), (-15.5, 3.6, Z2 + 8.0), S.main - Z * 4.0, .19)
        # floats and boxes on the second storey's roof by the after control
        for hand in (PORT, STBD):
            fit.raft(Frame(m, (-9.6, hand * 4.0, Z2)), (0, 0, 0), 2.2, 1.0, .14, stack=2)
            fit.locker(Frame(m, (6.2, hand * 4.15, Z2)), (0, 0, 0), (1.4, .5, .7))
            man(Frame(m, (15.6, hand * 3.7, Z2), 90 * hand), "stand")
        alley(S, 41.0, -4.0, S.h1, 2, 4.6, skip=((33.5, 40.0), (-3, 3)))
        alley(S, -15.0, -41.0, S.h1, 5, 4.4, skip=((-40, -33.5),))
        for hand in (PORT, STBD):
            fit.paravane(S.F(-68.5, hand * 4.2), (0, 0, 0)) if hasattr(fit, "paravane") else None
    # (her third turret stands behind the second's pillar with guns longer than the room between, as in the plain model: `rest_at={"C": -32.0}`
    # would lay her off the starboard bow, clear of it, but moves her guns' own pivots, which the battle holds to)
    L = dict(style="JP", deck="lino", bridge=bridge_jp, more=more, floats=True, sec_open=True, tube_lift=.66, wells=((-11.6, -29.4),), aft2=-40.2, funnel={1: dict(size=(8.8, 5.4, 3.7, .2), cap=.13)},
             colours={"hull": "5A6064", "upper": "5C6266", "deck": "4F5457", "roof": "4A5053", "door": "4E5458", "boat": "7C8285", "bag": "A8A290", "lino": "5F4437", "canvas": "A19A82", "plane": "4C5F50"},
             aa=[("jp3", 28.6, 6.6, "A", 72), ("jp3", 15.9, 6.3, "2", 80, dict(up=.0)), ("jp3", 4.6, 6.3, "2", 88), ("jp3", -7.6, 6.2, "2", 96), ("jp2", -41.0, 3.4, "2", 160, dict()) if False else ("jp2", -32.4, 5.2, "2", 120),
                 ("jp1", 79.0, 2.9, "D", 50, dict(bare=True)), ("jp1", -74.0, 4.6, "D", 130, dict(bare=True)), ("jp1", -79.5, 3.8, "D", 140, dict(bare=True)), ("jp2", 33.0, 5.6, "2", 60)],
             boxes1=((-31, -13, 5.5, 8), (-31, -13, -8, -5.5)))
    return capital("cruiser", "JAP", L)



def cruiser_usa():
    """Three houses of three guns; an enclosed bridge and a tall smooth tower with the box director on it; two capped funnels
    well apart and the aircraft between them; fours of 40 mm and rows of 20 mm; two blues with a level line between."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        cross_catapult(S, 2.0, A, dict(span=11.0, paint="plane"), 18.0, (-3.0, 5.7, 7.4, 8.6, 24))
        davit_boats(S, -9.2, 5.6, A, ("whaler", "whaler"), 7.9)
        deck_boats(S, ((-20.5, 2.35, 9.0, "motor", False), (-20.5, -2.35, 9.0, "motor", True), (-28.6, 0.0, 8.0, "whaler", True)), Z2)
        spots += row20(S, 19.6, 3, S.h1 + .55, A, 80, floor=True)
        for x0, n in ((39.6, 2), (-66.0, 2)):
            row20(S, x0, n, S.edge(x0 - 1.2) - 1.75, S.D(x0 - 1.2, S.edge(x0) - 1.7), 70 if x0 > 0 else 105)
        for hand in (PORT, STBD):
            fit.raft(Frame(S.on(-12.6), (-12.7, hand * 3.7, Z2)), (0, 0, 0), 2.3, 1.1, .15, stack=3)
            fit.raft(Frame(S.on(17.0), (16.6, hand * 3.6, Z2)), (0, 0, 0), 2.3, 1.1, .15, stack=2)
            man(Frame(S.m, (-14.6, hand * 4.0, Z2), 90 * hand), "stand")
            man(Frame(S.m, (6.9, hand * 3.9, A), 30 * hand), "ease")
        alley(S, 33.5, -44.0, S.h1, 1, 4.7, skip=((28, 33), (4.4, 9.2), (-19.2, -14.4), (-43, -38), (-28.5, -21.5), (17, 23)))
    L = dict(style="US", bridge=bridge_us, more=more, line=6.58, two_tone=True, wells=((7.9, -3.9),), top_guns=("20x2", 1.95),
             colours={"hull": "3E4A5C", "upper": "7E878F", "deck": "3B4757", "planks": "455262", "roof": "4A5561", "door": "6C757D", "boat": "7E878F", "bag": "7E878F", "plane": "4F6276"},
             aa=[("bof4", -25.0, 7.3, "A", 100, dict(pillar=True)), ("bof4", 24.4, 7.3, "A", 75, dict(pillar=True)), ("bof4", -32.6, 7.2, "A", 105, dict(up=1.25))])
    return capital("cruiser", "USA", L)


def cruiser_ger():
    """Four houses of two guns; the round conning tower, broad bridge wings and a tower mast; one great funnel with a slanted
    cap; aircraft abaft it; torpedo tubes in bays under the shelter deck; twins of 3.7 cm and fours of 2 cm."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        cross_catapult(S, -6.0, A, dict(span=11.0, paint="plane"), 18.0, (-13.2, 6.0, 7.6, 9.0, 24))
        davit_boats(S, 12.6, 6.0, A, ("motor", "whaler"), 8.6)
        deck_boats(S, ((-18.4, 2.6, 9.6, "motor", False), (-18.4, -2.6, 9.6, "motor", True), (-27.4, 0.0, 8.0, "whaler", True)), Z2)
        lights(S, 13.2, 4.4, Z2 + 1.9, .62, 80, foot=Z2)
        for hand in (PORT, STBD):
            fit.raft(Frame(S.on(-23.8), (-23.9, hand * 4.0, Z2)), (0, 0, 0), 2.3, 1.1, .15, stack=2)
            fit.cowl(Frame(S.on(-14.5), (-14.6, hand * 1.3, Z2)), (0, 0, 0), .42, 1.9)
            man(Frame(S.m, (16.2, hand * 4.0, Z2), 90 * hand), "stand")
        alley(S, 44.0, -3.0, S.h1, 3, 4.6, skip=((38.4, 43.6), (-1.6, 3.6)))
        alley(S, -14.0, -43.0, S.h1, 6, 4.4, skip=((-41.6, -36.4),))
    L = dict(style="GER", bridge=bridge_ger, more=more, sec_open=True, wells=((-.1, -12.2),), tube_lift=.62, tube_crew=False, top_guns=("g20", 1.5), funnel={0: dict(cap=.14)},
             colours={"hull": "6A7278", "upper": "969DA0", "deck": "484E52", "planks": "978A74", "roof": "747B7F", "door": "7E8589", "boat": "969DA0", "bag": "50565A", "plane": "5A6A62"},
             aa=[("g37", 25.8, 7.3, "A", 72), ("g37", 19.6, 7.3, "A", 85, dict(up=1.1)), ("g37", 6.6, 7.3, "A", 92), ("g37", -19.0, 7.3, "A", 95), ("g37", -27.6, 7.3, "A", 105, dict(up=1.1)), ("g20", -32.8, 4.6, "2", 115), ("g1", 86.0, 2.3, "D", 40, dict(bare=True)), ("g1", -78.0, 4.4, "D", 140, dict(bare=True))])
    return capital("cruiser", "GER", L)


def cruiser_uk():
    """The high-sided British cruiser: four houses of two guns, three tall raked funnels, a square bridge with its open
    compass platform, a tripod, the aircraft abaft the funnels, eight-barrelled pom-poms, torpedo tubes under the deck."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        cross_catapult(S, -19.4, A, dict(span=11.0, biplane=True, paint="plane"), 18.0, (-13.4, 5.6, 7.6, 9.0, 156))
        davit_boats(S, 21.4, 5.6, A, ("motor", "motor"), 8.6)
        davit_boats(S, 1.6, 5.6, A, ("whaler", "whaler"), 7.9)
        deck_boats(S, ((-29.6, 2.5, 8.6, "motor", True), (-29.6, -2.5, 8.6, "motor", False)), Z2)
        lights(S, -2.0, 4.1, Z2 + 2.6, .56, 85, foot=Z2)
        for hand in (PORT, STBD):
            fit.raft(Frame(S.on(10.0), (10.2, hand * 3.7, Z2)), (0, 0, 0), 2.3, 1.1, .15, stack=3)
            fit.cowl(Frame(S.on(20.5), (21.2, hand * 1.3, Z2)), (0, 0, 0), .42, 2.0)
            fit.cowl(Frame(S.on(10.0), (10.6, hand * 1.0, Z2)), (0, 0, 0), .4, 1.8)
            fit.cowl(Frame(S.on(-1.8), (-1.6, hand * 1.0, Z2)), (0, 0, 0), .4, 1.8)
            man(Frame(S.m, (12.4, hand * 4.0, Z2), 90 * hand), "stand")
            man(Frame(S.m, (-24.6, hand * 5.0, A), 150 * hand), "ease")
        alley(S, 39.0, -5.0, S.h1, 4, 4.7, skip=((33.4, 38.6),))
        alley(S, -16.0, -43.0, S.h1, 0, 4.5, skip=((-41.6, -36.4),))
    L = dict(style="UK", bridge=bridge_uk, more=more, wells=((-13.2, -25.4),), top_guns=("20x2", 1.95), tube_lift=.62, tube_crew=False,
             colours={"hull": "6E777E", "upper": "8C959B", "deck": "4B5257", "planks": "92866F", "roof": "5F686E", "door": "7A8389", "boat": "8C959B", "bag": "3C4043", "plane": "66727A"},
             aa=[("pom8", 11.4, 7.1, "A", 82, dict(pillar=True)), ("20", 28.4, 7.0, "A", 70), ("20", 16.4, 7.0, "A", 88, dict(up=.0)), ("20", -28.6, 7.0, "A", 100), ("20", -31.8, 7.0, "A", 110), ("20", -70.0, 5.6, "D", 120, dict(bare=True)), ("20", -34.6, 4.3, "2", 120)])
    return capital("cruiser", "UK", L)


def cruiser_ita():
    """Four houses of two guns, a round bridge of stacked drums, two funnels far apart with the aircraft between them, pale
    grey with the red and white stripes on the forecastle."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        cross_catapult(S, -2.1, A, dict(span=10.6, biplane=True, paint="plane"), 13.4, (-8.2, 5.5, 7.2, 8.6, -8), 35.0)    # (aslant, clear of the guns on either side)
        davit_boats(S, 11.4, 5.8, A, ("motor", "whaler"), 8.2)
        deck_boats(S, ((-23.0, 2.4, 8.4, "motor", False), (-23.0, -2.4, 8.4, "motor", True)), Z2)
        for hand in (PORT, STBD):
            fit.raft(Frame(S.on(-18.0), (-18.2, hand * 3.8, Z2)), (0, 0, 0), 2.2, 1.0, .14, stack=2)
            fit.cowl(Frame(S.on(15.0), (15.4, hand * 1.4, Z2)), (0, 0, 0), .4, 1.8)
            man(Frame(S.m, (4.4, hand * 5.2, A), 30 * hand), "ease")
        alley(S, 36.0, -42.0, S.h1, 2, 4.6, skip=((29.4, 34.6), (-5.0, .8), (-38, -32.0)))
        stripes(S)
    L = dict(style="ITA", bridge=bridge_ita, stack=3, more=more, wells=((4.6, -8.8),), top_guns=("i20", 1.4), sec_style="ITA", bridge_at=26.4, funnel={1: dict(size=(8.8, 5.2, 4.0, .06))},
             colours={"hull": "9CA2A1", "upper": "A4AAA8", "deck": "575E60", "planks": "A0917A", "roof": "7F8685", "door": "8A908F", "boat": "A4AAA8", "bag": "D8D5C8", "red": "9C2F2A", "white": "D8D8D2", "plane": "7C8785"},
             aa=[("i37", 22.4, 7.0, "A", 75), ("i37", 16.6, 7.0, "A", 85, dict(up=1.0)), ("i37", -14.6, 7.0, "A", 95), ("i37", -27.0, 7.0, "A", 105), ("i20", 5.8, 7.0, "A", 90), ("i20", -20.2, 7.0, "A", 95, dict(up=.9)), ("i20", -29.0, 4.4, "2", 110), ("i20", -72.0, 4.8, "D", 130, dict(bare=True))])
    return capital("cruiser", "ITA", L)


def stripes(S, start=None, wide=4.2, n=8):
    """The red and white stripes Italy's navy painted over its forecastles, for its own airmen's eyes."""
    h, m = S.h, S.m
    start = h.L * .33 if start is None else start
    m.use("fore")
    for i in range(n):
        x0, x1 = start + i * wide, start + (i + 1) * wide
        rows = [[Vector((x, t * (h.half_at(x) - .42), S.D(x, t * (h.half_at(x) - .42)) + .022)) for t in (-1, -.85, -.6, -.3, 0, .3, .6, .85, 1)] for x in (x0, (x0 + x1) / 2, x1)]
        m.sheet(rows, "red" if i % 2 == 0 else "white", Z, smooth=False)


def cruiser_plain():
    """The plain cruiser, no navy's own."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        cross_catapult(S, 0.0, A, dict(span=9.4, biplane=True, paint="plane"), 15.0, (-3.9, 5.2, 6.8, 8.0, 24))
        davit_boats(S, 12.6, 5.1, A, ("motor", "whaler"), 7.9)
        deck_boats(S, ((-18.0, 2.2, 8.0, "motor", False), (-18.0, -2.2, 8.0, "motor", True)), Z2)
        for hand in (PORT, STBD):
            fit.raft(Frame(S.on(-13.0), (-13.3, hand * 3.4, Z2)), (0, 0, 0), 2.2, 1.0, .14, stack=2)
            fit.cowl(Frame(S.on(13.0), (13.3, hand * 1.3, Z2)), (0, 0, 0), .4, 1.8)
        alley(S, 34.0, -38.0, S.h1, 2, 4.6, skip=((27.4, 32.6), (-36.0, -29)))
    L = dict(style="UK", bridge=bridge_plain, more=more, wells=((4.0, -4.0),), funnel_style="US",
             colours={"deck": "50575C", "planks": "978A74", "door": "666F76", "roof": "5C656C", "bag": "3C4043", "plane": "66727A"},
             aa=[("p40", 19.0, 6.5, "A", 78), ("p40", -14.6, 6.5, "A", 95), ("p40", -23.4, 6.5, "A", 105, dict(up=1.0)), ("20", 7.2, 6.4, "A", 88), ("20", -8.2, 6.4, "A", 92), ("20", -64.0, 4.8, "D", 130, dict(bare=True)), ("20", 63.0, 4.0, "D", 50, dict(bare=True))])
    return capital("cruiser", "PLAIN", L)


# =========================================================================================================================
# Battleships
# =========================================================================================================================
def battleship_ger():
    """Four houses of two great guns, three smaller turrets to a side, the armoured conning tower and the tower mast behind
    it, one broad funnel with its slanted cap, the catapult athwart her abaft it, 10.5 cm twins in open shields."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        cross_catapult(S, -10.4, A, dict(span=11.6, paint="plane"), 26.0, (-18.0, 9.6, 9.4, 11.5, 24))
        davit_boats(S, 7.0, 10.2, A, ("motor", "motor"), 9.4, 4.4)
        deck_boats(S, ((-24.4, 2.1, 11.0, "motor", False), (-24.4, -2.1, 11.0, "motor", True)), Z2)
        lights(S, 13.6, 6.4, Z2 + 2.4, .75, 80, foot=Z2)
        lights(S, -28.6, 5.6, Z2 + 2.0, .7, 100, foot=Z2)
        for hand in (PORT, STBD):
            for x, y in ((18.6, 3.0), (-19.0, 4.2), (-46.0, 5.2)):
                fit.cowl(Frame(S.on(x), (x, hand * y, Z2 if x > -40 else A)), (0, 0, 0), .5, 2.2)
            fit.raft(Frame(S.on(-32.0), (-32.4, hand * 6.6, Z2)), (0, 0, 0), 2.6, 1.3, .17, stack=3)
            fit.raft(Frame(S.on(16.4), (16.4, hand * 6.6, Z2)), (0, 0, 0), 2.6, 1.3, .17, stack=2)
            for x, yaw in ((17.6, 80), (-18.6, 100), (-34.0, 95)):
                man(Frame(S.on(x), (x, hand * 7.6, Z2), yaw * hand), "stand" if x < 0 else "ease")
        for x0 in (90.0, -95.0):
            for hand in (PORT, STBD):
                y = S.edge(x0) * .62
                fit.tub(S.on(x0), (x0, hand * y, S.D(x0, y)), 1.4, 1.0, 22, open_to=-hand * 90)
                light(S, "g20", x0, hand * y, S.D(x0, y) + .03, hand * (50 if x0 > 0 else 130), 1.4)
        alley(S, 41.0, -45.0, S.h1, 2, 5.0, skip=((32.0, 39.0), (-5.6, 1.4), (-43.4, -36.0)))
    L = dict(style="GER", bridge=bridge_ger, more=more, wells=((-4.0, -17.2),), top_guns=("g20", 1.6), funnel={0: dict(cap=.14)}, sec_style="GER",
             colours={"hull": "6A7278", "upper": "969DA0", "deck": "484E52", "planks": "978A74", "roof": "747B7F", "door": "7E8589", "boat": "969DA0", "bag": "50565A", "plane": "5A6A62"},
             aa=[("g105", 27.6, 11.0, "A", 75), ("g105", 19.8, 11.0, "A", 85, dict(up=1.2)), ("g105", -24.0, 11.0, "A", 95), ("g105", -31.6, 11.0, "A", 105, dict(up=1.2)), ("g37", 10.0, 7.2, "2", 82), ("g37", -21.0, 7.0, "2", 98),
                 ("g37", -45.6, 7.0, "A", 120), ("g20", 13.2, 11.0, "A", 85), ("g20", -8.2, 11.0, "A", 90)])
    return capital("battleship", "GER", L)


def battleship_uk():
    """Four guns in the lowest house before and abaft, two in the one above; the slab of a bridge with its open compass
    platform; two upright funnels and the aircraft between; dual-purpose turrets along her sides; pom-poms of eight."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        cross_catapult(S, -4.0, A, dict(span=11.0, biplane=True, paint="plane"), 24.0)
        for hand in (PORT, STBD):
            fit.crane(Frame(S.on(-25.4), (0, 0, 0)), (-25.4, hand * 8.9, A), 9.0, 11.5, -14 * hand, 32)
            for x, y in ((-24.0, 1.6), (15.0, 3.0), (-46.0, 4.6)):
                fit.cowl(Frame(S.on(x), (x, hand * y, Z2 if x > -40 else A)), (0, 0, 0), .5, 2.2)
            fit.raft(Frame(S.on(-12.0), (-12.0, hand * 5.8, Z2)), (0, 0, 0), 2.6, 1.3, .17, stack=3)
            fit.raft(Frame(S.on(6.0), (5.4, hand * 5.8, Z2)), (0, 0, 0), 2.6, 1.3, .17, stack=3)
            for x, yaw in ((11.0, 80), (-13.6, 100), (-32.0, 95)):
                man(Frame(S.on(x), (x, hand * 6.6, Z2), yaw * hand), "stand" if x < 0 else "ease")
        davit_boats(S, -33.2, 8.6, A, ("motor", "whaler"), 8.8, 4.2)
        deck_boats(S, ((-28.6, 2.2, 11.0, "motor", False), (-28.6, -2.2, 11.0, "motor", True), (-28.6, 5.4, 9.0, "whaler", True), (-28.6, -5.4, 9.0, "whaler", False)), Z2)
        lights(S, -9.6, 6.0, Z2 + 2.4, .7, 85, foot=A)
        alley(S, 33.0, -49.0, S.h1, 1, 5.0, skip=((24.4, 31.0), (.4, 7.4), (-23.4, -16.4), (-47.2, -40.0)))
        for x0 in (84.0, -88.0):
            for hand in (PORT, STBD):
                y = S.edge(x0) * .6
                fit.tub(S.on(x0), (x0, hand * y, S.D(x0, y)), 1.3, 1.0, 22, open_to=-hand * 90)
                light(S, "20", x0, hand * y, S.D(x0, y) + .03, hand * (50 if x0 > 0 else 130), 1.3)
    L = dict(style="UK", bridge=bridge_uk, more=more, wells=((2.6, -10.6),), top_guns=("pom8", 2.3), q=1.14, bridge_at=26.4,
             colours={"hull": "6E777E", "upper": "8C959B", "deck": "4B5257", "planks": "92866F", "roof": "5F686E", "door": "7A8389", "boat": "8C959B", "bag": "3C4043", "plane": "66727A"},
             aa=[("pom8", 20.6, 9.7, "A", 78, dict(pillar=True)), ("pom8", 15.4, 9.7, "A", 86, dict(up=1.3)), ("pom8", -13.8, 9.7, "A", 95, dict(pillar=True)), ("20", -38.8, 9.6, "A", 100), ("20", -48.4, 8.4, "A", 130), ("20", -36.6, 6.6, "2", 105), ("20", 8.4, 6.8, "2", 80)])
    return capital("battleship", "UK", L)


def big_stern_guns(S, kind, xs):
    for x0 in xs:
        for hand in (PORT, STBD):
            y = S.edge(x0) * .62
            r = ROOM[kind]
            fit.tub(S.on(x0), (x0, hand * y, S.D(x0, y)), r, 1.0, 22, open_to=-hand * 90)
            light(S, kind, x0, hand * y, S.D(x0, y) + .03, hand * (50 if x0 > 0 else 130), r)


def battleship_ita():
    """Three houses of three great guns, the after one standing high; the round stepped bridge with three directors at its
    head; two funnels; single 90 mm guns in deep shields along her sides; seaplanes on the quarterdeck; the stripes."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        after_catapults(S, -99.0, dict(span=11.0, paint="plane"), 17.0)
        davit_boats(S, -34.0, 8.9, A, ("motor", "whaler"), 8.2, 4.2)
        deck_boats(S, ((-22.6, 2.2, 11.0, "motor", False), (-22.6, -2.2, 11.0, "motor", True), (-1.0, 4.9, 9.0, "whaler", True), (-1.0, -4.9, 9.0, "whaler", False)), Z2)
        lights(S, -1.0, 2.0, Z2 + 4.2, .7, 85, foot=Z2)
        for hand in (PORT, STBD):
            for x, y in ((14.4, 3.4), (-17.0, 1.5), (-29.5, 3.6)):
                fit.cowl(Frame(S.on(x), (x, hand * y, Z2)), (0, 0, 0), .5, 2.2)
            fit.raft(Frame(S.on(-15.6), (-15.8, hand * 6.2, Z2)), (0, 0, 0), 2.6, 1.3, .17, stack=3)
            for x, yaw in ((12.0, 80), (-13.6, 100), (-32.0, 95)):
                man(Frame(S.on(x), (x, hand * 6.8, Z2), yaw * hand), "stand" if x < 0 else "ease")
        alley(S, 29.0, -46.0, S.h1, 2, 5.0, skip=((20.4, 27.2), (-12.6, -5.4), (-45.2, -38.0)))
        big_stern_guns(S, "i20", (-84.0,))
        stripes(S)
    L = dict(style="ITA", bridge=bridge_ita, stack=3, more=more, top_guns=("i20", 1.4), q=1.02, bridge_at=23.6, fore2=31.6,
             colours={"hull": "9CA2A1", "upper": "A4AAA8", "deck": "575E60", "planks": "A0917A", "roof": "7F8685", "door": "8A908F", "boat": "A4AAA8", "bag": "D8D5C8", "red": "9C2F2A", "white": "D8D8D2", "plane": "7C8785"},
             aa=[("i90", 17.0, 9.7, "A", 80), ("i90", 10.6, 9.7, "A", 86), ("i90", 4.2, 9.7, "A", 90), ("i90", -2.2, 9.7, "A", 90), ("i90", -19.6, 9.7, "A", 95), ("i90", -24.0, 9.7, "A", 98), ("i37", -28.1, 9.6, "A", 100),
                 ("i37", 5.6, 6.4, "2", 85), ("i37", -20.6, 6.4, "2", 98), ("i37", -47.4, 7.4, "A", 130)])
    return capital("battleship", "ITA", L)


def battleship_fra():
    """All eight great guns forward, in two houses of four; the tall round-fronted tower with its stack of directors; one
    raked funnel; a long low after part, with turrets on it, boats, and the seaplanes on the quarterdeck."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        after_catapults(S, -103.0, dict(span=11.0, paint="plane"), 17.0)
        davit_boats(S, -47.9, 9.0, A, ("motor", "whaler"), 8.8, 4.2)
        deck_boats(S, ((2.6, 2.3, 11.0, "motor", False), (2.6, -2.3, 11.0, "motor", True), (-9.6, 2.0, 9.6, "motor", True), (-9.6, -2.0, 9.6, "motor", False), (-41.0, 2.2, 10.0, "whaler", True), (-41.0, -2.2, 10.0, "whaler", False)), Z2)
        lights(S, -33.4, 4.0, Z2 + 3.0, .75, 95, foot=Z2)
        for hand in (PORT, STBD):
            fit.crane(Frame(S.on(-3.4), (0, 0, 0)), (-3.4, hand * 5.8, Z2), 8.0, 10.5, 60 * hand, 34)
            for x, y in ((11.6, 3.4), (-14.4, 2.2), (-31.0, 1.8), (-49.0, 3.6)):
                fit.cowl(Frame(S.on(x), (x, hand * y, Z2)), (0, 0, 0), .5, 2.2)
            for x in (-47.0, 9.4):
                fit.raft(Frame(S.on(x), (x, hand * 6.2, Z2)), (0, 0, 0), 2.6, 1.3, .17, stack=3)
            for x, yaw in ((8.0, 80), (-13.6, 100), (-36.0, 95), (-52.0, 80)):
                man(Frame(S.on(x), (x, hand * 6.9, Z2), yaw * hand), "stand" if x < -20 else "ease")
        alley(S, 32.0, -71.0, S.h1, 1, 5.2, skip=((23.4, 30.2), (-7.4, -.6), (-38.2, -31.2), (-69.0, -61.8)))
        big_stern_guns(S, "f13", (-84.0,))
    L = dict(style="FRA", bridge=bridge_fra, stack=3, more=more, top_guns=("f37", 1.65), q=1.12, fore2=34.0, bridge_at=22.6, clear=((-.30 * 248,),),
             colours={"hull": "87939E", "upper": "93A0AB", "deck": "50585F", "planks": "9C8F78", "roof": "6D7883", "door": "7A8691", "boat": "93A0AB", "bag": "C9C4B4", "plane": "74828E"},
             aa=[("f100", 16.8, 9.9, "A", 78), ("f100", 9.4, 9.9, "A", 85, dict(up=1.2)), ("f100", -13.0, 9.9, "A", 92), ("f100", -55.4, 9.9, "A", 100), ("f37", 14.0, 6.6, "2", 80), ("f37", -28.6, 6.6, "2", 95), ("f37", -71.0, 7.6, "A", 130), ("f13", 3.4, 9.6, "A", 88), ("f13", -24.0, 9.6, "A", 95)])
    return capital("battleship", "FRA", L)


def battleship_plain():
    """The plain battleship, no navy's own."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        after_catapults(S, -90.0, dict(span=10.6, biplane=True, paint="plane"), 15.0)
        davit_boats(S, -19.0, 8.0, A, ("motor", "whaler"), 8.8, 4.2)
        deck_boats(S, ((-17.4, 2.2, 10.0, "motor", False), (-17.4, -2.2, 10.0, "motor", True)), Z2)
        lights(S, .9, 5.2, Z2 + 2.4, .65, 85, foot=Z2)
        for hand in (PORT, STBD):
            for x, y in ((-12.6, 1.4), (-24.4, 3.0)):
                fit.cowl(Frame(S.on(x), (x, hand * y, Z2)), (0, 0, 0), .5, 2.2)
            fit.raft(Frame(S.on(-25.6), (-25.6, hand * 5.4, Z2)), (0, 0, 0), 2.6, 1.3, .17, stack=3)
            for x, yaw in ((11.0, 80), (-12.6, 100)):
                man(Frame(S.on(x), (x, hand * 6.2, Z2), yaw * hand), "stand" if x < 0 else "ease")
        alley(S, 30.0, -44.0, S.h1, 2, 5.0, skip=((20.8, 27.6), (-41.6, -34.8)))
        big_stern_guns(S, "20", (80.0, -76.0))
    L = dict(style="UK", bridge=bridge_plain, more=more, top_guns=("20x2", 1.95), q=1.12, bridge_at=23.8, fore2=31.6, funnel_style="US",
             colours={"deck": "50575C", "planks": "978A74", "door": "666F76", "roof": "5C656C", "bag": "3C4043", "plane": "66727A"},
             aa=[("p40", 15.4, 8.9, "A", 80), ("p40", 9.6, 8.9, "A", 86, dict(up=1.1)), ("p40", -8.4, 8.9, "A", 94), ("p40", -29.6, 8.9, "A", 105), ("20", 3.6, 8.9, "A", 90), ("20", -.2, 8.9, "A", 90), ("20", -12.8, 8.9, "A", 95)])
    return capital("battleship", "PLAIN", L)


BIG = {"Cruiser_JAP": cruiser_jap, "Cruiser_USA": cruiser_usa, "Cruiser_UK": cruiser_uk, "Cruiser_GER": cruiser_ger, "Cruiser_ITA": cruiser_ita, "Cruiser": cruiser_plain,
       "Battleship_GER": battleship_ger, "Battleship_UK": battleship_uk, "Battleship_ITA": battleship_ita, "Battleship_FRA": battleship_fra, "Battleship": battleship_plain}
