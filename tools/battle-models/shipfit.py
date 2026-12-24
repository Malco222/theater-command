"""What a warship carries, made once for every navy: the fittings a close camera looks for (fineships.py puts them on
her ships).

Everything is built in a frame of its own (`Frame`: a place on the ship and a way to face; x ahead, y to port, z up, in
metres) and laid into whatever part of the ship is in use. A fitting is a shape that sticks out, throws a shadow or is
manned; planks, plate seams and rust are the game's ship material's work, so none are drawn here. Round things have ten
sides or more where a hand could be laid on them, and nothing hangs in the air: what stands on a deck starts a few
millimetres under it, what hangs on a wall starts inside it.

The men wear the paints `suit shirt vest helmet skin flash`, set by each navy (MEN).
"""
import math
import random

from mathutils import Matrix, Vector

from rigid import PORT, STBD, X, Y, Z, Model, lerp

# what each navy's men wear at action stations, and a few paints the fittings ask for
MEN = {
    "USA": {"suit": "33405A", "shirt": "66788F", "vest": "7F8178", "helmet": "5E656B", "skin": "B88A68", "flash": "D2CCB8"},
    "JAP": {"suit": "B9B6A2", "shirt": "C9C6B4", "vest": "8F8C70", "helmet": "6A6A4C", "skin": "B08460", "flash": "D2CCB8"},
    "UK": {"suit": "2B3346", "shirt": "3A4258", "vest": "4A4F58", "helmet": "6D747A", "skin": "C0906E", "flash": "D8D3C2"},
    "GER": {"suit": "3F454B", "shirt": "7C8074", "vest": "6A6350", "helmet": "4E5650", "skin": "C0906E", "flash": "D2CCB8"},
    "ITA": {"suit": "4A5568", "shirt": "B9BCB4", "vest": "8A8468", "helmet": "6E7468", "skin": "B88A68", "flash": "D2CCB8"},
    "FRA": {"suit": "33405A", "shirt": "C3C4BC", "vest": "8A8468", "helmet": "5A6472", "skin": "BC8C6A", "flash": "D2CCB8"},
    "SOV": {"suit": "30353E", "shirt": "4B5260", "vest": "5A5A4C", "helmet": "4F5A4C", "skin": "BC8C6A", "flash": "D2CCB8"},
}
FIT = {"gunmetal": "2C2F33", "ammo": "A88E4E", "float": "8E8672", "flag_r": "9E2B2B", "flag_y": "C9A63A", "flag_b": "2F4A7A", "flag_w": "D9D6CA", "lamp": "EFE6C8"}


def paints_of(tag, more=None):
    p = dict(MEN.get(tag, MEN["UK"]))
    p.update(FIT)
    p.update(more or {})
    return p


class Frame:
    """A place on the ship and a way to face."""

    def __init__(self, m, at, yaw=0.0, pitch=0.0, roll=0.0, base=None):
        self.m = m
        self.o = Vector(at)
        r = Matrix.Rotation(math.radians(yaw), 3, "Z") @ Matrix.Rotation(math.radians(-pitch), 3, "Y") @ Matrix.Rotation(math.radians(roll), 3, "X")
        self.r = (base @ r) if base is not None else r

    def sub(self, at, yaw=0.0, pitch=0.0, roll=0.0):
        return Frame(self.m, self.p(at), yaw, pitch, roll, self.r)

    def p(self, q):
        return self.o + self.r @ Vector(q)

    def d(self, v):
        return self.r @ Vector(v)

    def _put(self, vs, faces, paint, smooth=False, mid=None, out=None):
        c = self.p(mid) if mid is not None else sum(vs, Vector()) / len(vs)
        self.m.add(vs, faces, paint, smooth, out or (lambda q: q - c))

    def box(self, mid, size, paint, yaw=0.0, pitch=0.0, roll=0.0, top=None):
        """A box; `top`: how much of its length and breadth its upper face keeps."""
        f = self if not (yaw or pitch or roll) else self.sub(mid, yaw, pitch, roll)
        c = Vector(mid) if f is self else Vector()
        hx, hy, hz = size[0] / 2, size[1] / 2, size[2] / 2
        kx, ky = top or (1.0, 1.0)
        vs = [f.p(c + Vector((sx * hx * (kx if sz > 0 else 1), sy * hy * (ky if sz > 0 else 1), sz * hz))) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
        self._put(vs, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], paint)

    def bar(self, a, b, w, h, paint, up=(0, 0, 1)):
        """A flat bar from a to b, w wide and h deep."""
        a, b = self.p(a), self.p(b)
        along = (b - a)
        if along.length < 1e-6:
            return
        along.normalize()
        u = self.d(up)
        s = along.cross(u)
        if s.length < 1e-4:
            s = along.cross(self.d((1, 0, 0)))
        s.normalize()
        u = s.cross(along)
        vs = [q + s * sy * w / 2 + u * sz * h / 2 for q in (a, b) for sy in (-1, 1) for sz in (-1, 1)]
        self._put(vs, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], paint)

    def rod(self, a, b, r, paint, rb=None, sides=6, caps=(True, True), smooth=True):
        self.m.rod(self.p(a), self.p(b), r, paint, rb=rb, sides=sides, caps=caps, smooth=smooth)

    def lathe(self, base, axis, prof, paint, sides=12, caps=(True, True), smooth=True):
        self.m.lathe(self.p(base), self.d(axis), prof, paint, sides, caps, smooth)

    def disc(self, at, facing, r, paint, sides=10, oval=1.0):
        self.m.disc(self.p(at), self.d(facing), r, paint, sides, oval)

    def ball(self, at, r, paint, u=10, v=6, top_only=False):
        self.m.ball(self.p(at), r, paint, u, v, top_only)

    def pipe(self, pts, r, paint, sides=6, caps=(True, True), closed=False):
        """A bent pipe along a row of points."""
        q = [self.p(p) for p in pts]
        n = len(q)
        rings = []
        ref = None
        for i in range(n):
            a = q[i] - q[i - 1] if (i > 0 or closed) else q[1] - q[0]
            b = q[(i + 1) % n] - q[i] if (i < n - 1 or closed) else q[-1] - q[-2]
            t = (a.normalized() + b.normalized())
            t = t.normalized() if t.length > 1e-6 else a.normalized()
            if ref is None:
                ref = t.cross(Z)
                if ref.length < 1e-3:
                    ref = t.cross(X)
            s = (ref - t * ref.dot(t))
            s = s.normalized() if s.length > 1e-6 else t.cross(X).normalized()
            ref = s
            u = s.cross(t)
            k = 1.0 / max(0.5, math.sqrt(max(0.0, (1 + a.normalized().dot(b.normalized())) / 2)))
            rings.append([q[i] + (s * math.cos(2 * math.pi * j / sides) + u * math.sin(2 * math.pi * j / sides)) * r * min(k, 1.4) for j in range(sides)])
        if closed:
            verts = [p for g in rings for p in g]
            faces = [(i * sides + j, i * sides + (j + 1) % sides, ((i + 1) % n) * sides + (j + 1) % sides, ((i + 1) % n) * sides + j) for i in range(n) for j in range(sides)]
            mids = q

            def out(mid):
                return mid - min(((a + (b - a) * min(max((mid - a).dot(b - a) / max((b - a).length_squared, 1e-9), 0), 1)) for a, b in zip(mids, mids[1:] + mids[:1])), key=lambda c: (c - mid).length_squared)
            self.m.add(verts, faces, paint, True, out)
        else:
            self.m.skin(rings, paint, caps, True)

    def plate(self, pts, thick, paint, both=None):
        """A flat plate of any outline (points going round), so thick; `both`: the paint of its other face."""
        q = [self.p(p) for p in pts]
        n = len(q)
        nn = Vector()
        for i in range(n):
            nn += q[i].cross(q[(i + 1) % n])
        nn.normalize()
        a, b = [p + nn * thick / 2 for p in q], [p - nn * thick / 2 for p in q]
        c = sum(q, Vector()) / n
        self.m.add(a, [tuple(range(n))] if n <= 4 else [(0, i, i + 1) for i in range(1, n - 1)], paint, False, lambda _: nn)
        self.m.add(b, [tuple(range(n))] if n <= 4 else [(0, i, i + 1) for i in range(1, n - 1)], both or paint, False, lambda _: -nn)
        # (its edge: each strip looks away from the plate, whatever its outline)
        for i in range(n):
            j = (i + 1) % n
            w = (q[j] - q[i]).cross(nn)
            self.m.add([a[i], a[j], b[j], b[i]], [(0, 1, 2, 3)], paint, False, lambda _, w=w: w)
        return c

    def loft(self, rings, paint, caps=(True, True), smooth=False, cap_paint=None, closed=True):
        self.m.skin([[self.p(q) for q in ring] for ring in rings], paint, caps, smooth, closed, cap_paint)

    def slab(self, plan, z0, z1, paint, top_paint=None, top=None, bottom=False, smooth=False, bevel=0.0):
        """A plan raised from z0 to z1 in this frame; with `bevel` its upper edge is planed off, which catches the light."""
        top = top or plan
        n = len(plan)
        rows = [[(q[0], q[1], z0) for q in plan]]
        if bevel:
            cx, cy = sum(q[0] for q in top) / n, sum(q[1] for q in top) / n
            w = lambda t: [(lerp(a[0], b[0], t), lerp(a[1], b[1], t)) for a, b in zip(plan, top)]
            e = w((z1 - bevel - z0) / (z1 - z0))
            rows.append([(q[0], q[1], z1 - bevel) for q in e])
            r = max(max(abs(q[0] - cx) for q in top), max(abs(q[1] - cy) for q in top))
            k = 1.0 - bevel / max(r, bevel * 2)
            rows.append([(cx + (q[0] - cx) * k, cy + (q[1] - cy) * k, z1) for q in top])
        else:
            rows.append([(q[0], q[1], z1) for q in top])
        c0 = Vector((sum(q[0] for q in plan) / n, sum(q[1] for q in plan) / n, 0))
        vs = [self.p(q) for row in rows for q in row]
        faces = [(r * n + k, r * n + (k + 1) % n, (r + 1) * n + (k + 1) % n, (r + 1) * n + k) for r in range(len(rows) - 1) for k in range(n)]
        up = self.d((0, 0, 1))
        c = self.p(c0)

        def out(q):
            v = q - c
            return v - up * v.dot(up)
        self.m.add(vs, faces, paint, smooth, out)
        hi = [self.p(q) for q in rows[-1]]
        self.m.add(hi + [sum(hi, Vector()) / n], [(k, (k + 1) % n, n) for k in range(n)], top_paint or paint, False, lambda q: up)
        if bottom:
            lo = [self.p(q) for q in rows[0]]
            self.m.add(lo + [sum(lo, Vector()) / n], [(k, (k + 1) % n, n) for k in range(n)], paint, False, lambda q: -up)


def rr(x0, x1, y0, y1, r, steps=3):
    return Model.round_rect(x0, x1, y0, y1, r, steps)


def oval(a, b, n=20, x=0.0, y=0.0):
    return Model.oval(x, y, a, b, n)


# ---- the men ----------------------------------------------------------------------------------------------------------
_STAND = dict(pel=(0, 0, .95), waist=(0.0, 0, 1.12), chest=(.02, 0, 1.32), neck=(.0, 0, 1.50), head=(.03, 0, 1.63), hip=(0, .09, .92), knee=(.03, .11, .50), foot=(.0, .12, .09),
              sho=(.0, .19, 1.42), elb=(-.04, .27, 1.15), hand=(.07, .25, .92))
POSES = {
    "stand": {},
    "ease": dict(foot=(.0, .17, .09), knee=(.03, .15, .50), elb=(-.10, .27, 1.17), hand=(-.13, .06, 1.02)),
    "gun": dict(pel=(-.05, 0, .92), chest=(.05, 0, 1.30), neck=(.07, 0, 1.47), head=(.13, 0, 1.59), sho=(.06, .19, 1.39), elb=(.24, .27, 1.18), hand=(.47, .15, 1.22), knee=(.10, .14, .50), foot=(-.02, .17, .09)),
    "sit": dict(pel=(0, 0, .50), waist=(.0, 0, .68), chest=(.03, 0, .88), neck=(.03, 0, 1.06), head=(.07, 0, 1.19), hip=(.02, .1, .50), knee=(.42, .14, .52), foot=(.44, .14, .10), sho=(.03, .19, .98), elb=(.20, .27, .74), hand=(.42, .16, .80)),
    "load": dict(chest=(.05, 0, 1.31), elb=(.12, .27, 1.13), hand=(.38, .13, 1.16), knee=(.08, .13, .50), foot=(.02, .18, .09)),
    "look": dict(elb=(.17, .28, 1.35), hand=(.18, .06, 1.61), foot=(.0, .15, .09)),
    "rail": dict(waist=(.05, 0, 1.11), chest=(.13, 0, 1.29), neck=(.17, 0, 1.45), head=(.24, 0, 1.56), sho=(.15, .19, 1.38), elb=(.28, .27, 1.16), hand=(.42, .24, 1.06)),
    "haul": dict(pel=(-.12, 0, .86), waist=(-.10, 0, 1.03), chest=(-.05, 0, 1.22), neck=(-.03, 0, 1.38), head=(.02, 0, 1.50), hip=(-.12, .09, .84), knee=(.12, .13, .52), foot=(.2, .14, .09), sho=(-.02, .19, 1.31), elb=(.18, .24, 1.12), hand=(.42, .10, 1.10)),
    "kneel": dict(pel=(0, 0, .56), waist=(.03, 0, .73), chest=(.08, 0, .93), neck=(.10, 0, 1.10), head=(.15, 0, 1.22), hip=(0, .09, .54), knee=(.30, .13, .40), foot=(.12, .14, .09), sho=(.09, .19, 1.03), elb=(.22, .26, .80), hand=(.42, .15, .78)),
    "point": dict(elb=(.12, .30, 1.30), hand=(.30, .26, 1.38)),
}


def man(F, pose="stand", vest=True, hat="helmet", load=None, sides=4):
    """A sailor, about 200 faces: `load` puts a round in his arms."""
    j = dict(_STAND)
    j.update(POSES[pose])
    J = {k: Vector(v) for k, v in j.items()}
    mir = lambda v, s: Vector((v.x, v.y * s, v.z))

    def ring(c, a, b, n=6):
        return [(c.x + math.cos(2 * math.pi * k / n) * b, c.y + math.sin(2 * math.pi * k / n) * a, c.z) for k in range(n)]
    top, mid = ("vest", 1.16) if vest else ("shirt", 1.0)
    F.loft([ring(J["pel"], .15, .11), ring(J["waist"], .145, .105)], "suit", (True, False), True)
    F.loft([ring(J["waist"], .15 * mid, .11 * mid), ring(J["chest"], .175 * mid, .125 * mid), ring(J["neck"] - Vector((0, 0, .05)), .15, .085), ring(J["neck"] + Vector((0, 0, .02)), .05, .05)], top, (True, False), True)
    h = J["head"]
    F.loft([ring(h - Vector((0, 0, .11)), .055, .06), ring(h - Vector((.0, 0, .05)), .075, .085), ring(h + Vector((0, 0, .04)), .08, .095)], "skin", (True, False), True)
    if hat == "helmet":
        F.loft([ring(h + Vector((0, 0, .01)), .125, .14, 7), ring(h + Vector((0, 0, .09)), .095, .11, 7), ring(h + Vector((0, 0, .135)), .03, .04, 7)], "helmet", (False, True), True)
    elif hat == "cap":
        F.loft([ring(h + Vector((0, 0, .03)), .09, .105, 8), ring(h + Vector((0, 0, .09)), .115, .13, 8), ring(h + Vector((-.01, 0, .115)), .09, .10, 8)], "flash", (True, True), True)
    elif hat == "hood":
        F.loft([ring(h - Vector((.01, 0, .13)), .13, .13, 7), ring(h + Vector((-.02, 0, .02)), .10, .105, 7), ring(h + Vector((-.01, 0, .11)), .06, .07, 7)], "flash", (True, True), True)
    else:
        F.loft([ring(h + Vector((-.01, 0, .02)), .085, .10, 7), ring(h + Vector((-.01, 0, .10)), .05, .06, 7)], "gunmetal", (True, True), True)
    for s in (1, -1):
        hip, knee, foot, sho, elb, hand = (mir(J[k], s) for k in ("hip", "knee", "foot", "sho", "elb", "hand"))
        F.rod(hip, knee, .085, "suit", .062, sides, (False, False))
        F.rod(knee, foot, .062, "suit", .05, sides, (False, False))
        F.box(foot + Vector((.045, 0, -.045)), (.27, .10, .10), "gunmetal", top=(.7, .8))
        F.rod(sho, elb, .062, "shirt", .05, sides, (True, False))
        F.rod(elb, hand, .05, "shirt", .036, sides, (False, False))
        F.rod(hand - (hand - elb).normalized() * .02, hand + (hand - elb).normalized() * .09, .042, "skin", .03, 4, (False, True))
    if load == "shell":
        c = (mir(J["hand"], 1) + mir(J["hand"], -1)) * .5 + Vector((.06, 0, .06))
        F.lathe(c - Vector((.0, .42, 0)), (0, 1, 0), [(0, .065), (.55, .065), (.62, .058), (.84, .01)], "ammo", 8)
    elif load == "clip":
        c = (mir(J["hand"], 1) + mir(J["hand"], -1)) * .5 + Vector((.05, 0, .08))
        F.box(c, (.22, .28, .42), "ammo", top=(.8, .7))
    elif load == "drum":
        c = (mir(J["hand"], 1) + mir(J["hand"], -1)) * .5 + Vector((.08, 0, .05))
        F.lathe(c - Vector((0, .1, 0)), (0, 1, 0), [(0, .19), (.2, .19)], "gunmetal", 10)


# ---- rails, ladders, doors, and what hangs on a wall ----------------------------------------------------------------------
def rail(m, pts, high=1.05, every=1.7, wires=3, paint="upper", wire="rope", r=.024, gaps=(), ends=True, on=None):
    """Guard rails along a row of points: a stanchion with its foot every so far, and wires between. `on(p)` says which part."""
    pts = [Vector(p) for p in pts]
    posts = []
    for a, b in zip(pts, pts[1:]):
        n = max(1, int(round((b - a).length / every)))
        posts += [a.lerp(b, k / n) for k in range(n)]
    posts.append(pts[-1])
    for i, p in enumerate(posts):
        if on:
            m.use(on(p))
        m.rod(p - Z * .03, p + Z * high, r, paint, sides=4, caps=(False, True), smooth=False)
        if i < len(posts) - 1:
            q = posts[i + 1]
            if any(abs((p.x + q.x) / 2 - g) < every * .5 for g in gaps):
                continue
            for w in range(wires):
                z = high * (1.0 - w / wires) - .02
                m.rod(p + Z * z, q + Z * z, .011, wire, sides=3, caps=(False, False), smooth=False)


def bulwark(m, pts, high, paint="upper", thick=.05, ribs=1.1, cap=True, inner=None, centre=None):
    """A splinter screen along a row of points: a thin wall with a rolled edge and ribs on its inner side (toward `centre`)."""
    pts = [Vector(p) for p in pts]
    n = len(pts)
    nrm = []
    for i in range(n):
        t = (pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)])
        s = Vector((t.y, -t.x, 0)).normalized()
        c = Vector(centre) if centre is not None else sum(pts, Vector()) / n
        nrm.append(s if s.dot(pts[i] - c) > 0 else -s)
    o = [[p + v * thick / 2 + Z * z for p, v in zip(pts, nrm)] for z in (-.03, high)]
    q = [[p - v * thick / 2 + Z * z for p, v in zip(pts, nrm)] for z in (-.03, high)]
    f = [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)]
    near = lambda c: min(range(n), key=lambda i: (pts[i].x - c.x) ** 2 + (pts[i].y - c.y) ** 2)
    m.add(o[0] + o[1], f, paint, True, lambda c: nrm[near(c)])
    m.add(q[0] + q[1], f, inner or paint, True, lambda c: -nrm[near(c)])
    if cap:
        w = thick * .5 + .035
        for a, b, na, nb in zip(pts, pts[1:], nrm, nrm[1:]):
            m.add([a + na * w + Z * high, b + nb * w + Z * high, b - nb * w + Z * high, a - na * w + Z * high,
                   a + na * w + Z * (high - .05), b + nb * w + Z * (high - .05), b - nb * w + Z * (high - .05), a - na * w + Z * (high - .05)],
                  [(0, 1, 2, 3), (0, 1, 5, 4), (3, 2, 6, 7)], paint, False, lambda c, a=a, b=b, na=na: (c - (a + b) / 2 - Z * (high - .06)))
    for i in (0, n - 1):
        e = (pts[0] - pts[1]) if i == 0 else (pts[-1] - pts[-2])
        m.add([o[0][i], o[1][i], q[1][i], q[0][i]], [(0, 1, 2, 3)], paint, False, lambda c, e=e: e)
    if ribs:
        run = 0.0
        for i in range(n - 1):
            d = (pts[i + 1] - pts[i]).length
            run += d
            if run >= ribs:
                run = 0.0
                p, v = pts[i + 1], nrm[i + 1]
                t = Vector((v.y, -v.x, 0))
                a = p - v * thick / 2
                m.add([a, a - v * .26, a - v * .05 + Z * (high - .08), a + Z * (high - .08)], [(0, 1, 2, 3)], paint, False, lambda c, t=t: t)
                m.add([a, a - v * .26, a - v * .05 + Z * (high - .08), a + Z * (high - .08)], [(0, 1, 2, 3)], paint, False, lambda c, t=t: -t)


