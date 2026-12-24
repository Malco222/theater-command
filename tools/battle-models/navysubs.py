"""The boats of the navies that all sailed the one plain submarine: Britain's, Japan's, Italy's, France's and the Soviet
Union's (see fineships.py, which writes them out).

Each stands on the plain boat's hull (finesubs.stripped): her 80 m, her casing, her deck gun, her tubes, planes, screws and
sockets, since the battle's crews, her diving and her men in the water are measured off that boat (ConvoyLooksCore.cpp,
DeckCrewCore.cpp, SeaShow.cpp). The types they are drawn after lie within a tenth of that length. What is hers alone is
what tells a boat's navy from across the water: her tower's outline, her paint, the holes along her casing, her light gun
and what stands on her. Our own designs, from general knowledge of the types; no name, no number, and her paint never
depends on the year.
"""
import math

import bpy  # noqa: F401
from mathutils import Vector

import shipfit as fit
from finesubs import cleats, deck_fit, df_loop, egg, gun_more, periscope, rails_round, round_hatch, rungs, standard, stripped, watch, wires  # noqa: F401
from rigid import PORT, STBD, X, Y, Z, lerp
from shipfit import Frame, man, rail

HANDS = (PORT, STBD)
SCOPES = (.4, -.6)                                           # (where the plain boat's two periscopes stand, along her)


# ---- her hull in her own colours ------------------------------------------------------------------------------------------
def bays(x0, x1, every, seed, most=9, least=5, gap=1):
    """Stretches along her that a row of holes leaves plain, so that the holes come in bays of uneven length and never read
    as a punched strip: [(from, to)], for a row's `skips`."""
    import random
    r, out, x = random.Random(seed), [], x0
    while x < x1:
        x += every * r.randint(least, most)
        out.append((x - every * .5, x + every * (gap - .5 + r.choice((0, 0, 1)))))
        x += every * gap
    return tuple(out)


def boat_of(navy, title, paints, holes, men, worn=1.0, salty=1.0):
    """The plain boat stripped, with this navy's name, paint, rows of holes and clothes on her men; `worn` and `salty` are
    the shares of the plain boat's rust and dried salt she shows (both stand out more on a dark paint)."""
    S = stripped("PLAIN", holes)
    m = S.m
    m.name, m.title = "Submarine_" + navy, title
    for k, v in {**paints, **men}.items():
        if k not in m.paints:
            m.paints[k] = v
            m.paint_at[k] = len(m.paints) - 1
        m.paints[k] = v
    for a, b in (("hull.on", "hull"), ("upper.on", "upper")):
        m.paints[a] = m.paints[b]
    plain = m.weather

    def weather(p, n, paint, part):
        wear, soot, *salt = plain(p, n, paint, part)
        return wear * worn, soot, (salt[0] if salt else 0.0) * salty
    m.weather = weather
    return S


# ---- a tower whose walls may lean ------------------------------------------------------------------------------------------
class Fence:
    """A tower's wall over a plan (finesubs.egg) that leans as it rises from z0 to z1: its foremost point moves by `fore`
    metres along her (less than nothing: back), its aftermost by `aft`, and the whole draws in by `inn`; at its foot it
    spreads by `foot` over the first `spread` metres."""

    def __init__(self, m, P, z0, z1, fore=0.0, aft=0.0, inn=0.0):
        self.m, self.P, self.z0, self.z1 = m, P, z0, z1
        self.fore, self.aft, self.inn = fore, aft, inn
        xs = [q[0] for q, _ in P]
        self.xf, self.xa = max(xs), min(xs)
        self.xm = (self.xf + self.xa) / 2

    def at(self, z, off=0.0):
        t = (z - self.z0) / (self.z1 - self.z0)
        out = []
        for (x, y), (nx, ny) in self.P:
            u = (x - self.xm) / (self.xf - self.xm) if x > self.xm else (x - self.xm) / (self.xa - self.xm)
            dx = (self.fore if x > self.xm else self.aft) * u ** 1.5 * t
            k = off - self.inn * t
            out.append(((x + dx + nx * k, y + ny * k), (nx, ny)))
        return out

    def ring(self, z, off=0.0):
        return [Vector((*q, z)) for q, _ in self.at(z, off)]

    def wall(self, rows, paint="upper"):
        """The wall over rows of (height, how far out)."""
        self.m.skin([self.ring(z, off) for z, off in rows], paint, caps=(False, False), smooth=True, closed=True)

    def floor(self, z, paint="deck"):
        self.m.prism([q for q, _ in self.at(z)][::-1], z - .08, z, "upper", top_paint=paint)

    def run(self, x, hi=99.0):
        """The places in the plan forward of x (and, with `hi`, abaft that), in their order round her."""
        return [i for i, (q, _) in enumerate(self.P) if x < q[0] < hi]

    def strip(self, idx, prof, paint="upper"):
        """A strip of one profile [(how far out, how high)] carried round an open run of the wall, leaning with it."""
        rows = [self.at(z, o) for o, z in prof]
        self.m.skin([[Vector((*rows[k][i][0], prof[k][1])) for k in range(len(prof))] for i in idx], paint, caps=(True, True), smooth=False, closed=True)

    def screen(self, x, z, high, lip=.10, thick=.055):
        """The bridge's screen forward of x, standing on the wall from z up, its edge turned out against the wind."""
        idx = self.run(x)
        self.strip(idx, [(0, z - .02), (0, z + high - .16), (lip, z + high - .02), (lip + .03, z + high + .02), (lip, z + high + .03), (-thick, z + high - .03), (-thick, z - .02)])
        return idx

    def frame(self, x, hand, z, off=0.0):
        """A frame on her wall, facing out, at the place on that side nearest x."""
        q, n = min((q for q in self.at(z, off) if q[0][1] * hand > .12), key=lambda q: abs(q[0][0] - x))
        return Frame(self.m, (*q, z), math.degrees(math.atan2(n[1], n[0])))

    def grab(self, idx, z, off=.10, every=.85):
        """A grab rail along a run of the wall, on its stanchions."""
        P = self.at(z)
        L = [Vector((P[i][0][0] + P[i][1][0] * off, P[i][0][1] + P[i][1][1] * off, z)) for i in idx]
        if len(L) < 2:
            return
        F = Frame(self.m, (0, 0, 0))
        F.pipe(L, .018, "upper", 5)
        run = 9.0
        for i, p, r in zip(idx, L, L[1:] + L[-1:]):
            if run > every:
                (q, n) = P[i]
                F.rod((q[0] - n[0] * .02, q[1] - n[1] * .02, z), p, .013, "upper", sides=4)
                run = 0.0
            run += (r - p).length

    def side(self, hand, lo, hi, share=.55):
        """The places along one side between lo and hi."""
        w = max(abs(q[1]) for q, _ in self.P)
        return [i for i, (q, _) in enumerate(self.P) if q[1] * hand > w * share and lo < q[0] < hi]

    def panes(self, x, z, wide, high, pitch, hood=True, frame=.03):
        """Panes round her front forward of x at height z, each in its frame, a hood over them."""
        P = self.at(z)
        run, last = pitch * .5, None
        for i in self.run(x):
            q, n = P[i]
            if last is not None:
                run += math.dist(q, last)
            last = q
            if run >= pitch:
                run -= pitch
                G = Frame(self.m, (*q, z), math.degrees(math.atan2(n[1], n[0])))
                G.box((.006, 0, 0), (.03, wide + frame * 2, high + frame * 2), "upper")
                G.box((.016, 0, 0), (.03, wide, high), "glass")
        if hood:
            t = z + high / 2 + frame
            self.strip(self.run(x), [(-.01, t + .08), (.13, t + .02), (.13, t + .045), (-.01, t + .12)])


