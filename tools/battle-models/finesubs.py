"""The three submarines the game steers by (Submarine_GER, Submarine_USA and the plain Submarine), made as fine as the tanks.

Their hulls, planes, screws, rudders, tubes, deck guns' pivots and their gun's foot are those of ships.submarine (the
battle's crews stand by the numbers of that casing: DeckCrewCore.cpp's `Boats`); everything that stands on the casing is
built anew here from shipfit.py's kit: the tower with its rounds and spray ledges, the open bridge with its watch, the
periscope standards, the light gun's platform, hatches, bitts, capstans, the jumping wires. The other navies' boats
(ships.py) have their own towers and only go through shipfine.py.
"""
import math

import bpy  # noqa: F401
from mathutils import Vector

import ships
import shipfit as fit
from shipfit import Frame, Z, X, Y, lerp, man, rail, rr

PORT, STBD = 1, -1


class Boat:
    """What fineships.raw() asks for: something with a model in it."""

    def __init__(self, m, yard):
        self.m, self.y, self.h = m, yard, yard.h

    def D(self, x):
        return self.y.deck(x)

    def on(self, x):
        return self.y.on(x)


def stripped(tag, holes=None):
    """The plain model with nothing left on her casing, her periscopes' poles gone and her light gun's socket (`holes`: other
    rows of holes along her casing: ships.submarine)."""
    m, yard = ships.submarine(tag, True, holes=holes)
    h = yard.h
    bare = {m.part_at[p] for p in ("fore", "aft")}
    gone = {m.part_at[p] for p in ("periscope.1", "periscope.2")}
    deck = m.paint_at["deck"]                                # (her deck's own camber, and the round foot of her gun, which is painted as it is)
    keep = []
    for k, f in enumerate(m.faces):
        if m.fpart[k] in gone:
            continue
        if m.fpart[k] in bare and max(m.verts[i].z - h.deck_z(m.verts[i].x) for i in f) > (.30 if m.fpaint[k] == deck else .05):
            continue
        keep.append(k)
    for name in ("faces", "fpaint", "fpart", "fsmooth", "fcoat"):
        setattr(m, name, [getattr(m, name)[k] for k in keep])
    m.sockets = [s for s in m.sockets if not s["name"].startswith("aa.")]
    more = fit.paints_of(tag if tag != "PLAIN" else "UK")
    more.update({"wood": "6A5844", "canvas": "8A8670"})
    more.update({"GER": {"shirt": "4A4E50", "suit": "33373A", "helmet": "4B5257"}, "USA": {}, "PLAIN": {"shirt": "3C4550", "suit": "2A3038"}}[tag])      # (grey leathers; blue jerseys)
    for k, v in more.items():
        if k not in m.paints:
            m.paints[k] = v
            m.paint_at[k] = len(m.paints) - 1
    return Boat(m, yard)


# ---- a tower's plan and what runs round it -------------------------------------------------------------------------------
def egg(xf, xa, w, nose, tail, n=14, p=2.3):
    """A tower's plan going round from her port quarter by the bow to the starboard quarter: a full round nose, straight
    sides, a shorter round at the back. [((x, y), (nx, ny))]: each point and the way it looks."""
    q = []
    for k in range(n + 1):                                   # the back's port half: from the middle line to the side
        t = math.pi - math.pi / 2 * k / n
        q.append((xa + tail + math.cos(t) * tail, math.sin(t) * w))
    for k in range(1, 2 * n):
        t = math.pi / 2 - math.pi * k / (2 * n)
        c, s = math.cos(t), math.sin(t)
        q.append((xf - nose + abs(c) ** (2 / p) * nose, math.copysign(abs(s) ** (2 / p), s) * w))
    for k in range(n):
        t = -math.pi / 2 - math.pi / 2 * k / n
        q.append((xa + tail + math.cos(t) * tail, math.sin(t) * w))
    full = []
    for a, b in zip(q, q[1:] + q[:1]):                       # (points along her straight sides too, for what hangs there)
        c = max(1, int(math.dist(a, b) / .33))
        full += [(lerp(a[0], b[0], i / c), lerp(a[1], b[1], i / c)) for i in range(c)]
    q, out = full, []
    for i, a in enumerate(q):
        b, c = q[i - 1], q[(i + 1) % len(q)]
        t = Vector((c[0] - b[0], c[1] - b[1]))
        t.normalize()
        out.append((a, (-t.y, t.x)))
    return out                                               # (going clockwise seen from above: the left of the way is out)


def ring(P, off, z):
    return [Vector((q[0] + n[0] * off, q[1] + n[1] * off, z)) for q, n in P]


def wall(m, P, rows, paint="upper", cap=None):
    m.skin([ring(P, off, z) for z, off in rows], paint, caps=(False, False), smooth=True, closed=True)
    if cap:
        z, off = rows[-1]
        m.skin([ring(P, off, z - .002), [Vector((p.x * .5 + sum(q[0][0] for q in P) / len(P) * .5, p.y * .5, z)) for p in ring(P, off, z)]], cap, caps=(False, True), smooth=False, closed=True, cap_paint=cap)


def ledge(m, P, prof, paint="upper"):
    """A strip of one profile [(how far out, how high)] carried round an open run of the plan."""
    m.skin([[Vector((q[0] + n[0] * o, q[1] + n[1] * o, z)) for o, z in prof] for q, n in P], paint, caps=(True, True), smooth=False, closed=True)


def ahead(P, x):
    """The run of the plan forward of x, from her port side round the bow to her starboard side."""
    return [q for q in P if q[0][0] > x]


def on_wall(P, x, hand):
    """The plan's point and facing on one side nearest x."""
    return min((q for q in P if q[0][1] * hand > .15), key=lambda q: abs(q[0][0] - x))


def frame_on(m, P, x, hand, z):
    q, n = on_wall(P, x, hand)
    return Frame(m, (q[0], q[1], z), math.degrees(math.atan2(n[1], n[0])))


def grabrail(m, P, z, off=.10, paint="upper"):
    F = Frame(m, (0, 0, 0))
    L = [Vector((q[0] + n[0] * off, q[1] + n[1] * off, z)) for q, n in P]
    F.pipe(L, .018, paint, 5)
    run = 9.0
    for (q, n), p, r in zip(P, L, L[1:] + L[-1:]):
        if run > .85:
            F.rod((q[0] - n[0] * .02, q[1] - n[1] * .02, z), p, .013, paint, sides=4)
            run = 0.0
        run += (r - p).length