def tub(m, at, r, high=1.05, sides=20, open_to=None, gap=40.0, paint="upper", floor="deck", ribs=1.2, shelf=0.0):
    """A gun tub: a round splinter screen, with an opening toward a bearing (degrees), ribs inside and a floor."""
    at = Vector(at)
    if open_to is None:
        a = [2 * math.pi * k / sides for k in range(sides + 1)]
    else:
        lo, hi = math.radians(open_to + gap / 2), math.radians(open_to + 360 - gap / 2)
        a = [lerp(lo, hi, k / sides) for k in range(sides + 1)]
    pts = [at + Vector((math.cos(t) * r, math.sin(t) * r, 0)) for t in a]
    bulwark(m, pts, high, paint, ribs=ribs, centre=at)
    if floor:
        m.disc(at + Z * .025, Z, r, floor, sides)
    if shelf:                                        # (a tub that stands out over the side: its floor has a rim and an underside)
        m.lathe(at - Z * shelf, Z, [(0, r * .82), (shelf * .55, r + .03), (shelf + .02, r + .03)], paint, sides, (True, False))


def ladder(F, foot, high, wide=.42, off=.14, paint="upper", step=.32):
    """A vertical ladder on a wall: the wall is behind it (-x of the frame), its foot at `foot`."""
    f = Vector(foot)
    for s in (-1, 1):
        F.bar(f + Vector((off, s * wide / 2, 0)), f + Vector((off, s * wide / 2, high)), .045, .02, paint, up=(1, 0, 0))
        for k in (0.12, 0.88):
            F.bar(f + Vector((-.03, s * wide / 2, high * k)), f + Vector((off, s * wide / 2, high * k)), .03, .03, paint)
    n = int(high / step)
    for k in range(1, n + 1):
        z = high * k / (n + 1)
        F.rod(f + Vector((off, -wide / 2, z)), f + Vector((off, wide / 2, z)), .014, paint, sides=4, caps=(False, False))


def stairs(m, foot, head, wide=.62, paint="upper", rails=True, tread="deck"):
    """An inclined ladder between two decks, with treads and hand rails."""
    a, b = Vector(foot), Vector(head)
    run = Vector((b.x - a.x, b.y - a.y, 0))
    s = Vector((run.y, -run.x, 0))
    s = s.normalized() if s.length > 1e-6 else Y.copy()
    F = Frame(m, (0, 0, 0))
    for h in (-1, 1):
        o = s * h * wide / 2
        F.bar(a + o, b + o, .035, .20, paint)
        if rails:
            for t in (.08, .5, .95):
                p = a.lerp(b, t) + o
                m.rod(p, p + Z * .92, .016, paint, sides=4, caps=(False, True))
            m.rod(a.lerp(b, .03) + o + Z * .92, b + o + Z * .92, .019, paint, sides=5)
    n = max(3, int((b.z - a.z) / .26))
    d = run.normalized() if run.length > 1e-6 else X
    for k in range(1, n):
        p = a.lerp(b, k / n)
        m.add([p + s * wide / 2 - d * .1, p - s * wide / 2 - d * .1, p - s * wide / 2 + d * .1, p + s * wide / 2 + d * .1], [(0, 1, 2, 3)], tread, False, lambda q: Z)
        m.add([q - Z * .035 for q in (p + s * wide / 2 - d * .1, p - s * wide / 2 - d * .1, p - s * wide / 2 + d * .1, p + s * wide / 2 + d * .1)], [(0, 1, 2, 3)], paint, False, lambda q: -Z)
        for w in (-1, 1):
            a_, b_ = p + s * wide / 2 + d * .1 * w, p - s * wide / 2 + d * .1 * w
            m.add([a_, b_, b_ - Z * .035, a_ - Z * .035], [(0, 1, 2, 3)], paint, False, lambda q, w=w: d * w)


def door(F, foot, wide=.68, high=1.62, sill=.28, ajar=0.0, paint="door"):
    """A watertight door on a wall (the wall faces +x of the frame): rounded, proud of its coaming, with its dogs."""
    f = Vector(foot)
    c = f + Vector((0, 0, sill + high / 2))
    plan = rr(high / 2, -high / 2, -wide / 2, wide / 2, .16, 1)
    out = rr(high / 2 + .07, -high / 2 - .07, -wide / 2 - .07, wide / 2 + .07, .21, 1)
    n = len(plan)
    A, B, C = [(.055, q[1] + c.y, q[0] + c.z) for q in out], [(.055, q[1] + c.y, q[0] + c.z) for q in plan], [(-.02, q[1] + c.y, q[0] + c.z) for q in out]
    A, B, C = ([Vector((v[0] + f.x, v[1], v[2])) for v in L] for L in (A, B, C))
    P = lambda L: [F.p(v) for v in L]
    way = F.d((1, 0, 0))
    F.m.add(P(A) + P(B), [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)], "upper", False, lambda q: way)
    F._put(P(C) + P(A), [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)], "upper", False, c)
    G = F
    if ajar:                                          # (hooked back, the dark of the passage behind it)
        q = [F.p(v - Vector((.03, 0, 0))) for v in B]
        F.m.add(q, [(0, i, i + 1) for i in range(1, n - 1)], "black", False, lambda _: way)
        G = F.sub(f + Vector((.06, wide / 2, 0)), ajar)
        G = Frame(F.m, G.p((-f.x, -f.y - wide / 2, -f.z)), base=G.r)
    face = [Vector((v.x + .035, v.y, v.z)) for v in B]
    F2 = [G.p(v) for v in face]
    G.m.add(F2, [(0, i, i + 1) for i in range(1, n - 1)], paint, False, lambda _: G.d((1, 0, 0)))
    if ajar:
        G.m.add([G.p(v) for v in B], [(0, i, i + 1) for i in range(1, n - 1)], paint, False, lambda _: G.d((-1, 0, 0)))
    G._put([G.p(v) for v in B] + F2, [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)], paint, False, c)
    for z, s in ((.26, 1), (.74, 1), (.5, -1)):
        G.box(f + Vector((.10, s * (wide / 2 - .06), sill + high * z)), (.04, .16, .035), "steel")
    G.lathe(f + Vector((.09, 0, sill + high * .52)), (1, 0, 0), [(0, .04), (.05, .035)], "steel", 6)


def scuttle(F, at, r=.17, sides=12):
    """A round window: brass rim standing proud, dark glass, an eyebrow over it."""
    a = Vector(at)
    F.lathe(a - Vector((.03, 0, 0)), (1, 0, 0), [(0, r * 1.36), (.07, r * 1.04)], "steel", sides, (False, False))
    F.disc(a + Vector((.03, 0, 0)), (1, 0, 0), r * 1.05, "glass", sides)
    F.pipe([a + Vector((.02, math.cos(t) * r * 1.6, math.sin(t) * r * 1.6)) for t in (math.radians(d) for d in (30, 90, 150))], .022, "upper", 3, (False, False))


def locker(F, at, size=(.9, .5, .8), paint="upper", lids=2):
    """A ready-use locker standing on a deck (its lid slopes to the front)."""
    a = Vector(at)
    lx, ly, lz = size
    F.slab([(a.x + lx / 2, a.y + ly / 2), (a.x - lx / 2, a.y + ly / 2), (a.x - lx / 2, a.y - ly / 2), (a.x + lx / 2, a.y - ly / 2)], a.z - .02, a.z + lz * .84, paint)
    F.box(a + Vector((0, 0, lz * .9)), (lx + .06, ly + .06, lz * .12), paint, top=(.96, .9))
    for k in range(lids):
        F.box(a + Vector((lx / 2 + .012, (k - (lids - 1) / 2) * ly / lids, lz * .45)), (.03, ly / lids * .84, lz * .62), "door")
        F.box(a + Vector((lx / 2 + .035, (k - (lids - 1) / 2) * ly / lids, lz * .48)), (.03, .12, .03), "steel")


def mushroom(F, at, r=.32, high=.85, sides=10, paint="upper"):
    a = Vector(at)
    F.lathe(a - Vector((0, 0, .02)), (0, 0, 1), [(0, r * .78), (.06, r * .75), (.08, r * .55), (high * .72, r * .55)], paint, sides, (False, False))
    F.lathe(a + Vector((0, 0, high * .68)), (0, 0, 1), [(0, r * .92), (.05, r), (high * .18, r * .88), (high * .29, r * .3)], paint, sides, (True, False))


def cowl(F, at, r=.36, high=1.7, sides=14, paint="upper"):
    """A cowl ventilator: a trunk that bends over to a wide mouth facing +x."""
    a = Vector(at)
    rings = []
    k = r / .36
    for d, z, rad, tilt in ((0, 0, .6, 0), (0, high - .55 * k, .6, 0), (.05 * k, high - .3 * k, .68, 28), (.2 * k, high - .06 * k, .84, 62), (.42 * k, high, 1.05, 88)):
        t = math.radians(tilt)
        ax, up = Vector((math.cos(t), 0, -math.sin(t))), Vector((0, 1, 0))
        rings.append([a + Vector((d, 0, z)) + (ax * math.cos(2 * math.pi * i / sides) + up * math.sin(2 * math.pi * i / sides)) * r * rad for i in range(sides)])
    F.loft(rings, paint, (False, False), True)
    m = rings[-1]
    c = sum((Vector(v) for v in m), Vector()) / sides
    inn = [c + (Vector(v) - c) * .88 for v in m]
    F.m.add([F.p(v) for v in m] + [F.p(v) for v in inn], [(i, (i + 1) % sides, sides + (i + 1) % sides, sides + i) for i in range(sides)], paint, False, lambda q: F.d((1, 0, 0)))
    F.m.add([F.p(v - Vector((.12 * k, 0, 0))) for v in inn] + [F.p(c - Vector((.12 * k, 0, 0)))], [(i, (i + 1) % sides, sides) for i in range(sides)], "black", False, lambda q: F.d((1, 0, 0)))
    F.m.add([F.p(v) for v in inn] + [F.p(v - Vector((.12 * k, 0, 0))) for v in inn], [(i, (i + 1) % sides, sides + (i + 1) % sides, sides + i) for i in range(sides)], "black", True, lambda q: F.p(c) - q)


def hatch(F, at, long=1.1, wide=.8, high=.4, open_=False):
    a = Vector(at)
    F.slab([(q[0] + a.x, q[1] + a.y) for q in rr(long / 2, -long / 2, -wide / 2, wide / 2, .14, 2)], a.z - .02, a.z + high, "upper", "black" if open_ else "upper")
    if open_:
        F.box(a + Vector((-long / 2 - .08, 0, high + wide * .40)), (.07, wide * 1.05, wide * .98), "upper", pitch=-14)
        for y in (-.3, .3):                                 # (its hinges)
            F.bar(a + Vector((-long / 2 + .04, y * wide, high - .05)), a + Vector((-long / 2 - .16, y * wide, high + .08)), .08, .05, "steel")
    else:
        F.slab([(q[0] + a.x, q[1] + a.y) for q in rr(long / 2 + .05, -long / 2 - .05, -wide / 2 - .05, wide / 2 + .05, .16, 2)], a.z + high, a.z + high + .07, "upper", bevel=.025)
        for x in (-.32, .32):
            for y in (-1, 1):
                F.box(a + Vector((x * long, y * (wide / 2 + .06), high)), (.06, .08, .14), "steel")
        F.lathe(a + Vector((0, 0, high + .07)), (0, 0, 1), [(0, .16), (.05, .16), (.06, .12)], "steel", 10)


def reel(F, at, r=.42, wide=.7, paint="upper", rope="rope"):
    """A wire or hawser reel on its two stands."""
    a = Vector(at)
    z = r + .12
    F.lathe(a + Vector((0, -wide / 2, z)), (0, 1, 0), [(.04, r * .74), (wide - .04, r * .74)], rope, 12, (False, False))
    for s in (-1, 1):
        F.lathe(a + Vector((0, s * (wide / 2 - .05), z)), (0, s, 0), [(0, r), (.07, r)], paint, 12)
        F.bar(a + Vector((-r * .7, s * (wide / 2 + .1), -.02)), a + Vector((0, s * (wide / 2 + .1), z)), .07, .07, paint)
        F.bar(a + Vector((r * .7, s * (wide / 2 + .1), -.02)), a + Vector((0, s * (wide / 2 + .1), z)), .07, .07, paint)
    F.rod(a + Vector((0, -wide / 2 - .16, z)), a + Vector((0, wide / 2 + .16, z)), .045, "steel", sides=6)


def hose(F, at, r=.24):
    """A fire hose flaked on its rack on a wall, and the hydrant beside it."""
    a = Vector(at)
    F.lathe(a, (1, 0, 0), [(0, r), (.12, r), (.13, r * .4)], "canvas", 12, (False, True))
    F.pipe([a + Vector((.06, -r - .16, -.8)), a + Vector((.06, -r - .16, .05)), a + Vector((.06, -r + .02, .05))], .035, "upper", 6)
    F.lathe(a + Vector((.09, -r - .16, .05)), (1, 0, 0), [(0, .05), (.05, .05), (.055, .1), (.075, .1)], "red", 8)


def pipe_run(F, a, b, n=2, r=.035, gap=.11, paint="upper", clips=1.2):
    """Pipes side by side along a wall, held by clips."""
    a, b = Vector(a), Vector(b)
    for k in range(n):
        o = Vector((r + .02, 0, -k * gap)) if abs((b - a).z) < abs((b - a).y) + abs((b - a).x) else Vector((r + .02, k * gap, 0))
        F.rod(a + o, b + o, r * (1.0 if k else 1.35), paint, sides=6)
    c = max(2, int((b - a).length / clips))
    for k in range(c):
        p = a.lerp(b, (k + .5) / c)
        F.box(p + Vector((.03, 0, -(n - 1) * gap / 2)) if abs((b - a).z) < abs((b - a).y) + abs((b - a).x) else p + Vector((.03, (n - 1) * gap / 2, 0)),
              (.06, .05, (n - 1) * gap + .1) if abs((b - a).z) < abs((b - a).y) + abs((b - a).x) else (.06, (n - 1) * gap + .1, .05), paint)


def raft(F, at, long=2.3, wide=1.15, tube=.15, paint="float", tilt=0.0, stack=1, legs=True):
    """Carley floats: a fat oval tube with a slatted floor, lashed on a rack; `stack` of them, one on another. The frame's
    +z is out of the float's own plane."""
    a = Vector(at)
    G = F.sub(a, 0, 0, tilt)
    for s in range(stack):
        z = tube + s * tube * 1.9
        pts = [(q[0], q[1], z) for q in rr(long / 2 - tube, -long / 2 + tube, -wide / 2 + tube, wide / 2 - tube, wide * .34, 2)]
        G.pipe(pts, tube, paint, 8, closed=True)
        for k in range(-2, 3):
            G.bar((k * long * .15, -wide / 2 + tube, z - tube * .5), (k * long * .15, wide / 2 - tube, z - tube * .5), .09, .025, "boat")
        for y in (-.16, .16):
            G.bar((-long / 2 + tube, y, z - tube * .7), (long / 2 - tube, y, z - tube * .7), .09, .025, "boat")
        for k in (-.3, .3):
            G.pipe([(k * long, -wide / 2 - .015, z), (k * long, -wide / 2 + tube, z + tube + .012), (k * long, -wide / 2 + 2 * tube, z + .02)], .022, "rope", 4)
            G.pipe([(k * long, wide / 2 + .015, z), (k * long, wide / 2 - tube, z + tube + .012), (k * long, wide / 2 - 2 * tube, z + .02)], .022, "rope", 4)
    if legs:
        for k in (-.3, .3):
            G.bar((k * long, -wide / 2, -.04), (k * long, wide / 2, -.04), .07, .09, "upper")


def lifebuoy(F, at, r=.36):
    """A ring buoy hung on a rail or a wall."""
    a = Vector(at)
    F.pipe([a + Vector((.05, math.cos(2 * math.pi * k / 12) * r * .78, math.sin(2 * math.pi * k / 12) * r * .78)) for k in range(12)], r * .2, "flash", 6, closed=True)


# ---- ground tackle ----------------------------------------------------------------------------------------------------
def chain(m, pts, z_of, size=.30, paint="steel"):
    """A cable laid on the deck, link by link (each other link on its edge)."""
    pts = [Vector(p) for p in pts]
    L = [(b - a).length for a, b in zip(pts, pts[1:])]
    n = max(2, int(sum(L) / (size * .78)))
    F = Frame(m, (0, 0, 0))
    for k in range(n):
        d = (k + .5) / n * sum(L)
        i = 0
        while i < len(L) - 1 and d > L[i]:
            d -= L[i]
            i += 1
        a, b = pts[i], pts[i + 1]
        p = a.lerp(b, d / L[i])
        yaw = math.degrees(math.atan2(b.y - a.y, b.x - a.x))
        z = z_of(p.x, p.y)
        w, h = (size * .56, size * .2) if k % 2 == 0 else (size * .2, size * .42)
        F.box((p.x, p.y, z + size * (.12 if k % 2 == 0 else .2)), (size, w, h), paint, yaw=yaw, top=(.86, .8))


def capstan(F, at, r=.42, high=.95):
    a = Vector(at)
    F.lathe(a - Vector((0, 0, .02)), (0, 0, 1), [(0, r * 1.5), (.09, r * 1.5), (.10, r * 1.05), (.2, r * .98), (high * .45, r * .72), (high * .78, r * .86), (high * .82, r * 1.12), (high, r * 1.05), (high + .02, r * .8)], "steel", 16)
    for k in range(8):
        t = 2 * math.pi * k / 8
        F.bar(a + Vector((math.cos(t) * r * .98, math.sin(t) * r * .98, .2)), a + Vector((math.cos(t) * r * .84, math.sin(t) * r * .84, high * .76)), .06, .05, "steel", up=(math.cos(t), math.sin(t), 0))


def bitts(F, at, k=1.0, sides=10):
    """A pair of bollards on their bed, along x."""
    a = Vector(at)
    F.box(a + Vector((0, 0, .03)), (1.55 * k, .55 * k, .08), "steel", top=(.96, .9))
    for s in (-1, 1):
        F.lathe(a + Vector((s * .48 * k, 0, .05)), (0, 0, 1), [(0, .2 * k), (.52 * k, .19 * k), (.55 * k, .25 * k), (.66 * k, .22 * k)], "steel", sides, (False, True))


def fairlead(F, at, k=1.0):
    """A closed chock at the deck's edge: a ring of steel to pass a hawser through (it looks out along +x)."""
    a = Vector(at)
    F.pipe([a + Vector((0, math.cos(2 * math.pi * i / 10) * .30 * k, .24 * k + math.sin(2 * math.pi * i / 10) * .19 * k)) for i in range(10)], .075 * k, "steel", 5, closed=True)
    F.box(a + Vector((0, 0, .02)), (.26 * k, .8 * k, .06), "steel")


def anchor(m, p, n, k=1.0, paint="steel"):
    """A stockless anchor hove home at the hawse: the pipe's rolled lip, the shank, the crown and the two flukes."""
    n = Vector(n).normalized()
    F = Frame(m, p, math.degrees(math.atan2(n.y, n.x)), math.degrees(math.asin(max(-1, min(1, n.z)))))
    F.pipe([(.03, math.cos(2 * math.pi * i / 14) * .46 * k, math.sin(2 * math.pi * i / 14) * .56 * k) for i in range(14)], .09 * k, "upper", 6, closed=True)
    F.disc((.02, 0, 0), (1, 0, 0), .48 * k, "black", 14, .82)
    F.rod((.05, 0, .1 * k), (.2 * k, 0, -.78 * k), .12 * k, paint, .1 * k, 8)
    F.box((.22 * k, 0, -.86 * k), (.34 * k, 1.05 * k, .3 * k), paint, top=(.8, .9))
    for s in (-1, 1):
        F.loft([[(.12 * k, s * .30 * k, -.86 * k), (.40 * k, s * .30 * k, -.86 * k), (.40 * k, s * .56 * k, -.86 * k), (.12 * k, s * .56 * k, -.86 * k)],
                [(.14 * k, s * .38 * k, -.1 * k), (.24 * k, s * .38 * k, -.1 * k), (.24 * k, s * .50 * k, -.1 * k), (.14 * k, s * .50 * k, -.1 * k)]], paint, (True, True))


def breakwater(m, h, x, half, high=.8, back=2.2, zdeck=None, ribs=6):
    """A vee of plating across the forecastle, its foot on the deck, propped behind by brackets."""
    F = Frame(m, (0, 0, 0))
    for hand in (PORT, STBD):
        pts = []
        for k in range(7):
            t = k / 6
            xx, y = x - back * t, hand * half * t
            pts.append(Vector((xx, y, zdeck(xx, y) - .03)))
        up = Vector((.22 * high, 0, high))
        a, b = pts, [p + up for p in pts]
        n = len(pts)
        f = [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)]
        m.add(a + b, f, "upper", False, lambda q: X + Y * hand * .3)
        m.add([p - X * .05 for p in a] + [p - X * .05 for p in b], f, "upper", False, lambda q: -X)
        for p, q in zip(b, b[1:]):
            F.bar(p - X * .03, q - X * .03, .12, .06, "upper")
        for i in range(ribs):
            p = a[0].lerp(a[-1], (i + .6) / (ribs + .2))
            z = zdeck(p.x - .55, p.y) - .02
            for way in (1, -1):
                m.add([p - X * .04, Vector((p.x - .62, p.y, z)), p + up * .82 - X * .05], [(0, 1, 2)], "upper", False, lambda q, w=way: Y * w)


