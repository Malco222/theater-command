"""What the open-cockpit radial fighters of 1938 to 1941 have in common, and the sculptor does not lay: a cowling's
front plate with its shutters (soviet_i16.py), the slots round a cowling that single exhaust pipes stand in, the
rocker boxes' bulges round it (italy_c200.py), the broad fillet at the root of a low wing, a small windscreen with
nothing behind it, and the seams of a wheel's cover or a cockpit's side door.

Every one of them is laid from numbers a machine's own module gives, on her skin as her stations have it. Places are in
the game's axes (x ahead, y to starboard, z up) until they are laid, when `port` turns them to a battle model's.
"""
import math

from mathutils import Vector

from fitout import X, Z, body_top, port

TAU = 2.0 * math.pi


def _around(n):
    return [TAU * k / n for k in range(n)]


def top_of(hull, x, y=0.0):
    """How high her skin stands at x, y off her middle line."""
    return hull.top_at(x, y) if hasattr(hull, "top_at") else body_top(hull, x, y)


def on_side(hull, x, z, hand):
    """The point of her side at this height (hand +1 her starboard side, -1 her port), and which way it faces there."""
    lo, hi = -0.5 * math.pi, 0.5 * math.pi
    for _ in range(40):
        mid = 0.5 * (lo + hi)
        if hull.at(x, mid).z < z:
            lo = mid
        else:
            hi = mid
    a = 0.5 * (lo + hi)
    if hand < 0.0:
        a = math.pi - a
    return hull.at(x, a), hull.out(x, a)


# ---- the front of a cowling closed by a plate with openings (the I-16's) ---------------------------------------------
def shutter(m, z, plate, paint, blades="engine"):
    """A flat plate across the mouth of a cowling round her airscrew's boss, with one opening for every cylinder, each
    a wedge with rounded corners whose edge is turned back into the cowling, and the blade of its shutter, half shut,
    standing in it. plate: (x of its face, its inner and its outer radius, how many openings, their inner and outer
    radius, how many degrees either side of its middle an opening reaches, how deep its edge is turned back)."""
    x, r0, r1, n, h0, h1, half, deep = plate
    fine = m.fine
    around = 24 if fine else 8
    step = math.pi / n
    half = math.radians(half)

    def at(r, a, dx=0.0):
        return port(Vector((x + dx, r * math.sin(a), z + r * math.cos(a))))
    m.use("plane")
    for k in range(n):
        mid_a = TAU * k / n + step                          # (a rib at her top: an opening each side of it)
        rm = 0.5 * (h0 + h1)
        outer, hole, back = [], [], []
        for t in _around(around):
            c, s = math.cos(t), math.sin(t)
            big = max(abs(c), abs(s))
            cs, ss = c / big, s / big                       # (the wedge of the plate this opening stands in, square to it)
            r = rm + ((r1 - rm) if ss > 0.0 else (rm - r0)) * ss
            outer.append(at(r, mid_a + step * cs))
            e = 2.0 / (5.0 if fine else 9.0)                # (and the opening: a wedge with rounded corners)
            cr, sr = math.copysign(abs(c) ** e, c), math.copysign(abs(s) ** e, s)
            r = rm + 0.5 * (h1 - h0) * sr
            wide = half * (0.80 + 0.20 * sr)
            hole.append(at(r, mid_a + wide * cr))
            back.append(at(r + 0.006 * sr, mid_a + (wide + 0.012) * cr, -deep))
        m.skin([outer, hole], paint, smooth=False)
        if fine:
            c = at(rm, mid_a)
            verts = hole + back
            m.add(verts, [(i, (i + 1) % around, around + (i + 1) % around, around + i) for i in range(around)], paint, True,
                  lambda p, c=c: Vector((0.0, c.y - p.y, c.z - p.z)))
            # (its shutter: a plate behind the opening that covers a third of it)
            rows = [[at(h0 + (h1 - h0) * j / 3.0, mid_a + half * (-1.05 + 0.62 * i / 3.0), -deep * 0.9) for i in range(4)] for j in range(4)]
            m.sheet(rows, blades, up=X, smooth=False)


