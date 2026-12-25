"""What stands outside a small country's fighter: her struts, her fixed legs and the spats on her wheels, a second wing
over the first, and the framed glass over her pilot. (The sculptor, game/build_plane.py, knows one wing and a body with
round stations; a braced machine of the thirties has more on her than that.)

Everything here is laid on a finished model (rigid.Model: x ahead, y to PORT, z up, metres) from a machine's own
finish(m, fine), which planes.land takes from her module, and hangs on the part it breaks away with: a wing's struts go
with the wing, the legs stay with the fuselage. Her coat is laid point by point where a skin is large enough to carry a
patch of camouflage (coated), and as one flat colour, the upper coat above and the under coat beneath, on a strut.
"""
import math

from mathutils import Vector

from fighters import SKIRT
from fitout import body_top

X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))


# ---- struts and legs -------------------------------------------------------------------------------------------------
def drop(c):
    """Half the thickness of a streamlined tube at a share of its chord from its nose: 1 at its thickest, a third back."""
    c = min(max(c, 0.0), 1.0)
    return 2.598 * math.sqrt(c) * (1.0 - c)


def strut_ring(at, way, ahead, chord, thick, n):
    """One section of a streamlined strut: `at` its middle, `way` along it, `ahead` the way its nose points."""
    way = Vector(way).normalized()
    ahead = (Vector(ahead) - way * Vector(ahead).dot(way)).normalized()
    side = way.cross(ahead)
    half = n // 2
    cs = [0.5 * (1.0 - math.cos(math.pi * k / half)) for k in range(half + 1)]
    ring = [Vector(at) + ahead * chord * (0.4 - c) + side * (0.5 * thick * drop(c)) for c in cs]
    ring += [Vector(at) + ahead * chord * (0.4 - c) - side * (0.5 * thick * drop(c)) for c in reversed(cs[1:-1])]
    return ring


def strut(m, part, a, b, chord, thick, paint="upper", ahead=X, flare=(0.0, 0.0), flare_long=0.12, sides=12, steps=1, swell=0.0):
    """A streamlined strut from a to b (its ends run into what they stand on). `flare`: how much broader and thicker, as a
    share, its fairing makes it at each end, over the last `flare_long` metres; `swell` thickens its middle."""
    a, b = Vector(a), Vector(b)
    way, long = (b - a).normalized(), (b - a).length
    n = sides if m.fine else 6
    ts = {0.0, 1.0}
    for end, f in ((0.0, flare[0]), (1.0, flare[1])):
        if f and m.fine:
            for k in (0.35, 0.7, 1.0):
                ts.add(abs(end - k * flare_long / long))
    for k in range(1, (steps if m.fine else steps - 1) + 1):
        ts.add(k / (steps + 1.0))
    rings = []
    for t in sorted(ts):
        near = [0.0, 0.0] if not m.fine else [max(0.0, 1.0 - t * long / flare_long), max(0.0, 1.0 - (1.0 - t) * long / flare_long)]
        g = 1.0 + flare[0] * near[0] ** 2 + flare[1] * near[1] ** 2 + swell * math.sin(math.pi * t)
        rings.append(strut_ring(a + (b - a) * t, way, ahead, chord * g, thick * g, n))
    m.use(part)

    def two(mid, nrm):
        return "under" if nrm.z < -0.3 else "upper"
    m.skin(rings, two if paint == "coat" else paint, (True, True))


def both(v, hand):
    return Vector((v[0], v[1] * hand, v[2]))