def lining(m, P, z, high):
    """The wooden slats inside a bridge's screen."""
    run, a = 0.0, None
    for q, n in P:
        p = Vector((q[0] - n[0] * .075, q[1] - n[1] * .075, z + high / 2))
        if a is not None:
            L = (p - a).length
            run -= L
        if run <= 0.0:
            m.box(p, (.03, .125, high), "wood", yaw=math.degrees(math.atan2(n[1], n[0])))
            run = .175
        a = p


def periscope(m, yard, i, x, t1, r, top):
    pn = f"periscope.{i}"
    m.use(pn)
    m.lathe((x, 0, t1 - 2.2), Z, [(0, r), (2.2 + top - .55, r), (2.2 + top - .5, r * .82), (2.2 + top, r * .8)], "steel", 14)
    m.lathe((x, 0, t1 + top), Z, [(0, r * .8), (.08, r * .62), (.30, r * .56), (.36, r * .5), (.38, r * .25)], "steel", 12)
    m.disc((x + r * .60, 0, t1 + top + .2), (1, 0, 0), r * .38, "glass", 8)
    m.use(yard.half(x))


def standard(m, x, t1, high, r):
    """A periscope's standard: a tapered trunk with a flange at its foot, a collar and gland at its head."""
    m.lathe((x, 0, t1 - .03), Z, [(0, r * 1.45), (.06, r * 1.45), (.08, r * 1.12), (high * .5, r), (high - .22, r * .86), (high - .2, r * 1.06), (high - .04, r * 1.06), (high, r * .8), (high + .05, r * .5)], "upper", 22)
    for k in range(8):
        a = 2 * math.pi * k / 8
        m.lathe((x + math.cos(a) * r * 1.29, math.sin(a) * r * 1.29, t1 + .02), Z, [(0, .03), (.045, .03)], "steel", 6)


def watch(m, spots, t):
    """The bridge watch: (x, y, bearing, pose, hat)."""
    for x, y, b, pose, hat in spots:
        man(Frame(m, (x, y, t), b), pose, False, hat)


def wires(S, runs):
    """The jumping wires, each with its insulators near the tower's end: (from, to, how far it sags)."""
    m = S.m
    for a, b, sag in runs:
        a, b = Vector(a), Vector(b)
        n = 12
        P = [a.lerp(b, k / n) - Z * sag * 4 * (k / n) * (1 - k / n) for k in range(n + 1)]
        for p, q in zip(P, P[1:]):
            S.on((p.x + q.x) / 2)
            m.rod(p, q, .02, "rope", sides=4, caps=(False, False))
        d = (P[1] - P[0]).normalized()
        S.on(a.x)
        for u in (.55, .85, 1.15):
            m.lathe(a + d * u, d, [(0, .025), (.03, .065), (.07, .045), (.11, .065), (.14, .025)], "insulator" if "insulator" in m.paints else "wood", 10)
        m.lathe(a + d * .15, d, [(0, .03), (.05, .05), (.3, .05), (.35, .03)], "steel", 8)      # its bottle screw


def round_hatch(S, x, y=0.0, r=.5, high=.16, open_=False):
    m = S.on(x)
    z = S.D(x)
    m.lathe((x, y, z - .05), Z, [(0, r * 1.16), (.06, r * 1.16), (.09, r), (.05 + high * .7, r), (.05 + high * .75, r * 1.07), (.05 + high, r * 1.05), (.05 + high * 1.12, r * .7), (.05 + high * 1.18, .05)], "upper", 24)
    F = Frame(m, (x, y, z))
    F.pipe([(math.cos(2 * math.pi * i / 12) * r * .42, math.sin(2 * math.pi * i / 12) * r * .42, high + .12) for i in range(12)], .018, "steel", 5, closed=True)
    F.rod((-r * .42, 0, high + .12), (r * .42, 0, high + .12), .014, "steel", sides=4)
    F.lathe((0, 0, high), (0, 0, 1), [(0, .06), (.13, .04)], "steel", 8)
    for s in (-1, 1):
        F.box((-r * .98, s * r * .3, high * .6), (.26, .07, .12), "steel")


def cleats(S, xs, k=.5):
    for x in xs:
        for hand in (PORT, STBD):
            y = hand * max(S.h.half_at(x) * .62, .3)
            fit.bitts(Frame(S.on(x), (x, y, S.D(x))), (0, 0, 0), k, 10)


def deck_fit(S, tag, L, hatches, bits, cap, sound):
    """What lies along her casing: hatches, bitts, the capstan, the sound gear, eyes and fairleads, lids let into it."""
    m, h = S.m, S.h
    for x, y, r in hatches:
        round_hatch(S, x, y, r)
    cleats(S, bits, .5 if tag != "USA" else .58)
    for x in cap:
        fit.capstan(Frame(S.on(x), (x, 0, S.D(x))), (0, 0, 0), .24, .55)
    m = S.on(sound)                                          # the listening gear's turning head, a T on its stalk
    z = S.D(sound)
    m.lathe((sound, 0, z - .03), Z, [(0, .24), (.05, .24), (.07, .1), (.42, .08), (.44, .13), (.56, .13)], "upper", 16)
    F = Frame(m, (sound, 0, z + .5), 0)
    F.lathe((.02, -.62, .04), (0, 1, 0), [(0, .05), (.03, .1), (1.21, .1), (1.24, .05)], "upper", 12)
    for i in range(9):
        F.box((.11, -.5 + i * .125, .04), (.03, .07, .12), "steel")
    for x in (L * .445, L * .43, -L * .43):                  # fairleads at her ends
        for hand in (PORT, STBD):
            e = h.half_at(x)
            if e > .3:
                fit.fairlead(Frame(S.on(x), (x, hand * (e - .16), S.D(x)), 90 * hand), (0, 0, 0), .5)
    for x in (L * .40, L * .30, -L * .33):                    # flush lids and their ring bolts, the cable's lockers
        F = Frame(S.on(x), (x, 0, S.D(x)))
        w = min(.8, h.half_at(x) * .55)
        F.box((0, 0, .012), (1.0, w, .05), "deck")
        for s in (-1, 1):
            F.pipe([(s * .36 + math.cos(a) * .06, math.sin(a) * .06, .055) for a in [2 * math.pi * i / 8 for i in range(8)]], .012, "steel", 4, closed=True)
    # a hand rope's low rail along both edges of her casing, where men go forward and aft
    for x0, x1 in ((L * .36, L * .20), (-L * .16, -L * .34)):
        for hand in (PORT, STBD):
            P = [Vector((x, hand * (h.half_at(x) + .05), h.deck_z(x) - .16)) for x in [lerp(x0, x1, k / 7) for k in range(8)]]
            F = Frame(S.on((x0 + x1) / 2), (0, 0, 0))
            F.pipe(P, .016, "upper", 5)
            for p in P:
                F.rod(p, p - Y * hand * .24, .014, "upper", sides=4)
    p, n = h.side(L * .42, h.deck_z(L * .42) - .55, STBD)
    S.on(L * .42)
    fit.anchor(m, p, n, .62)
    # the wires' posts at her ends
    for x in (L * .462, -L * .458):
        z = S.D(x)
        Q = Frame(S.on(x), (x, 0, z))
        Q.plate([(-.16, 0, -.05), (.16, 0, -.05), (.05, 0, .34), (-.05, 0, .34)], .05, "upper")
        Q.pipe([(math.cos(a) * .06, 0, .30 + math.sin(a) * .06) for a in [2 * math.pi * i / 8 for i in range(8)]], .015, "steel", 4, closed=True)