# ---- exhaust pipes that stand in slots round the cowling -------------------------------------------------------------
def slots(m, f, hull, places):
    """Her exhausts, each a short pipe of its own in a slot of her cowling's skin shaped like a tear, round in front and
    running out to a point behind: the slot's raised rim, the dark in it, and the pipe laid back in it with its open
    end. places: (x of the slot's front, how far round her from her beam in degrees, how long, how wide at its broadest,
    the pipe's radius). Their stains start where the pipes end (f.stains)."""
    fine = m.fine
    n = 14 if fine else 6
    m.use("plane")
    for x0, angle, long, wide, r in places:
        for hand in (1.0, -1.0):
            a0 = math.radians(angle) if hand > 0.0 else math.pi - math.radians(angle)
            turn = 1.0 if hand > 0.0 else -1.0

            def on(dx, d, proud=0.0):
                """A place in the slot, dx back from its front and d round her."""
                x = x0 - dx
                a = a0 + turn * d / max(hull.w(-x), 0.05)
                return hull.at(x, a) + hull.out(x, a) * proud
            edge = []                                        # (its outline: back along one side, forward along the other)
            for k in range(n + 1):
                t = 0.5 * (1.0 - math.cos(math.pi * k / n))
                w = 0.5 * wide * (math.sqrt(max(0.0, 1.0 - (1.0 - t / 0.3) ** 2)) if t < 0.3 else 1.0 - 0.80 * ((t - 0.3) / 0.7) ** 1.1)
                edge.append((t * long, w if k < n else 0.0))
            ring = edge + [(dx, -w) for dx, w in reversed(edge[1:-1])]
            c = (0.42 * long, 0.0)

            def grown(q, by):
                dx, d = q[0] - c[0], q[1] - c[1]
                far = math.hypot(dx, d) or 1.0
                return (q[0] + dx / far * by, q[1] + d / far * by)
            out = hull.out(x0 - c[0], a0)
            way = port(out)
            if fine:                                         # (the rim, turned out: up from her skin and down into the slot)
                m.skin([[port(on(*grown(q, 0.014), -0.002)) for q in ring], [port(on(*grown(q, 0.004), 0.009)) for q in ring],
                        [port(on(*grown(q, -0.004), 0.003)) for q in ring]], "steel", closed=True)
            middle = port(on(*c, proud=0.0035))
            m.add([port(on(*q, proud=0.0035)) for q in ring] + [middle], [(i, (i + 1) % len(ring), len(ring)) for i in range(len(ring))], "engine", True,
                  lambda p, w=way: w)
            # (the pipe: out of the slot's front, laid back along it, its end cut off square)
            a, b = on(0.10 * long, 0.0, -0.4 * r), on(0.60 * long, 0.0, 0.55 * r)
            m.rod(port(a), port(b), r, "exhaust", r * 0.94, sides=12 if fine else 5)
            d = (port(b) - port(a)).normalized()
            m.disc(port(b) + d * 0.002, d, r * 0.72, "engine", 12 if fine else 5)
            f.stains.append((hull, x0 - 0.62 * long, 1.7, a0))


# ---- the bulges of a radial's rocker boxes round its cowling (the C.200's) -------------------------------------------
def lay_coat(m, G, s, since):
    """Her upper coat's second colour (`graded`), laid point by point on the pieces of her skin that finish() has added
    (the points from number `since` on), as the sculptor lays it on her own."""
    blend = G["coat_of"](s).blend
    upper = m.paint_at["upper"]
    for k in range(len(m.faces) - 1, -1, -1):
        if max(m.faces[k]) < since:
            break
        if m.fpaint[k] == upper:
            for i in m.faces[k]:
                m.vblend[i] = blend(port(m.verts[i]))