# ---- boats, floats ------------------------------------------------------------------------------------------------------
def boat(F, at, long=7.8, beam=2.1, deep=.95, kind="whaler", cover=False, paint="boat"):
    """A ship's boat on the frame's x: a hull with sheer and a keel, thwarts and bottom boards (or a canvas cover)."""
    a = Vector(at)
    tr = kind != "whaler"                                 # (a motor boat has a transom)
    st = (-.5, -.47, -.38, -.2, 0, .2, .38, .47, .5)
    out, inn = [], []
    for t in st:
        w = beam / 2 * max(.03, 1 - abs(t / .5) ** (2.6 if t > 0 or not tr else 6)) ** .62 if not (tr and t < 0) else beam / 2 * lerp(1, .78, abs(t / .5) ** 2)
        sh = deep * (1 + .32 * (2 * abs(t)) ** 2.2)
        k0 = .10 * deep * (2 * abs(t)) ** 3
        prof = ((1, 1), (.97, .62), (.82, .3), (.45, .08), (0, 0), (-.45, .08), (-.82, .3), (-.97, .62), (-1, 1))
        out.append([a + Vector((t * long, w * c, k0 + (sh - k0) * s)) for c, s in prof])
        inn.append([a + Vector((t * long * .985, w * .93 * c, k0 + .05 + (sh - k0 - .05) * s)) for c, s in prof])
    F.loft(out, paint, (True, True), True, closed=False)
    rim = [r[0] for r in out] + [r[-1] for r in reversed(out)]
    F.pipe(rim, .04, "planks", 5, closed=True)
    F.bar(a + Vector((-long * .46, 0, -.03)), a + Vector((long * .47, 0, .02)), .07, .16, paint)
    if cover:
        rows = [[r[0], a * 0 + (r[0] + r[-1]) / 2 + Vector((0, 0, deep * .34 * (1 - (2 * abs(t)) ** 4))), r[-1]] for r, t in zip(out, st)]
        F.m.sheet([[F.p(q + Vector((0, 0, .03))) for q in r] for r in rows], "canvas", Z)
        for t in range(1, len(st) - 1):
            F.pipe([rows[t][0] + Vector((0, 0, -.22)), rows[t][0] + Vector((0, 0, .05)), rows[t][1] + Vector((0, 0, .05)), rows[t][2] + Vector((0, 0, .05)), rows[t][2] + Vector((0, 0, -.22))], .014, "rope", 3)
    else:
        n = len(inn[0])
        vs = [F.p(q) for r in inn for q in r]
        c = F.p(a + Vector((0, 0, deep)))
        F.m.add(vs, [(i * n + j, i * n + j + 1, (i + 1) * n + j + 1, (i + 1) * n + j) for i in range(len(inn) - 1) for j in range(n - 1)], paint, True, lambda q: Vector(((c.x - q.x) * .02, c.y - q.y, 0)) + Z * .5)
        if kind == "whaler":
            for t in (-.32, -.16, 0, .16, .32):
                w = beam * .46 * (1 - abs(t / .5) ** 2.6) ** .62
                F.bar(a + Vector((t * long, -w, deep * .72)), a + Vector((t * long, w, deep * .72)), .24, .04, "planks")
            for s in (-1, 1):
                F.rod(a + Vector((-long * .3, s * .3, deep * .82)), a + Vector((long * .34, s * .22, deep * .84)), .03, "planks", sides=5)
        else:                                             # (an engine box, a cuddy forward with a window, a sternsheet)
            F.box(a + Vector((-long * .06, 0, deep * .46)), (long * .2, beam * .4, deep * .86), paint, top=(.92, .9))
            F.box(a + Vector((long * .23, 0, deep * 1.08)), (long * .26, beam * .72, deep * .62), paint, top=(.86, .84))
            for s in (-1, 1):
                F.box(a + Vector((long * .23, s * beam * .345, deep * 1.13)), (long * .18, .03, deep * .22), "glass")
            F.bar(a + Vector((-long * .34, -beam * .36, deep * .66)), a + Vector((-long * .34, beam * .36, deep * .66)), .5, .05, "planks")
        F.rod(a + Vector((-long * .5, 0, deep * 1.4)), a + Vector((-long * .52, 0, deep * .1)), .05, "planks", sides=5)


def davits(F, at, long=7.8, high=3.9, out=1.35, lift=1.05, beam=2.1, deep=.95):
    """A pair of round-bar davits for a boat hung along x: `at` is the deck at the davits' line, `out` how far they reach
    to +y; the boat's keel hangs `lift` over the deck. Falls with their blocks, and the gripes across her."""
    a = Vector(at)
    for s in (-1, 1):
        x = s * long * .34
        F.lathe(a + Vector((x, 0, -.02)), (0, 0, 1), [(0, .2), (.1, .2), (.12, .12), (.5, .11)], "upper", 10)
        arc = [(x, 0, .1), (x, 0, high * .55)] + [(x, out * (1 - math.cos(t)), high * .55 + high * .45 * math.sin(t)) for t in (math.radians(d) for d in (22, 45, 68, 90))]
        F.pipe([a + Vector(p) for p in arc], .075, "upper", 8)
        top = a + Vector((x, out, high))
        gun = lift + deep * 1.12
        for z in (high - .18, gun + .12):
            F.box(a + Vector((x, out, z)), (.13, .1, .22), "steel")
        for d in (-.045, .045):
            F.rod(top + Vector((d, 0, -.2)), a + Vector((x + d, out, gun + .1)), .014, "rope", sides=3, caps=(False, False))
        F.rod(top + Vector((0, 0, -.05)), top - Vector((0, 0, .1)), .03, "steel", sides=5)
        F.pipe([a + Vector((x * .7, out - beam * .5 - .08, lift + deep * 1.05)), a + Vector((x * .7, out - beam * .3, lift + .2)), a + Vector((x * .7, out + beam * .3, lift + .2)), a + Vector((x * .7, out + beam * .5 + .06, lift + deep * 1.05))], .025, "canvas", 4)
        F.rod(a + Vector((x * .7, out - beam * .5 - .08, lift + deep * 1.05)), a + Vector((x, .04, high * .48)), .018, "rope", sides=3)


def paravane(F, at, long=2.9):
    a = Vector(at)
    F.lathe(a + Vector((-long / 2, 0, .42)), (1, 0, 0), [(0, .03), (.35, .16), (.9, .23), (long * .75, .22), (long - .1, .1), (long, .02)], "upper", 12)
    F.box(a + Vector((long * .08, 0, .42)), (.5, 1.25, .05), "steel")
    F.box(a + Vector((-long * .43, 0, .42)), (.3, .6, .04), "steel")
    F.box(a + Vector((-long * .43, 0, .42)), (.3, .04, .6), "steel")
    for x in (-.22, .25):
        F.box(a + Vector((x * long, 0, .1)), (.12, .5, .24), "upper")


# ---- signalling, lookouts ---------------------------------------------------------------------------------------------
def lamp(F, at, r=.17, high=1.25):
    """A signalling projector on its stand, facing +x."""
    a = Vector(at)
    F.lathe(a - Vector((0, 0, .02)), (0, 0, 1), [(0, .11), (.05, .1), (.07, .04), (high - r, .035)], "upper", 8)
    F.pipe([a + Vector((0, -r * 1.12, high + .02)), a + Vector((0, -r * .9, high - r * .9)), a + Vector((0, r * .9, high - r * .9)), a + Vector((0, r * 1.12, high + .02))], .02, "upper", 4)
    F.lathe(a + Vector((-r * .9, 0, high)), (1, 0, 0), [(0, r * .55), (r * .5, r * .95), (r * 1.7, r)], "upper", 12, (True, False))
    F.disc(a + Vector((r * .75, 0, high)), (1, 0, 0), r * .95, "lamp", 12)


def searchlight(F, at, r=.5, elev=6.0, stand=.7):
    a = Vector(at)
    F.lathe(a - Vector((0, 0, .02)), (0, 0, 1), [(0, r * .8), (.08, r * .8), (.1, r * .45), (stand * .8, r * .4)], "upper", 12)
    for s in (-1, 1):
        F.bar(a + Vector((0, s * r * 1.12, stand * .55)), a + Vector((0, s * r * 1.12, stand + r * 1.05)), .16, .05, "upper", up=(0, 1, 0))
    F.bar(a + Vector((0, -r * 1.12, stand * .6)), a + Vector((0, r * 1.12, stand * .6)), .2, .1, "upper")
    G = F.sub(a + Vector((0, 0, stand + r)), 0, elev)
    G.lathe((-r * .85, 0, 0), (1, 0, 0), [(0, r * .35), (r * .15, r * .72), (r * .55, r * .97), (r * 1.6, r), (r * 1.62, r * 1.06), (r * 1.75, r * 1.06)], "upper", 18, (True, False))
    G.disc((r * .72, 0, 0), (1, 0, 0), r * .98, "glass", 18)
    for k in range(-2, 3):
        y = k * r * .33
        z = math.sqrt(max(0, 1 - (k * .33) ** 2)) * r * .97
        G.bar((r * .78, y, -z), (r * .78, y, z), .02, .02, "steel")
    G.box((-r * .2, 0, r * 1.02), (r * .5, r * .3, r * .2), "upper")


def glasses(F, at, high=1.3, big=1.0):
    """Mounted binoculars."""
    a = Vector(at)
    F.lathe(a - Vector((0, 0, .02)), (0, 0, 1), [(0, .14), (.05, .13), (.07, .045), (high - .06, .04), (high + .0, .075 * big), (high + .05, .075 * big)], "upper", 8)
    for s in (-1, 1):
        F.rod(a + Vector((-.16 * big, s * .06 * big, high + .02)), a + Vector((.24 * big, s * .075 * big, high + .08)), .045 * big, "gunmetal", .062 * big, 8)


def flagbag(F, at, wide=1.8, rows=2, seed=1):
    """A signal flag locker, open-topped, its rolled flags in their pigeonholes."""
    a = Vector(at)
    F.box(a + Vector((0, 0, .5)), (.62, wide, 1.0), "canvas", top=(.92, .97))
    rg = random.Random(seed)
    n = int(wide / .17)
    for r in range(rows):
        for k in range(n):
            F.box(a + Vector((-.16 + r * .3, (k - (n - 1) / 2) * wide / n * .94, 1.02 + .02 * rg.random())), (.2, wide / n * .72, .09), rg.choice(["flag_r", "flag_y", "flag_b", "flag_w", "flag_w", "flag_b"]))


def halyards(m, bag, yard_pts, r=.009, paint="rope"):
    for i, q in enumerate(yard_pts):
        p = Vector(bag) + Vector((0, (i - (len(yard_pts) - 1) / 2) * .12, 0))
        m.rod(p, q, r, paint, sides=3, caps=(False, False), smooth=False)


def compass(F, at, high=1.15):
    a = Vector(at)
    F.lathe(a - Vector((0, 0, .02)), (0, 0, 1), [(0, .24), (.05, .22), (.12, .13), (high * .8, .12), (high * .86, .2), (high, .19), (high + .03, .1)], "upper", 12)
    F.disc(a + Vector((0, 0, high + .03)), (0, 0, 1), .11, "glass", 10)


# ---- depth charges ------------------------------------------------------------------------------------------------------
def charge(F, c, r=.24, long=.72, paint="steel", sides=10):
    c = Vector(c)
    F.lathe(c - Vector((0, long / 2, 0)), (0, 1, 0), [(0, r * .82), (.03, r), (long * .33, r), (long * .35, r * 1.06), (long * .37, r), (long - .03, r), (long, r * .82)], paint, sides)
    for s in (-1, 1):
        F.disc(c + Vector((0, s * (long / 2 + .005), 0)), (0, s, 0), r * .3, "brass", 8)


def dc_rack(F, at, n=8, r=.24, long=.74, slope=3.0):
    """A stern rack: two rails on bents, with the charges lying in it (it runs down toward -x and ends at `at`)."""
    G = F.sub(at, 0, slope)
    L = n * r * 2.05 + .5
    for s in (-1, 1):
        y = s * (long / 2 + .07)
        for z in (.34, .34 + r * 1.6):
            G.bar((-.15, y, z), (L, y, z), .06, .08, "upper")
        for k in range(int(L / 1.1) + 1):
            x = k * 1.1 + .1
            G.bar((x, y, -.1), (x, y, .40 + r * 1.7), .06, .06, "upper")
        G.bar((-.15, y, .34 + r * 1.6), (.1, y, .05), .06, .06, "upper")
    for k in range(int(L / 1.1) + 1):
        G.bar((k * 1.1 + .1, -long / 2 - .1, .26), (k * 1.1 + .1, long / 2 + .1, .26), .08, .06, "upper")
    for k in range(n):
        charge(G, (.35 + k * r * 2.05, 0, .38 + r), r, long)
    G.box((-.05, 0, .38 + r * 1.2), (.05, long, .08), "steel")
    G.lathe((L - .3, -long / 2 - .16, .8), (0, -1, 0), [(0, .13), (.05, .13)], "red", 10)


def thrower(F, at, loaded=True):
    """A depth-charge thrower firing to +y: its expansion chamber, the barrel, the arbor and the charge on it."""
    a = Vector(at)
    F.box(a + Vector((0, 0, .06)), (.75, .62, .14), "upper")
    G = F.sub(a + Vector((0, -.05, .1)), 0, 0, 0)
    G.lathe((0, -.1, .05), (0, .62, .78), [(0, .2), (.28, .2), (.32, .14), (.95, .14), (.98, .17), (1.04, .17)], "upper", 12)
    G.lathe((.02, -.28, .08), (0, 0, 1), [(0, .15), (.42, .15), (.5, .08)], "upper", 10)
    if loaded:
        H = F.sub(a + Vector((0, .62, 1.02)), 90, 0, 0)
        charge(F.sub(a + Vector((0, .66, 1.05)), 0), (0, 0, 0) if False else (0, 0, .1), .24, .72)
        F.box(a + Vector((0, .56, .9)), (.5, .3, .06), "steel", roll=38)
        del H


def dc_stow(F, at, n=3, r=.24):
    """Charges on end in a ready rack, beside a thrower."""
    a = Vector(at)
    for k in range(n):
        x = (k - (n - 1) / 2) * r * 2.15
        F.lathe(a + Vector((x, 0, .03)), (0, 0, 1), [(0, r), (.70, r), (.72, r * .85)], "steel", 10, (False, True))
        F.disc(a + Vector((x, 0, .755)), (0, 0, 1), r * .3, "brass", 8)
    for z in (.3, .62):
        for s in (-1, 1):
            F.bar(a + Vector((-n * r * 1.1, s * (r + .05), z)), a + Vector((n * r * 1.1, s * (r + .05), z)), .04, .05, "upper")
        for s in (-1, 1):
            F.bar(a + Vector((s * n * r * 1.1, -r - .05, z)), a + Vector((s * n * r * 1.1, r + .05, z)), .04, .05, "upper")
    for sx in (-1, 1):
        for sy in (-1, 1):
            F.bar(a + Vector((sx * n * r * 1.1, sy * (r + .05), -.02)), a + Vector((sx * n * r * 1.1, sy * (r + .05), .8)), .05, .05, "upper")


# ---- torpedo tubes ------------------------------------------------------------------------------------------------------
def tube_bank(yard, name, x, z, n=5, long=7.6, r=.30, gap=.72, lift=.95, style="US", rest=0.0, y=0.0, parent=None, limits=(-110, 110), crew=True, shield=.95):
    """A bank of torpedo tubes on its turntable, in a part of its own, with the same part, pivot and sockets as
    shipyard.Yard.tubes. The tubes have their spoons (the open lip a torpedo leaves by), bands, breech doors, and the
    trainer in his seat; `style` JP puts them in a shield, GER and UK leave them open, US gives them a blast hood."""
    m = yard.m
    tn = m.part(name, parent or yard.half(x), (x, y, z), axis=(0, 0, -1), limits=list(limits), kind="turn",
                note=f"torpedo tubes: train out abeam to fire; plus turns them clockwise seen from above; rest bearing {int(rest)}")
    m.parts[m.part_at[tn]].rest = rest
    m.use(tn)
    F = Frame(m, (x, y, z), -rest)
    w = n * gap
    F.lathe((0, 0, -.05), (0, 0, 1), [(0, 1.62), (.16, 1.62), (.18, 1.45), (.38, 1.45), (.40, 1.55), (.47, 1.55)], "upper", 24)
    F.slab(rr(2.0, -2.1, -w / 2 - .12, w / 2 + .12, .3, 2), .46, lift - r * .75, "upper", bottom=True)
    for k in range(n):
        off = (k - (n - 1) / 2) * gap
        b = -long / 2
        F.lathe((b, off, lift), (1, 0, 0), [(-.08, r * .6), (-.03, r * 1.02), (.16, r * 1.08), (.17, r), (long * .31, r), (long * .315, r * 1.09), (long * .335, r * 1.09), (long * .34, r),
                                           (long * .84, r), (long * .845, r * 1.09), (long * .86, r * 1.09)], "upper", 12, (True, False))
        # the spoon: the lower half of the tube runs on
        s = 12
        a0, a1 = b + long * .86, b + long
        lo = [[(xx, off + math.cos(t) * rr_, lift + math.sin(t) * rr_) for t in [math.pi + math.pi * j / 8 for j in range(9)]] for xx, rr_ in ((a0, r * 1.09), (a1, r * 1.05))]
        li = [[(xx, off + math.cos(t) * rr_, lift + math.sin(t) * rr_) for t in [math.pi + math.pi * j / 8 for j in range(9)]] for xx, rr_ in ((a0, r * .97), (a1, r * .97))]
        c = Vector((0, off, lift))
        up = F.p(c)
        q = [F.p(v) for row in lo for v in row]
        fc = [(j, j + 1, 9 + j + 1, 9 + j) for j in range(8)]
        ax = F.d((1, 0, 0))
        rad = lambda p, u=up: (p - u) - ax * (p - u).dot(ax)
        m.add(q, fc, "upper", True, rad)
        m.add([F.p(v) for row in li for v in row], fc, "upper", True, lambda p, u=up: -rad(p, u))
        m.add([F.p(v) for v in lo[1]] + [F.p(v) for v in li[1]], fc, "upper", False, lambda p: ax)
        # the fish: its nose in the shadow of the mouth
        F.disc((a0 - .25, off, lift), (1, 0, 0), r * .97, "black", s)
        F.lathe((a0 - .3, off, lift), (1, 0, 0), [(0, r * .86), (.12, r * .82), (.26, r * .6), (.33, r * .3), (.36, .05)], "brass" if style == "US" else "steel", 12, (False, True))
        F.box((b + .05, off, lift + r * 1.05), (.22, .1, .12), "steel")
        m.socket(f"torpedo.{name}.{k + 1}", F.p((long / 2, off, .95)), F.d((1, 0, 0)), tn, "a torpedo leaves here and splashes in abeam")
    for xx in (-long * .33, long * .18):
        F.bar((xx, -w / 2, lift - r * .6), (xx, w / 2, lift - r * .6), .2, .16, "upper")
        F.bar((xx, -w / 2, lift + r * .98), (xx, w / 2, lift + r * .98), .1, .05, "upper")
    if style == "US":                                       # a rounded hood for the crew at the breeches' fore end
        F.slab(rr(.55, -.95, -w * .24, w * .24, .45, 4), lift + r * .7, lift + r + 1.15, "upper", "roof", top=rr(.40, -.88, -w * .2, w * .2, .4, 4), bevel=.12)
        for s in (-1, 1):
            F.box((.36, s * w * .1, lift + r + .72), (.35, .26, .16), "glass", pitch=-8)
        F.disc((-.25, 0, lift + r + 1.17), (0, 0, 1), .3, "door", 12)
    elif style == "JP":                                     # a closed shield over the whole mounting
        F.slab([(2.7, w * .36), (1.6, w / 2 + .3), (-2.5, w / 2 + .3), (-2.5, -w / 2 - .3), (1.6, -w / 2 - .3), (2.7, -w * .36)], lift - r * .9, lift + r + shield, "upper", "roof",
               top=[(1.9, w * .30), (1.2, w / 2 + .05), (-2.4, w / 2 + .05), (-2.4, -w / 2 - .05), (1.2, -w / 2 - .05), (1.9, -w * .30)], bevel=.1)
        for s in (-1, 1):
            F.box((1.95 + .5 * (.55 - shield * .58), s * w * .2, lift + r + shield * .58), (.2, .34, .16), "glass", pitch=-35)
            door(F.sub((-1.2, s * (w / 2 + .19), lift - r * .9), 90 * s, 0, 0), (0, 0, -.2), .6, min(1.25, shield + r * 1.5 - .12), .2)
            F.box((.2, s * w * .22, lift + r + shield + .07), (.55, .45, .14), "roof", top=(.8, .8))
    else:                                                    # open: a curved spray screen before the trainer's seat
        F.loft([[(.9, -.7, lift + r), (.9, .7, lift + r), (.86, .7, lift + r), (.86, -.7, lift + r)], [(.62, -.55, lift + r + .95), (.62, .55, lift + r + .95), (.58, .55, lift + r + .95), (.58, -.55, lift + r + .95)]], "upper")
    if crew and style != "JP":
        if style != "US":
            F.box((-.05, 0, lift + r + .3), (.36, .4, .08), "steel")
            F.rod((-.05, 0, lift + r - .1), (-.05, 0, lift + r + .3), .05, "steel")
            man(F.sub((-.05, 0, lift + r - .12)), "sit")
        man(F.sub((-long * .42, w / 2 + .62, 0 + .03), -80), "stand")
        if style != "US":                                   # the training wheel on its bracket before him
            F.lathe((-.7, 0, lift + r + .2), (1, 0, 0), [(0, .2), (.03, .2)], "steel", 12)
            F.pipe([(-.2, 0, lift + r + .27), (-.5, 0, lift + r + .2), (-.7, 0, lift + r + .2)], .03, "steel", 5)
    return tn