# ---- a skin that wears her camouflage --------------------------------------------------------------------------------
def coated(m, part, rings, coat, caps=(False, False), under=None):
    """A closed skin over rings of points in her coat, laid point by point as the sculptor lays it on her own skins: `coat` is
    her coat_of (a paint of a point and its facing, with .blend), called in the game's axes (y to starboard)."""
    n = len(rings[0])
    pts = [Vector(p) for r in rings for p in r]
    faces = [(r * n + k, r * n + (k + 1) % n, (r + 1) * n + (k + 1) % n, (r + 1) * n + k) for r in range(len(rings) - 1) for k in range(n)]
    for end, on in ((0, caps[0]), (len(rings) - 1, caps[1])):
        if on:
            mid = len(pts)
            pts.append(sum((Vector(p) for p in rings[end]), Vector()) / n)
            faces += [(end * n + k, end * n + (k + 1) % n, mid) for k in range(n)]
    mids = [sum((Vector(p) for p in r), Vector()) / n for r in rings]

    def out_of(q):
        best, way = 1e18, Z
        for a, b in zip(mids, mids[1:]):
            ab = b - a
            t = min(max((q - a).dot(ab) / max(ab.length_squared, 1e-12), 0.0), 1.0)
            d = q - (a + ab * t)
            if d.length < best:
                best, way = d.length, d
        return way
    # (every face the same way out as its neighbours: the way most of them say)
    vote = 0.0
    areas = []
    for f in faces:
        c = sum((pts[i] for i in f), Vector()) / len(f)
        nrm = (pts[f[1]] - pts[f[0]]).cross(pts[f[2]] - pts[f[0]])
        if len(f) > 3:
            nrm = nrm + (pts[f[2]] - pts[f[0]]).cross(pts[f[3]] - pts[f[0]])
        areas.append(nrm)
        vote += nrm.dot(out_of(c)) if len(f) > 3 else 0.0
    good, kept = [], []
    for k, (f, nrm) in enumerate(zip(faces, areas)):
        if nrm.length < 1e-12:
            continue
        turn = vote < 0.0
        if len(f) == 3 and k >= (len(rings) - 1) * n:
            c = sum((pts[i] for i in f), Vector()) / 3.0
            end = 0 if k < (len(rings) - 1) * n + (n if caps[0] else 0) and caps[0] else len(rings) - 1
            way = mids[0] - mids[1] if end == 0 else mids[-1] - mids[-2]
            turn = nrm.dot(way) < 0.0
        if turn:
            f, nrm = tuple(reversed(f)), -nrm
        good.append(f)
        kept.append(nrm)
    facing = [Vector() for _ in pts]
    for f, nrm in zip(good, kept):
        for i in f:
            facing[i] += nrm
    names, blends = [], []
    for p, nrm in zip(pts, facing):
        nrm = nrm.normalized() if nrm.length > 1e-12 else Z
        g, gn = Vector((p.x, -p.y, p.z)), Vector((nrm.x, -nrm.y, nrm.z))
        name = (under or coat)(g, gn)
        blend = 0.0
        if name in ("upper", "upper2") and getattr(coat, "blend", None):
            name, blend = "upper", coat.blend(g)
        names.append(name)
        blends.append(blend)
    return m.raw(pts, good, ["upper"] * len(good), part, coat=names, blend=blends, by_point=[True] * len(good))


# ---- her airscrew's blades --------------------------------------------------------------------------------------------
# (how far along the blade, half its breadth and half its thickness there as shares of the airscrew's radius, its twist)
BLADE = [(0.085, 0.034, 0.034, 66.0), (0.14, 0.037, 0.033, 64.0), (0.20, 0.052, 0.029, 59.0), (0.28, 0.068, 0.025, 53.0), (0.40, 0.077, 0.020, 45.0),
         (0.52, 0.078, 0.016, 38.0), (0.64, 0.074, 0.013, 32.0), (0.75, 0.066, 0.010, 27.5), (0.85, 0.056, 0.008, 24.0), (0.92, 0.045, 0.006, 22.0),
         (0.965, 0.033, 0.005, 21.0), (0.99, 0.018, 0.004, 20.0), (1.0, 0.004, 0.002, 20.0)]


def blades(G, rows, fine):
    """The sculptor's own blade (game/build_plane.py: blade) from rows of numbers: a round shank at the hub, broadest at
    its middle, a rounded tip, its nose round and its back edge thin (`blade_rows` in her numbers: True for BLADE)."""
    import bmesh
    rows = BLADE if rows is True else rows
    if not fine:
        rows = [rows[i] for i in (0, 3, 6, 9)] + [rows[-1]]
    n = 12 if fine else 6

    def blade(parts, hub, radius, angle, axis_x=1.0):
        bm = bmesh.new()
        along = Vector((0.0, math.sin(angle), math.cos(angle)))
        across = Vector((axis_x, 0.0, 0.0)).cross(along)
        rings = []
        for share, chord, thick, twist in rows:
            t = math.radians(twist)
            flat = across * math.cos(t) + Vector((axis_x, 0.0, 0.0)) * math.sin(t)
            up = flat.cross(along)
            mid = Vector(hub) + along * radius * share
            ring = []
            for k in range(n):
                a = 2.0 * math.pi * k / n
                # (round at the shank, where it is as thick as it is broad; toward the tip its back edge thins away)
                thin = 1.0 if chord <= thick * 1.2 else 1.0 - 0.45 * max(-math.cos(a), 0.0)
                ring.append(mid + flat * (math.cos(a) * chord * radius) + up * (math.sin(a) * thick * radius * thin))
            rings.append([bm.verts.new(p) for p in ring])
        for a, b in zip(rings, rings[1:]):
            for k in range(n):
                bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]))
        bm.faces.new(rings[0])
        bm.faces.new(rings[-1])
        return parts.add("blade", bm, "blade")
    return blade