def hump(m, hull, rows, paint="upper", front="inside"):
    """The hump behind an open cockpit, from the bulkhead behind her pilot's head down to nothing along her back. rows:
    (x, half its breadth at its foot, the height of that, half its breadth at the shoulder, the height of that, its top)."""
    fine = m.fine
    side, over = (5, 5) if fine else (1, 2)
    m.use("plane")
    rings = []
    for x, y0, z0, y1, z1, top in (rows if fine else [r for k, r in enumerate(rows) if k % 2 == 0 or k == len(rows) - 1]):
        half = [(y0 + 0.012, z0 - 0.045)] + [(y0 + (y1 - y0) * (k / side) ** 0.92, z0 + (z1 - z0) * k / side) for k in range(side)]
        half += [(y1 * math.cos(a), z1 + (top - z1) * math.sin(a)) for a in (0.5 * math.pi * k / over for k in range(over + 1))]
        rings.append([port(Vector((x, y, z))) for y, z in half] + [port(Vector((x, -y, z))) for y, z in reversed(half[:-1])])
    m.sheet(rings, paint, up=Vector((0.0, 0.0, 1.0)))
    face = [rings[0][0].lerp(rings[0][-1], 0.5)]
    n = len(rings[0])
    m.add(list(rings[0]) + face, [(k, k + 1, n) for k in range(n - 1)], front, False, lambda p: Vector((1.0, 0.0, 0.0)))


def bulges(m, hull, x0, x1, n, wide, high, paint="nose", first=0.0):
    """Small blisters round her cowling, one over each rocker box: each a drop, blunt in front and drawn out behind.
    x0, x1 its ends along her; n how many round her, the first so many degrees round her from her beam; wide and high its
    half breadth and how far it stands out."""
    fine = m.fine
    rows, cols = (12, 8) if fine else (4, 2)
    m.use("plane")
    for k in range(n):
        a0 = math.radians(first) + TAU * k / n
        lines = []
        for i in range(rows + 1):
            t = (i / rows) ** 1.35
            x = x0 + (x1 - x0) * t
            swell = math.sqrt(max(0.0, 1.0 - (1.0 - t / 0.3) ** 2)) if t < 0.3 else 1.0 - ((t - 0.3) / 0.7) ** 1.25
            row = []
            for j in range(cols + 1):
                b = -1.0 + 2.0 * j / cols
                a = a0 + b * wide * max(swell, 0.02) / max(hull.w(-x), 0.1)
                row.append(port(hull.at(x, a) + hull.out(x, a) * (high * swell ** 0.8 * math.cos(0.5 * math.pi * b) - 0.002)))
            lines.append(row)
        way = port(hull.out(0.5 * (x0 + x1), a0))
        m.sheet(lines, paint, up=way)


def rows_between(keys, step):
    """Rows of numbers at even steps along her between the few that are given (each row's first number, x, falling), on a
    smooth curve through them (a cubic that never swings past its keys: Fritsch and Carlson's)."""
    n, wide = len(keys), len(keys[0])
    h = [keys[i][0] - keys[i + 1][0] for i in range(n - 1)]
    slopes = []
    for c in range(1, wide):
        d = [(keys[i + 1][c] - keys[i][c]) / h[i] for i in range(n - 1)]
        m = [d[0]] + [0.0 if d[i - 1] * d[i] <= 0.0 else 2.0 * d[i - 1] * d[i] / (d[i - 1] + d[i]) for i in range(1, n - 1)] + [d[-1]]
        slopes.append(m)
    out = []
    count = max(1, int(round((keys[0][0] - keys[-1][0]) / step)))
    for k in range(count + 1):
        along = min((keys[0][0] - keys[-1][0]) * k / count, keys[0][0] - keys[-1][0] - 1.0e-9)
        i = 0
        while i < n - 2 and along > keys[0][0] - keys[i + 1][0]:
            i += 1
        t = (along - (keys[0][0] - keys[i][0])) / h[i]
        row = [keys[0][0] - along]
        for c in range(1, wide):
            a, b, p, q = keys[i][c], keys[i + 1][c], slopes[c - 1][i] * h[i], slopes[c - 1][i + 1] * h[i]
            row.append((2 * t ** 3 - 3 * t ** 2 + 1) * a + (t ** 3 - 2 * t ** 2 + t) * p + (3 * t ** 2 - 2 * t ** 3) * b + (t ** 3 - t ** 2) * q)
        out.append(row)
    return out