# ---- light guns -----------------------------------------------------------------------------------------------------------
def _barrel(F, a, d, long, r, paint="gunmetal", hider=1.7, jacket=0.0, sides=8, spring=False):
    """A light gun's barrel from `a` along `d`, tapering, with a flash hider."""
    prof = [(0, r * 1.5), (long * .12, r * 1.45), (long * .13, r * 1.1), (long * .9, r * .85), (long * .905, r * .95), (long, r * hider)]
    if jacket:
        prof = [(0, r * 2.0), (long * jacket, r * 1.9), (long * jacket + .01, r * 1.1), (long * .9, r * .9), (long * .905, r), (long, r * hider)]
    F.lathe(a, d, prof, paint, sides, (True, False))
    a, d = Vector(a), Vector(d).normalized()
    F.disc(a + d * (long - .01), d, r * hider * .92, "black", sides)


def crewmen(F, spots, room=None, seated=()):
    """Stands the men of a gun's crew about it: (x, y, z, yaw, pose, what he holds). `room`: the radius inside the screen;
    a man who would stand on it or over it is brought in, and one there is no place for is left out."""
    had = [Vector((q[0], q[1])) for q in seated]
    for x, y, z, yaw, pose, load in spots:
        p = Vector((x, y))
        if room and p.length > room - .34:
            p = p.normalized() * (room - .34)
        if any((p - q).length < .46 for q in had):
            continue
        had.append(p)
        man(F.sub((p.x, p.y, z if z < .1 or not room else z), yaw), pose, True, load=load)


def aa_socket(yard, p, d, part=None):
    m = yard.m
    n = sum(1 for sk in m.sockets if sk["name"].startswith("aa.")) + 1
    m.socket(f"aa.{n}", p, d, part, "a light gun's muzzles: tracer starts here")


def oerlikon(yard, x, y, z, bearing=0.0, lift=22.0, crew=2, shield=True, socket=True, m=None, room=None):
    """A 20 mm gun on its pedestal, its gunner strapped to the shoulder rests, a loader with the next drum."""
    m = m or yard.on(x)
    F = Frame(m, (x, y, z), bearing)
    F.lathe((0, 0, -.02), (0, 0, 1), [(0, .42), (.05, .42), (.08, .3), (.55, .17), (.95, .14), (1.0, .2), (1.12, .2)], "upper", 14)
    G = F.sub((0, 0, 1.38), 0, lift)
    for s in (-1, 1):
        F.bar((0, s * .15, 1.08), (0, s * .15, 1.42), .16, .035, "upper", up=(0, 1, 0))
    G.box((-.1, 0, 0), (.95, .16, .2), "gunmetal")
    _barrel(G, (.35, 0, .02), (1, 0, 0), 1.35, .034, hider=1.6, jacket=.3)
    G.lathe((-.12, -.1, .22), (0, 1, 0), [(0, .2), (.2, .2)], "gunmetal", 14)
    G.box((.02, 0, .3), (.12, .02, .3), "gunmetal")
    for s in (-1, 1):                                        # shoulder rests
        G.pipe([(-.55, s * .06, -.02), (-.75, s * .2, -.02), (-.86, s * .2, .08), (-.86, s * .2, -.16)], .025, "gunmetal", 5)
    if shield:
        for s in (-1, 1):
            G.plate([(.38, s * .10, -.45), (.38, s * .62, -.38), (.34, s * .62, .28), (.34, s * .40, .52), (.34, s * .10, .52)], .02, "upper")
        G.bar((.36, -.4, -.2), (.36, .4, -.2), .05, .05, "upper")
    d = G.d((1, 0, 0))
    if socket:
        aa_socket(yard, G.p((1.75, 0, .02)), d, yard.half(x) if m is yard.m else None)
    if crew:
        crewmen(F, [(-.98, 0, 0, 0, "gun", None), (-.55, .78, 0, -35, "load", "drum"), (-1.1, -.95, 0, 20, "point", None)][:crew], room)


def bofors(yard, x, y, z, bearing=0.0, guns=2, lift=18.0, crew=True, ring=True, socket=True, m=None, ammo_ring=0.0, room=None):
    """A 40 mm twin or quadruple mounting: guns in pairs side by side, spring-wrapped barrels, loaders' guards, the
    pointer and the trainer in their seats, a ring of clips in the tub (of radius `ammo_ring`)."""
    m = m or yard.on(x)
    F = Frame(m, (x, y, z), bearing)
    F.lathe((0, 0, -.02), (0, 0, 1), [(0, 1.05), (.12, 1.05), (.14, .92), (.3, .9), (.32, 1.0), (.4, 1.0)], "upper", 20)
    pairs = guns // 2
    off = [(p - (pairs - 1) / 2) * 1.5 for p in range(pairs)]
    half = (pairs - 1) * .75 + .55
    F.slab(rr(1.15, -1.5, -half - .35, half + .35, .3, 2), .4, .5, "upper", "deck")
    for s in (-1, 1):
        F.plate([(.55, s * half, .48), (-.45, s * half, .48), (-.28, s * half, 1.5), (.25, s * half, 1.5)], .07, "upper")
        F.lathe((0, s * (half + .02), 1.36), (0, s, 0), [(0, .16), (.08, .16)], "steel", 12)
    G = F.sub((0, 0, 1.36), 0, lift)
    for o in off:
        G.box((-.25, o, 0), (1.25, .5, .42), "upper", top=(.96, .9))
        for s in (-1, 1):
            yy = o + s * .13
            _barrel(G, (.35, yy, .02), (1, 0, 0), 2.35, .042, hider=1.9, jacket=.34, sides=10)
            G.box((-.42, yy, .36), (.36, .13, .42), "gunmetal")          # the loader's hopper, and a clip standing in it
            G.box((-.42, yy, .62), (.26, .09, .2), "ammo")
            G.box((-1.02, yy, -.02), (.4, .14, .2), "gunmetal")
        G.plate([(-.9, o - .5, -.2), (-.9, o + .5, -.2), (-1.35, o + .5, -.55), (-1.35, o - .5, -.55)], .03, "upper")
    G.bar((.3, -half, .02), (.3, half, .02), .12, .14, "upper")
    d = G.d((1, 0, 0))
    if socket:
        aa_socket(yard, G.p((2.75, off[0], .02)), d, yard.half(x) if m is yard.m else None)
    for s in (-1, 1):                                        # seats and sights either side
        F.pipe([(.0, s * half, .8), (.05, s * (half + .55), .62), (.05, s * (half + .55), .95)], .04, "upper", 6)
        F.box((.02, s * (half + .55), .95), (.34, .36, .06), "steel")
        F.pipe([(.35, s * (half + .2), 1.2), (.45, s * (half + .5), 1.45), (.45, s * (half + .5), 1.72)], .022, "steel", 5)
        F.pipe([(.45, s * (half + .5) + math.cos(t) * .13, 1.85 + math.sin(t) * .13) for t in [2 * math.pi * k / 10 for k in range(10)]], .012, "steel", 3, closed=True)
        F.lathe((.4, s * (half + .22), 1.12), (0, s, .15), [(0, .17), (.03, .17)], "steel", 12)
        if crew:
            man(F.sub((-.02, s * (half + .55), .50)), "sit")
    if crew:
        k, spots = 0, []
        for o in off:
            for s in (-1, 1):
                k += 1
                spots.append((-.98, o + s * .42, .5, -s * 12, "load" if k % 3 else "point", "clip" if k % 3 else None))
        crewmen(F, spots)                                    # (the loaders, on the mounting itself)
        crewmen(F, [(-1.75, -half - .3, .0, 25, "load", "clip"), (-1.95, half * .5, .0, 0, "ease", None)], room or (ammo_ring - .12 if ammo_ring else None),
                [q for q in spots] + [(-.02, s * (half + .55)) for s in (-1, 1)])
    if ammo_ring:
        n = int(ammo_ring * 5)
        for k in range(n):
            t = math.radians(lerp(60, 300, k / (n - 1)))
            H = F.sub((math.cos(t) * (ammo_ring - .16), math.sin(t) * (ammo_ring - .16), .55), math.degrees(t))
            H.box((0, 0, 0), (.16, .3, .34), "ammo", top=(.8, .9))
        for k in range(12):
            a, b = (math.radians(lerp(58, 302, (k + i) / 12)) for i in (0, 1))
            F.bar((math.cos(a) * (ammo_ring - .16), math.sin(a) * (ammo_ring - .16), .36), (math.cos(b) * (ammo_ring - .16), math.sin(b) * (ammo_ring - .16), .36), .24, .04, "upper")


def type96(yard, x, y, z, bearing=0.0, guns=3, lift=22.0, crew=True, socket=True, m=None, room=None):
    """The Japanese 25 mm: one, two or three guns side by side, magazines standing on their tops, finned barrels with cone
    flash hiders, two aimers behind a ring sight."""
    m = m or yard.on(x)
    F = Frame(m, (x, y, z), bearing)
    if guns == 1:
        F.lathe((0, 0, -.02), (0, 0, 1), [(0, .4), (.05, .4), (.09, .26), (.9, .13), (1.0, .18), (1.1, .18)], "upper", 12)
        h = 1.32
    else:
        F.lathe((0, 0, -.02), (0, 0, 1), [(0, .78), (.1, .78), (.12, .62), (.3, .58), (.34, .72), (.4, .72)], "upper", 18)
        F.slab(rr(.75, -1.25, -.62, .62, .2, 2), .38, .45, "upper", "deck")
        h = 1.12
        for s in (-1, 1):
            F.plate([(.4, s * .48, .42), (-.35, s * .48, .42), (-.16, s * .48, h + .14), (.18, s * .48, h + .14)], .06, "upper")
    G = F.sub((0, 0, h), 0, lift)
    off = [(k - (guns - 1) / 2) * .30 for k in range(guns)]
    for o in off:
        G.box((-.12, o, 0), (.95, .15, .19), "gunmetal")
        _barrel(G, (.32, o, .01), (1, 0, 0), 1.5, .032, hider=2.1, jacket=.42, sides=8)
        G.box((-.05, o, .28), (.2, .085, .42), "gunmetal", pitch=-8)
    if guns > 1:
        G.bar((.05, -.5, -.04), (.05, .5, -.04), .16, .12, "upper")
    d = G.d((1, 0, 0))
    if socket:
        aa_socket(yard, G.p((1.9, 0, .02)), d, yard.half(x) if m is yard.m else None)
    if guns > 1:
        for s in (-1, 1):
            F.pipe([(-.1, s * .5, .62), (-.35, s * .78, .55), (-.35, s * .78, .9)], .035, "upper", 5)
            F.box((-.36, s * .78, .92), (.32, .34, .05), "steel")
            F.pipe([(.0, s * .5, h + .1), (.05, s * .76, h + .2), (.05, s * .76, h + .42)], .018, "steel", 4)
            F.pipe([(.05, s * .76 + math.cos(t) * .11, h + .53 + math.sin(t) * .11) for t in [2 * math.pi * k / 10 for k in range(10)]], .01, "steel", 3, closed=True)
            F.lathe((.02, s * .56, .82), (0, s, .1), [(0, .16), (.03, .16)], "steel", 10)
            if crew:
                man(F.sub((-.42, s * .78, .46)), "sit", True)
    if crew and guns == 1:
        crewmen(F, [(-.95, 0, 0, 0, "gun", None), (-.5, .8, 0, -30, "load", "clip")], room)
    elif crew:
        crewmen(F, [(-1.02, .32, .43, -10, "load", "clip"), (-1.55, -.55, 0, 15, "load", "clip"), (-1.5, .95, 0, -20, "point", None)], room, [(-.42, .78), (-.42, -.78)])


def flak(yard, x, y, z, bearing=0.0, barrels=2, long=2.5, r=.05, gap=.36, shield=1.2, high=1.25, lift=18.0, crew=3, clip="ammo", socket=True, m=None, rows=1, drum=False, base=.75, room=None):
    """Any other light mounting (German 3.7 cm and 2 cm, British pom-pom, Italian and French guns): barrels in `rows` over
    one another, a shield `shield` metres wide (0: none), seats either side."""
    m = m or yard.on(x)
    F = Frame(m, (x, y, z), bearing)
    F.lathe((0, 0, -.02), (0, 0, 1), [(0, base), (.08, base), (.1, base * .85), (.28, base * .7), (high * .55, base * .4), (high * .58, base * .5), (high * .64, base * .5)], "upper", 18)
    n = (barrels + rows - 1) // rows
    w = (n - 1) * gap / 2 + .28
    for s in (-1, 1):
        F.plate([(.35, s * w, high * .6), (-.35, s * w, high * .6), (-.18, s * w, high + .14), (.18, s * w, high + .14)], .06, "upper")
    G = F.sub((0, 0, high), 0, lift)
    for rw in range(rows):
        zz = (rw - (rows - 1) / 2) * gap * 1.05
        for k in range(n):
            o = (k - (n - 1) / 2) * gap
            G.box((-.3, o, zz), (1.1, min(gap * .8, .26), min(gap * .8, .28)), "gunmetal")
            _barrel(G, (.25, o, zz), (1, 0, 0), long, r, hider=1.9 if r < .045 else 2.0, jacket=.3, sides=9)
            if drum:
                G.lathe((-.15, o - .1, zz + .26), (0, 1, 0), [(0, .19), (.2, .19)], "gunmetal", 12)
            elif rw == rows - 1:
                G.box((-.35, o, zz + .3), (.3, gap * .4, .3), clip)
    G.bar((.1, -w, 0), (.1, w, 0), .14, .16, "upper")
    if shield:
        S = shield / 2
        for s in (-1, 1):
            F.plate([(.62, s * w * .75, high * .5), (.50, s * S, high * .5), (.36, s * S, high + .45), (.40, s * w * .75, high + .7)], .03, "upper")
            F.plate([(.50, s * S, high * .5), (-.15, s * (S + .16), high * .55), (-.12, s * (S + .1), high + .28), (.36, s * S, high + .45)], .03, "upper")
        F.plate([(.40, -w * .75, high + .42), (.40, w * .75, high + .42), (.40, w * .75, high + .7), (.40, -w * .75, high + .7)], .03, "upper")
    d = G.d((1, 0, 0))
    if socket:
        aa_socket(yard, G.p((long + .3, 0, 0)), d, yard.half(x) if m is yard.m else None)
    for s in (-1, 1):
        F.box((-.35, s * (w + .3), high * .62), (.34, .34, .05), "steel")
        F.rod((-.35, s * (w + .3), high * .3), (-.35, s * (w + .3), high * .62), .04, "upper")
        F.bar((-.35, s * (w + .3), high * .34), (0, s * w * .3, high * .34), .06, .06, "upper")
        F.lathe((.05, s * (w + .1), high * .82), (0, s, .1), [(0, .16), (.03, .16)], "steel", 10)
        if crew > (0 if s < 0 else 1):
            man(F.sub((-.4, s * (w + .3), high * .62 - .46)), "sit", True)
    crewmen(F, [(-1.15, .35, 0, -8, "load", "clip"), (-1.5, -.6, 0, 15, "load", "clip"), (-1.9, .7, 0, -15, "point", None)][:max(0, crew - 2)], room, [(-.4, w + .3), (-.4, -w - .3)])


# ---- bridges --------------------------------------------------------------------------------------------------------------
def windows(m, plan, z, high=.85, pane=.8, gap=.13, eyebrow=.22, paint="upper", centre=None, sill=True):
    """A band of windows along a row of points of a wall (x, y), each pane set in a proud frame, a visor over them all."""
    pts = [Vector((q[0], q[1], 0)) for q in plan]
    F = Frame(m, (0, 0, 0))
    c = Vector((centre[0], centre[1], 0)) if centre is not None else sum(pts, Vector()) / len(pts)
    for a, b in zip(pts, pts[1:]):
        d = b - a
        if d.length < .25:
            continue
        t = d.normalized()
        n = Vector((t.y, -t.x, 0))
        if n.dot((a + b) / 2 - c) < 0:
            n = -n
        k = max(1, int(round(d.length / pane)))
        w = d.length / k
        for i in range(k):
            p, q = a + t * (w * i + gap / 2), a + t * (w * (i + 1) - gap / 2)
            m.add([p + n * .018 + Z * z, q + n * .018 + Z * z, q + n * .018 + Z * (z + high), p + n * .018 + Z * (z + high)], [(0, 1, 2, 3)], "glass", False, lambda _, n=n: n)
        for i in range(k + 1):
            p = a + t * (w * i)
            F.bar(p + n * .02 + Z * (z - .02), p + n * .02 + Z * (z + high + .02), gap, .07, paint, up=tuple(n))
        F.bar(a + n * .02 + Z * (z + high + .04), b + n * .02 + Z * (z + high + .04), .09, .08, paint)
        if sill:
            F.bar(a + n * .02 + Z * (z - .04), b + n * .02 + Z * (z - .04), .09, .08, paint)
        if eyebrow:
            m.add([a + Z * (z + high + .08), b + Z * (z + high + .08), b + n * eyebrow + Z * (z + high + .02), a + n * eyebrow + Z * (z + high + .02)], [(0, 1, 2, 3)], paint, False, lambda _: Z)
            m.add([a + Z * (z + high + .07), b + Z * (z + high + .07), b + n * eyebrow + Z * (z + high - .02), a + n * eyebrow + Z * (z + high - .02)], [(0, 1, 2, 3)], paint, False, lambda _: -Z)
            m.add([a + n * eyebrow + Z * (z + high - .02), b + n * eyebrow + Z * (z + high - .02), b + n * eyebrow + Z * (z + high + .02), a + n * eyebrow + Z * (z + high + .02)], [(0, 1, 2, 3)], paint, False, lambda _, n=n: n)


def house(m, x0, x1, half, z, high, r=.6, y=0.0, paint="upper", roof="deck", lip=.09, taper=0.0, steps=4, square=(False, False), foot=True, plan=None, on=None):
    """A deckhouse: rounded corners, a foot bar where it meets the deck and a rolled lip round its roof. Returns the
    height of its roof and its plan (points x, y). `on(x, y)`: the height of the deck it stands on, where that deck
    has sheer and camber (its walls then follow it, and none of it shows through her side)."""
    if plan is None:
        plan = rr(x0, x1, y - half, y + half, r, steps)
        if square[0] or square[1]:
            n = steps + 1
            fore, rear = max(x0, x1), min(x0, x1)
            c = [plan[i * n:(i + 1) * n] for i in range(4)] if r > 1e-6 else [[q] for q in plan]
            if square[0]:
                c[0], c[3] = [(fore, y + half)], [(fore, y - half)]
            if square[1]:
                c[1], c[2] = [(rear, y + half)], [(rear, y - half)]
            plan = [q for k in c for q in k]
    cx, cy = sum(q[0] for q in plan) / len(plan), sum(q[1] for q in plan) / len(plan)
    grow = lambda e: _offset(plan, e)
    top = grow(-taper) if taper else plan
    ground = on or (lambda x, y: z)

    def wall(p0, p1, z1=None, up=0.0):
        # (a long wall is cut every few metres, so that its foot can follow the deck; and it has a row of points a little
        #  over its foot and a little under its eaves, so that the shadow lying there stays there: shade is kept by point)
        a, b = [], []
        n = len(p0)
        for i in range(n):
            q, w, e, r_ = Vector(p0[i]), Vector(p0[(i + 1) % n]), Vector(p1[i]), Vector(p1[(i + 1) % n])
            k = max(1, int((w - q).length / 3.0 + .3))
            a += [q.lerp(w, j / k) for j in range(k)]
            b += [e.lerp(r_, j / k) for j in range(k)]
        n = len(a)
        lo = [Vector((q.x, q.y, ground(q.x, q.y) - .05)) for q in a]
        hi = [Vector((q.x, q.y, z1 if z1 is not None else ground(q.x, q.y) + up)) for q in b]
        rows = [lo]
        if z1 is not None and high > .7:
            rows.append([Vector((*(p.xy.lerp(q.xy, .15)), p.z + .05 + min(.45, high * .3))) for p, q in zip(lo, hi)])
            if high > 1.4:
                rows.append([Vector((*(p.xy.lerp(q.xy, .85)), q.z - min(.4, high * .22))) for p, q in zip(lo, hi)])
        rows.append(hi)
        sg = 1 if _area(a) > 0 else -1
        seg = [((a[i] + a[(i + 1) % n]) / 2, a[(i + 1) % n] - a[i]) for i in range(n)]

        def out(q):
            c, t = min(seg, key=lambda e: (e[0].x - q.x) ** 2 + (e[0].y - q.y) ** 2)
            return Vector((t.y, -t.x, 0)) * sg
        m.add([q for row in rows for q in row], [(r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i) for r in range(len(rows) - 1) for i in range(n)], paint, True, out)
        return hi
    hi = wall(plan, top, z + high)
    m.add(hi + [sum(hi, Vector()) / len(hi)], [(k, (k + 1) % len(hi), len(hi)) for k in range(len(hi))], roof, False, lambda q: Z)
    if foot:
        g = grow(.05)
        e = wall(g, g, None, .09)
        m.add(e + [Vector((*(Vector((q.x, q.y)) + (Vector((cx, cy)) - Vector((q.x, q.y))).normalized() * .09), q.z)) for q in e],
              [(k, (k + 1) % len(e), len(e) + (k + 1) % len(e), len(e) + k) for k in range(len(e))], paint, False, lambda q: Z)
    if lip:
        e = _offset(top, lip)
        n = len(e)
        zt = z + high
        up, lo = [Vector((*q, zt + .035)) for q in e], [Vector((*q, zt - .06)) for q in e]
        inn = [Vector((*q, zt + .035)) for q in _offset(top, -.05)]
        und = [Vector((*q, zt - .06)) for q in top]
        f = [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)]
        mid = Vector((cx, cy, zt))
        m.add(lo + up, f, paint, True, lambda q: Vector((q.x - mid.x, q.y - mid.y, 0)))
        m.add(up + inn, f, paint, False, lambda q: Z)
        m.add(und + lo, f, paint, False, lambda q: -Z)
    return z + high, plan