# ---- a second wing -----------------------------------------------------------------------------------------------------
def chords_of(fine):
    n = 9 if fine else 4
    return [0.5 * (1.0 - math.cos(math.pi * k / n)) for k in range(n + 1)]


def scribed(m, W, pts, half, paint, upper):
    """A line on a flying surface along a row of (how far out, share of the chord), on its upper face or its lower (the part
    in use; the surface in the game's axes, y to starboard)."""
    on = [(W.at(u, c, upper), W.out(u, c, upper)) for u, c in pts]
    m.strip([Vector((q.x, -q.y, q.z)) for q, _ in on], [Vector((o.x, -o.y, o.z)) for _, o in on], half, paint, lift=0.0015)


def ribbed(m, W, ribs, back, faces=(True, False), steps=6):
    """The faint line of each rib under a surface's cloth, from its nose to `back` of its chord, above and beneath."""
    for upper in faces:
        for u in ribs:
            scribed(m, W, [(u, 0.02 + (back - 0.02) * k / steps) for k in range(steps + 1)], 0.0028, "seam" if upper else "seam_under", upper)


def second_wing(m, G, rows, sets, coat, root, step=0.24, hinge=None, ribs=(), far=None):
    """A biplane's other wing, on both sides: `rows` and `sets` are sections and their setting as her first wing has them
    (NUMBERS' `wing` and `wing_set`), from `root` out to its tip; each side hangs on the wing it breaks away with. Her
    coat is laid on it point by point. `hinge` (from, to, share of the chord) scribes an aileron, `ribs` a faint line over
    each rib, above and beneath. Returns the two surfaces, port first (the game's axes: y to starboard)."""
    import planes
    Set = planes.set_wing(G["battle_wing_base"], {"wing": rows, "wing_set": sets}, G["curve"])
    chords = chords_of(m.fine)
    out = []
    for hand, part in ((-1.0, "wing.port"), (1.0, "wing.starboard")):
        W = Set(rows, hand)
        us = [root] + [u for u in W.us(step if m.fine else 1.6) if u > root + 0.05]
        if far and not m.fine:                             # (`far`: how far out the plain model's sections stand)
            us = list(far)
        elif not m.fine:
            us = [u for k, u in enumerate(us) if k in (0, len(us) - 1) or u - us[k - 1] > 0.12 or k % 2]
        rings = [[Vector((q.x, -q.y, q.z)) for q in W.ring(u, chords)] for u in us]
        coated(m, part, rings, coat, (True, True))
        m.use(part)
        if m.fine:
            for upper in (True, False):
                if hinge:
                    u0, u1, c = hinge
                    scribed(m, W, [(u0 + (u1 - u0) * k / 14.0, c) for k in range(15)], 0.006, "line", upper)
                    for u in (u0, u1):
                        scribed(m, W, [(u, c + (0.985 - c) * k / 3.0) for k in range(4)], 0.005, "line", upper)
            ribbed(m, W, ribs, 0.97)
        out.append(W)
    return out


def tube(m, part, path, r, paint, sides=10, mouth=None):
    """A bent pipe of round section along a row of points (each a place, or a place and its own radius)."""
    pts = [Vector(p[:3]) for p in path]
    rs = [p[3] if len(p) > 3 else r for p in path]
    n = sides if m.fine else 6
    if not m.fine and len(pts) > 4:
        keep = [0] + list(range(2, len(pts) - 1, 2)) + [len(pts) - 1]
        pts, rs = [pts[k] for k in keep], [rs[k] for k in keep]
    rings, side = [], None
    for k, p in enumerate(pts):
        way = (pts[min(k + 1, len(pts) - 1)] - pts[max(k - 1, 0)]).normalized()
        side = way.cross(Z if abs(way.z) < 0.9 else X) if side is None else side - way * side.dot(way)
        side.normalize()
        up = side.cross(way)
        rings.append([p + (side * math.cos(2 * math.pi * j / n) + up * math.sin(2 * math.pi * j / n)) * rs[k] for j in range(n)])
    m.use(part)
    m.skin(rings, paint, (True, True))
    if mouth:
        way = (pts[-1] - pts[-2]).normalized()
        m.disc(pts[-1] + way * 0.003, way, rs[-1] * 0.8, mouth, n)