def slats(m, F, z, y0=1.0, pitch=.2, wide=.14, paint="wood", hi=99.0, lo=-99.0):
    """A grating of boards laid along a tower's floor."""
    G = Frame(m, (0, 0, 0))
    plan = F.at(z)
    n = int(y0 / pitch)
    for k in range(-n, n + 1):
        y = k * pitch
        xs = [q[0] for q, _ in plan if abs(q[1]) > abs(y) + wide / 2 + .02]   # (where a board of that breadth lies inside her wall)
        if xs:
            a, b = min(max(xs) - .14, hi), max(min(xs) + .14, lo)
            if a - b > .3:
                G.box(((a + b) / 2, y, z + .015), (a - b, wide, .03), paint)


def fin(m, x, a0, b0, a1, b1, z0, z1, n=30, p=2.4):
    """The fairing round her periscopes' standards: an oval trunk a0 by b0 (half its length and breadth) at z0, a1 by b1 at
    its rounded head z1."""
    def ring(a, b, z, dx=0.0):
        q = []
        for k in range(n):
            t = 2 * math.pi * k / n
            c, s = math.cos(t), math.sin(t)
            q.append(Vector((x + dx + math.copysign(abs(c) ** (2 / p), c) * a, math.copysign(abs(s) ** (2 / p), s) * b, z)))
        return q
    H = z1 - z0
    rows = [ring(a0 * 1.10, b0 * 1.18, z0 - .03), ring(a0 * 1.03, b0 * 1.06, z0 + .06), ring(a0, b0, z0 + .16)]
    rows += [ring(lerp(a0, a1, t), lerp(b0, b1, t), z0 + H * t) for t in (.35, .6, .82, .93)]
    rows += [ring(a1 * .93, b1 * .86, z1 - .02), ring(a1 * .78, b1 * .62, z1 + .03)]
    m.skin(rows, "upper", caps=(False, True), smooth=True, closed=True, cap_paint="upper")


def scopes(S, t1, high, r=(.085, .07), glands=True, foot=0.0):
    """Her two periscopes, standing out of their glands `high` over the bridge's floor."""
    for i, (x, rr_, h_) in enumerate(zip(SCOPES, r, high)):
        if glands:
            S.on(x)
            S.m.lathe((x, 0, t1 + h_ - .52 - foot), Z, [(0, rr_ * 2.3), (.14, rr_ * 2.3), (.16, rr_ * 1.8), (.26, rr_ * 1.6)], "upper", 16)
        periscope(S.m, S.y, i + 1, x, t1, rr_, h_)


def bridge_hatch(m, x, y, z):
    """The way down into her, its lid thrown back."""
    H = Frame(m, (x, y, z))
    H.lathe((0, 0, -.02), (0, 0, 1), [(0, .42), (.10, .42), (.13, .36)], "upper", 20, (False, False))
    H.disc((0, 0, .06), (0, 0, 1), .36, "black", 20)
    H.lathe((-.46, 0, .42), (.97, 0, .22), [(0, .1), (.02, .38), (.07, .38), (.11, .26), (.13, .05)], "upper", 20)
    H.box((-.42, 0, .1), (.1, .2, .16), "steel")


def big_glasses(F, at, high=1.25):
    """The large night glasses on their pillar, a hood over each eye."""
    a = Vector(at)
    F.lathe(a - Vector((0, 0, .02)), (0, 0, 1), [(0, .2), (.06, .19), (.09, .09), (high - .18, .075), (high - .12, .14), (high - .06, .14)], "upper", 14)
    for s in (-1, 1):
        F.lathe(a + Vector((-.30, s * .115, high + .02)), (1, 0, .06), [(0, .045), (.10, .05), (.14, .085), (.62, .105), (.66, .12), (.72, .12)], "gunmetal", 12, (True, False))
        F.disc(a + Vector((.40, s * .115, high + .062)), (1, 0, .06), .1, "glass", 12)
    F.box(a + Vector((.02, 0, high + .03)), (.3, .16, .12), "gunmetal")


def side_lamp(F):
    """A steaming light in its hood on the tower's side."""
    F.lathe((0, 0, -.1), (0, 0, 1), [(0, .02), (.02, .1), (.2, .1), (.24, .05)], "upper", 12)
    F.disc((.09, .02, .0), (1, .3, 0), .05, "glass", 8)


def platform(m, plan, z, thick=.10, paint="deck"):
    m.prism(plan[::-1], z - thick, z, "upper", top_paint=paint, bottom=True)


def tail_plan(xf, xa, w, n=14, narrow=.94):
    """A gun platform's plan behind a tower: square where it meets her, a half round behind."""
    r = w * 1.05
    return [(xf, w * narrow)] + [(xa + r + math.cos(t) * r, math.sin(t) * w) for t in [math.pi / 2 + math.pi * k / n for k in range(n + 1)]] + [(xf, -w * narrow)]


def tail_rails(m, plan, z, high=1.05):
    rails_round(m, [(q[0] + (.07 if i not in (0, len(plan) - 1) else 0), q[1] * .95) for i, q in enumerate(plan)][1:-1], z, high)


def walk_strips(S, xs, ys, paint="deck", wide=.09, step=1.75):
    """Raised strips along her casing that men keep their feet by."""
    for a, b in xs:
        n = max(1, int(abs(a - b) / step))
        for k in range(n):
            u, v = lerp(a, b, k / n), lerp(a, b, (k + 1) / n) + .12
            c = (u + v) / 2
            F = Frame(S.on(c), (0, 0, 0))
            for y in ys:
                if S.h.half_at(c) - .14 > abs(y):
                    F.bar((u, y, S.D(u) + .012), (v, y, S.D(v) + .012), wide, .03, paint)


def side_rails(S, run, inset=.1, high=.95):
    m, yard, h = S.m, S.y, S.h
    for hand in HANDS:
        rail(m, [Vector((x, hand * (h.half_at(x) - inset), yard.deck(x))) for x in run], high, 1.75, 2, on=lambda p: yard.half(p.x))