def _area(P):
    return sum(P[i][0] * P[(i + 1) % len(P)][1] - P[(i + 1) % len(P)][0] * P[i][1] for i in range(len(P)))


def _offset(plan, d):
    """A closed plan moved outward by d (its corners mitred)."""
    n = len(plan)
    P = [Vector((q[0], q[1])) for q in plan]
    area = sum(P[i].x * P[(i + 1) % n].y - P[(i + 1) % n].x * P[i].y for i in range(n))
    sg = 1.0 if area > 0 else -1.0
    out = []
    for i in range(n):
        a, b = P[i] - P[i - 1], P[(i + 1) % n] - P[i]
        if a.length < 1e-6:
            a = b
        if b.length < 1e-6:
            b = a
        na, nb = Vector((a.y, -a.x)).normalized() * sg, Vector((b.y, -b.x)).normalized() * sg
        s = na + nb
        if s.length < 1e-6:
            s = na
        s = s.normalized()
        out.append(tuple(P[i] + s * d / max(.45, s.dot(na))))
    return out


def around(plan, z, inset=.12, part=(0.0, 1.0)):
    """The points of a roof's rail: its plan drawn in a little, from one share of the way round to another, closed if all."""
    q = _offset(plan, -inset)
    q = q + [q[0]]
    return [Vector((a, b, z)) for a, b in q]


def dress(m, x0, x1, y, z, high, hand, seed=0, doors=(.3,), scuttles=True, pipes=True, things=True, every=1.9, hatchless=()):
    """What hangs on a straight side wall from x1 (aft) to x0 (fore) at `y`, facing `hand`: doors where `doors` says (a
    share of the way along), scuttles between, a pipe run under the roof, and by the dice hoses, boxes, a vent, a ladder."""
    F = Frame(m, (0, y, z), 90.0 * hand)                  # (x of the frame out of the wall; its y runs to -hand * x)
    L = x0 - x1
    at = lambda x: -hand * x                              # (the frame's y for a place along the ship)
    rg = random.Random(seed * 7919 + int(abs(x0 * 10)))
    dx = [x1 + L * d for d in doors]
    for i, x in enumerate(dx):
        door(F, (0, at(x), 0), ajar=110 if (seed + i) % 5 == 3 else 0)
    lights_ = []
    if scuttles:
        n = int((L - .6) / every)
        for k in range(n):
            x = x1 + (L - (n - 1) * every) / 2 + k * every
            if all(abs(x - d) > .75 for d in dx):
                lights_.append(x)
                scuttle(F, (0, at(x), min(1.72, high - .5)), .15, 10)
    if pipes and L > 2.5 and high > 2.0:
        pipe_run(F, (0, at(x1 + .3), high - .18), (0, at(x0 - .3), high - .18), 2, .03)
    if things:
        n = max(1, int(L / 2.6))
        for k in range(n):
            x = x1 + L * (k + .25 + .5 * rg.random()) / n
            if any(abs(x - d) < .95 for d in dx):
                continue
            w = rg.random()
            if w < .28:
                hose(F, (0, at(x), 1.0))
            elif w < .52:
                F.box((.13, at(x), 1.05), (.24, .5, .6), "upper", top=(.9, .94))
                if all(abs(x - q) > .26 for q in lights_):       # (no pipe across a scuttle)
                    F.rod((.1, at(x), 1.3), (.1, at(x), high - .16), .025, "upper", sides=5)
            elif w < .7:
                F.box((.16, at(x), .42), (.36, .85, .7), "upper", top=(.86, .96))
            elif w < .85:
                lifebuoy(F, (0, at(x), 1.15))
            else:
                F.lathe((.2, at(x), .55), (0, 0, 1), [(0, .17), (.75, .17), (.8, .1)], "upper", 10)


def wing(m, x0, x1, y_in, y_out, z, hand, floor=.12, screen=1.1, struts=True, paint="upper", z_foot=None, round_=.5):
    """A bridge wing: a platform standing out to one side, its splinter screen, and the struts under it."""
    plan = [(x0, y_in * hand), (x0, (y_out - round_) * hand), (x0 - round_ * .4, (y_out - round_ * .25) * hand), (x0 - round_, y_out * hand),
            (x1 + round_, y_out * hand), (x1 + round_ * .4, (y_out - round_ * .25) * hand), (x1, (y_out - round_) * hand), (x1, y_in * hand)]
    m.prism(plan, z - floor, z, paint, top_paint="deck", bottom=True)
    c = ((x0 + x1) / 2, y_in * hand, z)
    bulwark(m, [Vector((*q, z)) for q in plan[:-1]], screen, paint, centre=c, ribs=.9)
    if struts:
        F = Frame(m, (0, 0, 0))
        zf = z_foot if z_foot is not None else z - 1.7
        for x in (x0 - .35, x1 + .35):
            F.bar((x, y_in * hand, zf), (x, (y_out - .3) * hand, z - floor), .08, .1, paint)


# ---- directors, radar, masts, funnels ------------------------------------------------------------------------------------
def mattress(F, wide, high, cols=7, rows=4, back=.16, paint="upper", dip=True):
    """A bedstead aerial facing +x: a frame of tube, its lattice, the dipoles standing off it."""
    for s in (-1, 1):
        F.rod((0, s * wide / 2, -high / 2), (0, s * wide / 2, high / 2), .03, paint, sides=5)
        F.rod((0, -wide / 2, s * high / 2), (0, wide / 2, s * high / 2), .03, paint, sides=5)
    for k in range(1, cols):
        F.rod((0, (k / cols - .5) * wide, -high / 2), (0, (k / cols - .5) * wide, high / 2), .012, paint, sides=3, caps=(False, False))
    for k in range(1, rows):
        F.rod((0, -wide / 2, (k / rows - .5) * high), (0, wide / 2, (k / rows - .5) * high), .016, paint, sides=4, caps=(False, False))
    if dip:
        for k in range(cols):
            for j in range(rows):
                y, z = ((k + .5) / cols - .5) * wide, ((j + 1) / rows - .5) * high       # (each on a wire of the lattice)
                F.rod((0, y, z), (back, y, z), .01, paint, sides=3, caps=(False, False))
                F.rod((back, y - wide / cols * .3, z), (back, y + wide / cols * .3, z), .014, paint, sides=3)
    for s in (-1, 1):
        F.rod((-.02, s * wide * .3, -high / 2), (-.35, 0, 0), .025, paint, sides=4)
        F.rod((-.02, s * wide * .3, high / 2), (-.35, 0, 0), .025, paint, sides=4)


def director_us(yard, name, x, z, bearing=0.0, k=1.0, radar=True, parent=None, y=0.0):
    """The American dual-purpose director: a slab-sided box with rounded corners, a long rangefinder through it, hatches on
    its roof, and the broad aerial over it."""
    m = yard.m
    dn = m.part(name, parent or yard.half(x), (x, y, z), axis=(0, 0, -1), kind="turn", note=f"a director: turns with the guns it serves; rest bearing {int(bearing)}")
    m.parts[m.part_at[dn]].rest = bearing
    m.use(dn)
    F = Frame(m, (x, y, z), bearing)
    F.lathe((0, 0, -.05), (0, 0, 1), [(0, 1.15 * k), (.25, 1.15 * k), (.27, 1.3 * k), (.4, 1.3 * k)], "upper", 24)
    plan, top = rr(1.55 * k, -1.65 * k, -1.35 * k, 1.35 * k, .45 * k, 4), rr(1.25 * k, -1.6 * k, -1.22 * k, 1.22 * k, .42 * k, 4)
    F.slab(plan, .4, 2.35 * k, "upper", "roof", top=top, bottom=True, bevel=.1)
    zr = 1.62 * k
    for s in (-1, 1):
        F.lathe((-.15 * k, s * 1.2 * k, zr), (0, s, 0), [(0, .27 * k), (.75 * k, .25 * k), (.78 * k, .33 * k), (1.12 * k, .33 * k), (1.16 * k, .25 * k)], "upper", 14)
        F.box((.16 * k, s * 2.15 * k, zr), (.12, .26 * k, .24 * k), "glass")
        F.box((1.38 * k, s * .72 * k, 1.75 * k), (.22, .42 * k, .3 * k), "upper", pitch=-10)
        F.box((1.49 * k, s * .72 * k, 1.75 * k), (.05, .3 * k, .18 * k), "glass", pitch=-10)
        F.slab(rr(.42 * k, -.42 * k, s * .62 * k - .35 * k, s * .62 * k + .35 * k, .1, 2), 2.33 * k, 2.45 * k, "roof", bevel=.03)
        door(F.sub((-.8 * k, s * 1.33 * k, .4), 90 * s), (0, 0, -.1), .6, 1.35 * k, .15)
        ladder(F.sub((-1.62 * k, s * .6 * k, .4), 180), (0, 0, 0), 1.9 * k, .36)
    man(F.sub((.1 * k, -.62 * k, 2.35 * k - .95)), "look", True)
    if radar:
        for s in (-1, 1):
            F.bar((-.3 * k, s * .7 * k, 2.3 * k), (.0, s * .75 * k, 3.0 * k), .09, .09, "upper")
        G = F.sub((.05 * k, 0, 3.35 * k), 0, 4)
        n = 8
        for j in range(n + 1):
            yy = (j / n - .5) * 3.3 * k
            G.pipe([(.34 * (1 - abs(a)) ** .5 * -1 + .34, yy, a * .85 * k) for a in (-1, -.5, 0, .5, 1)], .02 if 0 < j < n else .035, "upper", 4)
        for a in (-1, -.5, 0, .5, 1):
            G.rod((.34 * (1 - abs(a)) ** .5 * -1 + .34, -1.65 * k, a * .85 * k), (.34 * (1 - abs(a)) ** .5 * -1 + .34, 1.65 * k, a * .85 * k), .022, "upper", sides=4)
        G.bar((.42, -1.3 * k, 0), (.42, 1.3 * k, 0), .09, .12, "upper")
        for s in (-1, 0, 1):
            G.rod((0, s * 1.0 * k, 0), (.42, s * 1.0 * k, 0), .025, "upper", sides=4)
    return dn


def director(yard, name, x, z, arm, bearing=0.0, r=None, high=None, y=0.0, parent=None, style="drum", crew=False, hoods=True):
    """A rangefinder tower: a drum or a box with its long arms, the lens boxes at their ends, periscopes on its roof."""
    m = yard.m
    r, high = r or max(arm * .32, 1.0), high or max(arm * .34, 1.4)
    dn = m.part(name, parent or yard.half(x), (x, y, z), axis=(0, 0, -1), kind="turn", note=f"a director: turns with the guns it serves; rest bearing {int(bearing)}")
    m.parts[m.part_at[dn]].rest = bearing
    m.use(dn)
    F = Frame(m, (x, y, z), bearing)
    F.lathe((0, 0, -.04), (0, 0, 1), [(0, r * .86), (.18, r * .86), (.2, r * .96), (.28, r * .96)], "upper", 24)
    if style == "drum":
        F.lathe((0, 0, .26), (0, 0, 1), [(0, r), (high * .82, r * .98), (high * .9, r * .9), (high * .94, r * .84)], "upper", 28, (True, False))
        F.lathe((0, 0, .26 + high * .93), (0, 0, 1), [(0, r * .85), (high * .07, r * .62)], "roof", 28, (False, True))
    else:
        F.slab(rr(r, -r * 1.05, -r * .9, r * .9, r * .28, 4), .26, .26 + high, "upper", "roof", top=rr(r * .84, -r, -r * .84, r * .84, r * .26, 4), bottom=True, bevel=.08)
    za = .26 + high * .56
    a = max(arm * .055, .16)
    F.lathe((r * .1, -arm, za), (0, 1, 0), [(0, a * .9), (.06, a * 1.45), (arm * .17, a * 1.45), (arm * .18, a), (arm * 1.82, a), (arm * 1.83, a * 1.45), (arm * 2 - .06, a * 1.45), (arm * 2, a * .9)], "upper", 14)
    for s in (-1, 1):
        F.box((r * .1 + a * 1.4, s * arm * .92, za), (.07, arm * .09, a * 1.3), "glass")
        F.plate([(r * .1, s * (r * .92), za - a), (r * .1, s * min(arm * .75, r + arm * .4), za - a), (r * .1, s * (r * .92), .4)], .05, "upper")
        if hoods:
            F.box((r * .55, s * r * .42, .26 + high * 1.04), (r * .26, r * .2, high * .16), "roof", top=(.7, .8))
            F.box((r * .55 + r * .12, s * r * .42, .26 + high * 1.05), (.05, r * .13, high * .08), "glass")
    F.box((r * .97, 0, .26 + high * .58), (.1, r * .7, high * .16), "glass") if style == "drum" else F.box((r * .95, 0, .26 + high * .62), (.12, r * 1.1, high * .16), "glass")
    F.slab(rr(-r * .2, -r * .62, -r * .22, r * .22, .08, 2), .26 + high * .96, .26 + high * 1.05, "roof", bevel=.03)
    ladder(F.sub((-r * .98, 0, .2), 180), (0, 0, 0), high * .85, .36)
    return dn


def funnel(yard, x, z, high, long, wide, lean=.06, cap=.12, style="US", y=0.0, n=30, socket=True, soot=True, platform=.56, whistle=True):
    """A funnel: oval, smooth, with its foot flange, bands, footrails and ladder, steam pipes with their bends, a siren on a
    platform before it, and a mouth one can look down into (uptakes, their divisions and the rain grating).
    `style`: US (flat black cap), JP (a raked cap with a white-metal band and a swan-necked waste pipe), GER (the big
    slanted 'admiral' cap), UK (plain, a cowl's lip), ITA and FRA (a low angled cap)."""
    m = yard.on(x)
    F = Frame(m, (x, y, z))
    dx = -high * lean
    E = lambda t, k=1.0, dz=0.0: [(dx * t + math.cos(2 * math.pi * i / n) * long / 2 * k * lerp(1, .96, t), math.sin(2 * math.pi * i / n) * wide / 2 * k * lerp(1, .94, t), high * t + dz) for i in range(n)]
    tc = 1 - cap
    F.loft([E(0, 1.06, -.05), E(0, 1.06, .12), E(0, 1.0, .16)], "upper", (False, False), False)
    for t in ((.34, .67) if style != "GER" else (.3, .58)):
        F.pipe([Vector(v) for v in E(t, 1.012)], .03, "upper", 4, closed=True)
    tilt = {"GER": .16, "JP": .10, "ITA": .12, "FRA": .12}.get(style, 0.0)
    slope = lambda q: Vector((q[0], q[1], q[2] - (q[0] - dx) / long * high * tilt))       # (a mouth cut on a slant, lower ahead)
    capk = 1.10 if style == "GER" else 1.012 if style in ("JP", "ITA", "FRA") else 1.0
    lo = [slope(v) for v in E(tc, 1.0)] if tilt else [Vector(v) for v in E(tc)]
    F.loft([E(0, 1.0, -.05), E(.05), E(.25), E(.5), E(.72), lo], "upper", (False, False), True)
    low = [slope(v) for v in E(tc, capk)] if tilt else [Vector(v) for v in E(tc, capk)]
    up = [slope(v) for v in E(1.0, capk)] if tilt else [Vector(v) for v in E(1.0, capk)]
    F.loft([lo, low, up], "black", (False, False), True) if capk > 1.0 else F.loft([low, up], "black", (False, False), True)
    F.pipe([Vector(v) for v in up], .06, "black", 5, closed=True)
    c = sum(up, Vector()) / n
    inn = [c + (v - c) * .93 for v in up]
    deep = [c + (v - c) * (.93 / capk) - Vector((0, 0, min(1.8, high * .3))) for v in up]                  # (inside her own wall, below a cap that stands out over it)
    m.add([F.p(v) for v in up] + [F.p(v) for v in inn], [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)], "black", False, lambda q: Z)
    m.add([F.p(v) for v in inn] + [F.p(v) for v in deep], [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)], "black", True, lambda q: Vector((F.p(c).x - q.x, F.p(c).y - q.y, 0)))
    m.add([F.p(v) for v in deep] + [F.p(sum(deep, Vector()) / n)], [(i, (i + 1) % n, n) for i in range(n)], "black", False, lambda q: Z)
    for k in (-1, 1) if long > 3 else (0,):                                                          # the uptakes' divisions
        xx = c.x + k * long * .15
        w = wide * .44
        F.plate([(xx, -w, c.z - 1.2), (xx, w, c.z - 1.2), (xx, w, c.z - .22), (xx, -w, c.z - .22)], .06, "steel")
    for k in range(-3, 4):                                                                           # the rain grating, a little domed
        s = math.sqrt(max(0, 1 - (k / 3.7) ** 2)) * .95 * capk
        xx = c.x + k / 3.7 * long * .48
        zz = c.z - (xx - c.x) / long * high * tilt
        F.pipe([(xx, -wide * .47 * s, zz), (xx, -wide * .25 * s, zz + .14), (xx, 0, zz + .2), (xx, wide * .25 * s, zz + .14), (xx, wide * .47 * s, zz)], .022, "steel", 4)
    for yy in (-.22, .22):
        F.pipe([(c.x - long * .45, yy * wide, c.z + high * tilt * .45), (c.x - long * .2, yy * wide, c.z + .17 + high * tilt * .2), (c.x + long * .2, yy * wide, c.z + .17 - high * tilt * .2), (c.x + long * .45, yy * wide, c.z - high * tilt * .45)], .022, "steel", 4)
    # steam pipes
    skin = lambda t, a: (dx * t + math.cos(a) * long / 2 * lerp(1, .96, t), math.sin(a) * wide / 2 * lerp(1, .94, t), high * t)
    for a, r, t1, bend in ((math.radians(16), .11, .93, .3), (math.radians(-16), .11, .93, .3), (math.radians(164), .13, .97, -.35), (math.radians(-164), .09, .82, -.25), (math.radians(180), .16, .9, -.3)):
        o = Vector((math.cos(a), math.sin(a), 0))
        P = [Vector(skin(t, a)) + o * (r + .05) for t in (0, .5, t1 - .02)]
        P[0].z -= .03
        F.pipe(P + [P[-1] + Vector((bend * .25, 0, r * 2.2)), P[-1] + Vector((bend, 0, r * 2.9))], r, "upper", 9, (True, False))
        e = P[-1] + Vector((bend, 0, r * 2.9))
        F.disc(e - Vector((bend, 0, r * .7)).normalized() * .02, (bend, 0, r * .7), r * .85, "black", 9)
        for t in (.18, .45, .72):
            q = Vector(skin(t, a))
            F.box(q + o * (r * .5), (.1, r * 2.6, .06), "upper", yaw=math.degrees(a))
    # the ladder up her port side and the footrails round her
    for a in (math.radians(100),):
        q0, q1 = Vector(skin(.02, a)), Vector(skin(.9, a))
        n_ = Vector((math.cos(a) * wide, math.sin(a) * long, 0)).normalized()
        t_ = Vector((-n_.y, n_.x, 0))
        for s in (-1, 1):
            F.rod(q0 + n_ * .16 + t_ * s * .19, q1 + n_ * .16 + t_ * s * .19, .018, "upper", sides=4)
        k = int((q1 - q0).length / .32)
        for i in range(k):
            p = q0.lerp(q1, (i + .5) / k) + n_ * .16
            F.rod(p - t_ * .19, p + t_ * .19, .013, "upper", sides=3, caps=(False, False))
        for i in range(4):
            p = q0.lerp(q1, (i + .3) / 4)
            F.bar(p + t_ * .19, p + n_ * .17 + t_ * .19, .03, .03, "upper")
            F.bar(p - t_ * .19, p + n_ * .17 - t_ * .19, .03, .03, "upper")
    if whistle:                                                                                      # the siren and whistle on their own platform
        t = platform
        p = Vector(skin(t, 0))
        F.slab([(p.x - .15, .75), (p.x - .15, -.75), (p.x + .75, -.55), (p.x + .75, .55)], p.z - .06, p.z, "upper", "deck", bottom=True)
        rail(m, [F.p((p.x - .1, .72, p.z)), F.p((p.x + .72, .52, p.z)), F.p((p.x + .72, -.52, p.z)), F.p((p.x - .1, -.72, p.z))], .85, .8, 2)
        F.lathe((p.x + .3, .18, p.z), (0, 0, 1), [(0, .06), (.35, .06), (.36, .13), (.75, .13), (.8, .05)], "brass", 10)
        F.lathe((p.x + .3, -.2, p.z), (0, 0, 1), [(0, .05), (.3, .05), (.31, .09), (.95, .09), (1.0, .03)], "brass", 10)
        for s in (-1, 1):
            F.bar((p.x + .55, s * .5, p.z - .05), (Vector(skin(t - .13, 0)).x, s * .35, high * (t - .13)), .05, .06, "upper")
    if style == "JP":                                                                                # the swan-necked waste pipe and white recognition band's edge
        q = Vector(skin(.5, math.radians(38)))
        e = Vector(skin(.97, math.radians(38)))
        o = Vector((.16, .12, 0))
        F.pipe([q + o * .4 - Vector((0, 0, .2)), q + o, e + o, e + o + Vector((-.06, 0, .38)), e + o + Vector((-.24, 0, .62)), e + o + Vector((-.5, 0, .66)), e + o + Vector((-.72, 0, .5)), e + o + Vector((-.8, 0, .28))], .085, "upper", 9)
    if socket:
        k = sum(1 for s in m.sockets if s["name"].startswith("funnel.")) + 1
        m.socket(f"funnel.{k}", F.p((c.x, 0, high + .3)), (-0.25, 0, 1), yard.half(x), "the funnel's mouth: her smoke rises here, more when she works up speed")
    if soot:
        yard.soot_at.append((x + dx, y, z + high, long))
    return z + high