# ---- the fillet at the root of a low wing ----------------------------------------------------------------------------
def fillet(m, hull, G, wing_sections, rows, paint=("upper", "under")):
    """The concave fairing between her wing's root and her side, and the thin edge it runs out into behind her wing. Its
    rows, from in front to behind: (x, how far out its edge is, the height of that edge or None for on her wing's upper
    skin, the height it runs up to on her side, the height its underside meets her side or None)."""
    fine = m.fine
    steps = 7 if fine else 2
    if not fine and len(rows) > 10:
        rows = [r for k, r in enumerate(rows) if k % 2 == 0 or k == len(rows) - 1]
    m.use("plane")
    for hand in (1.0, -1.0):
        wing = G["Wing"](wing_sections, hand)
        above, below = [], []
        for x, y, z, up, low in rows:
            if z is None:
                c = min(max((wing.lead(y) - x) / (wing.lead(y) - wing.trail(y)), 0.0), 1.0)
                z = wing.at(y, c, True).z + 0.001
            e = Vector((x, hand * y, z))
            p, n = on_side(hull, x, up, hand)
            p = p - n * 0.003
            q, _ = on_side(hull, x, z + 0.02, hand)
            corner = Vector((x, q.y + (e.y - q.y) * 0.10, z + (up - z) * 0.10))
            above.append([port(p * (1.0 - t) ** 2 + corner * (2.0 * t * (1.0 - t)) + e * t ** 2) for t in [j / steps for j in range(steps + 1)]])
            if low is not None:
                b, _ = on_side(hull, x, low, hand)
                b = Vector((x, b.y - hand * 0.004, low))
                below.append([port(e + (b - e) * t) for t in (0.0, 0.5, 1.0)])
        m.sheet(above, paint[0], up=port(Vector((0.0, 0.6 * hand, 1.0))))
        if len(below) > 1:
            m.sheet(below, paint[1], up=Vector((0.0, 0.0, -1.0)))


# ---- a small windscreen with nothing behind it -----------------------------------------------------------------------
def screen(hull, foot, head, sills, back, skirt=2, bar=0.017, middle=3):
    """A piece of the fighters' `canopy`: a flat front pane from its foot on her deck (x, half its breadth) up to its
    head (x, half its breadth, height); a pane each side from its post back to the rear frame, their foot on her deck
    along `sills` (x, half breadth, height); `back` the rear frame (x, its shoulder (out, up), its top). A pilot in
    an open cockpit sits behind it."""
    fx, fy = foot
    hx, hy, hz = head
    zf = top_of(hull, fx, fy) - 0.008
    slope = (hz - zf) / (fx - hx)

    def low(x, y, sill):
        """The metal at the foot of the side pane: into her skin, up to the sill the glass begins at."""
        zb = min(sill - 0.03, top_of(hull, x, y + 0.004) - 0.006)
        return [(max(y - 0.02, 0.0), zb - 0.05), (y + 0.004, zb), (y, sill)]

    def flat(x, y, sill, post, z):
        return low(x, y, sill) + [(post, z)] + [(post * (middle - k) / middle, z) for k in range(1, middle + 1)]
    secs = [(fx, [(fy, zf)] * 4 + [(fy * (middle - k) / middle, zf) for k in range(1, middle + 1)])]
    for x, y, sill in sills:
        if x > hx + 1.0e-6:
            t = (fx - x) / (fx - hx)
            secs.append((x, flat(x, y, sill, fy + (hy - fy) * t, zf + slope * (fx - x))))
    y, sill = next((y, s) for x, y, s in sills if abs(x - hx) < 1.0e-6)
    secs.append((hx, flat(hx, y, sill, hy, hz)))
    bx, (sy, sz), top = back
    y, sill = next((y, s) for x, y, s in sills if abs(x - bx) < 1.0e-6)
    roof = []
    for k in range(1, middle + 1):
        a = math.radians(90.0 * k / middle)
        roof.append((0.0 if k == middle else sy * math.cos(a), sz + (top - sz) * math.sin(a)))
    secs.append((bx, low(bx, y, sill) + [(sy, sz)] + roof))
    n = len(secs)
    return {"sections": secs, "skirt": skirt, "hoops": [-1], "rails": [3, skirt], "bars": [(0, 3, 3 + middle), (n - 2, 3, 3 + middle)], "bar": bar}