def exhausts(S, x, drop=.6, r=.24):
    """Her diesels' mouths in her casing's sides."""
    h = S.h
    for hand in HANDS:
        p, n = h.side(x, h.deck_z(x) - drop, hand)
        m = S.on(x)
        m.lathe(p - n * .05, n, [(0, r), (.09, r), (.1, r * .72)], "upper", 14, (False, False))
        m.disc(p + n * .03, n, r * .76, "black", 12)


def fore_wire(S, a, sag=.4):
    L = S.h.L
    return (a, (L * .462, 0, S.D(L * .462) + .3), sag)


def aft_wire(S, a, sag=.35):
    L = S.h.L
    return (a, (-L * .458, 0, S.D(-L * .458) + .3), sag)


# =========================================================================================================================
# Britain
# =========================================================================================================================
def uk():
    """Britain's patrol boat: a straight-sided tower with a glass wind screen round the front of its bridge, a tall fin round
    both periscopes, a round railed stand abaft for a 20 mm gun; a tube in a long fairing at each side of the tower, two
    more in the swollen bow; dark grey all over."""
    S = boat_of("UK", "Submarine, British layout (our own model)",
                {"hull": "4A5156", "upper": "50575C", "deck": "3C4246", "roof": "3F4549", "door": "454C50", "seam": "40464A", "boot": "181A1B", "antifoul": "6B2A20", "steel": "2E3236", "wood": "5C5040"},
                ((.17, 1.0, 0.0, False, (.35, .12), (-34.0, 25.5), bays(-34, 25, 1.0, 3)), (.46, 1.6, 0.0, False, (.6, .2), (-17.0, 17.0), ((1.4, 10.4),) + bays(-17, 1, 1.6, 5, 6, 3))),
                {"shirt": "C9B48C", "suit": "2B3346", "flash": "D8D3C2"}, .6, .6)             # (duffel coats)
    m, yard, h = S.m, S.y, S.h
    x0, x1, th, rim = 4.35, -4.3, 2.7, 1.28
    Z0 = yard.deck(0)
    t1 = Z0 + th
    lo = h.deck_z(0) - .05
    S.on(1)
    F = Fence(m, egg(x0, x1, 1.25, 1.35, 1.0, p=2.2), Z0, t1 + rim, fore=-.55, inn=.05)
    F.wall([(lo, .16), (Z0 + .06, .08), (Z0 + .16, .03), (Z0 + .34, 0), (Z0 + th * .5, 0), (t1, 0)])
    F.floor(t1)
    slats(m, F, t1)
    front = F.screen(x1 + 2.6, t1, rim, .06)
    # a band of glass over the screen's fore part, leaning out against the wind
    nose = F.run(x0 - 1.25)
    F.strip(nose, [(.02, t1 + rim + .02), (.12, t1 + rim + .30), (.10, t1 + rim + .31), (0, t1 + rim + .03)], "glass")
    F.strip(nose, [(.115, t1 + rim + .29), (.135, t1 + rim + .29), (.135, t1 + rim + .32), (.10, t1 + rim + .32)])
    P = F.at(t1 + rim)
    G = Frame(m, (0, 0, 0))
    for i in nose[::3]:
        q, n = P[i]
        G.bar((q[0] + n[0] * .03, q[1] + n[1] * .03, t1 + rim), (q[0] + n[0] * .13, q[1] + n[1] * .13, t1 + rim + .31), .03, .03, "upper")
    for hand in HANDS:
        F.grab(F.side(hand, -2.3 if hand == STBD else x1 + .5, x0 - .9), Z0 + 1.05)
        F.grab(F.side(hand, x1 + 2.8, x0 - 1.0), t1 + .42)
        for x in (3.0, 2.2, 1.4, .6, -.2, -1.0, -1.8, -2.6, -3.4):
            F.frame(x, hand, Z0 + .42).box((.004, 0, 0), (.02, .24, .08), "black")
        side_lamp(F.frame(2.3, hand, t1 + .62))
    fit.door(F.frame(-2.9, STBD, Z0), (0, 0, .05), .6, 1.4, .16)
    rungs(m, F.frame(-1.7, PORT, 0), Z0 + .55, t1 + rim - .15)
    # the fin round her periscopes, a ladder up its after edge, the aerial's pole and the loop abaft it
    top = t1 + 1.78
    fin(m, -.1, 1.28, .46, .92, .30, t1, top)
    scopes(S, t1, (2.42, 2.20), foot=-.12)
    m.use(yard.half(-2))
    fit.ladder(Frame(m, (-1.30, 0, t1), 180), (0, 0, 0), 1.7, .34, off=.10)
    df_loop(m, (-2.35, .62, t1), .27)
    m.lathe((-2.5, -.62, t1 - .03), Z, [(0, .09), (.08, .09), (.1, .05), (2.2, .035), (3.6, .015)], "upper", 10)
    m.use("fore")
    fit.glasses(Frame(m, (x0 - 1.55, .0, t1)), (0, 0, 0), 1.24, 1.5)
    fit.compass(Frame(m, (x0 - 1.25, -.52, t1)), (0, 0, 0))
    bridge_hatch(m, 1.75, .34, t1)
    Q = Frame(m, (0, 0, 0))
    for y in (.52, .40):                                     # voice pipes
        Q.pipe([(x0 - 1.25, y, t1), (x0 - 1.25, y, t1 + .95), (x0 - 1.37, y, t1 + 1.06)], .035, "brass", 7)
    watch(m, [(x0 - 1.35, .66, 28, "look", "wool"), (x0 - 1.9, -.84, -62, "look", "wool"), (1.0, -.9, 250, "ease", "cap")], t1 + .03)
    m.use("aft")
    watch(m, [(-1.95, -.35, 205, "look", "wool"), (-2.9, .5, 150, "look", "wool")], t1 + .03)
    rails_round(m, [(x1 + 2.5, 1.14), (x1 + 1.2, 1.12), (x1 + .5, .86)], t1)
    rails_round(m, [(x1 + 2.5, -1.14), (x1 + 1.2, -1.12), (x1 + .5, -.86)], t1)
    # ---- the round stand for her light gun
    ax, wz, r = -5.95, Z0 + th * .70, 1.36
    m.lathe((ax, 0, yard.deck(ax) - .06), Z, [(0, .56), (.08, .5), (.14, .44), (wz - Z0 - .5, .42), (wz - Z0 - .1, .95)], "upper", 24, (False, False))
    m.lathe((ax, 0, wz - .12), Z, [(0, r - .06), (.03, r + .02), (.12, r + .02), (.13, r)], "upper", 32, (True, False))
    m.disc((ax, 0, wz + .008), Z, r, "deck", 32)
    m.prism([(x1 + .5, .6), (x1 + .5, -.6), (ax, -.6), (ax, .6)], wz - .10, wz - .004, "upper", top_paint="deck", bottom=True)
    ang = [math.radians(44 + 272 * k / 20) for k in range(21)]
    G = Frame(m, (0, 0, 0))
    for zz in (.42, .74, 1.06):
        G.pipe([(ax + math.cos(a) * r, math.sin(a) * r, wz + zz) for a in ang], .02, "upper", 6)
    for a in ang[::2]:
        m.rod((ax + math.cos(a) * r, math.sin(a) * r, wz - .05), (ax + math.cos(a) * r, math.sin(a) * r, wz + 1.06), .02, "upper", sides=6)
    for hand in HANDS:
        for x in (ax + .55, ax - .55):
            G.rod((ax + (x - ax) * .6, hand * .4, yard.deck(x) + .35), (x, hand * 1.0, wz - .1), .045, "upper", sides=7)
    fit.oerlikon(yard, ax, 0, wz + .02, 180, 26, 2, m=m, room=r)
    fit.ladder(Frame(m, (ax - r * .98, 0, yard.deck(ax - r)), 180), (.02, 0, 0), wz - yard.deck(ax - r) + .1, .42)
    fit.ladder(F.frame(x1, PORT, wz), (0, 0, 0), t1 - wz + .9, .36)
    # ---- a torpedo tube in its long fairing at each side, its mouth looking forward
    for hand in HANDS:
        S.on(6)
        rows = []
        for x, r_ in ((9.0, .335), (8.92, .37), (8.4, .39), (7.2, .39), (5.6, .37), (4.0, .32), (2.6, .23), (1.6, .10)):
            p, n = h.side(x, 1.30, hand)
            c = p + n * (.12 if r_ > .3 else .04)
            u = Z - n * n.z
            u.normalize()
            t = n.cross(u) * (1 if hand > 0 else 1)
            rows.append([Vector((x, 0, 0)) + Vector((0, c.y, c.z)) + (Y * math.cos(a) + Z * math.sin(a)) * r_ for a in [2 * math.pi * k / 20 for k in range(20)]])
        m.skin(rows, "hull", caps=(False, True), smooth=True, closed=True)
        c = sum(rows[0], Vector()) / 20
        m.disc(c - X * .02, (1, 0, 0), .33, "black", 20)
        m.lathe(c - X * .06, X, [(0, .375), (.09, .375), (.1, .33)], "upper", 20, (False, False))
    # ---- her bow, swollen round two more tubes over the water
    S.on(35)
    def skin_y(x, z):
        """Her side's half-breadth there, dying away ahead of her stem."""
        return abs(h.side(min(x, 37.4), z, STBD)[0].y) * min(max((39.0 - x) / 1.6, 0.0), 1.0)
    rows, n = [], 16
    for k in range(23):
        x = 24.0 + 13.0 * k / 14 if k < 15 else 37.0 + 2.35 * math.sin((k - 14) / 8 * math.pi / 2)
        t = min(max((x - 24.0) / 10.0, 0), 1)
        nose = math.sqrt(max(1.0 - max((x - 37.0) / 2.35, 0.0) ** 2, 0.0))
        out = .40 * t * t * (3 - 2 * t) * nose
        z0, z1 = lerp(1.42, lerp(.62, .22, t), nose), lerp(1.42, h.deck_z(min(x, 37.0)) - lerp(.62, .34, t), nose)
        side_ = []
        for q in range(n + 1):
            a = q / n
            z = lerp(z0, z1, a)
            side_.append(((skin_y(x, z) - .015) * (nose if x > 37 else 1) + out * math.sin(math.pi * a) ** .75, z))
        rows.append([Vector((x, y, z)) for y, z in side_] + [Vector((x, -y, z)) for y, z in side_[::-1]])
    m.skin(rows, "hull", caps=(False, True), smooth=True, closed=True)
    for hand in HANDS:                                       # their doors, each in its ring, looking ahead and a little out
        d = Vector((1, hand * .55, .0)).normalized()
        c = Vector((38.55, hand * .42, 1.42))
        m.lathe(c - d * .55, d, [(0, .38), (.52, .35), (.55, .30)], "hull", 22, (False, False))
        m.disc(c - d * .03, d, .31, "black", 20)
        m.lathe(c - d * .03, d, [(0, .06), (.03, .05)], "steel", 8)
    # ---- the casing
    deck_fit(S, "PLAIN", h.L, ((21.0, 0, .5), (8.9, 0, .42), (-10.4, 0, .44), (-20.6, 0, .5)), (23.6, 17.6, -14.2, -27.2), (25.6,), 30.4)
    gun_more(S, 14.0)
    side_rails(S, [9.6 - 1.75 * i for i in range(9)])
    exhausts(S, -18.0)
    man(Frame(S.on(7.2), (7.2, -.6, yard.deck(7.2)), 15), "ease", False, "wool")
    wires(S, (fore_wire(S, (.72, 0, top - .05), .45), aft_wire(S, (-.95, 0, top - .05), .5)))
    return S