def gun_more(S, xg):
    """More on her deck gun than the plain model has: laying wheels, the sight on its bar, the breech, the crew's treads,
    the ready rack beside it. (The game stands its own crew there.)"""
    m = S.m
    g = m.part_at["turret.A"]
    b = m.part_at["turret.A.gun.1"]
    pivot, trun = Vector(m.parts[g].pivot), Vector(m.parts[b].pivot)
    way = 1 if xg > 0 else -1
    m.use("turret.A")
    F = Frame(m, (pivot.x, 0, pivot.z), 0 if way > 0 else 180)
    up = trun.z - pivot.z
    for s in (-1, 1):
        F.rod((-.12, s * .2, up - .28), (-.12, s * .52, up - .28), .025, "steel", sides=6)
        F.pipe([(-.12 + math.cos(a) * .17, s * .52, up - .28 + math.sin(a) * .17) for a in [2 * math.pi * i / 14 for i in range(14)]], .016, "steel", 5, closed=True)
        for i in range(3):
            a = math.pi * i / 3
            F.rod((-.12 + math.cos(a) * .17, s * .52, up - .28 + math.sin(a) * .17), (-.12 - math.cos(a) * .17, s * .52, up - .28 - math.sin(a) * .17), .010, "steel", sides=4)
        F.plate([(-.85, s * .24, -.40), (.25, s * .24, -.40), (.25, s * .62, -.40), (-.85, s * .62, -.40)], .035, "deck")      # the layers' treads
        F.bar((-.3, s * .1, -.38), (-.3, s * .6, -.41), .08, .05, "upper")
    m.use("turret.A.gun.1")
    G = Frame(m, trun, 0 if way > 0 else 180, 2.0)
    G.box((-.48, 0, .0), (.46, .30, .34), "gunmetal")
    G.box((-.50, .17, .02), (.18, .06, .22), "steel")
    G.pipe([(-.42, -.16, .05), (-.42, -.28, .05), (-.42, -.28, -.14)], .018, "steel", 5)
    G.lathe((-.35, 0, .235), (1, 0, 0), [(0, .05), (.05, .075), (1.15, .075), (1.2, .05)], "upper", 12)      # the recuperator over the barrel
    G.lathe((-.35, 0, -.20), (1, 0, 0), [(0, .05), (.05, .065), (.95, .065), (1.0, .04)], "upper", 10)
    G.bar((.05, -.1, .12), (.05, -.40, .14), .05, .05, "upper")
    G.lathe((-.22, -.40, .17), (1, 0, 0), [(0, .035), (.05, .05), (.12, .032), (.5, .032), (.54, .05), (.62, .05)], "steel", 10)
    m.use(S.y.half(xg))
    for hand in (PORT, STBD):                                # ready-use lids in the casing by it
        xx = xg - way * 2.1
        Q = Frame(S.on(xx), (xx, hand * .62, S.D(xx)))
        Q.box((0, 0, .03), (.9, .5, .08), "upper", top=(.95, .92))
        for d in (-.3, .3):
            Q.box((d, .26, .05), (.08, .05, .06), "steel")


def df_loop(m, at, r=.3):
    F = Frame(m, at)
    F.lathe((0, 0, -.02), (0, 0, 1), [(0, .07), (.06, .07), (.08, .035), (.3, .03)], "upper", 10)
    F.pipe([(math.cos(a) * r, 0, .3 + r + math.sin(a) * r) for a in [2 * math.pi * i / 20 for i in range(20)]], .022, "steel", 6, closed=True)


def rungs(m, F, z0, z1):
    z = z0
    while z < z1:
        F.pipe([(-.02, -.17, z), (.12, -.17, z), (.12, .17, z), (-.02, .17, z)], .014, "steel", 4)
        z += .31


def rails_round(m, P, z, high=1.05, on=None):
    rail(m, [Vector((*q, z)) for q in P], high, 1.1, 3, on=on)