def mast(yard, x, z, high, lean=.05, legs=0.0, spread=None, yards=((.62, .3), (.8, .2)), nest=None, r=.24, gaff=None, ladder_=True, stays=True, y=0.0, sides=12):
    """A pole mast, or a tripod (its legs `legs` abaft at the foot): yards with their footropes and blocks, a lookout's nest,
    rungs, lamps at the truck. Returns its head and each yard's ends."""
    m = yard.on(x)
    F = Frame(m, (0, 0, 0))
    foot, head = Vector((x, y, z)), Vector((x - high * lean, y, z + high))
    at = lambda t: foot.lerp(head, t)
    m.lathe(foot - Z * .05, head - foot, [(0, r * 1.25), (.12, r * 1.25), (.14, r), (high * .55, r * .82), (high * .56, r * .62), (high * .8, r * .5), (high * .99, r * .3), (high, .02)], "upper", sides)
    if legs:
        j = at(.6)
        s = spread or abs(legs) * .6
        for hand in (PORT, STBD):
            m.rod((x - legs, y + hand * s, z - .05), j, r * .8, "upper", rb=r * .6, sides=10)
        for t in (.3, .62):
            a, b = Vector((x - legs, y + s, z)).lerp(j, t), Vector((x - legs, y - s, z)).lerp(j, t)
            m.rod(a, b, .05, "upper", sides=6)
            m.rod(a, at(.6 * t), .05, "upper", sides=6)
            m.rod(b, at(.6 * t), .05, "upper", sides=6)
    ends = []
    for t, arm in yards:
        c = at(t)
        w = high * arm
        m.lathe(c - Y * w + X * .12, Y, [(0, .035), (w * .6, .07), (w, .085), (w * 1.4, .07), (w * 2, .035)], "upper", 8)
        F.box(c + X * .06, (.3, .34, .16), "steel")
        for hand in (PORT, STBD):
            m.rod(c + Y * hand * w * .95 + X * .12, at(min(t + .12, .98)), .014, "rope", sides=3, caps=(False, False), smooth=False)
            pts = [c + X * .12 + Y * hand * w * q - Z * d for q, d in ((.08, .04), (.3, .42), (.6, .46), (.93, .05))]
            for a, b in zip(pts, pts[1:]):
                m.rod(a, b, .012, "rope", sides=3, caps=(False, False), smooth=False)
            for q in (.35, .55, .75, .92):
                F.box(c + X * .12 + Y * hand * w * q - Z * .12, (.07, .05, .13), "steel")
            ends.append(c + X * .12 + Y * hand * w * .9)
    if nest:
        c = at(nest)
        tub(m, c + X * .12, .62, 1.0, 16, floor="deck", ribs=0, shelf=.35)
        man(Frame(m, c + X * .42), "look", True)
    if ladder_:
        k = int(high * .78 / .38)
        d = (head - foot).normalized()
        for i in range(k):
            p = foot + d * (.6 + i * .38)
            t = (.6 + i * .38) / (head - foot).length            # (the pole's own thickness there)
            rr_ = r * (lerp(1, .82, t / .55) if t < .55 else lerp(.62, .5, (t - .56) / .24)) - .01
            m.rod(p - X * rr_ - Y * .16, p - X * (rr_ + .12) - Y * .16, .012, "upper", sides=3)
            m.rod(p - X * (rr_ + .12) - Y * .17, p - X * (rr_ + .12) + Y * .17, .013, "upper", sides=3)
            m.rod(p - X * rr_ + Y * .16, p - X * (rr_ + .12) + Y * .16, .012, "upper", sides=3)
    for t in (.9, .97):
        F.lathe(at(t) + X * (r * .4), (0, 0, 1), [(0, .05), (.03, .09), (.2, .09), (.24, .04)], "lamp", 8)
    if gaff:
        t, long = gaff
        a = at(t)
        m.rod(a, a + Vector((-long, 0, long * .75)), .06, "upper", rb=.035, sides=7)
        m.rod(a + Vector((-long, 0, long * .75)), at(min(t + .25, .99)), .012, "rope", sides=3)
    return head, ends


def spin_radar(yard, name, at, kind="mattress", wide=2.2, high=1.0, parent=None):
    """A search aerial that turns, in a part of its own."""
    m = yard.m
    at = Vector(at)
    rn = m.part(name, parent or yard.half(at.x), at, axis=(0, 0, -1), kind="spin", note="a radar aerial: turns steadily, about a turn in six seconds")
    m.use(rn)
    F = Frame(m, at)
    F.lathe((0, 0, -.04), (0, 0, 1), [(0, .16), (.25, .16), (.28, .09), (.55, .08)], "upper", 10)
    if kind == "mattress":
        mattress(F.sub((.12, 0, .5 + high / 2)), wide, high, max(4, int(wide / .4)), max(2, int(high / .4)))
        F.rod((-.02, 0, .4), (-.02, 0, .5 + high * .8), .05, "upper", sides=6)
    elif kind == "dish":
        r = wide / 2
        F.lathe((-.05, 0, .55 + r), (1, 0, 0), [(0, .08), (.04, r * .45), (.12, r * .8), (.22, r)], "upper", 16, (True, False))
        F.lathe((-.03, 0, .55 + r), (1, 0, 0), [(.02, .02), (.06, r * .44), (.13, r * .78), (.22, r * .97)], "steel", 16, (False, False))
        for s in (-1, 1):
            F.rod((.2, s * r * .7, .55 + r), (.5, 0, .55 + r), .015, "upper", sides=4)
        F.box((.5, 0, .55 + r), (.12, .1, .1), "steel")
    elif kind == "bar":
        F.box((0, 0, .66), (.2, wide, .22), "upper", top=(.8, .98))
        F.box((.11, 0, .66), (.03, wide * .94, .14), "steel")
    elif kind == "ladder":
        for s in (-1, 1):
            F.rod((0, s * .28, .4), (0, s * .28, .4 + high), .025, "upper", sides=4)
        k = int(high / .32)
        for i in range(k + 1):
            F.rod((0, -wide / 2, .42 + i * high / k * .97), (0, wide / 2, .42 + i * high / k * .97), .015, "upper", sides=4)
            F.rod((.3, -wide / 2.6, .42 + i * high / k * .97), (.3, wide / 2.6, .42 + i * high / k * .97), .012, "upper", sides=3)
        F.rod((0, 0, .3), (0, 0, .4 + high), .03, "upper", sides=5)
        for s in (-1, 1):                                   # (the front row on its own two uprights and their booms)
            F.rod((.3, s * .28, .42), (.3, s * .28, .42 + high * .97), .014, "upper", sides=3)
            for t in (.0, .5, 1.0):
                F.rod((0, s * .28, .42 + high * .97 * t), (.3, s * .28, .42 + high * .97 * t), .016, "upper", sides=4)
    return rn


# ---- gun houses -------------------------------------------------------------------------------------------------------------
def turret_part(yard, name, x, z, raised, bearing, limits, rate, parent=None, y=0.0):
    """The turning part of a gun mounting, exactly as shipyard.Yard.turret makes it (its name, pivot, limits and rest)."""
    m = yard.m
    half = parent or yard.half(x)
    tname = m.part(name, half, (x, y, z + raised + .45), axis=(0, 0, -1), limits=list(limits), kind="turn",
                   note=f"trains: plus turns it clockwise seen from above, so its bearing is its rest bearing plus the turn (0 ahead, 90 to starboard, 180 astern); rest bearing {int(-bearing % 360)}; about {rate:g} degrees a second")
    m.parts[m.part_at[tname]].rest = -bearing % 360
    m.parts[m.part_at[tname]].rate = rate
    return tname, Frame(m, (x, y, z + raised + .45), bearing)


def gun(yard, F, tname, k, at, long, bore, elev=(-10, 80), rest=4.0, bag=None, port=0.0, sides=14, brake=False, breech=None, step=True, crest=True):
    """One gun in its own part: a barrel that steps down hoop by hoop to a rolled muzzle, a dark bore; `bag` the canvas
    blast bag from `port` (how far ahead of the trunnion the gun leaves the house)."""
    m = yard.m
    piv = F.p(at)
    fwd, lat = F.d((1, 0, 0)), F.d((0, 1, 0))
    g = m.part(f"{tname}.gun.{k}", tname, piv, axis=tuple(-lat), limits=list(elev), slide=tuple(-fwd), slide_limits=[0.0, round(bore * 5.0, 2)], kind="turn",
               note="a gun: plus lifts the muzzle; slides back along its own length when it fires")
    m.use(g)
    G = F.sub(at, 0, rest)
    b = bore
    prof = [(0, b * 1.7), (port, b * 1.7), (port + long * .10, b * 1.6), (port + long * .11, b * 1.38), (port + long * .34, b * 1.24), (port + long * .345, b * 1.12), (port + long * .66, b * .98), (port + long * .665, b * .92),
            (port + long * .955, b * .80), (port + long * .965, b * .92), (port + long * .99, b * .95), (port + long, b * .88)]
    if brake:                                              # (a muzzle brake or a wide muzzle swell)
        prof = prof[:-3] + [(port + long * .9, b * .82), (port + long * .905, b * 1.2), (port + long * .99, b * 1.2), (port + long, b * 1.0)]
    G.lathe((0, 0, 0), (1, 0, 0), prof, "upper", sides, (True, False))
    tip = Vector((port + long, 0, 0))
    G.m.add([G.p(tip + Vector((0, math.cos(2 * math.pi * i / sides) * b * q, math.sin(2 * math.pi * i / sides) * b * q))) for q in (.88, .52) for i in range(sides)],
            [(i, (i + 1) % sides, sides + (i + 1) % sides, sides + i) for i in range(sides)], "steel", False, lambda q: G.d((1, 0, 0)))
    G.m.add([G.p(tip + Vector((d, math.cos(2 * math.pi * i / sides) * b * .52, math.sin(2 * math.pi * i / sides) * b * .52))) for d in (0, -b * 1.6) for i in range(sides)],
            [(i, (i + 1) % sides, sides + (i + 1) % sides, sides + i) for i in range(sides)], "black", True, lambda q: G.p(tip) + G.d((1, 0, 0)) * (q - G.p(tip)).dot(G.d((1, 0, 0))) - q)
    G.disc(tip - Vector((b * 1.6, 0, 0)), (1, 0, 0), b * .52, "black", sides)
    if bag:                                                # (gathered canvas: rings that swell and nip)
        L, r0 = bag
        G.lathe((port - .22, 0, 0), (1, 0, 0), [(0, r0), (.14, r0 * 1.04), (L * .28, r0 * .90), (L * .36, r0 * .93), (L * .56, r0 * .74), (L * .63, r0 * .77), (L * .85, b * 1.95), (L * .95, b * 1.9), (L, b * 1.62)], "bag", sides, (False, True))
    if breech:                                             # (an open mounting's: slide, breech ring and block, recoil cylinders over the barrel)
        L = breech
        G.lathe((-L, 0, 0), (1, 0, 0), [(0, b * 1.5), (.06, b * 1.9), (L * .3, b * 2.0), (L, b * 1.8)], "gunmetal", 12)
        G.box((-L * .86, 0, 0), (L * .3, b * 4.4, b * 4.6), "gunmetal")
        for s in (-1, 1):
            G.rod((-L * .5, s * b * 1.1, b * 2.7), (port * .8 + long * .16, s * b * 1.1, b * 2.4), b * .75, "upper", sides=9)
        G.box((-L * .1, 0, -b * 2.0), (L * 1.3, b * 3.0, b * 1.0), "upper")
    m.socket(f"muzzle.{tname}.{k}", G.p(tip), G.d((1, 0, 0)), g, "flash, smoke and the shell leave here")
    m.use(tname)
    return g


def hatch_plate(F, at, long, wide, paint="door", yaw=0.0):
    G = F.sub(at, yaw)
    G.slab(rr(long / 2, -long / 2, -wide / 2, wide / 2, min(long, wide) * .2, 2), -.02, .06, paint, bevel=.02)
    G.bar((long * .3, -wide * .2, .08), (long * .3, wide * .2, .08), .03, .04, "steel")
    for s in (-1, 1):
        G.rod((-long / 2 - .02, s * wide * .3 - .07, .04), (-long / 2 - .02, s * wide * .3 + .07, .04), .03, "steel", sides=5)


def sight_hood(F, at, k=1.0, paint="roof", yaw=0.0):
    """A sighting hood on a turret's roof or shoulder: a stub box with a hooded eye."""
    G = F.sub(at, yaw)
    G.slab(rr(.34 * k, -.42 * k, -.26 * k, .26 * k, .1 * k, 2), -.05, .34 * k, paint, top=rr(.2 * k, -.38 * k, -.2 * k, .2 * k, .09 * k, 2), bevel=.04)
    G.box((.29 * k, 0, .17 * k), (.06, .26 * k, .1 * k), "glass", pitch=-22)


def grab_rail(F, pts, off=(0, 0, .12), r=.016, paint="upper", every=1.0):
    pts = [Vector(p) for p in pts]
    o = Vector(off)
    F.pipe([p + o for p in pts], r, paint, 4)
    for a, b in zip(pts, pts[1:]):
        n = max(1, int((b - a).length / every))
        for k in range(n + 1):
            q = a.lerp(b, k / n)
            F.rod(q - o * .15, q + o, r, paint, sides=3)


def house_538(yard, name, x, z, raised=0.0, bearing=0.0, guns=1, limits=(-145, 145), y=0.0, parent=None, S=3.5, hatch_open=True, base=True, socket_from=None):
    """The American five-inch gun house, single or twin: a tall box with rounded edges, its face laid back, canvas where the
    gun comes out, the pointer's and trainer's sights on its shoulders, doors in its sides, the mount captain out of his
    hatch, vents and a ladder abaft."""
    m = yard.m
    tn, F = turret_part(yard, name, x, z, raised, bearing, limits, 15.0, parent, y)
    twin = guns == 2
    W, L0, L1, T = (1.98, 1.95, -2.45, 2.15) if twin else (1.62, 1.72, -2.35, 2.05)
    if base:
        m.use(parent or yard.half(x))
        m.lathe((x, y, z + raised - .05), Z, [(0, 1.62 if twin else 1.36), (.2, 1.62 if twin else 1.36), (.22, 1.5 if twin else 1.24), (.34, 1.5 if twin else 1.24)], "upper", 30, (False, True))
    m.use(tn)
    z0 = -.22
    F.lathe((0, 0, -.14), (0, 0, 1), [(0, 1.5 if twin else 1.22), (.08, 1.5 if twin else 1.22)], "steel", 30, (True, False))
    lo = rr(L0, L1, -W, W, .30, 4)
    n = len(lo)
    face = lambda q, t: (q[0] - max(0.0, (q[0] - L0 + .75)) * t, q[1] * (1 - .035 * t))
    rows = []
    for zz, t in ((z0, 0), (z0 + .5, .0), (T - .55, .62), (T - .2, .92)):
        rows.append([(*face(q, t), zz) for q in lo])
    e1 = [face(q, 1.25) for q in _offset(lo, -.10)]
    e2 = [face(q, 1.5) for q in _offset(lo, -.30)]
    rows += [[(*q, T - .06) for q in e1], [(*q, T) for q in e2]]
    F.loft(rows, "upper", (True, False), True)
    m.add([F.p(q) for q in rows[-1]] + [F.p((-.3, 0, T + .03))], [(k, (k + 1) % n, n) for k in range(n)], "roof", False, lambda q: Z)
    # the gun ports: tall dark slots with a raised frame
    tr = Vector((1.12, 0, .63))
    gap = 1.05 if twin else 0.0
    guns_ = []
    for k in range(guns):
        o = (k - (guns - 1) / 2) * gap
        fx = L0 - .20
        F.plate([(L0 + .015, o - .30, .18), (L0 + .015, o + .30, .18), (L0 - .42, o + .30, T - .30), (L0 - .42, o - .30, T - .30)], .03, "black")
        for s in (-1, 1):
            F.bar((L0 + .02, o + s * .33, .12), (L0 - .43, o + s * .33, T - .26), .08, .08, "upper", up=(1, 0, .3))
        F.bar((L0 - .42, o - .36, T - .27), (L0 - .42, o + .36, T - .27), .1, .08, "upper")
        guns_.append(gun(yard, F, tn, k + 1, (tr.x, o, tr.z), 3.75, .127, rest=4.0, bag=(.95, .36), port=fx - tr.x + .1))
    for s in (-1, 1):                                       # sights: a hood on each shoulder with its shutter up
        G = F.sub((L0 - .62, s * (W - .02), T - .85), 0)
        G.box((0, s * .10, 0), (.55, .28, .42), "upper", top=(.8, .8))
        G.box((.27, s * .10, .02), (.04, .18, .18), "glass")
        G.box((.33, s * .10, .2), (.16, .24, .03), "upper", pitch=20)
        door(F.sub((-.9, s * W, z0), 90 * s), (0, 0, -.12), .72, 1.5, .24)
        F.box((.35, s * (W + .02), T - 1.35), (.5, .05, .3), "door")
        grab_rail(F, [(-.45, s * W, T - .42), (.55, s * W, T - .42)], (0, s * .1, 0))
        F.box((L0 - .02 - .0, s * (W - .45), .1), (.05, .3, .25), "door", pitch=0)
    ladder(F.sub((L1, .55, z0), 180), (0, 0, 0), T - z0 - .1, .4)
    F.box((L1 - .03, -.55, z0 + .95), (.06, .75, 1.1), "door")
    hatch_plate(F, (-1.5, -.7, T + .02), .75, .65)
    hatch_plate(F, (-.35, .75, T + .02), .7, .6)
    mushroom(F, (-1.75, .62, T), .24, .5)
    mushroom(F, (.05, -.85, T), .2, .42)
    F.lathe((-.75, .05, T - .02), (0, 0, 1), [(0, .40), (.26, .40), (.28, .33)], "roof", 16, (False, False))
    F.disc((-.75, .05, T + .12), (0, 0, 1), .38, "black", 16)
    if hatch_open:
        F.plate([(-1.18, .05 - .34, T + .26), (-1.18, .05 + .34, T + .26), (-1.42, .05 + .34, T + .88), (-1.42, .05 - .34, T + .88)], .05, "roof")
        man(F.sub((-.75, .05, T - .92)), "point", True)
    # brass on deck: powder cases under the after chute
    return tn, guns_


def house_jp5(yard, name, x, z, raised=0.0, bearing=0.0, limits=(-145, 145), y=0.0, parent=None, base=True, elev=(-10, 80)):
    """The Japanese twin 12.7 cm house of the big destroyers: flat plates, a face leaning well back to a knuckle, a canvas
    boot at each gun, the layer's and trainer's shutters, doors at the back, a rounded back edge to the roof."""
    m = yard.m
    tn, F = turret_part(yard, name, x, z, raised, bearing, limits, 15.0, parent, y)
    if base:
        m.use(parent or yard.half(x))
        m.lathe((x, y, z + raised - .05), Z, [(0, 1.75), (.24, 1.75), (.26, 1.6), (.36, 1.6)], "upper", 30, (False, True))
    m.use(tn)
    W, z0, T = 1.95, -.22, 1.98
    F.lathe((0, 0, -.14), (0, 0, 1), [(0, 1.58), (.08, 1.58)], "steel", 30, (True, False))
    lo = [(2.25, 1.15), (1.55, W), (-2.1, W), (-2.45, W - .35), (-2.45, -W + .35), (-2.1, -W), (1.55, -W), (2.25, -1.15)]
    kn = [(2.10, 1.13), (1.48, W - .02), (-2.1, W - .02), (-2.45, W - .37), (-2.45, -W + .37), (-2.1, -W + .02), (1.48, -W + .02), (2.10, -1.13)]
    hi = [(1.05, .98), (.72, W - .20), (-2.0, W - .20), (-2.3, W - .5), (-2.3, -W + .5), (-2.0, -W + .20), (.72, -W + .20), (1.05, -.98)]
    in_ = [(.9, .9), (.62, W - .32), (-1.95, W - .32), (-2.2, W - .6), (-2.2, -W + .6), (-1.95, -W + .32), (.62, -W + .32), (.9, -.9)]
    n = len(lo)
    F.loft([[(*q, z0) for q in lo], [(*q, .28) for q in kn], [(*q, T - .08) for q in hi], [(*q, T) for q in in_]], "upper", (True, False))
    m.add([F.p((*q, T)) for q in in_] + [F.p((-.7, 0, T + .05))], [(k, (k + 1) % n, n) for k in range(n)], "roof", False, lambda q: Z)
    guns_ = []
    slope = lambda zz: lerp(2.10, 1.05, (zz - .28) / (T - .36))
    for k in range(2):
        o = (k - .5) * 1.11
        F.plate([(slope(.3) + .02, o - .27, .3), (slope(.3) + .02, o + .27, .3), (slope(1.7) + .02, o + .27, 1.7), (slope(1.7) + .02, o - .27, 1.7)], .03, "black")
        for s in (-1, 1):
            F.bar((slope(.25) + .03, o + s * .29, .25), (slope(1.75) + .03, o + s * .29, 1.75), .07, .07, "upper", up=(1, 0, .8))
        guns_.append(gun(yard, F, tn, k + 1, (1.184, o, .666), 4.35, .127, elev, rest=4.0, bag=(1.1, .34), port=slope(.67) - 1.184 + .02))
    for s in (-1, 1):
        F.box((slope(1.1) + .02, s * 1.42, 1.1), (.05, .42, .34), "door", pitch=-35)
        F.box((slope(1.1) + .05, s * 1.42, 1.12), (.04, .28, .1), "glass", pitch=-35)
        sight_hood(F, (.05, s * 1.2, T), .9)
        door(F.sub((-1.25, s * (W - .06), z0), 90 * s), (0, 0, -.1), .66, 1.42, .22)
        grab_rail(F, [(-.7, s * (W - .14), T - .4), (.45, s * (W - .14), T - .4)], (0, s * .1, 0))
        F.box((.45, s * (W - .02), .35), (.6, .07, .45), "door")
        ladder(F.sub((-2.44, s * .95, z0), 180), (0, 0, 0), T - z0 - .1, .38)
    F.box((-2.47, 0, z0 + .9), (.06, .8, 1.25), "door")
    F.lathe((-1.35, 0, T - .02), (0, 0, 1), [(0, .36), (.28, .36), (.3, .28)], "roof", 14)
    for s in (-1, 1):
        mushroom(F, (-1.75, s * .9, T), .2, .4)
    F.box((-.4, 0, T + .06), (.9, .6, .1), "roof", top=(.9, .9))
    return tn, guns_