# =========================================================================================================================
# Japan
# =========================================================================================================================
def jap():
    """Japan's sea-going boat: black from end to end; her tower's foot spreads out over the casing and its fore end is a closed
    round cabin with a row of windows and a flat roof; abaft it the open bridge with big night glasses, two thin periscope
    standards, and a long step down to the platform of a twin 25 mm; raised strips for the men's feet along her deck."""
    S = boat_of("JAP", "Submarine, Japanese layout (our own model)",
                {"hull": "35383B", "upper": "3B3F43", "deck": "2A2D30", "roof": "2F3235", "door": "4A4E52", "seam": "292C2E", "boot": "17181A", "antifoul": "3A2220", "steel": "3A3C3F", "wood": "3B352C"},
                ((.17, .7, 0.0, False, (.35, .12), (-34.5, 35.0), bays(-34, 35, .7, 7, 14, 8)), (.36, .7, .35, False, (.35, .12), (-34.5, 35.0), bays(-34, 35, .7, 11, 14, 8)),
                 (.64, 1.3, 0.0, False, (.6, .2), (-16.0, 15.0), bays(-16, 15, 1.3, 13, 7, 4))),
                {"shirt": "B9B6A2", "suit": "8E8B78", "flash": "C9C6B4"}, .45, .35)
    m, yard, h = S.m, S.y, S.h
    Z0 = yard.deck(0)
    th, rim = 2.30, 1.12
    t1 = Z0 + th
    lo = h.deck_z(0) - .05
    S.on(1)
    x0, x1 = 4.4, -4.1
    F = Fence(m, egg(x0, x1, 1.22, 2.0, 1.2, p=2.0), Z0, t1 + rim, fore=-.34, aft=.30, inn=.10)
    F.wall([(lo, .42), (Z0 + .08, .36), (Z0 + .35, .24), (Z0 + .8, .11), (Z0 + 1.4, .03), (t1, 0)])
    F.floor(t1)
    slats(m, F, t1, hi=1.0)
    # the cabin on its fore end: the wall carried up, windows round it, a flat roof with a lip and a visor
    back, zt = 1.30, t1 + 1.86
    idx = F.run(back)
    rows = [F.at(z) for z in (t1 - .02, t1 + .9, zt)]
    m.skin([[Vector((*R[i][0], z)) for i in idx] + [Vector((back, R[idx[-1]][0][1] * k, z)) for k in (.9, .3, -.3, -.9)] for R, z in zip(rows, (t1 - .02, t1 + .9, zt))], "upper", caps=(False, False), smooth=False, closed=True)
    R = F.at(zt)
    roof = [(q[0] + n[0] * .09, q[1] + n[1] * .09) for q, n in (R[i] for i in idx)]
    m.prism(roof[::-1], zt - .02, zt + .06, "upper", top_paint="roof", bottom=True)
    F.panes(back + .55, t1 + 1.26, .27, .34, .35)
    for hand in HANDS:
        G = F.frame(back + .5, hand, t1 + 1.26)
        G.box((.012, 0, 0), (.03, .3, .34), "glass")
    fit.door(Frame(m, (back, .32, t1), 180), (0, 0, .02), .62, 1.5, .05, ajar=70)
    fr = Frame(m, (0, 0, 0))
    rails_round(m, [(back + .15, .95), (x0 - 1.7, .86), (x0 - .85, .0), (x0 - 1.7, -.86), (back + .15, -.95)], zt + .06, .62)
    big_glasses(Frame(m, (2.4, 0, zt + .06)), (0, 0, 0), .62)
    # the open bridge abaft it: its screens, glasses at both sides, the standards
    for hand in HANDS:
        side = F.side(hand, -2.2, back + .5, .5)
        F.strip(side, [(-.004, t1 - .02), (-.004, t1 + rim - .1), (.07, t1 + rim), (.05, t1 + rim + .03), (-.055, t1 + rim - .02), (-.055, t1 - .02)])
        F.grab(F.side(hand, x1 + .6, x0 - 1.6), Z0 + 1.3)
        for x in (2.9, 1.9, .9, -.1, -1.1, -2.1, -3.1):
            F.frame(x, hand, Z0 + .9, .10).box((-.004, 0, 0), (.03, .30, .10), "black")
        side_lamp(F.frame(1.7, hand, t1 + .3))
        big_glasses(Frame(m, (-1.55, hand * .74, t1), 78 * hand), (0, 0, 0), 1.24)
    rungs(m, F.frame(-1.3, PORT, 0, .02), Z0 + .75, t1 + rim - .15)
    rungs(m, F.frame(-1.3, STBD, 0, .02), Z0 + .75, t1 + rim - .15)
    top = t1 + 2.05
    for x, r, hh in ((SCOPES[0], .25, 2.05), (SCOPES[1], .22, 1.75)):
        m.use(yard.half(x))
        m.lathe((x, 0, t1 - .03), Z, [(0, r * 1.7), (.07, r * 1.7), (.1, r * 1.2), (.7, r), (hh - .25, r * .68), (hh - .22, r * .9), (hh - .06, r * .9), (hh, r * .55)], "upper", 20)
    scopes(S, t1, (2.62, 2.30), (.08, .065), glands=False)
    m.use("aft")
    bridge_hatch(m, -1.35, 0, t1)
    df_loop(m, (-2.55, 0, t1), .34)
    rails_round(m, [(-2.25, 1.06), (x1 + 1.05, .98), (x1 + .75, .72)], t1)
    rails_round(m, [(-2.25, -1.06), (x1 + 1.05, -.98), (x1 + .75, -.72)], t1)
    watch(m, [(-1.95, .74, 78, "gun", "cap"), (-2.6, -.78, 238, "look", "cap")], t1 + .03)
    m.use("fore")
    watch(m, [(.95, -.62, -40, "look", "cap"), (.9, .78, 60, "stand", "cap")], t1 + .03)
    watch(m, [(1.70, 0, 0, "look", "cap")], zt + .07)
    # ---- the long step abaft, and the platform of the twin gun on it
    m.use("aft")
    wz = Z0 + 1.18
    B = Fence(m, egg(-2.2, -7.65, 1.12, .8, 1.5, p=2.0), Z0, wz, inn=.05)
    B.wall([(lo, .30), (Z0 + .1, .22), (Z0 + .5, .08), (wz - .08, 0), (wz, 0)])
    B.floor(wz)
    gx, r = -5.85, 1.42
    m.lathe((gx, 0, wz - .10), Z, [(0, 1.02), (.02, r), (.12, r), (.13, r - .02)], "upper", 34, (True, False))
    m.disc((gx, 0, wz + .035), Z, r - .02, "deck", 34)
    ang = [math.radians(40 + 280 * k / 22) for k in range(23)]
    G = Frame(m, (0, 0, 0))
    for zz in (.5, .95):
        G.pipe([(gx + math.cos(a) * (r - .03), math.sin(a) * (r - .03), wz + zz) for a in ang], .02, "upper", 6)
    for a in ang[::2]:
        m.rod((gx + math.cos(a) * (r - .03), math.sin(a) * (r - .03), wz), (gx + math.cos(a) * (r - .03), math.sin(a) * (r - .03), wz + .95), .02, "upper", sides=6)
    fit.type96(yard, gx, 0, wz + .04, 180, 2, 24, m=m, room=r - .05)
    fit.ladder(Frame(m, (x1 + .12, 0, wz), 180), (0, 0, 0), t1 - wz + .85, .42)
    for hand in HANDS:
        fit.locker(Frame(m, (-3.85, hand * .74, wz), 90), (0, 0, 0), (.42, .8, .5))
        fr.rod((-7.35, hand * .2, wz), (-7.35, hand * .2, wz + .4), .02, "upper")
    # ---- the casing: strips for the men's feet, hatches, her gun
    for a, b in ((34.0, 22.6), (19.4, 16.4), (11.4, 5.4), (-8.6, -34.0)):
        walk_strips(S, ((a, b),), (-.66, -.33, 0.0, .33, .66), "door")
    deck_fit(S, "PLAIN", h.L, ((21.0, 0, .5), (8.9, 0, .42), (-10.4, 0, .44), (-20.6, 0, .5)), (30.2, 24.4, -14.2, -27.2), (27.2,), 32.6)
    gun_more(S, 14.0)
    exhausts(S, -17.0, .55, .28)
    exhausts(S, -18.1, .55, .28)
    man(Frame(S.on(7.2), (7.2, -.6, yard.deck(7.2)), 15), "ease", False, "cap")
    wires(S, (fore_wire(S, (SCOPES[0], 0, top + .02), .5), aft_wire(S, (SCOPES[1], 0, top - .28), .5)))
    return S