def rim(m, f, hull, x0, x1, edge, r):
    """The padded edge of an open cockpit: a leather roll round it, `r` its radius, lying on the cut edge of her skin."""
    xs = [x for x in sorted(f.rings_x, reverse=True) if x1 - 1e-4 <= x <= x0 + 1e-4]
    if len(xs) < 2:
        xs = [x0, x1]
    arc = [edge + (180.0 - 2.0 * edge) * k / 10.0 for k in range(11)]
    way = [(x, edge) for x in xs] + [(x1, a) for a in arc[1:]] + [(x, 180.0 - edge) for x in reversed(xs[:-1])] + [(x0, a) for a in reversed(arc[1:-1])]
    pts = [port(hull.at(x, math.radians(a)) + hull.out(x, math.radians(a)) * 0.3 * r) for x, a in way]
    out = [port(hull.out(x, math.radians(a))) for x, a in way]
    n, sides = len(pts), 8 if m.fine else 4
    rings = []
    for i, p in enumerate(pts):
        along = (pts[(i + 1) % n] - p).normalized() + (p - pts[i - 1]).normalized()
        side = along.cross(out[i]).normalized()
        rings.append([p + (side * math.cos(TAU * k / sides) + out[i] * math.sin(TAU * k / sides)) * r for k in range(sides)])
    m.use("plane")
    m.skin(rings + [rings[0]], "leather")


# ---- small windows in her skin, glazed ------------------------------------------------------------------------------
def panes(m, f, hull, windows, paint, half=0.015):
    """Windows let into her sides, each side alike: the dark of her inside, a pane of glass over it and a frame round it.
    windows: (from, to along her, from, to in height, how round its front corners and its after ones are, metres)."""
    fine = m.fine
    n = 6 if fine else 1
    for x0, x1, z0, z1, r0, r1 in windows:
        m.use("tail" if 0.5 * (x0 + x1) < f.x_cut else "plane")
        ring = []
        for cx, cz, r, a0 in ((x0 - r0, z1 - r0, r0, 0.0), (x1 + r1, z1 - r1, r1, 90.0), (x1 + r1, z0 + r1, r1, 180.0), (x0 - r0, z0 + r0, r0, 270.0)):
            for k in range(n + 1):
                a = math.radians(a0 + 90.0 * k / n)
                ring.append((cx + r * math.cos(a), cz + r * math.sin(a)))
        if fine:                                           # (points along its straight sides too, or her round side would stand through them)
            full = []
            for a, b in zip(ring, ring[1:] + ring[:1]):
                k = max(1, int(math.ceil(math.hypot(b[0] - a[0], b[1] - a[1]) / 0.11)))
                full += [(a[0] + (b[0] - a[0]) * j / k, a[1] + (b[1] - a[1]) * j / k) for j in range(k)]
            ring = full
        c = (0.5 * (x0 + x1), 0.5 * (z0 + z1))
        for hand in (1.0, -1.0):
            def on(q, lift):
                p, way = on_side(hull, q[0], q[1], hand)
                return port(p + way * lift)
            way = port(on_side(hull, c[0], c[1], hand)[1])
            k = len(ring)
            for lift, what in ((0.003, "engine"), (0.007, "glass")):
                if not fine:                               # (seen from far off: one flat fan each)
                    m.add([on(q, lift) for q in ring] + [on(c, lift)], [(i, (i + 1) % k, k) for i in range(k)], what, True, lambda p, w=way: w)
                    continue
                verts = [on(q, lift) for q in ring] + [on((c[0] + (q[0] - c[0]) * 0.5, c[1] + (q[1] - c[1]) * 0.5), lift) for q in ring] + [on(c, lift)]
                faces = [(i, (i + 1) % k, k + (i + 1) % k, k + i) for i in range(k)] + [(k + i, k + (i + 1) % k, 2 * k) for i in range(k)]
                m.add(verts, faces, what, True, lambda p, w=way: w)
            if not fine:
                continue
            loop = ring + [ring[0], ring[1]]
            m.strip([on(q, 0.0) for q in loop], [port(on_side(hull, q[0], q[1], hand)[1]) for q in loop], half, paint, lift=0.008)
    m.use("plane")


# ---- seams and doors ---------------------------------------------------------------------------------------------------
def skin_tree(m, paints=("upper", "upper2", "under", "nose")):
    """Her skin as it is drawn, to lay things on by casting a ray at it."""
    from mathutils.bvhtree import BVHTree
    names = list(m.paints)
    return BVHTree.FromPolygons([tuple(v) for v in m.verts], [tuple(q) for q, pa in zip(m.faces, m.fpaint) if names[pa] in paints])