# =========================================================================================================================
def ger():
    """Germany's sea-going boat, 67 m: a small rounded tower with a spray ledge half way up it and another round its rim, the
    magnetic compass's bulge at its foot, two periscope standards on the open bridge; abaft it the railed platform with a
    2 cm gun; the 8.8 cm on the casing before it."""
    S = stripped("GER")
    m, yard, h = S.m, S.y, S.h
    L = h.L
    x0, x1, th = 3.4, -3.2, 2.5
    Z0 = yard.deck((x0 + x1) / 2)
    t1 = Z0 + th
    rim = 1.18
    w = min(1.25, h.half_at(.1) * .8)
    S.on(1)
    P = egg(x0, x1, w, 1.9, .95)
    lo = min(h.deck_z(x) for x in (x0, 0, x1)) - .05
    wall(m, P, [(lo, .24), (Z0 + .05, .13), (Z0 + .14, .05), (Z0 + .32, .0), (Z0 + th * .5, 0), (t1, 0)], cap=None)
    m.prism([q for q, _ in P][::-1], t1 - .08, t1, "upper", top_paint="deck")
    F = Frame(m, (0, 0, 0))
    for y in [(-.95 + .19 * k) for k in range(11)]:          # the bridge's floor is a grating of wood
        a = min((q[0][0] for q in P if abs(q[0][1] - y) < .12 and q[0][0] > 0), default=x0 - 1) - .14
        F.box(((a + x1 + .5) / 2, y, t1 + .02), (a - x1 - .5, .13, .035), "wood")
    front = ahead(P, x1 + 1.35)
    ledge(m, ahead(P, x0 - 3.6), [(-.02, Z0 + 1.28), (.20, Z0 + 1.42), (.24, Z0 + 1.46), (.24, Z0 + 1.49), (-.02, Z0 + 1.50)])
    fit.bulwark(m, [Vector((q[0] - n[0] * .03, q[1] - n[1] * .03, t1)) for q, n in front], rim, thick=.06, ribs=0, centre=(0, 0, t1))
    ledge(m, front, [(-.01, t1 + rim - .15), (.10, t1 + rim - .02), (.13, t1 + rim + .03), (.10, t1 + rim + .04), (-.02, t1 + rim - .02)])
    lining(m, front, t1 + .06, rim - .22)
    # the compass's bulge at the tower's foot, slots and rails on her sides
    m.lathe((x0 - .12, 0, Z0 - .06), Z, [(0, .62), (.1, .52), (.75, .50), (.98, .42), (1.12, .26), (1.17, .05)], "upper", 26)
    for hand in (PORT, STBD):
        side = [q for q in P if q[0][1] * hand > w * .55 and x1 + .3 < q[0][0] < x0 - .5]
        grabrail(m, side if hand > 0 else side, Z0 + .95)
        grabrail(m, side, t1 + .45)
        for x in (2.3, 1.5, .7, -.1, -.9, -1.7, -2.5):
            G = frame_on(m, P, x, hand, Z0 + .30)
            G.box((.004, 0, 0), (.02, .26, .09), "black")
        G = frame_on(m, P, 1.7, hand, t1 + .62)              # her side lights' hoods
        G.lathe((0, 0, -.1), (0, 0, 1), [(0, .02), (.02, .1), (.2, .1), (.24, .05)], "upper", 12)
        G.disc((.09, .02, .0), (1, .3, 0), .05, "glass", 8)
        for x in (2.0, .2, -1.6):                              # eyes and a cleat or two for life lines
            G = frame_on(m, P, x, hand, Z0 + 1.85)
            G.pipe([(.05 + math.cos(a) * .04, math.sin(a) * .04, 0) for a in [2 * math.pi * i / 8 for i in range(8)]], .010, "steel", 4, closed=True)
    rungs(m, frame_on(m, P, -2.0, PORT, 0), Z0 + .35, t1)
    # on the bridge: the standards, the attack sight on its post, the hatch, compass, voice pipes, the direction loop
    sx = x0 - 3.6
    standard(m, sx, t1, 1.62, .34)
    m.use(yard.half(sx - 1))
    standard(m, sx - 1.0, t1, 1.12, .28)
    periscope(m, yard, 1, sx, t1, .09, 1.9)
    periscope(m, yard, 2, sx - 1.0, t1, .075, 1.4)
    m.use("fore")
    fit.glasses(Frame(m, (x0 - 1.25, 0, t1)), (0, 0, 0), 1.24, 1.5)
    fit.compass(Frame(m, (x0 - .75, -.42, t1)), (0, 0, 0))
    H = Frame(m, (x0 - 2.35, .28, t1))
    H.lathe((0, 0, -.02), (0, 0, 1), [(0, .42), (.10, .42), (.13, .36)], "upper", 20, (False, False))
    H.disc((0, 0, .06), (0, 0, 1), .36, "black", 20)
    H.lathe((-.46, 0, .42), (.97, 0, .22), [(0, .1), (.02, .38), (.07, .38), (.11, .26), (.13, .05)], "upper", 20)
    H.box((-.42, 0, .1), (.1, .2, .16), "steel")
    for y in (-.7, -.58):
        H.pipe([(1.5, y - .28, 0), (1.5, y - .28, .95), (1.38, y - .28, 1.06)], .035, "brass", 7)
    df_loop(m, (-2.0, -(w - .18), t1), .28)
    # ---- the platform abaft the tower
    m.use("aft")
    wz, a0, a1, hw = t1, x1 + .5, x1 - 4.3, min(1.28, h.half_at(-5) * .92)
    plan = [(a0, hw * .92)] + [(a1 + hw * 1.1 + math.cos(t) * hw * 1.1, math.sin(t) * hw) for t in [math.pi / 2 + math.pi * k / 14 for k in range(15)]] + [(a0, -hw * .92)]
    m.prism(plan[::-1], wz - .1, wz, "upper", top_paint="deck", bottom=True)
    for y in [(-1.0 + .2 * k) for k in range(11)]:
        F = Frame(m, (0, 0, 0))
        e = a1 + hw * 1.1 - math.sqrt(max(0.0, 1 - (y / hw) ** 2)) * hw * 1.1 + .12
        F.box(((a0 + e) / 2, y, wz + .015), (a0 - e, .13, .03), "wood")
    T = egg(x1 + .6, x1 - 1.9, .62, .5, .6, 8)
    wall(m, T, [(yard.deck(x1 - 1) - .06, .12), (yard.deck(x1 - 1) + .1, .02), (wz - .08, 0)])
    for hand in (PORT, STBD):
        b = Frame(m, (0, 0, 0))
        for xx in (x1 - 2.6, x1 - 3.7):
            b.rod((xx + .1, hand * .55, yard.deck(xx) - .04), (xx, hand * hw * .72, wz - .08), .05, "upper", sides=8)
            b.box((xx + .1, hand * .55, yard.deck(xx) + .015), (.24, .24, .05), "upper")
        b.rod((x1 - 2.5, hand * .55, yard.deck(x1 - 2.5) + .2), (x1 - 3.7, hand * hw * .72, wz - .12), .03, "upper", sides=6)
        for xx in (x1 - .6, x1 - 1.5):
            b.plate([(xx, hand * .58, wz - .75), (xx, hand * .58, wz - .1), (xx, hand * (hw - .08), wz - .1)], .04, "upper")
        fit.locker(Frame(m, (x1 - .55, hand * (hw - .3), wz + .03), 90), (0, 0, 0), (.42, .8, .55))
    inner = [(q[0] + (.07 if q[0] < a0 - .1 else 0), q[1] * .95) for q in plan]
    rails_round(m, inner[1:-1], wz + .02)
    fit.flak(yard, x1 - 2.15, 0, wz + .03, 180, 1, 1.5, .026, .3, 0, 1.12, 30, 2, base=.42, m=m)
    m.lathe((x1 - 3.95, .42, wz + .02), Z, [(0, .16), (.7, .16), (.75, .1)], "upper", 12)
    fit.stairs(m, (a1 - 1.25, 0, yard.deck(a1 - 1.2)), (a1 + .05, 0, wz), .5)
    # her ensign's staff at the platform's fore end
    m.rod((-3.42, .9, wz), (-3.4, .0, 5.95), .02, "upper", sides=6)
    watch(m, [(-3.75, -.62, 215, "ease", "wool")], wz + .03)
    m.use("fore")
    watch(m, [(x0 - .95, .52, 28, "look", "wool"), (x0 - 1.0, -.86, -60, "look", "wool"), (-1.05, .84, 118, "look", "wool")], t1 + .04)
    m.use("aft")
    watch(m, [(-1.75, -.62, 205, "look", "wool"), (-1.9, .3, 170, "stand", "cap")], t1 + .04)
    # ---- the casing
    deck_fit(S, "GER", L, ((17.4, 0, .46), (7.6, .0, .40), (-9.6, 0, .42), (-17.8, 0, .46)), (25.2, 19.8, -13.4, -23.0), (22.6,), 27.4)
    gun_more(S, 11.5)
    for hand in (PORT, STBD):                                # hand rails beside the tower and forward to the gun; the exhausts' mouths
        rail(m, [Vector((x, hand * (h.half_at(x) - .1), yard.deck(x))) for x in (8.6, 6.9, 5.2, 3.5, 1.8, .1, -1.6, -3.3, -5.0, -6.7, -8.4)], .95, 1.75, 2, on=lambda p: yard.half(p.x))
        p, n = h.side(-15.4, h.deck_z(-15.4) - .55, hand)
        S.on(-15.4)
        m.lathe(p - n * .05, n, [(0, .24), (.09, .24), (.1, .17)], "upper", 14, (False, False))
        m.disc(p + n * .03, n, .18, "black", 12)
        yard.soot_at.append((p.x, p.y, p.z, 1.2)) if hasattr(yard, "soot_at") else None
    man(Frame(S.on(6.0), (6.0, .55, yard.deck(6.0)), 20), "ease", False, "wool")
    wires(S, (((x0 - .05, 0, t1 + rim + .06), (L * .462, 0, S.D(L * .462) + .3), .35), ((-3.35, .98, wz + 1.05), (-L * .458, 0, S.D(-L * .458) + .3), .3), ((-3.35, -.98, wz + 1.05), (-L * .458, 0, S.D(-L * .458) + .3), .3)))
    return S