# =========================================================================================================================
# Italy
# =========================================================================================================================
def ita():
    """Italy's ocean boat: a tall upright tower, blunt and round in front, with a row of large hooded panes under its bridge
    and a ledge round it below them, a broad cone round the periscopes; a twin 13 mm gun on the platform abaft; long low
    holes along a mid grey side."""
    S = boat_of("ITA", "Submarine, Italian layout (our own model)",
                {"hull": "697071", "upper": "757C7B", "deck": "3F4547", "roof": "5B6162", "door": "686E6F", "seam": "565C5D", "boot": "24282A", "antifoul": "5A2A24", "steel": "3A3E41", "wood": "6A5B46"},
                ((.20, 1.35, 0.0, False, (.75, .15), (-34.0, 33.0), bays(-34, 33, 1.35, 21, 6, 3)), (.52, 1.9, .6, False, (.9, .18), (-22.0, 21.0), bays(-22, 21, 1.9, 23, 5, 3))),
                {"shirt": "D5D8D6", "suit": "3B4757", "flash": "E4E2DA"})
    m, yard, h = S.m, S.y, S.h
    Z0 = yard.deck(0)
    th, rim = 2.62, 1.16
    t1 = Z0 + th
    lo = h.deck_z(0) - .05
    S.on(1)
    x0, x1 = 4.3, -4.5
    F = Fence(m, egg(x0, x1, 1.30, 1.45, 1.1, p=2.3), Z0, t1 + rim, fore=-.10, inn=.03)
    F.wall([(lo, .14), (Z0 + .06, .07), (Z0 + .16, .02), (Z0 + .3, 0), (Z0 + 1.1, 0), (t1, 0)])
    F.floor(t1)
    slats(m, F, t1)
    F.screen(x1 + 2.9, t1, rim, .12)
    F.strip(F.run(x1 + 1.4), [(-.01, Z0 + 1.30), (.16, Z0 + 1.42), (.16, Z0 + 1.47), (-.01, Z0 + 1.50)])           # the ledge
    F.panes(x0 - 2.2, t1 - .46, .36, .44, .47)
    for hand in HANDS:
        F.grab(F.side(hand, -2.1 if hand == PORT else x1 + .6, x0 - 1.1), Z0 + 1.02)
        F.grab(F.side(hand, x1 + 3.1, x0 - 1.1), t1 + .40)
        for x in (2.9, 2.0, 1.1, .2, -.7, -1.6, -2.5, -3.4):
            F.frame(x, hand, Z0 + .40).box((.004, 0, 0), (.02, .34, .10), "black")
        for x in (.6, -.9):
            fit.scuttle(F.frame(x, hand, t1 - .5), (0, 0, 0), .13)
        side_lamp(F.frame(1.5, hand, t1 + .55))
    fit.door(F.frame(-2.7, PORT, Z0), (0, 0, .05), .6, 1.4, .16, ajar=25)
    rungs(m, F.frame(-1.6, STBD, 0), Z0 + .5, t1 + rim - .15)
    # the cone round her periscopes
    top = t1 + 1.92
    fin(m, -.1, 1.20, .74, .74, .40, t1, top, p=2.1)
    scopes(S, t1, (2.55, 2.32), foot=-.06)
    m.use("fore")
    fit.glasses(Frame(m, (x0 - 1.35, .0, t1)), (0, 0, 0), 1.24, 1.6)
    fit.compass(Frame(m, (x0 - 1.1, -.6, t1)), (0, 0, 0))
    bridge_hatch(m, 1.85, .36, t1)
    watch(m, [(x0 - 1.3, .72, 22, "look", "cap"), (x0 - 1.9, -.92, -70, "look", "cap"), (1.25, -.92, 268, "ease", "cap")], t1 + .03)
    m.use("aft")
    df_loop(m, (-2.2, -.5, t1), .30)
    watch(m, [(-2.0, .62, 160, "look", "cap"), (-3.0, -.6, 215, "stand", "cap")], t1 + .03)
    for hand in HANDS:
        rails_round(m, [(x1 + 2.8, hand * 1.2), (x1 + 1.3, hand * 1.16), (x1 + .55, hand * .85)], t1)
    # ---- the gun's platform abaft, one long step down
    wz = Z0 + 1.34
    plan = tail_plan(x1 + .9, -7.7, 1.06)
    B = Fence(m, egg(-2.6, -7.5, .98, .6, 1.3, p=2.2), Z0, wz, inn=-.04)
    B.wall([(lo, .16), (Z0 + .08, .08), (Z0 + .2, 0), (wz - .08, 0)])
    platform(m, plan, wz)
    tail_rails(m, plan, wz, 1.0)
    fit.flak(yard, -6.1, 0, wz + .01, 180, 2, 1.55, .026, .26, .9, 1.16, 28, 3, base=.5, m=m, room=1.0)
    fit.ladder(Frame(m, (x1 - .02, 0, wz), 180), (0, 0, 0), t1 - wz + .9, .42)
    fit.ladder(Frame(m, (-7.62, 0, yard.deck(-7.6)), 180), (0, 0, 0), wz - Z0 + .1, .42)
    for hand in HANDS:
        fit.locker(Frame(m, (-4.9, hand * .74, wz), 90 * hand), (0, 0, 0), (.7, .32, .55), lids=1)
    # ---- the casing
    walk_strips(S, ((33.0, 22.6), (-12.0, -34.0)), (-.45, 0.0, .45), "roof")
    deck_fit(S, "PLAIN", h.L, ((21.0, 0, .5), (8.9, 0, .42), (-10.4, 0, .44), (-20.6, 0, .5)), (30.2, 24.4, -14.2, -27.2), (27.2,), 32.6)
    gun_more(S, 14.0)
    side_rails(S, [9.8 - 1.75 * i for i in range(11)])
    exhausts(S, -18.0, .62, .26)
    man(Frame(S.on(7.2), (7.2, -.6, yard.deck(7.2)), 15), "ease", False, "cap")
    wires(S, (fore_wire(S, (.55, 0, top - .05), .45), aft_wire(S, (-.75, 0, top - .05), .5)))
    return S