def seam(m, tree, points, way, half=0.0045, paint="line", part=None, lift=0.0015):
    """A joint scribed on her skin along a row of points (in a battle model's axes), found by looking along `way`."""
    way = Vector(way).normalized()
    pts, facing = [], []
    for p in points:
        hit = tree.ray_cast(Vector(p) - way * 1.2, way, 2.4)
        if hit[0] is None:
            continue
        pts.append(hit[0])
        facing.append(hit[1] if hit[1].dot(way) < 0.0 else -hit[1])
    if part:
        m.use(part)
    if len(pts) > 1:
        m.strip(pts, facing, half, paint, lift=lift)


def side_door(m, hull, x0, x1, low, high, hinge="line"):
    """The door in the side of an open cockpit that folds down for the pilot to climb in by: its three seams, and the two
    hinges along its foot. low, high: how far round her its foot and its top are, in degrees from her beam."""
    m.use("plane")
    for hand in (1.0, -1.0):
        def on(x, deg):
            a = math.radians(deg) if hand > 0.0 else math.pi - math.radians(deg)
            return port(hull.at(x, a)), port(hull.out(x, a))
        run = [(x0, high + (low - high) * k / 6.0) for k in range(7)] + [(x0 + (x1 - x0) * k / 8.0, low) for k in range(1, 9)] + \
              [(x1, low + (high - low) * k / 6.0) for k in range(1, 7)]
        got = [on(*q) for q in run]
        m.strip([p for p, n in got], [n for p, n in got], 0.0045, "line", lift=0.0025)
        for share in (0.2, 0.8):
            x = x0 + (x1 - x0) * share
            (a, n), (b, _) = on(x + 0.035, low), on(x - 0.035, low)
            m.rod(a + n * 0.002, b + n * 0.002, 0.007, "steel", sides=6)


def flat_wheel(m, f, G, s, x, y, r, tyre=0.075):
    """A main wheel drawn up flat into the underside of her wing with no door over it, the dark of its well round it: its
    middle x along her and y out, its radius, how broad its tyre is."""
    fine = m.fine
    n = 32 if fine else 8
    for hand in (1.0, -1.0):
        wing = G["Wing"](s["wing"], hand)
        c = (wing.lead(y) - x) / (wing.lead(y) - wing.trail(y))
        mid = port(wing.at(y, c, False))
        side = port(wing.at(y + 0.3, c, False)) - port(wing.at(y - 0.3, c, False))
        fore = port(wing.at(y, c - 0.08, False)) - port(wing.at(y, c + 0.08, False))
        down = fore.cross(side).normalized()
        if down.z > 0.0:
            down = -down
        m.use(("wing.port" if hand < 0.0 else "wing.starboard") if y > f.y_cut else "plane")
        on = []
        for a in _around(n):
            px, py = x + 1.09 * r * math.cos(a), y + 1.09 * r * math.sin(a)
            u = min(max((wing.lead(py) - px) / (wing.lead(py) - wing.trail(py)), 0.0), 1.0)
            on.append(port(wing.at(py, u, False)) + down * 0.004)
        m.add(on + [mid + down * 0.004], [(k, (k + 1) % n, n) for k in range(n)], "engine", True, lambda p, d=down: d)
        w = 0.30 * tyre
        turned = [(-0.02, r), (0.35 * w, r * 0.985), (0.8 * w, r * 0.94), (w, r * 0.86), (0.9 * w, r * 0.74), (0.55 * w, r * 0.63)]
        if not fine:                                       # (seen from far off: the tyre's round and its flat face)
            m.lathe(mid + down * 0.004, down, [(-0.02, r), (w, r * 0.86), (0.6 * w, r * 0.004)], "tyre", sides=n, caps=(False, False))
            continue
        m.lathe(mid + down * 0.004, down, turned, "tyre", sides=n, caps=(False, False))
        m.lathe(mid + down * 0.004, down, [(0.45 * w, r * 0.64), (0.62 * w, r * 0.58), (0.30 * w, r * 0.50), (0.24 * w, r * 0.20), (0.9 * w, r * 0.17), (0.95 * w, 0.004)], "steel",
                sides=n, caps=(False, False))
    m.use("plane")