def shield_gun(yard, name, x, z, raised=0.0, bearing=0.0, bore=.12, long=5.2, limits=(-145, 145), y=0.0, parent=None, S=3.0, style="UK", elev=(-8, 40), crew=5, barrels=1):
    """A gun behind a shield open at the back (British, German, French and Italian destroyers): the shield's flat plates and
    shutters, the mounting and breech in the open behind it, and her crew at their stations."""
    m = yard.m
    tn, F = turret_part(yard, name, x, z, raised, bearing, limits, 15.0, parent, y)
    m.use(tn)
    F.lathe((0, 0, -.47), (0, 0, 1), [(0, S * .40), (.1, S * .40), (.12, S * .34), (.3, S * .33), (.34, S * .44), (.42, S * .44)], "upper", 28)
    piv = Vector((.2 * S, 0, .25 * S))
    Lf, W = .62 * S, .5 * S
    T = .56 * S if style != "GER" else .62 * S
    zb = -.05
    P = lambda *q: [Vector(v) for v in q]
    if style == "GER":                                     # a deep shield with a rounded roof edge
        fr = P((Lf, W * .62, zb), (Lf, -W * .62, zb), (Lf - .2 * S, -W * .56, T), (Lf - .2 * S, W * .56, T))
        rear, roof_back = -.36 * S, -.30 * S
    else:
        fr = P((Lf, W * .55, zb), (Lf, -W * .55, zb), (Lf - .16 * S, -W * .5, T), (Lf - .16 * S, W * .5, T))
        rear, roof_back = -.14 * S, -.02 * S
    th = .035
    gapy = bore * 2.6 + (.55 if barrels == 2 else 0)
    # the face, in two plates either side of the port and one over it
    for s in (-1, 1):
        F.plate([(Lf, s * gapy, zb), (Lf, s * W * .6, zb), (Lf - .18 * S, s * W * .54, T), (Lf - .18 * S, s * gapy, T)], th, "upper")
        F.plate([(Lf, s * W * .6, zb), (.22 * S, s * W, zb), (.12 * S, s * W * .92, T), (Lf - .18 * S, s * W * .54, T)], th, "upper")
        F.plate([(.22 * S, s * W, zb), (rear, s * W, zb + .1), (roof_back, s * W * .92, T), (.12 * S, s * W * .92, T)], th, "upper")
        F.box((Lf - .07 * S, s * W * .36, T * .62), (.06, .16 * S, .1 * S), "door", pitch=-18)
        F.box((Lf - .055 * S, s * W * .36, T * .62), (.05, .1 * S, .035 * S), "glass", pitch=-18)
        F.bar((.2 * S, s * (W - .03), .02), (.13 * S, s * (W * .92 - .03), T - .03), .05, .05, "upper")
        F.bar((rear + .02, s * (W - .03), .08), (roof_back, s * (W * .92 - .03), T - .03), .05, .05, "upper")
        grab_rail(F, [(.05 * S, s * W * .98, T * .55), (rear * .4, s * W * .98, T * .55)], (0, s * .09, 0))
    F.plate([(Lf - .18 * S, W * .54, T), (Lf - .18 * S, -W * .54, T), (.12 * S, -W * .92, T), (roof_back, -W * .92, T), (roof_back, W * .92, T), (.12 * S, W * .92, T)], th, "roof", "upper")
    F.plate([(Lf - .13 * S, -gapy, T * .68), (Lf - .13 * S, gapy, T * .68), (Lf - .18 * S, gapy, T), (Lf - .18 * S, -gapy, T)], th, "upper")
    # the mounting
    F.lathe((0, 0, -.06), (0, 0, 1), [(0, S * .2), (.25 * S * .5, S * .15)], "upper", 16)
    for s in (-1, 1):
        w = bore * 2.4 + (.55 if barrels == 2 else 0)
        F.plate([(piv.x + .16 * S, s * w, -.02), (piv.x - .2 * S, s * w, -.02), (piv.x - .09 * S, s * w, piv.z + .06 * S), (piv.x + .07 * S, s * w, piv.z + .06 * S)], .07, "upper")
        F.lathe((piv.x, s * (w + .02), piv.z), (0, s, 0), [(0, .07 * S * .8), (.07, .07 * S * .8)], "steel", 12)
        F.rod((piv.x - .06 * S, s * w, piv.z - .05 * S), (piv.x - .06 * S, s * (w + .32), piv.z - .03 * S), .02, "steel")
        F.lathe((piv.x - .06 * S, s * (w + .32), piv.z - .03 * S), (0, s, 0), [(0, .17), (.03, .17)], "steel", 14)
        F.box((piv.x - .12 * S, s * (w + .42), .28), (.36, .34, .05), "steel")
        F.rod((piv.x - .12 * S, s * (w + .42), 0), (piv.x - .12 * S, s * (w + .42), .28), .04, "steel")
        F.rod((piv.x + .02 * S, s * (w + .2), piv.z + .05 * S), (Lf - .13 * S, s * W * .36, T * .62), .03, "gunmetal", sides=7)
    guns_ = []
    for k in range(barrels):
        o = (k - (barrels - 1) / 2) * 1.1
        guns_.append(gun(yard, F, tn, k + 1, (piv.x, o, piv.z), long - .2, bore, elev, rest=4.0, port=Lf - piv.x, breech=.30 * S, brake=False))
    if crew:
        w = bore * 2.4 + (.55 if barrels == 2 else 0)
        for s in (-1, 1):
            man(F.sub((piv.x - .13 * S, s * (w + .42), -.18), 0), "sit", True, "helmet")
        back = piv.x - .36 * S
        spots = [(back - .15, .62, -20, "load", None), (back - .75, .15, 0, "load", "shell"), (back - .5, -.75, 25, "point", None), (back - 1.35, .75, -15, "load", "shell"), (back - 1.5, -.5, 10, "stand", None)]
        for i in range(max(0, crew - 2)):
            px, py, yw, ps, ld = spots[i % 5]
            man(F.sub((px, py, -.44), yw), ps, True, "helmet", load=ld)
    return tn, guns_


def heavy_turret(yard, name, x, z, S, barrels, long, bore, raised=0.0, bearing=0.0, style="US", limits=(-145, 145), elev=(-3, 40), rest=3.0, rate=5.0, y=0.0, parent=None, top_gun=None, roof_things=True, floats=True, barbette=True, rails=True):
    """A battleship's or a cruiser's turret on its barbette: the armoured house of her navy (its plan and slopes), the roof's
    joint and bolts' edge, the rangefinder's ears, sighting hoods, periscopes, hatches, vents, rails and ladders, floats on
    its sides, a canvas boot to every gun."""
    m = yard.m
    half = parent or yard.half(x)
    if barbette:
        m.use(half)
        rb = S * .47
        F0 = Frame(m, (x, y, z))
        h = raised + .42
        F0.lathe((0, 0, -.08), (0, 0, 1), [(0, rb * 1.03), (.2, rb * 1.03), (.22, rb), (h * .5, rb), (h, rb)], "upper", 40, (False, False))
        F0.lathe((0, 0, h - .1), (0, 0, 1), [(0, rb * 1.02), (.1, rb * 1.02), (.12, rb * .9)], "steel", 40, (False, True))
        if raised > 1.6:
            for a in (90, -90):
                t = math.radians(a)
                door(F0.sub((math.cos(t) * rb, math.sin(t) * rb, 0), a), (-.03, 0, 0), .68, min(1.6, h - .5))
            for a in (140, 220):
                t = math.radians(a + bearing)
                ladder(F0.sub((math.cos(t) * rb, math.sin(t) * rb, 0), a + bearing), (-.02, 0, 0), h - .1, .4)
            for k in range(6):
                t = math.radians(30 + 60 * k)
                F0.box((math.cos(t) * (rb + .05), math.sin(t) * (rb + .05), h * .62), (.14, .42, .52), "upper", yaw=math.degrees(t), top=(.8, .95))
    tn, F = turret_part(yard, name, x, z, raised, bearing, limits, rate, parent, y)
    m.use(tn)
    hh = .30 * S
    Lf, Lr = .66 * S, .80 * S
    face_top = .3
    if style == "US":                                      # a long low house, sides upright, the face laid well back
        lo = [(Lf, .33), (.30, .47), (-.45, .47), (-Lr / S, .36)]
        hi = [(Lf / S - .20, .31), (.22, .45), (-.45, .45), (-Lr / S + .02, .345)]
        lo[0] = (Lf / S, .33)
    elif style == "JP":                                    # a broad house whose sides slope in, a steep short face
        lo = [(Lf / S, .30), (.26, .5), (-.5, .5), (-Lr / S, .34)]
        hi = [(Lf / S - .20, .26), (.12, .42), (-.52, .42), (-Lr / S + .05, .29)]
    elif style == "GER":                                   # many-sided, the roof's edges sloped all round
        lo = [(Lf / S, .30), (.30, .49), (-.40, .49), (-Lr / S + .02, .31)]
        hi = [(Lf / S - .22, .24), (.18, .40), (-.42, .40), (-Lr / S + .1, .25)]
    elif style == "UK":                                    # slab-sided and boxy, a tall flat face
        lo = [(Lf / S, .36), (.42, .48), (-.62, .48), (-Lr / S, .40)]
        hi = [(Lf / S - .06, .35), (.38, .46), (-.62, .46), (-Lr / S + .01, .385)]
    elif style == "ITA":                                   # rounded, high-backed
        lo = [(Lf / S, .30), (.34, .47), (-.42, .48), (-Lr / S + .04, .33)]
        hi = [(Lf / S - .24, .27), (.16, .41), (-.44, .42), (-Lr / S + .1, .28)]
    elif style == "SOV":                                   # an old battleship's house: upright sides, a broad blunt face, a rounded-off back
        lo = [(Lf / S, .37), (.40, .465), (-.46, .465), (-Lr / S, .30)]
        hi = [(Lf / S - .05, .36), (.37, .45), (-.46, .45), (-Lr / S + .02, .29)]
    else:                                                  # FRA: a very wide house
        lo = [(Lf / S, .40), (.34, .5), (-.55, .5), (-Lr / S, .38)]
        hi = [(Lf / S - .2, .37), (.2, .45), (-.55, .45), (-Lr / S + .05, .33)]
    ring = lambda L: [(q[0] * S, q[1] * S) for q in L] + [(q[0] * S, -q[1] * S) for q in reversed(L)]
    L, H = ring(lo), ring(hi)
    n = len(L)
    b = .018 * S
    H2 = [(q[0] * .975 - .0, q[1] * .965) for q in H]
    z0 = .06
    F.loft([[(*q, z0) for q in L], [(*q, z0 + .07 * S) for q in L], [(*q, hh - b) for q in H], [(*q, hh) for q in H2]], "upper", (False, False))
    crown = (.035 if rails else .012) * S                 # (flatter where the next turret's floor passes over her roof)
    m.add([F.p((*q, hh)) for q in H2] + [F.p((-.1 * S, 0, hh + crown)), F.p((-.62 * S, 0, hh + crown * .8))],
          [(0, 1, n), (1, 2, n + 1, n), (2, 3, n + 1), (3, 4, n + 1), (4, 5, n + 1), (5, 6, n, n + 1), (6, 7, n), (7, 0, n)] if n == 8 else [(k, (k + 1) % n, n) for k in range(n)], "roof", False, lambda q: Z)
    m.add([F.p((*q, z0)) for q in L] + [F.p((0, 0, z0))], [(k, (k + 1) % n, n) for k in range(n)], "steel", False, lambda q: -Z)
    F.lathe((0, 0, -.06), (0, 0, 1), [(0, S * .445), (.14, S * .445)], "steel", 40, (True, False))
    roofz = lambda xx: hh + crown * max(0.0, 1 - abs(xx + .3 * S) / (.75 * S)) * .9
    # the roof plate's edge: a raised strap round it
    for p, q in zip(H2, H2[1:] + H2[:1]):
        F.bar((p[0] * .985, p[1] * .985, hh + .012), (q[0] * .985, q[1] * .985, hh + .012), .10, .05, "roof")
    for xx in (.1 * S, -.24 * S, -.52 * S):                 # its joints
        w = lerp(H2[1][1], H2[2][1], min(1, max(0, (H2[1][0] - xx) / (H2[1][0] - H2[2][0]))))
        F.bar((xx, -w * .96, hh + .02), (xx, 0, roofz(xx) + .02), .09, .035, "roof")
        F.bar((xx, w * .96, hh + .02), (xx, 0, roofz(xx) + .02), .09, .035, "roof")
    # the guns
    gap = S * (.21 if barrels >= 4 else .27 if barrels == 3 else .3)
    tr = Lf - .36 * S
    fz = hh * .5
    slope = (lo[0][0] - hi[0][0]) * S / max(hh - .07 * S - z0 - b, .2)
    fx = lambda zz: Lf - max(0.0, zz - z0 - .07 * S) * slope
    names = []
    for k in range(barrels):
        o = (k - (barrels - 1) / 2) * gap
        w = min(bore * 2.3, gap * .46)
        z1, z2 = z0 + .09 * S, hh - b * 1.4
        F.plate([(fx(z1) + .02, o - w, z1), (fx(z1) + .02, o + w, z1), (fx(z2) + .02, o + w, z2), (fx(z2) + .02, o - w, z2)], .04, "steel")
        for s in (-1, 1):
            F.bar((fx(z1) + .03, o + s * w, z1 - .05), (fx(z2) + .03, o + s * w, z2 + .02), .12, .12, "upper", up=(1, 0, slope))
        names.append(gun(yard, F, tn, k + 1, (tr, o, fz), long, bore, elev, rest=rest, bag=(max(bore * 7.0, 1.0), min(bore * 2.45, gap * .47)), port=fx(fz) - tr + .02, sides=18))
    # the rangefinder's ears
    wy = lerp(lo[2][1], hi[2][1], .55) * S
    ex = -.42 * S
    for s in (-1, 1):
        k = S / 12.0
        F.box((ex, s * (wy + .42 * k), hh * .58), (1.5 * k, 1.2 * k, 1.05 * k), "upper", top=(.9, .92))
        F.box((ex + .78 * k, s * (wy + .62 * k), hh * .58), (.08, .5 * k, .5 * k), "glass")
        F.box((ex + .84 * k, s * (wy + .62 * k), hh * .58 + .34 * k), (.22 * k, .62 * k, .05), "upper")
        F.plate([(ex - .5 * k, s * wy * .98, hh * .58 - .5 * k), (ex - .5 * k, s * (wy + .8 * k), hh * .58 - .5 * k), (ex - .5 * k, s * wy * .99, hh * .58 - 1.15 * k)], .08, "upper")
        # ladder, grab rails, a door under the overhang
        sx = -.12 * S
        ywall = lambda zz, xx=sx: s * (lerp(lo[1][1], lo[2][1], .5) + (lerp(hi[1][1], hi[2][1], .5) - lerp(lo[1][1], lo[2][1], .5)) * (zz / hh)) * S
        lx = -.28 * S
        F.bar((lx - .2, ywall(z0) + s * .12, z0 + .1), (lx - .2, ywall(hh) + s * .12, hh + .05), .04, .04, "upper")
        F.bar((lx + .2, ywall(z0) + s * .12, z0 + .1), (lx + .2, ywall(hh) + s * .12, hh + .05), .04, .04, "upper")
        for i in range(max(3, int(hh / .34))):
            zz = z0 + .25 + i * .34
            if zz < hh:
                F.rod((lx - .2, ywall(zz) + s * .12, zz), (lx + .2, ywall(zz) + s * .12, zz), .016, "upper", sides=4)
        grab_rail(F, [(.0, ywall(hh * .72), hh * .72), (.18 * S, ywall(hh * .72), hh * .72)], (0, s * .12, 0))
        if roof_things:
            sight_hood(F, (.22 * S, s * .30 * S * (hi[1][1] / .42), hh - .0), max(.8, S / 13))
            sight_hood(F, (-.02 * S, s * .20 * S, roofz(-.02 * S) - .03), max(.7, S / 15))
            hatch_plate(F, (-.60 * S, s * .17 * S, roofz(-.6 * S) - .02), max(.8, S * .07), max(.7, S * .06))
            vx = (hi[3][0] + (.045 if rails else .2)) * S
            mushroom(F, (vx, s * .10 * S, roofz(vx) - .05), max(.2, S * .02), max(.45, S * .045))
        if floats and S > 6:
            zc = hh * .5
            tilt = math.degrees(math.atan2((lo[2][1] - hi[2][1]) * S, hh))
            for i, fx_ in enumerate((.02 * S,) if S < 11 else (.05 * S, -.16 * S)):
                G = F.sub((fx_, ywall(zc) + s * .05, zc), 0, 0, -s * (90 - tilt))
                raft(G, (0, 0, 0), min(2.6, S * .19), min(1.25, hh * .5), .13, legs=False)
    back = lambda zz: lerp(lo[3][0], hi[3][0], (zz - z0) / (hh - z0)) * S      # (her back slopes: ladder and door lie on it)
    ly, dy = .16 * S, .12 * S
    for w in (-.2, .2):
        F.bar((back(z0 + .1) - .13, ly + w, z0 + .1), (back(hh) - .13, ly + w, hh + .05), .04, .04, "upper", up=(1, 0, 0))
        for zz in (z0 + .3, hh - .15):
            F.rod((back(zz) + .02, ly + w, zz), (back(zz) - .13, ly + w, zz), .018, "upper", sides=4)
    for i in range(max(3, int(hh / .34))):
        zz = z0 + .25 + i * .34
        if zz < hh:
            F.rod((back(zz) - .13, ly - .2, zz), (back(zz) - .13, ly + .2, zz), .016, "upper", sides=4)
    d0, d1, dw = hh * .17, hh * .67, .05 * S
    F.plate([(back(d0) - .02, -dy - dw, d0), (back(d0) - .02, -dy + dw, d0), (back(d1) - .02, -dy + dw, d1), (back(d1) - .02, -dy - dw, d1)], .1, "door")
    for zz in (lerp(d0, d1, .2), lerp(d0, d1, .8)):
        F.box((back(zz) - .09, -dy + dw, zz), (.09, .16, .09), "steel")
    rail_pts = [F.p((q[0] * .96, q[1] * .95, hh + .02)) for q in (H2[2], H2[3], H2[4], H2[5])]
    if roof_things:
        if rails:                                          # (none where the turret above her fires over it)
            rail(m, rail_pts, .85, 1.6, 2)
        F.box((-.40 * S, 0, roofz(-.4 * S) + .02 * S), (.10 * S, .24 * S, .06 * S), "roof", top=(.86, .9))
        for s in (-1, 1):
            F.lathe((.08 * S, s * .08 * S, roofz(.08 * S) - .04), (0, 0, 1), [(0, .13), (.4, .13), (.42, .09)], "roof", 10)
            F.box((.08 * S + .1, s * .08 * S, roofz(.08 * S) + .28), (.05, .13, .09), "glass")
    if top_gun:
        top_gun(F, (-.12 * S, 0, roofz(-.12 * S)))
    return tn, names