def on_side(hull, x, z, hand, proud=0.0):
    """The place on her side at this height, and the way it faces (the model's axes: y to port, hand +1 her port side)."""
    lo, hi = -math.pi / 2.0, math.pi / 2.0
    for _ in range(36):
        mid = 0.5 * (lo + hi)
        if hull.at(x, mid).z < z:
            lo = mid
        else:
            hi = mid
    p, n = hull.at(x, 0.5 * (lo + hi)), hull.out(x, 0.5 * (lo + hi))
    p = p + n * proud
    return Vector((p.x, p.y * hand, p.z)), Vector((n.x, n.y * hand, n.z))


# ---- wheels in spats --------------------------------------------------------------------------------------------------
def wheel(m, part, at, r, wide, hub=0.55, sides=36, far=(10, 8)):
    """A main wheel: a tyre round in section, a metal hub with its cap each side (`far`: the sides of both in the plain model)."""
    at = Vector(at)
    m.use(part)
    k = 6 if m.fine else 2
    rt = 0.5 * wide                                         # (the tyre: half a circle at its tread, flat walls down to the hub)
    prof = [(-0.36 * wide, hub * r)] + [(-rt * math.cos(math.pi * j / k) * (1.0 if j else 0.98), r - rt * 0.9 + rt * 0.9 * math.sin(math.pi * j / k)) for j in range(k + 1)] + [(0.36 * wide, hub * r)]
    m.lathe(at, Y, prof, "tyre", sides if m.fine else far[0], (False, False))
    for way in (1.0, -1.0):
        cap = [(0.36 * wide, hub * r), (0.30 * wide, 0.42 * r), (0.36 * wide, 0.2 * r), (0.40 * wide, 0.12 * r), (0.42 * wide, 0.02 * r)]
        m.lathe(at, Y * way, cap if m.fine else [cap[0], cap[2]], "steel", 24 if m.fine else far[1], (False, True))


def smoothed(rows, n):
    """A list of number rows drawn smooth: `n` rows, evenly spread along the given ones, on a curve through all of them."""
    out = []
    last = len(rows) - 1
    for j in range(n):
        t = last * j / (n - 1.0)
        i = min(int(t), last - 1)
        u = t - i
        p0, p1, p2, p3 = rows[max(i - 1, 0)], rows[i], rows[i + 1], rows[min(i + 2, last)]
        out.append(tuple(0.5 * (2 * q1 + (q2 - q0) * u + (2 * q0 - 5 * q1 + 4 * q2 - q3) * u * u + (3 * q1 - q0 - 3 * q2 + q3) * u ** 3)
                         for q0, q1, q2, q3 in zip(p0, p1, p2, p3)))
    return out


def spat(m, part, stations, y, coat, power=2.6, around=22, open_at=None, along=18):
    """A teardrop spat round a wheel: stations (x, the height of its top, of its bottom, half its width), `y` out from her
    middle line. Its underside is flat and open for the wheel; the dark of it is painted where the wheel comes through
    (`open_at`: (from x, to x, half width)), a slot with round ends that lies on its underside."""
    n = around if m.fine else 8
    rings = []
    # (from a distance every other station draws her as well)
    rows = smoothed(stations, along) if m.fine else [stations[0]] + list(stations[2:-1:2]) + [stations[-1]]
    for x, hi, lo, w in rows:
        zc, h, w = 0.5 * (hi + lo), 0.5 * (hi - lo), max(w, 0.004)
        ring = []
        for k in range(n):
            a = 2.0 * math.pi * (k + 0.5) / n
            c, s = math.cos(a), math.sin(a)
            p = 2.0 / (power if s < 0.0 else 2.1)            # (round over the top, nearly square at its open foot)
            ring.append(Vector((x, y + math.copysign(abs(c) ** p, c) * w, zc + math.copysign(abs(s) ** p, s) * h)))
        rings.append(ring)
    coated(m, part, rings, coat, (True, True))
    if open_at:
        x0, x1, half = open_at[:3]
        fine = sorted(smoothed(stations, 60), key=lambda r: r[0])

        def foot(x, dy):
            """How low its underside is here."""
            (xa, ha, la, wa), (xb, hb, lb, wb) = next(((a, b) for a, b in zip(fine, fine[1:]) if a[0] <= x <= b[0]), (fine[0], fine[1]))
            t = (x - xa) / max(xb - xa, 1e-9)
            hi, lo, w = ha + (hb - ha) * t, la + (lb - la) * t, wa + (wb - wa) * t
            return 0.5 * (hi + lo) - 0.5 * (hi - lo) * (1.0 - min(abs(dy) / w, 1.0) ** power) ** (1.0 / power)
        nx, ny = (12, 5) if m.fine else (4, 1)
        pts, faces = [], []
        for i in range(nx + 1):
            t = -math.cos(math.pi * i / nx)
            x = 0.5 * (x0 + x1) + 0.5 * (x0 - x1) * t
            wide = half * (1.0 - abs(t) ** 4) ** 0.5
            for j in range(ny + 1):
                dy = wide * (2.0 * j / ny - 1.0)
                pts.append(Vector((x, y + dy, foot(x, dy) - (0.004 if m.fine else 0.008))))
        for i in range(nx):
            for j in range(ny):
                q = i * (ny + 1) + j
                faces.append((q, q + 1, q + ny + 2, q + ny + 1))
        m.use(part)
        m.add(pts, faces, "engine", False, lambda q: -Z)