# =========================================================================================================================
# France
# =========================================================================================================================
def fra():
    """France's sea-going boat: a long low tower in steps, its nose raked back, a tall narrow cone over it; a gun on the
    lower step abaft; in the casing abaft that, behind long openings, the trainable tubes that were her navy's own; blue grey."""
    S = boat_of("FRA", "Submarine, French layout (our own model)",
                {"hull": "586670", "upper": "65747F", "deck": "3B444B", "roof": "4E5B64", "door": "5B6872", "seam": "485660", "boot": "20262A", "antifoul": "4A2C28", "steel": "363C41", "wood": "64563F"},
                ((.18, .95, 0.0, False, (.6, .12), (-34.0, 35.0), ((-19.6, -11.8),) + bays(-34, 35, .95, 31, 8, 4)), (.44, 1.6, 0.0, False, (.42, .16), (-12.5, 22.0), bays(-12, 22, 1.6, 33, 6, 3))),
                {"shirt": "D9DAD8", "suit": "2A3550", "flash": "DDDCD6"})
    m, yard, h = S.m, S.y, S.h
    Z0 = yard.deck(0)
    th, rim = 2.36, 1.14
    t1 = Z0 + th
    lo = h.deck_z(0) - .05
    S.on(1)
    x0, x1 = 5.0, -3.5
    F = Fence(m, egg(x0, x1, 1.20, 2.9, 1.0, p=2.1), Z0, t1 + rim, fore=-1.05, inn=.05)
    F.wall([(lo, .16), (Z0 + .06, .08), (Z0 + .18, .02), (Z0 + .32, 0), (Z0 + 1.2, 0), (t1, 0)])
    F.floor(t1)
    slats(m, F, t1)
    F.screen(x1 + 2.4, t1, rim, .16)
    for hand in HANDS:
        F.grab(F.side(hand, -1.0 if hand == STBD else x1 + .5, x0 - 1.6), Z0 + 1.25)
        F.grab(F.side(hand, x1 + 2.6, x0 - 2.0), t1 + .42)
        for x in (3.2, 2.3, 1.4, .5, -.4, -1.3, -2.2):
            F.frame(x, hand, Z0 + .44).box((.004, 0, 0), (.02, .42, .09), "black")
        for x in (2.5, 1.6, .7):
            fit.scuttle(F.frame(x, hand, t1 - .55), (0, 0, 0), .12)
        side_lamp(F.frame(1.3, hand, t1 + .5))
    fit.door(F.frame(-1.6, STBD, Z0), (0, 0, .05), .58, 1.4, .16)
    rungs(m, F.frame(-.6, PORT, 0), Z0 + .5, t1 + rim - .15)
    # the tall narrow cone, a ring of lamps' brackets round its shoulder
    top = t1 + 2.10
    fin(m, -.1, .98, .42, .74, .24, t1, top, p=2.0)
    scopes(S, t1, (2.70, 2.46), (.08, .065), foot=-.10)
    fr = Frame(m, (0, 0, 0))
    m.use("fore")
    fit.glasses(Frame(m, (x0 - 2.1, 0, t1)), (0, 0, 0), 1.24, 1.5)
    fit.compass(Frame(m, (x0 - 1.95, -.5, t1)), (0, 0, 0))
    bridge_hatch(m, 1.55, .30, t1)
    watch(m, [(x0 - 2.0, .56, 18, "look", "cap"), (x0 - 2.6, -.82, -64, "look", "cap"), (.95, -.86, 260, "ease", "cap")], t1 + .03)
    m.use("aft")
    df_loop(m, (-1.75, .4, t1), .28)
    watch(m, [(-1.8, -.5, 200, "look", "cap"), (-2.4, .5, 140, "stand", "cap")], t1 + .03)
    for hand in HANDS:
        rails_round(m, [(x1 + 2.3, hand * 1.12), (x1 + 1.1, hand * 1.06), (x1 + .5, hand * .8)], t1)
    # ---- two steps down abaft: the gun's, and a low one at its foot
    wz = Z0 + 1.30
    B = Fence(m, egg(-2.0, -7.55, 1.10, .8, 1.5, p=2.2), Z0, wz, inn=.03)
    B.wall([(lo, .16), (Z0 + .08, .08), (Z0 + .2, .01), (wz - .1, 0), (wz - .06, .06), (wz, .06)])
    m.prism([q for q, _ in B.at(wz, .06)][::-1], wz - .06, wz + .004, "upper", top_paint="deck")
    rails_round(m, [q for q, _ in B.at(wz, .0) if q[0] < x1 - .3], wz, 1.0)
    fit.flak(yard, -5.9, 0, wz + .01, 180, 2, 1.55, .026, .24, 0, 1.16, 30, 3, base=.46, drum=True, m=m, room=1.0)
    fit.ladder(Frame(m, (x1 - .02, 0, wz), 180), (0, 0, 0), t1 - wz + .85, .40)
    wy = Z0 + .52
    C = Fence(m, egg(-6.4, -8.45, .92, .6, 1.4, p=2.0), Z0, wy, inn=.05)
    C.wall([(lo, .14), (Z0 + .08, .06), (Z0 + .2, 0), (wy, 0)])
    C.floor(wy, "deck")
    fit.ladder(Frame(m, (-7.5, 0, wy), 180), (0, 0, 0), wz - wy + .1, .40)
    # ---- the trainable tubes under her after casing: a round lid flush with the deck, openings in her sides that show them
    xt = -15.7
    S.on(xt)
    zd = yard.deck(xt)
    m.lathe((xt, 0, zd - .02), Z, [(0, 1.24), (.065, 1.24), (.07, 1.16)], "roof", 40, (False, False))
    m.disc((xt, 0, zd + .044), Z, 1.17, "deck", 40)
    G = Frame(m, (xt, 0, zd + .03))
    for y in (-.36, .36):
        G.bar((-1.08, y, .03), (1.08, y, .03), .07, .03, "roof")
    for a in range(0, 360, 45):
        G.box((math.cos(math.radians(a)) * 1.02, math.sin(math.radians(a)) * 1.02, .03), (.12, .12, .04), "steel")
    for hand in HANDS:
        for x in (-18.4, -17.3, -16.2, -15.1, -14.0, -12.9):
            p, n = h.side(x, zd - .50, hand)
            Q = Frame(m, p, math.degrees(math.atan2(n.y, n.x)))
            Q.box((.0, 0, 0), (.05, .92, .40), "upper")
            Q.box((.012, 0, 0), (.05, .84, .32), "black")
            Q.rod((-.02, -.42, -.05), (-.02, .42, -.05), .085, "steel", sides=10)      # (a tube's own barrel, half seen)
    # ---- the casing
    deck_fit(S, "PLAIN", h.L, ((21.0, 0, .5), (8.9, 0, .42), (-10.4, 0, .44), (-20.6, 0, .5)), (30.2, 24.4, -13.0, -27.2), (27.2,), 32.6)
    gun_more(S, 14.0)
    side_rails(S, [9.8 - 1.75 * i for i in range(12)])
    exhausts(S, -20.8, .55, .22)
    exhausts(S, -21.7, .55, .22)
    man(Frame(S.on(7.2), (7.2, -.6, yard.deck(7.2)), 15), "ease", False, "cap")
    wires(S, (fore_wire(S, (.55, 0, top - .05), .45), aft_wire(S, (-.75, 0, top - .05), .5)))
    return S