def house_twin_dp(yard, name, x, z, S=3.2, raised=0.0, y=0.0, bearing=0.0, limits=(-150, 150), elev=(-5, 80), rest=8.0, bore=.127, long=4.0, style="US", parent=None, base=True, open_=False, crew=0):
    """A twin high-angle mounting for a ship's side: a boxy house (US, UK, FRA, ITA), or the open Japanese and German kind
    with a shield before the guns. The part's name and pivots are those of shipyard.Yard.turret's `medium` style."""
    m = yard.m
    tn, F = turret_part(yard, name, x, z, raised, bearing, limits, 15.0, parent, y)
    if base:
        m.use(parent or yard.half(x))
        m.lathe((x, y, z + raised - .05), Z, [(0, S * .47), (.22, S * .47), (.24, S * .43), (.36, S * .43)], "upper", 26, (False, True))
    m.use(tn)
    Lf, hh = .62 * S, .36 * S
    T = max(1.75, .56 * S)
    tr = (Lf - .3 * S, hh * .5)
    F.lathe((0, 0, -.12), (0, 0, 1), [(0, S * .42), (.1, S * .42)], "steel", 26, (True, False))
    W = .5 * S
    names = []
    if not open_:
        lay = {"US": .26, "UK": .10, "FRA": .34, "ITA": .34, "GER": .3}.get(style, .26) * S
        lo = rr(Lf, -Lf * 1.02, -W, W, .10 * S, 3)
        n = len(lo)
        f = lambda q, t: (q[0] - max(0.0, q[0] - Lf + lay * 1.6) / (lay * 1.6) * lay * t, q[1] * (1 - .05 * t))
        rows = [[(*q, -.16) for q in lo], [(*q, .05 * S) for q in lo], [(*f(q, .9), T - .12) for q in lo], [(*f(q, 1.1), T - .03) for q in _offset(lo, -.08)], [(*f(q, 1.25), T) for q in _offset(lo, -.2)]]
        F.loft(rows, "upper", (True, False), True)
        m.add([F.p(q) for q in rows[-1]] + [F.p((-.1 * S, 0, T + .03))], [(k, (k + 1) % n, n) for k in range(n)], "roof", False, lambda q: Z)
        fx = lambda zz: Lf - lay * .9 * max(0, zz - .05 * S) / (T - .12 - .05 * S)
        for k in range(2):
            o = (k - .5) * S * .3
            F.plate([(fx(.06) + .02, o - .24, .06), (fx(.06) + .02, o + .24, .06), (fx(T * .85) + .02, o + .24, T * .85), (fx(T * .85) + .02, o - .24, T * .85)], .03, "black")
            for s in (-1, 1):
                F.bar((fx(.04) + .03, o + s * .27, .04), (fx(T * .88) + .03, o + s * .27, T * .88), .07, .07, "upper", up=(1, 0, .3))
            names.append(gun(yard, F, tn, k + 1, (tr[0], o, tr[1]), long, bore, elev, rest=rest, bag=(.9, .3), port=fx(tr[1]) - tr[0] + .04, sides=12))
        for s in (-1, 1):
            F.box((Lf - lay - .12 * S, s * (W - .02), T * .62), (.4, .22, .34), "upper", top=(.8, .8))
            F.box((Lf - lay - .12 * S + .2, s * (W + .02), T * .64), (.04, .13, .14), "glass")
            door(F.sub((-.25 * S, s * W * .99, -.16), 90 * s), (0, 0, -.1), .62, 1.35, .2)
            sight_hood(F, (.1 * S, s * .3 * S, T), .7)
        ladder(F.sub((-Lf * 1.02, .2 * S, -.16), 180), (0, 0, 0), T, .36)
        hatch_plate(F, (-.3 * S, -.2 * S, T + .01), .65, .55)
        mushroom(F, (-.42 * S, .24 * S, T), .18, .38)
    else:
        # her floor under shield, seats and loaders; the trunnion's axle from cheek to cheek
        F.slab(rpoly(sym([(Lf * .97, .26 * S), (Lf * .84, W * 1.02), (-.12 * S, W * 1.05), (-.66 * S, .34 * S)]), .15, 2), -.1, .0, "upper", "deck", bottom=True)
        F.rod((tr[0], -.27 * S, tr[1]), (tr[0], .27 * S, tr[1]), max(.13, bore * 1.3), "steel", sides=10)
        for s in (-1, 1):
            F.plate([(tr[0] + .5, s * .27 * S, -.05), (tr[0] - .6, s * .27 * S, -.05), (tr[0] - .25, s * .27 * S, tr[1] + .25), (tr[0] + .2, s * .27 * S, tr[1] + .25)], .08, "upper")
        for k in range(2):
            o = (k - .5) * S * .3
            names.append(gun(yard, F, tn, k + 1, (tr[0], o, tr[1]), long + .3, bore, elev, rest=rest, port=.35, breech=.95, sides=12))
        for s in (-1, 1):                                   # the shield: a face with side wings
            F.plate([(Lf * .95, s * .25 * S, .0), (Lf * .82, s * W, .0), (Lf * .62, s * W * .92, T), (Lf * .7, s * .25 * S, T)], .035, "upper")
            F.plate([(Lf * .82, s * W, .0), (-.1 * S, s * W * 1.03, .1), (-.02 * S, s * W * .92, T * .92), (Lf * .62, s * W * .92, T)], .035, "upper")
            F.box((Lf * .78, s * .36 * S, T * .7), (.05, .3, .14), "glass", pitch=-12)
            F.box((-.02, s * .36 * S, .42), (.34, .34, .05), "steel")
            F.rod((-.02, s * .36 * S, 0), (-.02, s * .36 * S, .42), .04, "steel")
            if crew:
                man(F.sub((-.06, s * .36 * S, .0)), "sit", True)
        F.plate([(Lf * .72, -.25 * S, T * .72), (Lf * .72, .25 * S, T * .72), (Lf * .7, .25 * S, T), (Lf * .7, -.25 * S, T)], .035, "upper")
        if crew > 2:
            for i in range(crew - 2):
                man(F.sub((-.42 * S - .5 * (i // 2), (.3 if i % 2 else -.35) * S * .6, .0), 10 if i % 2 else -10), "load", True, load="shell")
    return tn, names


def rpoly(pts, r=.6, steps=4):
    """A closed plan with its corners rounded (each point may carry its own radius)."""
    n, out = len(pts), []
    for i in range(n):
        p, a, b = (Vector(pts[j][:2]) for j in (i, i - 1, (i + 1) % n))
        q = pts[i][2] if len(pts[i]) > 2 else r
        da, db = min(q, (a - p).length * .48), min(q, (b - p).length * .48)
        if q < .02 or min(da, db) < .02:
            out.append(tuple(p))
            continue
        s, e = p + (a - p).normalized() * da, p + (b - p).normalized() * db
        for k in range(steps + 1):
            t = k / steps
            c = s.lerp(p, t).lerp(p.lerp(e, t), t)
            out.append(tuple(c))
    return out


def sym(pts):
    """A plan from its port half, fore end first."""
    return [tuple(q) for q in pts] + [(q[0], -q[1], *q[2:]) for q in reversed(pts) if abs(q[1]) > 1e-6]


# ---- what only a big ship carries --------------------------------------------------------------------------------------
def gallery(m, plan, z, high=1.1, screen=True, floor=.12, deck_paint="deck", ribs=1.2, open_=None, brackets=None, every=2.0):
    """A walkway round a tower: a floor of the plan `plan` (convex, points going round) with a screen or a rail at its edge.
    `open_`: a pair of bearings (degrees) between which the edge has only a rail. `brackets`: the plan of the wall under
    it, to which knees run down."""
    m.prism(plan, z - floor, z, "upper", top_paint=deck_paint, bottom=True, smooth=True)
    n = len(plan)
    c = Vector((sum(q[0] for q in plan) / n, sum(q[1] for q in plan) / n, z))
    e = _offset(plan, -.06)
    P = []
    for i in range(n):                                       # (points no further apart than a pace or two)
        a, b = Vector((*e[i], z)), Vector((*e[(i + 1) % n], z))
        k = max(1, int((b - a).length / every))
        P += [a.lerp(b, j / k) for j in range(k)]
    if not screen:
        rail(m, P + [P[0]], high, 1.6, 3)
    elif open_ is None:
        bulwark(m, P + [P[0]], high, centre=c, ribs=ribs)
    else:
        lo, hi = open_
        ang = [(math.degrees(math.atan2(q.y - c.y, q.x - c.x)) - lo) % 360 for q in P]
        i0 = min(range(len(P)), key=lambda i: ang[i])
        P, ang = P[i0:] + P[:i0], ang[i0:] + ang[:i0]
        if ang[1] > ang[-1] - 300 and ang[1] < ang[0]:
            P, ang = P[::-1], ang[::-1]
        w = (hi - lo) % 360
        inn = [q for q, a in zip(P, ang) if a <= w]
        out = [q for q, a in zip(P, ang) if a > w]
        if len(out) > 1:
            bulwark(m, out, high, centre=c, ribs=ribs)
        if len(inn) > 0:
            rail(m, [out[-1]] + inn + [out[0]], high, 1.5, 3)
    if brackets:
        for i in range(0, len(brackets)):
            a = Vector((*brackets[i], z - floor))
            j = min(range(n), key=lambda k: (plan[k][0] - a.x) ** 2 + (plan[k][1] - a.y) ** 2)
            b = Vector((*plan[j], z - floor))
            d = b - a
            if d.length < .35:
                continue
            s = Vector((d.y, -d.x, 0)).normalized()
            q = [a, a + d * .92, a - Z * min(1.1, d.length * .9)]
            m.add(q, [(0, 1, 2)], "upper", False, lambda _, s=s: s)
            m.add(q, [(0, 1, 2)], "upper", False, lambda _, s=s: -s)


def band_of(plan, x_min, sort=True):
    """The points of a plan ahead of x_min, from starboard round the front to port (for `windows`)."""
    n = len(plan)
    f = [q for q in plan if q[0] >= x_min]
    c = sum(q[0] for q in f) / max(1, len(f)) - 2.5
    f.sort(key=lambda q: math.atan2(q[1], q[0] - c))
    return f


def grown(plan, d):
    return _offset(plan, d)


def column(m, x, z0, z1, r0, r1, y=0.0, sides=28, rings=(), paint="upper", oval=1.0):
    """A tapering round tower, with bands about it."""
    h = z1 - z0
    n = max(2, int(h / 2.2))
    rows = [[Vector((x + math.cos(2 * math.pi * k / sides) * lerp(r0, r1, t) * oval, y + math.sin(2 * math.pi * k / sides) * lerp(r0, r1, t), lerp(z0 - .05, z1, t))) for k in range(sides)] for t in [i / n for i in range(n + 1)]]
    m.skin(rows, paint, (False, True), True)
    for t in rings:
        r = lerp(r0, r1, t)
        m.lathe((x, y, lerp(z0, z1, t) - .05), Z, [(0, r + .04), (.1, r + .04)], paint, sides, (True, True))


def crane(F, at, high, reach, yaw=0.0, luff=28.0, hook=.45):
    """A lattice jib crane: its kingpost, the operator's cab, the jib of four chords laced together, the wires and the block."""
    a = Vector(at)
    G = F.sub(a, yaw)
    G.lathe((0, 0, -.04), (0, 0, 1), [(0, .75), (.25, .75), (.3, .5), (high * .55, .42), (high * .56, .5), (high * .62, .5), (high * .63, .3), (high, .22)], "upper", 16)
    G.box((-.55, .0, high * .2 + .55), (1.3, 1.25, 1.3), "upper", top=(.9, .9))
    G.box((.12, .0, high * .2 + .8), (.06, .9, .5), "glass")
    t = math.radians(luff)
    foot = Vector((.5, 0, high * .2))
    tip = foot + Vector((math.cos(t) * reach, 0, math.sin(t) * reach))
    d = (tip - foot).normalized()
    up = Vector((-d.z, 0, d.x))
    n = max(5, int(reach / 1.3))
    w = lambda s: .42 * (1 - abs(2 * s - .75) ** 2 * .75) if s < .9 else .14
    cor = lambda s, i, j: foot + d * reach * s + up * j * w(s) * .9 + Vector((0, i * w(s), 0))
    for i in (-1, 1):
        for j in (-1, 1):
            G.pipe([cor(k / 6, i, j) for k in range(7)], .05, "upper", 5)
    for k in range(n):
        s0, s1 = k / n, (k + 1) / n
        for i in (-1, 1):
            G.rod(cor(s0, i, -1), cor(s1, i, 1), .026, "upper", sides=4, caps=(False, False))
        for j in (-1, 1):
            G.rod(cor(s0, -1, j), cor(s1, 1, j), .026, "upper", sides=4, caps=(False, False))
    G.lathe(tip + Vector((0, -.16, 0)), (0, 1, 0), [(0, .24), (.32, .24)], "steel", 12)
    top = Vector((0, 0, high - .1))
    for i in (-1, 1):
        G.rod(top + Vector((0, i * .1, 0)), tip + Vector((0, i * .12, .1)), .018, "rope", sides=3, caps=(False, False))
        G.rod(tip + Vector((.05, i * .06, 0)), tip + Vector((.05, i * .06, -reach * hook)), .014, "rope", sides=3, caps=(False, False))
    b = tip + Vector((.05, 0, -reach * hook))
    G.box(b, (.16, .26, .4), "steel")
    G.pipe([b + Vector((0, 0, -.2)), b + Vector((0, 0, -.42)), b + Vector((.12, 0, -.54)), b + Vector((.2, 0, -.42))], .035, "steel", 5)


def chocked(F, at, long, beam, deep, kind="motor", cover=False, paint="boat", lift=.55):
    """A boat on her chocks on a deck."""
    a = Vector(at)
    for t in (-.28, .22):
        F.slab([(a.x + t * long + .16, a.y + beam * .42), (a.x + t * long - .16, a.y + beam * .42), (a.x + t * long - .16, a.y - beam * .42), (a.x + t * long + .16, a.y - beam * .42)], a.z - .02, a.z + lift + deep * .32, "upper",
               top=[(a.x + t * long + .12, a.y + beam * .47), (a.x + t * long - .12, a.y + beam * .47), (a.x + t * long - .12, a.y - beam * .47), (a.x + t * long + .12, a.y - beam * .47)])
        F.pipe([a + Vector((t * long, -beam * .5 - .05, lift + deep * 1.0)), a + Vector((t * long * .98, -beam * .5 - .25, .0))], .02, "rope", 4)
        F.pipe([a + Vector((t * long, beam * .5 + .05, lift + deep * 1.0)), a + Vector((t * long * .98, beam * .5 + .25, .0))], .02, "rope", 4)
    boat(F, a + Vector((0, 0, lift)), long, beam, deep, kind, cover, paint)


def seaplane(F, at, span=11.0, biplane=False, twin=False, paint="boat", under="boat", red=False):
    """The ship's floatplane: round-sectioned fuselage, a real wing section, her floats on their struts, engine, airscrew,
    a glazed hood with her crew's place under it. The frame's x is her nose."""
    a = Vector(at)
    L = span * .82
    G = F.sub(a)
    zb = 2.35
    pro = ((.5, .30, .30, 0), (.47, .52, .55, 0), (.36, .58, .62, 0), (.2, .55, .68, .02), (.02, .5, .64, .04), (-.2, .34, .44, .1), (-.4, .16, .24, .18), (-.5, .05, .12, .22))
    G.loft([[(t * L, math.cos(2 * math.pi * k / 14) * w, zb + dz + math.sin(2 * math.pi * k / 14) * h) for k in range(14)] for t, w, h, dz in pro], paint, (True, True), True)
    G.lathe((.5 * L - .02, 0, zb), (1, 0, 0), [(0, .52), (.02, .3), (.25, .22), (.42, .04)], "steel", 12)
    for k in range(3):
        t = 2 * math.pi * k / 3 + .4
        d = Vector((0, math.cos(t), math.sin(t)))
        s = Vector((0, -math.sin(t), math.cos(t)))
        c = Vector((.5 * L + .2, 0, zb))
        G.loft([[c + d * r + s * w + X * .03, c + d * r + s * w - X * .03, c + d * r - s * w - X * .03, c + d * r - s * w + X * .03] for r, w in ((.15, .06), (.8, .13), (1.45, .06))], "black", (True, True))
    sec = ((0, .0), (.06, .5), (.3, .62), (.65, .38), (1, 0), (.6, -.18), (.2, -.32), (.05, -.3))

    def wing_(z0, half, x0, chord, dih=.03, tip=.62, thick=.17):
        for s in (-1, 1):
            rows = []
            for t in (0, .5, .86, .96, 1.0):
                c = chord * (lerp(1, tip, t) if t < .9 else lerp(1, tip, t) * (.86 if t < .98 else .55))
                y = s * t * half
                rows.append([(x0 - (chord - c) * .35 - q[0] * c, y, z0 + abs(y) * dih + q[1] * c * thick) for q in sec])
            G.loft(rows, paint, (False, True), True)
            if red:
                for way in (1, -1):
                    G.disc((x0 - chord * .42, s * half * .68, z0 + half * .68 * dih + (chord * .115 if way > 0 else -chord * .065)), (0, 0, way), chord * .34, "red", 20)
    wing_(zb + (.62 if biplane else -.12), span / 2, .24 * L, span * .17)
    if biplane:
        wing_(zb - .42, span * .43, .16 * L, span * .15)
        for s in (-1, 1):
            for dx in (0, -.9):
                G.rod((.19 * L + dx, s * span * .3, zb - .1), (.21 * L + dx, s * span * .32, zb + .95), .035, paint, sides=5)
            G.rod((.17 * L, s * .5, zb + .1), (.2 * L, s * .9, zb + .72), .03, paint, sides=5)
    for s in (-1, 1):
        G.loft([[(-.38 * L - q[0] * c, s * t * span * .2, zb + .3 + q[1] * c * .12) for q in sec] for t, c in ((0, 1.35), (.8, 1.0), (1, .5))], paint, (False, True), True)
    G.loft([[(-.38 * L - q[0] * c - (z_ * .3), q[1] * c * .10, zb + .3 + z_) for q in sec] for z_, c in ((0, 1.5), (.9, 1.1), (1.4, .5))], paint, (False, True), True)
    for y0 in ((-1.25, 1.25) if twin else (0,)):
        k = .75 if twin else 1.0
        zf = .62 * k
        G.loft([[(t * L, y0 + math.cos(2 * math.pi * i / 10) * w * k, zf + math.sin(2 * math.pi * i / 10) * h * k + dz) for i in range(10)] for t, w, h, dz in ((.52, .05, .06, .3), (.46, .32, .3, .12), (.25, .46, .46, 0), (0, .46, .46, 0), (-.2, .3, .34, .08), (-.36, .05, .1, .22))], paint, (True, True), True)
        for t in (.3, .02):
            for s in (-1, 1):
                G.rod((t * L, y0 + s * .22 * k, zf + .35 * k), (t * L * .9 + .1, s * .3 + y0 * .35, zb - .45), .045, paint, sides=6)
    if not twin:
        for s in (-1, 1):
            zf = 1.0
            G.lathe((.27 * L, s * span * .36, zf), (-1, 0, 0), [(0, .04), (.25, .2), (.9, .24), (2.1, .17), (2.6, .03)], paint, 8)
            for t in (.2, .1):
                G.rod((t * L, s * span * .36, zf + .15), (t * L, s * span * .36, zb + (-.4 if biplane else .1)), .03, paint, sides=5)
    G.loft([[(x_, w * math.cos(t), zb + .5 + h * math.sin(t)) for t in [math.pi * i / 6 for i in range(7)]] for x_, w, h in ((.2 * L, .2, .1), (.15 * L, .36, .42), (-.02 * L, .36, .46), (-.16 * L, .22, .16))], "glass", (True, True), False)
    for x_ in (.15, .06, -.03):
        G.pipe([(x_ * L, .37 * math.cos(t), zb + .5 + .455 * math.sin(t)) for t in [math.pi * i / 6 for i in range(7)]], .02, paint, 4)


def catapult(yard, x, y, z, long=18.0, bearing=0.0, plane=None, men=True):
    """A turntable catapult: a lattice girder on its pivot, the rails, the cradle, the machine on it."""
    m = yard.on(x)
    F = Frame(m, (x, y, z), bearing)
    F.lathe((0, 0, -.05), (0, 0, 1), [(0, 1.7), (.3, 1.7), (.33, 1.4), (.72, 1.35), (.75, 1.5), (.85, 1.5)], "upper", 24)
    h0, h1, w = .85, 1.55, .62
    for s in (-1, 1):
        for zz in (h0, h1):
            F.bar((-long / 2, s * w, zz), (long / 2, s * w, zz), .12, .12, "upper")
        n = int(long / 1.5)
        for k in range(n):
            a, b = -long / 2 + long * k / n, -long / 2 + long * (k + 1) / n
            F.bar((a, s * w, h0), (b, s * w, h1) if k % 2 == 0 else (b, s * w, h1), .06, .06, "upper", up=(0, 1, 0))
            F.bar((b, s * w, h0), (b, s * w, h1), .06, .06, "upper", up=(0, 1, 0))
        F.bar((-long / 2, s * w * .8, h1 + .09), (long / 2, s * w * .8, h1 + .09), .08, .08, "steel")
    for k in range(n + 1):
        F.bar((-long / 2 + long * k / n, -w, h1), (-long / 2 + long * k / n, w, h1), .07, .08, "upper")
        F.bar((-long / 2 + long * k / n, -w, h0), (-long / 2 + long * k / n, w, h0), .07, .08, "upper")
    if plane is not None:
        for xx in (-1.0, 1.4):
            F.box((xx - long * .1, 0, h1 + .3), (.25, 1.1, .4), "steel", top=(.6, .8))
        seaplane(F, (-long * .1, 0, h1 + .28), **plane)
    if men:
        man(F.sub((-1.4, 2.3, 0), -60), "point")
        man(F.sub((2.0, -2.2, 0), 70), "ease")