# ---- her glass ---------------------------------------------------------------------------------------------------------
def top_of(hull, x, y=0.0):
    """How high her skin stands at x, y off her middle line (drawn in toward her spine or not: fitout.hull_body)."""
    return hull.top_at(x, y) if hasattr(hull, "top_at") else body_top(hull, x, y)


def section(hull, x, sill, ys, shoulder, top, roof=3, band=0.05):
    """Half a section of a framed canopy: its metal rail from her side up to the sill where the glass begins, `ys` out (the
    first SKIRT points: the rail stands on her skin wherever that is lower); a flat side pane leaning in from the sill
    to its shoulder, (out, up); and its roof, rounded over from the shoulder to her middle line at `top` in `roof` flat
    panes. (The D.520's own, france_d520._section, for any machine.)"""
    yb = ys + 0.004
    zb = min(sill - band, top_of(hull, x, yb) - 0.006)
    pts = [(max(yb - 0.03, 0.0), zb - 0.06), (yb, zb), (ys, sill), shoulder]
    y1, z1 = shoulder
    for k in range(1, roof + 1):
        a = math.radians(90.0 * k / roof)
        pts.append((0.0 if k == roof else y1 * math.cos(a), z1 + (top - z1) * math.sin(a)))
    return pts


def windscreen(hull, foot, head, sills, back, bar=0.02, post=0.0):
    """A windscreen of flat panes: its front pane from its straight foot on her deck (x, half its width, height) up to its
    head (x, half its width, height); a quarter pane each side from the post back to the rear frame, whose foot runs
    along `sills` (x, half width, height: at the middle of the front pane, at its head, at the rear frame) and whose top
    runs back from the head to the rear frame's shoulder. `back`: (x, (shoulder out, up), top)."""
    fx, fy, fz = foot
    sx, sy, sz = head
    (mx, my, mz), (hx, hy, hz), (bx, by, bz) = sills
    t = (fx - mx) / (fx - sx)
    zm, ym = fz + (sz - fz) * t, fy + (sy - fy) * t
    zf = top_of(hull, fx, fy) - 0.01
    first = [(fy, zf)] * 4 + [(fy * 2.0 / 3.0, zf), (fy / 3.0, zf), (0.0, zf)]
    mid = section(hull, mx, mz, my, (ym, zm), zm)[:4] + [(ym * 2.0 / 3.0, zm), (ym / 3.0, zm), (0.0, zm)]
    spring = section(hull, sx, hz, hy, (sy, sz), sz)[:4] + [(sy * 2.0 / 3.0, sz), (sy / 3.0, sz), (0.0, sz)]
    rear = section(hull, bx, bz, by, back[1], back[2])
    return {"sections": [(fx, first), (mx, mid), (sx, spring), (bx, rear)], "skirt": SKIRT, "hoops": [-1],
            "rails": [3, SKIRT], "bars": [(0, 3, 6), (2, 3, 6)], "bar": bar}


def hood(hull, frames, bar=0.019, tuck=None, hoops=None, rails=(SKIRT, 3), roof=3):
    """A hood of flat panes between frames: (x, the height of its sill, how far out the glass is there, the frame at its
    shoulder (out, up), its top); `tuck`, one more such row, runs its glass on down into the deck behind it."""
    rows = [(x, section(hull, x, sl, ys, sh, top, roof)) for x, sl, ys, sh, top in list(frames) + ([tuck] if tuck else [])]
    return {"sections": rows, "skirt": SKIRT, "hoops": list(range(len(frames))) if hoops is None else hoops, "rails": list(rails), "bar": bar,
            "bare": (len(rows) - 1,) if tuck else ()}