def usa():
    """America's fleet boat, 95 m: a long slatted deck; a narrow fairwater with an open platform before the bridge and one
    abaft it; over them the twin shears that carry her periscopes, with a look-out's perch on each side; the gun abaft."""
    S = stripped("USA")
    m, yard, h = S.m, S.y, S.h
    L = h.L
    x0, x1, th = 6.0, -5.0, 2.9
    Z0 = yard.deck(.5)
    t1 = Z0 + th
    rim = 1.2
    w = min(1.25, h.half_at(.5) * .8)
    S.on(2)
    low = Z0 + th * .68                                      # the two gun platforms' level
    # the fairwater: one long low house under both platforms, the bridge standing up out of its middle
    A = egg(x0 + 2.9, x1 - 1.4, w * .94, 1.7, 1.3, 14)
    lo = min(h.deck_z(x) for x in (x0 + 2, 0, x1 - 1)) - .05
    wall(m, A, [(lo, .16), (Z0 + .06, .07), (Z0 + .2, .0), (low - .1, 0)])
    B = egg(x0 + 3.7, x1 - 4.4, w * 1.03, 1.6, 1.3, 14)
    m.prism([q for q, _ in B][::-1], low - .1, low, "upper", top_paint="deck", bottom=True)
    P = egg(x0, x1, w * .96, 1.7, .9)
    wall(m, P, [(low - .02, .05), (low + .08, .0), (t1, 0)])
    m.prism([q for q, _ in P][::-1], t1 - .08, t1, "upper", top_paint="deck")
    F = Frame(m, (0, 0, 0))
    for y in [(-.96 + .16 * k) for k in range(13)]:          # slats underfoot, on the bridge and both platforms
        for U, z, x_hi, x_lo in ((P, t1, 9, -9), (B, low, 99, x0 + .1), (B, low, x1 - .1, -99)):
            xs = [q[0][0] for q in U if abs(q[0][1] - y) < .13]
            if xs:
                a, b = min(max(xs) - .12, x_hi), max(min(xs) + .12, x_lo)
                if a - b > .3:
                    S.on((a + b) / 2)
                    F.box(((a + b) / 2, y, z + .014), (a - b, .105, .03), "deck")
    S.on(2)
    front = ahead(P, x1 + 3.2)
    fit.bulwark(m, [Vector((q[0] - n[0] * .03, q[1] - n[1] * .03, t1)) for q, n in front], rim, thick=.06, ribs=0, centre=(0, 0, t1))
    ledge(m, front, [(-.01, t1 + rim - .13), (.12, t1 + rim - .01), (.15, t1 + rim + .05), (.12, t1 + rim + .06), (-.02, t1 + rim - .01)])
    ledge(m, ahead(P, x0 - 2.4), [(-.02, t1 - .22), (.13, t1 - .1), (.13, t1 - .05), (-.02, t1 - .02)])
    for hand in (PORT, STBD):
        for x in (3.0, -.6):                                   # doors in her fairwater, ports of the conning tower's fairing
            fit.door(frame_on(m, A, x, hand, Z0), (0, 0, .02), .62, 1.42, .14, ajar=0)
        for x in (6.4, 5.4, 4.4, 1.6, .6, -2.0, -3.2, -4.4):
            G = frame_on(m, A, x, hand, Z0 + .34)
            G.box((.004, 0, 0), (.02, .34, .12), "black")
        side = [q for q in P if q[0][1] * hand > w * .6 and x1 + .4 < q[0][0] < x0 - .8]
        grabrail(m, side, t1 + .5)
        sideA = [q for q in A if q[0][1] * hand > w * .6 and x1 - .3 < q[0][0] < x0 + 1.6]
        grabrail(m, sideA, Z0 + 1.72)
        G = frame_on(m, P, 4.0, hand, t1 + .7)
        G.lathe((0, 0, -.1), (0, 0, 1), [(0, .02), (.02, .1), (.2, .1), (.24, .05)], "upper", 12)
        for xx in (x0 + 2.2, x0 + 1.0, x1 - .9):               # brackets under the platforms' lips
            Frame(m, (0, 0, 0)).plate([(xx, hand * w * .9, low - .5), (xx, hand * w * .9, low - .1), (xx, hand * w * 1.01, low - .1)], .04, "upper")
    rungs(m, frame_on(m, A, -5.4, PORT, 0), Z0 + .3, low + .1)
    # ---- the shears and what they carry
    sx = x0 - 3.6
    for i, xx in enumerate((sx, sx - 1.0)):
        m.lathe((xx, 0, t1 - .03), Z, [(0, .40), (.07, .40), (.1, .27), (1.6, .25), (3.35, .21), (3.37, .27), (3.55, .27), (3.6, .16)], "upper", 22)
        periscope(m, yard, i + 1, xx, t1, .09 if i == 0 else .075, 3.75 - i * .15)
        m.use("fore")
    F = Frame(m, (0, 0, 0))
    for zz in (.9, 1.72, 2.6, 3.2):
        F.bar((sx, 0, t1 + zz), (sx - 1.0, 0, t1 + zz), .30, .1, "upper")
    for a, b in ((.95, 1.68), (1.76, 2.56)):
        F.rod((sx - .2, .16, t1 + a), (sx - .8, .16, t1 + b), .03, "upper", sides=6)
        F.rod((sx - .8, -.16, t1 + a), (sx - .2, -.16, t1 + b), .03, "upper", sides=6)
    zl = t1 + 1.72
    for hand in (PORT, STBD):                                # a look-out's perch each side: a half round floor, a double ring at his waist
        c = Vector((sx - .5, hand * .68, zl))
        F.lathe(c - Z * .05, (0, 0, 1), [(0, .40), (.05, .42), (.07, .42)], "upper", 20, (True, True))
        F.bar((sx - .5, hand * .1, zl - .04), (sx - .5, hand * .7, zl - .04), .16, .1, "upper")
        F.rod((sx - .5, hand * .2, zl - .7), (sx - .5, hand * .9, zl - .06), .04, "upper", sides=6)
        for zz in (.55, 1.0):
            F.pipe([(c.x + math.cos(a) * .44, c.y + math.sin(a) * .44, zl + zz) for a in [math.radians(90 * hand - 130 + 260 * i / 14) for i in range(15)]], .02, "upper", 6)
        for d in (-120, -60, 0, 60, 120):
            a = math.radians(90 * hand + d)
            F.rod((c.x + math.cos(a) * .42, c.y + math.sin(a) * .42, zl), (c.x + math.cos(a) * .44, c.y + math.sin(a) * .44, zl + 1.0), .018, "upper", sides=5)
        man(Frame(m, (c.x, c.y, zl + .03), 75 * hand), "look", False, "wool")
    m.lathe((sx - 1.75, 0, t1 - .03), Z, [(0, .16), (.08, .16), (.1, .09), (2.9, .07), (5.4, .035), (5.42, .01)], "upper", 12)      # the aerial's pole
    for zz, r in ((4.9, .5), (5.2, .36)):
        for a in (0, 90):
            t = math.radians(a)
            m.rod((sx - 1.75 - math.cos(t) * r, -math.sin(t) * r, t1 + zz), (sx - 1.75 + math.cos(t) * r, math.sin(t) * r, t1 + zz), .014, "steel", sides=5)
    F.bar((sx - 1.0, 0, t1 + 2.6), (sx - 1.75, 0, t1 + 2.6), .1, .06, "upper")
    df_loop(m, (sx - 2.7, 0, t1), .32)
    # ---- the bridge
    fit.glasses(Frame(m, (x0 - 1.1, .34, t1)), (0, 0, 0), 1.26, 1.5)
    fit.compass(Frame(m, (x0 - .95, -.36, t1)), (0, 0, 0))
    H = Frame(m, (x0 - 2.2, -.42, t1))
    H.lathe((0, 0, -.02), (0, 0, 1), [(0, .42), (.10, .42), (.13, .36)], "upper", 20, (False, False))
    H.disc((0, 0, .06), (0, 0, 1), .36, "black", 20)
    H.lathe((-.46, 0, .42), (.97, 0, .22), [(0, .1), (.02, .38), (.07, .38), (.11, .26), (.13, .05)], "upper", 20)
    H.box((-.42, 0, .1), (.1, .2, .16), "steel")
    rails_round(m, [(x1 + 3.1, w * .86), (x1 + 1.6, w * .86), (x1 + .5, w * .6)], t1)
    rails_round(m, [(x1 + 3.1, -w * .86), (x1 + 1.6, -w * .86), (x1 + .5, -w * .6)], t1)
    m.use("aft")
    fit.ladder(Frame(m, (x1 + .02, .0, low), 180), (0, 0, 0), t1 - low + .9, .42)
    m.use("fore")
    watch(m, [(x0 - .85, .78, 35, "look", "wool"), (x0 - 1.5, -.82, -70, "look", "wool"), (x0 - 2.1, .5, 80, "stand", "cap")], t1 + .03)
    # ---- the light guns: a 20 mm before the bridge; abaft it an open deck with its lockers
    f_ = [q for q in B if q[0][0] > x0 - .4]
    rails_round(m, [(q[0] - n[0] * .1, q[1] - n[1] * .1) for q, n in f_], low)
    fit.oerlikon(yard, x0 + 2.0, 0, low + .02, 0, 24, 1, m=m)
    for hand in (PORT, STBD):
        fit.locker(Frame(m, (x0 + .45, hand * .72, low + .02), 0), (0, 0, 0), (.42, .8, .6))
    m.use("aft")
    r_ = [q for q in B if q[0][0] < x1 - .2]
    k = max(range(len(r_)), key=lambda i: math.dist(r_[i][0], r_[i - 1][0]))
    r_ = r_[k:] + r_[:k]
    rails_round(m, [(q[0] - n[0] * .1, q[1] - n[1] * .1) for q, n in r_], low)
    for hand in (PORT, STBD):
        for xx in (x1 - 2.3, x1 - 3.7):
            Frame(m, (0, 0, 0)).rod((xx, hand * w * .7, yard.deck(xx) - .04), (xx, hand * w * .82, low - .08), .06, "upper", sides=8)
        fit.locker(Frame(m, (x1 - 1.0, hand * .82, low + .02), 90), (0, 0, 0), (.42, .9, .6))
        F = Frame(m, (x1 - 2.6, hand * .72, low + .02), 90 * hand)      # a machine gun on its post each side
        F.lathe((0, 0, -.02), (0, 0, 1), [(0, .2), (.05, .2), (.08, .07), (1.0, .055), (1.04, .09), (1.1, .09)], "upper", 12)
        G = F.sub((0, 0, 1.18), 0, 14)
        G.box((-.12, 0, 0), (.62, .12, .16), "gunmetal")
        G.lathe((.18, 0, .02), (1, 0, 0), [(0, .045), (.7, .045), (.72, .02), (1.1, .018)], "gunmetal", 10)
        G.box((-.05, .14, -.02), (.22, .16, .2), "ammo")
    watch(m, [(x1 - 3.7, .15, 172, "look", "wool")], low + .03)
    # ---- the casing
    deck_fit(S, "USA", L, ((27.5, 0, .52), (14.6, 0, .46), (-18.9, 0, .46), (-27.4, 0, .5)), (36.5, 30.6, 20.0, -20.8, -31.5), (33.2, -34.0), 38.4)
    gun_more(S, -13.0)
    for hand in (PORT, STBD):
        rail(m, [Vector((x, hand * (h.half_at(x) - .12), yard.deck(x))) for x in [12.6 - 1.75 * i for i in range(13)]], .95, 1.75, 2, on=lambda p: yard.half(p.x))
        for x in (19.0, 10.6):                                  # the marker buoys' wells, low ventilators
            fit.mushroom(Frame(S.on(x), (x, hand * 1.1, yard.deck(x))), (0, 0, 0), .17, .34)
        p, n = h.side(-23.0, h.deck_z(-23.0) - .9, hand)
        S.on(-23.0)
        m.lathe(p - n * .05, n, [(0, .26), (.09, .26), (.1, .19)], "upper", 14, (False, False))
        m.disc(p + n * .03, n, .2, "black", 12)
    man(Frame(S.on(11.8), (11.8, .7, yard.deck(11.8)), 10), "ease", False, "wool")
    wires(S, (((sx, 0, t1 + 3.62), (L * .462, 0, S.D(L * .462) + .3), .5), ((sx - 1.0, 0, t1 + 3.62), (-L * .458, 0, S.D(-L * .458) + .3), .55)))
    return S