# =========================================================================================================================
# The Soviet Union
# =========================================================================================================================
def sov():
    """The Soviet Union's medium boat: a round-nosed tower that leans well back, a row of small scuttles round its front, two
    slender standards apart, and a second, smaller gun on a railed deck a step down behind; upright grilles along her casing."""
    S = boat_of("SOV", "Submarine, Soviet layout (our own model)",
                {"hull": "414750", "upper": "525A65", "deck": "383E46", "roof": "474E58", "door": "4A515B", "seam": "383D45", "boot": "15171A", "antifoul": "5E2A22", "steel": "30353A", "wood": "54483A"},
                ((.22, 1.05, 0.0, False, (.42, .13), (-34.0, 34.0), bays(-34, 34, 1.05, 41, 7, 4)),),
                {"shirt": "2B2F38", "suit": "23262D", "flash": "C9CCD0"}, .55, .5)
    m, yard, h = S.m, S.y, S.h
    Z0 = yard.deck(0)
    th, rim = 2.44, 1.22
    t1 = Z0 + th
    lo = h.deck_z(0) - .05
    S.on(1)
    x0, x1 = 4.5, -3.7
    F = Fence(m, egg(x0, x1, 1.26, 1.7, 1.0, p=2.1), Z0, t1 + rim, fore=-1.0, aft=.05, inn=.04)
    F.wall([(lo, .22), (Z0 + .06, .14), (Z0 + .2, .05), (Z0 + .4, 0), (Z0 + 1.2, 0), (t1, 0)])
    F.floor(t1)
    slats(m, F, t1)
    F.screen(x1 + 2.3, t1, rim, .05)
    ring_ = F.run(x0 - 2.3)
    P, run, last = F.at(t1 - .42), .22, None                 # scuttles round her front, a brow over each
    for i in ring_:
        q, n = P[i]
        if last is not None:
            run += math.dist(q, last)
        last = q
        if run >= .56:
            run = 0.0
            fit.scuttle(Frame(m, (*q, t1 - .42), math.degrees(math.atan2(n[1], n[0]))), (0, 0, 0), .125)
    for hand in HANDS:
        F.grab(F.side(hand, -1.3 if hand == PORT else x1 + .5, x0 - 1.4), Z0 + 1.1)
        F.grab(F.side(hand, x1 + 2.5, x0 - 1.6), t1 + .44)
        for x in (2.9, 2.0, 1.1, .2, -.7, -1.6, -2.5):
            F.frame(x, hand, Z0 + .48).box((.004, 0, 0), (.02, .30, .10), "black")
        side_lamp(F.frame(1.5, hand, t1 + .55))
    fit.door(F.frame(-1.9, PORT, Z0), (0, 0, .05), .6, 1.42, .16)
    rungs(m, F.frame(-1.0, STBD, 0), Z0 + .5, t1 + rim - .15)
    for x, r, hh in ((SCOPES[0], .27, 2.0), (SCOPES[1], .23, 1.6)):
        m.use(yard.half(x))
        standard(m, x, t1, hh, r)
    scopes(S, t1, (2.55, 2.12), (.085, .07), glands=False)
    fr = Frame(m, (0, 0, 0))
    m.use("fore")
    fr.bar((SCOPES[0] - .2, 0, t1 + 1.45), (SCOPES[1] + .2, 0, t1 + 1.45), .12, .05, "upper")
    fit.glasses(Frame(m, (x0 - 1.75, 0, t1)), (0, 0, 0), 1.24, 1.5)
    fit.compass(Frame(m, (x0 - 1.7, -.6, t1)), (0, 0, 0))
    bridge_hatch(m, 1.5, .34, t1)
    watch(m, [(x0 - 1.75, .62, 20, "look", "wool"), (x0 - 2.3, -.9, -66, "look", "wool"), (1.0, -.92, 255, "ease", "cap")], t1 + .03)
    m.use("aft")
    df_loop(m, (-1.75, -.45, t1), .30)
    watch(m, [(-1.6, .6, 150, "look", "wool"), (-2.5, -.5, 210, "stand", "wool")], t1 + .03)
    for hand in HANDS:
        rails_round(m, [(x1 + 2.2, hand * 1.16), (x1 + 1.1, hand * 1.1), (x1 + .5, hand * .82)], t1)
    # ---- the gun deck a step down
    wz = Z0 + 1.12
    B = Fence(m, egg(-2.2, -7.55, 1.08, .7, 1.1, p=2.4), Z0, wz, inn=-.05)
    B.wall([(lo, .2), (Z0 + .06, .13), (Z0 + .2, .04), (Z0 + .36, 0), (wz - .08, 0)])
    plan = tail_plan(x1 + .8, -7.7, 1.16)
    platform(m, plan, wz)
    tail_rails(m, plan, wz, 1.05)
    fit.flak(yard, -5.8, 0, wz + .01, 180, 1, 2.05, .040, .3, 0, 1.18, 16, 3, base=.56, m=m, room=1.08)
    fit.ladder(Frame(m, (x1 - .02, 0, wz), 180), (0, 0, 0), t1 - wz + .9, .42)
    fit.ladder(Frame(m, (-7.62, 0, yard.deck(-7.6)), 180), (0, 0, 0), wz - Z0 + .1, .42)
    for hand in HANDS:
        fit.locker(Frame(m, (-4.2, hand * .8, wz), 90 * hand), (0, 0, 0), (.8, .34, .5), lids=1)
    # ---- upright grilles in groups along her casing, below the holes
    for hand in HANDS:
        for x0_, k_ in ((19.0, 7), (12.4, 5), (-12.8, 6), (-22.4, 7)):
            for i in range(k_):
                x = x0_ + i * .34
                p, n = h.side(x, h.deck_z(x) * .47, hand)
                m2 = S.on(x)
                tx = n.cross(X).normalized()
                c = p + n * .006
                w = tx * .21
                u = X * .07
                m2.add([c - u - w, c + u - w, c + u + w, c - u + w], [(0, 1, 2, 3) if hand * (u.cross(w)).dot(n) * hand > 0 else (3, 2, 1, 0)], "black", False, lambda _, o=n: o)
    # ---- the casing
    deck_fit(S, "PLAIN", h.L, ((21.0, 0, .5), (8.9, 0, .42), (-10.4, 0, .44), (-20.6, 0, .5)), (30.2, 24.4, -14.2, -27.2), (27.2,), 32.6)
    gun_more(S, 14.0)
    side_rails(S, [9.8 - 1.75 * i for i in range(12)])
    exhausts(S, -18.6, .5, .26)
    man(Frame(S.on(7.2), (7.2, -.6, yard.deck(7.2)), 15), "ease", False, "wool")
    wires(S, (fore_wire(S, (SCOPES[0], 0, t1 + 1.96), .45), aft_wire(S, (SCOPES[1], 0, t1 + 1.56), .5)))
    return S


NAVIES = {"Submarine_UK": uk, "Submarine_JAP": jap, "Submarine_ITA": ita, "Submarine_FRA": fra, "Submarine_SOV": sov}