def plain():
    """The boat of any other navy, 80 m: a tall round-fronted tower with a glazed front to its bridge, a round bandstand a
    step down abaft it with a 20 mm gun; her gun on the casing before the tower."""
    S = stripped("PLAIN")
    m, yard, h = S.m, S.y, S.h
    L = h.L
    x0, x1, th = 4.0, -4.5, 2.7
    Z0 = yard.deck(-.25)
    t1 = Z0 + th
    rim = 1.3
    w = min(1.25, h.half_at(-.25) * .8)
    S.on(1)
    P = egg(x0, x1, w, 1.5, 1.3, p=2.1)
    lo = min(h.deck_z(x) for x in (x0, 0, x1)) - .05
    wall(m, P, [(lo, .2), (Z0 + .05, .1), (Z0 + .14, .04), (Z0 + .3, .0), (t1, 0)])
    m.prism([q for q, _ in P][::-1], t1 - .08, t1, "upper", top_paint="deck")
    F = Frame(m, (0, 0, 0))
    for y in [(-1.0 + .2 * k) for k in range(11)]:
        xs = [q[0][0] for q in P if abs(q[0][1] - y) < .13]
        F.box(((max(xs) + min(xs)) / 2, y, t1 + .015), (max(xs) - min(xs) - .3, .14, .03), "wood")
    front = ahead(P, x1 + 1.9)
    fit.bulwark(m, [Vector((q[0] - n[0] * .03, q[1] - n[1] * .03, t1)) for q, n in front], rim, thick=.06, ribs=0, centre=(0, 0, t1))
    ledge(m, front, [(-.01, t1 + rim - .1), (.07, t1 + rim - .02), (.09, t1 + rim + .03), (.07, t1 + rim + .04), (-.02, t1 + rim - .01)])
    ledge(m, ahead(P, x0 - 3.0), [(-.02, t1 - .16), (.10, t1 - .06), (.10, t1 - .02), (-.02, t1 + .0)])
    lining(m, ahead(P, x1 + 1.9), t1 + .06, .62)
    nose = ahead(P, x0 - .95)
    run = 0.0
    for (q, n), (r, _) in zip(nose, nose[1:]):               # small square panes round the front of her bridge, a hood over them
        run += math.dist(q, r)
        if run > .30:
            run = 0.0
            G = Frame(m, (q[0], q[1], t1 + .92), math.degrees(math.atan2(n[1], n[0])))
            G.box((.012, 0, 0), (.03, .21, .24), "glass")
            G.box((.02, 0, .14), (.05, .27, .035), "upper")
            G.box((.02, 0, -.14), (.05, .27, .035), "upper")
    ledge(m, nose, [(-.01, t1 + 1.10), (.12, t1 + 1.06), (.12, t1 + 1.09), (-.01, t1 + 1.14)])
    for hand in (PORT, STBD):
        side = [q for q in P if q[0][1] * hand > w * .6 and x1 + .8 < q[0][0] < x0 - .6]
        grabrail(m, side, Z0 + 1.0)
        grabrail(m, side, t1 + .4)
        for x in (3.0, 2.1, 1.2, .3, -.6, -1.5, -2.4, -3.3):
            G = frame_on(m, P, x, hand, Z0 + .32)
            G.lathe((-.01, 0, 0), (1, 0, 0), [(0, .09), (.03, .09)], "upper", 12, (False, False))
            G.disc((.012, 0, 0), (1, 0, 0), .075, "black", 12)
        for x in (1.9, .6):
            fit.scuttle(frame_on(m, P, x, hand, Z0), (0, 0, 1.75), .13, 12)
        G = frame_on(m, P, 2.4, hand, t1 + .6)
        G.lathe((0, 0, -.1), (0, 0, 1), [(0, .02), (.02, .1), (.2, .1), (.24, .05)], "upper", 12)
    fit.door(frame_on(m, P, -2.6, PORT, Z0), (0, 0, .05), .6, 1.4, .16)
    rungs(m, frame_on(m, P, -3.3, STBD, 0), Z0 + .35, t1)
    sx = x0 - 3.6
    standard(m, sx, t1, 1.75, .36)
    standard(m, sx - 1.0, t1, 1.35, .30)
    periscope(m, yard, 1, sx, t1, .09, 1.95)
    periscope(m, yard, 2, sx - 1.0, t1, .075, 1.6)
    m.use("fore")
    fit.glasses(Frame(m, (x0 - 1.2, 0, t1)), (0, 0, 0), 1.3, 1.5)
    fit.compass(Frame(m, (x0 - .85, .5, t1)), (0, 0, 0))
    H = Frame(m, (x0 - 2.35, -.32, t1))
    H.lathe((0, 0, -.02), (0, 0, 1), [(0, .42), (.10, .42), (.13, .36)], "upper", 20, (False, False))
    H.disc((0, 0, .06), (0, 0, 1), .36, "black", 20)
    H.lathe((-.46, 0, .42), (.97, 0, .22), [(0, .1), (.02, .38), (.07, .38), (.11, .26), (.13, .05)], "upper", 20)
    H.box((-.42, 0, .1), (.1, .2, .16), "steel")
    m.use("aft")
    df_loop(m, (-2.7, 0, t1), .32)
    rails_round(m, [(x1 + 1.8, w * .9), (x1 + .9, w * .72), (x1 + .3, w * .35)], t1)
    rails_round(m, [(x1 + 1.8, -w * .9), (x1 + .9, -w * .72), (x1 + .3, -w * .35)], t1)
    # ---- the bandstand abaft it
    ax, wz, r = -6.3, Z0 + th * .56, 1.42
    m.lathe((ax, 0, yard.deck(ax) - .06), Z, [(0, .85), (.1, .72), (wz - Z0 - .4, .68), (wz - Z0 - .12, r * .9)], "upper", 28, (False, False))
    m.prism([(x1 + .6, .7), (x1 + .6, -.7), (ax, -.7), (ax, .7)], yard.deck(-5) - .05, wz - .02, "upper", top_paint="deck")
    m.lathe((ax, 0, wz - .14), Z, [(0, r - .04), (.04, r + .03), (.14, r + .03), (.15, r)], "upper", 32, (True, False))
    m.disc((ax, 0, wz + .008), Z, r, "deck", 32)
    ang = [math.radians(48 + 264 * k / 20) for k in range(21)]
    fit.bulwark(m, [Vector((ax + math.cos(a) * r, math.sin(a) * r, wz)) for a in ang], .5, thick=.05, ribs=1.0, centre=(ax, 0, wz))
    for zz in (.78, 1.05):
        Frame(m, (0, 0, 0)).pipe([(ax + math.cos(a) * r, math.sin(a) * r, wz + zz) for a in ang], .02, "upper", 6)
    for a in ang[::3]:
        m.rod((ax + math.cos(a) * r, math.sin(a) * r, wz + .45), (ax + math.cos(a) * r, math.sin(a) * r, wz + 1.05), .018, "upper", sides=5)
    fit.oerlikon(yard, ax, 0, wz + .02, 180, 26, 2, m=m, room=r)
    fit.ladder(Frame(m, (x1 - .03, .38, wz), 180), (0, 0, 0), t1 - wz + .9, .4)
    fit.ladder(Frame(m, (ax - r * .98, 0, yard.deck(ax - r)), 180), (.02, 0, 0), wz - yard.deck(ax - r) + .1, .42)
    m.use("fore")
    watch(m, [(x0 - .95, .55, 25, "look", "wool"), (x0 - 1.6, -.84, -65, "look", "wool"), (-.95, .84, 110, "look", "wool")], t1 + .03)
    m.use("aft")
    watch(m, [(-2.0, -.72, 220, "look", "wool"), (-1.9, .55, 60, "stand", "cap")], t1 + .03)
    deck_fit(S, "PLAIN", L, ((21.0, 0, .5), (8.9, 0, .42), (-10.4, 0, .44), (-20.6, 0, .5)), (30.2, 24.4, -14.2, -27.2), (27.2,), 32.6)
    gun_more(S, 14.0)
    for hand in (PORT, STBD):
        rail(m, [Vector((x, hand * (h.half_at(x) - .1), yard.deck(x))) for x in [10.0 - 1.75 * i for i in range(12)]], .95, 1.75, 2, on=lambda p: yard.half(p.x))
        p, n = h.side(-18.0, h.deck_z(-18.0) - .6, hand)
        S.on(-18.0)
        m.lathe(p - n * .05, n, [(0, .24), (.09, .24), (.1, .17)], "upper", 14, (False, False))
        m.disc(p + n * .03, n, .18, "black", 12)
    man(Frame(S.on(7.2), (7.2, -.6, yard.deck(7.2)), 15), "ease", False, "wool")
    wires(S, (((x0 - .05, 0, t1 + rim + .06), (L * .462, 0, S.D(L * .462) + .3), .4), ((ax + .3, 1.0, t1 + .35) if False else (x1 + .35, .3, t1 + 1.02), (-L * .458, 0, S.D(-L * .458) + .3), .4)))
    return S


SUBS = {"Submarine_GER": ger, "Submarine_USA": usa, "Submarine": plain}
