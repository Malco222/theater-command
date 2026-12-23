"""The sub hunters (release 2): corvettes, frigates, escort destroyers and escort ships that fought the submarine war.

Built with ships.py's and shipyard.py's own pieces, as merchants.py builds the convoy's ships; brought into
ships.BUILDERS at the end of ships.py. Every shape is our own (no names, art or models from any other game), drawn
from the real classes' proportions and fittings; markings are each navy's plain period ones.
"""

import math
import random

from mathutils import Matrix, Vector, noise

from rigid import PORT, STBD, X, Y, Z, Model, lerp, smooth
from shipyard import Hull, Yard, livery

BUILDERS = {}


def _pieces():
    """ships.py's and merchants.py's own pieces (ships.py brings this file in at its foot, so they are fetched when
    they are wanted, as merchants.py fetches ships)."""
    import merchants
    import ships
    return ships, merchants


def _dark(hx, k):
    return "".join("%02X" % int(min(255, int(hx[i:i + 2], 16) * k)) for i in (0, 2, 4))


def _key(v):
    return (round(v.x, 3), round(v.y, 3), round(v.z, 3))


def plate(m, pts, thick, paint, smooth=False):
    """A thin flat plate: a flat polygon (its points going round, convex) given a thickness about its own plane."""
    pts = [Vector(p) for p in pts]
    n = len(pts)
    c = sum(pts, Vector()) / n
    nrm = Vector()
    for i in range(n):
        nrm += (pts[i] - c).cross(pts[(i + 1) % n] - c)
    if nrm.length < 1e-9:
        return
    nrm.normalize()
    a = [p + nrm * thick * 0.5 for p in pts]
    b = [p - nrm * thick * 0.5 for p in pts]
    m.add(a, [tuple(range(n))], paint, smooth, lambda q: nrm)
    m.add(b, [tuple(range(n))], paint, smooth, lambda q: -nrm)
    m.add(a + b, [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)], paint, False, lambda q: q - c)


def eased_box(m, c, along, up, size, paint, r=0.03, bevel=0.02, corner=3):
    """A box with its long edges rounded (`r`) and its ends bevelled (`bevel`): a gun's casing, a feed box. `along`
    and `up` are its length's and its height's ways; `size` its length, breadth and height."""
    along, up = Vector(along).normalized(), Vector(up).normalized()
    across = up.cross(along).normalized()
    up = along.cross(across).normalized()
    L_, B_, H_ = size

    def section(inset):
        hb, hh = B_ * 0.5 - inset, H_ * 0.5 - inset
        rr = max(0.002, min(r, hb - 0.001, hh - 0.001))
        pts = []
        for cy, cz, a0 in ((hb - rr, hh - rr, 0.0), (-(hb - rr), hh - rr, 90.0), (-(hb - rr), -(hh - rr), 180.0), (hb - rr, -(hh - rr), 270.0)):
            for k in range(corner + 1):
                t = math.radians(a0 + 90.0 * k / corner)
                pts.append((cy + math.cos(t) * rr, cz + math.sin(t) * rr))
        return pts
    c = Vector(c)
    rings = []
    for d, inset in ((-L_ * 0.5, bevel), (-L_ * 0.5 + bevel, 0.0), (L_ * 0.5 - bevel, 0.0), (L_ * 0.5, bevel)):
        rings.append([c + along * d + across * y_ + up * z_ for y_, z_ in section(inset)])
    m.skin(rings, paint, (True, True), smooth=True)


def charge(m, c, axis, paint="charge", sides=10):
    """A depth charge: a drum 0.45 m across and 0.7 long, with a rim at each end."""
    axis = Vector(axis).normalized()
    m.lathe(Vector(c) - axis * 0.35, axis, [(0.0, 0.19), (0.035, 0.225), (0.665, 0.225), (0.7, 0.19)], paint, sides)


def stockless_anchor(m, top, n, down, along, fine, paint="anchor"):
    """A stockless anchor housed in a hawse hole whose lip is at `top` on a side facing `n`: its shank runs up into the
    pipe, so that only a little of it shows; close under the lip a rounded crown, and from it two flat arms turned up
    either side of the shank, each widening into a palm and ending in a point, all lying against the plating (`down`
    and `along` lie in it)."""
    crown = top + down * 0.42 + n * 0.08
    if not fine:
        m.box((top + crown) * 0.5, (0.6, 0.16, 0.55), paint, yaw=math.degrees(math.atan2(n.y, n.x)) + 90.0)
        return
    def bar(stations):
        """A bar of oblong section through (middle, half width along the plating, half thickness off it, the way along it)."""
        rings = []
        for c, w, t, way in stations:
            across = n.cross(way).normalized()
            rings.append([c + across * w + n * t, c - across * w + n * t, c - across * w - n * t, c + across * w - n * t])
        m.skin(rings, paint, (True, True), smooth=False)
    shank_dir = (crown - top).normalized()
    bar([(top - shank_dir * 0.12, 0.08, 0.06, shank_dir), (crown - shank_dir * 0.12, 0.095, 0.075, shank_dir)])
    m.lathe(crown - along * 0.24, along, [(0.0, 0.05), (0.04, 0.11), (0.1, 0.14), (0.38, 0.14), (0.44, 0.11), (0.48, 0.05)], paint, 16)    # the crown
    for s in (-1, 1):                                        # the arms, their palms and points
        way = (-down * math.cos(math.radians(48.0)) + along * s * math.sin(math.radians(48.0))).normalized()
        root = crown + along * s * 0.14
        bar([(root, 0.1, 0.09, way), (root + way * 0.3, 0.12, 0.06, way), (root + way * 0.42, 0.17, 0.05, way), (root + way * 0.6, 0.15, 0.04, way),
             (root + way * 0.72, 0.03, 0.025, way)])
    from ships import hoop
    hoop(m, top + down * 0.02 + n * 0.05, along, 0.085, 0.022, paint, sides=12)                          # the shackle at the lip


def bitts(yard, x, y, z, k=0.7, paint="gear"):
    """A pair of bollards on a deck plate: round, dark grey, each with its cap."""
    m = yard.on(x)
    sides = 20 if m.fine else 6
    if m.fine:
        m.box((x, y, z + 0.02), (1.25 * k + 0.3, 0.5 * k + 0.1, 0.05), paint)
    for d in (-0.5 * k, 0.5 * k):
        m.lathe((x + d, y, z), Z, [(0.0, 0.2 * k), (0.6 * k, 0.2 * k), (0.62 * k, 0.27 * k), (0.72 * k, 0.27 * k), (0.74 * k, 0.2 * k)], paint, sides)


def mushroom(yard, x, y, z, r=0.3, high=0.9, paint="upper"):
    """A mushroom ventilator: a round trunk and its domed cap, the cap's rim standing off it."""
    m = yard.on(x)
    sides = 20 if m.fine else 6
    m.lathe((x, y, z), Z, [(0.0, r * 0.72), (0.05, r * 0.62), (high * 0.68, r * 0.6)], paint, sides, caps=(False, True))
    m.lathe((x, y, z + high * 0.62), Z, [(0.0, r * 0.6), (0.02, r * 1.02), (0.08, r * 1.04), (0.14, r * 0.95), (0.24, r * 0.72), (0.3, r * 0.3), (0.32, 0.0)], paint, sides, caps=(False, False))


def cowl_vent(yard, x, y, z, high=2.2, r=0.45, facing=0.0, paint="upper"):
    """A cowl ventilator: a round trunk, its elbow, and its bell turned to the wind, with a rolled rim round the dark
    mouth so that the bell reads as a bell."""
    m = yard.on(x)
    sides = 20 if m.fine else 6
    a = math.radians(facing)
    f = Vector((math.cos(a), math.sin(a), 0.0))
    m.lathe((x, y, z), Z, [(0.0, r * 0.75), (0.06, r * 0.62), (high - r * 0.9, r * 0.62)], paint, sides, caps=(False, False))
    el = Vector((x, y, z + high - r * 0.9))
    m.ball(el, r * 0.64, paint, sides, 8)
    m.lathe(el, f, [(r * 0.1, r * 0.62), (r * 0.55, r * 0.82), (r * 0.9, r * 1.08), (r * 1.0, r * 1.16)], paint, sides, caps=(False, False))
    if m.fine:
        from ships import hoop
        hoop(m, el + f * r * 1.0, f, r * 1.16, 0.04, paint, sides=sides)                  # its rolled rim
        m.lathe(el + f * r * 0.98, -f, [(0.0, r * 1.12), (r * 0.55, r * 0.7), (r * 0.6, 0.0)], "black", sides, caps=(False, False))    # the dark throat
    else:
        m.disc(el + f * r * 0.98, f, r * 1.14, "black", sides)


def wall_scuttle(m, at, n, paint, r=0.15):
    """A scuttle in a deckhouse's wall: its glass in a rim proud of the wall."""
    at, n = Vector(at), Vector(n).normalized()
    if not m.fine:
        m.disc(at + n * 0.02, n, r, "glass", 6)
        return
    m.lathe(at - n * 0.01, n, [(0.0, r + 0.06), (0.035, r + 0.06), (0.05, r + 0.02)], paint, 16, caps=(False, True))
    m.disc(at + n * 0.052, n, r, "glass", 16)


def carley(m, mid, facing, long=2.2, wide=1.05, paint="float", wall_paint="upper", rt=0.11, gap=0.13, paddles=None, straps=2):
    """A Carley float lashed upright against a bulkhead: a ring of round tube on a rounded-oblong plan, smooth, with
    its slatted floor inside it and the grab line hanging in loops round its outside. It sits in two chocks on
    brackets off the bulkhead (in `wall_paint`) and is held to it by two straps over its top. `rt`: the tube's
    radius; `gap`: how far its middle stands off the bulkhead; `paddles`: a paint for the two paddles lashed across
    its floor (none if not given); `straps`: how many straps (two over its top, a third round its bottom leg)."""
    if not m.fine:
        return
    mid, f = Vector(mid), Vector(facing).normalized()
    side = f.cross(Z).normalized()
    a_, b_ = long * 0.5 - rt, wide * 0.5 - rt
    rc = b_ * 0.85                                             # (its ends are rounded this much)
    ax_, bx_ = a_ - rc, b_ - rc                                # (where the middles of its four rounded corners are)
    # the tube's middle line: a quarter round at each corner in eight steps, and between them its straight legs
    # (along its top and bottom, and the short ones up its ends) in steps of about 0.2 m; each corner's leg runs
    # on from its round's end the way the next corner lies, so the line goes once round without a spike
    flat = []
    for cx, cy, a0, legx, legy in ((ax_, bx_, 0.0, -1.0, 0.0), (-ax_, bx_, 90.0, 0.0, -1.0), (-ax_, -bx_, 180.0, 1.0, 0.0), (ax_, -bx_, 270.0, 0.0, 1.0)):
        for k in range(8):
            t = math.radians(a0 + 90.0 * k / 8)
            flat.append(((cx + math.cos(t) * rc, cy + math.sin(t) * rc), (math.cos(t), math.sin(t))))
        t = math.radians(a0 + 90.0)
        start = (cx + math.cos(t) * rc, cy + math.sin(t) * rc)
        leg = 2 * (ax_ if legx else bx_)
        nl = max(1, int(round(leg / 0.2)))
        for k in range(nl):
            flat.append(((start[0] + legx * leg * k / nl, start[1] + legy * leg * k / nl), (math.cos(t), math.sin(t))))
    path = [mid + side * q[0] + Z * q[1] for q, _ in flat]
    outs = [(side * o[0] + Z * o[1]).normalized() for _, o in flat]
    n_, k_ = len(path), 12
    verts, faces = [], []
    for p, o in zip(path, outs):
        verts += [p + (o * math.cos(2 * math.pi * j / k_) + f * math.sin(2 * math.pi * j / k_)) * rt for j in range(k_)]
    for i in range(n_):
        for j in range(k_):
            i1, j1 = (i + 1) % n_, (j + 1) % k_
            faces.append((i * k_ + j, i * k_ + j1, i1 * k_ + j1, i1 * k_ + j))

    def out(q):
        c = min(path, key=lambda p: (p - q).length_squared)
        return q - c
    m.add(verts, faces, paint, True, out)
    yaw = math.degrees(math.atan2(side.y, side.x))
    # the floor: slats along the inside, set back toward the bulkhead, on two bearers
    for k in range(-2, 3):
        m.box(mid + Z * (k * (b_ - 0.04) * 0.36) - f * 0.06, (2 * a_ - 0.05, 0.04, 0.07), paint, yaw=yaw)
    for s in (-1, 1):
        m.box(mid + side * (s * ax_ * 0.6) - f * 0.08, (0.05, 0.05, 2 * b_ - 0.04), paint, yaw=yaw)
    # its chocks and straps: a bracket off the bulkhead under each end of its bottom leg with a chock the tube sits in,
    # and a strap from the bulkhead over its top leg and down its face
    wall = mid - f * gap
    for s in (-1, 1):
        x_ = side * (s * ax_ * 0.75)
        foot = -(b_ + rt)
        bl_ = gap + rt + 0.03
        m.box(wall + x_ + Z * (foot - 0.025) + f * (bl_ * 0.5), (0.07, bl_, 0.05), wall_paint, yaw=yaw)            # the bracket
        m.box(wall + x_ + Z * (foot - 0.13) + f * 0.02, (0.06, 0.04, 0.2), wall_paint, yaw=yaw)                  # its knee to the bulkhead
        m.box(mid + x_ + Z * (foot + 0.02) + f * (rt + 0.0125), (0.08, 0.025, 0.09), wall_paint, yaw=yaw)        # the chock's lip in front of the tube
        c = mid + x_ + Z * b_                                                                                   # (the top leg's middle line here)
        arc = [wall + x_ + Z * (b_ + rt + 0.008)] + [c + (Z * math.cos(math.radians(a)) + f * math.sin(math.radians(a))) * (rt + 0.007) for a in range(-40, 141, 20)]
        ways = [Z] + [Z * math.cos(math.radians(a)) + f * math.sin(math.radians(a)) for a in range(-40, 141, 20)]
        m.strip(arc, ways, 0.024, "grabline", 0.0)                                                              # the strap, over its top and down its face
        if straps > 2 and s > 0:                             # (a third round its bottom leg, to the bracket's end)
            cb_ = mid + Z * (-b_)
            arc = [cb_ + (-Z * math.cos(math.radians(a)) + f * math.sin(math.radians(a))) * (rt + 0.007) for a in range(-60, 181, 20)]
            ways = [-Z * math.cos(math.radians(a)) + f * math.sin(math.radians(a)) for a in range(-60, 181, 20)]
            m.strip(arc, ways, 0.022, "grabline", 0.0)
    if paddles:                                              # two paddles lashed across its floor, blades at opposite ends
        for s in (-1, 1):
            a_end = mid + f * 0.03 + side * (s * (a_ - 0.12)) + Z * (s * 0.12)
            b_end = mid + f * 0.03 - side * (s * (a_ - 0.55)) + Z * (-s * 0.08)
            m.rod(a_end, b_end, 0.022, paddles, sides=6)
            d_ = (b_end - a_end).normalized()
            blade = b_end + d_ * 0.18
            m.box(blade, (0.36, 0.03, 0.14), paddles, yaw=math.degrees(math.atan2(d_.y, d_.x)), pitch=math.degrees(math.asin(max(-1.0, min(1.0, d_.z)))))
            m.box(a_end - d_ * 0.03, (0.06, 0.06, 0.1), paddles, yaw=math.degrees(math.atan2(d_.y, d_.x)))
    # the grab line: in loops between beckets about a third of a metre apart round its outside
    run, hang = 0.0, [0]
    for i in range(1, n_):
        run += (path[i] - path[i - 1]).length
        if run >= 0.32 and (path[0] - path[i]).length > 0.2:
            hang.append(i)
            run = 0.0
    beckets = [path[i] + outs[i] * (rt + 0.01) for i in hang]
    for i in range(len(beckets)):
        a, b = beckets[i], beckets[(i + 1) % len(beckets)]
        mid_ = (a + b) * 0.5
        o = (mid_ - mid)
        o = (o - f * o.dot(f)).normalized()
        sag = mid_ + o * 0.05 - Z * 0.07 + f * 0.03
        m.rod(a, sag, 0.012, "grabline", sides=4, caps=(False, False), smooth=False)
        m.rod(sag, b, 0.012, "grabline", sides=4, caps=(False, False), smooth=False)
        m.ball(a, 0.02, "grabline", 6, 4)


def inclined_ladder(m, foot, head, wide=0.6, paint="upper", rails=True):
    """A steep ladder of treads between two stringers, from the deck at `foot` up to `head`, with a handrail each side."""
    foot, head = Vector(foot), Vector(head)
    along = head - foot
    side = Vector((-along.y, along.x, 0.0))
    side = side.normalized() if side.length > 1e-6 else Y.copy()
    for s in (-0.5, 0.5):
        m.rod(foot + side * wide * s, head + side * wide * s, 0.035, paint, sides=4, smooth=False)
        if rails:
            m.rod(foot + side * wide * s + Z * 0.9, head + side * wide * s + Z * 0.9, 0.02, paint, sides=3, smooth=False)
            m.rod(foot + side * wide * s, foot + side * wide * s + Z * 0.9, 0.02, paint, sides=3, caps=(False, True), smooth=False)
            m.rod(head + side * wide * s, head + side * wide * s + Z * 0.9, 0.02, paint, sides=3, caps=(False, True), smooth=False)
    steps = max(2, int(along.z / 0.24))
    yaw = math.degrees(math.atan2(along.y, along.x))
    for k in range(1, steps):
        c = foot + along * (k / steps)
        m.box(c, (0.16, wide, 0.03), paint, yaw=yaw)


# ---- the Flower-class corvette -----------------------------------------------------------------------
# Britain's convoy escort of 1940-43: an enlarged whale-catcher. Our own model of the 1941-42 ship (short forecastle,
# pole mast before the bridge, the Type 271 lantern at the back of the bridge, two 20 mm guns on the bridge wings,
# four depth-charge throwers and two rails), from the historian's measurements of the class: 62.5 m by 10.1, one
# screw, one tall funnel, one 4-inch gun forward and a 2-pounder on a bandstand aft.

class WhalerHull(Hull):
    """A whale-catcher's hull: her sheer rises steeply over the forward fifth of her (`sheer_pow`), and she trims by
    the stern (`trim`: her draught grows aft) over a deep forefoot.

    Her side is laid out by height, not by shares of her freeboard, so that it runs on unbroken past the step of her
    forecastle: below the waist's sheer line carried forward (`waist_z`) the forecastle's side is the waist's own, and
    it rises from there to the forecastle's deck, upright at the break and flaring into her bow over `blend` metres. Its
    rows of points (`rows_z`, and `shares` for `Yard.hull`) are at the same heights on both frames of the break: the
    boot topping's top is level at `boot_top`; the `lower` rows share the side from there to just under the waist's
    sheer line, the `upper` rows the forecastle's side above it (on a frame of the waist they crowd under the deck's
    edge, `crowd`). (Laid by shares of two freeboards 2.3 m apart, the two frames of the break put every row at another
    height on a flared side, and a blade of skew faces stood out of her from the deck's edge to the waterline.)"""

    def __init__(self, *a, sheer_pow=3.2, trim=0.1, forefoot=0.4, boot_top=0.68, lower=(0.14, 0.28, 0.42, 0.56, 0.7, 0.85, 1.0),
                 upper=(0.25, 0.5, 0.75, 1.0), crowd=0.06, blend=9.0, **kw):
        super().__init__(*a, **kw)
        self.sheer_pow, self.trim, self.forefoot = sheer_pow, trim, forefoot
        self.boot_top, self.lower, self.upper, self.crowd, self.blend = boot_top, tuple(lower), tuple(upper), crowd, blend
        self.seams = ()                  # (her scribed seams, butts and rivets are laid by `corvette`, by height)

    def deck_z(self, x):
        u = self.u_of(x)
        z = self.D + self.sheer * max(0.0, u) ** self.sheer_pow + self.sheer_aft * max(0.0, -u) ** 2.0
        if self.step_at is not None and x > self.step_at:
            z += self.step
        return z

    def waist_z(self, x):
        """The waist's sheer line, carried forward under the forecastle: her deck's height without its step."""
        z = self.deck_z(x)
        if self.step_at is not None and x > self.step_at:
            z -= self.step
        return z

    def point(self, u, where, hand=PORT):
        if where <= 0.0 or self.step_at is None:
            return super().point(u, where, hand)
        x = self.frame_x(u)
        xs = x + self.lean(u)
        if xs <= self.step_at:
            return super().point(u, where, hand)
        zd = self.deck_z(xs)
        hw, hd = max(self.half_water(u), 0.12), max(self.half_deck(u), 0.12)
        fl = lerp(1.0, 1.0 + 1.6 * self.flare, smooth((u - 0.15) / 0.6)) if u > 0.15 else 1.0
        z = zd * where
        top = lerp(zd - self.step, zd, smooth((xs - self.step_at) / self.blend))      # (where her flare ends: the waist's deck at the break)
        y = hw + (hd - hw) * min(z / top, 1.0) ** fl
        return Vector((x + self.lean(u) * where ** 1.3, hand * y, z))

    def rows_z(self, u):
        """The heights of the rows of points up her side above the boot topping's top, on frame u."""
        xs = self.frame_x(u) + self.lean(u)
        zd, zl = self.deck_z(xs), self.waist_z(xs)
        mid = zl - self.crowd
        return [self.boot_top + (mid - self.boot_top) * a for a in self.lower] + [mid + (zd - mid) * b for b in self.upper]

    def shares(self, u):
        """What `Yard.hull` lays her side's rows at (as shares of the frame's freeboard), from the boot topping's foot up."""
        zd = self.deck_z(self.frame_x(u) + self.lean(u))
        return [-0.07, 0.0, self.boot_top / zd] + [z / zd for z in self.rows_z(u)]

    def keel(self, u):
        t = self.T * (1.0 - self.trim * u)
        if u < -0.45:                       # (cut up aft to her one screw)
            t *= 1.0 - 0.7 * smooth((-u - 0.45) / 0.55)
        if u > 0.8:
            t *= 1.0 - self.forefoot * ((u - 0.8) / 0.2) ** 2
        return max(t, 0.5)


# The Western Approaches coat (1941-43): white, with large angular panels of pale blue and pale green on her hull,
# stepping down toward her ends, the two sides unlike. Each panel is (its fore end, its after end, its top, paint). An
# end is (x at the boot topping's top, how far it runs forward per metre up her side): most ends slope, as the
# period's patterns did, and her side's faces are cut along it, so its edge is a clean line. Its top is a row of
# those points (`WhalerHull.rows_z`, counted from the lowest), so the top edge is clean and every streak that crosses
# it is laid in two paints (see `streak`).
CORVETTE_PANELS = {
    PORT: [((24.2, 0.5), (20.8, -0.55), 5, "wa_green"), ((20.8, -0.55), (17.2, 0.45), 2, "wa_blue"), ((17.2, 0.45), (10.9, 0.0), 6, "wa_blue"),
           ((10.9, 0.0), (-11.0, -0.8), 4, "wa_blue"), ((-11.0, -0.8), (-18.2, 0.65), 2, "wa_blue"), ((-18.2, 0.65), (-22.8, -0.5), 0, "wa_blue")],
    STBD: [((24.0, 0.6), (20.6, 0.55), 7, "wa_green"), ((20.6, 0.55), (15.2, -0.6), 3, "wa_blue"), ((15.2, -0.6), (10.9, 0.0), 1, "wa_blue"),
           ((10.9, 0.0), (-5.4, 0.75), 3, "wa_blue"), ((-5.4, 0.75), (-15.2, -0.7), 6, "wa_blue"), ((-15.2, -0.7), (-19.8, 0.55), 2, "wa_blue"),
           ((-19.8, 0.55), (-23.4, -0.6), 0, "wa_blue")],
}
WESTERN_APPROACHES = {"hull": "F2F3EE", "upper": "F2F3EE", "wa_blue": "9EC2D2", "wa_green": "A7CDB3", "upper_b": "9EC2D2", "upper_g": "A7CDB3",
                      "deck": "6F767A", "boot": "1C1C1C", "antifoul": "7A2E26", "lino": "6B4A3A"}
# The coat she was built in, Admiralty 507B medium grey all over, and its deck (her file's `schemes`: the grey to
# 1941-03, the Western Approaches coat from 1941-04)
GREY_507B, GREY_DECK = "7B8389", "4E5459"
# her pennant number: the flag superior K and a number, in block letters on both bows (black on the Western Approaches
# white, white on the grey: paint `pennant`). The number is our own: not a number any ship of the class carried.
PENNANT = "K 718"
# a block letter: strokes in a box 0.62 wide and 1 high
GLYPHS = {
    "K": [[(0.0, 0.0), (0.0, 1.0)], [(0.62, 1.0), (0.06, 0.42)], [(0.24, 0.6), (0.62, 0.0)]],
    "0": [[(0.0, 0.0), (0.0, 1.0), (0.62, 1.0), (0.62, 0.0), (0.0, 0.0)]],
    "1": [[(0.12, 0.8), (0.36, 1.0), (0.36, 0.0)], [(0.1, 0.0), (0.6, 0.0)]],
    "2": [[(0.0, 1.0), (0.62, 1.0), (0.62, 0.52), (0.0, 0.52), (0.0, 0.0), (0.62, 0.0)]],
    "3": [[(0.0, 1.0), (0.6, 1.0), (0.2, 0.6)], [(0.2, 0.6), (0.42, 0.58), (0.57, 0.49), (0.62, 0.32), (0.57, 0.12), (0.42, 0.01), (0.18, 0.0), (0.0, 0.07)]],
    "4": [[(0.46, 0.0), (0.46, 1.0), (0.0, 0.32), (0.62, 0.32)]],
    "5": [[(0.62, 1.0), (0.0, 1.0), (0.0, 0.55), (0.62, 0.55), (0.62, 0.0), (0.0, 0.0)]],
    "6": [[(0.62, 1.0), (0.0, 1.0), (0.0, 0.0), (0.62, 0.0), (0.62, 0.52), (0.0, 0.52)]],
    "7": [[(0.0, 1.0), (0.62, 1.0), (0.2, 0.0)]],
    "8": [[(0.0, 0.0), (0.0, 1.0), (0.62, 1.0), (0.62, 0.0), (0.0, 0.0)], [(0.0, 0.52), (0.62, 0.52)]],
    "9": [[(0.0, 0.0), (0.62, 0.0), (0.62, 1.0), (0.0, 1.0), (0.0, 0.48), (0.62, 0.48)]],
}


def corvette(tag="UK", fine=True):
    """A Flower-class corvette, 62.5 m by 10.1: a whale-catcher's hull with a steep sheer forward and a short
    forecastle, the 4-inch gun on its platform before the bridge, the pole mast standing alone before the bridge, an
    open bridge with the radar lantern at its back, one tall funnel, the 2-pounder on its bandstand aft, and her
    stern given over to depth charges: four throwers, racks along the bulwarks, two rails over the stern."""
    S, MER = _pieces()
    uk = tag == "UK"
    paints = livery("UK" if uk else "PLAIN", "destroyer")
    if uk:
        paints.update(WESTERN_APPROACHES)
        paints["roof"], paints["door"] = _dark(paints["upper"], 0.8), _dark(paints["upper"], 0.82)
        # (her scribed seams faint on the white: a tenth darker than the plate, or she reads like a blueprint)
        paints["seam"], paints["seam_b"], paints["seam_g"] = _dark(paints["hull"], 0.9), _dark(paints["wa_blue"], 0.9), _dark(paints["wa_green"], 0.9)
    paints.update({"charge": "3B403F", "pennant": "17181A", "deck_seam": _dark(paints["deck"], 0.8), "gear": "4A4F52", "bright": "9EA19C",
                   "chain": "2B2826", "anchor": "2C2725", "float": "8A8166", "grabline": "4A463C"})
    name, title = ("Corvette_UK", "Corvette, British layout (our own model)") if uk else ("Corvette", "Corvette (our own model)")
    m = Model(name, title, "ship", paints, fine)
    L = 62.5
    lines = dict(L=L, B=10.1, D=2.5, T=3.6, step_at=12.5, step=2.3, sheer=1.1, sheer_aft=0.2, rake=2.4, counter=1.5, flare=0.65,
                 fine=3.5, full=0.6, bilge=2.0)
    h = WhalerHull(**lines, **({} if fine else {"lower": (0.5, 1.0), "upper": (0.5, 1.0)}))
    hp = h if fine else WhalerHull(**lines)                  # (her panels' tops are rows of the fine hull's side, the plain one's too)
    ZB = h.boot_top                                          # (the top of her boot topping: level all along her)
    BX = -2.8                                                # (her back breaks at the boiler room, abaft the funnel)
    yard = Yard(m, h, break_x=BX)
    yard.soot_at, yard.rust_at = [], []
    FRAMES = 120 if fine else 40
    f0 = len(m.faces)
    yard.hull("deck", frames=FRAMES)
    f1 = len(m.faces)
    us = hull_frames(h, FRAMES, BX)
    panels = CORVETTE_PANELS if uk else {PORT: [], STBD: []}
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

    def F(f):                                                # (a place along her as a share of her length from the stem head)
        return (0.5 - f) * L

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

    def panel(u, z, hand, x=None):
        """The paint of her side at frame u, so high (x: the place's own x, if known): a panel's, or her white. A
        panel's ends are lines on her side, x against height; its top is one of her side's rows."""
        if not panels[hand] or z <= ZB:
            return "hull"
        if x is None:
            x = h.point(u, min(max(z / max(zdeck(u), 0.1), 0.0), 1.0), hand).x
        dz, rows = z - ZB, hp.rows_z(u)
        for (x0, s0), (x1, s1), k, paint in panels[hand]:
            if x1 + s1 * dz <= x < x0 + s0 * dz and z < rows[k]:
                return paint
        return "hull"

    def panel_at(x, z, hand):
        return panel(uw(x, z, hand)[0], z, hand, x)
    seam_of = {"hull": "seam", "wa_blue": "seam_b", "wa_green": "seam_g"}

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
    rng = random.Random(6251)
    # (where each ribbon on her side and on her houses' walls lies, and what it carries: her scribed seams and rivets
    #  stand a few millimetres proud of the skin and can show through a ribbon, so where one lies they take what it
    #  carries there, `foot_at`, and read as seams in the rust, not as pale scratches through it)
    lying_on = {}

    def note_foot(key_, grid):
        """Records a ribbon's footprint: `grid` is its lines across, each a list of points along it, in (x, z) on a
        side (key ("side", hand)) or a wall (key ("wall", hand, y)); what it carries is read from stains, dark, pale."""
        cells = lying_on.setdefault(key_, {})
        for j in range(len(grid) - 1):
            for k in range(len(grid[j]) - 1):
                quad = (grid[j][k], grid[j + 1][k], grid[j + 1][k + 1], grid[j][k + 1])
                vals = [(stains.get(_key(q), 0.0), dark.get(_key(q), 0.0), pale.get(_key(q), 0.0)) for q in quad]
                for t in ((0, 1, 2), (0, 2, 3)):
                    tri = [(quad[i].x, quad[i].z) for i in t]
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

    def shape(frac):
        """A weep's width down its length, as a share of its head's: it tapers to nothing."""
        return max(0.04, 1.0 - frac) ** 0.8

    def width_of(wo, zt, zb, z, rise):
        """How wide a laid weep is at height z (a rising tongue is widest at its foot)."""
        frac = (zt - z) / max(zt - zb, 1e-6)
        return wo * shape(1.0 - frac if rise else frac)

    def streak(x_, z_top, hand, long, wide, rust=0.0, salt=0.0, floor=None, core_dark=0.6, slant=0.0, rise=False, edge_dark=0.22):
        """A weep down her side from z_top, `long` at most, `wide` to either side at its head and tapering to nothing
        (the submarine's: a dark brown core, a softer orange-brown edge, the long ones running into the rusty band over
        her boot topping). Its points are at the heights of her side's own rows; where it crosses the top of a panel it
        is laid in two lengths, each in the paint of the skin under it. It never lies across a panel's end, which may
        slope, nor over another weep (`laid`: where they would touch, it is made narrower or left out). `slant` runs it
        a little aft as it falls, evenly (`slant` metres aft for each metre it has fallen: water on her bow runs nearly
        straight down; bent, the runs read as claw marks). `rise`: a tongue of the dark band at her waterline licking up
        her side, widest and strongest at its foot in the band and thinning to nothing at its top, so that the band's
        top edge is ragged (`edge_dark`: how dark its shoulders are against its rust; a weep's are orange-brown)."""
        if not fine:
            return False
        soft = bool(salt) and not rust
        if soft:
            wide *= 1.35
        low = ZB + 0.03 if floor is None else floor
        z_bot = max(z_top - long, low)
        if z_top - z_bot < 0.1:
            return False

        def bent(x0, s0, zt, z):
            return x0 - s0 * (zt - z)

        def x_at(z):
            return bent(x_, slant, z_top, z)
        for xo, wo, zt, zb, so, ro in laid[hand]:
            top, bot = min(z_top, zt), max(z_bot, zb)
            if top > bot:
                for i in range(5):
                    z = top + (bot - top) * i / 4.0
                    d = abs(x_at(z) - bent(xo, so, zt, z))
                    room = d - width_of(wo, zt, zb, z, ro) - 0.03
                    wide = min(wide, room / max(width_of(1.0, z_top, z_bot, z, rise), 0.04) if rise else room)
        if wide < 0.06:
            return False
        for zt, zb, edges in blocked[hand]:
            top, bot = min(z_top, zt), max(z_bot, zb)
            for i in range(5 if top > bot else 0):
                z = top + (bot - top) * i / 4.0
                lo_, hi_ = edges(z)
                w_ = width_of(wide, z_top, z_bot, z, rise)
                if x_at(z) + w_ > lo_ - 0.05 and x_at(z) - w_ < hi_ + 0.05:
                    return False
        u_mid = uw(x_at((z_top + z_bot) * 0.5), (z_top + z_bot) * 0.5, hand)[0]
        rows = h.rows_z(u_mid)
        reach = wide + 0.45
        for ex, es, k0, k1 in ends[hand]:
            z0, z1 = max(z_bot, ZB if k0 is None else rows[k0] - 0.05), min(z_top, rows[k1] + 0.05)
            if z1 <= z0:
                continue
            gaps = []
            for i in range(5):
                z = z0 + (z1 - z0) * i / 4.0
                gaps.append(x_at(z) - (ex + es * (z - ZB)))
            if min(abs(g) for g in gaps) < reach or min(gaps) < 0.0 < max(gaps):
                return False
        laid[hand].append((x_, wide, z_top, z_bot, slant, rise))
        runs_in = floor is None and z_top - long < low
        zs = [z_top] + [z for z in reversed(rows) if z_bot + 0.03 < z < z_top - 0.03] + [z_bot]
        lumpy = None
        if soft:
            lumpy = random.Random(int(x_ * 100.0) + (7 if hand > 0 else 3)).uniform(0.6, 1.5)
            for i in range(1, 7):
                z = z_top - (z_top - z_bot) * i / 7.0
                if all(abs(z - z_) > 0.03 for z_ in zs):
                    zs.append(z)
            zs.sort(reverse=True)
        line = [h.side(x_at(z), z, hand) for z in zs]
        n_ = len(zs)

        def width(k):
            if lumpy is None:
                return width_of(1.0, z_top, z_bot, zs[k], rise)
            return max(0.05, ((zs[k] - z_bot) / (z_top - z_bot)) ** lumpy)
        kinds = [panel_at(x_at((zs[k] + zs[k + 1]) * 0.5), (zs[k] + zs[k + 1]) * 0.5, hand) for k in range(n_ - 1)]
        got = [[None] * n_ for _ in range(5)]
        a = 0
        for k in range(1, n_):
            if k < n_ - 1 and kinds[k] == kinds[a]:
                continue
            seg = list(range(a, k + 1))
            part = yard.on(x_)
            run = part.ribbon([line[i][0] for i in seg], [line[i][1] for i in seg], wide, kinds[a], 0.016,
                              taper=lambda q_, seg=seg: width(seg[min(int(round(q_ * (len(seg) - 1))), len(seg) - 1)]), core=0.45 if soft else 0.55)
            for j in range(5):
                for ii, i in enumerate(seg):
                    got[j][i] = run[j][ii]
            a = k
        for k, z in enumerate(zs):
            if rise:
                fade = ((z_top - z) / (z_top - z_bot)) ** 0.7
            else:
                fade = ((z - z_bot) / (z_top - z_bot)) ** (0.6 if lumpy is None else 1.2)
                if runs_in:
                    fade = 0.45 + 0.55 * fade
            if rust:
                stains[_key(got[2][k])], dark[_key(got[2][k])] = rust * fade, core_dark * rust * fade
                for j in (1, 3):
                    stains[_key(got[j][k])], dark[_key(got[j][k])] = 0.8 * rust * fade, edge_dark * rust * fade
            if salt:
                if soft:
                    fade *= 0.55 + 0.45 * min(1.0, (z_top - z) / (0.25 * (z_top - z_bot)))
                pale[_key(got[2][k])] = salt * fade
                pale[_key(got[1][k])] = pale[_key(got[3][k])] = (0.4 if soft else 0.75) * salt * fade
        note_foot(("side", hand), got)
        return True


    def deck_at(x, y):
        """Her deck's height at a place on it, its camber and all (as `Yard.hull` lays it)."""
        e = h.point(uw(x, h.deck_z(x))[0], 1.0, PORT)
        half = max(e.y - 0.35, e.y * 0.5)
        t = min(abs(y) / half, 1.0)
        return e.z + 0.02 + 0.22 * (1.0 - t * t) * min(1.0, half / 4.0)
    m.use("fore")
    jx = F(0.012)
    m.rod((jx, 0, deck(jx) - 0.05), (jx + 0.25, 0, deck(jx) + 2.5), 0.045, "upper", rb=0.03, sides=6)
    m.socket("jack", (jx + 0.25, 0, deck(jx) + 2.5), (1, 0, 0), "fore", "the jack flies from the staff on her stem head")
    xh, wx = F(0.04), F(0.075)
    zw = deck_at(wx, 0.0) - 0.02
    gyp = Vector((wx + 0.05, 0.55, zw + 0.68))                # (the port gypsy's middle; the starboard one's mirrors it)
    hawse = []
    for hand in (PORT, STBD):
        yh = hand * 1.2
        zh = deck_at(xh, yh)
        m.lathe((xh, yh, zh - 0.1), Z, [(0.0, 0.3), (0.14, 0.3), (0.17, 0.22)], "steel", 20 if fine else 6)      # the hawse pipe's mouth on deck
        m.disc((xh, yh, zh + 0.075), Z, 0.21, "black", 16 if fine else 6)
        # the cable from the hawse pipe up over the windlass's gypsy, link by link: dark, close, each link turned
        # square to the last
        a_ = Vector((xh - 0.22, yh, zh + 0.09))
        b_ = Vector((gyp.x + 0.22, hand * gyp.y, gyp.z + 0.3))
        if fine:
            nl = int((a_ - b_).length / 0.105)
            d_ = (b_ - a_).normalized()
            yaw = math.degrees(math.atan2(d_.y, d_.x))
            pitch = math.degrees(math.asin(max(-1.0, min(1.0, d_.z))))
            for k in range(nl + 1):
                p = a_.lerp(b_, k / nl)
                p.z = max(p.z, deck_at(p.x, p.y) + 0.07)
                m.box(p, (0.15, 0.1, 0.034) if k % 2 else (0.15, 0.034, 0.1), "chain", yaw=yaw, pitch=pitch)
        else:
            m.box((a_ + b_) * 0.5, ((a_ - b_).length, 0.12, 0.1), "chain", yaw=math.degrees(math.atan2(b_.y - a_.y, b_.x - a_.x)))
        # on her bow: the hawse hole with its bolster, and the stockless anchor housed in it
        p, n = h.side(xh + 0.5, deck(xh + 0.5) - 1.2, hand)
        m.lathe(p - n * 0.04, n, [(0.0, 0.36), (0.1, 0.36), (0.13, 0.27)], "upper", 24 if fine else 6)
        m.disc(p + n * 0.135, n, 0.26, "black", 20 if fine else 6)
        along = Vector((n.y * -hand, n.x * hand, 0.0)).normalized() if abs(n.z) < 0.99 else X
        down = n.cross(along).normalized()
        if down.z > 0:
            down = -down
        stockless_anchor(m, p + n * 0.13, n, down, along, fine)
        hawse.append((p, n, down, along))
        yard.rust_at.append((p.x, p.y, p.z, 3.0))
    # the steam windlass: a bed, its body, a gypsy each side with its whelps worn bright, a warping drum outboard of
    # each, its two cylinders aft; dark grey, as the gear on her deck was
    m.box((wx, 0, zw + 0.1), (1.25, 2.0, 0.2), "gear")
    m.box((wx, 0, zw + 0.5), (0.9, 0.95, 0.6), "gear")
    if fine:
        m.lathe((wx, 0, zw + 0.8), X, [(-0.45, 0.0), (-0.45, 0.32), (0.45, 0.32), (0.45, 0.0)], "gear", 28, caps=(False, False))     # (its rounded top)
        for s in (-1, 1):
            g = Vector((gyp.x, s * gyp.y, gyp.z))
            m.lathe(g - Y * s * 0.13, Y * s, [(0.0, 0.2), (0.05, 0.36), (0.21, 0.36), (0.26, 0.2)], "gear", 28)                 # the gypsy
            for k in range(7):                                                                                              # its whelps
                a = 2 * math.pi * k / 7
                q = g + Vector((math.cos(a) * 0.37, 0.0, math.sin(a) * 0.37))
                m.box(q, (0.07, 0.12, 0.07), "bright", yaw=0.0, pitch=-math.degrees(a))
            w_ = Vector((wx + 0.05, s * 0.95, zw + 0.6))
            m.lathe(w_ - Y * s * 0.18, Y * s, [(0.0, 0.0), (0.0, 0.25), (0.04, 0.25), (0.05, 0.2), (0.31, 0.19), (0.32, 0.25), (0.36, 0.25), (0.36, 0.0)], "gear", 28)   # the warping drum's flanges
            m.lathe(w_ - Y * s * 0.13, Y * s, [(0.0, 0.205), (0.26, 0.195)], "bright", 28, caps=(False, False))           # its barrel, worn by the hawsers
            m.rod((wx - 0.42, s * 0.25, zw + 0.36), (wx - 0.78, s * 0.25, zw + 0.36), 0.17, "gear", sides=24)              # the cylinders
            m.lathe((wx - 0.79, s * 0.25, zw + 0.36), -X, [(0.0, 0.19), (0.04, 0.19), (0.05, 0.12), (0.1, 0.05)], "gear", 24)
            m.lathe((wx - 0.55, s * 0.8, zw - 0.02), Z, [(0.0, 0.24), (0.08, 0.24), (0.1, 0.18)], "gear", 20)                 # the navel pipes down to the cable locker
            m.disc((wx - 0.55, s * 0.8, zw + 0.1), Z, 0.18, "black", 20)
        m.rod((wx + 0.05, -1.14, zw + 0.68), (wx + 0.05, 1.14, zw + 0.68), 0.07, "gear", sides=24)                            # the main shaft
    # the breakwater: a V of plate across her, its point forward (well clear of the windlass), stiffened behind
    xb = F(0.10)
    span = min(3.0, h.half_at(xb) - 0.25)
    for hand in (PORT, STBD):
        a_ = Vector((xb + 0.3, 0.0, deck_at(xb + 0.3, 0.0) - 0.05))
        b_ = Vector((xb - 1.0, hand * span, deck_at(xb - 1.0, span) - 0.05))
        plate(m, [a_, b_, b_ + Z * 0.8, a_ + Z * 0.85], 0.04, "upper")
        if fine:
            for t in (0.25, 0.5, 0.75):
                c = a_.lerp(b_, t)
                m.box((c.x - 0.18, c.y, c.z + 0.38), (0.36, 0.04, 0.7), "upper", yaw=math.degrees(math.atan2(b_.y - a_.y, b_.x - a_.x)) + 90.0)
    # bollards and fairleads, mushroom vents, a hatch
    feet = []                                                # (what stands on her decks: rust and dirt gather at its foot)
    for bx_, by in ((F(0.05) - 1.2, 1.75), (F(0.2), 2.95)):
        for hand in (PORT, STBD):
            y_ = hand * min(by, h.half_at(bx_) - 0.55)
            bitts(yard, bx_, y_, deck_at(bx_, y_) - 0.02, k=0.7)
            feet.append((bx_, y_, 0.62, 0.3))
    for vx, vy in ((F(0.215), 1.5),):
        for hand in (PORT, STBD):
            mushroom(yard, vx, hand * vy, deck_at(vx, vy) - 0.02, r=0.3, high=0.9)
            feet.append((vx, hand * vy, 0.25, 0.25))
    hx_ = F(0.205)
    zh_ = deck_at(hx_, 0.0) - 0.02
    m.box((hx_, 0, zh_ + 0.2), (1.0, 1.1, 0.4), "upper")
    m.box((hx_, 0, zh_ + 0.43), (1.06, 1.16, 0.06), "deck")
    feet.append((hx_, 0.0, 0.55, 0.6))
    feet.append((wx, 0.0, 0.7, 1.05))

    # ---- the 4-inch gun: on its round platform, the splinter screen round it open aft, an open-backed shield -----
    gx = F(0.145)
    zt = deck(gx) + 0.42
    m.use("fore")
    m.lathe((gx, 0, deck(gx) - 0.35), Z, [(0.0, 1.92), (zt - deck(gx) + 0.35, 1.92)], "upper", 32 if fine else 10, caps=(False, False))
    m.disc((gx, 0, zt), Z, 1.92, "deck", 32 if fine else 10)
    if fine:
        line = [(gx + 1.86 * math.cos(math.radians(a)), 1.86 * math.sin(math.radians(a))) for a in range(150, -151, -10)]
        S.bulwark(m, line, zt, zt + 0.82, 0.05, "upper")
        S.plating_line(m, line, zt + 0.04, zt + 0.78, [], every=1.15)
        for a in range(150, -151, -30):                                                                # (its stays)
            c = Vector((gx + 1.8 * math.cos(math.radians(a)), 1.8 * math.sin(math.radians(a)), zt))
            m.box(c + Z * 0.35, (0.05, 0.05, 0.7), "upper", yaw=a)
        for s in (-1, 1):                                                                              # (the steps up to it, abaft)
            m.box((gx - 2.0, s * 0.45, deck(gx - 2.0) + 0.12), (0.35, 0.5, 0.24), "upper")
    else:
        m.lathe((gx, 0, zt), Z, [(0.0, 1.86), (0.82, 1.86)], "upper", 10, caps=(False, False))
    for lx in (F(0.18), F(0.2)):                                                                       # the ready-use lockers
        for hand in (PORT, STBD):
            ly = hand * min(2.5, h.half_at(lx) - 0.9)
            m.box((lx, ly, deck(lx) + 0.43), (0.95, 0.6, 0.86), "upper")
            if fine:
                m.box((lx, ly, deck(lx) + 0.88), (1.0, 0.66, 0.05), "upper")
                for s in (-0.3, 0.3):
                    m.rod((lx + s, ly + hand * 0.33, deck(lx) + 0.84), (lx + s, ly + hand * 0.33, deck(lx) + 0.9), 0.025, "steel", sides=4)
    mains = []
    tn = m.part("turret.A", "fore", (gx, 0.0, zt), axis=(0, 0, -1), limits=[-150, 150], kind="turn",
                note="the 4-inch gun's mounting: trains; plus turns it clockwise seen from above, so its bearing is its rest bearing plus the turn "
                     "(0 ahead, 90 to starboard, 180 astern); rest bearing 0; about 12 degrees a second; the bridge masks it from 150 to 210")
    m.parts[m.part_at[tn]].rest, m.parts[m.part_at[tn]].rate = 0.0, 12.0
    m.use(tn)
    m.lathe((gx, 0, zt), Z, [(0.0, 0.46), (0.08, 0.46), (0.16, 0.3), (0.74, 0.24), (0.78, 0.28)], "upper", 28 if fine else 8)    # the pedestal
    m.box((gx + 0.1, 0, zt + 0.86), (0.75, 0.66, 0.16), "upper")                                         # the carriage, and its cheeks
    for s in (-1, 1):
        m.box((gx + 0.16, s * 0.26, zt + 1.02), (0.85, 0.07, 0.42), "upper")
    # the shield: a sloped front with a slot for the gun, sides that fall away aft, a short roof; open behind. Its
    # plates show their thickness: a rolled lip along the open edges, a frame round the slot (dark inside), bolts along
    # the joints and round the slot, a chamfer between the front and the roof, a hinged shutter over each sight port;
    # rust along its edges and soot round the slot
    def front(y, zr):
        return Vector((gx + 0.95 - (zr - 0.32) / 1.8 * 0.33, y, zt + zr))
    ST, SC = 2.02, 1.9                                          # (the shield's top over the platform; where its chamfer begins)
    SW, S0, S1 = 0.21, 0.58, 1.62                               # (the slot: half its width, its foot, its head)
    nf = Vector((1.0, 0.0, 0.33 / 1.8)).normalized()            # (the way the front faces)
    TH = 0.05

    def chamfer(y):
        return Vector((front(y, ST).x - 0.16, y, zt + ST))
    for y0, y1, z0, z1 in ((SW, 1.3, 0.32, SC), (-1.3, -SW, 0.32, SC), (-SW, SW, 0.32, S0), (-SW, SW, S1, SC)):
        plate(m, [front(y0, z0), front(y1, z0), front(y1, z1), front(y0, z1)], TH, "upper")
    plate(m, [front(1.3, SC), front(-1.3, SC), chamfer(-1.3), chamfer(1.3)], TH, "upper")
    for s in (-1, 1):
        plate(m, [front(s * 1.3, 0.32), front(s * 1.3, SC), chamfer(s * 1.3), Vector((gx + 0.08, s * 1.3, zt + ST)), Vector((gx - 0.42, s * 1.3, zt + 1.45)),
                  Vector((gx - 0.42, s * 1.3, zt + 0.32))], TH, "upper")
    plate(m, [chamfer(1.3), chamfer(-1.3), Vector((gx + 0.08, -1.3, zt + ST)), Vector((gx + 0.08, 1.3, zt + ST))], TH, "upper")
    if fine:
        lip = []
        for s in (-1, 1):                                       # the rolled lip along the open edges
            back = [Vector((gx - 0.42, s * 1.32, zt + 0.32)), Vector((gx - 0.42, s * 1.32, zt + 1.45)), Vector((gx + 0.08, s * 1.32, zt + ST))]
            for a, b in zip(back, back[1:]):
                m.rod(a, b, 0.032, "upper", sides=12)
            m.ball(back[1], 0.032, "upper", 12, 6)
            lip.append(back)
        m.rod((gx + 0.08, 1.32, zt + ST + 0.005), (gx + 0.08, -1.32, zt + ST + 0.005), 0.032, "upper", sides=12)
        for s in (-1, 1):
            m.ball(Vector((gx + 0.08, s * 1.32, zt + ST + 0.005)), 0.032, "upper", 12, 6)
        # the slot's frame, standing proud of the front, and its dark lining
        out = nf * (TH * 0.5 + 0.02)
        for a, b in ((front(-SW - 0.04, S0 - 0.04), front(SW + 0.04, S0 - 0.04)), (front(SW + 0.04, S1 + 0.04), front(-SW - 0.04, S1 + 0.04)),
                     (front(SW + 0.04, S0 - 0.04), front(SW + 0.04, S1 + 0.04)), (front(-SW - 0.04, S1 + 0.04), front(-SW - 0.04, S0 - 0.04))):
            m.rod(a + out, b + out, 0.035, "upper", sides=4, smooth=False)
        for a, b in ((front(-SW, S0), front(SW, S0)), (front(SW, S0), front(SW, S1)), (front(SW, S1), front(-SW, S1)), (front(-SW, S1), front(-SW, S0))):
            plate(m, [a + nf * 0.03, b + nf * 0.03, b - nf * 0.16, a - nf * 0.16], 0.01, "black")
        # bolts: along each joint of the front and a side, and round the slot
        def bolt(p, way):
            m.lathe(p, way, [(0.0, 0.024), (0.012, 0.024), (0.022, 0.011)], "upper", 6)
        for s in (-1, 1):
            zr = 0.42
            while zr < SC - 0.05:
                q = front(s * 1.3, zr)
                bolt(Vector((q.x - 0.06, s * (1.3 + TH * 0.5), q.z)), Vector((0, s, 0)))
                zr += 0.16
        for zr in (S0 - 0.12, S1 + 0.12):
            for k in range(-2, 3):
                bolt(front(k * 0.11, zr) + nf * TH * 0.5, nf)
        for s in (-1, 1):
            zr = S0
            while zr < S1 + 0.01:
                bolt(front(s * (SW + 0.12), zr) + nf * TH * 0.5, nf)
                zr += 0.17
        for s in (-1, 1):                                       # the layer's and trainer's sight ports, their shutters hinged open above, their telescopes, their handwheels
            m.box(front(s * 0.62, 1.24) + nf * 0.03, (0.05, 0.2, 0.13), "black")
            hinge = front(s * 0.62, 1.34) + nf * 0.04
            m.rod(hinge - Y * 0.13, hinge + Y * 0.13, 0.014, "upper", sides=6)
            lid = (nf * math.cos(math.radians(55.0)) + Z * math.sin(math.radians(55.0))).normalized()
            plate(m, [hinge - Y * 0.13, hinge + Y * 0.13, hinge + Y * 0.13 + lid * 0.2, hinge - Y * 0.13 + lid * 0.2], 0.02, "upper")
            m.rod((gx - 0.05, s * 0.62, zt + 1.2), front(s * 0.62, 1.24) - X * 0.02, 0.045, "steel", sides=12)
            w_ = Vector((gx - 0.2, s * 0.48, zt + 1.07))
            m.rod(w_, w_ + Y * s * 0.12, 0.02, "steel", sides=6)
            m.lathe(w_ + Y * s * 0.12, Y * s, [(0.0, 0.17), (0.025, 0.17)], "steel", 20)
        for s in (-1, 1):                                       # stiffeners inside the shield's front
            m.box(front(s * 0.75, 1.17) - X * 0.08, (0.08, 0.05, 1.5), "upper", pitch=10.4)
        m.box((gx - 0.55, 0.62, zt + 0.55), (0.4, 0.35, 0.5), "upper")                                   # the fuze-setting tray
        # soot round the slot, on the front's face: a frame of ribbon, darkest at the slot
        ring = []
        for wd, ht in ((SW + 0.1, 0.1), (SW + 0.24, 0.22), (SW + 0.42, 0.36)):
            loop = [(-wd, S0 - ht), (0.0, S0 - ht), (wd, S0 - ht), (wd, (S0 + S1) * 0.5), (wd, S1 + ht), (0.0, S1 + ht), (-wd, S1 + ht), (-wd, (S0 + S1) * 0.5), (-wd, S0 - ht)]
            ring.append([front(y_, z_) + nf * TH * 0.5 for y_, z_ in loop])
        got = m.bands(ring, [nf] * len(ring[0]), "upper", 0.012)
        for row, val in zip(got, (0.42, 0.18, 0.0)):
            for v in row:
                dark[_key(v)] = val
        # rust along the open edges and the foot of the side plates, on their outer faces
        for s, back in zip((-1, 1), lip):
            edge = [Vector((gx - 0.42, s * (1.3 + TH * 0.5), zt + 0.34))] + [Vector((p.x + 0.03, s * (1.3 + TH * 0.5), p.z)) for p in back[1:]]
            edge[-1] = Vector((gx + 0.04, s * (1.3 + TH * 0.5), zt + ST - 0.03))
            lines = [edge, [p + Vector((0.07, 0, -0.03)) for p in edge], [p + Vector((0.17, 0, -0.08)) for p in edge]]
            got = m.bands(lines, [Vector((0, s, 0))] * len(edge), "upper", 0.012)
            for row, (wv, dv) in zip(got, ((0.55, 0.15), (0.22, 0.05), (0.0, 0.0))):
                for v in row:
                    stains[_key(v)], dark[_key(v)] = wv, dv
            foot = [Vector((x_, s * (1.3 + TH * 0.5), zt + 0.33)) for x_ in (gx - 0.4, gx + 0.1, gx + 0.6, front(0, 0.33).x - 0.05)]
            lines = [foot, [p + Z * 0.06 for p in foot], [p + Z * 0.18 for p in foot]]
            got = m.bands(lines, [Vector((0, s, 0))] * len(foot), "upper", 0.012)
            for row, (wv, dv) in zip(got, ((0.5, 0.12), (0.2, 0.04), (0.0, 0.0))):
                for v in row:
                    stains[_key(v)], dark[_key(v)] = wv, dv
    # the gun: a long barrel with a shallow swell at the muzzle, its breech and the cradle under it
    piv = Vector((gx + 0.18, 0.0, zt + 1.0))
    gn = m.part("turret.A.gun.1", tn, tuple(piv), axis=(0, -1, 0), limits=[-10, 30], slide=(-1, 0, 0), slide_limits=[0.0, 0.5], kind="turn",
                note="a gun: plus lifts the muzzle; slides back along its own length when it fires")
    m.use(gn)
    e = math.radians(3.0)
    ax = Vector((math.cos(e), 0.0, math.sin(e)))
    m.lathe(piv - ax * 1.0, ax, [(0.0, 0.15), (0.42, 0.15), (0.46, 0.125), (1.4, 0.115), (4.3, 0.085), (4.42, 0.1), (4.6, 0.096)], "upper", 24 if fine else 6, caps=(True, False))
    tip = piv + ax * 3.6
    m.disc(tip, ax, 0.096, "upper", 24 if fine else 6)
    m.disc(tip + ax * 0.005, ax, 0.051, "black", 20 if fine else 6)
    m.rod(piv - ax * 0.45 - Z * 0.2, piv + ax * 1.2 - Z * 0.2, 0.085, "upper", sides=20 if fine else 5)      # the recoil cylinder under it
    m.box(piv - ax * 1.0 - ax * 0.1, (0.22, 0.34, 0.34), "steel", pitch=3.0)                                 # the breech block
    if fine:
        m.rod(piv - ax * 0.4 + Z * 0.17, piv + ax * 0.9 + Z * 0.17, 0.055, "upper", sides=16)               # the run-out spring case over it
        m.box(piv - ax * 1.35 - Z * 0.05, (0.5, 0.22, 0.06), "steel", pitch=3.0)                             # the loading tray
    m.socket("muzzle.turret.A.1", tip, ax, gn, "flash, smoke and the shell leave here")
    mains.append((tn, [gn], gx, False))

    # ---- the foremast, standing alone before the bridge -----------------------------------------------------
    mx = F(0.23)
    mz = deck(mx)
    m.use("fore")
    m.lathe((mx, 0, mz - 0.05), Z, [(0.0, 0.19), (0.35, 0.175), (10.0, 0.13), (15.05, 0.09)], "upper", 12 if fine else 6)
    m.lathe((mx, 0, mz + 15.0), Z, [(0.0, 0.12), (0.12, 0.12), (0.16, 0.05)], "upper", 10 if fine else 5)                      # the truck
    m.lathe((mx, 0, mz - 0.05), Z, [(0.0, 0.32), (0.25, 0.25), (0.3, 0.19)], "upper", 12 if fine else 6)                      # the mast's coat at the deck
    yz = 15.0 - 0.15
    m.rod((mx - 0.12, 2.25, yz), (mx - 0.12, -2.25, yz), 0.055, "upper", rb=0.055, sides=6)                                       # the signal yard
    if fine:
        m.box((mx - 0.08, 0, yz), (0.2, 0.36, 0.3), "upper")
        for s in (-1, 1):
            m.rod((mx - 0.12, s * 2.2, yz - 0.02), (mx - 0.12, s * 2.2, yz - 0.25), 0.02, "steel", sides=4)                     # its lamps
            m.lathe((mx - 0.12, s * 2.2, yz - 0.45), Z, [(0.0, 0.07), (0.2, 0.07)], "steel", 8)
        m.lathe((mx + 0.18, 0, mz + 8.2), X, [(0.0, 0.14), (0.3, 0.14)], "steel", 10)                                      # the steaming light
        m.box((mx + 0.12, 0, mz + 8.2), (0.24, 0.2, 0.2), "upper")
    m.tub((mx, 0, mz + 10.3), 0.52, 1.0, "upper", sides=14 if fine else 6, floor="deck")                                         # the crow's nest
    if fine:
        S.ladder(m, (mx - 0.13, 0, mz + 0.3), mz + 10.3, (-1, 0, 0), wide=0.34, off=0.1)
        m.lathe((mx, 0, mz + 10.28), Z, [(0.0, 0.55), (0.06, 0.55)], "upper", 14, caps=(False, False))
    mast_head = Vector((mx, 0, mz + 14.6))
    for hand in (PORT, STBD):                                    # two shrouds a side to the deck's edge, with their rigging screws
        for sx in (0.4, -0.35):
            foot = Vector((mx + sx, hand * (h.half_at(mx + sx) - 0.12), deck(mx + sx)))
            yard.wire((mx, hand * 0.12, mz + 13.4), foot + Z * 0.45, 0.022)
            if fine:
                m.rod(foot, foot + Z * 0.46, 0.035, "steel", sides=4)
                m.box(foot + Z * 0.04, (0.18, 0.1, 0.08), "steel")

    # ---- the bridge: wheelhouse with a rounded front on the forecastle, carried down over the break to the main
    # deck; the open compass platform over it behind its curved screen; 20 mm guns on the wings; the chart house and
    # the radar lantern on its own house at the back --------------------------------------------------------------
    b0, bb, b1 = F(0.25), 12.5, F(0.366)                       # (its front, the after end of its upper part, its after end)
    BH = 3.25
    zf = deck(12.6) - 0.02                                      # (the forecastle deck at the break)
    zm = deck(10.0) - 0.02                                      # (the main deck under its after part)
    top = 7.6

    def bridge_paint(mid, n_):
        if uk and n_.x > 0.35 and mid.z < top - 0.05:
            return "upper_g"                                     # (a pale green face to her bridge)
        if uk and n_.y > 0.7 and mid.x < bb - 0.2:
            return "upper_b"                                     # (and a pale blue side to its port flank)
        return "upper"
    m.use("fore")
    yard.house(b0, bb, BH, zf, top - zf, paint=bridge_paint, r=1.95, top="deck", rail=False, walls=False, square=(False, True), steps=8 if fine else 1, part="fore")
    yard.house(bb, b1, BH, zm, top - zm, paint=bridge_paint, r=0.6, top="deck", rail=False, walls=False, square=(True, False), part="fore")
    cxr = b0 - 1.95                                             # (the middle of its front corners' round)
    if fine:
        plan_a = Model.round_rect(b0, bb, -BH, BH, 1.95, 8)
        S.plating(m, plan_a, zf + 0.1, top - 0.08, [zf + 1.28], every=1.4, skip=((bb - 0.1, bb + 0.1),))
        plan_b = Model.round_rect(bb, b1, -BH, BH, 0.6, 3)
        S.plating(m, plan_b, zm + 0.1, top - 0.08, [zm + 1.25, zf + 1.28], every=1.4, skip=((bb - 0.1, bb + 0.1),))
        # the wheelhouse windows round its front
        spots = [(b0 + 0.02, y_, 0.0) for y_ in (-0.75, -0.25, 0.25, 0.75)]
        for hand in (PORT, STBD):
            for a in (22.0, 45.0, 68.0):
                r_ = math.radians(a)
                spots.append((cxr + 1.97 * math.cos(r_), hand * (BH - 1.95 + 1.97 * math.sin(r_)), hand * a))
        for wx_, wy_, wa in spots:
            m.box((wx_, wy_, top - 0.95), (0.05, 0.42, 0.55), "glass", yaw=wa)
            m.box((wx_ - 0.01 * math.cos(math.radians(wa)), wy_ - 0.01 * math.sin(math.radians(wa)), top - 0.62), (0.05, 0.5, 0.05), "upper", yaw=wa)
        for hand in (PORT, STBD):                               # doors, scuttles, a Carley float a side
            side_paint = bridge_paint(Vector((11.0, hand * BH, zm + 1.0)), Vector((0, hand, 0)))
            m.box((13.3, hand * (BH + 0.02), zf + 0.98), (0.75, 0.05, 1.85), "door")
            m.box((13.0, hand * (BH + 0.05), zf + 1.2), (0.08, 0.04, 0.08), "steel")
            a_ = math.radians(60.0)
            at_, n_ = Vector((cxr + 1.95 * math.cos(a_), hand * (BH - 1.95 + 1.95 * math.sin(a_)), zf + 1.75)), Vector((math.cos(a_), hand * math.sin(a_), 0))
            wall_scuttle(m, at_, n_, bridge_paint(at_, n_))
            m.box((11.3, hand * (BH + 0.02), zm + 0.98), (0.75, 0.05, 1.85), "door")
            m.box((11.0, hand * (BH + 0.05), zm + 1.2), (0.08, 0.04, 0.08), "steel")
            for sx in (10.0, 9.0):
                wall_scuttle(m, (sx, hand * BH, zm + 1.75), (0, hand, 0), side_paint)
            carley(m, (9.6, hand * (BH + 0.13), zf + 1.0), (0, hand, 0), long=2.2, wide=1.05, wall_paint=side_paint)
    # the compass platform: a deck over the wheelhouse, overhanging a little, its floor of corticene
    PR, PH = 2.2, 3.5
    arc_p = [(cxr + PR * math.cos(math.radians(a)), (PH - PR) + PR * math.sin(math.radians(a))) for a in range(90, -1, -10)]
    arc_s = [(cxr + PR * math.cos(math.radians(a)), -(PH - PR) - PR * math.sin(math.radians(a))) for a in range(0, 91, 10)]
    plan = [(b1 - 0.05, PH)] + arc_p + arc_s + [(b1 - 0.05, -PH)]
    m.prism(plan, top, top + 0.3, "upper", top_paint="lino")
    zp = top + 0.3
    # the wings, each with a 20 mm gun in its tub at the end
    for hand in (PORT, STBD):
        wy = hand * 4.05
        m.prism(Model.round_rect(12.85, 11.05, hand * 3.3, wy + hand * 0.85, 0.7, 3 if fine else 1), top, zp, "upper", top_paint="lino")
        m.tub((11.95, wy, zp), 0.8, 1.1, "upper", sides=16 if fine else 8, floor="lino")
        m.rod((11.95, hand * (BH + 0.02), top - 1.4), (11.95, wy + hand * 0.4, top - 0.02), 0.07, "upper", sides=6)                   # its bracket
    if fine:
        # the screen round the front of the platform, with a lip of glass over it; open at the wings
        line = [(12.75, PH)] + arc_p + arc_s + [(12.75, -PH)]
        S.bulwark(m, line, zp, zp + 1.22, 0.06, "upper", lip=0.06)
        S.plating_line(m, line, zp + 0.05, zp + 1.0, [zp + 0.62], every=1.25)
        S.bulwark(m, [(q[0], q[1]) for q in line[1:-1]], zp + 1.22, zp + 1.4, 0.025, "glass")
        for hand in (PORT, STBD):                               # the signal lamps on the screen's ends, a sounding machine on each wing
            m.lathe((12.8, hand * PH, zp + 1.25), Z, [(0.0, 0.05), (0.2, 0.05)], "steel", 6)
            m.lathe((12.8, hand * PH, zp + 1.45), X, [(0.0, 0.14), (0.32, 0.16), (0.36, 0.12)], "steel", 10)
            m.box((12.6, hand * 4.1, zp + 0.4), (0.4, 0.3, 0.8), "upper")
        # the binnacle and its voice pipes
        m.lathe((cxr + 0.6, 0, zp), Z, [(0.0, 0.25), (0.9, 0.18), (0.95, 0.27), (1.15, 0.27), (1.3, 0.12)], "brass", 12)
        m.box((cxr + 0.6, 0, zp + 0.9), (0.18, 0.75, 0.18), "upper")
        for s in (-0.5, 0.5):
            m.rod((cxr + 1.6, s, zp), (cxr + 1.6, s, zp + 1.05), 0.045, "brass", sides=6)
            m.lathe((cxr + 1.6, s, zp + 1.05), X * -1, [(0.0, 0.045), (0.12, 0.1)], "brass", 8, caps=(False, False))
        # rails along the platform's open after part, a ladder up from the main deck each side
        for hand in (PORT, STBD):
            S.railing(m, [(12.65, hand * (PH - 0.05), zp), (b1 + 0.15, hand * (PH - 0.05), zp), (b1 + 0.15, hand * 2.7, zp)], high=1.0, every=1.5)
            S.railing(m, [(b1 + 0.15, hand * 1.8, zp), (b1 + 0.15, hand * 1.3, zp)], high=1.0, every=1.5)
            S.ladder(m, (b1, hand * 2.25, zm), zp, (-1, 0, 0), wide=0.45)
    # the chart house, a searchlight on its roof
    ct = yard.house(11.7, 10.45, 1.3, zp, 1.7, r=0.25, rail=False, walls=False, part="fore")
    if fine:
        for hand in (PORT, STBD):
            m.box((11.1, hand * 1.32, zp + 1.15), (0.6, 0.05, 0.45), "glass")
        yard.searchlight(11.1, 0.0, ct, r=0.25, facing=(1, 0, 0.05))
        m.lathe((10.6, 0.55, ct), Z, [(0.0, 0.03), (1.4, 0.025)], "upper", 5)                                  # a whip aerial for her radio telephone
    # the Type 271 lantern on its own house at the back of the bridge: a glazed drum with a domed roof. It does not
    # turn (the aerial inside it did); a part of its own so that a ship of 1940, which had none, can leave it off.
    lx = 9.25
    rn = m.part("radar.1", "fore", (lx, 0, 9.4), kind="fixed",
                note="the Type 271 radar lantern (fitted from 1941-09: her file's `fits`): a glazed drum that does not turn; leave it out for a ship of 1940")
    m.use("fore")
    lh = yard.house(10.35, 8.15, 1.15, zp, 9.4 - zp, r=0.25, rail=False, walls=False, part="fore", top="deck")
    if fine:
        S.plating(m, Model.round_rect(10.35, 8.15, -1.15, 1.15, 0.25, 3), zp + 0.1, lh - 0.06, [zp + 0.75], every=1.1)
        m.box((9.25, -1.17, zp + 0.92), (0.65, 0.05, 1.35), "door")
        wall_scuttle(m, (9.25, 1.15, zp + 0.95), (0, 1, 0), "upper", r=0.14)
    m.use(rn)
    m.lathe((lx, 0, lh), Z, [(0.0, 1.0), (0.34, 1.0)], "upper", 24 if fine else 10, caps=(True, False))
    m.lathe((lx, 0, lh + 0.34), Z, [(0.0, 0.97), (1.62, 0.97)], "glass", 24 if fine else 10, caps=(False, False))
    m.lathe((lx, 0, lh + 1.96), Z, [(0.0, 1.0), (0.32, 1.0), (0.36, 1.03), (0.42, 0.9), (0.5, 0.68), (0.56, 0.38), (0.6, 0.1)], "upper", 24 if fine else 10, caps=(False, True))
    if fine:
        for k in range(10):                                     # the frame's posts between the panes
            a = 2 * math.pi * (k + 0.5) / 10
            c = Vector((lx + math.cos(a) * 0.99, math.sin(a) * 0.99, 0))
            m.rod(c + Z * (lh + 0.3), c + Z * (lh + 2.0), 0.035, "upper", sides=4)
        m.lathe((lx, 0, lh + 1.15), Z, [(0.0, 0.99), (0.05, 0.99)], "upper", 24, caps=(False, False))     # the middle bar
        m.lathe((lx, 0, lh + 2.55), Z, [(0.0, 0.08), (0.18, 0.06), (0.2, 0.1)], "upper", 8)               # the vent on its crown
        m.use("fore")
        S.railing(m, [(10.3, 1.1, lh), (10.3, -1.1, lh)], high=0.8, every=1.1)
    m.use("fore")
    yard.fire_points.append((12.0, 0.0, top))
    # her two 20 mm guns, each in its tub on a bridge wing, its curved shield before it
    for hand in (PORT, STBD):
        oerlikon(yard, 11.95, hand * 4.05, zp, hand * 70.0, fine)

    # ---- the forecastle's after end, where her deck steps down to the waist --------------------------------
    m.use("fore")
    hb_ = h.half_at(12.4) - 0.05
    for hand in (PORT, STBD):
        y0, y1 = hand * BH, hand * hb_
        m.box((12.44, (y0 + y1) / 2, (zm + zf) / 2 + 0.05), (0.12, abs(y1 - y0), zf - zm + 0.1), "upper")
        if fine:
            m.box((12.36, hand * 3.75, zm + 0.97), (0.05, 0.72, 1.85), "door")
            m.box((12.33, hand * 3.5, zm + 1.2), (0.04, 0.08, 0.08), "steel")
            inclined_ladder(m, (11.0, hand * 4.42, zm), (12.38, hand * 4.42, zf), wide=0.55)
            S.railing(m, [(12.55, hand * 3.35, zf), (12.55, hand * 4.05, zf)], high=1.0, every=1.0)
    yard.rails(12.65, F(0.03), inset=0.2, every=1.7, high=1.0)                                                # the guard rail along the forecastle's edge

    # ---- amidships: the galley and boiler-room casing with the funnel on it, cowls, the boats on their davits ----
    d0, d1 = F(0.378), 0.9
    Z0 = deck(4.0) - 0.02

    def house_paint(mid, n_):
        return "upper_b" if (uk and n_.y > 0.7) else "upper"
    dt = yard.house(d0, d1, 2.5, Z0, 2.2, paint=house_paint, r=0.5, rail=False, walls=False, part="fore")
    if fine:
        S.plating(m, Model.round_rect(d0, d1, -2.5, 2.5, 0.5, 3), Z0 + 0.1, dt - 0.06, [Z0 + 1.1], every=1.3)
        for hand in (PORT, STBD):                               # a door and two scuttles in each side, a Carley float
            paint_ = house_paint(Vector((4.0, hand * 2.5, Z0 + 1.0)), Vector((0, hand, 0)))
            m.box((4.9, hand * 2.52, Z0 + 1.0), (0.75, 0.05, 1.85), "door")
            m.box((4.6, hand * 2.55, Z0 + 1.25), (0.08, 0.04, 0.08), "steel")
            for sx in (2.4, 3.5):
                wall_scuttle(m, (sx, hand * 2.5, Z0 + 1.5), (0, hand, 0), paint_)
    fx = F(0.46)
    funnel(yard, fx, dt, 6.5, 2.3, 1.9, 0.07, uk)
    yard.fire_points.append((fx + 2.0, 0.0, dt))
    for cx_, cy_, hh, fac in ((d0 - 0.6, 3.35, 2.1, 0.0), (d0 - 2.3, 3.4, 1.7, 0.0)):
        for hand in (PORT, STBD):
            cowl_vent(yard, cx_, hand * cy_, deck_at(cx_, cy_) - 0.02, hh, 0.27, fac)
            feet.append((cx_, hand * cy_, 0.22, 0.25))
    for hand in (PORT, STBD):
        cowl_vent(yard, fx + 2.1, hand * 1.4, dt, 1.5, 0.27, 0.0)
        cowl_vent(yard, -1.5, hand * 3.2, deck_at(-1.5, 3.2) - 0.02, 1.8, 0.27, 180.0)
        feet.append((-1.5, hand * 3.2, 0.22, 0.25))
    whaler_dinghy(yard, fine)

    # ---- the engine-room casing with its skylights, the 2-pounder's bandstand over its after end -----------
    e0, e1 = -0.4, -10.2
    Ze = deck(-5.0) - 0.02
    et = MER.house(yard, e0, e1, 2.25, Ze, 1.6, r=0.4, rail=False)
    for sx_ in (-3.6, -6.8):
        m_ = yard.on(sx_)
        m_.box((sx_, 0, et + 0.18), (1.7, 1.5, 0.36), "upper")
        if fine:
            for hand in (PORT, STBD):
                plate(m_, [Vector((sx_ + 0.8, hand * 0.05, et + 0.62)), Vector((sx_ - 0.8, hand * 0.05, et + 0.62)),
                           Vector((sx_ - 0.8, hand * 0.72, et + 0.36)), Vector((sx_ + 0.8, hand * 0.72, et + 0.36))], 0.03, "glass")
                for k in range(5):
                    bx_ = sx_ - 0.8 + k * 0.4
                    m_.rod((bx_, hand * 0.05, et + 0.65), (bx_, hand * 0.74, et + 0.38), 0.018, "steel", sides=3)
            m_.rod((sx_ + 0.82, 0, et + 0.64), (sx_ - 0.82, 0, et + 0.64), 0.03, "upper", sides=4)
        else:
            m_.box((sx_, 0, et + 0.45), (1.6, 1.2, 0.2), "glass")
    for vx_ in (-1.4, -8.6):
        for hand in (PORT, STBD):
            mushroom(yard, vx_, hand * 1.4, et, r=0.26, high=0.75)
    CF = (-6.45, Ze + 0.86)                                     # (a Carley float a side, on the casing's flat side clear of its weeps)
    if fine:
        m.use(yard.half(CF[0]))
        for hand in (PORT, STBD):
            carley(m, (CF[0], hand * (2.25 + 0.13), CF[1]), (0, hand, 0), long=2.0, wide=1.0)
    yard.fire_points.append((-5.0, 0.0, et))
    px = F(0.675)
    pz = 5.0
    m.use("aft")
    m.lathe((px, 0, pz - 0.14), Z, [(0.0, 1.6), (0.14, 1.6)], "upper", 28 if fine else 10, caps=(True, False))
    m.disc((px, 0, pz), Z, 1.6, "deck", 28 if fine else 10)
    for sx_, sy_ in ((1.05, 1.05), (1.05, -1.05), (-1.05, 1.05), (-1.05, -1.05)):
        foot_z = et if px + sx_ > e1 + 0.1 else deck_at(px + sx_, sy_)
        m.rod((px + sx_, sy_, foot_z - 0.02), (px + sx_, sy_, pz - 0.13), 0.08, "upper", sides=16 if fine else 4)
        if px + sx_ <= e1 + 0.1:
            feet.append((px + sx_, sy_, 0.12, 0.22))
    if fine:
        for sy_ in (1.05, -1.05):
            m.rod((px - 1.05, sy_, deck(px - 1.05) + 0.3), (px - 1.05, -sy_, pz - 0.5), 0.04, "upper", sides=4)
        ring_ = [(px + 1.52 * math.cos(math.radians(a)), 1.52 * math.sin(math.radians(a)), pz) for a in range(-60, 271, 30)]
        S.railing(m, ring_, high=1.0, every=0.9)
        inclined_ladder(m, (px - 0.25, -3.05, deck(px)), (px - 0.25, -1.52, pz), wide=0.5)
        m.box((px + 0.95, 0.55, pz + 0.4), (0.5, 0.8, 0.8), "upper")                                       # a ready-use locker on the bandstand
        m.box((px + 0.95, 0.55, pz + 0.825), (0.54, 0.84, 0.05), "upper")                                  # its lid,
        m.rod((px + 1.2, 0.17, pz + 0.8), (px + 1.2, 0.93, pz + 0.8), 0.018, "upper", sides=6)               # the lid's hinge,
        for s_ in (-0.22, 0.22):                                                                            # and its hasps
            m.box((px + 0.695, 0.55 + s_, pz + 0.74), (0.02, 0.05, 0.12), "steel")
            m.rod((px + 0.69, 0.55 + s_, pz + 0.69), (px + 0.67, 0.55 + s_, pz + 0.69), 0.012, "steel", sides=4)
    tn, gn = pom_pom(m, yard, px, pz, fine)
    mains.append((tn, [gn], px, True))
    yard.fire_points.append((px, 0.0, pz))

    # ---- the after deckhouse (steering gear), the depth charges: throwers, racks, rails over the stern -----
    a0, a1 = F(0.706), F(0.76)
    za = deck(a0) - 0.02
    at = yard.house(a0, a1, 1.75, za, 2.0, paint=(lambda mid, n_: "upper_g" if (uk and n_.y < -0.7) else "upper"), r=0.4, rail=False, part="aft")
    if fine:
        S.plating(m, Model.round_rect(a0, a1, -1.75, 1.75, 0.4, 3), za + 0.1, at - 0.06, [za + 1.0], every=1.2)
        m.box((a0 + 0.02, 0.6, za + 0.95), (0.05, 0.7, 1.8), "door")
        for hand in (PORT, STBD):
            wall_scuttle(m, ((a0 + a1) / 2, hand * 1.75, za + 1.35), (0, hand, 0), "upper_g" if (uk and hand == STBD) else "upper")
        S.railing(m, [(a0 - 0.15, 1.6, at), (a1 + 0.15, 1.6, at), (a1 + 0.15, -1.6, at), (a0 - 0.15, -1.6, at)], high=0.9, every=1.4)
    t_fore, t_aft = F(0.79), F(0.85)
    for hand in (PORT, STBD):
        for k, tx in enumerate((t_aft, t_fore)):
            thrower(yard, tx, hand, "depth.thrower." + ("port" if hand == PORT else "starboard") + ("" if k == 0 else ".2"), fine)
        for r0, r1 in ((t_fore - 0.75, t_aft + 0.75), (t_aft - 0.75, t_aft - 3.1)):
            rack(yard, r0, r1, hand, fine)
    rails_(yard, fine)
    for hand in (PORT, STBD):                                   # smoke floats in their rack on the stern
        sx_, sy_ = F(0.905), hand * 2.35
        m_ = yard.on(sx_)
        m_.box((sx_, sy_, deck(sx_) + 0.06), (1.1, 0.45, 0.12), "upper")
        for k in range(3 if fine else 1):
            m_.lathe((sx_ - 0.36 + k * 0.36, sy_, deck(sx_) + 0.12), Z, [(0.0, 0.15), (0.55, 0.15)], "steel", 10 if fine else 5)
    yard.fire_points.append((F(0.82), 0.0, deck(F(0.82)) + 0.5))

    # ---- bulwarks along the waist and quarterdeck (gaps where the throwers fire), rails round the stern ----
    gaps = [(t_fore + 0.6, t_fore - 0.6), (t_aft + 0.6, t_aft - 0.6)]
    runs, x_ = [], 12.42
    for g0, g1 in gaps:
        runs.append((x_, g0))
        x_ = g1
    runs.append((x_, -27.2))
    ports = []
    for hand in (PORT, STBD):
        for r0, r1 in runs:
            waist_bulwark(yard, us, r0, r1, hand, fine, ports=ports)
    yard.rails(F(0.985), -27.0, inset=0.2, every=1.4, high=1.0)
    for bx_, by in ((10.6, 4.35), (-4.4, 4.35), (F(0.885), 1.9)):
        for hand in (PORT, STBD):
            y_ = hand * min(by, h.half_at(bx_) - 0.6)
            bitts(yard, bx_, y_, deck_at(bx_, y_) - 0.02, k=0.7)
            feet.append((bx_, y_, 0.62, 0.3))
    m.use("aft")
    zh_ = deck_at(F(0.775), 0.0) - 0.02
    m.box((F(0.775), 0, zh_ + 0.2), (1.0, 1.0, 0.4), "upper")                                                # a hatch on the quarterdeck
    m.box((F(0.775), 0, zh_ + 0.43), (1.06, 1.06, 0.06), "deck")
    feet.append((F(0.775), 0.0, 0.52, 0.52))

    # ---- staffs, rigging, her scuttles, her one screw and rudder ------------------------------------------
    ex = F(0.994)
    m.use("aft")
    m.rod((ex, 0, deck(ex) - 0.05), (ex - 0.35, 0, deck(ex) + 4.0), 0.05, "upper", rb=0.035, sides=6)
    m.socket("ensign", (ex - 0.33, 0, deck(ex) + 3.8), (-1, 0, 0), "aft", "the White Ensign flies from the staff on her stern")
    # the forestay, from the masthead down to an eye plate on her stem head (the jackstaff stands clear of it), set up
    # with a rigging screw there as the shrouds are
    stay_foot = Vector((jx - 0.1, 0.0, deck_at(jx - 0.1, 0.0) + 0.02))
    stay_dir = (mast_head + Z * 0.3 - stay_foot).normalized()
    yard.wire(mast_head + Z * 0.3, stay_foot + stay_dir * 0.5, 0.02)
    if fine:
        m.use("fore")
        m.box(stay_foot + Z * 0.02, (0.22, 0.12, 0.05), "steel")
        m.rod(stay_foot + Z * 0.03, stay_foot + stay_dir * 0.12, 0.025, "steel", sides=6)
        m.rod(stay_foot + stay_dir * 0.12, stay_foot + stay_dir * 0.5, 0.035, "steel", sides=8)
    m.use("aft")
    def scuttles(x_hi, x_lo, drop, every):
        """A row of scuttles each side, so far below the deck's edge: the glass in a rim proud of her side, a rigol
        over it to shed the water off her side, both in the paint of the panel they are cut through."""
        if not fine:
            return
        x = x_hi
        while x >= x_lo - 1e-6:
            for hand in (PORT, STBD):
                z = deck(x) - drop
                if z < 1.4:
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
    holes = []
    scuttles(F(0.08), F(0.29), 0.95, 1.55)
    scuttles(F(0.11), F(0.28), 3.35, 1.9)
    scuttles(F(0.71), F(0.86), 1.05, 2.1)
    screw_and_rudder(yard, fine)

    # ---- her pennant number on both bows --------------------------------------------------------------------
    if uk:
        pennant(m, yard, PENNANT, F(0.17), 1.3, 1.95, fine)

    # ---- her side's plating: strakes scribed along her (by height, with her sheer), their butts staggered strake by
    # strake every five or six metres, a faint row of rivets beside every seam; each in a shade of the paint it lies
    # on, a tenth darker, so that it shows close to and is gone from the battle's distance
    ub = h.u_of(BX)
    SEAMS = ((-1.5, False), (-0.4, False), (0.6, True))          # (how far over the waist's sheer line; the last on the forecastle only)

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
        return any(hd_ == hand and abs(hx - x) < gap and z0 - 0.42 < hz < z1 + 0.42 for hx, hz, hd_ in holes)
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
            for x in [-27.4 + 0.4 * (hand > 0) + 2.8 * i for i in range(21)]:
                zl, zd = h.waist_z(x), h.deck_z(x)
                bounds = [ZB] + [zl + off for off, fc in SEAMS if (not fc or x > h.step_at)] + [zd]
                for j in range(len(bounds) - 1):
                    if (int(round((x + 27.4) / 2.8)) + j) % 2:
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

    # ---- weathering. The Atlantic's Flowers were the most rust-streaked ships of the war: broad fans of rust from her
    # hawse pipes and anchors, runs from her forecastle's knuckle and its break, from every freeing port and most of her
    # scuppers, from under her depth-charge racks, her throwers and her stern's fairleads, and from under her
    # scuttles; salt dried in soft tongues where her panels' colour can show it (on her white it cannot)
    avoid = []                                                   # (her pennant's letters: no weep runs under them)

    # the dark band where the sea washes her, over her boot topping (the submarine's: dark and dirty, not orange; the
    # weeps carry the bright rust down into it). Its top lies 0.25 to 0.9 m over the boot topping and comes in over a
    # third of a metre; its strength goes along her in stretches of four to eight metres, heaviest in her forward fifth
    # under the bow wave's crest and the hawse fans, and over her quarter where the stern wave climbs her, faint along
    # her waist and run, where some stretches are nearly clean to the boot topping. It is worked out at her side's own
    # rows and taken straight between them, as her skin shows it, so that what lies on her (a ribbon's edge, a seam)
    # carries exactly what the skin under it shows
    def band_seed(hand):
        return 3.1 if hand > 0 else 7.7

    def band_along(x, seed):
        fwd = smooth((x - 12.5) / 7.5)
        aft = smooth((-22.5 - x) / 5.0)
        base = 0.4 + 0.6 * max(fwd, 0.85 * aft)
        g = min(1.0, max(0.0, 0.5 + 1.6 * noise.noise(Vector((x * 0.16, seed, 17.0)))))
        return min(1.0, max(0.22, base * (0.7 + 0.6 * g)))

    def band_ramp(x, dz, seed):
        reach_ = min(0.9, max(0.25, 0.6 + 0.5 * noise.noise(Vector((x * 0.19, seed, 11.0))) + 0.22 * noise.noise(Vector((x * 0.55, seed, 13.0)))))
        return min(1.0, max(0.0, (reach_ - dz) / 0.33))

    def band_at(x, z, seed):
        along = band_along(x, seed)
        if z <= ZB:
            return along
        u0 = h.u_of(x)
        u = h.u_of(x - h.lean(u0) * min(1.0, max(0.0, z / max(h.deck_z(x), 0.5))) ** 1.3)
        lo, vlo = ZB, band_ramp(x, 0.0, seed)
        for r in h.rows_z(u):
            vr = band_ramp(x, r - ZB, seed)
            if z <= r:
                return along * (vlo + (vr - vlo) * (z - lo) / max(r - lo, 1e-6))
            if vr <= 0.0:
                return 0.0
            lo, vlo = r, vr
        return 0.0

    def clear_of(x0_, x1_, z_top, z_bot, hand):
        """How far down a weep from z_top may run before it would reach something that must not be under it."""
        for ax0, ax1, az0, az1, ah in avoid:
            if ah == hand and ax0 < max(x0_, x1_) and min(x0_, x1_) < ax1 and az0 < z_top:
                if z_top < az1 + 0.05:
                    return z_top
                z_bot = max(z_bot, az1 + 0.05)
        return z_bot

    def weep(x_, z_top, hand, long, wide, rust=0.0, salt=0.0, slant=0.0, core_dark=0.7):
        """A weep (`streak`) that stops short of what must not be under it (`avoid`)."""
        z_bot = clear_of(x_ - wide - slant * long, x_ + wide, z_top, z_top - long, hand)
        if z_top - z_bot < 0.15:
            return False
        if z_bot > z_top - long + 1e-6:
            long = z_top - z_bot
            return streak(x_, z_top, hand, long, wide, rust, salt, floor=z_bot - 0.001, core_dark=core_dark, slant=slant)
        return streak(x_, z_top, hand, long, wide, rust, salt, core_dark=core_dark, slant=slant)
    def fan(p, hand, rust=1.0):
        """The rust from a hawse pipe and the anchor housed in it: one broad tongue from under the hawse's lip, solid
        at its head and parting lower down into strands of unlike strength, into the band over her boot topping. Its
        edges are straight: the fore one keeps clear of her raked stem, the after one runs a little further aft, so
        its strands run straight and only a little aft as they fall. It is laid as one piece on her side's own net:
        a column at every frame it crosses and four between, a row at each of her side's rows (and one at its head),
        so that every one of its triangles lies within one face of her skin and no ridge of the skin stands through
        it. Its strands lie close without two weeps overlapping; no weep is laid over it (`blocked`)."""
        z0, span = p.z - 0.3, p.z - 0.3 - ZB

        stems = {}

        def stem_x(z):
            """How far forward her side reaches at height z (her stem there)."""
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
            return p.x - 0.4 - 0.5 * dz_, min(p.x + 0.3 - 0.36 * dz_, stem_x(z) - 0.5)    # (its after edge, its fore edge)
        fr = [u for u in us if u > 0.6]

        def at_frame(u, r):
            """The point of her skin on frame u at its row r (-1: the top of her boot topping)."""
            z = ZB if r < 0 else h.rows_z(u)[r]
            return h.point(u, z / zdeck(u), hand)

        def at(u, r, tz=None):
            """Her skin's point at u (between two frames, on the straight edge between them) on row r, or a share tz of
            the way from row r up to row r + 1."""
            i = max(0, min(len(fr) - 2, max(k for k in range(len(fr)) if fr[k] <= u + 1e-12) if u >= fr[0] else 0))
            ua, ub_ = fr[i], fr[i + 1]
            s_ = min(max((u - ua) / (ub_ - ua), 0.0), 1.0)

            def on(uu):
                q_ = at_frame(uu, r)
                return q_ if tz is None else q_.lerp(at_frame(uu, r + 1), tz)
            return on(ua).lerp(on(ub_), s_)
        # its rows: the head, a share of the way up between two of her rows, then every row below it to the boot top
        um = h.u_of(p.x - 0.8)
        rz = h.rows_z(um)
        rh = max(r for r in range(len(rz)) if rz[r] < z0)
        tz = (z0 - rz[rh]) / (rz[rh + 1] - rz[rh]) if rh + 1 < len(rz) else 0.0
        rows_ = [(rh, tz)] + [(r, None) for r in range(rh, -2, -1)]
        # its columns: every frame from just aft of its after edge to just forward of its fore edge, four between
        lo_, hi_ = 1.0, -1.0
        for r, t_ in rows_:
            for u in [fr[0] + (1.0 - fr[0]) * i / 199 for i in range(200)]:
                q_ = at(u, r, t_)
                e0, e1 = edges(q_.z)
                if e0 - 0.2 <= q_.x <= e1 + 0.2:
                    lo_, hi_ = min(lo_, u), max(hi_, u)
        ia = max(0, max(k for k in range(len(fr)) if fr[k] <= lo_) - 0)
        ib = min(len(fr) - 1, min(k for k in range(len(fr)) if fr[k] >= hi_))
        cols = []
        for k in range(ia, ib):
            for j in range(4):
                cols.append(fr[k] + (fr[k + 1] - fr[k]) * j / 4.0)
        cols.append(fr[ib])
        grid = [[at(u, r, t_) for r, t_ in rows_] for u in cols]
        normals = [h.side(sum(edges(q_.z)) * 0.5, q_.z, hand)[1] for q_ in grid[len(grid) // 2]]
        got = yard.on(p.x).bands(grid, normals, "hull", 0.016)
        # (where it lies, row by row, for the weeps that must keep off it)
        extent = sorted((min(line[k].z for line in got), min(line[k].x for line in got), max(line[k].x for line in got)) for k in range(len(rows_)))

        def bounds(z):
            for (za, a0, a1), (zb, b0, b1) in zip(extent, extent[1:]):
                if za <= z <= zb:
                    return min(a0, b0), max(a1, b1)
            return min(e[1] for e in extent), max(e[2] for e in extent)
        blocked[hand].append((z0 + 0.05, ZB, bounds))
        phase, waves = rng.uniform(0.0, 6.28), rng.uniform(2.3, 2.8)          # (two or three broad strands, unlike in strength)
        jit = [rng.uniform(0.8, 1.0) for _ in range(9)]

        def strand(q):
            j_ = min(max(q, 0.0), 1.0) * 8.0
            k_ = min(int(j_), 7)
            w_ = jit[k_] + (jit[k_ + 1] - jit[k_]) * (j_ - k_)
            return max(0.12, 0.58 + 0.42 * math.sin(6.28 * waves * q + phase)) * w_
        for line in got:
            for v_ in line:
                dz = max(0.0, z0 - v_.z)
                e0, e1 = edges(v_.z)
                q = (v_.x - e0) / max(e1 - e0, 0.05)
                inside = smooth(min(q, 1.0 - q) / 0.14) if 0.0 < q < 1.0 else 0.0
                sep = smooth(dz / 2.0)                                # (solid at its head, in strands below)
                fade = (0.7 + 0.3 * max(0.0, 1.0 - dz / span) ** 0.8) * min(1.0, dz / 0.35)
                st = strand(q)
                val = rust * fade * ((1.0 - sep) + sep * st) * inside
                stains[_key(v_)] = val
                dark[_key(v_)] = val * (0.6 * (1.0 - sep) + sep * (0.3 + 0.32 * smooth((st - 0.45) / 0.3)))
        note_foot(("side", hand), got)
    if fine and uk:
        xc_ = F(0.17)
        for hand in (PORT, STBD):
            avoid.append((xc_ - 2.6, xc_ + 2.6, h.deck_z(xc_) - 2.7, h.deck_z(xc_) - 1.2, hand))
    if fine:
        for (p, n, down, along), hand in zip(hawse, (PORT, STBD)):
            # the fan from the hawse (`fan`), and short runs aft of it where the cable and the anchor's flukes chafe
            # her flare
            fan(p, hand)
            for d in (-2.5, -3.2):
                weep(p.x + d, p.z + rng.uniform(-0.5, 0.3), hand, rng.uniform(0.8, 1.6), 0.15, rust=rng.uniform(0.55, 0.8), slant=0.08)
        for hand in (PORT, STBD):
            # the break of her forecastle: water off both decks runs down here
            for x, z_, long_ in ((12.0, h.deck_z(12.0) - 0.04, 1.9), (13.05, h.deck_z(13.05) - 0.04, 2.9), (13.0, h.waist_z(13.0) + 0.1, 1.9)):
                weep(x, z_, hand, long_, 0.24, rust=1.0)
            # the throwers fire through gaps in her bulwark, and the deck's water pours out there; under her racks
            for tx in (t_fore, t_aft):
                for d in (-0.28, 0.3):
                    weep(tx + d, h.deck_z(tx + d) - 0.02, hand, rng.uniform(1.3, 2.3), 0.25, rust=1.0)
            for r0, r1 in ((t_fore - 0.75, t_aft + 0.75), (t_aft - 0.75, t_aft - 3.1)):
                for _ in range(2):
                    x = rng.uniform(r1 + 0.3, r0 - 0.3)
                    weep(x, h.deck_z(x) - 0.03, hand, rng.uniform(0.8, 2.2), rng.uniform(0.16, 0.24), rust=rng.uniform(0.75, 1.0))
            for x in (-26.4, -27.3):                              # (her stern's fairleads)
                weep(x + rng.uniform(-0.2, 0.2), h.deck_z(x) - 0.05, hand, rng.uniform(1.0, 1.7), 0.2, rust=0.9)
        for x, hand in ports:                                    # every freeing port
            weep(x + rng.uniform(-0.12, 0.12), h.deck_z(x) - 0.02, hand, rng.uniform(0.8, 2.4), rng.uniform(0.2, 0.3), rust=rng.uniform(0.75, 1.0))
        # her scuppers: dark slots at the deck's edge, unevenly spaced (some in pairs, some long gaps); most weep, no two
        # alike, a few forking; the long ones run into the band at her waterline
        x = 11.3
        while x > -26.5:
            near_port = any(abs(x - px_) < 0.55 for px_, _ in ports)
            if not near_port and not any(g1 - 0.25 < x < g0 + 0.25 for g0, g1 in gaps):
                for hand in (PORT, STBD):
                    zd = h.deck_z(x)
                    pp, nn = h.side(x, zd - 0.16, hand)
                    S.slot(yard.on(x), pp, nn, 0.3, 0.09, lift=0.012)
                    if rng.random() < 0.78:
                        long_ = 0.3 + 2.7 * rng.random() ** 1.3
                        wide_ = min(0.2 + 0.18 * rng.random(), 0.14 + 0.14 * long_)
                        rust_ = rng.uniform(0.6, 1.0)
                        x_ = x + rng.uniform(-0.05, 0.05)
                        if weep(x_, zd - 0.22, hand, long_, wide_, rust=rust_) and long_ > 1.3 and rng.random() < 0.35:
                            s_ = rng.choice((-1.0, 1.0))
                            weep(x_ + s_ * (wide_ * 0.55 + 0.16), zd - 0.22 - long_ * 0.3, hand, long_ * 0.6, wide_ * 0.5, rust=rust_ * 0.8)
            r_ = rng.random()
            x -= 1.0 if r_ < 0.25 else (rng.uniform(4.5, 6.0) if r_ > 0.85 else rng.uniform(1.7, 3.3))
        # her forecastle's knuckle: runs from the deck's edge between the scuttles, every three to five metres
        for hand in (PORT, STBD):
            x = 13.7 + rng.uniform(0.0, 0.6)
            while x < 27.6:
                if not holes_near(x, h.deck_z(x) - 1.2, h.deck_z(x), hand, gap=0.55):
                    weep(x, h.deck_z(x) - 0.03, hand, rng.uniform(0.8, 3.0), rng.uniform(0.18, 0.3), rust=rng.uniform(0.65, 1.0), slant=0.08 * smooth((x - 24.0) / 4.0))
                x += rng.uniform(1.2, 2.8)
        # under her scuttles: about half of them, short and long
        for x, z, hand in holes:
            if rng.random() < 0.55:
                weep(x + rng.uniform(-0.04, 0.04), z - 0.27, hand, rng.uniform(0.3, 1.7), rng.uniform(0.1, 0.17), rust=rng.uniform(0.45, 0.85),
                     slant=0.08 * smooth((x - 24.0) / 4.0))
        # from her strakes' seams, where the rivets bleed: short, faint and scattered
        for hand in (PORT, STBD):
            for off, fc in SEAMS:
                x = -25.5 + rng.uniform(0.0, 2.0)
                while x < 27.0:
                    if (not fc or x > h.step_at + 0.5) and abs(x - BX) > 1.5 and rng.random() < 0.55:
                        zt_ = h.waist_z(x) + off - 0.04
                        if ZB + 0.4 < zt_ < h.deck_z(x) - 0.3:
                            weep(x, zt_, hand, rng.uniform(0.3, 1.4), rng.uniform(0.12, 0.2), rust=rng.uniform(0.4, 0.7), slant=0.08 * smooth((x - 24.0) / 4.0))
                    x += rng.uniform(1.4, 4.0)
        # the band's top edge, ragged: short broad tongues of it licking up her side between the feet of her weeps,
        # strongest where the band is (ribbons on her own rows, not a finer grain in her skin's weather)
        for hand in (PORT, STBD):
            x = -27.2 + rng.uniform(0.0, 1.2)
            while x < 27.8:
                al = band_along(x, band_seed(hand))
                zt_ = ZB + rng.uniform(0.8, 1.5)
                wd_ = rng.uniform(0.22, 0.4)
                rs_ = min(0.66, (0.46 + 0.14 * rng.random()) * max(al, 0.5) * 1.3)
                if al > 0.3:
                    streak(x, zt_, hand, zt_ - ZB, wd_, rust=rs_, core_dark=0.85, rise=True, edge_dark=0.75)
                x += rng.uniform(0.8, 2.4)
        # salt: soft tongues down from the top of each panel, where her blue and green can show it
        for hand in (PORT, STBD):
            for (x0, s0), (x1, s1), k, paint_ in panels[hand]:
                x = x1 + max(0.0, s1) * 3.0 + rng.uniform(0.5, 1.4)
                while x < x0 + min(0.0, s0) * 3.0 - 0.9:
                    u_ = uw(x, h.deck_z(x) * 0.5, hand)[0]
                    zt_ = h.rows_z(u_)[k] - 0.04
                    if zt_ - ZB > 1.7:                       # (and ending above the rust of her waterline)
                        weep(x, zt_, hand, rng.uniform(0.6, min(1.8, zt_ - ZB - 1.1)), rng.uniform(0.25, 0.4), salt=rng.uniform(0.4, 0.65))
                    x += rng.uniform(1.2, 2.6)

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
        blocks = [("box", 8.3, 15.7, -3.35, 3.35), ("disc", gx, 0.0, 1.95), ("box", wx - 0.7, wx + 0.7, -1.2, 1.2), ("box", 0.85, 8.95, -2.55, 2.55),
                  ("box", e1 - 0.1, e0 + 0.1, -2.3, 2.3), ("box", a1 - 0.1, a0 + 0.1, -1.8, 1.8), ("box", -31.0, -25.0, -1.6, 1.6),
                  ("box", hx_ - 0.6, hx_ + 0.6, -0.65, 0.65), ("box", F(0.775) - 0.6, F(0.775) + 0.6, -0.6, 0.6), ("disc", mx, 0.0, 0.35)]
        blocks += [("box", xb - 1.1, xb + 0.4, -3.1, 3.1)]
        for lx in (F(0.18), F(0.2)):
            for hand in (PORT, STBD):
                ly = hand * min(2.5, h.half_at(lx) - 0.9)
                blocks.append(("box", lx - 0.55, lx + 0.55, ly - 0.35, ly + 0.35))
        for fx_, fy_, fr_, _ in feet:
            blocks.append(("disc", fx_, fy_, fr_ + 0.05))
        # the plates' seams: along her at 1.8 m apart, across her every 6 m, staggered row by row
        for y in (-4.5, -2.7, -0.9, 0.9, 2.7, 4.5):
            xy = [(x / 4.0, y) for x in range(int(31.0 * 4), int(-29.5 * 4), -2)]
            for run in deck_runs(xy):
                m.use(yard.half(run[0][0]))
                m.strip([Vector((x, y_, deck_at(x, y_))) for x, y_ in run], [Z] * len(run), 0.012, "deck_seam", 0.006)
        for r_, (ya, yb) in enumerate(((-6.0, -4.5), (-4.5, -2.7), (-2.7, -0.9), (-0.9, 0.9), (0.9, 2.7), (2.7, 4.5), (4.5, 6.0))):
            for i in range(11):
                x = -27.0 + 6.0 * i + 3.0 * (r_ % 2)
                xy = [(x, ya + (yb - ya) * t / 6.0) for t in range(7)]
                for run in deck_runs(xy):
                    m.use(yard.half(x))
                    m.strip([Vector((x_, y_, deck_at(x_, y_))) for x_, y_ in run], [Z] * len(run), 0.012, "deck_seam", 0.006)
        # the paths her men wore: along the waist each side of her casings, round the after deckhouse to her throwers
        # and down her middle to the rails, on the forecastle from the bridge round the gun to the windlass
        for hand in (PORT, STBD):
            deck_band([(x / 2.0, hand * (4.05 if x / 2.0 > -10.4 else 3.3 - 0.06 * (-10.4 - x / 2.0))) for x in range(24, -50, -1)], 0.42, (0.05, 0.2))
            deck_band([(x / 2.0, hand * 3.25) for x in range(28, 48)], 0.4, (0.05, 0.18))
        deck_band([(x / 2.0, 0.0) for x in range(-36, -50, -1)], 0.45, (0.05, 0.18))
        # rust and dirt in her waterways: along the inside of the deck's edge, all round her
        for hand in (PORT, STBD):
            for x0_, x1_ in ((30.0, 12.7), (12.3, -29.0)):
                n_ = int((x0_ - x1_) / 0.5)
                xs_ = [x0_ - (x0_ - x1_) * t / n_ for t in range(n_ + 1)]
                xs_ = [x for x in xs_ if h.half_at(x) > 1.2]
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
                    outer = [Vector((x, hand * (h.half_at(x) - 0.36), deck_at(x, h.half_at(x) - 0.36))) for x in seg]
                    lines = [outer, [p_ - Y * hand * 0.14 for p_ in outer], [p_ - Y * hand * 0.4 for p_ in outer]]
                    lines = [[Vector((p_.x, p_.y, deck_at(p_.x, p_.y))) for p_ in line] for line in lines]
                    m.use(yard.half(seg[0]))
                    got = m.bands(lines, [Z] * len(seg), "deck", 0.008)
                    for k, x in enumerate(seg):
                        g = 0.55 + 0.45 * noise.noise(Vector((x * 0.4, hand * 3.0, 41.0)))
                        for row, share in zip(got, (1.0, 0.45, 0.0)):
                            stains[_key(row[k])], dark[_key(row[k])] = 0.42 * g * share, 0.16 * g * share
        # at the foot of every fitting on her decks
        for fx_, fy_, fr_, ext in feet:
            loops = []
            for rr in (fr_, fr_ + ext * 0.45, fr_ + ext):
                loops.append([Vector((fx_ + math.cos(2 * math.pi * k / 14) * rr, fy_ + math.sin(2 * math.pi * k / 14) * rr, 0.0)) for k in range(15)])
            loops = [[Vector((q.x, q.y, deck_at(q.x, q.y))) for q in loop] for loop in loops]
            m.use(yard.half(fx_))
            got = m.bands(loops, [Z] * 15, "deck", 0.009)
            for row, (wv, dv) in zip(got, ((0.45, 0.18), (0.16, 0.07), (0.0, 0.0))):
                for v in row:
                    stains[_key(v)], dark[_key(v)] = wv, dv
        # round her guns, on their platforms: worn by the crews' feet
        for cx_, cz_, r0_, r1_, part_ in ((gx, zt, 1.25, 1.85, "fore"), (px, pz, 0.85, 1.5, "aft")):
            loops = [[Vector((cx_ + math.cos(2 * math.pi * k / 32) * rr, math.sin(2 * math.pi * k / 32) * rr, cz_)) for k in range(33)]
                     for rr in (r0_, (r0_ + r1_) * 0.5, r1_)]
            m.use(part_)
            got = m.bands(loops, [Z] * 33, "deck", 0.008)
            for row, (wv, dv) in zip(got, ((0.0, 0.0), (0.06, 0.22), (0.0, 0.0))):
                for v in row:
                    stains[_key(v)], dark[_key(v)] = wv, dv

    # ---- her houses: rust run down their walls from scuttles, doors, the overhang of her bridge and the gutters of
    # her casings; each a ribbon on one flat of a wall, in the wall's own paint
    walls_laid = {}

    def wall_weep(x, y, hand, z_top, z_bot, wide, rust, paint, key_):
        if not fine or z_top - z_bot < 0.15:
            return
        laid_w = walls_laid.setdefault(key_, [])
        for xo, wo, zt, zb in laid_w:
            if min(z_top, zt) > max(z_bot, zb):
                wide = min(wide, abs(x - xo) - wo - 0.03)
        if wide < 0.05:
            return
        laid_w.append((x, wide, z_top, z_bot))
        n_ = 6
        zs = [z_top - (z_top - z_bot) * k / (n_ - 1) for k in range(n_)]
        m_ = yard.on(x)
        got = m_.ribbon([Vector((x, y, z)) for z in zs], [Vector((0, hand, 0))] * n_, wide, paint, 0.012, taper=shape, core=0.55)
        for k in range(n_):
            fade = (1.0 - k / (n_ - 1)) ** 0.6
            stains[_key(got[2][k])], dark[_key(got[2][k])] = rust * fade, 0.6 * rust * fade
            for j in (1, 3):
                stains[_key(got[j][k])], dark[_key(got[j][k])] = 0.8 * rust * fade, 0.2 * rust * fade
        note_foot(("wall", hand, round(abs(y), 2)), got)
    if fine:
        for hand in (PORT, STBD):
            bp = bridge_paint(Vector((11.0, hand * BH, zm + 1.0)), Vector((0, hand, 0)))
            zfoot = deck_at(10.0, BH) + 0.02
            for sx in (10.0, 9.0):
                wall_weep(sx + rng.uniform(-0.03, 0.03), hand * (BH + 0.0), hand, zm + 1.5, zfoot, 0.12, rng.uniform(0.55, 0.85), bp, ("bridge", hand))
            wall_weep(11.3 + 0.42, hand * BH, hand, zm + 1.85, zm + 0.6, 0.07, 0.6, bp, ("bridge", hand))
            for sx in (11.95, 9.55, 12.2):
                low_ = top - rng.uniform(1.0, 2.6)
                if 8.4 < sx < 10.8:                              # (down onto the Carley float, not on behind it)
                    low_ = max(low_, zf + 1.0 + 0.525 + 0.03)
                wall_weep(sx + rng.uniform(-0.05, 0.05), hand * BH, hand, top - 0.03, low_, rng.uniform(0.1, 0.16), rng.uniform(0.6, 0.9), bp, ("bridge", hand))
            cp = house_paint(Vector((4.0, hand * 2.5, Z0 + 1.0)), Vector((0, hand, 0)))
            cfoot = deck_at(3.0, 2.5) + 0.02
            for sx in (2.4, 3.5):
                wall_weep(sx, hand * 2.5, hand, Z0 + 1.28, cfoot, 0.11, rng.uniform(0.55, 0.85), cp, ("casing", hand))
            for sx in (1.8, 4.3, 5.7):
                wall_weep(sx + rng.uniform(-0.1, 0.1), hand * 2.5, hand, dt - 0.03, dt - rng.uniform(0.6, 1.8), rng.uniform(0.1, 0.15), rng.uniform(0.55, 0.9), cp, ("casing", hand))
            for sx in (-1.6, -3.0, -4.9, -8.1, -9.3):                # (clear of the Carley float at CF)
                wall_weep(sx + rng.uniform(-0.1, 0.1), hand * 2.25, hand, et - 0.03, et - rng.uniform(0.5, 1.4), rng.uniform(0.1, 0.15), rng.uniform(0.5, 0.85), "upper", ("engine", hand))
            ap = "upper_g" if (uk and hand == STBD) else "upper"
            wall_weep((a0 + a1) / 2, hand * 1.75, hand, za + 1.1, deck_at((a0 + a1) / 2, 1.75) + 0.02, 0.11, 0.75, ap, ("after", hand))
            for sx in (a0 - 0.75, a1 + 0.8):
                wall_weep(sx, hand * 1.75, hand, at - 0.03, at - rng.uniform(0.6, 1.5), 0.12, rng.uniform(0.55, 0.85), ap, ("after", hand))

    sockets_ = S.sockets_common
    sockets_(yard)
    m.info["rust"] = "8A4E28"
    m.info.setdefault("file", {})["rust"] = m.info["rust"]
    hullish = ("hull", "wa_blue", "wa_green", "boot", "seam", "seam_b", "seam_g")
    wall_keys = [k_ for k_ in lying_on if k_[0] == "wall"]

    def weather(p, n_, paint, part):
        if paint.endswith(Model.ON):
            paint = paint[:-len(Model.ON)]
        k = _key(p)
        salt = 0.0
        seed = 3.1 if p.y >= 0 else 7.7
        if paint == "boot" and p.z < ZB - 0.03:
            wear, soot = 0.05, 0.22                                   # (her boot topping: black, a little faded)
        elif paint in hullish and n_[2] > 0.6 and p.z > h.deck_z(p.x) - 0.15:
            # (her waterway, the strip of her side's paint along the deck's edge: rust and dirt lie where the water does)
            g = 0.5 + 0.5 * noise.noise(Vector((p.x * 0.35, seed, 41.0)))
            wear, soot = 0.25 + 0.3 * g, 0.12 + 0.08 * g
            wear, soot = max(wear, stains.get(k, 0.0)), max(soot, dark.get(k, 0.0))
        elif paint in hullish:
            # (her side's own weather is broad, nothing finer than a few metres, so that a streak's edge, which carries
            #  only this, cannot be told from the skin under it): a broad dinginess over her white in soft patches,
            #  more toward her bow and her waterline, and the dark band where the sea washes her (`band_at`), dirty
            #  brown rather than orange: rust mixed into her white in light measure reads pink, so the dinginess
            #  carries soot with it, and the band carries nearly as much soot as rust
            zd = max(h.deck_z(p.x), 0.5)
            up = min(max((p.z - ZB) / max(zd - ZB, 0.3), 0.0), 1.0)
            dim = 0.12 + 0.06 * noise.noise(Vector((p.x * 0.2, p.z * 0.3, seed))) + 0.05 * smooth((p.x - 6.0) / 22.0)
            dim *= 1.0 - 0.4 * up
            band = band_at(p.x, p.z, seed)
            patch = min(1.0, max(0.0, 0.5 + 0.8 * noise.noise(Vector((p.x * 0.3, p.z * 0.6, seed + 21.0)))))
            wear = dim + (0.58 + 0.1 * patch - dim) * band              # (patches a little rustier, others dirtier)
            soot = 0.6 * dim + (0.54 - 0.06 * patch - 0.6 * dim) * min(1.0, band * 1.3)
            wear = max(wear, stains.get(k, 0.0))
            soot = max(soot, dark.get(k, 0.0))
            salt = pale.get(k, 0.0)
            if paint in ("seam", "seam_b", "seam_g"):
                # (a seam or a rivet where a weep, a fan or a tongue of the band lies takes what it carries there)
                hand_ = PORT if p.y > 0 else STBD
                got_ = foot_at(("side", hand_), p.x, p.z)
                if got_ is None:
                    for key_ in wall_keys:
                        if key_[1] == hand_ and abs(abs(p.y) - key_[2]) < 0.04:
                            got_ = foot_at(key_, p.x, p.z)
                            if got_ is not None:
                                break
                if got_ is not None:
                    wear, soot, salt = max(wear, got_[0]), max(soot, got_[1]), max(salt, got_[2])
        elif paint == "antifoul":
            wear = 0.12 * max(0.0, noise.noise(Vector((p.x * 0.2, p.y * 0.5, p.z * 0.5))))
            soot = 0.0
        elif paint in ("deck", "lino", "planks"):
            # (broad, so that what lies on the deck cannot be told from it at its edges)
            soot = 0.07 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.08, p.y * 0.12, 0.0))))
            wear = 0.05 * max(0.0, noise.noise(Vector((p.x * 0.15, p.y * 0.12, 1.7))))
            salt = 0.14 + 0.1 * noise.noise(Vector((p.x * 0.1, p.y * 0.12, 5.0)))          # (bleached by the sea)
            wear, soot = max(wear, stains.get(k, 0.0)), max(soot, dark.get(k, 0.0))
        else:
            # (her houses and fittings: broad, for the same reason as her side)
            soot = 0.035 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.07, p.y * 0.1, p.z * 0.1))))
            wear = 0.03 + 0.03 * noise.noise(Vector((p.x * 0.07, p.y * 0.1, p.z * 0.1 + 9.0)))
            wear, soot, salt = max(wear, stains.get(k, 0.0)), max(soot, dark.get(k, 0.0)), pale.get(k, 0.0)
        return wear, soot, salt
    m.weather = weather
    S.clips_for_ship(m, yard, mains, "destroyer")

    # ---- her coats and her fittings by the month (her file's `schemes` and `fits`; README, "Decks by the month"):
    # Admiralty 507B grey all over as she was built, her pennant white on it; the Western Approaches white with its
    # blue and green panels from 1941-04, which is her own paint. The radar lantern came in the autumn of 1941
    # (`fits`: a part and the month it was fitted; a picture of a month before it leaves the part out)
    if uk:
        def coat(colours):
            for k_ in list(colours):
                if k_ + Model.ON in m.paints:
                    colours[k_ + Model.ON] = colours[k_]
            return colours
        grey = {k_: GREY_507B for k_ in ("hull", "upper", "wa_blue", "wa_green", "upper_b", "upper_g")}
        grey.update({"seam": _dark(GREY_507B, 0.86), "seam_b": _dark(GREY_507B, 0.86), "seam_g": _dark(GREY_507B, 0.86),
                     "roof": _dark(GREY_507B, 0.8), "door": _dark(GREY_507B, 0.82), "deck": GREY_DECK, "deck_seam": _dark(GREY_DECK, 0.8),
                     "pennant": "E8E4DA"})
        grey = {k_: v_ for k_, v_ in grey.items() if k_ in m.paints}
        m.info.setdefault("file", {})["schemes"] = [
            {"from": "1939-09", "name": "Admiralty medium grey 507B, as she was built", "colours": coat(grey)},
            {"from": "1941-04", "name": "Western Approaches: white, with blue and green panels", "colours": coat({k_: m.paints[k_] for k_ in grey})}]
    m.info.setdefault("file", {})["fits"] = [{"part": "radar.1", "from": "1941-09", "name": "the Type 271 radar lantern"}]

    # ---- her own clip: a pattern of depth charges
    ev = [{"t": 0.0, "fx": "depth_charge", "socket": "depth.1", "cue": "depth_charge_roll"},
          {"t": 0.5, "fx": "depth_charge", "socket": "depth.thrower.port", "cue": "depth_charge_thrower"},
          {"t": 0.5, "fx": "depth_charge", "socket": "depth.thrower.starboard"},
          {"t": 0.8, "fx": "depth_charge", "socket": "depth.thrower.port.2"},
          {"t": 0.8, "fx": "depth_charge", "socket": "depth.thrower.starboard.2"},
          {"t": 1.2, "fx": "depth_charge", "socket": "depth.2", "cue": "depth_charge_roll"},
          {"t": 2.6, "fx": "depth_charge", "socket": "depth.1"},
          {"t": 3.8, "fx": "depth_charge", "socket": "depth.2"},
          {"t": 5.2, "fx": "depth_charge_burst", "socket": "wake.stern", "cue": "depth_charge"},
          {"t": 6.0, "fx": "depth_charge_burst", "socket": "wake.stern", "cue": "depth_charge"}]
    m.clips["depth_charges"] = {"long": 7.5, "loop": False, "about": "a ten-charge pattern: charges roll off both rails over the stern, the four throwers fire two to each side; "
                                                                    "the sea heaves white astern some seconds after", "tracks": [], "events": ev}
    return m, yard


def hull_frames(h, n, break_x):
    """Her hull's frames as `Yard.hull` lays them (the u of each), so that what is laid on her side can use her own net of points."""
    us = [-1.0 + 2.0 * k / n for k in range(n + 1)]
    if h.step_at is not None:
        su = h.u_of(h.step_at)
        us = [u for u in us if abs(u - su) > 1.2 / n] + [su - 0.0012, su + 0.0012]
    ub = h.u_of(break_x)
    tear = min(max(0.08 * h.B, 0.6), 2.6)
    return sorted(set([u for u in us if abs(u - ub) > max(0.6 / n, (tear + 0.5) / h.Lwl * 2.0)] + [ub]))


def waist_bulwark(yard, us, x0, x1, hand, fine, high=1.0, thick=0.07, ports=None):
    """A solid bulwark along the deck's edge from x0 aft to x1, her side's plating carried up: its foot on the deck's
    edge at her own frames, freeing ports along its foot (each one's middle is added to `ports`), stays inside, a
    rounded capping along its top."""
    m, h = yard.m, yard.h
    _, MER = _pieces()
    for part, a, b in MER.split(yard, x0, x1):
        xs = sorted(set([h.frame_x(u) for u in us if b + 0.15 < h.frame_x(u) < a - 0.15] + [a, b]))
        if not fine:
            xs = [b, (a + b) / 2, a]
        m.use(part)
        lo = [h.side(x, h.deck_z(x), hand)[0] - Z * 0.05 for x in xs]
        hi = [p + Z * (high + 0.05) for p in lo]
        lo_in = [p - Vector((0, hand * thick, 0)) for p in lo]
        hi_in = [p - Vector((0, hand * thick, 0)) for p in hi]
        k_ = len(xs)
        faces = [(k, k + 1, k_ + k + 1, k_ + k) for k in range(k_ - 1)]
        m.add(lo + hi, faces, "hull", True, lambda mid, s=hand: Vector((0, s, 0)))
        m.add(lo_in + hi_in, faces, "upper", True, lambda mid, s=hand: Vector((0, -s, 0)))
        m.add(hi + hi_in, faces, "upper", False, lambda mid: Z)
        for end in (0, -1):
            m.add([lo[end], lo_in[end], hi_in[end], hi[end]], [(0, 1, 2, 3)], "upper", False, lambda mid, e=end: X if e else -X)
        if fine:
            m.add(hi_in + [p - Vector((0, hand * 0.09, 0)) - Z * 0.06 for p in hi_in], faces, "upper", False, lambda mid, s=hand: Vector((0, -s, -0.3)))
            x = b + 0.6
            k = 0
            while x < a - 0.4:
                p = h.side(x, h.deck_z(x), hand)[0]
                m.box((x, p.y - hand * (thick + 0.06), p.z + 0.42), (0.06, 0.12, 0.8), "upper")        # a stay
                if k % 4 == 1 and a - b > 2.0:
                    m.box((x + 0.62, p.y + hand * 0.008, p.z + 0.17), (0.75, 0.03, 0.24), "black")      # a freeing port
                    if ports is not None:
                        ports.append((x + 0.62, hand))
                x += 1.25
                k += 1


def oerlikon(yard, x, y, z, facing, fine):
    """A 20 mm gun on its pedestal in a tub: the gun with its drum on top, the curved shield before it, the shoulder
    rests behind; trained out on its own bearing. Its muzzle is an `aa.N` socket."""
    m = yard.on(x)
    a = math.radians(facing)
    f = Vector((math.cos(a), -math.sin(a), 0.0))         # (bearing: plus to starboard, which is -y)
    s = Vector((math.sin(a), math.cos(a), 0.0))
    el = math.radians(18.0)
    g = (f * math.cos(el) + Z * math.sin(el)).normalized()
    m.lathe((x, y, z), Z, [(0.0, 0.24), (0.06, 0.24), (0.12, 0.11), (0.98, 0.085)], "upper", 12 if fine else 6)
    at = Vector((x, y, z + 1.12))
    m.rod(at - g * 0.55, at + g * 1.45, 0.028, "steel", sides=8 if fine else 4)                              # the barrel
    m.rod(at - g * 0.5, at + g * 0.3, 0.075, "steel", sides=10 if fine else 5)                               # the body
    if fine:
        m.lathe(at + g * 1.36, g, [(0.0, 0.03), (0.14, 0.045)], "steel", 8)                                    # the flash hider
        m.rod(at + g * 0.3, at + g * 0.85, 0.045, "steel", sides=8)                                            # the barrel spring's case
        up = s.cross(g)
        if up.z < 0:
            up = -up
        m.lathe(at - g * 0.12 + up * 0.08, up, [(0.0, 0.22), (0.13, 0.22), (0.15, 0.1)], "steel", 14)          # the drum
        m.box(at + Z * -0.06, (0.18, 0.3, 0.14), "upper", yaw=-facing)                                       # the cradle and its trunnions
        for hand in (PORT, STBD):                                                                              # the shoulder rests
            m.rod(at - g * 0.4 + s * hand * 0.06, at - g * 0.75 + s * hand * 0.24, 0.02, "steel", sides=4)
            m.rod(at - g * 0.75 + s * hand * 0.24 - Z * 0.14, at - g * 0.75 + s * hand * 0.24 + Z * 0.06, 0.025, "steel", sides=4)
        # the shield: a curved plate across its front, a little lower than the barrel in the middle
        c = Vector((x, y, z)) + f * 0.42
        for k in range(-2, 2):
            b0, b1 = math.radians(k * 18.0), math.radians((k + 1) * 18.0)
            p0 = Vector((x, y, 0)) + (f * math.cos(b0) + s * math.sin(b0)) * 0.48
            p1 = Vector((x, y, 0)) + (f * math.cos(b1) + s * math.sin(b1)) * 0.48
            hi_ = 1.62 if k in (-2, 1) else 1.05
            plate(m, [Vector((p0.x, p0.y, z + 0.7)), Vector((p1.x, p1.y, z + 0.7)), Vector((p1.x, p1.y, z + hi_)), Vector((p0.x, p0.y, z + hi_))], 0.02, "upper")
        m.rod(at - f * 0.1, c + Z * 0.98, 0.025, "upper", sides=4)
    n = sum(1 for sk in m.sockets if sk["name"].startswith("aa.")) + 1
    m.socket(f"aa.{n}", at + g * 1.5, g, yard.half(x), "a 20 mm gun's muzzle: tracer starts here")


def funnel(yard, fx, z, high, long, wide, lean, uk):
    """Her one funnel: tall and oval, nearly upright, a thin lip at its cap, a steam pipe up its after face and a
    smaller one before it with the siren; sooted down from its top, more on its after side."""
    m = yard.on(fx)
    fine = m.fine
    n = 28 if fine else 12
    ts = (0.0, 0.2, 0.38, 0.55, 0.68, 0.78, 0.86, 0.92, 0.96, 1.0) if fine else (0.0, 0.5, 1.0)
    dx = -high * lean

    def ring(t, k=1.0, dz=0.0):
        return [Vector((fx + math.cos(2 * math.pi * i / n) * long * 0.5 * k + dx * t, math.sin(2 * math.pi * i / n) * wide * 0.5 * k, z + high * t + dz)) for i in range(n)]

    def coat(mid, n_):
        if not uk:
            return "upper"
        t = (mid.z - z) / high
        fore_ = mid.x - (fx + dx * t)
        if mid.y > 0.2 and t < 0.55 and fore_ > -0.5:
            return "upper_b"                                     # (a pale blue patch low on her port side, forward)
        if mid.y < -0.2 and 0.38 < t < 0.86 and fore_ < 0.3:
            return "upper_g"                                     # (a pale green one high on her starboard side, aft)
        return "upper"
    rings = [ring(t) for t in ts]
    first = len(m.verts)
    m.skin(rings, coat, (False, False))
    for i, t in enumerate(ts):                                   # her soot: the top metre and a half, further down aft, in uneven tongues
        for j, q in enumerate(rings[i]):
            aft = 0.5 - (q.x - (fx + dx * t)) / long
            reach = (1.5 + 0.9 * aft + 0.4 * noise.noise(Vector((q.x * 1.1, q.y * 1.1, 4.2)))) / high
            m.vsoot[first + i * n + j] = 0.98 * min(1.0, max(0.0, (t - (1.0 - reach)) / reach)) ** 0.45
    top = rings[-1]
    lip = [ring(1.0, 1.07), ring(1.0, 1.07, 0.1), ring(1.0, 1.0, 0.13)]
    first = len(m.verts)
    m.skin([top] + lip, "upper", (False, False))
    for j in range(len(m.verts) - first):
        m.vsoot[first + j] = 0.97
    mouth = ring(1.0, 0.9, 0.13)
    m.add(lip[-1] + mouth, [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)], "black", False, lambda q: Z)
    low = ring(1.0, 0.9, -1.4)
    m.skin([low, mouth], "black", (True, False), inside=True, cap_paint="black")
    # its foot: a coaming round it on the casing's roof
    m.skin([ring(0.0, 1.12, -0.02), ring(0.0, 1.12, 0.22), ring(0.0, 1.0, 0.25)], "upper", (False, False))
    if fine:
        for t in (0.3, 0.62):                                    # the seams round it
            pts = ring(t, 1.004)
            nrm = [Vector((math.cos(2 * math.pi * i / n) / long, math.sin(2 * math.pi * i / n) / wide, 0.0)).normalized() for i in range(n)]
            m.strip(pts + [pts[0]], nrm + [nrm[0]], 0.012, "seam", 0.006)
        for off, r, over, side in ((-0.18, 0.12, 0.55, -1), (0.2, 0.07, -1.1, 1)):     # the steam pipe aft, the siren's pipe forward
            px = fx + side * (long * 0.5 + r + 0.08)
            base = Vector((px, off, z))
            head = Vector((px + dx * (1.0 + over / high), off, z + high + over))
            m.rod(base, head, r, "upper", sides=8)
            m.lathe(head - Z * 0.02, Z, [(0.0, r), (0.08, r * 1.5), (0.22, r * 1.5)], "black", 8)
            for share in (0.25, 0.5, 0.75):
                q = base.lerp(head, share * high / (high + over))
                m.box(q - X * side * (r + 0.06), (r + 0.14, r * 2.4, 0.06), "upper")
            if side > 0:
                m.lathe(head + Z * 0.2, Z, [(0.0, 0.09), (0.25, 0.12), (0.3, 0.05)], "brass", 8)
        for j in range(-2, 3):                                   # a grating over the mouth
            span_ = wide * 0.82 * math.sqrt(max(0.05, 1.0 - (j * 0.3) ** 2))
            m.box((fx + dx + j * long * 0.15, 0, z + high + 0.1), (0.07, span_, 0.05), "steel")
    m.socket("funnel.1", (fx + dx, 0, z + high + 0.4), (-0.25, 0, 1), yard.half(fx), "the funnel's mouth: her smoke rises here, more when she works up speed")
    yard.soot_at.append((fx + dx, 0, z + high, long))


def whaler_dinghy(yard, fine):
    """Her boats on radial davits, swung out over the side: the 27 ft whaler to port, the 16 ft dinghy to starboard."""
    for hand, x, long, beam, apart, transom in ((PORT, 1.9, 8.2, 1.8, 6.0, 0.0), (STBD, 1.7, 4.9, 1.6, 3.6, 0.62)):
        m = yard.on(x)
        z = 3.65
        y = hand * (yard.h.half_at(x) + 0.4 + beam * 0.5)
        depth = 0.72 if long > 6 else 0.62
        ts = (-0.5, -0.44, -0.3, -0.12, 0.1, 0.3, 0.42, 0.5) if fine else (-0.5, -0.2, 0.2, 0.5)
        rings = []
        for t in ts:
            if transom and t < 0:
                w = beam * 0.5 * lerp(1.0, transom, (-t / 0.5) ** 2)
            else:
                w = beam * 0.5 * max(0.03, 1.0 - abs(t / 0.5) ** 2.2) ** 0.55
            sheer_ = 0.12 * (abs(t) / 0.5) ** 2
            rings.append([Vector((x + t * long, y + w * c, z + (depth + sheer_) * s_)) for c, s_ in
                          ((1, 1.0), (0.97, 0.62), (0.82, 0.28), (0.48, 0.06), (0, 0.0), (-0.48, 0.06), (-0.82, 0.28), (-0.97, 0.62), (-1, 1.0))])
        m.skin(rings, "boat", (True, True), closed=False)
        m.sheet([[r[0] + Z * 0.02, (r[0] + r[-1]) * 0.5 + Z * (0.03 + beam * 0.1), r[-1] + Z * 0.02] for r in rings], "canvas", Z)
        if fine:
            for r in (0, -1):                                    # her gunwales
                m.strip([ring_[r] + Z * 0.015 for ring_ in rings], [Vector((0, (1 if r == 0 else -1), 0.3))] * len(rings), 0.03, "upper", 0.01)
        # the davits: a post inside the bulwark that curves out over her, the falls down to her
        y_in = hand * (yard.h.half_at(x) - 0.35)
        zd = yard.deck(x)
        for dxs in (-0.5, 0.5):
            dx_ = x + dxs * apart
            R = abs(y - y_in)
            pts = [Vector((dx_, y_in, zd - 0.02)), Vector((dx_, y_in, z + 0.4))]
            for k in range(1, 7 if fine else 3):
                aa = math.radians(90.0 * k / (6 if fine else 2))
                pts.append(Vector((dx_, y_in + hand * (R - R * math.cos(aa)), z + 0.4 + R * math.sin(aa))))
            for p, q in zip(pts, pts[1:]):
                m.rod(p, q, 0.085, "upper", sides=8 if fine else 4)
            if fine:
                m.box((dx_, y_in, zd + 0.05), (0.4, 0.4, 0.1), "upper")
                head = pts[-1]
                m.rod(head - Z * 0.05, Vector((dx_ + (0.3 if dxs < 0 else -0.3), y, z + depth + 0.1)), 0.018, "rope", sides=3, caps=(False, False), smooth=False)
                m.box((dx_ + (0.3 if dxs < 0 else -0.3), y, z + depth + 0.1), (0.12, 0.08, 0.16), "steel")
        if fine:                                                 # the griping spar between the davits, outboard of her
            m.rod((x - apart * 0.5, y + hand * (beam * 0.5 + 0.08), z + depth * 0.7), (x + apart * 0.5, y + hand * (beam * 0.5 + 0.08), z + depth * 0.7), 0.05, "upper", sides=6)
            for t in (-0.25, 0.25):
                m.rod((x + t * long, y - hand * beam * 0.45, z + depth), (x + t * long, y + hand * (beam * 0.5 + 0.08), z + depth * 0.7), 0.012, "rope", sides=3, caps=(False, False))


def pom_pom(m, yard, px, pz, fine):
    """The single 2-pounder on its hand-worked mounting, on the bandstand aft, worked as the 4-inch is: a pedestal
    bolted to the bandstand, a training ring, a carriage with the cradle's cheeks and trunnions; a light shield with a
    rolled lip on its open edges, bolts along its joints and round the slot, stiffeners behind and two arms to the
    carriage; the gun with its eased casing, top cover and cocking lever, its feed box on the left with an open tray
    and a short belt of rounds, the spent-case chute under its breech, its water-cooled jacket and flared flash hider;
    the layer's and the trainer's handwheels and seats each side. Painted as the ship's guns are. Rests trained astern."""
    rot = Matrix.Rotation(math.radians(180.0), 3, "Z")
    o = Vector((px, 0.0, pz))

    def W(p):
        return o + rot @ Vector(p)
    lx, ly = rot @ X, rot @ Y                                   # (the mounting's own ways: ahead of the gun, its left)
    # the pedestal, fixed to the bandstand: a bolted flange with gussets, a tapered column, the training rack
    m.lathe(o, Z, [(0.0, 0.4), (0.04, 0.4), (0.06, 0.33), (0.1, 0.29)], "upper", 28 if fine else 8)
    m.lathe(o + Z * 0.08, Z, [(0.0, 0.27), (0.12, 0.23), (0.68, 0.2), (0.74, 0.2), (0.77, 0.27), (0.88, 0.27)], "upper", 24 if fine else 8)
    if fine:
        for k in range(8):
            a_ = 2 * math.pi * (k + 0.5) / 8
            q = o + Vector((math.cos(a_) * 0.355, math.sin(a_) * 0.355, 0.04))
            m.lathe(q, Z, [(0.0, 0.024), (0.012, 0.024), (0.024, 0.011)], "upper", 6)
        for k in range(6):
            a_ = 2 * math.pi * k / 6
            m.box(o + Vector((math.cos(a_) * 0.3, math.sin(a_) * 0.3, 0.17)), (0.14, 0.022, 0.22), "upper", yaw=math.degrees(a_))
    tn = m.part("turret.Y", "aft", tuple(o), axis=(0, 0, -1), limits=[-150, 150], kind="turn",
                note="the 2-pounder's mounting: trains; plus turns it clockwise seen from above, so its bearing is its rest bearing plus the turn "
                     "(0 ahead, 90 to starboard, 180 astern); rest bearing 180; about 25 degrees a second; the funnel masks it ahead")
    m.parts[m.part_at[tn]].rest, m.parts[m.part_at[tn]].rate = 180.0, 25.0
    m.use(tn)
    m.lathe(o + Z * 0.96, Z, [(0.0, 0.31), (0.02, 0.33), (0.08, 0.33), (0.1, 0.29)], "upper", 28 if fine else 8)      # the training ring
    if fine:
        eased_box(m, W((0.0, 0.0, 1.08)), lx, Z, (0.72, 0.62, 0.16), "upper", r=0.03, bevel=0.02)                   # the carriage
        for s_ in (-1, 1):
            eased_box(m, W((0.05, s_ * 0.27, 1.27)), lx, Z, (0.5, 0.05, 0.38), "upper", r=0.012, bevel=0.01)        # the cradle's cheeks
            m.lathe(W((0.08, s_ * 0.29, 1.32)), ly * s_, [(0.0, 0.075), (0.045, 0.075), (0.055, 0.06)], "upper", 16)  # their trunnion bosses
            m.box(W((0.43, s_ * 0.24, 1.02)), (0.16, 0.05, 0.08), "upper", yaw=180.0)                              # the shield's arms
    else:
        m.box(W((0.0, 0, 1.08)), (0.75, 0.7, 0.22), "upper", yaw=180.0)
        for s_ in (-1, 1):
            m.box(W((0.05, s_ * 0.27, 1.27)), (0.5, 0.06, 0.38), "upper", yaw=180.0)

    # the shield: a flat face with a slot for the gun and two wings angled back
    def F_(y_, z_):
        return W((0.5, y_, z_))
    SW, S0, S1 = 0.13, 1.12, 1.5
    for y0, y1, z0, z1 in ((SW, 0.42, 0.95, 1.95), (-0.42, -SW, 0.95, 1.95), (-SW, SW, 0.95, S0), (-SW, SW, S1, 1.95)):
        plate(m, [F_(y0, z0), F_(y1, z0), F_(y1, z1), F_(y0, z1)], 0.03, "upper")
    for s_ in (-1, 1):
        plate(m, [W((0.5, s_ * 0.42, 0.95)), W((0.3, s_ * 0.7, 0.95)), W((0.3, s_ * 0.7, 1.85)), W((0.5, s_ * 0.42, 1.95))], 0.03, "upper")
    if fine:
        # the rolled lip along its open edges: the front's top, the wings' tops and after edges
        lip = [W((0.3, 0.7, 0.96)), W((0.3, 0.7, 1.85)), W((0.5, 0.42, 1.95)), W((0.5, -0.42, 1.95)), W((0.3, -0.7, 1.85)), W((0.3, -0.7, 0.96))]
        for a_, b_ in zip(lip, lip[1:]):
            m.rod(a_, b_, 0.02, "upper", sides=10)
        for q in lip[1:-1]:
            m.ball(q, 0.02, "upper", 10, 6)
        # the slot's frame, proud of the face, and its dark lining
        out = lx * 0.03
        fr_ = [F_(-SW - 0.03, S0 - 0.03), F_(SW + 0.03, S0 - 0.03), F_(SW + 0.03, S1 + 0.03), F_(-SW - 0.03, S1 + 0.03)]
        for a_, b_ in zip(fr_, fr_[1:] + fr_[:1]):
            m.rod(a_ + out, b_ + out, 0.022, "upper", sides=4, smooth=False)
        sl = [F_(-SW, S0), F_(SW, S0), F_(SW, S1), F_(-SW, S1)]
        for a_, b_ in zip(sl, sl[1:] + sl[:1]):
            plate(m, [a_ + lx * 0.02, b_ + lx * 0.02, b_ - lx * 0.1, a_ - lx * 0.1], 0.008, "black")

        def bolt(q, way):
            m.lathe(q, way, [(0.0, 0.019), (0.01, 0.019), (0.018, 0.009)], "upper", 6)
        face = lx * 0.016
        for s_ in (-1, 1):                                      # along the joints of the front and the wings
            z_ = 1.02
            while z_ < 1.9:
                bolt(F_(s_ * 0.385, z_) + face, lx)
                z_ += 0.15
        for z_ in (S0 - 0.09, S1 + 0.09):                      # round the slot
            for k in range(-2, 3):
                bolt(F_(k * 0.075, z_) + face, lx)
        for s_ in (-1, 1):
            z_ = S0
            while z_ < S1 + 0.01:
                bolt(F_(s_ * (SW + 0.09), z_) + face, lx)
                z_ += 0.125
        # the stiffeners behind its face and along each wing
        for s_ in (-1, 1):
            m.box(W((0.47, s_ * 0.28, 1.44)), (0.04, 0.05, 0.94), "upper", yaw=180.0)
            wa, wb = W((0.5, s_ * 0.42, 1.4)), W((0.3, s_ * 0.7, 1.4))
            m.box((wa + wb) * 0.5 - ly * s_ * 0.03, (0.3, 0.04, 0.04), "upper", yaw=math.degrees(math.atan2(wb.y - wa.y, wb.x - wa.x)))
        m.box(W((0.47, 0.0, 0.99)), (0.04, 0.8, 0.05), "upper", yaw=180.0)
        # the layer's and the trainer's handwheels (the elevating wheel on the left, the training wheel on the right),
        # each on its shaft out of the carriage, and their seats behind on brackets
        for s_ in (-1, 1):
            hub = W((-0.2, s_ * 0.47, 1.06))
            m.rod(W((-0.2, s_ * 0.3, 1.06)), hub, 0.022, "steel", sides=8)
            m.lathe(hub - ly * s_ * 0.02, ly * s_, [(0.0, 0.035), (0.05, 0.035)], "steel", 10)
            from ships import hoop
            hoop(m, hub + ly * s_ * 0.03, ly * s_, 0.13, 0.013, "steel", sides=16)
            for k in range(3):
                a_ = 2 * math.pi * k / 3 + 0.3
                spoke = (lx * math.cos(a_) + Z * math.sin(a_)) * 0.125
                m.rod(hub + ly * s_ * 0.03, hub + ly * s_ * 0.03 + spoke, 0.01, "steel", sides=4)
            knob = hub + ly * s_ * 0.03 + (lx * math.cos(1.2) + Z * math.sin(1.2)) * 0.13
            m.rod(knob, knob + ly * s_ * 0.09, 0.016, "steel", sides=6)
            seat = W((-0.52, s_ * 0.47, 0.62))
            m.rod(W((-0.3, s_ * 0.3, 1.0)), W((-0.45, s_ * 0.42, 0.68)), 0.025, "upper", sides=8)                   # its bracket
            m.rod(W((-0.45, s_ * 0.42, 0.68)), seat - Z * 0.02, 0.025, "upper", sides=8)
            m.lathe(seat - Z * 0.02, Z, [(0.0, 0.05), (0.02, 0.15), (0.05, 0.165), (0.07, 0.16)], "upper", 16)     # the pan
            m.lathe(seat + Z * 0.035, Z, [(0.0, 0.14), (0.03, 0.135), (0.045, 0.1)], "canvas", 16)               # its pad
            m.box(W((-0.66, s_ * 0.47, 0.85)), (0.03, 0.26, 0.2), "upper", yaw=180.0, roll=0.0)                    # its back
            m.rod(W((-0.6, s_ * 0.47, 0.66)), W((-0.66, s_ * 0.47, 0.75)), 0.016, "upper", sides=6)
    piv = W((0.08, 0.0, 1.32))
    e = math.radians(8.0)
    ax = rot @ Vector((math.cos(e), 0.0, math.sin(e)))
    side = rot @ Y
    upg = ax.cross(side).normalized()
    gn = m.part("turret.Y.gun.1", tn, tuple(piv), axis=tuple(-side), limits=[-10, 80], slide=tuple(-(rot @ X)), slide_limits=[0.0, 0.2], kind="turn",
                note="a gun: plus lifts the muzzle; slides back along its own length when it fires")
    m.use(gn)
    if fine:
        eased_box(m, piv - ax * 0.2, ax, upg, (0.85, 0.3, 0.34), "upper", r=0.035, bevel=0.03)                     # the breech casing
        eased_box(m, piv - ax * 0.24 + upg * 0.178, ax, upg, (0.58, 0.25, 0.03), "upper", r=0.01, bevel=0.012)     # its top cover
        m.rod(piv - ax * 0.545 + upg * 0.18 - side * 0.12, piv - ax * 0.545 + upg * 0.18 + side * 0.12, 0.016, "upper", sides=8)    # the cover's hinge
        m.box(piv + ax * 0.06 + upg * 0.19, (0.05, 0.06, 0.03), "steel", yaw=180.0, pitch=8.0)                  # its catch
        # the cocking lever on the right: a boss, the arm swept back, its knob
        boss = piv - ax * 0.3 - side * 0.15
        m.lathe(boss, -side, [(0.0, 0.045), (0.035, 0.045), (0.045, 0.035)], "upper", 12)
        tip_ = boss - side * 0.06 - ax * 0.3 + upg * 0.06
        m.rod(boss - side * 0.04, tip_, 0.017, "upper", sides=6)
        m.ball(tip_, 0.032, "steel", 10, 6)
        # the feed box on the left, its mouth dark, the open tray out from it and a short belt of rounds in the tray
        fb = piv - ax * 0.15 + side * 0.28 + upg * 0.06
        eased_box(m, fb, ax, upg, (0.6, 0.26, 0.28), "upper", r=0.03, bevel=0.02)
        m.box(fb + side * 0.131 + upg * 0.01, (0.2, 0.01, 0.07), "black", yaw=180.0, pitch=8.0)
        tray_way = (side * math.cos(math.radians(12.0)) - upg * math.sin(math.radians(12.0))).normalized()
        t0 = fb + side * 0.13 - upg * 0.04
        tn_up = ax.cross(tray_way).normalized()
        if tn_up.dot(Z) < 0:
            tn_up = -tn_up
        span_, deep_ = 0.36, 0.3
        plate(m, [t0 - ax * deep_ * 0.5, t0 + ax * deep_ * 0.5, t0 + ax * deep_ * 0.5 + tray_way * span_, t0 - ax * deep_ * 0.5 + tray_way * span_], 0.01, "upper")
        for s_ in (-1, 1):                                      # its lips
            e0 = t0 + ax * s_ * deep_ * 0.5
            plate(m, [e0, e0 + tray_way * span_, e0 + tray_way * span_ + tn_up * 0.06, e0 + tn_up * 0.06], 0.01, "upper")
        m.rod(t0 + tray_way * span_ - tn_up * 0.005, fb + side * 0.1 - upg * 0.13, 0.012, "upper", sides=4)   # its stay
        for i in range(6):
            c_ = t0 + tray_way * (0.035 + 0.055 * i) + tn_up * 0.031
            back = c_ - ax * 0.11
            m.lathe(back, ax, [(0.0, 0.0), (0.0, 0.029), (0.008, 0.029), (0.01, 0.025), (0.15, 0.023)], "brass", 10, caps=(False, True))   # the case
            m.lathe(back + ax * 0.15, ax, [(0.0, 0.021), (0.012, 0.022), (0.02, 0.021), (0.06, 0.02), (0.1, 0.011), (0.115, 0.004)], "steel", 10)   # the shell
            if i < 5:
                m.box(c_ + tray_way * 0.0275 + ax * 0.02, (0.03, 0.04, 0.02), "steel", yaw=180.0, pitch=8.0)            # a link of the belt
        # the spent-case chute under the breech's after end, down and back behind the carriage
        cd = (-ax * 0.35 - upg * 0.94).normalized()
        c0 = piv - ax * 0.48 - upg * 0.16
        nrm = cd.cross(side).normalized()
        if nrm.dot(ax) > 0:
            nrm = -nrm
        L_c = 0.38
        plate(m, [c0 - side * 0.06 - nrm * 0.04, c0 + side * 0.06 - nrm * 0.04, c0 + side * 0.06 - nrm * 0.04 + cd * L_c, c0 - side * 0.06 - nrm * 0.04 + cd * L_c], 0.008, "upper")
        for s_ in (-1, 1):
            plate(m, [c0 + side * s_ * 0.06 - nrm * 0.04, c0 + side * s_ * 0.06 + nrm * 0.05, c0 + side * s_ * 0.06 + nrm * 0.05 + cd * L_c,
                      c0 + side * s_ * 0.06 - nrm * 0.04 + cd * L_c], 0.008, "upper")
        # the rear sight on the casing
        m.rod(piv - ax * 0.5 + upg * 0.19, piv - ax * 0.5 + upg * 0.28, 0.01, "steel", sides=4)
        m.lathe(piv - ax * 0.5 + upg * 0.3 - ax * 0.005, ax, [(0.0, 0.03), (0.01, 0.03)], "steel", 10)
    else:
        m.box(piv - ax * 0.2, (0.85, 0.3, 0.34), "upper", yaw=180.0, pitch=8.0)
        m.box(piv - ax * 0.15 + side * 0.28 + Z * 0.08, (0.6, 0.26, 0.3), "upper", yaw=180.0, pitch=8.0)
    m.lathe(piv + ax * 0.22, ax, [(0.0, 0.095), (0.06, 0.09), (0.9, 0.09), (0.95, 0.075)], "upper", 16 if fine else 6)     # the water jacket
    m.rod(piv + ax * 1.15, piv + ax * 1.5, 0.035, "upper", sides=10 if fine else 4)
    m.lathe(piv + ax * 1.5, ax, [(0.0, 0.04), (0.2, 0.085)], "upper", 12 if fine else 5, caps=(True, False))    # the flared flash hider
    tip = piv + ax * 1.7
    m.disc(tip - ax * 0.005, ax, 0.075, "black", 12 if fine else 5)
    if fine:
        for t in (0.35, 0.6, 0.85):                                                                           # the jacket's bands
            m.lathe(piv + ax * (0.22 + t), ax, [(0.0, 0.1), (0.04, 0.1)], "upper", 16, caps=(False, False))
        from ships import hoop
        hoop(m, piv + ax * 0.45 + Z * 0.3, ax, 0.13, 0.008, "steel", sides=12)                               # the ring sight on its post
        m.rod(piv + ax * 0.45 + Z * 0.1, piv + ax * 0.45 + Z * 0.17, 0.012, "steel", sides=3)
    m.socket("muzzle.turret.Y.1", tip, ax, gn, "flash, smoke and the shell leave here")
    return tn, gn


def thrower(yard, tx, hand, socket, fine):
    """A depth-charge thrower at the deck's edge: its mortar on a pedestal, angled out over the side, the arbor in it
    with a charge on its cradle, ready; a small davit beside it to hoist the next."""
    m, h = yard.m, yard.h
    m = yard.on(tx)
    y = hand * (h.half_at(tx) - 0.7)
    zd = yard.deck(tx)
    m.box((tx, y, zd + 0.05), (0.75, 0.75, 0.1), "steel")
    m.lathe((tx, y, zd + 0.1), Z, [(0.0, 0.24), (0.12, 0.2), (0.3, 0.17)], "upper", 12 if fine else 5)
    d = Vector((0, hand * 0.766, 0.643))
    foot = Vector((tx, y, zd + 0.42))
    m.lathe(foot - d * 0.14, d, [(0.0, 0.17), (0.12, 0.19), (0.16, 0.15), (0.6, 0.15), (0.64, 0.175), (0.7, 0.175)], "steel", 12 if fine else 6)
    m.box(foot, (0.18, 0.42, 0.3), "upper")
    tip = foot + d * 0.7
    m.rod(tip - d * 0.2, tip + d * 0.2, 0.065, "steel", sides=8 if fine else 4)
    if fine:
        m.box(tip + d * 0.22, (0.5, 0.1, 0.06), "steel", roll=-hand * 40.0)                                     # the charge's cradle
    charge(m, tip + d * 0.44, X, sides=12 if fine else 6)
    if fine:
        post = Vector((tx + 0.9, y - hand * 0.15, zd))
        m.rod(post, post + Z * 1.75, 0.05, "upper", sides=6)
        arm_tip = Vector((tx + 0.15, y + hand * 0.1, zd + 1.8))
        m.rod(post + Z * 1.62, arm_tip, 0.035, "upper", sides=5)
        m.rod(post + Z * 0.9, (post + Z * 1.62).lerp(arm_tip, 0.5), 0.025, "upper", sides=4)
        m.rod(arm_tip, arm_tip - Z * 0.55, 0.012, "rope", sides=3, caps=(False, False))
        m.box(arm_tip - Z * 0.6, (0.08, 0.05, 0.12), "steel")
    m.socket(socket, tip + d * 0.44, (0, hand, 0.7), yard.half(tx), "a thrower lobs a depth charge out abeam")


def rack(yard, x0, x1, hand, fine):
    """Depth charges stowed along the bulwark between the throwers: two tiers of drums on a frame."""
    m, h = yard.m, yard.h
    n = int((x0 - x1) / 0.78)
    if n < 1:
        return
    xm = (x0 + x1) / 2
    m = yard.on(xm)
    y = hand * (h.half_at(xm) - 0.42)
    zd = yard.deck(xm)
    for tier in ((0, 1) if fine else (0,)):
        for k in range(n):
            cx = xm + (k - (n - 1) / 2) * 0.78
            charge(m, (cx, y - hand * 0.06 * tier, zd + 0.31 + tier * 0.46), X, sides=10 if fine else 6)
    span = n * 0.78 / 2 + 0.05
    for zz in (0.08, 0.54):
        m.box((xm, y, zd + zz), (span * 2, 0.32, 0.05), "upper")
    for s in (-1, 1):
        m.box((xm + s * span, y, zd + 0.5), (0.06, 0.4, 1.0), "upper")


def rails_(yard, fine):
    """Her two depth-charge rails, one each side of her middle line: open troughs sloping down aft and over her
    stern, each with a row of charges in it."""
    m, h = yard.m, yard.h
    m.use("aft")
    xa, xb = -25.2, -30.75
    for k, hand in enumerate((PORT, STBD)):
        y = hand * 1.05
        A = Vector((xa, y, yard.deck(xa) + 1.0))
        B = Vector((xb, y, yard.deck(-30.0) + 0.12))
        run = B - A
        up = run.cross(Y).normalized()
        if up.z < 0:
            up = -up
        hw = 0.37
        plate(m, [A + Y * hw, B + Y * hw, B - Y * hw, A - Y * hw], 0.04, "upper")
        for s in (-1, 1):
            plate(m, [A + Y * s * hw, B + Y * s * hw, B + Y * s * hw + up * 0.24, A + Y * s * hw + up * 0.24], 0.03, "upper")
        legs = 4 if fine else 2
        for i in range(legs + 1):
            p = A.lerp(B, i / legs)
            zd = yard.deck(p.x) if p.x > -30.3 else None
            if zd is None:
                continue
            for s in (-1, 1):
                m.rod(Vector((p.x, y + s * (hw - 0.05), zd - 0.02)), p + Y * s * (hw - 0.05) - up * 0.02, 0.04, "upper", sides=4)
        m.box(B + up * 0.2 - run.normalized() * 0.05, (0.06, hw * 2, 0.35), "steel", pitch=-math.degrees(math.atan2(run.z, -run.x)))   # the trap at its end
        n = 7 if fine else 3
        for i in range(n):
            t = (0.35 + i * 0.75) / run.length
            if t > 0.95:
                break
            charge(m, A.lerp(B, t) + up * 0.245, Y, sides=10 if fine else 6)
        m.socket(f"depth.{k + 1}", B - run.normalized() * 0.3 + up * 0.3, (-1, 0, 0), "aft", "a depth charge rolls off the stern here, from her rail")


def screw_and_rudder(yard, fine):
    """Under her stern: one four-bladed screw on its shaft out of the deadwood, and one big rudder behind it on a
    sole piece from the keel."""
    m, h = yard.m, yard.h
    m.use("aft")
    xs = h.frame_x(-0.9)
    hull_bottom = h.keel(-0.9)
    r = 1.45
    z = -hull_bottom - r - 0.05
    keel_z = -h.keel(-0.45)
    # the deadwood: a thin fin under her run, from the keel to the screw's boss
    x0 = h.frame_x(-0.55)
    pl = [(x0, 0.0), (xs + 1.0, 0.0)]
    top0, top1 = -h.keel(-0.55) + 0.3, -hull_bottom + 0.3
    m.add([Vector((x0, 0.22, top0)), Vector((xs + 1.0, 0.22, top1)), Vector((xs + 1.0, 0.22, z - 0.3)), Vector((x0, 0.22, keel_z))], [(0, 1, 2, 3)], "antifoul", False, lambda q: Y)
    m.add([Vector((x0, -0.22, top0)), Vector((xs + 1.0, -0.22, top1)), Vector((xs + 1.0, -0.22, z - 0.3)), Vector((x0, -0.22, keel_z))], [(0, 1, 2, 3)], "antifoul", False, lambda q: -Y)
    m.add([Vector((x0, 0.22, keel_z)), Vector((xs + 1.0, 0.22, z - 0.3)), Vector((xs + 1.0, -0.22, z - 0.3)), Vector((x0, -0.22, keel_z))], [(0, 1, 2, 3)], "antifoul", False, lambda q: -Z)
    m.add([Vector((xs + 1.0, 0.22, top1)), Vector((xs + 1.0, -0.22, top1)), Vector((xs + 1.0, -0.22, z - 0.3)), Vector((xs + 1.0, 0.22, z - 0.3))], [(0, 1, 2, 3)], "antifoul", False, lambda q: -X)
    m.lathe((xs + 1.0, 0, z), -X, [(0.0, 0.3), (0.35, 0.26)], "antifoul", 10 if fine else 6)                    # the stern tube's boss
    name = m.part("screw.1", "aft", (xs, 0.0, z), axis=(1, 0, 0), kind="spin",
                  note="her screw: turns while she is under way (about two turns a second at speed)")
    m.use(name)
    m.lathe((xs + 0.65, 0, z), -X, [(0.0, 0.3), (0.5, 0.3), (0.95, 0.06)], "brass", 12 if fine else 6)
    for b in range(4):
        a = 2.0 * math.pi * b / 4 + 0.4
        along = Vector((0, math.cos(a), math.sin(a)))
        across = X.cross(along)
        rings = []
        for sh, chord, twist in ((0.16, 0.24, 55.0), (0.45, 0.4, 40.0), (0.8, 0.36, 28.0), (1.0, 0.12, 22.0)):
            tw = math.radians(twist)
            flat = across * math.cos(tw) + X * math.sin(tw)
            upv = flat.cross(along)
            mid = Vector((xs, 0.0, z)) + along * r * sh
            rings.append([mid + flat * (math.cos(2 * math.pi * j / 6) * chord * r * 0.5) + upv * (math.sin(2 * math.pi * j / 6) * 0.03 * r) for j in range(6)])
        m.skin(rings, "brass", (True, True))
    m.socket("wash.1", (xs - 1.0, 0, 0.0), (-1, 0, 0), "ship", "over her screw: the churned water rises here")
    # the sole piece under the screw from the deadwood's foot to the rudder's heel
    m.use("aft")
    xr = xs - r - 0.55
    m.box(((xs + 1.0 + xr) / 2, 0, z - r - 0.35), (xs + 1.0 - xr + 0.3, 0.3, 0.25), "antifoul")
    top = -h.keel(h.u_of(xr)) + 0.1
    high = top - (z - r - 0.25)
    name = m.part("rudder", "aft", (xr, 0.0, top), axis=(0, 0, -1), limits=[-35, 35], kind="turn", note="the rudder: plus is helm to starboard")
    m.use(name)
    long = 2.3
    plan = [(xr + 0.15, 0.0), (xr - 0.1, 0.2), (xr - long * 0.6, 0.12), (xr - long, 0.04), (xr - long, -0.04), (xr - long * 0.6, -0.12), (xr - 0.1, -0.2)]
    m.prism(plan, top - high, top, "antifoul", bottom=True)
    m.rod((xr, 0, top - 0.1), (xr, 0, top + 1.0), 0.14, "antifoul", sides=8)                                     # the rudder stock up into her


def pennant(m, yard, text, xc, high, below, fine, on=False):
    """Her pennant number on both bows: block letters `high` tall (paint `pennant`), their middles `below` the deck's edge, read
    from forward to aft on her port side and from aft to forward on her starboard side, as a man alongside reads them.
    `on` (the kaibokan; the review of 2026-11-25): painted on her side, not standing off it: each stroke a ribbon in
    `pennant.on` that lies on her side's skin (`Model.bands`, brought down onto it by `lay_on_skin`, the model's
    `info["lies_on"]` saying that a `pennant` lies on `hull`), each a few millimetres off the one before. So it casts no
    hairline of shadow and is shaded as the side under it, and in a coat that paints it out it is gone, with no ghost
    (as a raised strip in solid paint, every stroke kept a crisp dark outline)."""
    h = yard.h
    stroke = high * 0.13
    if on:
        m.info.setdefault("lies_on", {})["pennant"] = "hull"
    adv = []
    w = 0.0
    for ch in text:
        adv.append(w)
        w += (0.36 if ch == " " else 0.62 + 0.24) * high
    w -= 0.24 * high
    zc = h.deck_z(xc) - below
    m.use("fore")
    for hand in (PORT, STBD):
        start = xc + w / 2 if hand == PORT else xc - w / 2
        way = -1.0 if hand == PORT else 1.0
        for ch, a0 in zip(text, adv):
            k_on = 0                                         # (each stroke of a glyph a few millimetres off the one before)
            for line in GLYPHS.get(ch, []):
                pts = [Vector((start + way * (a0 + s * high), 0.0, zc + (t - 0.5) * high)) for s, t in line]
                for a, b in zip(pts, pts[1:]):
                    d = (b - a).normalized()
                    a, b = a - d * stroke * 0.5, b + d * stroke * 0.5
                    k = max(2, int((b - a).length / 0.08) + 1) if fine else 2
                    ps, ns = [], []
                    for i in range(k):
                        q = a.lerp(b, i / (k - 1))
                        p, n = h.side(q.x, q.z, hand)
                        ps.append(p)
                        ns.append(n)
                    if on:
                        lt, rt = [], []
                        for p, n in zip(ps, ns):
                            sd_ = d.cross(n).normalized() * stroke * 0.5
                            lt.append(p + sd_)
                            rt.append(p - sd_)
                        m.bands([lt, ps, rt], ns, "pennant", 0.006 + 0.003 * k_on)
                        k_on += 1
                    else:
                        m.strip(ps, ns, stroke * 0.5, "pennant", 0.016)


# ---- the River-class frigate ----------------------------------------------------------------------------
# Britain's ocean escort of 1942-45, the type for which the Royal Navy took up the name "frigate" again: drawn by
# the corvette's designers to merchant practice, so that the yards that built Flowers could build her, she is a
# stretched and more seaworthy Flower with twin screws, not a small destroyer. Our own model of the 1943-44 ship
# built in Britain, from the historian's measurements of the class (91.85 m by 11.18): a long forecastle deck back
# past her funnel to 0.64 of her length; a single 4-inch gun forward and another on a bandstand at the break facing
# aft; the Hedgehog on its raised, screened platform between the fore gun and the bridge; an open compass platform
# with a 20 mm gun in a tub at each wing and the Type 271 lantern at its back; a pole foremast just abaft the bridge
# with the HF/DF birdcage at its truck; one oval funnel with her boats abreast it, swung inboard; a pair of 20 mm guns
# on a bandstand over her engine room; and a long, low quarterdeck crowded with depth charges: eight throwers, two
# tiers of charges along both bulwarks, two rails over her rounded counter.

class FrigateHull(WhalerHull):
    """A River's hull: a whale-catcher's hull drawn out (her side laid out by height, running on unbroken past the step
    of her forecastle, `WhalerHull`), with a long gentle sheer forward, a straight raked stem (`stem_pow`: how her stem
    bends between her waterline and her deck; 1 is straight), a fuller run to a broad rounded counter (`aft_pow`,
    `aft_full`), and a twin-screw run: her bottom rises over her last quarter (`rise`), so that her two screws turn
    clear under her counter either side of her skeg."""

    def __init__(self, *a, stem_pow=1.0, rise=0.6, aft_pow=4.0, aft_full=0.42, **kw):
        super().__init__(*a, **kw)
        self.stem_pow, self.rise, self.aft_pow, self.aft_full = stem_pow, rise, aft_pow, aft_full

    def beam(self, u):
        if u < 0.0:
            return self.B * 0.5 * max(0.0, 1.0 - (-u) ** self.aft_pow) ** self.aft_full
        return super().beam(u)

    def point(self, u, where, hand=PORT):
        p = super().point(u, where, hand)
        if where > 0.0 and u > 0.6:
            p.x += self.lean(u) * (where ** self.stem_pow - where ** 1.3)
        return p

    def keel(self, u):
        t = self.T * (1.0 - self.trim * u)
        if u < -0.45:
            t *= 1.0 - self.rise * smooth((-u - 0.45) / 0.55)
        if u > 0.8:
            t *= 1.0 - self.forefoot * ((u - 0.8) / 0.2) ** 2
        return max(t, 0.5)

    def shares(self, u):
        s = super().shares(u)
        s[0] = -0.04             # (the boot topping's foot: on her full midship body a lower row lies half a metre down, and
        return s                 #  the face from it to her waterline would take the antifouling's red up to the sea)

    def bottom_z(self, x, y):
        """How deep her bottom is at a place under her (x along her, y out from her middle line): None outside her."""
        u = self.u_of(x)
        if not -1.0 < u < 1.0 or abs(y) >= self.half_water(u):
            return None
        lo, hi = -1.0, 0.0
        for _ in range(30):
            w = (lo + hi) * 0.5
            if abs(self.point(u, w, PORT).y) < abs(y):
                lo = w
            else:
                hi = w
        return self.point(u, (lo + hi) * 0.5, PORT).z


# Her Western Approaches coat (1942 to the autumn of 1943): white, with large straight-edged panels of pale blue and
# pale green, stepping in height along her, the two sides unlike: a blue panel low on her bow, green from under her
# bridge to her engine room, blue again on her quarter. As the corvette's: each panel is (its fore end, its after end,
# its top, paint); an end is (x at the boot topping's top, how far it runs forward per metre up her side); a top is a
# row of her side's points (`WhalerHull.rows_z`: 0-6 up to the waist's sheer line, 7-12 up the forecastle's side).
RIVER_PANELS = {
    PORT: [((37.0, 0.45), (32.4, -0.45), 6, "wa_blue"), ((32.4, -0.45), (26.9, 0.55), 3, "wa_blue"),
           ((18.6, -0.6), (8.9, 0.0), 9, "wa_green"), ((8.9, 0.0), (-2.9, 0.65), 5, "wa_green"), ((-2.9, 0.65), (-10.6, -0.5), 2, "wa_green"),
           ((-19.2, -0.6), (-29.6, 0.55), 6, "wa_blue"), ((-29.6, 0.55), (-38.6, -0.5), 2, "wa_blue")],
    STBD: [((37.2, 0.5), (31.6, 0.0), 5, "wa_blue"), ((31.6, 0.0), (24.4, -0.55), 2, "wa_blue"),
           ((13.6, 0.6), (5.9, -0.5), 10, "wa_green"), ((5.9, -0.5), (-11.9, 0.0), 4, "wa_green"),
           ((-15.8, 0.6), (-27.4, -0.6), 6, "wa_blue"), ((-27.4, -0.6), (-36.1, 0.5), 3, "wa_blue"), ((-36.1, 0.5), (-41.4, -0.4), 1, "wa_blue")],
}
# her own coat, from the autumn of 1943 (the Admiralty Standard Scheme): G45 light grey all over, with one long B20
# blue panel down each side from abaft her pennant to her quarter, from her boot topping to the deck's edge, its ends
# squared. Her side's paints carry both coats: a face's paint names the Western Approaches panel it lies in, and
# `_p` after it says that it lies within the B20 panel too, so that her file's `schemes` change only colours.
RIVER_STANDARD = {"hull": "B3B9B6", "upper": "B3B9B6", "wa_blue": "B3B9B6", "wa_green": "B3B9B6", "upper_b": "B3B9B6", "upper_g": "B3B9B6",
                  "hull_p": "3D566E", "wa_blue_p": "3D566E", "wa_green_p": "3D566E", "deck": "4E5558", "boot": "1E1E1E", "antifoul": "7A3328",
                  "lino": "5A3F33"}                               # (corticene: a dark red-brown; lighter, it read salmon-pink in the sun)
RIVER_WA = {"hull": "EEF1EC", "upper": "EEF1EC", "wa_blue": "8FB7CC", "wa_green": "9FCDBE", "upper_b": "8FB7CC", "upper_g": "9FCDBE",
            "hull_p": "EEF1EC", "wa_blue_p": "8FB7CC", "wa_green_p": "9FCDBE"}
# her pennant number (the flag superior K and three figures, in the class's range): our own number, painted in black
# block letters on both bows and smaller on both quarters
RIVER_PENNANT = "K 274"


def frigate(tag="UK", fine=True):
    """A River-class frigate, 91.85 m by 11.2 (see the notes above `FrigateHull`)."""
    S, MER = _pieces()
    uk = tag == "UK"
    paints = livery("UK" if uk else "PLAIN", "destroyer")
    if uk:
        paints.update(RIVER_STANDARD)
    paints.update({"charge": "3B403F", "pennant": "1A1A1A", "gear": "4A4F52", "bright": "9EA19C", "chain": "2B2826", "anchor": "2C2725",
                   "float": "A39B80", "grabline": "4A463C", "steel": "3A3D40", "glass.lantern": "5F7368", "mat": "8C8670",
                   "canvas": "6B6A5E"})                          # (her boats' covers: a dark weathered canvas, so a cover reads apart from its boat)
    paints["roof"], paints["door"], paints["deck_seam"] = _dark(paints["upper"], 0.8), _dark(paints["upper"], 0.82), _dark(paints["deck"], 0.8)
    if uk:
        for k_, s_, d_ in (("hull", "seam", 0.9), ("wa_blue", "seam_b", 0.9), ("wa_green", "seam_g", 0.9), ("hull_p", "seam_p", 0.82),
                           ("wa_blue_p", "seam_bp", 0.82), ("wa_green_p", "seam_gp", 0.82)):
            paints[s_] = _dark(paints[k_], d_)
    name, title = ("Frigate_UK", "Frigate, British layout (our own model)") if uk else ("Frigate", "Frigate (our own model)")
    m = Model(name, title, "ship", paints, fine)
    L = 91.85

    def F(f):                                                # (a place along her as a share of her length from the stem head)
        return (0.5 - f) * L
    lines = dict(L=L, B=11.2, D=2.55, T=3.0, step_at=F(0.64), step=2.4, sheer=1.63, sheer_aft=0.26, rake=3.5, counter=3.5, flare=0.6,
                 fine=3.0, full=0.6, bilge=2.6, wl_fore=0.82)
    shape_kw = dict(sheer_pow=3.0, trim=0.08, forefoot=0.4, boot_top=0.5, upper=(0.17, 0.34, 0.5, 0.67, 0.84, 1.0), blend=12.0)
    h = FrigateHull(**lines, **dict(shape_kw, **({} if fine else {"lower": (0.5, 1.0), "upper": (0.5, 1.0)})))
    hp = h if fine else FrigateHull(**lines, **shape_kw)     # (her panels' tops are rows of the fine hull's side, the plain one's too)
    ZB = h.boot_top
    BX = -2.6                                                # (her back breaks between her boiler and engine rooms)
    SB = h.step_at                                           # (the break of her forecastle)
    yard = Yard(m, h, break_x=BX)
    yard.soot_at, yard.rust_at = [], []
    FRAMES = 176 if fine else 48
    f0 = len(m.faces)
    yard.hull("deck", frames=FRAMES)
    f1 = len(m.faces)
    us = hull_frames(h, FRAMES, BX)
    TOP = len(hp.rows_z(0.0)) - 1                            # (the row at the deck's edge)
    P0, P1 = F(0.1625), F(0.85)                              # (the B20 panel's squared ends: the fore one clear of her scuttles)
    panels = RIVER_PANELS if uk else {PORT: [], STBD: []}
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
        if uk:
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
        return got + "_p" if P1 <= x < P0 else got

    def panel_at(x, z, hand):
        return panel(uw(x, z, hand)[0], z, hand, x)
    seam_of = {"hull": "seam", "wa_blue": "seam_b", "wa_green": "seam_g", "hull_p": "seam_p", "wa_blue_p": "seam_bp", "wa_green_p": "seam_gp"}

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
    rng = random.Random(6251)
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

    def shape(frac):
        """A weep's width down its length, as a share of its head's: it tapers to nothing."""
        return max(0.04, 1.0 - frac) ** 0.8

    def profile(kind, frac, lumpy=None):
        """How wide a streak of each kind is a share `frac` of the way down it: a weep on her grey tapers to nothing; a
        weep on her B20 panel ("dry") narrows to half its width (it dies away by fading before its foot, the
        submarine's rule); a tongue of the band ("rise") is widest at its foot; salt is a broad soft tongue, its sides
        curved and its foot round, never a wedge with straight sides."""
        if kind == "rise":
            return shape(1.0 - frac)
        if kind == "dry":
            return 1.0 - 0.5 * frac
        if kind == "salt":
            return max(0.06, 1.0 - frac ** (lumpy or 2.4)) ** 0.5
        return shape(frac)

    def width_of(wo, zt, zb, z, kind, lumpy=None):
        """How wide a laid streak is at height z."""
        return wo * profile(kind, (zt - z) / max(zt - zb, 1e-6), lumpy)

    def streak(x_, z_top, hand, long, wide, rust=0.0, salt=0.0, floor=None, core_dark=0.6, slant=0.0, rise=False, edge_dark=0.22):
        """A weep down her side from z_top, `long` at most, `wide` to either side at its head and tapering (the
        submarine's: a dark brown core, a softer edge, the long ones running into the dark band over her boot topping).
        Its points are at the heights of her side's own rows; where it crosses the top of a panel it is laid in two
        lengths, each in the paint of the skin under it. It never lies across a panel's end, which may slope, nor over
        another streak (`laid`: where they would touch, it is made narrower or left out). `slant` runs it a little aft
        as it falls, evenly (`slant` metres aft for each metre it has fallen: water on her bow runs nearly straight
        down; bent, the runs read as claw marks). `rise`: a tongue of the dark band at her waterline licking up her
        side, widest and strongest at its foot in the band and thinning to nothing at its top, so that the band's top
        edge is ragged (`edge_dark`: how dark its shoulders are against its rust).

        On her B20 panel (the review of 2026-11-24: rust there came out as salmon-orange pinstripes and carrot wedges,
        hardly darker than the blue, for rust mixed into B20 reads orange or mauve) a weep is dark brown-grey through
        and through: darkened as much as rusted, its shoulders nearly as strong as its middle, narrowing to half its
        width and fading out below its upper half; and a tongue of the band is soot, as the band there is."""
        if not fine:
            return False
        soft = bool(salt) and not rust
        if soft:
            wide *= 1.35
        low = ZB + 0.03 if floor is None else floor
        z_bot = max(z_top - long, low)
        if z_top - z_bot < 0.1:
            return False

        def bent(x0, s0, zt, z):
            return x0 - s0 * (zt - z)

        def x_at(z):
            return bent(x_, slant, z_top, z)
        on_b20 = uk and panel_at(x_at(max((z_top + z_bot) * 0.5, ZB + 0.15)), max((z_top + z_bot) * 0.5, ZB + 0.15), hand).endswith("_p")
        kind = "rise" if rise else "salt" if soft else "dry" if (rust and on_b20) else "weep"
        lumpy = random.Random(int(x_ * 100.0) + (7 if hand > 0 else 3)).uniform(1.6, 3.4) if soft else None
        for xo, wo, zt, zb, so, ko, lo in laid[hand]:
            top, bot = min(z_top, zt), max(z_bot, zb)
            if top > bot:
                for i in range(5):
                    z = top + (bot - top) * i / 4.0
                    d = abs(x_at(z) - bent(xo, so, zt, z))
                    room = d - width_of(wo, zt, zb, z, ko, lo) - 0.03
                    wide = min(wide, room / max(width_of(1.0, z_top, z_bot, z, kind, lumpy), 0.04) if kind in ("rise", "salt") else room)
        if wide < 0.06:
            return False
        for zt, zb, edges in blocked[hand]:
            top, bot = min(z_top, zt), max(z_bot, zb)
            for i in range(5 if top > bot else 0):
                z = top + (bot - top) * i / 4.0
                lo_, hi_ = edges(z)
                w_ = width_of(wide, z_top, z_bot, z, kind, lumpy)
                if x_at(z) + w_ > lo_ - 0.05 and x_at(z) - w_ < hi_ + 0.05:
                    return False
        u_mid = uw(x_at((z_top + z_bot) * 0.5), (z_top + z_bot) * 0.5, hand)[0]
        rows = h.rows_z(u_mid)
        reach = wide + 0.45
        for ex, es, k0, k1 in ends[hand]:
            z0, z1 = max(z_bot, ZB if k0 is None else rows[k0] - 0.05), min(z_top, rows[k1] + 0.05)
            if z1 <= z0:
                continue
            gaps = []
            for i in range(5):
                z = z0 + (z1 - z0) * i / 4.0
                gaps.append(x_at(z) - (ex + es * (z - ZB)))
            if min(abs(g) for g in gaps) < reach or min(gaps) < 0.0 < max(gaps):
                return False
        laid[hand].append((x_, wide, z_top, z_bot, slant, kind, lumpy))
        runs_in = floor is None and z_top - long < low
        zs = [z_top] + [z for z in reversed(rows) if z_bot + 0.03 < z < z_top - 0.03] + [z_bot]
        if soft or kind == "dry":                                # (more stations than her rows: a curved side, a soft fade)
            for i in range(1, 7):
                z = z_top - (z_top - z_bot) * i / 7.0
                if all(abs(z - z_) > 0.03 for z_ in zs):
                    zs.append(z)
            zs.sort(reverse=True)
        line = [h.side(x_at(z), z, hand) for z in zs]
        n_ = len(zs)

        def width(k):
            return width_of(1.0, z_top, z_bot, zs[k], kind, lumpy)
        kinds = [panel_at(x_at((zs[k] + zs[k + 1]) * 0.5), (zs[k] + zs[k + 1]) * 0.5, hand) for k in range(n_ - 1)]
        got = [[None] * n_ for _ in range(5)]
        a = 0
        for k in range(1, n_):
            if k < n_ - 1 and kinds[k] == kinds[a]:
                continue
            seg = list(range(a, k + 1))
            part = yard.on(x_)
            run = part.ribbon([line[i][0] for i in seg], [line[i][1] for i in seg], wide, kinds[a], 0.016,
                              taper=lambda q_, seg=seg: width(seg[min(int(round(q_ * (len(seg) - 1))), len(seg) - 1)]),
                              core=0.4 if soft else 0.68 if kind == "dry" else 0.55)
            for j in range(5):
                for ii, i in enumerate(seg):
                    got[j][i] = run[j][ii]
            a = k
        # (core and shoulders: rust, darkening; per unit of `rust`)
        if kind == "dry":                                       # (the review of round 2: at 0.6, 0.68, 0.33, 0.37 a weep came out 10-15
            cw, cb, sw, sb = 0.9, 0.9, 0.72, 0.76               # under the panel, r-b about +2, and was lost from the battle camera;
            #                                                     at 0.85, 0.6, 0.5, 0.38 its head was 11-14 under, its body 1-6.
            #                                                     Now darkened as much as rusted, shoulders nearly as strong as
            #                                                     its middle: a head 20-34 under the panel, r-b +5 to +15 in the
            #                                                     battle camera, dark brown-grey, never salmon)
        elif rise:
            on_b20_band = uk and panel_at(x_, ZB + 0.3, hand).endswith("_p")
            cw, cb, sw, sb = (0.2, core_dark, 0.16, edge_dark) if on_b20_band else (0.5, core_dark, 0.4, edge_dark)
        else:
            cw, cb, sw, sb = 1.0, core_dark, 0.8, edge_dark
        for k, z in enumerate(zs):
            frac_up = (z - z_bot) / (z_top - z_bot)
            if rise:
                fade = ((z_top - z) / (z_top - z_bot)) ** 0.7
            elif kind == "dry":                                 # (full strength down its upper half, then dying away)
                fade = min(1.0, frac_up / 0.55) ** 0.9
                if runs_in:
                    fade = 0.45 + 0.55 * fade
            else:
                fade = frac_up ** (0.6 if not soft else 1.2)
                if runs_in:
                    fade = 0.45 + 0.55 * fade
            if rust:
                stains[_key(got[2][k])], dark[_key(got[2][k])] = cw * rust * fade, cb * rust * fade
                for j in (1, 3):
                    stains[_key(got[j][k])], dark[_key(got[j][k])] = sw * rust * fade, sb * rust * fade
            if salt:
                if soft:                                         # (palest a quarter of the way down its middle)
                    fade *= 0.55 + 0.45 * min(1.0, (z_top - z) / (0.25 * (z_top - z_bot)))
                pale[_key(got[2][k])] = salt * fade
                pale[_key(got[1][k])] = pale[_key(got[3][k])] = (0.3 if soft else 0.75) * salt * fade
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

    # ---- the forecastle: jackstaff, hawse pipes and anchors, windlass, breakwater -----------------------------
    m.use("fore")
    jx = F(0.008)
    m.rod((jx, 0, deck(jx) - 0.05), (jx + 0.3, 0, deck(jx) + 2.6), 0.045, "upper", rb=0.03, sides=6)
    m.socket("jack", (jx + 0.3, 0, deck(jx) + 2.6), (1, 0, 0), "fore", "the jack flies from the staff on her stem head")
    xh, wx = F(0.055), F(0.085)
    zw = deck_at(wx, 0.0) - 0.02
    gyp = Vector((wx + 0.05, 0.55, zw + 0.68))                # (the port gypsy's middle; the starboard one's mirrors it)
    hawse = []
    for hand in (PORT, STBD):
        yh = hand * 1.25
        zh = deck_at(xh, yh)
        m.lathe((xh, yh, zh - 0.1), Z, [(0.0, 0.32), (0.14, 0.32), (0.17, 0.24)], "steel", 20 if fine else 6)      # the hawse pipe's mouth on deck
        m.disc((xh, yh, zh + 0.075), Z, 0.23, "black", 16 if fine else 6)
        a_ = Vector((xh - 0.24, yh, zh + 0.09))
        b_ = Vector((gyp.x + 0.22, hand * gyp.y, gyp.z + 0.3))
        if fine:                                             # the cable up over the windlass's gypsy, link by link
            nl = int((a_ - b_).length / 0.11)
            d_ = (b_ - a_).normalized()
            yaw = math.degrees(math.atan2(d_.y, d_.x))
            pitch = math.degrees(math.asin(max(-1.0, min(1.0, d_.z))))
            for k in range(nl + 1):
                p = a_.lerp(b_, k / nl)
                p.z = max(p.z, deck_at(p.x, p.y) + 0.07)
                m.box(p, (0.16, 0.1, 0.035) if k % 2 else (0.16, 0.035, 0.1), "chain", yaw=yaw, pitch=pitch)
        else:
            m.box((a_ + b_) * 0.5, ((a_ - b_).length, 0.12, 0.1), "chain", yaw=math.degrees(math.atan2(b_.y - a_.y, b_.x - a_.x)))
        # on her bow, high up: the hawse hole with its bolster, and the stockless anchor housed in it
        p, n = h.side(xh + 0.55, deck(xh + 0.55) - 1.2, hand)
        m.lathe(p - n * 0.04, n, [(0.0, 0.4), (0.11, 0.4), (0.14, 0.3)], "upper", 24 if fine else 6)
        m.disc(p + n * 0.145, n, 0.29, "black", 20 if fine else 6)
        along = Vector((n.y * -hand, n.x * hand, 0.0)).normalized() if abs(n.z) < 0.99 else X
        down = n.cross(along).normalized()
        if down.z > 0:
            down = -down
        stockless_anchor(m, p + n * 0.14, n, down, along, fine)
        hawse.append((p, n, down, along))
        yard.rust_at.append((p.x, p.y, p.z, 3.0))
    # the windlass: a bed, its body, a gypsy each side with its whelps worn bright, a warping drum outboard of each,
    # its two cylinders aft and the navel pipes down to the cable locker
    m.box((wx, 0, zw + 0.1), (1.3, 2.1, 0.2), "gear")
    m.box((wx, 0, zw + 0.5), (0.95, 1.0, 0.6), "gear")
    if fine:
        m.lathe((wx, 0, zw + 0.8), X, [(-0.47, 0.0), (-0.47, 0.33), (0.47, 0.33), (0.47, 0.0)], "gear", 28, caps=(False, False))
        for s in (-1, 1):
            g = Vector((gyp.x, s * gyp.y, gyp.z))
            m.lathe(g - Y * s * 0.13, Y * s, [(0.0, 0.2), (0.05, 0.37), (0.21, 0.37), (0.26, 0.2)], "gear", 28)
            for k in range(7):
                a = 2 * math.pi * k / 7
                q = g + Vector((math.cos(a) * 0.38, 0.0, math.sin(a) * 0.38))
                m.box(q, (0.07, 0.12, 0.07), "bright", yaw=0.0, pitch=-math.degrees(a))
            w_ = Vector((wx + 0.05, s * 0.98, zw + 0.6))
            m.lathe(w_ - Y * s * 0.18, Y * s, [(0.0, 0.0), (0.0, 0.26), (0.04, 0.26), (0.05, 0.21), (0.31, 0.2), (0.32, 0.26), (0.36, 0.26), (0.36, 0.0)], "gear", 28)
            m.lathe(w_ - Y * s * 0.13, Y * s, [(0.0, 0.215), (0.26, 0.205)], "bright", 28, caps=(False, False))
            m.rod((wx - 0.44, s * 0.26, zw + 0.36), (wx - 0.8, s * 0.26, zw + 0.36), 0.17, "gear", sides=24)
            m.lathe((wx - 0.81, s * 0.26, zw + 0.36), -X, [(0.0, 0.19), (0.04, 0.19), (0.05, 0.12), (0.1, 0.05)], "gear", 24)
            m.lathe((wx - 0.58, s * 0.82, zw - 0.02), Z, [(0.0, 0.24), (0.08, 0.24), (0.1, 0.18)], "gear", 20)
            m.disc((wx - 0.58, s * 0.82, zw + 0.1), Z, 0.18, "black", 20)
        m.rod((wx + 0.05, -1.17, zw + 0.68), (wx + 0.05, 1.17, zw + 0.68), 0.07, "gear", sides=24)
    feet.append((wx, 0.0, 0.72, 1.1))
    # the breakwater: a V of plate across her, its point forward, stiffened behind
    xb = F(0.12)
    span = min(3.4, h.half_at(xb - 1.0) - 0.3)
    for hand in (PORT, STBD):
        a_ = Vector((xb + 0.35, 0.0, deck_at(xb + 0.35, 0.0) - 0.05))
        b_ = Vector((xb - 1.0, hand * span, deck_at(xb - 1.0, span) - 0.05))
        plate(m, [a_, b_, b_ + Z * 0.85, a_ + Z * 0.9], 0.04, "upper")
        if fine:
            for t in (0.2, 0.45, 0.7, 0.92):
                c = a_.lerp(b_, t)
                m.box((c.x - 0.18, c.y, c.z + 0.4), (0.36, 0.04, 0.74), "upper", yaw=math.degrees(math.atan2(b_.y - a_.y, b_.x - a_.x)) + 90.0)
            m.rod(a_ + Z * 0.9, b_ + Z * 0.85, 0.03, "upper", sides=8)                                   # its rolled top edge
    # bollards and fairleads, mushroom vents, a hatch
    for bx_, by in ((F(0.068), 2.0), (F(0.135), 3.2)):
        for hand in (PORT, STBD):
            y_ = hand * min(by, h.half_at(bx_) - 0.6)
            bitts(yard, bx_, y_, deck_at(bx_, y_) - 0.02, k=0.72)
            feet.append((bx_, y_, 0.64, 0.3))
    hx_ = F(0.105)
    zh_ = deck_at(hx_, 0.0) - 0.02
    m.box((hx_, 0, zh_ + 0.2), (1.0, 1.1, 0.4), "upper")                                        # a hatch to the cable locker
    m.box((hx_, 0, zh_ + 0.43), (1.06, 1.16, 0.06), "deck")
    feet.append((hx_, 0.0, 0.55, 0.6))
    for vx, vy in ((F(0.232), 3.7),):
        for hand in (PORT, STBD):
            mushroom(yard, vx, hand * vy, deck_at(vx, vy) - 0.02, r=0.3, high=0.9)
            feet.append((vx, hand * vy, 0.25, 0.25))

    # ---- her two 4-inch guns: each a single HA/LA gun on its pedestal behind an open-backed shield --------------
    mains = []

    def four_inch(gx, zt, letter, aft):
        """A single QF 4-inch gun of 40 calibres on its HA/LA mounting, trained ahead (`aft`: astern), standing on the
        platform at height zt: a bolted pedestal, the carriage and the cradle's cheeks, the open-backed shield (2.1 m
        across, 1.9 high, 1.4 deep: a sloped front with a slot for the gun, sides that fall away aft, a short roof,
        a rolled lip along its open edges, bolts along its joints and round the slot, a hinged shutter over each sight
        port), and the gun with 3.3 m of it beyond the shield. Soot round the slot, rust along the shield's edges."""
        rot = Matrix.Rotation(math.radians(180.0 if aft else 0.0), 3, "Z")
        o = Vector((gx, 0.0, zt))

        def W(p):
            return o + rot @ Vector(p)
        lx, ly = rot @ X, rot @ Y
        yaw0 = 180.0 if aft else 0.0
        part0 = yard.half(gx)
        m.use(part0)
        m.lathe(o, Z, [(0.0, 0.62), (0.05, 0.62), (0.08, 0.52), (0.14, 0.47)], "upper", 32 if fine else 8)          # the pedestal's foot
        if fine:
            for k in range(10):
                a_ = 2 * math.pi * (k + 0.5) / 10
                q = o + Vector((math.cos(a_) * 0.565, math.sin(a_) * 0.565, 0.05))
                m.lathe(q, Z, [(0.0, 0.026), (0.013, 0.026), (0.026, 0.012)], "upper", 6)
        tn = m.part(f"turret.{letter}", part0, tuple(o), axis=(0, 0, -1), limits=[-150, 150], kind="turn",
                    note="a 4-inch gun's mounting: trains; plus turns it clockwise seen from above, so its bearing is its rest bearing plus the turn "
                         f"(0 ahead, 90 to starboard, 180 astern); rest bearing {int(yaw0)}; about 12 degrees a second; "
                         + ("the bridge masks it astern" if not aft else "the funnel and the bridge mask it ahead"))
        m.parts[m.part_at[tn]].rest, m.parts[m.part_at[tn]].rate = yaw0, 12.0
        m.use(tn)
        m.lathe(o + Z * 0.14, Z, [(0.0, 0.47), (0.03, 0.5), (0.1, 0.5), (0.14, 0.36), (0.64, 0.27), (0.7, 0.31)], "upper", 32 if fine else 8)   # the pedestal and its training ring
        if fine:
            eased_box(m, W((0.05, 0.0, 0.88)), lx, Z, (0.85, 0.72, 0.18), "upper", r=0.03, bevel=0.02)                  # the carriage
            for s in (-1, 1):
                eased_box(m, W((0.14, s * 0.28, 1.05)), lx, Z, (0.92, 0.07, 0.46), "upper", r=0.015, bevel=0.012)      # the cradle's cheeks
                m.lathe(W((0.35, s * 0.31, 1.05)), ly * s, [(0.0, 0.09), (0.05, 0.09), (0.06, 0.07)], "upper", 16)     # their trunnion bosses
        else:
            m.box(W((0.05, 0, 0.88)), (0.85, 0.72, 0.18), "upper", yaw=yaw0)
            for s in (-1, 1):
                m.box(W((0.14, s * 0.28, 1.05)), (0.92, 0.07, 0.46), "upper", yaw=yaw0)

        def front(y, zr):
            return W((0.85 - (zr - 0.3) / 1.6 * 0.25, y, zr))
        ST, SC = 2.2, 2.05                                       # (the shield's top over the platform; where its chamfer begins)
        HW = 1.05                                                # (half its breadth)
        SW, S0, S1 = 0.17, 0.66, 1.58                            # (the slot: half its width, its foot, its head)
        nf = rot @ Vector((1.0, 0.0, 0.25 / 1.6)).normalized()   # (the way the front faces)
        TH = 0.05

        def chamfer(y):
            q = front(y, ST)
            return q - lx * 0.15
        for y0, y1, z0, z1 in ((SW, HW, 0.3, SC), (-HW, -SW, 0.3, SC), (-SW, SW, 0.3, S0), (-SW, SW, S1, SC)):
            plate(m, [front(y0, z0), front(y1, z0), front(y1, z1), front(y0, z1)], TH, "upper")
        plate(m, [front(HW, SC), front(-HW, SC), chamfer(-HW), chamfer(HW)], TH, "upper")
        for s in (-1, 1):
            plate(m, [front(s * HW, 0.3), front(s * HW, SC), chamfer(s * HW), W((0.05, s * HW, ST)), W((-0.55, s * HW, 1.5)), W((-0.55, s * HW, 0.3))], TH, "upper")
        plate(m, [chamfer(HW), chamfer(-HW), W((0.05, -HW, ST)), W((0.05, HW, ST))], TH, "upper")
        if fine:
            lip = []
            for s in (-1, 1):                                   # the rolled lip along the open edges
                back = [W((-0.55, s * (HW + 0.02), 0.3)), W((-0.55, s * (HW + 0.02), 1.5)), W((0.05, s * (HW + 0.02), ST))]
                for a, b in zip(back, back[1:]):
                    m.rod(a, b, 0.03, "upper", sides=12)
                m.ball(back[1], 0.03, "upper", 12, 6)
                lip.append((s, back))
            m.rod(W((0.05, HW + 0.02, ST + 0.005)), W((0.05, -HW - 0.02, ST + 0.005)), 0.03, "upper", sides=12)
            for s in (-1, 1):
                m.ball(W((0.05, s * (HW + 0.02), ST + 0.005)), 0.03, "upper", 12, 6)
            out = nf * (TH * 0.5 + 0.02)                        # the slot's frame, proud of the front, and its dark lining
            for a, b in ((front(-SW - 0.04, S0 - 0.04), front(SW + 0.04, S0 - 0.04)), (front(SW + 0.04, S1 + 0.04), front(-SW - 0.04, S1 + 0.04)),
                         (front(SW + 0.04, S0 - 0.04), front(SW + 0.04, S1 + 0.04)), (front(-SW - 0.04, S1 + 0.04), front(-SW - 0.04, S0 - 0.04))):
                m.rod(a + out, b + out, 0.035, "upper", sides=4, smooth=False)
            for a, b in ((front(-SW, S0), front(SW, S0)), (front(SW, S0), front(SW, S1)), (front(SW, S1), front(-SW, S1)), (front(-SW, S1), front(-SW, S0))):
                plate(m, [a + nf * 0.03, b + nf * 0.03, b - nf * 0.16, a - nf * 0.16], 0.01, "black")

            def bolt(p, way):
                m.lathe(p, way, [(0.0, 0.024), (0.012, 0.024), (0.022, 0.011)], "upper", 6)
            for s in (-1, 1):                                   # bolts along the joint of the front and each side
                zr = 0.4
                while zr < SC - 0.05:
                    q = front(s * HW, zr)
                    bolt(q - lx * 0.06 + ly * s * TH * 0.5, ly * s)
                    zr += 0.16
            for zr in (S0 - 0.12, S1 + 0.12):                   # and round the slot
                for k in range(-2, 3):
                    bolt(front(k * 0.11, zr) + nf * TH * 0.5, nf)
            for s in (-1, 1):
                zr = S0
                while zr < S1 + 0.01:
                    bolt(front(s * (SW + 0.12), zr) + nf * TH * 0.5, nf)
                    zr += 0.17
            for s in (-1, 1):                                   # the layer's and trainer's sight ports, their shutters, telescopes, handwheels
                m.box(front(s * 0.55, 1.28) + nf * 0.03, (0.05, 0.2, 0.13), "black", yaw=yaw0)
                hinge = front(s * 0.55, 1.38) + nf * 0.04
                m.rod(hinge - ly * 0.13, hinge + ly * 0.13, 0.014, "upper", sides=6)
                lid = (nf * math.cos(math.radians(55.0)) + Z * math.sin(math.radians(55.0))).normalized()
                plate(m, [hinge - ly * 0.13, hinge + ly * 0.13, hinge + ly * 0.13 + lid * 0.2, hinge - ly * 0.13 + lid * 0.2], 0.02, "upper")
                m.rod(W((0.0, s * 0.55, 1.24)), front(s * 0.55, 1.28) - lx * 0.02, 0.045, "steel", sides=12)
                w_ = W((-0.15, s * 0.45, 1.0))
                m.rod(w_, w_ + ly * s * 0.12, 0.02, "steel", sides=6)
                m.lathe(w_ + ly * s * 0.12, ly * s, [(0.0, 0.17), (0.025, 0.17)], "steel", 20)
                m.box(front(s * 0.7, 1.2) - lx * 0.08, (0.08, 0.05, 1.5), "upper", yaw=yaw0, pitch=9.0 * (-1 if aft else 1))    # stiffeners inside its front
            m.box(W((-0.5, 0.6, 0.55)), (0.4, 0.35, 0.5), "upper", yaw=yaw0)                                                 # the fuze-setting tray
            # soot round the slot, on the front's face: a frame of ribbon, darkest at the slot
            ring = []
            for wd, ht in ((SW + 0.1, 0.1), (SW + 0.24, 0.22), (SW + 0.42, 0.36)):
                loop = [(-wd, S0 - ht), (0.0, S0 - ht), (wd, S0 - ht), (wd, (S0 + S1) * 0.5), (wd, S1 + ht), (0.0, S1 + ht), (-wd, S1 + ht), (-wd, (S0 + S1) * 0.5), (-wd, S0 - ht)]
                ring.append([front(y_, z_) + nf * TH * 0.5 for y_, z_ in loop])
            got = m.bands(ring, [nf] * len(ring[0]), "upper", 0.012)
            for row, val in zip(got, (0.42, 0.18, 0.0)):
                for v in row:
                    dark[_key(v)] = val
            # rust along the open edges and the foot of the side plates, on their outer faces
            for s, back in lip:
                edge = [W((-0.53, s * (HW + TH * 0.5), 0.32)), W((-0.5, s * (HW + TH * 0.5), 1.47)), W((0.02, s * (HW + TH * 0.5), ST - 0.03))]
                lines_ = [edge, [p + lx * 0.07 - Z * 0.03 for p in edge], [p + lx * 0.17 - Z * 0.08 for p in edge]]
                got = m.bands(lines_, [ly * s] * len(edge), "upper", 0.012)
                for row, (wv, dv) in zip(got, ((0.55, 0.15), (0.22, 0.05), (0.0, 0.0))):
                    for v in row:
                        stains[_key(v)], dark[_key(v)] = wv, dv
                foot = [W((x_, s * (HW + TH * 0.5), 0.33)) for x_ in (-0.53, -0.1, 0.35, 0.8)]
                lines_ = [foot, [p + Z * 0.06 for p in foot], [p + Z * 0.18 for p in foot]]
                got = m.bands(lines_, [ly * s] * len(foot), "upper", 0.012)
                for row, (wv, dv) in zip(got, ((0.5, 0.12), (0.2, 0.04), (0.0, 0.0))):
                    for v in row:
                        stains[_key(v)], dark[_key(v)] = wv, dv
        # the gun: 4.06 m of barrel, a breech ring, a plain chase, its cradle, recoil cylinder and run-out spring case
        piv = W((0.35, 0.0, 1.05))
        gn = m.part(f"turret.{letter}.gun.1", tn, tuple(piv), axis=tuple(-ly), limits=[-10, 80], slide=tuple(-lx), slide_limits=[0.0, 0.45], kind="turn",
                    note="a gun: plus lifts the muzzle (-10 to 80: a high-angle gun); slides back along its own length when it fires")
        m.use(gn)
        e = math.radians(5.0)
        ax = (lx * math.cos(e) + Z * math.sin(e)).normalized()
        m.lathe(piv - ax * 0.3, ax, [(0.0, 0.155), (0.32, 0.155), (0.36, 0.125), (1.1, 0.108), (3.96, 0.082), (4.0, 0.086), (4.06, 0.086)], "upper", 24 if fine else 6, caps=(True, False))
        tip = piv + ax * 3.76
        m.disc(tip, ax, 0.086, "upper", 24 if fine else 6)
        m.disc(tip + ax * 0.005, ax, 0.051, "black", 20 if fine else 6)
        upg = ax.cross(ly).normalized()
        if upg.z < 0:
            upg = -upg
        m.rod(piv - ax * 0.45 - upg * 0.22, piv + ax * 1.25 - upg * 0.22, 0.09, "upper", sides=20 if fine else 5)          # the recoil cylinder under it
        m.box(piv - ax * 0.42, (0.26, 0.36, 0.36), "steel", yaw=yaw0, pitch=5.0 if not aft else -5.0)                      # the breech block
        if fine:
            m.rod(piv - ax * 0.4 + upg * 0.19, piv + ax * 1.0 + upg * 0.19, 0.058, "upper", sides=16)                     # the run-out spring case over it
            m.box(piv - ax * 0.85 - upg * 0.05, (0.55, 0.24, 0.06), "steel", yaw=yaw0, pitch=5.0 if not aft else -5.0)       # the loading tray
            m.lathe(piv - ax * 0.55 - ly * 0.1, -ly, [(0.0, 0.06), (0.05, 0.06)], "steel", 10)                              # the firing lever's boss
        m.socket(f"muzzle.turret.{letter}.1", tip, ax, gn, "flash, smoke and the shell leave here")
        mains.append((tn, [gn], gx, aft))
        m.use(part0)
        return tn

    def ready_lockers(xs, y_, part=None):
        """Ready-use ammunition lockers, a pair of them side by side, lids hinged aft, hasps on their fronts."""
        for lx in xs:
            for hand in (PORT, STBD):
                ly = hand * min(y_, h.half_at(lx) - 0.95)
                z_ = deck_at(lx, ly) - 0.02
                yard.on(lx)
                m.box((lx, ly, z_ + 0.45), (0.95, 0.62, 0.9), "upper")
                if fine:
                    m.box((lx, ly, z_ + 0.925), (1.0, 0.68, 0.05), "upper")
                    m.rod((lx - 0.48, ly - 0.32, z_ + 0.94), (lx - 0.48, ly + 0.32, z_ + 0.94), 0.018, "upper", sides=6)
                    for s in (-0.25, 0.25):
                        m.box((lx + 0.485, ly + s, z_ + 0.84), (0.02, 0.05, 0.12), "steel")
                feet.append((lx, ly, 0.6, 0.3))

    # A gun: on a low ring on the forecastle
    gxA = F(0.15)
    ztA = deck(gxA) + 0.26
    m.use("fore")
    m.lathe((gxA, 0, deck(gxA) - 0.3), Z, [(0.0, 1.75), (ztA - deck(gxA) + 0.3, 1.75)], "upper", 40 if fine else 10, caps=(False, False))
    m.disc((gxA, 0, ztA), Z, 1.75, "deck", 40 if fine else 10)
    if fine:
        m.lathe((gxA, 0, ztA - 0.02), Z, [(0.0, 1.8), (0.04, 1.8)], "upper", 40, caps=(False, False))                  # its rim
        for s in (-1, 1):                                                                                                # its steps, abaft
            m.box((gxA - 1.85, s * 0.5, deck(gxA - 1.85) + 0.1), (0.3, 0.55, 0.2), "upper")
    four_inch(gxA, ztA, "A", False)
    ready_lockers((F(0.18) + 0.35, F(0.18) - 0.75), 2.95)

    # ---- the Hedgehog, in B position: on a raised platform behind a splinter screen, twenty-four bombs on their
    # spigots in four rows of six on a cradle tilted forward, the rows and the outer spigots splayed so that the
    # bombs fall in a ring ahead of her
    hx = F(0.205)
    zlo = deck(hx - 1.85) - 0.04
    zP = deck(hx) + 1.2
    m.use("fore")
    yard.house(hx + 1.8, hx - 1.8, 1.7, zlo, zP - zlo, r=0.4, top="deck", rail=False, walls=False, part="fore")
    hh_line = [(hx - 1.72, 1.7), (hx + 1.25, 1.7), (hx + 1.62, 1.45), (hx + 1.72, 0.9), (hx + 1.75, 0.0), (hx + 1.72, -0.9), (hx + 1.62, -1.45), (hx + 1.25, -1.7), (hx - 1.72, -1.7)]
    S.bulwark(m, hh_line, zP, zP + 1.05, 0.05, "upper")
    if fine:
        S.plating(m, Model.round_rect(hx + 1.8, hx - 1.8, -1.7, 1.7, 0.4, 3), zlo + 0.1, zP - 0.05, [], every=1.2)
        S.plating_line(m, hh_line, zP + 0.04, zP + 1.0, [zP + 0.55], every=1.15)
        inclined_ladder(m, (hx - 3.0, 0.0, deck_at(hx - 3.0, 0.0)), (hx - 1.82, 0.0, zP), wide=0.6)
        for s in (-1, 1):                                                                       # stays behind the screen
            for x_ in (hx - 1.0, hx + 0.2, hx + 1.1):
                m.box((x_, s * 1.62, zP + 0.42), (0.05, 0.12, 0.8), "upper")
    feet.append((hx, 0.0, 0.0, 0.0))
    # the mounting (the review of 2026-11-24: its bombs had fanned out of the screen like a bunch, crossing, with no bed
    # to be seen): a pedestal and two trunnion standards carrying the spigot bed, tilted 15 degrees forward, its plate
    # and its four cross-beams showing just over the screen's lip; on each beam a straight row of six spigots, parallel
    # but for a slight fan, the forward rows a little flatter than the after ones, so that no bomb crosses another
    m.box((hx + 0.1, 0, zP + 0.12), (1.5, 1.2, 0.24), "upper")
    m.box((hx + 0.1, 0, zP + 0.55), (0.9, 0.8, 0.7), "upper")                                  # (the pedestal)
    tilt = math.radians(15.0)
    cf, cu = Vector((math.cos(tilt), 0.0, -math.sin(tilt))), Vector((math.sin(tilt), 0.0, math.cos(tilt)))    # (the bed's ways: along it, up off it)
    cc = Vector((hx + 0.1, 0.0, zP + 1.08))
    for s in (-1, 1):
        m.box((hx + 0.1, s * 1.33, zP + 0.66), (0.42, 0.13, 0.84), "upper")                     # the trunnion standards
        m.lathe((hx + 0.1, s * 1.27, cc.z), Y * s, [(0.0, 0.13), (0.14, 0.13), (0.16, 0.1)], "upper", 14 if fine else 6)
    if fine:
        eased_box(m, cc, cf, cu, (2.05, 2.45, 0.1), "upper", r=0.03, bevel=0.02)               # the spigot bed's plate
        m.rod(cc - Y * 1.3, cc + Y * 1.3, 0.07, "upper", sides=12)                              # its trunnion shaft
        for k in range(3):                                                                       # its webs under the plate
            eased_box(m, cc - cu * 0.16 + cf * ((k - 1) * 0.7), cf, cu, (0.08, 2.3, 0.22), "upper", r=0.01, bevel=0.01)
    else:
        m.box(cc, (2.05, 2.45, 0.1), "upper", pitch=-15.0)
    for row in range(4):                                         # (row 0 the aftmost)
        beam_c = cc + cf * ((row - 1.5) * 0.44) + cu * 0.11
        if fine:
            eased_box(m, beam_c, cf, cu, (0.17, 2.35, 0.12), "steel", r=0.015, bevel=0.01)       # the row's cross-beam
        el = math.radians(66.0 - row * 3.0)                      # (the after rows steeper)
        for col in range(6):
            yc = (col - 2.5) * 0.38
            fan = math.radians((col - 2.5) * 1.0)                # (the slight fan of the pattern, outward)
            way = Vector((math.cos(el) * math.cos(fan), math.cos(el) * math.sin(fan), math.sin(el))).normalized()
            base = beam_c + Y * yc + cu * 0.06
            m.rod(base, base + way * 0.5, 0.032, "steel", sides=8 if fine else 4)                 # the spigot
            if fine:
                m.lathe(base, way, [(0.0, 0.07), (0.04, 0.07), (0.05, 0.04)], "steel", 10)         # its foot on the beam
                m.lathe(base + way * 0.04, way, [(0.0, 0.03), (0.02, 0.085), (0.1, 0.085), (0.12, 0.045), (0.55, 0.043)], "steel", 10)   # the tail's ring and tube
                m.lathe(base + way * 0.5, way, [(0.0, 0.05), (0.06, 0.082), (0.16, 0.09), (0.42, 0.088), (0.56, 0.065), (0.64, 0.03), (0.67, 0.0)], "charge", 12)
            else:
                m.rod(base + way * 0.45, base + way * 1.1, 0.09, "charge", sides=4)
    m.socket("hedgehog", cc + cu * 1.0 + cf * 0.2, (math.cos(math.radians(60.0)), 0, math.sin(math.radians(60.0))), "fore",
             "the Hedgehog: twenty-four bombs are thrown from here in a ripple, to fall in a ring about 40 m across some 200-250 m ahead")
    yard.fire_points.append((hx, 0.0, zP))

    # ---- the bridge: the wheelhouse on the forecastle (a flat front 3 m wide with rounded corners, square ports),
    # a smaller chart house on its roof, and over that the open compass platform behind its screen: a 20 mm gun in a
    # tub at each wing, the small rangefinder, and the Type 271 lantern on its office at the back -------------------
    b0, bm, b1 = F(0.25), F(0.295), F(0.34) - 0.2                  # (its front, where its rounded front part ends, its after end)
    BH = 3.8
    zf = deck(b1) - 0.04
    t1 = 7.6                                                     # (the wheelhouse roof)
    zp = 9.4                                                     # (the compass platform's floor)

    def bridge_paint(mid, n_):
        if uk and n_.x > 0.35 and mid.z < t1 - 0.05:
            return "upper_g"                                     # (a pale green face to her wheelhouse)
        if uk and n_.y > 0.7 and mid.x < bm + 1.0:
            return "upper_b"                                     # (and a pale blue flank to port, abaft its front)
        if uk and n_.y < -0.7 and mid.x > bm - 1.5 and mid.z > t1 - 1.6:
            return "upper_b"                                     # (and a high blue band to starboard, forward)
        return "upper"
    m.use("fore")
    yard.house(b0, bm, BH, zf, t1 - zf, paint=bridge_paint, r=2.3, top="deck", rail=False, walls=False, square=(False, True), steps=10 if fine else 1, part="fore")
    yard.house(bm, b1, BH, zf, t1 - zf, paint=bridge_paint, r=0.5, top="deck", rail=False, walls=False, square=(True, False), part="fore")
    cxr = b0 - 2.3                                               # (the middle of its front corners' round)
    holes_w = []                                                 # (scuttles and ports in her houses' walls: (x, y, z, hand, wall key))
    if fine:
        S.plating(m, Model.round_rect(b0, bm, -BH, BH, 2.3, 10), zf + 0.1, t1 - 0.08, [zf + 1.3], every=1.4, skip=((bm - 0.1, bm + 0.1),))
        S.plating(m, Model.round_rect(bm, b1, -BH, BH, 0.5, 3), zf + 0.1, t1 - 0.08, [zf + 1.3], every=1.4, skip=((bm - 0.1, bm + 0.1),))
        # her square ports: across the front and round its corners, and along each side
        spots = [(b0 + 0.02, y_, 0.0) for y_ in (-0.9, -0.3, 0.3, 0.9)]
        for hand in (PORT, STBD):
            for a in (28.0, 58.0):
                r_ = math.radians(a)
                spots.append((cxr + 2.32 * math.cos(r_), hand * (BH - 2.3 + 2.32 * math.sin(r_)), hand * a))
        for wx_, wy_, wa in spots:
            m.box((wx_, wy_, t1 - 0.85), (0.06, 0.46, 0.46), "glass", yaw=wa)
            c_ = Vector((wx_, wy_, t1 - 0.85))
            for dz_, dy_ in ((0.27, 0.0), (-0.27, 0.0)):
                m.box(c_ + Z * dz_, (0.08, 0.56, 0.06), "upper", yaw=wa)
            for s_ in (-1, 1):
                ang = math.radians(wa)
                m.box(c_ + Vector((-math.sin(ang), math.cos(ang), 0)) * s_ * 0.27, (0.08, 0.06, 0.6), "upper", yaw=wa)
        for hand in (PORT, STBD):
            side_paint = bridge_paint(Vector((16.0, hand * BH, zf + 1.0)), Vector((0, hand, 0)))
            for sx in (18.3, 17.2, 16.1):
                c_ = Vector((sx, hand * (BH + 0.03), t1 - 0.85))
                m.box(c_, (0.46, 0.06, 0.46), "glass")
                for dz_ in (0.27, -0.27):
                    m.box(c_ + Z * dz_, (0.56, 0.08, 0.06), "upper")
                for s_ in (-1, 1):
                    m.box(c_ + X * s_ * 0.27, (0.06, 0.08, 0.6), "upper")
                holes_w.append((sx, hand * BH, t1 - 1.12, hand, ("bridge", hand)))
            m.box((15.2, hand * (BH + 0.02), zf + 0.98), (0.75, 0.05, 1.85), "door")
            m.box((14.9, hand * (BH + 0.05), zf + 1.2), (0.08, 0.04, 0.08), "steel")
            m.box((15.2, hand * (BH + 0.03), zf + 1.94), (0.95, 0.07, 0.06), "upper")                 # its drip moulding
            carley(m, (19.6, hand * (BH + 0.13), zf + 1.05), (0, hand, 0), long=2.2, wide=1.05, wall_paint=side_paint)
    # the chart house on the wheelhouse roof, and the compass platform over it
    yard.house(21.2, 16.0, 2.6, t1, zp - 0.25 - t1, r=1.4, top="deck", rail=False, walls=False, steps=6 if fine else 1, part="fore")
    if fine:
        S.plating(m, Model.round_rect(21.2, 16.0, -2.6, 2.6, 1.4, 6), t1 + 0.08, zp - 0.3, [], every=1.3)
        for hand in (PORT, STBD):
            for sx in (19.2, 17.6):
                wall_scuttle(m, (sx, hand * 2.6, t1 + 0.9), (0, hand, 0), "upper", r=0.14)
                holes_w.append((sx, hand * 2.6, t1 + 0.68, hand, ("chart", hand)))
            m.box((18.4, hand * 2.62, t1 + 0.78), (0.7, 0.05, 1.4), "door")
            S.railing(m, [(b0 - 1.0, hand * (BH - 0.12), t1), (b1 + 0.25, hand * (BH - 0.12), t1)], high=1.0, every=1.5)
    PR, PH = 2.25, 3.75
    pcx = b0 + 0.3 - PR
    arc_p = [(pcx + PR * math.cos(math.radians(a)), (PH - PR) + PR * math.sin(math.radians(a))) for a in range(90, -1, -10)]
    arc_s = [(pcx + PR * math.cos(math.radians(a)), -(PH - PR) - PR * math.sin(math.radians(a))) for a in range(0, 91, 10)]
    pa = 15.2                                                    # (the platform's after end)
    plan = [(pa, PH)] + arc_p + arc_s + [(pa, -PH)]
    m.prism(plan, zp - 0.25, zp, "upper", top_paint="lino")
    if fine:
        for hand in (PORT, STBD):                                # its brackets under the overhang, to the wheelhouse roof
            for x_ in (b0 - 0.4, 19.0, 16.6):
                y_ = hand * (PH - 0.25)
                m.rod((x_, y_ * 0.95, t1), (x_, y_, zp - 0.26), 0.06, "upper", sides=8)
    WX = F(0.29)
    for hand in (PORT, STBD):                                    # the wings, each with its tub
        wy = hand * 3.95
        m.prism(Model.round_rect(WX + 1.1, WX - 1.1, hand * 3.3, wy + hand * 0.95, 0.9, 4 if fine else 1), zp - 0.25, zp, "upper", top_paint="lino")
        m.tub((WX, wy, zp), 1.0, 1.1, "upper", sides=24 if fine else 8, floor="lino")
        m.rod((WX, hand * (BH + 0.02), t1 - 1.6), (WX, wy + hand * 0.5, zp - 0.26), 0.07, "upper", sides=8)        # its bracket
        if fine:
            S.plating_line(m, [(WX + 1.0 * math.cos(math.radians(a)), wy + 1.0 * math.sin(math.radians(a))) for a in range(0, 361, 15)],
                           zp + 0.06, zp + 1.04, [], every=1.05)
    if fine:
        # the screen round the platform's front, its glass deflector on top; open at the wings
        line = [(WX + 0.75, PH)] + arc_p + arc_s + [(WX + 0.75, -PH)]
        S.bulwark(m, line, zp, zp + 1.2, 0.06, "upper", lip=0.06)
        S.plating_line(m, line, zp + 0.05, zp + 1.0, [zp + 0.62], every=1.25)
        S.bulwark(m, [(q[0], q[1]) for q in line[1:-1]], zp + 1.2, zp + 1.38, 0.025, "glass")
        # a rail with splinter mats lashed to it along the platform's after part, rails across its after end
        for hand in (PORT, STBD):
            S.railing(m, [(WX - 1.05, hand * (PH - 0.05), zp), (pa + 0.15, hand * (PH - 0.05), zp), (pa + 0.15, hand * 2.4, zp)], high=1.05, every=1.4)
            for x0_, x1_ in ((WX - 1.15, 17.2), (17.1, pa + 0.25)):
                m.box(((x0_ + x1_) / 2, hand * (PH - 0.02), zp + 0.62), (abs(x0_ - x1_) - 0.06, 0.09, 0.8), "mat")
                for k in range(1, 4):
                    x_ = x1_ + (x0_ - x1_) * k / 4
                    m.box((x_, hand * (PH - 0.02), zp + 0.62), (0.03, 0.1, 0.82), "rope")
            m.lathe((WX + 0.75, hand * PH, zp + 1.25), Z, [(0.0, 0.05), (0.2, 0.05)], "steel", 6)             # the signal lamps on the screen's ends
            m.lathe((WX + 0.75, hand * PH, zp + 1.45), X, [(0.0, 0.14), (0.32, 0.16), (0.36, 0.12)], "steel", 10)
            S.ladder(m, (pa + 0.05, hand * 1.6, t1), zp, (-1, 0, 0), wide=0.45)
            inclined_ladder(m, (b1 - 1.6, hand * 2.6, deck_at(b1 - 1.6, 2.6)), (b1 - 0.1, hand * 2.6, t1), wide=0.55)
        # the binnacle, the pelorus, the voice pipes, the captain's chair; the small rangefinder on its pedestal
        m.lathe((pcx + 1.1, 0, zp), Z, [(0.0, 0.25), (0.9, 0.18), (0.95, 0.27), (1.15, 0.27), (1.3, 0.12)], "brass", 12)
        m.box((pcx + 1.1, 0, zp + 0.9), (0.18, 0.75, 0.18), "upper")
        for s in (-0.55, 0.55):
            m.lathe((pcx + 1.35, s * 2.1, zp), Z, [(0.0, 0.16), (1.0, 0.12), (1.05, 0.2), (1.15, 0.2)], "brass", 10)
            m.rod((pcx + 2.0, s, zp), (pcx + 2.0, s, zp + 1.05), 0.045, "brass", sides=6)
            m.lathe((pcx + 2.0, s, zp + 1.05), -X, [(0.0, 0.045), (0.12, 0.1)], "brass", 8, caps=(False, False))
        rf = Vector((18.5, 0.0, zp))
        m.lathe(rf, Z, [(0.0, 0.22), (0.08, 0.18), (0.9, 0.12), (1.0, 0.2), (1.1, 0.2)], "upper", 12)
        m.rod(rf + Z * 1.28 - Y * 0.8, rf + Z * 1.28 + Y * 0.8, 0.075, "upper", sides=14)
        for s in (-1, 1):
            m.box(rf + Z * 1.28 + Y * s * 0.84, (0.24, 0.14, 0.24), "upper")
            m.lathe(rf + Z * 1.28 + Y * s * 0.84 + X * 0.12, X, [(0.0, 0.06), (0.03, 0.06)], "glass", 10)
        m.box(rf + Z * 1.2 - X * 0.25, (0.2, 0.5, 0.25), "upper")
    # the Type 271 lantern on its office at the back of the platform: a glazed drum with a domed cap. It does not turn
    # (the aerial inside it did); a part of its own (`radar.1`)
    lx = F(0.32)
    lo_ = yard.house(lx + 0.95, lx - 0.95, 1.05, zp, 1.0, r=0.3, rail=False, walls=False, part="fore", top="deck")
    if fine:
        S.plating(m, Model.round_rect(lx + 0.95, lx - 0.95, -1.05, 1.05, 0.3, 3), zp + 0.1, lo_ - 0.06, [], every=1.0)
        # (an access hatch 0.6 m square with its dogs and hinges, not a door: the office is 1 m high, and a door a man
        #  cannot use beside the wheelhouse's 1.85 m doors read as a child's door)
        m.box((lx, -1.07, zp + 0.5), (0.6, 0.05, 0.6), "door")
        m.box((lx, -1.085, zp + 0.5), (0.66, 0.02, 0.66), "upper")                                 # (its frame, a lip round it)
        m.box((lx, -1.1, zp + 0.5), (0.56, 0.02, 0.56), "door")
        for dx_, dz_ in ((0.24, 0.0), (-0.24, 0.0), (0.0, 0.24), (0.0, -0.24)):
            m.box((lx + dx_, -1.115, zp + 0.5 + dz_), (0.05 if dx_ else 0.08, 0.03, 0.08 if dx_ else 0.05), "steel")   # its dogs
        for dz_ in (0.18, -0.18):
            m.rod((lx + 0.31, -1.1, zp + 0.5 + dz_ - 0.05), (lx + 0.31, -1.1, zp + 0.5 + dz_ + 0.05), 0.018, "steel", sides=6)  # its hinges
    rn = m.part("radar.1", "fore", (lx, 0, lo_), kind="fixed",
                note="the Type 271 radar lantern: a glazed drum that does not turn, at the back of the compass platform")
    m.use(rn)
    m.lathe((lx, 0, lo_), Z, [(0.0, 1.0), (0.3, 1.0)], "upper", 28 if fine else 10, caps=(True, False))
    m.lathe((lx, 0, lo_ + 0.3), Z, [(0.0, 0.95), (1.62, 0.95)], "glass.lantern", 28 if fine else 10, caps=(False, False))
    m.lathe((lx, 0, lo_ + 1.92), Z, [(0.0, 1.0), (0.12, 1.0), (0.16, 1.03), (0.24, 0.92), (0.32, 0.72), (0.4, 0.44), (0.46, 0.14), (0.48, 0.0)], "upper", 28 if fine else 10, caps=(False, False))
    if fine:
        for k in range(10):                                     # the frame's posts between the panes, and its middle bar
            a = 2 * math.pi * (k + 0.5) / 10
            c = Vector((lx + math.cos(a) * 0.97, math.sin(a) * 0.97, 0))
            m.rod(c + Z * (lo_ + 0.28), c + Z * (lo_ + 1.94), 0.032, "upper", sides=4)
        m.lathe((lx, 0, lo_ + 1.1), Z, [(0.0, 0.97), (0.05, 0.97)], "upper", 28, caps=(False, False))
        m.lathe((lx, 0, lo_ + 2.38), Z, [(0.0, 0.08), (0.16, 0.06), (0.18, 0.1)], "upper", 8)
        m.use("fore")
        S.railing(m, [(lx + 0.92, 1.0, lo_), (lx + 0.92, -1.0, lo_)], high=0.8, every=1.0)
    m.use("fore")
    yard.fire_points.append((19.0, 0.0, t1))
    for hand in (PORT, STBD):                                    # her two bridge 20 mm guns, each in its tub on a wing
        # (each at rest trained outboard and a little ahead: `oerlikon`'s plus bearing is to starboard, and PORT is +1)
        oerlikon(yard, WX, hand * 3.95, zp, -hand * 45.0, fine)

    # ---- the foremast, stepped just abaft the bridge: a pole with its crow's nest and signal yard, the HF/DF
    # birdcage at its truck (from 1943: `radar.2`) and the IFF aerials on the yard
    mx = F(0.345)
    mz = deck(mx)
    MT = 21.0                                                    # (its truck, over the waterline)
    m.use("fore")
    m.lathe((mx, 0, mz - 0.05), Z, [(0.0, 0.21), (0.35, 0.2), (9.0, 0.16), (MT - mz, 0.09)], "upper", 14 if fine else 6)
    m.lathe((mx, 0, mz - 0.05), Z, [(0.0, 0.34), (0.25, 0.27), (0.3, 0.21)], "upper", 14 if fine else 6)          # its coat at the deck
    yz = 17.6
    m.rod((mx - 0.14, 2.6, yz), (mx - 0.14, -2.6, yz), 0.06, "upper", rb=0.06, sides=6)                             # the signal yard
    if fine:
        m.box((mx - 0.1, 0, yz), (0.22, 0.4, 0.32), "upper")
        for s in (-1, 1):
            for k_ in range(3):
                m.rod((mx - 0.14, s * (0.9 + 0.75 * k_), yz - 0.02), (mx - 0.14, s * (0.9 + 0.75 * k_), yz - 0.5), 0.012, "rope", sides=3)   # signal halyards' blocks
                m.box((mx - 0.14, s * (0.9 + 0.75 * k_), yz - 0.52), (0.06, 0.05, 0.08), "steel")
        m.lathe((mx + 0.2, 0, 13.6), X, [(0.0, 0.14), (0.3, 0.14)], "steel", 10)                                    # the steaming light
        m.box((mx + 0.14, 0, 13.6), (0.24, 0.22, 0.22), "upper")
        m.lathe((mx, 0, MT - 0.02), Z, [(0.0, 0.12), (0.1, 0.12), (0.14, 0.06)], "upper", 10)                           # the truck
    m.tub((mx, 0, 15.0), 0.6, 1.0, "upper", sides=16 if fine else 6, floor="deck")                                     # the crow's nest
    if fine:
        m.lathe((mx, 0, 14.98), Z, [(0.0, 0.63), (0.06, 0.63)], "upper", 16, caps=(False, False))
        for k in range(4):
            a = math.pi * 0.5 * k + math.pi / 4
            m.rod((mx + math.cos(a) * 0.2, math.sin(a) * 0.2, 14.4), (mx + math.cos(a) * 0.55, math.sin(a) * 0.55, 14.98), 0.03, "upper", sides=4)
        S.ladder(m, (mx - 0.2, 0, mz + 0.3), 15.0, (-1, 0, 0), wide=0.34, off=0.1)
    rd = m.part("radar.2", "fore", (mx, 0, MT), kind="fixed", note="the HF/DF birdcage (FH4) at the masthead and the Type 242 IFF aerials on the yard: fitted from 1943 (her file's `fits`)")
    m.use(rd)
    m.lathe((mx, 0, MT - 0.05), Z, [(0.0, 0.07), (1.45, 0.05)], "upper", 8 if fine else 4)                           # its pole
    if fine:
        from ships import hoop
        for zc_, r_ in ((MT + 0.2, 0.5), (MT + 0.75, 0.52), (MT + 1.3, 0.5)):
            hoop(m, (mx, 0, zc_), Z, r_, 0.018, "upper", sides=16)
        for k in range(8):
            a = 2 * math.pi * k / 8
            m.rod((mx + math.cos(a) * 0.5, math.sin(a) * 0.5, MT + 0.2), (mx + math.cos(a) * 0.5, math.sin(a) * 0.5, MT + 1.3), 0.012, "upper", sides=3)
            m.rod((mx + math.cos(a) * 0.08, math.sin(a) * 0.08, MT + 0.2), (mx + math.cos(a) * 0.5, math.sin(a) * 0.5, MT + 0.2), 0.012, "upper", sides=3)
        for s in (-1, 1):                                        # the IFF dipoles on the yard
            m.rod((mx - 0.14, s * 2.3, yz + 0.04), (mx - 0.14, s * 2.3, yz + 0.75), 0.015, "steel", sides=4)
            m.rod((mx - 0.14, s * 2.3, yz - 0.04), (mx - 0.14, s * 2.3, yz - 0.6), 0.015, "steel", sides=4)
    else:
        m.lathe((mx, 0, MT + 0.2), Z, [(0.0, 0.5), (1.1, 0.5)], "upper", 6)
    m.use("fore")
    for hand in (PORT, STBD):                                    # two shrouds a side to the deck's edge, with their rigging screws
        for sx in (0.5, -0.6):
            foot = Vector((mx + sx, hand * (h.half_at(mx + sx) - 0.12), deck(mx + sx)))
            yard.wire((mx, hand * 0.13, 17.2), foot + Z * 0.45, 0.022)
            if fine:
                m.rod(foot, foot + Z * 0.46, 0.035, "steel", sides=4)
                m.box(foot + Z * 0.04, (0.18, 0.1, 0.08), "steel")

    # ---- amidships: engine-room vents and cowls, the low casing with the funnel on it, the boats abreast it -----
    m.use("fore")
    for vx_, vy_ in ((F(0.405), 1.55),):                       # two short vent trunks, louvred, with hoods
        for hand in (PORT, STBD):
            zv = deck_at(vx_, vy_) - 0.02
            m.box((vx_, hand * vy_, zv + 0.75), (1.1, 0.85, 1.5), "upper")
            m.box((vx_, hand * vy_, zv + 1.53), (1.3, 1.05, 0.08), "upper")
            if fine:
                for k in range(5):
                    m.box((vx_ + 0.565, hand * vy_, zv + 0.45 + k * 0.2), (0.04, 0.7, 0.05), "black")
                    m.box((vx_ + 0.58, hand * vy_, zv + 0.47 + k * 0.2), (0.05, 0.72, 0.03), "upper", pitch=-35.0)
            feet.append((vx_, hand * vy_, 0.75, 0.3))
    for cx_, cy_, hh, fac in ((F(0.398), 3.3, 2.0, 0.0), (F(0.425), 3.6, 1.7, 0.0), (F(0.418), 1.0, 2.3, 180.0)):
        for hand in (PORT, STBD):
            cowl_vent(yard, cx_, hand * cy_, deck_at(cx_, cy_) - 0.02, hh, 0.3, fac)
            feet.append((cx_, hand * cy_, 0.25, 0.25))
    c0, c1 = F(0.432), F(0.51)                                   # (the boiler-room casing round the funnel's foot)
    Zc = deck(2.0) - 0.02
    ct = yard.house(c0, c1, 2.0, Zc, 0.95, paint=(lambda mid, n_: "upper_b" if (uk and n_.y > 0.7) else "upper"), r=0.5, rail=False, walls=False, part="fore")
    if fine:
        S.plating(m, Model.round_rect(c0, c1, -2.0, 2.0, 0.5, 3), Zc + 0.1, ct - 0.06, [], every=1.3)
        for hand in (PORT, STBD):
            m.box((c1 + 0.9, hand * 2.02, Zc + 0.48), (0.6, 0.05, 0.7), "door")               # a hatch door into the boiler room
            S.railing(m, [(c0 - 0.3, hand * 1.85, ct), (c1 + 0.3, hand * 1.85, ct)], high=0.9, every=1.5)
    fx = F(0.47)
    funnel(yard, fx, ct, 11.3 - ct, 3.9, 2.7, 0.06, uk)
    yard.fire_points.append((fx + 2.2, 0.0, ct))
    if fine:
        for hand in (PORT, STBD):                                # a ladder up the funnel's side to its cap
            p_ = Vector((fx + 0.6, hand * 1.29, ct))
            S.ladder(m, p_, 11.0, (0.25, hand, 0), wide=0.36, off=0.12)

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
    boat(2.4, STBD, 8.2, 1.85, False)                            # the 27 ft whaler to starboard
    boat(2.2, PORT, 7.4, 2.0, True)                              # the 25 ft motor boat to port

    # ---- the engine-room casing with its skylights, the 20 mm bandstand over its after end -------------------
    e0, e1 = -3.7, -9.9
    Ze = deck(-6.0) - 0.02
    et = MER.house(yard, e0, e1, 2.0, Ze, 1.0, r=0.4, rail=False)
    for sx_ in (-4.9, -7.5):
        m_ = yard.on(sx_)
        m_.box((sx_, 0, et + 0.18), (1.9, 1.6, 0.36), "upper")
        if fine:
            for hand in (PORT, STBD):
                plate(m_, [Vector((sx_ + 0.9, hand * 0.05, et + 0.62)), Vector((sx_ - 0.9, hand * 0.05, et + 0.62)),
                           Vector((sx_ - 0.9, hand * 0.77, et + 0.36)), Vector((sx_ + 0.9, hand * 0.77, et + 0.36))], 0.03, "glass")
                for k in range(6):
                    bx_ = sx_ - 0.9 + k * 0.36
                    m_.rod((bx_, hand * 0.05, et + 0.65), (bx_, hand * 0.79, et + 0.38), 0.018, "steel", sides=3)
            m_.rod((sx_ + 0.92, 0, et + 0.64), (sx_ - 0.92, 0, et + 0.64), 0.03, "upper", sides=4)
        else:
            m_.box((sx_, 0, et + 0.45), (1.8, 1.3, 0.2), "glass")
    if fine:
        m.use(yard.half(-6.2))
        S.plating(m, Model.round_rect(e0, e1, -2.0, 2.0, 0.4, 3), Ze + 0.1, et - 0.06, [], every=1.3)
        for hand in (PORT, STBD):
            carley(m, (-5.0, hand * (2.0 + 0.13), Ze + 0.5 + 0.02), (0, hand, 0), long=1.9, wide=0.9)
    yard.fire_points.append((-5.5, 0.0, et))
    ax_ = F(0.58)
    az = deck(ax_) + 2.1
    a_half = 3.0
    m_ = yard.on(ax_)
    m_.prism(Model.round_rect(ax_ + 1.45, ax_ - 1.45, -a_half, a_half, 0.8, 4 if fine else 1), az - 0.2, az, "upper", top_paint="deck")
    for sx_, sy_ in ((1.2, 2.6), (1.2, -2.6), (-1.2, 2.6), (-1.2, -2.6)):
        foot_z = et if (e1 + 0.1 < ax_ + sx_ < e0 - 0.1 and abs(sy_) < 1.9) else deck_at(ax_ + sx_, sy_)
        m_.rod((ax_ + sx_, sy_, foot_z - 0.02), (ax_ + sx_, sy_, az - 0.19), 0.09, "upper", sides=16 if fine else 4)
        feet.append((ax_ + sx_, sy_, 0.14, 0.22))
    for hand in (PORT, STBD):
        m_.tub((ax_, hand * 1.55, az), 1.0, 1.1, "upper", sides=24 if fine else 8, floor="deck")
    if fine:
        for sy_ in (2.6, -2.6):
            m_.rod((ax_ - 1.2, sy_, deck_at(ax_ - 1.2, 2.6) + 0.3), (ax_ - 1.2, -sy_ * 0.2, az - 0.6), 0.045, "upper", sides=6)
        m_.rod((ax_ + 1.2, -2.6, et + 0.1), (ax_ + 1.2, 2.6, az - 0.4), 0.045, "upper", sides=6)
        S.railing(m_, [(ax_ + 1.35, -a_half + 0.1, az), (ax_ + 1.35, a_half - 0.1, az)], high=1.0, every=1.2)
        S.railing(m_, [(ax_ - 1.35, -a_half + 0.1, az), (ax_ - 1.35, -2.0, az)], high=1.0, every=1.2)
        S.railing(m_, [(ax_ - 1.35, 2.0, az), (ax_ - 1.35, a_half - 0.1, az)], high=1.0, every=1.2)
        inclined_ladder(m_, (ax_ - 2.35, 0.0, et), (ax_ - 1.45, 0.0, az), wide=0.55)                    # (up from the casing's top)
        for hand in (PORT, STBD):
            S.plating_line(m_, [(ax_ + 1.0 * math.cos(math.radians(a)), hand * 1.55 + 1.0 * math.sin(math.radians(a))) for a in range(0, 361, 15)],
                           az + 0.06, az + 1.04, [], every=1.05)
            m_.box((ax_ - 0.7, hand * 2.75, az + 0.42), (0.7, 0.42, 0.8), "upper")                      # ready-use lockers for the 20 mm drums
            m_.box((ax_ - 0.7, hand * 2.75, az + 0.84), (0.74, 0.46, 0.05), "upper")
    for hand in (PORT, STBD):                                    # (trained outboard, a little abaft the beam)
        oerlikon(yard, ax_, hand * 1.55, az, -hand * 100.0, fine)
    yard.fire_points.append((ax_, 0.0, az))

    # ---- X gun: the after 4-inch, on its bandstand at the break facing aft, a splinter screen round it -----------
    gxY = F(0.635)
    zfb = deck(SB + 0.3) - 0.02                                  # (the forecastle deck at the break)
    zm = deck(SB - 0.3) - 0.02                                   # (the quarterdeck under it)
    ztY = zfb + 1.0
    RB = 2.3
    m.use(yard.half(gxY))
    m.lathe((gxY, 0, zfb - 0.05), Z, [(0.0, RB), (ztY - zfb + 0.05, RB)], "upper", 40 if fine else 10, caps=(False, False))
    m.lathe((gxY, 0, zm + 0.02), Z, [(0.0, RB - 0.04), (zfb - zm - 0.02, RB - 0.04)], "upper", 40 if fine else 10, caps=(False, False))
    m.disc((gxY, 0, ztY), Z, RB, "deck", 40 if fine else 10)
    for k in range(5):                                           # its pillars down to the quarterdeck, under its overhang
        a = math.radians(180.0 - 60.0 + 30.0 * k)
        c_ = Vector((gxY + (RB - 0.3) * math.cos(a), (RB - 0.3) * math.sin(a), 0.0))
        if c_.x < SB - 0.2:
            m.rod((c_.x, c_.y, zm - 0.02), (c_.x, c_.y, ztY - 0.05), 0.09, "upper", sides=14 if fine else 4)
            feet.append((c_.x, c_.y, 0.12, 0.2))
    if fine:
        line = [(gxY + (RB - 0.06) * math.cos(math.radians(a)), (RB - 0.06) * math.sin(math.radians(a))) for a in range(40, 321, 10)]
        S.bulwark(m, line, ztY, ztY + 1.0, 0.05, "upper")
        S.plating_line(m, line, ztY + 0.04, ztY + 0.96, [ztY + 0.5], every=1.2)
        S.plating_line(m, [(gxY + RB * math.cos(math.radians(a)), RB * math.sin(math.radians(a))) for a in range(-180, 181, 10)], zm + 0.1, ztY - 0.08, [zfb + 0.02], every=1.3)
        for a in range(40, 321, 40):
            c_ = Vector((gxY + (RB - 0.15) * math.cos(math.radians(a)), (RB - 0.15) * math.sin(math.radians(a)), ztY))
            m.box(c_ + Z * 0.45, (0.05, 0.05, 0.85), "upper", yaw=a)
        for s in (-1, 1):                                        # rails across its open fore side, and steps up to it from the forecastle
            S.railing(m, [(gxY + RB * math.cos(math.radians(40)), s * RB * math.sin(math.radians(40)), ztY), (gxY + RB - 0.05, s * 0.75, ztY)], high=1.0, every=1.0)
            for k in range(3):
                m.box((gxY + RB + 0.2 + 0.25 * (2 - k), s * 0.0 + 0.0, zfb + 0.17 + 0.25 * k), (0.25, 1.1, 0.06), "upper")
            m.rod((gxY + RB + 0.75, s * 0.58, zfb), (gxY + RB + 0.75, s * 0.58, ztY + 0.9), 0.025, "upper", sides=4)
        for hand in (PORT, STBD):                                # a Carley float a side on its screen
            a = math.radians(hand * 120.0)
            carley(m, (gxY + (RB + 0.08) * math.cos(a), (RB + 0.08) * math.sin(a), ztY + 0.45), (math.cos(a), math.sin(a), 0), long=1.9, wide=0.9)
    four_inch(gxY, ztY, "Y", True)
    ready_lockers((gxY + 1.3, gxY + 0.2), 3.7)
    yard.fire_points.append((gxY, 0.0, ztY))

    # ---- the break of her forecastle: a bulkhead with a door each side, ladders down to the quarterdeck -----------
    hb_ = h.half_at(SB + 0.1) - 0.05
    m.use(yard.half(SB))
    m.box((SB - 0.06, 0, (zm + zfb) / 2 + 0.05), (0.12, 2 * hb_, zfb - zm + 0.1), "upper")
    if fine:
        S.plating_line(m, [(SB - 0.12, -hb_), (SB - 0.12, hb_)], zm + 0.1, zfb - 0.06, [zm + 1.25], every=1.5)
        for hand in (PORT, STBD):
            m.box((SB - 0.13, hand * 2.7, zm + 0.97), (0.05, 0.72, 1.85), "door")
            m.box((SB - 0.16, hand * 2.45, zm + 1.2), (0.04, 0.08, 0.08), "steel")
            m.box((SB - 0.14, hand * 2.7, zm + 1.93), (0.07, 0.9, 0.06), "upper")
            inclined_ladder(m, (SB - 1.45, hand * 4.55, zm), (SB - 0.05, hand * 4.55, zfb), wide=0.55)
            S.railing(m, [(SB + 0.15, hand * (RB + 0.2), zfb), (SB + 0.15, hand * 4.15, zfb)], high=1.0, every=1.0)
    yard.rails(SB + 0.25, F(0.105), inset=0.2, every=1.7, high=1.0)                                                # the guard rail along the forecastle's edge
    for hand in (PORT, STBD):
        waist_bulwark(yard, us, F(0.004), F(0.105), hand, fine, high=0.95)                                          # the low bulwark at her bow

    # ---- the quarterdeck: eight throwers, two tiers of charges along both bulwarks, a 20 mm gun each side (from
    # 1943), the steering-gear hatch, two rails over her counter ------------------------------------------------------
    TX = [-16.8, -21.87, -26.93, -32.0]                          # (her throwers, four a side, from forward)
    for hand in (PORT, STBD):
        for k, tx in enumerate(reversed(TX)):                    # (named from aft, as the corvette's are)
            thrower(yard, tx, hand, "depth.thrower." + ("port" if hand == PORT else "starboard") + ("" if k == 0 else f".{k + 1}"), fine)
            feet.append((tx, hand * (h.half_at(tx) - 0.7), 0.45, 0.3))
            feet.append((tx + 0.9, hand * (h.half_at(tx) - 0.85), 0.07, 0.22))                          # (its loading davit's post)
        for r0, r1 in ((SB - 0.55, TX[0] + 0.75), (TX[0] - 0.75, TX[1] + 0.75), (TX[1] - 0.75, TX[2] + 0.75), (TX[2] - 0.75, TX[2] - 3.1)):
            rack(yard, r0, r1, hand, fine)
    qx = -24.4                                                   # (the quarterdeck's two 20 mm guns, on short pedestals)
    qd = m.part("guns.1943", "aft", (qx, 0.0, deck(qx)), kind="fixed",
                note="the two 20 mm guns on the quarterdeck, on their short pedestals: fitted from 1943 (her file's `fits`)")

    def quarter_gun(hand):
        zq = deck_at(qx, 2.7) - 0.02
        m.lathe((qx, hand * 2.7, zq), Z, [(0.0, 0.8), (0.42, 0.8), (0.45, 0.76)], "upper", 24 if fine else 8)
        m.disc((qx, hand * 2.7, zq + 0.45), Z, 0.76, "deck", 24 if fine else 8)
        if fine:
            S.railing(m, [(qx + 0.72 * math.cos(math.radians(a)), hand * 2.7 + 0.72 * math.sin(math.radians(a)), zq + 0.45) for a in range(-150, 151, 30)], high=0.8, every=0.6)
        oerlikon(yard, qx, hand * 2.7, zq + 0.45, -hand * 95.0, fine)                             # (trained outboard)
    for hand in (PORT, STBD):
        in_part(qd, quarter_gun, hand)
        feet.append((qx, hand * 2.7, 0.85, 0.3))

    # her quarterdeck's hatches (the review of 2026-11-24: her biggest surface from astern had shown nothing but
    # seams): the depth-charge magazine's hatch amidships, the steering-gear compartment's hatch aft, and two escape
    # scuttles. Each a raised coaming with its lid on it, the lid's dogs round its edge and its hinges on the after
    # side; the scuttles round, with a hand wheel on the lid
    def hatch(cx_, cy_, long_, wide_, high_, n_dogs):
        m.use(yard.half(cx_))
        zh = deck_at(cx_, cy_) - 0.02
        m.box((cx_, cy_, zh + high_ * 0.5), (long_, wide_, high_), "upper")                                    # the coaming
        m.box((cx_, cy_, zh + high_ + 0.03), (long_ + 0.1, wide_ + 0.1, 0.06), "roof")                         # the lid
        if fine:
            m.box((cx_, cy_, zh + 0.06), (long_ + 0.08, wide_ + 0.08, 0.04), "upper")                          # the coaming's foot flat
            for k in range(n_dogs):                                                                             # the dogs, each side
                t = (k + 0.5) / n_dogs - 0.5
                for s in (-1, 1):
                    q = Vector((cx_ + t * long_ * 0.9, cy_ + s * (wide_ * 0.5 + 0.035), zh + high_ - 0.04))
                    m.box(q, (0.05, 0.04, 0.12), "steel")
                    m.box(q + Vector((0.0, s * 0.01, 0.08)), (0.09, 0.05, 0.03), "steel")
            for s in (-1, 1):                                                                                   # the dogs at its ends
                q = Vector((cx_ + s * (long_ * 0.5 + 0.035), cy_, zh + high_ - 0.04))
                m.box(q, (0.04, 0.05, 0.12), "steel")
            for t in (-0.3, 0.3):                                                                               # the hinges, on its after edge
                q = Vector((cx_ - long_ * 0.5 - 0.06, cy_ + t * wide_, zh + high_ + 0.02))
                m.rod(q - Y * 0.08, q + Y * 0.08, 0.025, "steel", sides=8)
            m.box((cx_ + long_ * 0.3, cy_, zh + high_ + 0.08), (0.05, 0.3, 0.03), "steel")                    # a lifting handle
        feet.append((cx_, cy_, max(long_, wide_) * 0.5 + 0.05, 0.3))

    def escape(cx_, cy_):
        m.use(yard.half(cx_))
        zh = deck_at(cx_, cy_) - 0.02
        m.lathe((cx_, cy_, zh), Z, [(0.0, 0.36), (0.04, 0.36), (0.06, 0.3), (0.28, 0.3)], "upper", 20 if fine else 8)
        m.lathe((cx_, cy_, zh + 0.28), Z, [(0.0, 0.34), (0.04, 0.34), (0.06, 0.3), (0.09, 0.0)], "roof", 20 if fine else 8)
        if fine:
            m.rod((cx_, cy_, zh + 0.37), (cx_, cy_, zh + 0.45), 0.02, "steel", sides=6)
            m.lathe((cx_, cy_, zh + 0.45), Z, [(0.0, 0.15), (0.025, 0.15)], "steel", 14, caps=(False, False))     # its hand wheel
            for k in range(3):
                a_ = math.radians(120.0 * k)
                m.rod((cx_, cy_, zh + 0.46), (cx_ + 0.15 * math.cos(a_), cy_ + 0.15 * math.sin(a_), zh + 0.46), 0.012, "steel", sides=4)
            m.rod((cx_ - 0.36, cy_ - 0.1, zh + 0.25), (cx_ - 0.36, cy_ + 0.1, zh + 0.25), 0.022, "steel", sides=6)  # its hinge
        feet.append((cx_, cy_, 0.4, 0.25))
    m.use("aft")
    hatch(-19.3, 0.0, 1.45, 1.15, 0.38, 4)                       # (the depth-charge magazine)
    hatch(-34.0, 0.0, 0.95, 0.95, 0.32, 3)                       # (the steering gear)
    escape(-27.9, 1.2)
    escape(-22.5, -1.2)
    m.use("aft")

    # her two rails: open troughs sloping down aft over her counter, each with a row of charges, a trap at its end
    def edge_x(y):
        """How far aft her deck reaches at y out from her middle line."""
        x = -L * 0.5
        while x < -L * 0.4 and h.half_at(x) < abs(y) + 1e-3:
            x += 0.05
        return x
    m.use("aft")
    # (each about 7 m, its head 0.7 m over the deck, its trap overhanging her counter by 0.35 m on its own middle line,
    #  so that a charge falls clear of her; an RN escort's rails stood out over her stern)
    RY = 1.1
    xa = F(0.92)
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
        n = int((run.length - 0.85) / 0.75) + 1 if fine else 3        # (full to its trap)
        for i in range(n):
            t = (0.4 + i * 0.75) / run.length
            if t > 0.95:
                break
            charge(m, A.lerp(B, t) + up * 0.245, Y, sides=12 if fine else 6)
        m.socket(f"depth.{k + 1}", B + up * 0.3, (-1, 0, 0), "aft", "a depth charge rolls off the stern here, from her rail's trap, outboard of her counter")
    # the companion to her after flat (a little house with a door), the towing slip, smoke floats, bollards, fairleads
    hx2 = F(0.895)
    zq_ = deck_at(hx2, 0.0) - 0.02
    m.use("aft")
    yard.house(hx2 + 0.8, hx2 - 0.8, 0.55, zq_, 1.1, r=0.2, rail=False, walls=False, part="aft", top="deck")
    if fine:
        m.box((hx2 - 0.82, 0, zq_ + 0.5), (0.05, 0.6, 0.9), "door")
        m.box((hx2 - 0.85, 0.2, zq_ + 0.55), (0.04, 0.06, 0.06), "steel")
    feet.append((hx2, 0.0, 0.9, 0.3))
    tsx = hx2 - 1.6
    m.box((tsx, 0, deck(tsx) + 0.08), (0.9, 0.7, 0.16), "steel")
    m.lathe((tsx, 0, deck(tsx) + 0.16), Z, [(0.0, 0.2), (0.4, 0.18), (0.45, 0.24), (0.52, 0.24)], "gear", 16 if fine else 6)
    feet.append((tsx, 0.0, 0.5, 0.25))
    for hand in (PORT, STBD):                                    # smoke floats in their rack
        sx_ = F(0.955)
        sy_ = hand * min(2.4, h.half_at(sx_) - 0.9)
        m.box((sx_, sy_, deck(sx_) + 0.06), (1.1, 0.45, 0.12), "upper")
        for k in range(3 if fine else 1):
            m.lathe((sx_ - 0.36 + k * 0.36, sy_, deck(sx_) + 0.12), Z, [(0.0, 0.15), (0.55, 0.15)], "steel", 10 if fine else 5)
        feet.append((sx_, sy_, 0.6, 0.25))
    yard.fire_points.append((F(0.82), 0.0, deck(F(0.82)) + 0.5))

    # ---- bulwarks along the quarterdeck (gaps where the throwers fire), open at the stern for the rails --------
    gaps = [(tx + 0.6, tx - 0.6) for tx in TX]
    runs, x_ = [], SB - 0.05
    for g0, g1 in gaps:
        runs.append((x_, g0))
        x_ = g1
    QE = edge_x(3.0) + 0.6                                       # (where her bulwark ends aft)
    runs.append((x_, QE))
    ports = []
    fb_ = len(m.faces)
    for hand in (PORT, STBD):
        for r0, r1 in runs:
            waist_bulwark(yard, us, r0, r1, hand, fine, ports=ports)
    if uk:                                                       # (the B20 panel runs up her bulwark's outer face)
        for i in range(fb_, len(m.faces)):
            if m.fpaint[i] == m.paint_at["hull"]:
                vs = [m.verts[j] for j in m.faces[i]]
                if P1 <= sum(v.x for v in vs) / len(vs) < P0:
                    m.fpaint[i] = m.paint_at["hull_p"]
    yard.rails(F(0.996), QE + 0.2, inset=0.2, every=1.3, high=1.0)
    for bx_, by in ((F(0.37), 4.6), (F(0.6) - 1.6, 4.6), (F(0.86), 3.3), (F(0.94), 2.2)):
        for hand in (PORT, STBD):
            y_ = hand * min(by, h.half_at(bx_) - 0.6)
            bitts(yard, bx_, y_, deck_at(bx_, y_) - 0.02, k=0.72)
            feet.append((bx_, y_, 0.64, 0.3))

    # ---- staffs, scuttles, her two screws and her rudder, bilge keels ---------------------------------------
    ex = F(0.994)
    m.use("aft")
    m.rod((ex, 0, deck(ex) - 0.05), (ex - 0.35, 0, deck(ex) + 4.0), 0.05, "upper", rb=0.035, sides=6)
    m.socket("ensign", (ex - 0.33, 0, deck(ex) + 3.8), (-1, 0, 0), "aft", "the White Ensign flies from the staff on her stern (at sea often from the gaff)")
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
    scuttles(F(0.07), F(0.34), 0.95, 1.6)
    scuttles(F(0.085), F(0.25), 3.65, 1.9)
    scuttles(F(0.53), F(0.63), 0.95, 1.8)
    scuttles(F(0.665), F(0.8), 1.05, 2.25)

    def twin_screws():
        """Under her counter: two three-bladed screws 2.4 m across, turning outward, each on its shaft led out of her
        bottom in a bossing and held by an A-bracket just ahead of it; her skeg on the middle line, and one rudder
        behind it, hung from her counter."""
        m.use("aft")
        r = 1.2
        xs = h.frame_x(-0.885)
        ys = 2.0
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

    # ---- her pennant number: on both bows, and smaller on both quarters ----------------------------------------
    def pennant_(text, xc, high, below):
        stroke = high * 0.13
        adv, w = [], 0.0
        for ch in text:
            adv.append(w)
            w += (0.36 if ch == " " else 0.62 + 0.24) * high
        w -= 0.24 * high
        zc = h.deck_z(xc) - below
        m.use(yard.half(xc))
        for hand in (PORT, STBD):
            start = xc + w / 2 if hand == PORT else xc - w / 2
            way = -1.0 if hand == PORT else 1.0
            for ch, a0 in zip(text, adv):
                for line in GLYPHS.get(ch, []):
                    pts = [Vector((start + way * (a0 + s * high), 0.0, zc + (t - 0.5) * high)) for s, t in line]
                    for a, b in zip(pts, pts[1:]):
                        d = (b - a).normalized()
                        a, b = a - d * stroke * 0.5, b + d * stroke * 0.5
                        k = max(2, int((b - a).length / 0.08) + 1) if fine else 2
                        ps, ns = [], []
                        for i in range(k):
                            q = a.lerp(b, i / (k - 1))
                            p, n = h.side(q.x, q.z, hand)
                            ps.append(p)
                            ns.append(n)
                        m.strip(ps, ns, stroke * 0.5, "pennant", 0.016)
        return w, zc
    avoid = []                                                   # (her pennant's letters: no weep runs under them)
    if uk:
        for xc_, hi_, bl_ in ((F(0.115), 1.6, 2.2), (F(0.93), 0.9, 0.95)):
            w_, zc_ = pennant_(RIVER_PENNANT, xc_, hi_, bl_)
            for hand in (PORT, STBD):
                avoid.append((xc_ - w_ * 0.5 - 0.2, xc_ + w_ * 0.5 + 0.2, zc_ - hi_ * 0.5 - 0.25, zc_ + hi_ * 0.5 + 0.15, hand))

    # ---- her side's plating: strakes scribed along her (by height, with her sheer), their butts staggered strake by
    # strake every 2.8 m, a faint row of rivets beside every seam; each in a shade of the paint it lies on, a tenth
    # darker, so that it shows close to and is gone from the battle's distance
    ub = h.u_of(BX)
    SEAMS = ((-1.5, False), (-0.4, False), (0.6, True), (1.6, True), (2.8, True))   # (how far over the waist's sheer line; True: on the forecastle's side only)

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

    # ---- weathering. A River in the Atlantic was as rust-streaked as a Flower: broad fans of rust from her hawse
    # pipes, runs from her forecastle's long edge and its break, from every freeing port and most of her scuppers,
    # from under her racks and throwers and her stern's fairleads, and from under her scuttles; salt dried in soft
    # tongues where her panels' colour can show it, and in a bloom under the deck's edge along her dark blue panel
    def band_seed(hand):
        return 3.1 if hand > 0 else 7.7

    def band_along(x, seed):
        fwd = smooth((x - F(0.30)) / 12.0)
        aft = smooth((F(0.86) - x) / 7.0)
        base = 0.4 + 0.6 * max(fwd, 0.85 * aft)
        g = min(1.0, max(0.0, 0.5 + 1.6 * noise.noise(Vector((x * 0.16, seed, 17.0)))))
        return min(1.0, max(0.22, base * (0.7 + 0.6 * g)))

    def band_ramp(x, dz, seed):
        reach_ = min(0.9, max(0.25, 0.6 + 0.5 * noise.noise(Vector((x * 0.19, seed, 11.0))) + 0.22 * noise.noise(Vector((x * 0.55, seed, 13.0)))))
        return min(1.0, max(0.0, (reach_ - dz) / 0.33))

    def band_at(x, z, seed):
        along = band_along(x, seed)
        if z <= ZB:
            return along
        u0 = h.u_of(x)
        u = h.u_of(x - h.lean(u0) * min(1.0, max(0.0, z / max(h.deck_z(x), 0.5))) ** 1.3)
        lo, vlo = ZB, band_ramp(x, 0.0, seed)
        for r in h.rows_z(u):
            vr = band_ramp(x, r - ZB, seed)
            if z <= r:
                return along * (vlo + (vr - vlo) * (z - lo) / max(r - lo, 1e-6))
            if vr <= 0.0:
                return 0.0
            lo, vlo = r, vr
        return 0.0

    def clear_of(x0_, x1_, z_top, z_bot, hand):
        """How far down a weep from z_top may run before it would reach something that must not be under it."""
        for ax0, ax1, az0, az1, ah in avoid:
            if ah == hand and ax0 < max(x0_, x1_) and min(x0_, x1_) < ax1 and az0 < z_top:
                if z_top < az1 + 0.05:
                    return z_top
                z_bot = max(z_bot, az1 + 0.05)
        return z_bot

    def weep(x_, z_top, hand, long, wide, rust=0.0, salt=0.0, slant=0.0, core_dark=0.7):
        """A weep (`streak`) that stops short of what must not be under it (`avoid`)."""
        z_bot = clear_of(x_ - wide - slant * long, x_ + wide, z_top, z_top - long, hand)
        if z_top - z_bot < 0.15:
            return False
        if z_bot > z_top - long + 1e-6:
            long = z_top - z_bot
            return streak(x_, z_top, hand, long, wide, rust, salt, floor=z_bot - 0.001, core_dark=core_dark, slant=slant)
        return streak(x_, z_top, hand, long, wide, rust, salt, core_dark=core_dark, slant=slant)

    def fan(p, hand, rust=1.0):
        """The rust from a hawse pipe and the anchor housed in it (the corvette's: one broad tongue from under the
        hawse's lip, solid at its head and parting lower down into strands of unlike strength, into the band over her
        boot topping, laid as one piece on her side's own net; no weep is laid over it, `blocked`)."""
        z0, span = p.z - 0.3, p.z - 0.3 - ZB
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
            return p.x - 0.4 - 0.4 * dz_, min(p.x + 0.3 - 0.3 * dz_, stem_x(z) - 0.5)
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
        um = h.u_of(p.x - 0.8)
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
        got = yard.on(p.x).bands(grid, normals, "hull", 0.016)
        extent = sorted((min(line[k].z for line in got), min(line[k].x for line in got), max(line[k].x for line in got)) for k in range(len(rows_)))

        def bounds(z):
            for (za, a0, a1), (zb, b0, b1) in zip(extent, extent[1:]):
                if za <= z <= zb:
                    return min(a0, b0), max(a1, b1)
            return min(e[1] for e in extent), max(e[2] for e in extent)
        blocked[hand].append((z0 + 0.05, ZB, bounds))
        phase, waves = rng.uniform(0.0, 6.28), rng.uniform(2.3, 2.8)
        jit = [rng.uniform(0.8, 1.0) for _ in range(9)]

        def strand(q):
            j_ = min(max(q, 0.0), 1.0) * 8.0
            k_ = min(int(j_), 7)
            w_ = jit[k_] + (jit[k_ + 1] - jit[k_]) * (j_ - k_)
            return max(0.12, 0.58 + 0.42 * math.sin(6.28 * waves * q + phase)) * w_
        for line in got:
            for v_ in line:
                dz = max(0.0, z0 - v_.z)
                e0, e1 = edges(v_.z)
                q = (v_.x - e0) / max(e1 - e0, 0.05)
                inside = smooth(min(q, 1.0 - q) / 0.14) if 0.0 < q < 1.0 else 0.0
                sep = smooth(dz / 2.0)
                fade = (0.7 + 0.3 * max(0.0, 1.0 - dz / span) ** 0.8) * min(1.0, dz / 0.35)
                st = strand(q)
                val = rust * fade * ((1.0 - sep) + sep * st) * inside
                stains[_key(v_)] = val
                dark[_key(v_)] = val * (0.6 * (1.0 - sep) + sep * (0.3 + 0.32 * smooth((st - 0.45) / 0.3)))
        note_foot(("side", hand), got)
    if fine:
        for (p, n, down, along), hand in zip(hawse, (PORT, STBD)):
            fan(p, hand)
            for d in (-3.3, -4.2):                               # (where the cable and the flukes chafe her flare)
                weep(p.x + d, p.z + rng.uniform(-0.4, 0.3), hand, rng.uniform(0.8, 1.6), 0.15, rust=rng.uniform(0.55, 0.8), slant=0.08)
        # (the review of 2026-11-24: a weep under nearly every scuttle, a pair under every thrower and freeing port, all
        #  much of a length, read from the battle camera as a dotted line along her deck's edge, the submarine's "little
        #  flowerpots". So a weep starts only where something above can make one, and many sources have none. The review
        #  of round 2: so cut, with most runs short, faint and narrow, she read new from the yard, every run a pixel wide on
        #  her B20. So the runs from her deck's edge come in groups of two to four with bare plating between, as the
        #  submarine's do; in a group every second or third source has none; of those laid well over a third run long,
        #  1.4-2.8 m and broad, about a quarter of the long ones on into the band at her waterline; the rest 0.4-1.0 m)
        def hole_clear(x, z_top, z_bot, hand, wide):
            """(z_bot, wide) for a weep from z_top: it stops over the rigol of a scuttle it would cross, and passes one
            beside it no nearer than the rigol's end."""
            for hx_, hz, hd_ in holes:
                if hd_ != hand or not (z_bot - 0.45 < hz < z_top + 0.3):
                    continue
                d = abs(hx_ - x)
                if d < wide + 0.42:
                    if d > 0.54:
                        wide = d - 0.42
                    else:
                        z_bot = max(z_bot, hz + 0.5)
            return z_bot, wide

        tally = {PORT: [0, 0], STBD: [0, 0]}

        def edge_weep(x, z_top, hand, slant=0.0):
            """A weep from her deck's edge, long or short by the rule above (never fewer than a third long); whether it
            was laid."""
            n_long, n_all = tally[hand]
            if rng.random() < 0.4 or n_long < 0.34 * (n_all + 1) - 0.6:
                wide = rng.uniform(0.18, 0.28)
                long_ = 99.0 if rng.random() < 0.25 else rng.uniform(1.4, 2.8)
            else:
                wide, long_ = rng.uniform(0.13, 0.18), rng.uniform(0.4, 1.0)
            z_bot, wide = hole_clear(x, z_top, z_top - min(long_, z_top - ZB), hand, wide)
            if wide < 0.1 or z_top - z_bot < 0.35:
                return False
            if z_bot > ZB + 0.04:
                long_ = min(long_, z_top - z_bot)
            if not weep(x, z_top, hand, long_, wide, rust=rng.uniform(0.7, 1.0), slant=slant):
                return False
            tally[hand][0] += wide >= 0.18 and z_top - z_bot >= 1.3
            tally[hand][1] += 1
            return True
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
        # edge, half way between two (the review of round 2: so few were left over her scuttles that her forecastle's
        # side had hardly a run from its edge)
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
        for hand in (PORT, STBD):
            # the break of her forecastle: water off both decks runs down here, always
            weep(SB + 0.35, h.deck_z(SB + 0.35) - 0.04, hand, rng.uniform(2.0, 2.6), rng.uniform(0.22, 0.26), rust=0.95)
            weep(SB + 0.6, h.waist_z(SB + 0.6) + 0.1, hand, rng.uniform(0.6, 1.0), 0.16, rust=0.75)
            # every other place along her deck's edge the water leaves her: the gaps her throwers fire through, her
            # stern's fairleads, her freeing ports, her scuppers (x, the weep's head, its slant), from her stem aft
            srcs = []
            for tx in TX:
                d = rng.choice((-0.28, 0.3))
                srcs.append((tx + d, h.deck_z(tx + d) - 0.02, 0.0))
            for x in (F(0.86) - 0.4, F(0.965)):
                x += rng.uniform(-0.2, 0.2)
                srcs.append((x, h.deck_z(x) - 0.05, 0.0))
            for x, hd_ in ports:
                if hd_ == hand:
                    x += rng.uniform(-0.12, 0.12)
                    srcs.append((x, h.deck_z(x) - 0.02, 0.0))
            for x, hd_ in scuppers:
                if hd_ == hand:
                    srcs.append((x + rng.uniform(-0.05, 0.05), h.deck_z(x) - 0.22, 0.08 * smooth((x - 34.0) / 6.0)))
            srcs.sort(key=lambda s_: -s_[0])
            want, done, bare_to, skipped = rng.randint(2, 4), 0, (srcs[0][0] - rng.uniform(0.0, 5.0) if srcs else 0.0), True
            for x, zt_, sl_ in srcs:
                if bare_to is not None:
                    if x > bare_to:
                        continue                                 # (bare plating between the groups)
                    bare_to, want, done = None, rng.randint(2, 4), 0
                if not skipped and rng.random() < 0.45:
                    skipped = True
                    continue                                     # (in a group, every second or third source has none)
                skipped = False
                if edge_weep(x, zt_, hand, sl_):
                    done += 1
                    if done >= want:
                        bare_to = x - rng.uniform(3.5, 8.0)
        # under her scuttles: half have none, most of the rest a short faint run, and one or two each side run long;
        # each narrower than the hole it comes from
        for hand in (PORT, STBD):
            row = [(x, z) for x, z, hd_ in holes if hd_ == hand]
            longs = set(rng.sample(range(len(row)), min(2, len(row)))) if row else set()
            for i, (x, z) in enumerate(row):
                if i in longs:
                    weep(x + rng.uniform(-0.03, 0.03), z - 0.27, hand, rng.uniform(1.1, 1.7), rng.uniform(0.09, 0.11), rust=rng.uniform(0.75, 0.9),
                         slant=0.08 * smooth((x - 34.0) / 6.0))
                elif rng.random() < 0.35:                       # (fewer than before: on her B20 a run is darker now, and a row
                    weep(x + rng.uniform(-0.03, 0.03), z - 0.27, hand, rng.uniform(0.2, 0.75), rng.uniform(0.07, 0.1), rust=rng.uniform(0.4, 0.6),  # of short ones reads as dots)
                         slant=0.08 * smooth((x - 34.0) / 6.0))
        # from her strakes' seams, where the rivets bleed: short, faint and scattered, each starting on the seam
        for hand in (PORT, STBD):
            for off, fc in SEAMS:
                x = -40.0 + rng.uniform(0.0, 2.0)
                while x < 41.0:
                    if (not fc or x > h.step_at + 0.5) and abs(x - BX) > 1.5 and rng.random() < 0.3:
                        zt_ = h.waist_z(x) + off - 0.03
                        if ZB + 0.4 < zt_ < h.deck_z(x) - 0.3:
                            weep(x, zt_, hand, rng.uniform(0.25, 0.8), rng.uniform(0.1, 0.15), rust=rng.uniform(0.4, 0.65), slant=0.08 * smooth((x - 34.0) / 6.0))
                    x += rng.uniform(1.8, 4.5)
        # the band's top edge, ragged: short broad tongues of it licking up her side between the feet of her weeps
        for hand in (PORT, STBD):
            x = -41.5 + rng.uniform(0.0, 1.2)
            while x < 42.0:
                al = band_along(x, band_seed(hand))
                zt_ = ZB + rng.uniform(0.8, 1.5)
                wd_ = rng.uniform(0.22, 0.4)
                rs_ = min(0.66, (0.46 + 0.14 * rng.random()) * max(al, 0.5) * 1.3)
                if al > 0.3:
                    streak(x, zt_, hand, zt_ - ZB, wd_, rust=rs_, core_dark=0.85, rise=True, edge_dark=0.75)
                x += rng.uniform(0.8, 2.4)
        # salt: a chalky bloom dried under the deck's edge along her B20 panel, where her dark blue shows it most (her
        # weather is laid once for both her coats, and tongues from the tops of the Western Approaches panels would
        # stand out of her later blue as marks with nothing to start them). The review of round 2: soft tongues of salt
        # 0.12-0.24 could not be seen on the blue. So it is the submarine's bloom: runs of two to ten of her frames with
        # gaps of one to six, laid on her side's own net from the deck's edge down, palest (0.3-0.45) a little under the
        # edge, its foot wandering part way down the flat under her first row below the edge; clear of the weeps from
        # her deck's edge, her scuppers, the rigols over her scuttles, her panels' ends, her break and her forecastle's step
        def bloom_net(u, hand):
            """Her side's points at frame u for the bloom: the deck's edge, the first row under it (one or two of hers
            crowd within a few centimetres of the edge abaft the forecastle) and the one under that."""
            rz = h.rows_z(u)
            zd = rz[TOP]
            j1 = max(j for j in range(TOP) if rz[j] < zd - 0.08)
            w_ = zdeck(u)
            return [h.point(u, min(z_ / w_, 1.0), hand) for z_ in (zd, rz[j1], rz[j1 - 1])]

        def lay_bloom(hand):
            frames_ = sorted((h.point(u, 1.0, hand).x, u) for u in us)
            frames_ = [(x_, u) for x_, u in frames_ if P1 + 0.7 < x_ < P0 - 0.7 and abs(x_ - SB) > 1.0 and abs(x_ - BX) > 1.7]
            stops = [(xo - wo - abs(so) - 0.3, xo + wo + 0.3) for xo, wo, zt, zb, so, ko, lo in laid[hand] if zt > h.deck_z(xo) - 1.1]
            stops += [(x_ - 0.4, x_ + 0.4) for x_, hd_ in scuppers if hd_ == hand]
            for ex, es, k0, k1 in ends[hand]:
                xs_ = [ex + es * (z_ - ZB) for z_ in (2.0, 3.5, 5.6)]
                stops.append((min(xs_) - 0.5, max(xs_) + 0.5))
            free = [not any(a_ < x_ < b_ for a_, b_ in stops) for x_, _ in frames_]
            i = rng.randint(0, 3)
            while i < len(frames_) - 1:
                count = rng.randint(2, 10)
                j = i
                while j < len(frames_) and j - i <= count and free[j] and (j == i or frames_[j][0] - frames_[j - 1][0] < 1.2):
                    j += 1
                if j - i < 3:
                    i += 1
                    continue
                run = frames_[i:j]
                n_ = len(run) - 1
                peak = rng.uniform(0.38, 0.5)                    # (its palest 0.3-0.45)
                ph1, ph2, ph3 = (rng.uniform(0.0, 6.3) for _ in range(3))
                lines, values, facing = [[] for _ in range(4)], [], []
                for k in range(2 * n_ + 1):
                    a_, b_ = bloom_net(run[k // 2][1], hand), bloom_net(run[(k + 1) // 2][1], hand)
                    e_, r1, r2 = ((p_ + q_) * 0.5 for p_, q_ in zip(a_, b_))
                    x_ = e_.x
                    along = max(0.0, math.sin(math.pi * k / (2 * n_))) ** 0.6
                    d_ = 0.03 + 0.82 * along * max(0.0, 0.6 * math.sin(x_ * 1.9 + ph1) + 0.45 * math.sin(x_ * 4.7 + ph2))
                    if any(hd_ == hand and abs(hx_ - x_) < 0.62 and hz > r2.z - 0.45 for hx_, hz, hd_ in holes):
                        d_ = min(d_, max(0.03, (0.5 - (e_.z - r1.z)) / max(r1.z - r2.z, 0.05)))     # (clear of a scuttle's rigol)
                    d_ = min(max(d_, 0.03), 0.85)
                    lines[0].append(e_)
                    lines[1].append(e_.lerp(r1, 0.45))
                    lines[2].append(r1)
                    lines[3].append(r1.lerp(r2, d_))
                    values.append((peak * along * (0.72 + 0.28 * math.sin(x_ * 1.3 + ph3)) * rng.uniform(0.88, 1.0), d_))
                    facing.append(h.side(x_, lines[1][-1].z, hand)[1])
                paints_ = {panel_at(q_.x, q_.z, hand) for q_ in lines[1] + lines[3]}
                if len(paints_) != 1:
                    i += 1
                    continue
                m.use(yard.half(run[0][0]))
                got = m.bands(lines, facing, paints_.pop(), 0.016)
                for k, (v_, d_) in enumerate(values):
                    xk = got[0][k].x
                    pale[_key(got[0][k])] = v_ * (0.5 + 0.3 * (0.5 + 0.5 * math.sin(xk * 2.3 + ph2)))
                    pale[_key(got[1][k])] = v_
                    pale[_key(got[2][k])] = v_ * (0.3 + 0.5 * d_)
                    pale[_key(got[3][k])] = 0.0
                note_foot(("side", hand), got)
                i = j - 1 + rng.randint(1, 6)
        if uk:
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
        blocks = [("box", xb - 1.1, xb + 0.45, -span - 0.1, span + 0.1), ("box", wx - 0.9, wx + 0.7, -1.45, 1.45), ("box", wx, xh + 0.4, -1.6, 1.6),
                  ("box", hx_ - 0.6, hx_ + 0.6, -0.65, 0.65), ("disc", gxA, 0.0, 1.85), ("box", gxA - 2.05, gxA - 1.6, -0.8, 0.8),
                  ("box", hx - 1.9, hx + 1.9, -1.8, 1.8), ("box", hx - 3.1, hx - 1.8, -0.45, 0.45),
                  ("box", b1 - 0.1, b0 + 0.1, -BH - 0.1, BH + 0.1), ("box", 18.4, 20.8, -BH - 0.7, -BH + 0.1), ("box", 18.4, 20.8, BH - 0.1, BH + 0.7),
                  ("box", 14.8, 15.6, -BH - 0.3, -BH + 0.1), ("box", 14.8, 15.6, BH - 0.1, BH + 0.3), ("disc", mx, 0.0, 0.35),
                  ("box", c1 - 0.1, c0 + 0.1, -2.1, 2.1), ("box", e1 - 0.1, e0 + 0.1, -2.45, 2.45), ("box", ax_ - 2.45, ax_ - 1.4, -0.45, 0.45),
                  ("disc", gxY, 0.0, RB + 0.1), ("box", gxY + RB - 0.1, gxY + RB + 0.85, -0.7, 0.7),
                  ("box", xr_end - 0.5, xa + 0.2, -1.6, 1.6), ("box", hx2 - 0.95, hx2 + 0.9, -0.7, 0.7)]
        for bx0_, bl_, bb_, bh_ in ((2.4, 8.2, 1.85, STBD), (2.2, 7.4, 2.0, PORT)):            # (under her boats)
            by_ = bh_ * (h.half_at(bx0_) - 0.55 - bb_ * 0.5)
            blocks.append(("box", bx0_ - bl_ * 0.5, bx0_ + bl_ * 0.5, by_ - bb_ * 0.5, by_ + bb_ * 0.5))
        for hand in (PORT, STBD):
            blocks.append(("box", SB - 1.55, SB + 0.05, hand * 4.55 - 0.35, hand * 4.55 + 0.35))   # (the ladders at the break)
            blocks.append(("disc", xh, hand * 1.25, 0.34))
            for r0, r1 in ((SB - 0.55, TX[0] + 0.75), (TX[0] - 0.75, TX[1] + 0.75), (TX[1] - 0.75, TX[2] + 0.75), (TX[2] - 0.75, TX[2] - 3.1)):
                ya_ = hand * (h.half_at((r0 + r1) * 0.5) - 1.35)
                blocks.append(("box", r1 - 0.1, r0 + 0.1, min(ya_, hand * 9.0), max(ya_, hand * 9.0)))
        for fx_, fy_, fr_, _ in feet:
            blocks.append(("disc", fx_, fy_, fr_ + 0.05))
        # the plates' seams: along her at 1.8 m apart, across her every 6 m, staggered row by row
        for y in (-4.5, -2.7, -0.9, 0.9, 2.7, 4.5):
            xy = [(x / 4.0, y) for x in range(int(44.0 * 4), int(-45.0 * 4), -2)]
            for run in deck_runs(xy):
                m.use(yard.half(run[0][0]))
                m.strip([Vector((x, y_, deck_at(x, y_))) for x, y_ in run], [Z] * len(run), 0.012, "deck_seam", 0.006)
        for r_, (ya, yb) in enumerate(((-6.0, -4.5), (-4.5, -2.7), (-2.7, -0.9), (-0.9, 0.9), (0.9, 2.7), (2.7, 4.5), (4.5, 6.0))):
            for i in range(15):
                x = -43.0 + 6.0 * i + 3.0 * (r_ % 2)
                xy = [(x, ya + (yb - ya) * t / 6.0) for t in range(7)]
                for run in deck_runs(xy):
                    m.use(yard.half(x))
                    m.strip([Vector((x_, y_, deck_at(x_, y_))) for x_, y_ in run], [Z] * len(run), 0.012, "deck_seam", 0.006)
        # the paths her men wore: on the forecastle from the bridge round the guns to the windlass, along the waist
        # each side of her casings, down the quarterdeck between her racks
        for hand in (PORT, STBD):
            deck_band([(x / 2.0, hand * 3.7) for x in range(int(34.0 * 2), int(23.4 * 2), -1)], 0.4, (0.05, 0.18))
            deck_band([(x / 2.0, hand * 4.5) for x in range(int(23.2 * 2), int(14.4 * 2), -1)], 0.38, (0.05, 0.18))
            deck_band([(x / 2.0, hand * 2.6) for x in range(int(14.0 * 2), int((SB + 0.6) * 2), -1)], 0.42, (0.05, 0.2))
            deck_band([(x / 2.0, hand * 2.1) for x in range(int((SB - 1.6) * 2), int(-33.0 * 2), -1)], 0.4, (0.05, 0.18))
        deck_band([(x / 2.0, 0.0) for x in range(int((SB - 0.6) * 2), int(-34.6 * 2), -1)], 0.45, (0.05, 0.18))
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
        for r0, r1 in ((SB - 0.55, TX[0] + 0.75), (TX[0] - 0.75, TX[1] + 0.75), (TX[1] - 0.75, TX[2] + 0.75), (TX[2] - 0.75, TX[2] - 3.1)):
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
            for x0_, x1_ in ((43.0, SB + 0.4), (SB - 0.4, -44.5)):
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
                    lines_ = []
                    for off_ in (lambda t_: 0.36, lambda t_: 0.5 + 0.5 * t_, lambda t_: 0.76 + t_):
                        lines_.append([Vector((x, hand * (half_near(x) - off_(t_)), 0.0)) for x, (t_, _) in zip(seg, tb)])
                    lines_ = [[Vector((p_.x, p_.y, deck_at(p_.x, p_.y))) for p_ in line] for line in lines_]
                    m.use(yard.half(seg[0]))
                    got = m.bands(lines_, [Z] * len(seg), "deck", 0.008)
                    for k, x in enumerate(seg):
                        g = 0.55 + 0.45 * noise.noise(Vector((x * 0.4, hand * 3.0, 41.0)))
                        bb = tb[k][1]
                        stains[_key(got[0][k])], dark[_key(got[0][k])] = 0.42 * g * (1.0 + 0.25 * bb), 0.16 * g + 0.1 * bb
                        stains[_key(got[1][k])], dark[_key(got[1][k])] = 0.42 * g * (0.45 + 0.55 * bb), 0.16 * g * (0.45 + 0.4 * bb) + 0.08 * bb
                        stains[_key(got[2][k])], dark[_key(got[2][k])] = 0.0, 0.0
        # at the foot of every other fitting on her decks
        for i_, (fx_, fy_, fr_, ext) in enumerate(feet):
            if fr_ <= 0.0 or ext <= 0.0 or i_ in at_edge:
                continue
            loops = []
            for rr in (fr_, fr_ + ext * 0.45, fr_ + ext):
                loops.append([Vector((fx_ + math.cos(2 * math.pi * k / 14) * rr, fy_ + math.sin(2 * math.pi * k / 14) * rr, 0.0)) for k in range(15)])
            loops = [[Vector((q.x, q.y, deck_at(q.x, q.y))) for q in loop] for loop in loops]
            m.use(yard.half(fx_))
            got = m.bands(loops, [Z] * 15, "deck", 0.009)
            for row, (wv, dv) in zip(got, ((0.45, 0.18), (0.16, 0.07), (0.0, 0.0))):
                for v in row:
                    stains[_key(v)], dark[_key(v)] = wv, dv
        # the lanes trodden fore and aft inboard of her throwers and racks, where her depth-charge crews worked
        lane_blocks = [(fx_, fy_, fr_ + ext + 0.45) for fx_, fy_, fr_, ext in feet if fr_ > 0.0]
        for hand in (PORT, STBD):
            run_, lanes_ = [], []
            for xk in range(int((SB - 1.0) * 2), int(-33.5 * 2), -1):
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
                deck_band(r_, 0.32, (0.04, 0.22))
        # round her guns, on their platforms: worn by the crews' feet
        for cx_, cz_, r0_, r1_ in ((gxA, ztA, 1.15, 1.7), (gxY, ztY, 1.2, 2.15)):
            loops = [[Vector((cx_ + math.cos(2 * math.pi * k / 32) * rr, math.sin(2 * math.pi * k / 32) * rr, cz_)) for k in range(33)]
                     for rr in (r0_, (r0_ + r1_) * 0.5, r1_)]
            m.use(yard.half(cx_))
            got = m.bands(loops, [Z] * 33, "deck", 0.008)
            for row, (wv, dv) in zip(got, ((0.0, 0.0), (0.06, 0.22), (0.0, 0.0))):
                for v in row:
                    stains[_key(v)], dark[_key(v)] = wv, dv

    # ---- her houses: rust run down their walls from scuttles, ports, doors and the gutters of their roofs; each a
    # ribbon on one flat of a wall, in the wall's own paint. (The review of round 2: from the battle camera her houses
    # still read spotless, their runs 6-14 cm wide and pink-grey. So the runs that face outboard are 12-18 cm wide, rust
    # 0.7-0.95 with the core darkened at 0.7 so that they read brown, and some run all the way to the wall's foot; and a
    # soft tongue of grime hangs under the rims of the wheelhouse roof and of the X gun's platform)
    walls_laid = {}

    def wall_weep(x, y, hand, z_top, z_bot, wide, rust, paint, key_):
        """A brown run down a wall that faces outboard: full strength and width over its upper part, narrowing to a third
        and fading below (a run that reaches the wall's foot still shows there, where it meets the grime); its middle
        darkened at 0.7 and its shoulders at a little over half (a run whose shoulders were rust with little darkening read
        pink-grey on the light grey, and its tapering point a pixel wide)."""
        if not fine or z_top - z_bot < 0.15:
            return
        z_foot = deck_near(x, y) + 0.36
        to_foot = z_bot < z_foot + 0.02
        z_bot = max(z_bot, z_foot)                               # (clear of the grime at a wall's foot: two things never overlap)
        if z_top - z_bot < 0.15:
            return
        laid_w = walls_laid.setdefault(key_, [])
        for xo, wo, zt, zb in laid_w:
            if min(z_top, zt) > max(z_bot, zb):
                wide = min(wide, abs(x - xo) - wo - 0.03)
        if wide < 0.05:
            return
        laid_w.append((x, wide, z_top, z_bot))
        n_ = max(6, int((z_top - z_bot) / 0.35) + 2)
        zs = [z_top - (z_top - z_bot) * k / (n_ - 1) for k in range(n_)]
        m_ = yard.on(x)
        got = m_.ribbon([Vector((x, y, z)) for z in zs], [Vector((0, hand, 0))] * n_, wide, paint, 0.012,
                        taper=lambda q_: 1.0 - 0.67 * q_ ** 1.3, core=0.6)
        for k in range(n_):
            fade = min(1.0, (1.0 - k / (n_ - 1)) / 0.6) ** 0.7
            if to_foot:
                fade = 0.4 + 0.6 * fade
            stains[_key(got[2][k])], dark[_key(got[2][k])] = rust * fade, 0.7 * rust * fade
            for j in (1, 3):
                stains[_key(got[j][k])], dark[_key(got[j][k])] = 0.8 * rust * fade, 0.55 * rust * fade
        note_foot(("wall", hand, round(abs(y), 2)), got)

    def flank_paint(x, hand):
        """The paint of the wheelhouse's flank at x: each of its two houses' flanks is one face, painted by its middle."""
        mid_x = (b0 - 2.3 + bm) * 0.5 if x > bm else (bm + b1 + 0.5) * 0.5
        return bridge_paint(Vector((mid_x, hand * BH, (zf + t1) * 0.5)), Vector((0, hand, 0)))

    def drum_uv(q):
        """A place on the X gun's drum as (how far round it from her port beam, through ahead; its height)."""
        return (math.atan2(q.x - gxY, q.y) % (2 * math.pi)) * RB, q.z
    if fine:
        for hand in (PORT, STBD):
            zfoot = deck_at(16.5, BH) + 0.02
            # under her bridge windows: two of the three to the wall's foot, the third most often a shorter run; under
            # the chart house's scuttles most a run to its foot on the wheelhouse roof
            longs_ = set(rng.sample([0, 1, 2], 2))
            kw_ = 0
            for sx, z_hole, hk in [(q[0], q[2], q[4]) for q in holes_w if q[3] == hand]:
                if hk[0] == "bridge":
                    if kw_ in longs_:
                        wall_weep(sx + rng.uniform(-0.03, 0.03), hand * BH, hand, z_hole, zfoot, rng.uniform(0.14, 0.17), rng.uniform(0.8, 0.95),
                                  flank_paint(sx, hand), hk)
                    elif rng.random() < 0.8:
                        wall_weep(sx + rng.uniform(-0.03, 0.03), hand * BH, hand, z_hole, z_hole - rng.uniform(0.8, 1.5), rng.uniform(0.12, 0.15),
                                  rng.uniform(0.7, 0.9), flank_paint(sx, hand), hk)
                    kw_ += 1
                elif rng.random() < 0.8:
                    wall_weep(sx + rng.uniform(-0.03, 0.03), hand * 2.6, hand, z_hole, t1 + 0.04, rng.uniform(0.12, 0.14), rng.uniform(0.7, 0.9), "upper", hk)
            # from the roof's gutter: between her windows to the wall's foot; forward of them down onto the Carley float,
            # not on behind it; over her door, down to its drip moulding
            wall_weep(16.65 + rng.uniform(-0.04, 0.04), hand * BH, hand, t1 - 0.03, zfoot, rng.uniform(0.14, 0.17), rng.uniform(0.8, 0.95),
                      flank_paint(16.65, hand), ("bridge", hand))
            wall_weep(20.25 + rng.uniform(-0.08, 0.08), hand * BH, hand, t1 - 0.03, zf + 1.05 + 0.525 + 0.04, rng.uniform(0.14, 0.17),
                      rng.uniform(0.75, 0.9), flank_paint(20.25, hand), ("bridge", hand))
            wall_weep(15.2 + rng.uniform(-0.1, 0.1), hand * BH, hand, t1 - 0.03, zf + 2.0, rng.uniform(0.12, 0.15), rng.uniform(0.7, 0.85),
                      flank_paint(15.2, hand), ("bridge", hand))
            # from the ends of the bridge doors' drip mouldings, beside the chart house's door
            for dx_ in (-0.53, 0.53):
                if rng.random() < 0.8:
                    sx = 15.2 + dx_
                    wall_weep(sx, hand * BH, hand, zf + 1.92, zf + 1.92 - rng.uniform(0.7, 1.4), 0.12, rng.uniform(0.7, 0.85), flank_paint(sx, hand), ("bridge", hand))
            wall_weep(18.4 + rng.choice((-0.42, 0.42)), hand * 2.6, hand, t1 + 1.46, t1 + 1.46 - rng.uniform(0.5, 0.9), 0.12, rng.uniform(0.7, 0.85), "upper", ("chart", hand))
            for sx, to_foot in ((hx + 0.9, False), (hx - 0.6, True)):           # (the Hedgehog's platform)
                wall_weep(sx + rng.uniform(-0.05, 0.05), hand * 1.7, hand, zP - 0.03, zlo if to_foot else zP - rng.uniform(0.6, 1.0),
                          rng.uniform(0.13, 0.16), rng.uniform(0.75, 0.9), "upper", ("hedgehog", hand))
            cp = "upper_b" if (uk and hand == PORT) else "upper"
            for sx, to_foot in ((4.6, True), (3.0, False), (1.2, rng.random() < 0.5)):          # (the boiler-room casing)
                wall_weep(sx + rng.uniform(-0.1, 0.1), hand * 2.0, hand, ct - 0.03, Zc if to_foot else ct - rng.uniform(0.35, 0.6),
                          rng.uniform(0.13, 0.16), rng.uniform(0.75, 0.9), cp, ("casing", hand))
            for sx, to_foot in ((-6.6, True), (-7.7, False), (-8.9, rng.random() < 0.5)):      # (the engine-room casing, clear of its Carley float)
                wall_weep(sx + rng.uniform(-0.1, 0.1), hand * 2.0, hand, et - 0.03, Ze if to_foot else et - rng.uniform(0.4, 0.7),
                          rng.uniform(0.13, 0.16), rng.uniform(0.75, 0.9), "upper", ("engine", hand))

        def rim_grime(hand):
            """A soft tongue of grime under the rim of the wheelhouse roof, down the top of each flank between the runs from
            its gutter and clear over its windows' frames; one band for each house's flank, the two meeting at bm."""
            stops = [(xo - wo - 0.08, xo + wo + 0.08) for xo, wo, zt, zb in walls_laid.get(("bridge", hand), []) if zt > t1 - 0.6]
            xa_, xb_ = b1 + 0.6, b0 - 2.4
            nx_ = int((xb_ - xa_) / 0.25)
            xs_ = sorted(set([xa_ + (xb_ - xa_) * k / nx_ for k in range(nx_ + 1)] + [bm - 0.01, bm + 0.01]))
            ph1, ph2, ph3 = (rng.uniform(0.0, 6.3) for _ in range(3))
            runs_, cur_ = [], []
            for x_ in xs_:
                if any(a_ < x_ < b_ for a_, b_ in stops) or (cur_ and (cur_[-1] < bm) != (x_ < bm)):
                    if len(cur_) > 2:
                        runs_.append(cur_)
                    cur_ = [] if any(a_ < x_ < b_ for a_, b_ in stops) else [x_]
                else:
                    cur_.append(x_)
            if len(cur_) > 2:
                runs_.append(cur_)
            for run in runs_:
                lines, vals = [[], [], []], []
                for k, x_ in enumerate(run):
                    at_stop = [k == 0 and abs(x_ - (bm + 0.01)) > 0.02, k == len(run) - 1 and abs(x_ - (bm - 0.01)) > 0.02]
                    ends_ = 0.35 if any(at_stop) else 1.0
                    g = 0.45 + 0.55 * (0.5 + 0.5 * math.sin(x_ * 2.1 + ph1)) * (0.75 + 0.25 * math.sin(x_ * 5.3 + ph3))
                    d_ = 0.24 + 0.2 * (0.5 + 0.5 * math.sin(x_ * 1.4 + ph2))
                    lines[0].append(Vector((x_, hand * BH, t1 - 0.015)))
                    lines[1].append(Vector((x_, hand * BH, t1 - 0.1)))
                    lines[2].append(Vector((x_, hand * BH, t1 - d_)))
                    vals.append(g * ends_)
                got = yard.on(run[0]).bands(lines, [Vector((0, hand, 0))] * len(run), flank_paint(run[0], hand), 0.012)
                for k, g in enumerate(vals):
                    for row, (wv, sv) in zip(got, ((0.05, 0.16), (0.09, 0.28), (0.0, 0.0))):
                        stains[_key(row[k])], dark[_key(row[k])] = wv * g, sv * g
                note_foot(("wall", hand, BH), got)
        if fine:
            for hand in (PORT, STBD):
                rim_grime(hand)

        def drum_weep(cx_, cy_, r_, k_, sides_, z_top, z_bot, wide, rust, paint="upper", f0=1.0, f1=0.0, to_foot=False):
            """A soft brown run down a round wall (a lathe of `sides_` flats), down the middle of its flat k_, as `wall_weep`
            lays one. f0, f1: how far along the whole run its head and its foot are (1 its head, 0 its foot), when it is laid
            in two pieces; `to_foot`: it reaches the drum's foot and still shows there."""
            th = 2 * math.pi * (k_ + 0.5) / sides_
            out = Vector((math.sin(th), math.cos(th), 0.0))
            c_ = Vector((cx_, cy_, 0.0)) + out * r_ * math.cos(math.pi / sides_)
            n_ = 6
            zs = [z_top - (z_top - z_bot) * k / (n_ - 1) for k in range(n_)]
            got = yard.on(c_.x).ribbon([Vector((c_.x, c_.y, z)) for z in zs], [out] * n_, wide, paint, 0.012,
                                       taper=lambda q_: 1.0 - 0.67 * (1.0 - (f0 + (f1 - f0) * q_)) ** 1.3, core=0.6)
            for k in range(n_):
                fade = min(1.0, max(0.0, f0 + (f1 - f0) * k / (n_ - 1)) / 0.6) ** 0.7
                if to_foot:
                    fade = 0.4 + 0.6 * fade
                stains[_key(got[2][k])], dark[_key(got[2][k])] = rust * fade, 0.7 * rust * fade
                for j in (1, 3):
                    stains[_key(got[j][k])], dark[_key(got[j][k])] = 0.8 * rust * fade, 0.55 * rust * fade
            note_foot(("drum",), got, uv=drum_uv)

        def drum_run(k_, z_top, long_, wide, rust):
            """A run down the X gun's drum from z_top, `long_` at most and clear of the grime at its foot. On its quarterdeck
            side, where the drum steps in under the level of the forecastle deck, it is laid in two pieces, one on each skin."""
            th = 2 * math.pi * (k_ + 0.5) / 40
            aft_ = gxY + RB * math.sin(th) < SB - 0.1
            z_bot = max(z_top - long_, zm + 0.4 if aft_ else zfb + 0.12)
            foot_ = z_top - long_ < z_bot + 0.02
            span = z_top - z_bot
            if not aft_ or z_bot > zfb - 0.02:
                drum_weep(gxY, 0.0, RB, k_, 40, z_top, max(z_bot, zfb - 0.02), wide, rust, to_foot=foot_)
                return
            if z_top > zfb + 0.1:
                drum_weep(gxY, 0.0, RB, k_, 40, z_top, zfb - 0.02, wide, rust, f1=(zfb - 0.02 - z_bot) / span, to_foot=foot_)
            zt2 = min(z_top, zfb - 0.07)
            drum_weep(gxY, 0.0, RB - 0.04, k_, 40, zt2, z_bot, wide, rust, f0=(zt2 - z_bot) / span, to_foot=foot_)
        # on the X gun's bandstand: runs from under its platform's rim down its drum, the two under each Carley float's
        # brackets to the drum's foot, and from the forecastle deck's edge down the part of the drum that stands on the
        # quarterdeck (flat k faces 9k + 4.5 degrees round from her port beam, through ahead: 22-29 face her starboard quarter)
        if fine:
            for k_, long_, wide_, rust_ in ((22, 9.0, 0.13, 0.85), (24, 9.0, 0.14, 0.9), (27, 1.3, 0.13, 0.8), (29, 0.6, 0.12, 0.75), (16, 0.5, 0.12, 0.75),
                                            (37, 9.0, 0.13, 0.85), (35, 9.0, 0.14, 0.9), (33, 0.8, 0.13, 0.8), (3, 0.5, 0.12, 0.75)):
                drum_run(k_, ztY - 0.05, long_ * rng.uniform(0.9, 1.1), wide_, rust_ * rng.uniform(0.95, 1.05))
            for k_, long_ in ((31, 0.7),):
                drum_weep(gxY, 0.0, RB - 0.04, k_, 40, zfb - 0.07, max(zfb - 0.07 - long_, zm + 0.4), 0.12, rng.uniform(0.7, 0.8))
            # and a soft tongue of grime under its platform's rim, between the runs from under it (laid on the drum's own
            # corners and the middles of its flats; not behind the steps up to it)
            busy = {22, 24, 27, 29, 16, 37, 35, 33, 3, 8, 9, 10}
            ph1, ph2 = rng.uniform(0.0, 6.3), rng.uniform(0.0, 6.3)
            k_ = 0
            while k_ < 40:
                if k_ in busy:
                    k_ += 1
                    continue
                k1_ = k_
                while k1_ < 40 and k1_ not in busy:
                    k1_ += 1
                lines, vals, outs = [[], [], []], [], []
                for j in range(2 * (k1_ - k_) + 1):
                    th = 2 * math.pi * (k_ + 0.5 * j) / 40
                    out = Vector((math.sin(th), math.cos(th), 0.0))
                    r_ = RB if j % 2 == 0 else RB * math.cos(math.pi / 40)
                    q_ = Vector((gxY, 0.0, 0.0)) + out * r_
                    fwd_ = q_.x > SB - 0.1
                    d_ = 0.22 + 0.3 * (0.5 + 0.5 * math.sin(th * 3.0 + ph1)) * (0.6 + 0.4 * math.sin(th * 7.0 + ph2))
                    d_ = min(d_, 0.55 if fwd_ else 0.85)
                    ends_ = 0.4 if j in (0, 2 * (k1_ - k_)) else 1.0
                    g = (0.4 + 0.6 * (0.5 + 0.5 * math.sin(th * 4.0 + ph2))) * ends_
                    for line, z_ in zip(lines, (ztY - 0.015, ztY - 0.1, ztY - d_)):
                        line.append(q_ + Z * z_)
                    vals.append(g)
                    outs.append(out)
                got = yard.on(gxY).bands(lines, outs, "upper", 0.012)
                for k, g in enumerate(vals):
                    for row, (wv, sv) in zip(got, ((0.05, 0.15), (0.09, 0.27), (0.0, 0.0))):
                        stains[_key(row[k])], dark[_key(row[k])] = wv * g, sv * g
                note_foot(("drum",), got, uv=drum_uv)
                k_ = k1_

        # grime at the foot of the walls that stand on her decks: a ribbon round each, darkest at the deck and gone
        # 0.3 m up (laid, not painted on the wall's own points, which run its whole height: a ribbon's edge must carry
        # just what the skin under it does)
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
        zmid_b = (zf + t1) * 0.5
        foot_grime(plan_of(b0, bm, BH, 2.3, 10, (False, True)), True, bridge_paint, zmid_b,
                   skip=lambda a_, b_: abs(a_[0] - bm) < 0.01 and abs(b_[0] - bm) < 0.01)
        foot_grime(plan_of(bm, b1, BH, 0.5, 3, (True, False)), True, bridge_paint, zmid_b,
                   skip=lambda a_, b_: abs(a_[0] - bm) < 0.01 and abs(b_[0] - bm) < 0.01)
        foot_grime(plan_of(hx + 1.8, hx - 1.8, 1.7, 0.4, 3, (False, False)), True, lambda q, n_: "upper", (zlo + zP) * 0.5,
                   skip=lambda a_, b_: a_[0] < hx - 1.75 and b_[0] < hx - 1.75)                       # (not under its ladder)
        foot_grime(plan_of(c0, c1, 2.0, 0.5, 3, (False, False)), True, lambda q, n_: "upper_b" if (uk and n_.y > 0.7) else "upper",
                   Zc + 0.47, hgt=0.22)
        arc_ = [(gxY + (RB - 0.04) * math.sin(2 * math.pi * k / 40), (RB - 0.04) * math.cos(2 * math.pi * k / 40)) for k in range(40)]
        arc_ = [q for q in arc_[20:40] if q[0] < SB - 0.15]                                           # (the drum's after part, on the quarterdeck)
        foot_grime(arc_, False, lambda q, n_: "upper", (zm + zfb) * 0.5)

    yard.fire_points.sort(key=lambda q: -q[0])                   # (her fire.N run from her bow to her stern)
    S.sockets_common(yard)
    m.info["rust"] = "8A4E28"
    m.info.setdefault("file", {})["rust"] = m.info["rust"]
    seams_ = ("seam", "seam_b", "seam_g", "seam_p", "seam_bp", "seam_gp")
    hullish = ("hull", "wa_blue", "wa_green", "hull_p", "wa_blue_p", "wa_green_p", "boot") + seams_
    wall_keys = [k_ for k_ in lying_on if k_[0] == "wall"]

    def weather(p, n_, paint, part):
        if paint.endswith(Model.ON):
            paint = paint[:-len(Model.ON)]
        k = _key(p)
        salt = 0.0
        seed = 3.1 if p.y >= 0 else 7.7
        b20 = paint.endswith("_p") or paint in ("seam_p", "seam_bp", "seam_gp")
        if paint == "boot":
            # (her boot topping, every point of it: black, a little faded. Its top row had fallen through to the band
            #  below, which shaded its upper part from black to rust: a red-brown stripe along her waterline)
            wear, soot = 0.02, 0.22
        elif paint in hullish and n_[2] > 0.6 and p.z > h.deck_z(p.x) - 0.15:
            # (her waterway, the strip of her side's paint along the deck's edge: rust and dirt lie where the water does,
            #  in uneven runs of a few frames with gaps between; on her B20 little rust, or it reads as a pink stripe)
            g = 0.5 + 0.5 * noise.noise(Vector((p.x * 0.35, seed, 41.0)))
            run_ = smooth((noise.noise(Vector((p.x * 0.42, seed, 57.0))) + 0.05) / 0.3)
            if b20:
                wear, soot = 0.02 + 0.2 * g * run_, 0.1 + 0.14 * g * run_
            else:
                wear, soot = (0.12 + 0.3 * g) * (0.25 + 0.75 * run_), 0.1 + 0.08 * g
            wear, soot = max(wear, stains.get(k, 0.0)), max(soot, dark.get(k, 0.0))
        elif paint in hullish:
            # (her side's own weather is broad, nothing finer than a few metres, so that a streak's edge, which carries
            #  only this, cannot be told from the skin under it): a broad dinginess in soft patches, more toward her
            #  bow and her waterline, and the dark band where the sea washes her (`band_at`), mostly soot: wet dark
            #  paint, never red. On her B20 the dinginess is soot alone (the review of 2026-11-24: brown mixed into the
            #  blue came out lavender over her whole side, and the band's rust a red trim line over her boot topping)
            zd = max(h.deck_z(p.x), 0.5)
            up = min(max((p.z - ZB) / max(zd - ZB, 0.3), 0.0), 1.0)
            dim = 0.12 + 0.06 * noise.noise(Vector((p.x * 0.2, p.z * 0.3, seed))) + 0.05 * smooth((p.x - 10.0) / 32.0)
            dim *= 1.0 - 0.4 * up
            band = band_at(p.x, p.z, seed)
            patch = min(1.0, max(0.0, 0.5 + 0.8 * noise.noise(Vector((p.x * 0.3, p.z * 0.6, seed + 21.0)))))
            if b20:
                wear = 0.02 + (0.1 + 0.04 * patch - 0.02) * band
                soot = dim + (0.56 - 0.06 * patch - dim) * min(1.0, band * 1.3)
            else:
                wear = dim + (0.26 + 0.08 * patch - dim) * band
                soot = 0.6 * dim + (0.54 - 0.06 * patch - 0.6 * dim) * min(1.0, band * 1.3)
            if p.z < ZB + 0.02:
                wear = min(wear, 0.03)                           # (the row it shares with her boot topping: the band starts above it)
            wear = max(wear, stains.get(k, 0.0))
            soot = max(soot, dark.get(k, 0.0))
            salt = pale.get(k, 0.0)
            if paint in seams_:
                # (a seam or a rivet where a weep, a fan or a tongue of the band lies takes what it carries there)
                hand_ = PORT if p.y > 0 else STBD
                got_ = foot_at(("side", hand_), p.x, p.z)
                if got_ is None:
                    for key_ in wall_keys:
                        if key_[1] == hand_ and abs(abs(p.y) - key_[2]) < 0.04:
                            got_ = foot_at(key_, p.x, p.z)
                            if got_ is not None:
                                break
                if got_ is None and fine and abs(math.hypot(p.x - gxY, p.y) - RB) < 0.1 and zm < p.z < ztY + 0.05:
                    got_ = foot_at(("drum",), *drum_uv(p))       # (the X gun's drum: its runs and the grime under its rim)
                if got_ is not None:
                    wear, soot, salt = max(wear, got_[0]), max(soot, got_[1]), max(salt, got_[2])
        elif paint == "antifoul":
            wear = 0.12 * max(0.0, noise.noise(Vector((p.x * 0.2, p.y * 0.5, p.z * 0.5))))
            soot = 0.0
        elif paint == "deck":
            # (a worked deck: broad darker patches, soot 0.1 to 0.2 where her men and their gear stand most, between
            #  cleaner stretches; bleached by the sea in broad patches of its own)
            pt = smooth((noise.noise(Vector((p.x * 0.11, p.y * 0.2, 3.0))) + 0.12) / 0.45)
            soot = 0.04 + 0.03 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.3, p.y * 0.3, 0.0)))) + 0.12 * pt
            wear = 0.05 * max(0.0, noise.noise(Vector((p.x * 0.15, p.y * 0.12, 1.7))))
            salt = 0.12 + 0.1 * noise.noise(Vector((p.x * 0.1, p.y * 0.12, 5.0))) - 0.05 * pt
            wear, soot = max(wear, stains.get(k, 0.0)), max(soot, dark.get(k, 0.0))
        elif paint == "lino":
            # (her corticene: no salt, or pale salt over its red-brown reads pink)
            soot = 0.06 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.3, p.y * 0.3, 0.0))))
            wear, salt = 0.0, 0.02
        else:
            # (her houses and fittings: broad, for the same reason as her side; and grime at the foot of every wall
            #  where it meets her deck, over its lowest 0.3 m)
            soot = 0.035 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.07, p.y * 0.1, p.z * 0.1))))
            wear = 0.03 + 0.03 * noise.noise(Vector((p.x * 0.07, p.y * 0.1, p.z * 0.1 + 9.0)))
            if abs(n_[2]) < 0.5 and p.z < h.deck_z(p.x) + 0.6 and paint not in ("glass", "glass.lantern", "black", "brass"):
                dzl = p.z - deck_near(p.x, p.y)
                if -0.1 < dzl < 0.3:
                    gr = 0.75 + 0.25 * noise.noise(Vector((p.x * 0.9, p.y * 0.9, 23.0)))
                    soot = max(soot, 0.15 * gr * (1.0 - max(dzl, 0.0) / 0.3) ** 1.3)
                    wear = max(wear, 0.06 * gr * (1.0 - max(dzl, 0.0) / 0.3) ** 2)
            wear, soot, salt = max(wear, stains.get(k, 0.0)), max(soot, dark.get(k, 0.0)), pale.get(k, 0.0)
        return wear, soot, salt
    m.weather = weather
    S.clips_for_ship(m, yard, mains, "destroyer")

    # ---- her coats and her fittings by the month (her file's `schemes` and `fits`; README, "Decks by the month"):
    # the Western Approaches white with its blue and green panels as the first of the class came to sea in 1942, the
    # Admiralty Standard Scheme (G45 with the B20 panel) from the autumn of 1943, which is her own paint. The HF/DF
    # birdcage at her masthead and the IFF aerials came in 1943, the quarterdeck's two 20 mm guns early that year
    if uk:
        def coat(colours):
            for k_ in list(colours):
                if k_ + Model.ON in m.paints:
                    colours[k_ + Model.ON] = colours[k_]
            return colours
        wa = dict(RIVER_WA)
        wa.update({"seam": _dark(wa["hull"], 0.9), "seam_b": _dark(wa["wa_blue"], 0.9), "seam_g": _dark(wa["wa_green"], 0.9),
                   "seam_p": _dark(wa["hull_p"], 0.9), "seam_bp": _dark(wa["wa_blue_p"], 0.9), "seam_gp": _dark(wa["wa_green_p"], 0.9),
                   "roof": _dark(wa["upper"], 0.8), "door": _dark(wa["upper"], 0.82)})
        wa = {k_: v_ for k_, v_ in wa.items() if k_ in m.paints}
        m.info.setdefault("file", {})["schemes"] = [
            {"from": "1939-09", "name": "Western Approaches: white, with pale blue and green panels", "colours": coat(wa)},
            {"from": "1943-10", "name": "Admiralty Standard: G45 light grey, a B20 blue panel along her side", "colours": coat({k_: m.paints[k_] for k_ in wa})}]
    # (the first of the class came to sea in April 1942: a battle before then should show the corvette, or this ship
    #  in her 1942 fit and labelled; every month before 1943-10 shows her Western Approaches coat, so that coat is her
    #  first and has no later start, and the 1943 fittings are hidden with it)
    m.info.setdefault("file", {})["year"] = 1942
    m.info["file"]["year_note"] = "first commissioned 1942-04; before then show Corvette_UK, or this fit labelled"
    m.info.setdefault("file", {})["fits"] = [{"part": "guns.1943", "from": "1943-01", "name": "the quarterdeck's two 20 mm guns"},
                                             {"part": "radar.2", "from": "1943-03", "name": "the HF/DF birdcage and the IFF aerials at the masthead"}]

    # ---- her own clips: a pattern of depth charges, and a Hedgehog salvo
    ev = []
    for t_, sock, cue in ((0.0, "depth.1", "depth_charge_roll"), (0.3, "depth.2", None),
                          (0.6, "depth.thrower.port", "depth_charge_thrower"), (0.6, "depth.thrower.starboard", None),
                          (1.1, "depth.thrower.port.2", None), (1.1, "depth.thrower.starboard.2", None),
                          (1.6, "depth.1", "depth_charge_roll"), (1.9, "depth.2", None),
                          (2.2, "depth.thrower.port.3", "depth_charge_thrower"), (2.2, "depth.thrower.starboard.3", None),
                          (2.8, "depth.thrower.port.4", None), (2.8, "depth.thrower.starboard.4", None),
                          (3.4, "depth.1", None), (4.2, "depth.2", "depth_charge_roll")):
        e_ = {"t": t_, "fx": "depth_charge", "socket": sock}
        if cue:
            e_["cue"] = cue
        ev.append(e_)
    for t_ in (6.0, 6.7, 7.6):
        ev.append({"t": t_, "fx": "depth_charge_burst", "socket": "wake.stern", "cue": "depth_charge"})
    m.clips["depth_charges"] = {"long": 9.0, "loop": False, "about": "a fourteen-charge pattern: charges roll off both rails over the stern, the eight "
                                                                    "throwers fire in pairs, one each side; the sea heaves white astern some seconds after",
                                "tracks": [], "events": ev}
    ev = [{"t": 0.0, "fx": "gun_smoke", "socket": "hedgehog", "cue": "depth_charge_thrower"}]
    for k_ in range(6):                                          # (a pair of spigots' bombs at a time, front row first)
        ev.append({"t": 0.25 * k_, "fx": "muzzle_flash_small", "socket": "hedgehog"})
    m.clips["hedgehog"] = {"long": 2.0, "loop": False, "about": "the Hedgehog fires: its twenty-four bombs leave the spigots in a ripple, row by row, "
                                                                "in under a second and a half (no charge leaves her stern; the bombs burst only on a hit)",
                           "tracks": [], "events": ev}
    return m, yard




# ---- the Buckley-class destroyer escort ----------------------------------------------------------------------
# America's ocean escort of 1943-45: our own model of the long-hulled, turbo-electric type (the Buckley class, the most
# numerous of the long-hulled escorts built to one pattern and the hull the later classes were drawn on), from the
# historian's measurements of 2026-11-24: 93.3 m by 11.2, flush-decked with all her sheer in her forward fifth, a
# square transom; three 3-inch/50 guns in open-backed shields (the first on the main deck, the second on a round
# platform 2.4 m up at the forward end of her deckhouse, the third on the main deck aft facing astern), the Hedgehog
# on the centreline between the two forward guns, a long 01 deckhouse from the second gun aft to the twin 40 mm tub over
# the third, the open bridge over a small pilothouse, a pole mast with light tripod legs and the SL radome on its
# platform, one low oval funnel, one triple bank of tubes on the centreline abaft it, ten 20 mm guns in tubs, eight
# K-guns along the edges of her quarterdeck and two tracks of depth charges over her transom. She came to sea in April
# 1943: before then the game shows the destroyer (her file's `models`). Her number is our own, a plausible one in the
# class's range, painted plainly; she carries no name.

DE_NUMBER = "153"
# Her period paints (the historian's colours). Her side, her houses, her funnel and her fittings each carry three
# paints, one for each tone of a dazzle pattern ("hull", "hull_d", "hull_l"; "upper", "upper_d", "upper_l"; and so her
# seams and her doors), so that her file's `schemes` change only colours: in Measure 21 the three are one Navy Blue.
# Every horizontal surface is Deck Blue in every wartime measure.
DE_NAVY, DE_DECK, DE_OCEAN, DE_HAZE, DE_LIGHT, DE_PALE = "3B4653", "2D3440", "697379", "8C959B", "AAB0B3", "C9CDCF"
DE_BLACK, DE_WHITE = "262626", "EDEDE8"
DE_TONE = ("", "_d", "_l")


def de_coat(base, dark, light, mast, number, gun, deck=DE_DECK, number_dark=None):
    """One of her coats, as paints: the three tones of her side and her upperworks, their seams and doors, her masts,
    her hull number (and the number where it falls on a pale patch of a dazzle coat), her guns' barrels, her decks."""
    c = {}
    for suf, col in zip(DE_TONE, (base, dark, light)):
        c["hull" + suf] = c["upper" + suf] = col
        c["seam" + suf] = _dark(col, 0.86 if col != DE_BLACK else 1.25)
        c["door" + suf] = _dark(col, 0.84 if col != DE_BLACK else 1.2)
    c.update({"mast": mast, "number": number, "number_dark": number_dark or number, "gun": gun, "deck": deck, "roof": deck,
              "deck_seam": _dark(deck, 0.78)})
    return c


DE_M21 = de_coat(DE_NAVY, DE_NAVY, DE_NAVY, DE_NAVY, DE_LIGHT, DE_NAVY)
# Measure 32 to our own design in the manner of the escorts' patterns of 1944: Dull Black, Ocean Gray and Light Gray in
# large angular patches with sharp points, unlike port and starboard, over her side and on up her houses, funnel and
# shields; wide fields of the gray between bands and spikes of the black and the pale, the bands leaning both ways
DE_M32 = de_coat(DE_OCEAN, DE_BLACK, DE_LIGHT, DE_LIGHT, DE_WHITE, DE_OCEAN, number_dark=DE_BLACK)
DE_PLAIN = de_coat("7A848C", "7A848C", "7A848C", "7A848C", "E8E4DA", "7A848C", deck="565C61")
DE_M13 = de_coat(DE_HAZE, DE_HAZE, DE_HAZE, DE_HAZE, DE_WHITE, DE_HAZE)

# The pattern: on each side, (tone, its outline in x along her and z up), the later over the earlier; tone 1 is the
# dark, 2 the light, and what no outline covers is the ground (Ocean Gray). An outline is drawn on her side as seen
# from abeam and carried on over everything that stands on that side of her middle line (her houses, her funnel, her
# guns' shields, her boat), as the period's drawings were laid out.
DE_DAZZLE = {
    PORT: [
        (2, [(49.0, -1.0), (49.0, 3.6), (40.5, -1.0)]),                                                # pale low wedge at her stem
        (1, [(49.0, 3.6), (49.0, 30.0), (44.0, 30.0), (37.0, 2.2), (38.5, -1.0), (40.5, -1.0)]),          # black bow panel
        (2, [(33.5, -1.0), (30.5, -1.0), (35.5, 7.5), (38.5, 7.5)]),                                    # a pale stripe leaning forward
        (1, [(28.5, -1.0), (16.5, -1.0), (23.0, 4.4)]),                                                 # a black spike under the guns
        (2, [(31.0, 4.6), (23.0, 4.4), (14.0, 6.9), (11.0, 30.0), (24.0, 30.0)]),                       # pale over the gun deck and bridge
        (1, [(20.0, 6.6), (14.0, 6.9), (11.0, 30.0), (16.0, 30.0), (19.5, 9.6)]),                       # a black wedge at the bridge's back
        (1, [(9.0, -1.0), (2.5, -1.0), (-4.0, 11.5), (-4.0, 30.0), (3.0, 30.0), (3.0, 11.5)]),          # black band through the funnel, leaning aft
        (1, [(-13.0, -1.0), (-20.5, -1.0), (-26.5, 3.4), (-26.5, 30.0), (-24.0, 30.0), (-21.0, 3.4)]),       # black band aft of it, upright above her deck
        (2, [(-8.0, 3.4), (-21.0, 3.4), (-13.0, -1.0)]),                                                # pale triangle hung from her deck... point down
        (2, [(-8.0, 3.4), (-21.0, 3.4), (-24.5, 30.0), (-10.5, 30.0)]),
        (1, [(-36.0, -1.0), (-44.0, -1.0), (-40.0, 2.2)]),                                              # a black spike under the K-guns
        (2, [(-44.0, -1.0), (-49.0, -1.0), (-49.0, 6.0), (-45.5, 6.0)]),                                # pale wedge at her stern
    ],
    STBD: [
        (1, [(49.0, -1.0), (49.0, 2.6), (43.5, -1.0)]),                                                 # black low wedge at her stem
        (2, [(49.0, 2.6), (49.0, 30.0), (46.0, 30.0), (34.0, 3.2), (36.0, -1.0), (43.5, -1.0)]),          # pale bow panel
        (1, [(36.0, -1.0), (34.0, 3.2), (39.0, 30.0), (31.5, 30.0), (26.5, 4.4), (29.5, -1.0)]),          # black band leaning forward
        (2, [(22.0, -1.0), (14.0, -1.0), (20.5, 3.6)]),                                                 # pale spike, point up
        (1, [(26.5, 4.4), (31.5, 30.0), (22.5, 30.0), (14.5, 8.2), (19.0, 6.8)]),                        # black over the bridge front
        (2, [(14.5, 8.2), (22.5, 30.0), (12.5, 30.0), (8.5, 9.0)]),                                     # pale at the bridge's back and mast foot
        (1, [(5.5, -1.0), (-6.5, -1.0), (-0.5, 4.0), (-1.5, 30.0), (4.5, 30.0)]),                       # black funnel band, upright aft edge
        (2, [(-9.5, -1.0), (-15.5, -1.0), (-8.0, 4.4), (-9.0, 30.0), (-3.0, 30.0), (-3.0, 4.6)]),        # pale stripe
        (1, [(-15.5, -1.0), (-28.0, -1.0), (-22.5, 3.6), (-27.0, 30.0), (-17.0, 30.0)]),                 # black trapezoid under the 40 mm tub
        (2, [(-31.0, 3.4), (-39.5, -1.0), (-46.0, -1.0), (-49.0, 1.0), (-49.0, 3.4)]),                   # a pale wedge along her quarter
        (1, [(-42.0, 3.4), (-49.0, 3.4), (-49.0, 30.0), (-45.0, 30.0)]),                                 # a black flash at her stern
    ],
}


class EscortHull(FrigateHull):
    """The destroyer escort's hull: flush-decked, her freeboard by the historian's table (5.6 m at the stem head, 4.2 at
    0.15 of her length, 3.3 from 0.35 to 0.8, 2.9 at the transom: all her sheer in her forward fifth), a fine entry
    and a long parallel body from 0.35 to 0.75 of her length (`fore_body`, `aft_body`: where her beam begins to narrow,
    as u), a straight raked stem, and a run that rises over her last quarter to a square transom two thirds of her beam
    wide, her two screws turning clear under it. Her side is laid out by height (`WhalerHull`), with no step."""
    FREEBOARD = ((0.0, 5.6), (0.15, 4.2), (0.35, 3.3), (0.8, 3.3), (1.0, 2.9))

    def __init__(self, *a, fore_body=0.32, aft_body=-0.46, **kw):
        super().__init__(*a, **kw)
        self.fore_body, self.aft_body = fore_body, aft_body
        from ships import _pchip
        self._pchip = _pchip

    def deck_z(self, x):
        return self._pchip(self.FREEBOARD, 0.5 - x / self.L)

    def beam(self, u):
        if u >= self.fore_body:
            t = (u - self.fore_body) / (1.0 - self.fore_body)
            return self.B * 0.5 * max(0.0, 1.0 - t ** 1.9) ** 0.6
        if u <= self.aft_body:
            t = (self.aft_body - u) / (1.0 + self.aft_body)
            return self.B * 0.5 * (1.0 - (1.0 - self.transom) * t ** 1.7)
        return self.B * 0.5

    BOOT_FOOT = -0.6

    def shares(self, u):
        # (the boot topping's foot 0.6 m under her waterline on every frame. The first review: at 0.22 m down the
        #  swell and the clear water showed her red antifouling along her whole length as a thin red-orange line at
        #  the sea's edge, like a model's painted waterline stripe; a wartime DE showed black there)
        s = super().shares(u)
        lo, hi = -0.13, 0.0
        if self.point(u, lo, PORT).z >= self.BOOT_FOOT:      # (her shallow run aft: as deep as her rows allow)
            s[0] = lo
            return s
        for _ in range(24):
            w = (lo + hi) * 0.5
            if self.point(u, w, PORT).z < self.BOOT_FOOT:
                lo = w
            else:
                hi = w
        s[0] = (lo + hi) * 0.5
        return s

    def half_water(self, u):
        d = super().half_water(u)
        if u < -0.5:
            d *= lerp(1.0, 0.86, smooth((-u - 0.5) / 0.5))
        return d


def destroyer_escort(tag="USA", fine=True):
    """A Buckley-class destroyer escort, 93.3 m by 11.2 (see the notes above `DE_NUMBER`)."""
    S, MER = _pieces()
    from ships import hoop
    usa = tag == "USA"
    paints = livery("USA" if usa else "PLAIN", "destroyer")
    paints.update({"boot": "1F1F1F", "antifoul": "7A3025", "charge": "4C5254", "gear": "33383D", "bright": "8E9194", "chain": "2B2826",
                   "anchor": "2C2725", "float": "59626C", "grabline": "4A463C", "steel": "34383C", "net": "4C4E48", "canvas": "4A4F55",
                   "glass": "1B2A33", "funnel_top": DE_BLACK, "lens": "26343C", "rubber": "232323", "brass_dull": "6E5A3A",
                   "raft": "6E6A61", "oar": "6A5B47", "insulator": "7A6A58"})                # (her insulators brown porcelain)
    paints.update(DE_M21 if usa else DE_PLAIN)
    name, title = ("Escort_USA", "Destroyer escort, American layout (our own model)") if usa else ("Escort", "Destroyer escort (our own model)")
    m = Model(name, title, "ship", paints, fine)
    L = 93.3

    def F(f):                                                # (a place along her as a share of her length from the stem head)
        return (0.5 - f) * L
    lines = dict(L=L, B=11.2, D=3.3, T=3.2, rake=3.5, counter=0.0, stern="transom", flare=0.5, fine=1.5, full=0.76, bilge=3.4, wl_fore=0.86,
                 transom=0.67)
    rows = (0.12, 0.25, 0.37, 0.48, 0.58, 0.67, 0.75, 0.82, 0.88, 0.93, 0.97) if fine else (0.5, 0.9)
    h = EscortHull(**lines, trim=0.0, forefoot=0.45, boot_top=0.35, lower=rows, upper=(1.0,), crowd=0.0, rise=0.84, stem_pow=1.0)
    ZB = h.boot_top
    BX = -0.3                                                # (her back breaks abaft her funnel, before her tubes)
    yard = Yard(m, h, break_x=BX)
    yard.soot_at, yard.rust_at = [], []
    FRAMES = 180 if fine else 48
    f0 = len(m.faces)
    yard.hull("deck", frames=FRAMES)
    us = hull_frames(h, FRAMES, BX)
    XT = h.frame_x(-1.0)                                     # (her transom)
    # ---- her transom: `Yard.hull` closes her stern with one fan; a square transom wants a face of its own, laid in
    # rows across her at the heights of her side's own points, so that her boot topping runs on across it
    keep = [i for i in range(len(m.faces)) if not (i >= f0 and len(m.faces[i]) == 3 and all(abs(m.verts[j].x - XT) < 1e-3 for j in m.faces[i]))]
    for nm_ in ("faces", "fpaint", "fpart", "fsmooth", "fcoat"):
        setattr(m, nm_, [getattr(m, nm_)[i] for i in keep])
    used_ = {j for f_ in m.faces for j in f_}                # (and the fan's own points, now in no face, go with it)
    keepv = [j for j in range(len(m.verts)) if j in used_]
    if len(keepv) < len(m.verts):
        at_ = {j: k for k, j in enumerate(keepv)}
        for nm_ in ("verts", "vcoat", "vblend", "vsoot"):
            setattr(m, nm_, [getattr(m, nm_)[j] for j in keepv])
        m.faces = [tuple(at_[j] for j in f_) for f_ in m.faces]
        m.lying = {at_[j]: v for j, v in m.lying.items() if j in at_}
    below = [-1.0, -0.86, -0.68, -0.48, -0.3, -0.16] if fine else [-1.0, -0.7, -0.35]
    ring_p = [h.point(-1.0, w, PORT) for w in below + list(h.shares(-1.0))]
    cols_ = 8 if fine else 2
    m.use("aft")
    for a_, b_ in zip(ring_p, ring_p[1:]):
        za = (a_.z + b_.z) * 0.5
        paint_ = "antifoul" if za < EscortHull.BOOT_FOOT else ("boot" if za < ZB else "hull")
        verts_ = []
        for c in range(cols_ + 1):
            s_ = 1.0 - 2.0 * c / cols_
            verts_ += [Vector((XT, a_.y * s_, a_.z)), Vector((XT, b_.y * s_, b_.z))]
        m.add(verts_, [(2 * c, 2 * c + 1, 2 * c + 3, 2 * c + 2) for c in range(cols_)], paint_, False, lambda q: -X)
    f1 = len(m.faces)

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

    def deck_at(x, y):
        """Her deck's height at a place on it, its camber and all (as `Yard.hull` lays it)."""
        e = h.point(uw(x, h.deck_z(x))[0], 1.0, PORT)
        half = max(e.y - 0.35, e.y * 0.5)
        t = min(abs(y) / half, 1.0)
        return e.z + 0.02 + 0.22 * (1.0 - t * t) * min(1.0, half / 4.0)

    half_cache = {}

    def half_near(x):
        k_ = int(math.floor(x * 4.0))
        if k_ not in half_cache:
            half_cache[k_] = h.half_at((k_ + 0.5) / 4.0)
        return half_cache[k_]

    def deck_near(x, y):
        half = max(half_near(x) - 0.35, 0.5)
        t = min(abs(y) / half, 1.0)
        return h.deck_z(x) + 0.02 + 0.22 * (1.0 - t * t) * min(1.0, half / 4.0)

    # ---- her coat's pattern: the tone at a place on either side of her (see `DE_DAZZLE`)
    pattern = DE_DAZZLE if usa else {PORT: [], STBD: []}

    def inside(poly, x, z):
        c_ = False
        n_ = len(poly)
        for i in range(n_):
            (ax, az), (bx, bz) = poly[i], poly[(i + 1) % n_]
            if (az > z) != (bz > z) and x < ax + (z - az) * (bx - ax) / (bz - az):
                c_ = not c_
        return c_

    def tone_at(x, z, hand):
        t = 0
        for tone, poly in pattern[hand]:
            if inside(poly, x, z):
                t = tone
        return t

    def side_paint(x, z, hand):
        return "hull" + DE_TONE[tone_at(x, z, hand)]
    # (her side's faces: the boot topping from 0.6 m under her waterline to 0.35 over it, the red under it, her coat
    #  over it; the strip along the deck's edge, her waterway, is a horizontal surface and Deck Blue)
    side_i = {m.paint_at[k_] for k_ in ("hull", "boot", "antifoul")}
    for i in range(f0, f1):
        if m.fpaint[i] not in side_i:
            continue
        vs = [m.verts[j] for j in m.faces[i]]
        mid = sum(vs, Vector()) / len(vs)
        nrm = (vs[1] - vs[0]).cross(vs[2] - vs[0])
        if len(vs) > 3:
            nrm += (vs[2] - vs[0]).cross(vs[3] - vs[0])
        if nrm.length > 1e-12 and abs(nrm.normalized().z) > 0.8 and mid.z > 2.0:
            m.fpaint[i] = m.paint_at["deck"]
        elif min(v.z for v in vs) >= ZB - 0.01:
            m.fpaint[i] = m.paint_at["hull"]
        elif mid.z > EscortHull.BOOT_FOOT:
            m.fpaint[i] = m.paint_at["boot"]
        else:
            m.fpaint[i] = m.paint_at["antifoul"]
    feet = []                                                # (what stands on her decks)
    pre_wear = {}                                            # (weather laid as she is built: the funnel's brown soot)
    holes = []                                               # (scuttles and hawse holes in her side: (x, z, hand))
    blocks = []                                              # (what covers her deck: (x0, x1, y0, y1), no deck seam under it)

    # ---- small pieces of her own -------------------------------------------------------------------------------
    def dhouse(x0, x1, half, ztop, foot=None, r=0.6, steps=4, square=(False, False), part=None, every=1.1, top="deck",
               rows_=(0.0, 0.12, 0.35, 0.65, 1.0), paint="upper", y=0.0):
        """A deckhouse whose walls are a net of points (rows up it, a column every `every` metres along it), so that
        its pattern and the grime at its foot are laid finely; its foot follows the deck under it (`foot`: the height
        of its foot at (x, y); by default the deck there). Returns its plan."""
        mm = m.use(part) if part else yard.on((x0 + x1) * 0.5)
        plan = Model.round_rect(x0, x1, y - half, y + half, r, steps if fine else 1)
        if (square[0] or square[1]) and len(plan) > 4:
            n_ = (steps if fine else 1) + 1
            fore, rear = max(x0, x1), min(x0, x1)
            c_ = [plan[i * n_:(i + 1) * n_] for i in range(4)]
            if square[0]:
                c_[0], c_[3] = [(fore, y + half)], [(fore, y - half)]
            if square[1]:
                c_[1], c_[2] = [(rear, y + half)], [(rear, y - half)]
            plan = [q for corner in c_ for q in corner]
        dense = []
        for (ax, ay), (bx, by) in zip(plan, plan[1:] + plan[:1]):
            k_ = max(1, int(round(math.hypot(bx - ax, by - ay) / (every if fine else 8.0))))
            dense += [(lerp(ax, bx, i / k_), lerp(ay, by, i / k_)) for i in range(k_)]
        fz = foot or (lambda px, py: deck_at(px, py) - 0.03)
        feet_z = [fz(px, py) for px, py in dense]
        rr = rows_ if fine else (0.0, 1.0)
        rings = [[Vector((px, py, zf + (ztop - zf) * t)) for (px, py), zf in zip(dense, feet_z)] for t in rr]
        mm.skin(rings, paint, (False, False), smooth=True)
        c_ = Vector((sum(p[0] for p in dense) / len(dense), sum(p[1] for p in dense) / len(dense), ztop))
        mm.add(rings[-1] + [c_], [(k, (k + 1) % len(dense), len(dense)) for k in range(len(dense))], top, False, lambda q: Z)
        return plan

    def house_plating(plan, z0, z1, belts=(), every=1.6):
        """Her houses are welded: a faint seam round a wall at each belt's height and upright butts every so far."""
        if not fine:
            return
        total, at = S.walk(plan)
        steps = max(8, int(total / 0.3))
        ring = [at(total * i / steps) for i in range(steps + 1)]
        for z in belts:
            m.strip([q + Z * z for q, _ in ring], [o for _, o in ring], 0.01, "seam", 0.006)
        for i in range(int(total / every)):
            q, out = at((i + 0.5) * total / int(total / every))
            m.strip([q + Z * z0, q + Z * z1], [out, out], 0.01, "seam", 0.006)

    def door(x, y, z, hand, wall_x=False):
        """A watertight door in a wall (its hinge side forward): the door, its frame, its six dogs and two hinges, the
        drip moulding over it. `wall_x`: in a wall that faces fore or aft (`hand` then +1 forward, -1 aft)."""
        if not fine:
            return
        o = Vector((hand, 0, 0)) if wall_x else Vector((0, hand, 0))
        a = Vector((0, 1, 0)) if wall_x else Vector((1, 0, 0))
        c = Vector((x, y, z + 0.93))
        yaw = 90.0 if wall_x else 0.0
        m.box(c + o * 0.025, (0.86, 0.05, 1.92), "upper", yaw=yaw)                                 # its frame
        m.box(c + o * 0.06, (0.7, 0.04, 1.78), "door", yaw=yaw)
        for s in (-1, 1):
            for dz_ in (-0.55, 0.0, 0.55):
                m.box(c + o * 0.09 + a * s * 0.3 + Z * dz_, (0.08, 0.035, 0.035), "steel", yaw=yaw)
        for dz_ in (-0.6, 0.6):
            m.rod(c + o * 0.07 + a * 0.37 + Z * (dz_ - 0.07), c + o * 0.07 + a * 0.37 + Z * (dz_ + 0.07), 0.025, "steel", sides=6)
        m.box(c + o * 0.06 + Z * 1.02, (1.0, 0.1, 0.05), "upper", yaw=yaw)

    def locker(x, y, z, hand, long=1.0, high=0.9, deep=0.6):
        """A ready-use locker against a wall or on deck: its lid hinged at the back, hasps on its front."""
        m.box((x, y, z + high * 0.5), (long, deep, high), "upper")
        if fine:
            m.box((x, y, z + high + 0.025), (long + 0.05, deep + 0.05, 0.05), "upper")
            m.rod((x - long * 0.5, y - hand * deep * 0.5, z + high + 0.04), (x + long * 0.5, y - hand * deep * 0.5, z + high + 0.04), 0.016, "upper", sides=6)
            for s in (-0.3, 0.3):
                m.box((x + s * long, y + hand * (deep * 0.5 + 0.01), z + high - 0.1), (0.05, 0.02, 0.12), "steel")
        feet.append((x, y, max(long, deep) * 0.6, 0.3))

    def tub20(x, y, z, facing, high=1.1, r=0.9):
        """A 20 mm gun in its tub: a round splinter wall 1.1 m high, a rolled lip round its top, and the gun on its
        pedestal inside it (`oerlikon`), trained on its own bearing (plus to starboard)."""
        mm = yard.on(x)
        mm.tub((x, y, z), r, high, "upper", wall=0.05, sides=32 if fine else 8, floor="deck")
        if fine:
            hoop(mm, (x, y, z + high), Z, r - 0.02, 0.03, "upper", sides=32)
            for k in range(6):                                                                       # its stiffeners inside
                a_ = 2 * math.pi * (k + 0.5) / 6
                mm.box((x + math.cos(a_) * (r - 0.08), y + math.sin(a_) * (r - 0.08), z + high * 0.5), (0.05, 0.1, high - 0.1), "upper",
                       yaw=math.degrees(a_))
        oerlikon(yard, x, y, z, facing, fine)

    def chock(x, hand):
        """An open fairlead at the deck's edge: a base plate with two horns curled in over the rope."""
        if not fine:
            return
        y = hand * (half_near(x) - 0.3)
        zd = deck_at(x, y)
        mm = yard.on(x)
        mm.box((x, y, zd + 0.04), (0.8, 0.3, 0.08), "gear")
        for s in (-1, 1):
            mm.lathe((x + s * 0.27, y, zd + 0.05), Z, [(0.0, 0.09), (0.22, 0.07)], "gear", 10)
            mm.rod((x + s * 0.27, y, zd + 0.26), (x + s * 0.12, y, zd + 0.33), 0.06, "gear", sides=8)
        feet.append((x, y, 0.5, 0.2))

    def lifeline(pts, high=1.05, every=1.55, wires=(0.36, 0.71, 1.05)):
        """Lifelines on stanchions along a row of points on her deck: three wires, a stanchion every so far."""
        if not fine:
            return
        pts = [Vector(p) for p in pts]
        stan = []
        for a_, b_ in zip(pts, pts[1:]):
            k_ = max(1, int(round((b_ - a_).length / every)))
            stan += [a_.lerp(b_, j / k_) for j in range(k_)]
        stan.append(pts[-1])
        for p in stan:
            mm = yard.on(p.x)
            mm.rod(p - Z * 0.03, p + Z * high, 0.028, "upper", sides=6, caps=(False, True))
            mm.box(p + Z * 0.01, (0.12, 0.12, 0.02), "upper")
        for a_, b_ in zip(stan, stan[1:]):
            mm = yard.on((a_.x + b_.x) * 0.5)
            for hz in wires:
                sag = 0.025 * (b_ - a_).length / every
                mid_ = (a_ + b_) * 0.5 + Z * (hz - sag)
                mm.rod(a_ + Z * hz, mid_, 0.011, "rope", sides=3, caps=(False, False), smooth=False)
                mm.rod(mid_, b_ + Z * hz, 0.011, "rope", sides=3, caps=(False, False), smooth=False)

    # ---- the forecastle: jackstaff, the bow's short bulwark and its bullnose, hawse pipes and anchors, the two
    # wildcats and their cables, bitts, fairleads, vents, a hatch ------------------------------------------------
    m.use("fore")
    jx = F(0.01)
    jz = deck_at(jx, 0.0)
    m.rod((jx, 0, jz - 0.05), (jx + 0.12, 0, jz + 3.0), 0.05, "upper", rb=0.03, sides=8)
    if fine:
        for zz in (0.25, 1.2):                                                                      # its brackets
            m.box((jx + 0.01 * zz, 0, jz + zz), (0.12, 0.16, 0.05), "steel")
        m.lathe((jx + 0.12, 0, jz + 3.0), Z, [(0.0, 0.05), (0.06, 0.05), (0.08, 0.0)], "upper", 8)
    m.socket("jack", (jx + 0.12, 0, jz + 3.0), (1, 0, 0), "fore", "the jack flies from the staff at her stem head (in harbour)")
    BWX = F(0.08)                                            # (where the bow's bulwark ends)
    for hand in (PORT, STBD):                                # the bow's short bulwark: her side carried up 0.9 m, its cap rolled
        xs_ = sorted(set([h.point(u, 1.0, hand).x for u in us if BWX + 2.05 < h.point(u, 1.0, hand).x < F(0.0) - 0.06]
                         + [BWX + 0.25 * k for k in range(9)]))
        lo, hi, lo_in, hi_in = [], [], [], []
        for x in xs_:
            u = uw(x, h.deck_z(x), hand)[0]
            p = h.point(u, 1.0, hand)
            q = h.point(u, 0.92, hand)
            way = (p - q).normalized()
            out = Vector((0, hand, 0)) if abs(p.y) > 0.3 else Vector((0.0, hand, 0.0))
            rise_ = min(1.0, 0.1 + 0.9 * (x - BWX) / 2.0) ** 0.8         # (its after end swept down to the deck)
            top = p + way * 0.92 * rise_ + out * 0.03
            lo.append(p - Z * 0.04)
            hi.append(top)
            inn = Vector((0, -hand * 0.07, 0))
            lo_in.append(p - Z * 0.04 + inn)
            hi_in.append(top + inn)
        k_ = len(xs_)
        fc = [(k, k + 1, k_ + k + 1, k_ + k) for k in range(k_ - 1)]
        m.add(lo + hi, fc, "hull", True, lambda q, s=hand: Vector((0, s, 0)))
        m.add(lo_in + hi_in, fc, "upper", True, lambda q, s=hand: Vector((0, -s, 0)))
        if fine:
            caps_ = [[p + Vector((0, -hand * 0.035, 0)) + (Vector((0, math.cos(math.radians(a)), 0)) * hand * 0.06 + Z * math.sin(math.radians(a)) * 0.06)
                      for a in range(-90, 271, 45)] for p in hi]
            m.skin(caps_, "upper", (True, True))
        else:
            m.add(hi + hi_in, fc, "upper", False, lambda q: Z)
        m.add([lo[0], lo_in[0], hi_in[0], hi[0]], [(0, 1, 2, 3)], "upper", False, lambda q: -X)
        if fine:                                             # its stays
            x = BWX + 2.2
            while x < F(0.0) - 1.4:
                y_ = hand * (h.half_at(x) - 0.12)
                m.box((x, y_, deck_at(x, y_) + 0.42), (0.06, 0.14, 0.78), "upper")
                x += 1.2
    if fine:                                                 # the bullnose: a closed fairlead through the stem head
        sx = F(0.0) - 0.35
        sz = deck_at(sx, 0.0) + 0.42
        m.lathe((sx - 0.2, 0, sz), X, [(0.0, 0.28), (0.04, 0.3), (0.36, 0.3), (0.4, 0.28)], "upper", 20, caps=(False, False))
        m.lathe((sx - 0.2, 0, sz), X, [(0.0, 0.2), (0.4, 0.2)], "black", 20, caps=(False, False))
        hoop(m, (sx + 0.2, 0, sz), X, 0.25, 0.045, "upper", sides=20)
        hoop(m, (sx - 0.2, 0, sz), X, 0.25, 0.045, "upper", sides=20)
    # the hawse pipes: their mouths on deck, the cables up to the two wildcats, on into the navel pipes; on her bow the
    # hawse holes with their bolsters, and the stockless anchors housed in them
    xh, wx = F(0.045), F(0.073)
    hawse = []
    for hand in (PORT, STBD):
        yh = hand * min(1.05, half_near(xh) - 0.55)
        zh = deck_at(xh, yh)
        m.lathe((xh, yh, zh - 0.1), Z, [(0.0, 0.3), (0.14, 0.3), (0.17, 0.22)], "steel", 20 if fine else 6)
        m.disc((xh, yh, zh + 0.075), Z, 0.21, "black", 16 if fine else 6)
        g = Vector((wx, hand * 0.95, deck_at(wx, 0.95)))
        # the wildcat: a base, the drum with its whelps, a cap; the brake band's lever beside it
        m.lathe(g, Z, [(0.0, 0.5), (0.08, 0.5), (0.12, 0.42), (0.3, 0.38)], "gear", 24 if fine else 6)
        m.lathe(g + Z * 0.3, Z, [(0.0, 0.4), (0.06, 0.4), (0.08, 0.32), (0.3, 0.3), (0.32, 0.4), (0.38, 0.4), (0.42, 0.25), (0.5, 0.12)], "gear", 28 if fine else 8)
        if fine:
            for k in range(8):
                a_ = 2 * math.pi * k / 8
                m.box(g + Z * 0.46 + Vector((math.cos(a_) * 0.33, math.sin(a_) * 0.33, 0)), (0.12, 0.07, 0.16), "bright", yaw=math.degrees(a_))
            m.rod(g + Vector((-0.55, hand * 0.35, 0.0)), g + Vector((-0.55, hand * 0.35, 0.9)), 0.03, "steel", sides=6)
            m.ball(g + Vector((-0.55, hand * 0.35, 0.92)), 0.05, "black", 8, 4)
        feet.append((wx, hand * 0.95, 0.6, 0.35))
        # the cable: from the hawse pipe's mouth to the wildcat, round it, and on aft into the navel pipe
        nav = Vector((wx - 1.1, hand * 0.55, deck_at(wx - 1.1, 0.55)))
        m.lathe(nav - Z * 0.08, Z, [(0.0, 0.26), (0.12, 0.26), (0.15, 0.19)], "steel", 20 if fine else 6)
        m.disc(nav + Z * 0.075, Z, 0.17, "black", 16 if fine else 6)
        for a_, b_ in ((Vector((xh - 0.2, yh, zh + 0.09)), g + Vector((0.32, 0.0, 0.45))), (g + Vector((-0.32, -hand * 0.1, 0.45)), nav + Vector((0.12, 0, 0.09)))):
            if fine:
                nl = int((a_ - b_).length / 0.11)
                d_ = (b_ - a_).normalized()
                yaw = math.degrees(math.atan2(d_.y, d_.x))
                pitch = math.degrees(math.asin(max(-1.0, min(1.0, d_.z))))
                for k in range(nl + 1):
                    p = a_.lerp(b_, k / max(nl, 1))
                    p.z = max(p.z, deck_near(p.x, p.y) + 0.06)
                    m.box(p, (0.16, 0.1, 0.035) if k % 2 else (0.16, 0.035, 0.1), "chain", yaw=yaw, pitch=pitch)
            else:
                m.box((a_ + b_) * 0.5, ((a_ - b_).length, 0.12, 0.1), "chain", yaw=math.degrees(math.atan2(b_.y - a_.y, b_.x - a_.x)))
        p, n = h.side(F(0.05), deck(F(0.05)) - 1.2, hand)
        m.lathe(p - n * 0.04, n, [(0.0, 0.4), (0.11, 0.4), (0.14, 0.3)], "hull", 24 if fine else 6)
        m.disc(p + n * 0.145, n, 0.28, "black", 20 if fine else 6)
        along = Vector((n.y * -hand, n.x * hand, 0.0)).normalized() if abs(n.z) < 0.99 else X
        down = n.cross(along).normalized()
        if down.z > 0:
            down = -down
        stockless_anchor(m, p + n * 0.14, n, down, along, fine)
        hawse.append((p, n))
        holes.append((p.x, p.z, hand))
        yard.rust_at.append((p.x, p.y, p.z, 3.0))
    if fine:                                                 # a deck plate under the wildcats' machinery, bolted
        m.box((wx, 0, deck_at(wx, 0.0) + 0.02), (1.3, 2.9, 0.04), "gear")
    for bx_, by_ in ((F(0.095), 2.1), (F(0.135), 3.3), (F(0.4), 5.0), (F(0.6), 5.0), (F(0.74), 4.6)):
        for hand in (PORT, STBD):
            y_ = hand * min(by_, half_near(bx_) - 0.75)
            bitts(yard, bx_, y_, deck_at(bx_, y_) - 0.02, k=0.62)
            feet.append((bx_, y_, 0.55, 0.3))
    for cx_ in (F(0.1), F(0.142), F(0.41), F(0.59), F(0.75)):
        for hand in (PORT, STBD):
            chock(cx_, hand)
    hx_ = F(0.115)
    zh_ = deck_at(hx_, 0.0) - 0.02
    m.use("fore")
    m.box((hx_, 0, zh_ + 0.18), (0.9, 0.9, 0.36), "upper")                                         # a scuttle hatch to the forepeak
    m.box((hx_, 0, zh_ + 0.38), (0.96, 0.96, 0.05), "upper")
    if fine:
        for s in (-0.25, 0.25):
            m.rod((hx_ - 0.48, s, zh_ + 0.42), (hx_ - 0.48, s + 0.12, zh_ + 0.42), 0.02, "steel", sides=6)
    feet.append((hx_, 0.0, 0.5, 0.5))
    for vx_, vy_ in ((F(0.125), 1.6), (F(0.19), 2.9)):
        for hand in (PORT, STBD):
            mushroom(yard, vx_, hand * vy_, deck_at(vx_, vy_) - 0.02, r=0.28, high=0.85)
            feet.append((vx_, hand * vy_, 0.22, 0.25))

    # ---- her three 3-inch/50 guns: each a single dual-purpose gun on its pedestal behind an open-backed shield ----
    mains = []

    def three_inch(gx, zt, letter, aft, part0=None):
        """A 3-inch/50 on its pedestal mounting, trained ahead (`aft`: astern), standing at height zt: a bolted foot,
        the training ring, the carriage and the cradle's cheeks; the shield, open at the back (a flat front 1.25 m
        across with a slot for the gun up to its top, angled wings, sides running aft to 2.3 m across and 1.8 m deep,
        1.6 m high, the sides' tops falling aft, a rolled lip along its edges, bolts down its joints, a sight port each
        side of the slot); the gun 3.81 m long with its slide and recoil cylinders, breech, loading tray; the pointer's
        telescope and handwheels on its left, the trainer's on its right, each with his shoulder rest. Laid 3 degrees up."""
        rot = Matrix.Rotation(math.radians(180.0 if aft else 0.0), 3, "Z")
        o = Vector((gx, 0.0, zt))

        def W(p):
            return o + rot @ Vector(p)
        lx, ly = rot @ X, rot @ Y
        yaw0 = 180.0 if aft else 0.0
        part0 = part0 or yard.half(gx)
        m.use(part0)
        m.lathe(o - Z * 0.03, Z, [(0.0, 0.58), (0.06, 0.58), (0.09, 0.48), (0.15, 0.44)], "upper", 32 if fine else 8)
        if fine:
            for k in range(10):
                a_ = 2 * math.pi * (k + 0.5) / 10
                q = o + Vector((math.cos(a_) * 0.53, math.sin(a_) * 0.53, 0.03))
                m.lathe(q, Z, [(0.0, 0.025), (0.012, 0.025), (0.025, 0.011)], "steel", 6)
        feet.append((gx, 0.0, 0.62, 0.35))
        tn = m.part(f"turret.{letter}", part0, tuple(o), axis=(0, 0, -1), limits=[-150, 150], kind="turn",
                    note="a 3-inch/50 gun's mounting: trains; plus turns it clockwise seen from above, so its bearing is its rest bearing plus the turn "
                         f"(0 ahead, 90 to starboard, 180 astern); rest bearing {int(yaw0)}; about 15 degrees a second")
        m.parts[m.part_at[tn]].rest, m.parts[m.part_at[tn]].rate = yaw0, 15.0
        m.use(tn)
        m.lathe(o + Z * 0.12, Z, [(0.0, 0.44), (0.03, 0.47), (0.1, 0.47), (0.14, 0.33), (0.62, 0.25), (0.68, 0.29)], "upper", 32 if fine else 8)
        PZ = 1.22                                            # (the trunnions' height over the platform)
        if fine:
            eased_box(m, W((0.0, 0.0, 0.84)), lx, Z, (0.78, 0.66, 0.16), "upper", r=0.03, bevel=0.02)                # the carriage
            for s in (-1, 1):
                eased_box(m, W((0.12, s * 0.25, PZ - 0.1)), lx, Z, (0.8, 0.06, 0.5), "upper", r=0.015, bevel=0.012)  # the cradle's cheeks
                m.lathe(W((0.3, s * 0.27, PZ)), ly * s, [(0.0, 0.085), (0.05, 0.085), (0.06, 0.065)], "upper", 16)   # trunnion bosses
            for s in (-1, 1):                                                                                      # footrests each side
                m.box(W((-0.35, s * 0.62, 0.32)), (0.5, 0.36, 0.04), "upper", yaw=yaw0)
                m.rod(W((-0.1, s * 0.33, 0.62)), W((-0.3, s * 0.6, 0.34)), 0.03, "upper", sides=6)
        else:
            m.box(W((0.0, 0, 0.84)), (0.78, 0.66, 0.16), "upper", yaw=yaw0)
        # the shield (its plan: the front at 0.85 ahead, wings out to the sides at 0.2, sides back to -0.95)
        TH = 0.04
        Z0, Z1_ = 0.38, 1.98                                 # (its foot and its top at the front, over the platform)
        HF, HW = 0.62, 1.15                                  # (half the front's breadth; half its whole breadth)
        SW = 0.13                                            # (half the slot's width; it runs from 0.74 up to the top)
        XF, XW, XR = 0.85, 0.22, -0.95
        ZR = 1.48                                            # (the sides' top at their after end)

        def top_at(xl):
            return Z1_ if xl >= XW else lerp(ZR, Z1_, (xl - XR) / (XW - XR))
        for y0, y1, z0, z1 in ((SW, HF, Z0, Z1_), (-HF, -SW, Z0, Z1_), (-SW, SW, Z0, 0.74)):
            plate(m, [W((XF, y0, z0)), W((XF, y1, z0)), W((XF, y1, z1)), W((XF, y0, z1))], TH, "upper")
        for s in (-1, 1):
            plate(m, [W((XF, s * HF, Z0)), W((XW, s * HW, Z0)), W((XW, s * HW, Z1_)), W((XF, s * HF, Z1_))], TH, "upper")    # the wings
            plate(m, [W((XW, s * HW, Z0)), W((XR, s * HW, Z0)), W((XR, s * HW, ZR)), W((XW, s * HW, Z1_))], TH, "upper")      # the sides
        if fine:
            for s in (-1, 1):                                # the rolled lip along its top and its open after edges
                path = [W((XR, s * (HW + 0.02), Z0)), W((XR, s * (HW + 0.02), ZR)), W((XW, s * (HW + 0.02), Z1_)), W((XF - 0.01, s * HF, Z1_ + 0.01)),
                        W((XF - 0.01, s * SW, Z1_ + 0.01))]
                for a_, b_ in zip(path, path[1:]):
                    m.rod(a_, b_, 0.025, "upper", sides=10)
                for p_ in path[1:-1]:
                    m.ball(p_, 0.025, "upper", 10, 6)
                m.rod(W((XF + 0.02, s * SW, 0.74)), W((XF + 0.02, s * SW, Z1_)), 0.022, "upper", sides=8)             # the slot's edges
            m.rod(W((XF + 0.02, -SW, 0.74)), W((XF + 0.02, SW, 0.74)), 0.022, "upper", sides=8)

            def bolt(p, way):
                m.lathe(p, way, [(0.0, 0.022), (0.011, 0.022), (0.02, 0.01)], "upper", 6)
            nf = lx
            for s in (-1, 1):                                # bolts down the joints of front, wings and sides
                zr = Z0 + 0.1
                while zr < Z1_ - 0.05:
                    bolt(W((XF + TH * 0.5, s * (HF - 0.05), zr)), nf)
                    bolt(W((XW, s * (HW + TH * 0.5), zr)) - lx * 0.05, ly * s)
                    zr += 0.17
            for s in (-1, 1):                                # the sight ports, their shutters
                m.box(W((XF + 0.02, s * 0.4, 1.36)), (0.05, 0.18, 0.12), "black", yaw=yaw0)
                hinge = W((XF + 0.04, s * 0.4, 1.45))
                lid = (lx * math.cos(math.radians(60.0)) + Z * math.sin(math.radians(60.0))).normalized()
                plate(m, [hinge - ly * 0.11, hinge + ly * 0.11, hinge + ly * 0.11 + lid * 0.17, hinge - ly * 0.11 + lid * 0.17], 0.02, "upper")
                m.box(W((XF - 0.25, s * 0.55, 1.1)), (0.06, 0.05, 1.3), "upper", yaw=yaw0)                         # stiffeners inside its front
                m.rod(W((XF - 0.05, s * 0.55, 0.9)), W((0.15, s * 0.4, 0.9)), 0.03, "upper", sides=6)              # its stay to the carriage
            m.box(W((-0.6, 0.85, 0.75)), (0.45, 0.35, 0.5), "upper", yaw=yaw0)                                     # the fuze-setter's box
        # the gun: 3.81 m from the breech's face to the muzzle, the trunnions 0.62 m ahead of the breech
        piv = W((0.3, 0.0, PZ))
        gn = m.part(f"turret.{letter}.gun.1", tn, tuple(piv), axis=tuple(-ly), limits=[-10, 85], slide=tuple(-lx), slide_limits=[0.0, 0.32], kind="turn",
                    note="a gun: plus lifts the muzzle (-10 to 85: a dual-purpose gun); slides back along its own length when it fires")
        m.use(gn)
        e = math.radians(3.0)
        ax = (lx * math.cos(e) + Z * math.sin(e)).normalized()
        upg = ax.cross(ly).normalized()
        if upg.z < 0:
            upg = -upg
        m.lathe(piv - ax * 0.62, ax, [(0.0, 0.12), (0.3, 0.12), (0.33, 0.1), (0.9, 0.088), (3.7, 0.066), (3.75, 0.072), (3.81, 0.072)], "gun", 24 if fine else 6,
                caps=(True, False))
        tip = piv + ax * 3.19
        m.disc(tip, ax, 0.072, "gun", 24 if fine else 6)
        m.disc(tip + ax * 0.004, ax, 0.038, "black", 16 if fine else 6)
        if fine:
            eased_box(m, piv + ax * 0.05, ax, upg, (0.62, 0.3, 0.3), "upper", r=0.05, bevel=0.03)                 # the slide (recoil housing)
            for s in (-1, 1):
                m.rod(piv - ax * 0.25 + upg * 0.17 + ly * s * 0.08, piv + ax * 0.55 + upg * 0.17 + ly * s * 0.08, 0.05, "upper", sides=12)    # recoil cylinders
            m.rod(piv - ax * 0.2 - upg * 0.16, piv + ax * 0.5 - upg * 0.16, 0.055, "upper", sides=12)
            m.box(piv - ax * 0.68, (0.24, 0.3, 0.3), "steel", yaw=yaw0, pitch=3.0 if not aft else -3.0)           # the breech block
            m.box(piv - ax * 1.05 - upg * 0.06, (0.6, 0.2, 0.05), "steel", yaw=yaw0, pitch=3.0 if not aft else -3.0)   # the loading tray
            for s in (-1, 1):                                                                                      # sights, handwheels, shoulder rests
                tel = piv + ly * s * 0.36 + upg * 0.12
                m.rod(tel - ax * 0.35, tel + ax * 0.45, 0.04, "steel", sides=10)
                m.disc(tel + ax * 0.45, ax, 0.035, "lens", 10)
                m.box(tel - ax * 0.2 - upg * 0.08, (0.12, 0.06, 0.12), "steel", yaw=yaw0)
                wh = piv - ax * 0.45 + ly * s * 0.45 - upg * 0.2
                m.rod(wh - ly * s * 0.12, wh, 0.016, "steel", sides=6)
                m.lathe(wh, ly * s, [(0.0, 0.16), (0.02, 0.16)], "steel", 20)
                m.rod(wh + ly * s * 0.01 + upg * 0.16, wh + ly * s * 0.01 + upg * 0.16 + ly * s * 0.08, 0.015, "steel", sides=4)
                m.rod(piv - ax * 0.5 + ly * s * 0.36 + upg * 0.1, piv - ax * 0.85 + ly * s * 0.5 + upg * 0.15, 0.025, "steel", sides=6)
                m.box(piv - ax * 0.88 + ly * s * 0.5 + upg * 0.15, (0.08, 0.16, 0.22), "rubber", yaw=yaw0)
        else:
            m.box(piv + ax * 0.05, (0.62, 0.3, 0.3), "upper", yaw=yaw0)
        m.socket(f"muzzle.turret.{letter}.1", tip, ax, gn, "flash, smoke and the shell leave here")
        mains.append((tn, [gn], gx, aft))
        m.use(part0)
        return tn

    # gun 1, on the main deck forward, with its ready-use lockers abreast it
    gx1 = F(0.16)
    three_inch(gx1, deck_at(gx1, 0.0) - 0.02, "A", False)
    blocks.append((gx1 - 1.0, gx1 + 1.0, -1.0, 1.0))
    for hand in (PORT, STBD):
        lx_ = gx1 - 0.9
        ly_ = hand * min(3.2, half_near(lx_) - 1.0)
        yard.on(lx_)
        locker(lx_, ly_, deck_at(lx_, ly_) - 0.02, hand, long=1.1, high=0.85, deep=0.6)
    yard.fire_points.append((gx1, 0.0, deck(gx1)))

    # ---- the Hedgehog, on the centreline between gun 1 and gun 2: a low cradle carrying its spigot bed tilted
    # forward, twenty-four bombs on their spigots in four rows of six, a splinter screen of 1 m along each side
    hx = F(0.21)
    zH = deck_at(hx, 0.0) - 0.02
    m.use("fore")
    m.box((hx, 0, zH + 0.12), (1.9, 2.6, 0.24), "upper")                                          # the cradle's bed
    m.box((hx + 0.1, 0, zH + 0.45), (0.9, 0.9, 0.5), "upper")                                     # its pedestal
    blocks.append((hx - 1.4, hx + 1.4, -1.8, 1.8))
    feet.append((hx, 0.0, 1.2, 0.3))
    tilt = math.radians(15.0)
    cf, cu = Vector((math.cos(tilt), 0.0, -math.sin(tilt))), Vector((math.sin(tilt), 0.0, math.cos(tilt)))
    cc = Vector((hx + 0.1, 0.0, zH + 0.86))
    for s in (-1, 1):
        m.box((hx + 0.1, s * 1.15, zH + 0.52), (0.4, 0.13, 0.64), "upper")                        # the trunnion standards
        m.lathe((hx + 0.1, s * 1.09, cc.z), Y * s, [(0.0, 0.12), (0.13, 0.12), (0.15, 0.09)], "upper", 14 if fine else 6)
    if fine:
        eased_box(m, cc, cf, cu, (1.85, 2.3, 0.1), "upper", r=0.03, bevel=0.02)                   # the spigot bed's plate
        m.rod(cc - Y * 1.15, cc + Y * 1.15, 0.07, "upper", sides=12)
        for k in range(3):
            eased_box(m, cc - cu * 0.16 + cf * ((k - 1) * 0.62), cf, cu, (0.08, 2.15, 0.22), "upper", r=0.01, bevel=0.01)
    else:
        m.box(cc, (1.85, 2.3, 0.1), "upper", pitch=-15.0)
    for row in range(4):
        beam_c = cc + cf * ((row - 1.5) * 0.42) + cu * 0.11
        if fine:
            eased_box(m, beam_c, cf, cu, (0.16, 2.2, 0.12), "steel", r=0.015, bevel=0.01)
        el = math.radians(66.0 - row * 3.0)
        for col in range(6):
            yc = (col - 2.5) * 0.36
            fan = math.radians((col - 2.5) * 1.0)
            way = Vector((math.cos(el) * math.cos(fan), math.cos(el) * math.sin(fan), math.sin(el))).normalized()
            base = beam_c + Y * yc + cu * 0.06
            m.rod(base, base + way * 0.5, 0.032, "steel", sides=8 if fine else 4)
            if fine:
                m.lathe(base, way, [(0.0, 0.07), (0.04, 0.07), (0.05, 0.04)], "steel", 10)
                m.lathe(base + way * 0.04, way, [(0.0, 0.03), (0.02, 0.085), (0.1, 0.085), (0.12, 0.045), (0.55, 0.043)], "steel", 10)
                m.lathe(base + way * 0.5, way, [(0.0, 0.05), (0.06, 0.082), (0.16, 0.09), (0.42, 0.088), (0.56, 0.065), (0.64, 0.03), (0.67, 0.0)], "charge", 12)
            else:
                m.rod(base + way * 0.45, base + way * 1.1, 0.09, "charge", sides=4)
    for s in (-1, 1):                                                                              # the splinter screens
        a_, b_ = Vector((hx + 1.25, s * 1.55, zH)), Vector((hx - 1.25, s * 1.55, zH))
        plate(m, [a_ - Z * 0.02, b_ - Z * 0.02, b_ + Z * 1.0, a_ + Z * 1.0], 0.04, "upper")
        if fine:
            m.rod(a_ + Z * 1.0, b_ + Z * 1.0, 0.025, "upper", sides=8)
            for x_ in (hx - 1.2, hx, hx + 1.2):
                m.box((x_, s * 1.48, zH + 0.48), (0.05, 0.1, 0.9), "upper")
    m.socket("hedgehog", cc + cu * 1.0 + cf * 0.2, (math.cos(math.radians(60.0)), 0, math.sin(math.radians(60.0))), "fore",
             "the Hedgehog: twenty-four bombs are thrown from here in a ripple, to fall in a ring about 40 m across some 200-250 m ahead")
    yard.fire_points.append((hx, 0.0, zH + 0.5))

    # ---- the 01 deckhouse, from gun 2 aft to the 40 mm tub over gun 3, in two lengths either side of her break --
    Z1 = 5.7                                                 # (its roof: 2.4 m over her main deck amidships)
    HX0, HX1, HH = F(0.245), F(0.722), 3.8
    for part, a_, b_ in MER.split(yard, HX0, HX1):
        two = a_ != HX0 or b_ != HX1
        plan_ = dhouse(a_, b_, HH, Z1, r=1.2 if a_ == HX0 else 0.5, square=(two and part == "aft", two and part == "fore"), part=part)
        house_plating(plan_, deck(a_) - 0.05 if a_ == HX0 else 3.3, Z1 - 0.05, belts=(Z1 - 1.22,), every=1.8)
    blocks.append((HX1 - 0.2, HX0 + 0.2, -HH - 0.2, HH + 0.2))
    # its doors (watertight, hinged forward), scuttles along its sides, lockers, Carley floats and floater nets
    DOORS = (F(0.275), F(0.385), F(0.46), F(0.53), F(0.61), F(0.705))
    for hand in (PORT, STBD):
        for dx_ in DOORS:
            m.use(yard.half(dx_))
            door(dx_, hand * (HH + 0.0), deck_at(dx_, HH) - 0.02, hand)
            feet.append((dx_, hand * (HH + 0.3), 0.3, 0.2))
        x = F(0.255)
        k = 0
        while x > HX1 + 0.8:
            if all(abs(x - d_) > 0.9 for d_ in DOORS) and abs(x - BX) > 0.5:
                m.use(yard.half(x))
                wall_scuttle(m, (x, hand * HH, Z1 - 0.78), (0, hand, 0), "upper", r=0.14)
                holes.append((x, Z1 - 0.78, hand * 10))
            x -= 2.45 if k % 3 else 1.6
            k += 1
    rafts = [(F(0.415), PORT), (F(0.565), PORT), (F(0.565), STBD), (F(0.655), STBD)]
    for rx_, hand in rafts:
        m.use(yard.half(rx_))
        # (fat and standing proud of the wall on its brackets, so that it casts a shadow; its paddles lashed across it
        #  and a third strap; its own drab tone. Flat against the wall they read from the battle camera as oval windows)
        carley(m, (rx_, hand * (HH + 0.29), deck_at(rx_, HH) + 1.45), (0, hand, 0), long=2.3, wide=1.15, wall_paint="upper", paint="raft", rt=0.15,
               gap=0.29, paddles="oar", straps=3)
    nets = [(F(0.44), PORT), (F(0.64), PORT), (F(0.49), STBD)]
    for nx_, hand in nets:                                   # floater nets in their baskets, slung on the deckhouse's side
        m.use(yard.half(nx_))
        zb_ = deck_at(nx_, HH) + 0.9
        m.box((nx_, hand * (HH + 0.32), zb_ + 0.35), (2.0, 0.55, 0.7), "net")
        if fine:
            for s in (-1, 1):
                m.box((nx_ + s * 1.02, hand * (HH + 0.32), zb_ + 0.38), (0.05, 0.6, 0.8), "upper")
                m.rod((nx_ + s * 0.9, hand * HH, zb_ - 0.05), (nx_ + s * 0.9, hand * (HH + 0.6), zb_ - 0.05), 0.03, "upper", sides=6)
            m.box((nx_, hand * (HH + 0.6), zb_ + 0.15), (2.04, 0.04, 0.3), "upper")
            for k in range(7):                                                                         # the net's floats in rolls
                m.lathe((nx_ - 0.9 + k * 0.3, hand * (HH + 0.32), zb_ + 0.72), Y, [(-0.2, 0.0), (-0.2, 0.09), (0.2, 0.09), (0.2, 0.0)], "float", 10)
    for lx_, hand in ((F(0.395), STBD), (F(0.505), PORT), (F(0.68), PORT), (F(0.68), STBD)):
        m.use(yard.half(lx_))
        locker(lx_, hand * (HH + 0.32), deck_at(lx_, HH) - 0.02, hand, long=1.2, high=1.1, deep=0.6)
    # ladders up the deckhouse's sides to its roof, and down from its after end to the main deck
    for hand in (PORT, STBD):
        lad_x = F(0.398) + 1.0
        m.use(yard.half(lad_x))
        inclined_ladder(m, (lad_x - 2.2, hand * (HH + 0.45), deck_at(lad_x - 2.2, HH + 0.45)), (lad_x, hand * (HH + 0.45), Z1 + 0.02), wide=0.6)
        m.use("aft")
        inclined_ladder(m, (HX1 - 2.1, hand * 2.85, deck_at(HX1 - 2.1, 2.85)), (HX1 - 0.02, hand * 2.85, Z1 + 0.02), wide=0.6)
    m.use("fore")

    # ---- gun 2, on its round platform 2.4 m up at the deckhouse's forward end, firing over the Hedgehog and gun 1
    gx2 = F(0.265)
    ZP2 = 5.95
    RP = 2.4
    m.lathe((gx2, 0, deck_at(gx2 + RP, 0.0) - 0.08), Z, [(0.0, RP), (ZP2 - deck_at(gx2 + RP, 0.0) + 0.08, RP)], "upper", 48 if fine else 10, caps=(False, False))
    m.disc((gx2, 0, ZP2), Z, RP, "deck", 48 if fine else 10)
    if fine:
        m.lathe((gx2, 0, ZP2 - 0.02), Z, [(0.0, RP + 0.04), (0.05, RP + 0.04)], "upper", 48, caps=(False, False))   # its rim
        S.railing(m, [(gx2 + (RP - 0.1) * math.cos(math.radians(a)), (RP - 0.1) * math.sin(math.radians(a)), ZP2) for a in range(-120, 121, 15)],
                  high=1.0, every=0.9)
        for s in (-1, 1):                                                                            # steps up to it from the 01 roof
            m.box((gx2 - RP - 0.1, s * 1.1, Z1 + 0.12), (0.35, 0.7, 0.24), "upper")
        for zz in (deck_at(gx2 + RP, 0.0) + 0.55, deck_at(gx2 + RP, 0.0) + 1.5):                     # a seam round its drum
            m.strip([Vector((gx2 + (RP + 0.006) * math.cos(math.radians(a)), (RP + 0.006) * math.sin(math.radians(a)), zz)) for a in range(-90, 91, 6)],
                    [Vector((math.cos(math.radians(a)), math.sin(math.radians(a)), 0)) for a in range(-90, 91, 6)], 0.01, "seam", 0.004)
    three_inch(gx2, ZP2, "B", False, part0="fore")
    yard.fire_points.append((gx2, 0.0, ZP2))

    # ---- the bridge: the 02 pilothouse on the deckhouse's roof (a row of square windows across its front), the open
    # bridge over it behind a wraparound windscreen, its wings with a 20 mm tub at each end, the chart and sound hut
    # aft on it; abaft it a platform at the same height with her two searchlights ---------------------------------
    Z2 = 8.1                                                 # (the pilothouse's roof and the open bridge's deck)
    PF, PA, PH_ = F(0.30), F(0.36), 3.0
    plan_ = dhouse(PF, PA, PH_, Z2, foot=lambda px, py: Z1 - 0.02, r=0.55, steps=3, part="fore", every=0.9, rows_=(0.0, 0.14, 0.4, 0.7, 1.0))
    house_plating(plan_, Z1 + 0.05, Z2 - 0.05, belts=(Z2 - 1.45,), every=1.5)
    if fine:
        # the windows: nine square ones across the front, two down each side forward
        for k in range(9):
            wy = (k - 4) * 0.6
            c_ = Vector((PF + 0.025, wy, Z2 - 0.85))
            m.box(c_, (0.06, 0.46, 0.5), "glass")
            for dz_ in (0.28, -0.28):
                m.box(c_ + Z * dz_ + X * 0.01, (0.07, 0.56, 0.06), "upper")
            for s_ in (-1, 1):
                m.box(c_ + Y * s_ * 0.26 + X * 0.01, (0.07, 0.06, 0.62), "upper")
            m.box(c_ + Z * 0.38 + X * 0.08, (0.2, 0.56, 0.03), "upper")                              # its little eyebrow
        for hand in (PORT, STBD):
            for sx in (PF - 1.1, PF - 1.9):
                c_ = Vector((sx, hand * (PH_ + 0.025), Z2 - 0.85))
                m.box(c_, (0.46, 0.06, 0.5), "glass")
                for dz_ in (0.28, -0.28):
                    m.box(c_ + Z * dz_, (0.56, 0.07, 0.06), "upper")
                for s_ in (-1, 1):
                    m.box(c_ + X * s_ * 0.26, (0.06, 0.07, 0.62), "upper")
            door(PA + 0.9, hand * PH_, Z1, hand)
    # the open bridge's deck over the pilothouse: wider (7 m), carried forward a little, its wings out to 9.5 m
    OF, OA, OH = PF + 0.45, PA - 0.25, 3.5
    WX0, WX1, WH = F(0.352), F(0.328), 4.75
    m.use("fore")
    obr = Model.round_rect(OF, OA, -OH, OH, 1.6, 8 if fine else 1)
    m.prism(obr, Z2 - 0.18, Z2 + 0.01, "upper", top_paint="deck")
    for hand in (PORT, STBD):
        m.prism(Model.round_rect(WX1, WX0, hand * (OH - 0.3), hand * WH, 0.5, 4 if fine else 1), Z2 - 0.18, Z2 + 0.01, "upper", top_paint="deck")
        if fine:                                             # brackets under the wing and the overhang
            for x_ in (WX0 + 0.3, WX1 - 0.3):
                m.rod((x_, hand * PH_, Z2 - 1.3), (x_, hand * (WH - 0.4), Z2 - 0.19), 0.05, "upper", sides=6)
            for x_ in (OF - 0.3,):
                m.rod((x_ - 0.3, hand * 2.0, Z2 - 0.9), (x_, hand * 2.0, Z2 - 0.19), 0.05, "upper", sides=6)
    tub_wing = (F(0.34), WH - 0.85)
    if fine:
        # the windscreen: a 1.2 m plate round its front and sides to the wings, a glass deflector on its top edge
        arc = [(OF - 1.6 + 1.58 * math.cos(math.radians(a)), (OH - 1.6 + 1.58 * math.sin(math.radians(a)))) for a in range(90, -1, -10)]
        line = [(WX0 + 0.05, OH - 0.02)] + [q for q in arc] + [(q[0], -q[1]) for q in reversed(arc)] + [(WX0 + 0.05, -(OH - 0.02))]
        S.bulwark(m, line, Z2, Z2 + 1.2, 0.05, "upper", lip=0.07)
        S.bulwark(m, [q for q in line[1:-1]], Z2 + 1.2, Z2 + 1.4, 0.02, "glass")
        for hand in (PORT, STBD):                            # the wings' own screens, and rails abaft
            wl = [(WX0 + 0.05, hand * (OH - 0.02)), (WX0 + 0.05, hand * (WH - 0.25)), (tub_wing[0] + 0.3, hand * (WH - 0.25))]
            S.bulwark(m, wl, Z2, Z2 + 1.2, 0.05, "upper")
            S.railing(m, [(WX1 - 0.2, hand * (WH - 0.25), Z2), (WX1 - 0.2, hand * (OH - 0.2), Z2), (OA + 0.2, hand * (OH - 0.2), Z2)], high=1.0, every=1.3)
            # a pelorus on each wing, a voice pipe, and the signal lamp on the screen's corner
            m.lathe((WX0 - 0.6, hand * (OH + 0.3), Z2), Z, [(0.0, 0.14), (1.0, 0.09), (1.05, 0.18), (1.15, 0.18)], "steel", 12)
            m.lathe((WX0 + 0.05, hand * (OH + 0.6), Z2 + 1.22), Z, [(0.0, 0.05), (0.18, 0.05)], "steel", 6)
            m.lathe((WX0 + 0.05, hand * (OH + 0.6), Z2 + 1.42), X, [(-0.16, 0.13), (0.14, 0.15), (0.18, 0.11)], "steel", 12)
        # the binnacle and the gyro repeaters, the voice pipes, the target bearing sight
        # (dull, dark, weathered brass: polished, the binnacle was the brightest warm spot on her from the battle camera)
        m.lathe((OF - 1.5, 0, Z2), Z, [(0.0, 0.25), (0.9, 0.18), (0.95, 0.27), (1.15, 0.27), (1.3, 0.12)], "brass_dull", 14)
        for s in (-1.6, 1.6):
            m.lathe((OF - 1.2, s, Z2), Z, [(0.0, 0.14), (1.0, 0.1), (1.05, 0.18), (1.12, 0.18)], "steel", 12)
        for s in (-0.45, -0.15, 0.15, 0.45):
            m.rod((OF - 0.55, s, Z2), (OF - 0.55, s, Z2 + 1.0), 0.045, "brass_dull", sides=6)
            m.lathe((OF - 0.55, s, Z2 + 1.0), -X, [(0.0, 0.045), (0.1, 0.09)], "brass_dull", 8, caps=(False, False))
    # the chart and sound hut aft on the open bridge: a drip moulding round its roof, a cable trunk and a vent on top,
    # a belt of plating round it, a scuttle and a loudspeaker on its front (plain, it read as a toy box)
    HF_, HA_ = OA + 2.2, OA + 0.15
    plan_ = dhouse(HF_, HA_, 1.25, Z2 + 2.0, foot=lambda px, py: Z2, r=0.25, steps=2, part="fore", every=0.8, rows_=(0.0, 0.2, 0.6, 0.97, 1.0))
    if fine:
        house_plating(plan_, Z2 + 0.05, Z2 + 1.9, belts=(Z2 + 0.95,), every=1.0)
        m.prism(Model.round_rect(HA_ - 0.04, HF_ + 0.04, -1.29, 1.29, 0.29, 3), Z2 + 1.9, Z2 + 1.97, "upper")          # the drip moulding
        door(HA_, -0.35, Z2, -1, wall_x=True)
        for hand in (PORT, STBD):
            wall_scuttle(m, (OA + 1.5, hand * 1.25, Z2 + 1.45), (0, hand, 0), "upper", r=0.13)
        wall_scuttle(m, (HF_, 0.55, Z2 + 1.45), (1, 0, 0), "upper", r=0.13)
        m.box((HF_ + 0.06, -0.55, Z2 + 0.45), (0.08, 0.5, 0.35), "upper")                           # a louvred vent low on its front
        for k in range(4):
            m.box((HF_ + 0.105, -0.55, Z2 + 0.33 + k * 0.08), (0.02, 0.44, 0.025), "seam")
        m.rod((HF_ + 0.02, -0.75, Z2 + 1.55), (HF_ + 0.22, -0.75, Z2 + 1.55), 0.02, "steel", sides=6)          # the loudspeaker on its bracket
        m.lathe((HF_ + 0.2, -0.75, Z2 + 1.55), X, [(0.0, 0.05), (0.06, 0.07), (0.22, 0.15), (0.24, 0.15)], "upper", 16, caps=(True, False))
        m.disc((HF_ + 0.38, -0.75, Z2 + 1.55), X, 0.12, "black", 16)
        m.box(((HF_ + HA_) * 0.5 + 0.2, 0.3, Z2 + 2.06), (1.5, 0.22, 0.12), "upper")                    # a cable trunk along its roof
        mushroom(yard, HA_ + 0.45, -0.6, Z2 + 1.99, r=0.18, high=0.45)
        m.rod((OA + 1.2, 0.6, Z2 + 2.12), (OA + 1.2, 0.6, Z2 + 3.4), 0.025, "steel", sides=6)        # a whip aerial on its roof
        m.lathe((OA + 1.2, 0.6, Z2 + 1.99), Z, [(0.0, 0.07), (0.13, 0.06), (0.15, 0.03)], "black", 10)
    # the after bridge platform with the two searchlights, on four pillars from the deckhouse's roof
    AF, AA = PA - 0.05, F(0.383)
    m.use("fore")
    m.prism(Model.round_rect(AF, AA, -2.2, 2.2, 0.6, 4 if fine else 1), Z2 - 0.16, Z2 + 0.01, "upper", top_paint="deck")
    for px_, py_ in ((AA + 0.4, 1.8), (AA + 0.4, -1.8)):
        m.rod((px_, py_, Z1 - 0.02), (px_, py_, Z2 - 0.15), 0.08, "upper", sides=12 if fine else 4)
        feet.append((px_, py_, 0.12, 0.2))
    def searchlight(x, y, z, r, facing):
        """A 24-inch searchlight seen close: a pedestal, the trunnion yoke, the drum with its rolled front lip and its
        glass, the vent stack on its back, all round (the shipyard's own is a five- and ten-sided solid)."""
        if not fine:
            yard.searchlight(x, y, z, r, facing)
            return
        mm = yard.on(x)
        f = Vector(facing).normalized()
        sd = f.cross(Z).normalized()
        mm.lathe((x, y, z), Z, [(0.0, 0.2), (0.05, 0.2), (0.08, 0.15), (0.42, 0.12), (0.48, 0.15), (0.52, 0.15)], "upper", 16)
        c = Vector((x, y, z + 0.52 + r * 1.05))
        for s_ in (-1, 1):                                   # the yoke's arms and its trunnions
            a0 = Vector((x, y, z + 0.5)) + sd * s_ * (r + 0.07)
            mm.rod(a0, c + sd * s_ * (r + 0.07), 0.035, "upper", sides=8)
            mm.lathe(c + sd * s_ * (r - 0.02), sd * s_, [(0.0, 0.06), (0.11, 0.06), (0.13, 0.04)], "upper", 12)
        mm.rod(Vector((x, y, z + 0.5)) - sd * (r + 0.07), Vector((x, y, z + 0.5)) + sd * (r + 0.07), 0.04, "upper", sides=8)
        b = c - f * r * 0.78
        mm.lathe(b, f, [(0.0, 0.0), (0.0, r * 0.45), (r * 0.12, r * 0.78), (r * 0.32, r), (r * 1.25, r), (r * 1.29, r * 1.08), (r * 1.38, r * 1.08),
                        (r * 1.41, r * 0.97)], "upper", 32, caps=(False, False))
        mm.disc(b + f * (r * 1.36), f, r * 0.97, "glass", 32)
        for t_ in (0.5, 0.8):                                # bands round the drum
            mm.lathe(b + f * (r * t_), f, [(0.0, r + 0.012), (0.05, r + 0.012)], "upper", 32, caps=(False, False))
        top = c - f * r * 0.2 + Z * r * 0.92
        mm.lathe(top, Z, [(0.0, r * 0.32), (r * 0.3, r * 0.3), (r * 0.34, r * 0.42), (r * 0.44, r * 0.42), (r * 0.48, 0.0)], "upper", 16)
        mm.lathe(c - f * r * 0.9, -f, [(0.0, 0.05), (0.18, 0.05), (0.2, 0.07), (0.24, 0.07)], "steel", 10)        # its training handle
    for hand in (PORT, STBD):
        searchlight(AA + 1.1, hand * 1.35, Z2, 0.32, (1, hand * 0.25, 0.05))
        if fine:
            S.railing(m, [(AF - 0.1, hand * 2.1, Z2), (AA + 0.15, hand * 2.1, Z2), (AA + 0.15, hand * 0.6, Z2)], high=1.0, every=1.2)
            inclined_ladder(m, (AA - 1.6, hand * 1.4, Z1), (AA + 0.05, hand * 1.4, Z2), wide=0.55)
    yard.fire_points.append(((PF + PA) * 0.5, 0.0, Z2))
    # the 20 mm guns forward of the bridge on the 01 roof, and on the bridge's wings
    for hand in (PORT, STBD):
        tub20(F(0.289), hand * 2.75, Z1, -hand * 35.0)               # (their walls 0.12 m clear of the pilothouse's front)
        tub20(tub_wing[0], hand * tub_wing[1], Z2, -hand * 80.0)

    # ---- the mast: a pole with light tripod legs stepped abaft the pilothouse; the platform with the SL radome on
    # its fore side, the yard, the gaff for the ensign, the SA air-search aerial at the truck -----------------------
    mx = F(0.37)
    ZT = 21.0                                                # (its truck, over the waterline)
    m.use("fore")
    m.lathe((mx, 0, Z1 - 0.05), Z, [(0.0, 0.24), (2.5, 0.22), (9.0, 0.17), (ZT - Z1 - 1.2, 0.09)], "mast", 16 if fine else 6)
    lz = 14.4
    for hand in (PORT, STBD):                                # the tripod's legs, raked aft to the platform's corners
        m.rod((AA + 0.55, hand * 1.75, Z2 + 0.01), (mx - 0.05, hand * 0.12, lz), 0.11, "mast", rb=0.08, sides=10 if fine else 4)
    if fine:
        m.lathe((mx, 0, Z2 + 0.02), Z, [(0.0, 0.34), (0.2, 0.26), (0.26, 0.23)], "mast", 16)                  # its collar at the platform
        for z_ in (lz - 0.1,):
            m.lathe((mx, 0, z_), Z, [(0.0, 0.2), (0.25, 0.2)], "mast", 12)
    # the radar platform and the SL radome on it
    rz = 14.8
    rx_ = mx + 0.95
    m.prism(Model.round_rect(rx_ + 0.95, mx - 0.35, -0.95, 0.95, 0.9, 6 if fine else 1), rz - 0.12, rz, "mast", top_paint="deck")
    if fine:
        S.railing(m, [(mx - 0.3, 0.9, rz), (rx_ + 0.2, 0.9, rz)] + [(rx_ + 0.05 + 0.85 * math.cos(math.radians(a)), 0.85 * math.sin(math.radians(a)), rz) for a in range(90, -91, -30)]
                  + [(mx - 0.3, -0.9, rz)], high=0.95, every=0.8, paint="mast")
        for s in (-1, 1):
            m.rod((mx, s * 0.12, rz - 1.4), (rx_ + 0.4, s * 0.5, rz - 0.13), 0.04, "mast", sides=6)
        S.ladder(m, (mx - 0.2, 0, Z2 + 0.3), rz, (-1, 0, 0), wide=0.36, off=0.12, paint="mast")
    rn = m.part("radar.1", "fore", (rx_, 0, rz), kind="fixed", note="the SL surface-search radar's radome on the mast's platform: a cylinder with a domed top (the aerial turned inside it)")
    m.use(rn)
    m.lathe((rx_, 0, rz), Z, [(0.0, 0.66), (0.06, 0.66), (0.08, 0.6), (1.4, 0.6), (1.48, 0.57), (1.62, 0.46), (1.74, 0.28), (1.8, 0.0)], "mast", 32 if fine else 10,
            caps=(True, False))
    if fine:
        for z_ in (0.45, 0.95):
            m.lathe((rx_, 0, rz + z_), Z, [(0.0, 0.605), (0.03, 0.605)], "mast", 32, caps=(False, False))
    m.use("fore")
    # the yard, its lamps and halyards; the gaff
    yz = 3.3 + 13.0
    m.rod((mx - 0.12, 2.5, yz), (mx - 0.12, -2.5, yz), 0.06, "mast", rb=0.06, sides=6)
    if fine:
        m.box((mx - 0.1, 0, yz), (0.22, 0.42, 0.3), "mast")
        for s in (-1, 1):
            m.rod((mx - 0.12, s * 2.5, yz - 0.03), (mx - 0.12, s * 2.5, yz + 0.35), 0.02, "mast", sides=4)
            m.lathe((mx - 0.12, s * 2.5, yz + 0.35), Z, [(0.0, 0.06), (0.12, 0.07), (0.16, 0.03)], "steel", 8)
            for k_ in range(2):
                yy = s * (1.1 + 0.8 * k_)
                m.box((mx - 0.12, yy, yz - 0.12), (0.06, 0.05, 0.1), "steel")
                yard.wire((mx - 0.12, yy, yz - 0.16), (mx - 1.6, s * 2.0, Z2 + 1.1), 0.01)
    gz = 3.3 + 10.0
    gaff_end = Vector((mx - 2.6, 0, gz + 1.1))
    m.rod((mx - 0.15, 0, gz), gaff_end, 0.05, "mast", rb=0.035, sides=6)
    if fine:
        m.rod((mx - 0.15, 0, gz + 1.6), gaff_end, 0.012, "rope", sides=3)
    m.socket("ensign", gaff_end + Vector((-0.05, 0, -0.1)), (-1, 0, 0), "fore", "the national ensign flies from the gaff at sea (the staff at her stern in harbour)")
    # the SA air-search aerial at the truck: a mattress of dipoles 1.8 m by 1.2 on its pedestal; it turns (`radar.2`)
    sa_z = ZT - 1.0
    m.lathe((mx, 0, ZT - 1.25), Z, [(0.0, 0.11), (0.3, 0.1)], "mast", 10 if fine else 4)
    # (the pole topmast through the aerial's axis, with its truck: before the SA came, in 1944, it stood alone over the
    #  yard, and the commission pennant flies from it in every month)
    m.rod((mx, 0, ZT - 0.97), (mx, 0, ZT + 0.42), 0.035, "mast", rb=0.026, sides=8 if fine else 4)
    if fine:
        m.lathe((mx, 0, ZT + 0.4), Z, [(0.0, 0.05), (0.06, 0.05), (0.09, 0.0)], "mast", 10)
    rd = m.part("radar.2", "fore", (mx, 0, sa_z), axis=(0, 0, -1), kind="spin", note="the SA air-search aerial at the masthead: turns while she is at sea")
    m.use(rd)
    m.lathe((mx, 0, sa_z - 0.05), Z, [(0.0, 0.12), (0.2, 0.1), (0.26, 0.06)], "mast", 10 if fine else 4)
    fx_ = mx + 0.25
    if fine:
        for zz in (sa_z + 0.1, sa_z + 0.7, sa_z + 1.3):                                             # its frame: three bars across
            m.rod((fx_, 0.9, zz), (fx_, -0.9, zz), 0.025, "mast", sides=4)
        for s in (-0.9, -0.3, 0.3, 0.9):
            m.rod((fx_, s, sa_z + 0.1), (fx_, s, sa_z + 1.3), 0.02, "mast", sides=4)
        m.rod((mx, 0, sa_z + 0.2), (fx_, 0, sa_z + 0.7), 0.04, "mast", sides=6)
        for zz in (sa_z + 0.4, sa_z + 1.0):                                                          # the dipoles, before the frame
            for s in (-0.6, 0.0, 0.6):
                m.rod((fx_ + 0.12, s - 0.24, zz), (fx_ + 0.12, s + 0.24, zz), 0.014, "steel", sides=4)
                m.rod((fx_, s, zz), (fx_ + 0.12, s, zz), 0.012, "steel", sides=3)
        m.rod((fx_ - 0.35, 0.95, sa_z + 0.1), (fx_ - 0.35, -0.95, sa_z + 0.1), 0.015, "mast", sides=4)       # the reflector screen's wires
        for zz in (sa_z + 0.4, sa_z + 0.7, sa_z + 1.0, sa_z + 1.3):
            m.rod((fx_ - 0.35, 0.95, zz), (fx_ - 0.35, -0.95, zz), 0.008, "steel", sides=3)
        for s in (-0.95, 0.95):
            m.rod((fx_ - 0.35, s, sa_z + 0.1), (fx_ - 0.35, s, sa_z + 1.3), 0.012, "mast", sides=4)
            m.rod((fx_ - 0.35, s, sa_z + 0.7), (fx_, s * 0.95, sa_z + 0.7), 0.012, "mast", sides=3)
    else:
        m.box((fx_, 0, sa_z + 0.7), (0.1, 1.8, 1.2), "mast")
    m.socket("pennant", (mx, 0, ZT + 0.45), (-1, 0, 0), "fore", "the commission pennant flies from the truck")
    m.use("fore")
    # the radio aerials: a wire from each yardarm aft to a pipe post on the deckhouse's roof just forward of each after
    # 20 mm tub, braced to the tub's wall; a strain insulator (brown porcelain) at each end of each wire, a short
    # pendant to the yard and a shackle to the post's eye; from the after insulator's live end a downlead to a lead-in
    # trunk on the roof, its bowl insulator on top (the second review found both wires ending in the air over the
    # deckhouse, and `shipcheck loose` cannot see that, since their fore ends touch the yard)
    if fine:
        for s in (-1, 1):
            px_, py_ = F(0.62) + 0.12, s * 2.6
            mm = yard.on(px_)
            mm.lathe((px_, py_, Z1 - 0.02), Z, [(0.0, 0.1), (0.05, 0.1), (0.07, 0.045), (0.2, 0.04), (3.74, 0.03)], "upper", 10)
            mm.lathe((px_, py_, Z1 + 3.5), Z, [(0.0, 0.042), (0.06, 0.042)], "upper", 10)                   # its collar
            eye_ = Vector((px_ + 0.1, py_, Z1 + 3.56))
            mm.box((px_ + 0.06, py_, Z1 + 3.56), (0.1, 0.02, 0.08), "steel")                                 # the eye plate
            tcx_, tcy_ = F(0.63), s * 2.8                                                                    # (the tub beside it)
            n_ = Vector((px_ - tcx_, py_ - tcy_, 0.0)).normalized()
            wall_ = Vector((tcx_, tcy_, 0.0)) + n_ * 0.88
            for bz_ in (Z1 + 0.45, Z1 + 1.0):                                                                # the braces to the tub's wall
                mm.rod((px_, py_, bz_), (wall_.x, wall_.y, bz_), 0.018, "upper", sides=6)
                mm.lathe((px_, py_, bz_ - 0.04), Z, [(0.0, 0.05), (0.08, 0.05)], "upper", 10)
                mm.box((wall_.x + n_.x * 0.03, wall_.y + n_.y * 0.03, bz_), (0.05, 0.12, 0.1), "upper", yaw=math.degrees(math.atan2(n_.y, n_.x)))
            arm_ = Vector((mx - 0.15, s * 2.3, yz))                                                          # (on the yard)
            d_ = (arm_ - eye_).normalized()
            mm.rod(eye_ - d_ * 0.01, eye_ + d_ * 0.07, 0.012, "steel", sides=4)                              # the shackle
            S.insulator(mm, eye_ + d_ * (0.06 + 0.144), d_, k=0.8)
            live_ = eye_ + d_ * 0.33                                                                         # (its live end)
            d2_ = (live_ - arm_).normalized()
            m.use("fore")
            m.rod(arm_, arm_ + d2_ * 0.26, 0.012, "steel", sides=4)                                         # the pendant
            S.insulator(m, arm_ + d2_ * (0.25 + 0.144), d2_, k=0.8)
            yard.wire(arm_ + d2_ * 0.53, live_, 0.01, sag=0.25)
            # the downlead and the lead-in trunk
            tx_, ty_ = live_.x, s * 2.35
            mm = yard.on(tx_)
            eased_box(mm, Vector((tx_, ty_, Z1 + 0.19)), X, Z, (0.34, 0.34, 0.42), "upper", r=0.03, bevel=0.02)
            mm.box((tx_, ty_, Z1 + 0.415), (0.4, 0.4, 0.035), "upper")
            mm.lathe((tx_, ty_, Z1 + 0.43), Z, [(0.0, 0.09), (0.04, 0.11), (0.09, 0.1), (0.13, 0.065), (0.17, 0.035), (0.2, 0.025)], "insulator", 12)
            mm.rod((tx_, ty_, Z1 + 0.6), (tx_, ty_, Z1 + 0.68), 0.014, "steel", sides=6)                   # its terminal
            yard.wire((tx_, ty_, Z1 + 0.66), live_, 0.008)
        m.use("fore")

    # ---- the funnel: single, oval and upright, 4.6 m by 2.5, from the deckhouse's roof to 10.1 m over the water;
    # its top falling a little aft, a thin black band round its top half metre with a rolled lip, its steam pipe up
    # its after face, a small casing at its foot; welded in three belts of plating with upright butts; sooted down from
    # its top in uneven tongues, further down its after side, a brown-black of its own (on Navy Blue plain soot
    # cannot be seen: the first review found it a plain clean can) ---------------------------------------------------
    fx = F(0.47)
    FL, FW = 4.6, 2.5
    ztop0 = 10.15                                            # (its top at the front; 0.25 m lower aft)
    m.use(yard.half(fx))
    nf_ = 36 if fine else 12

    def fpt(i, k=1.0):
        a_ = 2 * math.pi * i / nf_
        return fx + math.cos(a_) * FL * 0.5 * k, math.sin(a_) * FW * 0.5 * k

    def ftop(px):
        return ztop0 - 0.25 * (fx + FL * 0.5 - px) / FL
    base_z = Z1 + 0.45
    hs = (0.0, 0.1, 0.22, 0.36, 0.5, 0.62, 0.72, 0.8) if fine else (0.0, 0.5)
    frings = []
    for t in hs:                                             # (the band's foot and its top are rows of their own)
        frings.append([Vector((px, py, base_z + (ftop(px) - 0.5 - base_z) * t / 0.8)) for px, py in (fpt(i) for i in range(nf_))])
    frings.append([Vector((px, py, ftop(px) - 0.5)) for px, py in (fpt(i) for i in range(nf_))])
    frings.append([Vector((px, py, ftop(px) - 0.25)) for px, py in (fpt(i) for i in range(nf_))])
    frings.append([Vector((px, py, ftop(px))) for px, py in (fpt(i) for i in range(nf_))])
    first = len(m.verts)
    m.skin(frings, lambda mid, n_: "funnel_top" if mid.z > ftop(mid.x) - 0.52 else "upper", (False, False))
    rg_f = random.Random(611)
    tongue = [rg_f.uniform(-1.0, 1.0) for _ in range(nf_)]
    tongue = [0.5 * tongue[j] + 0.25 * (tongue[j - 1] + tongue[(j + 1) % nf_]) for j in range(nf_)]      # (each tongue two or three columns wide)
    for ri, ring in enumerate(frings):
        for j, q in enumerate(ring):
            aft_ = 0.5 - (q.x - fx) / FL
            reach = 1.25 + 1.9 * aft_ ** 1.5 + 0.75 * tongue[j] * (0.5 + aft_) + 0.3 * noise.noise(Vector((q.x * 1.1, q.y * 1.1, 4.2)))
            dz_ = ftop(q.x) - q.z
            v_ = min(1.0, max(0.0, 1.0 - dz_ / max(reach, 0.5))) ** 0.7
            m.vsoot[first + ri * nf_ + j] = 0.9 * v_
            pre_wear[_key(q)] = 0.5 * v_
    lip = [[Vector((px, py, ftop(px) + dz)) for px, py in (fpt(i, k) for i in range(nf_))] for k, dz in ((1.04, 0.0), (1.04, 0.06), (0.98, 0.08))]
    m.skin([frings[-1]] + lip, "funnel_top", (False, False))
    mouth = [Vector((px, py, ftop(px) + 0.08)) for px, py in (fpt(i, 0.92) for i in range(nf_))]
    m.add(lip[-1] + mouth, [(k, (k + 1) % nf_, nf_ + (k + 1) % nf_, nf_ + k) for k in range(nf_)], "black", False, lambda q: Z)
    low = [Vector((px, py, ftop(px) - 1.5)) for px, py in (fpt(i, 0.92) for i in range(nf_))]
    m.skin([low, mouth], "black", (True, False), inside=True, cap_paint="black")
    # its casing at the foot: an oval coaming larger than the funnel, its top sloping in to it
    cas = [[Vector((px, py, z_)) for px, py in (fpt(i, k) for i in range(nf_))] for k, z_ in ((1.22, Z1 - 0.03), (1.22, base_z - 0.12), (1.0, base_z))]
    m.skin(cas, "upper", (False, False))
    blocks.append((fx - FL * 0.62, fx + FL * 0.62, -FW * 0.62, FW * 0.62))
    if fine:
        # its plating: three belts, each lap a band standing a little proud round it, and the plates' upright butts
        # between them, staggered belt by belt
        nrm_ = [Vector((math.cos(2 * math.pi * i / nf_) / FL, math.sin(2 * math.pi * i / nf_) / FW, 0.0)).normalized() for i in range(nf_)]

        def fz_at(px, t):
            return base_z + (ftop(px) - 0.5 - base_z) * t
        belts_t = (0.3, 0.62, 0.92)
        for t in belts_t:
            rings_b = [[Vector((px, py, fz_at(px, t) + dz)) for px, py in (fpt(i, k) for i in range(nf_))] for k, dz in ((1.0, -0.035), (1.007, -0.03), (1.007, 0.03), (1.0, 0.035))]
            m.skin(rings_b, "upper", (False, False))
        for bi, (t0, t1) in enumerate(zip((0.0,) + belts_t, belts_t + (1.08,))):
            for k in range(5):
                i = int(round((k + 0.5 * (bi % 2)) * nf_ / 5 + 2)) % nf_
                px, py = fpt(i, 1.004)
                z0, z1 = fz_at(px, t0) + 0.06, min(fz_at(px, t1) - 0.06, ftop(px) - 0.56)
                if z1 - z0 > 0.3:
                    m.strip([Vector((px, py, z0)), Vector((px, py, (z0 + z1) * 0.5)), Vector((px, py, z1))], [nrm_[i]] * 3, 0.01, "seam", 0.006)
        # its rolled lip: a round bead standing proud round its top edge
        bead = []
        for i in range(nf_ + 1):
            px, py = fpt(i % nf_, 1.035)
            o_ = Vector((math.cos(2 * math.pi * i / nf_) / FL, math.sin(2 * math.pi * i / nf_) / FW, 0.0)).normalized()
            c_ = Vector((px, py, ftop(px) + 0.035))
            bead.append([c_ + (o_ * math.cos(2 * math.pi * k / 8) + Z * math.sin(2 * math.pi * k / 8)) * 0.045 for k in range(8)])
        m.skin(bead, "funnel_top", (False, False))
        # the steam pipe up its after face, clipped to it, a dark lip at its head; the siren's pipe forward
        for side, off, r_, over in ((-1, 0.0, 0.13, 0.6), (1, 0.35, 0.06, -0.8)):
            px_ = fx + side * (FL * 0.5 + r_ + 0.08)
            b0 = Vector((px_, off, base_z - 0.1))
            b1 = Vector((px_, off, ftop(fx + side * FL * 0.5) + over))
            m.rod(b0, b1, r_, "upper", sides=10)
            m.lathe(b1 - Z * 0.02, Z, [(0.0, r_), (0.08, r_ * 1.45), (0.2, r_ * 1.45)], "black", 10)
            for share in (0.3, 0.6, 0.85):
                q = b0.lerp(b1, share)
                m.box(q - X * side * (r_ + 0.05), (r_ + 0.12, r_ * 2.3, 0.05), "upper")
            if side > 0:
                m.lathe(b1 + Z * 0.15, Z, [(0.0, 0.08), (0.22, 0.11), (0.26, 0.04)], "brass_dull", 8)
        # the stay from the mast comes down to a lug on its front face 0.93 m under its top (just under the top belt's
        # lap), a pin through the lug, a shackle and a turnbuckle (it had stopped 0.3 m short of the funnel in the air)
        lug_ = Vector((fx + FL * 0.5, 0.0, ztop0 - 0.93))
        m.box(lug_ + X * 0.05, (0.16, 0.035, 0.16), "upper")
        pin_ = lug_ + X * 0.09
        m.rod(pin_ - Y * 0.035, pin_ + Y * 0.035, 0.013, "steel", sides=6)
        top_ = Vector((mx - 0.1, 0.0, yz + 0.3))
        ds_ = (top_ - pin_).normalized()
        m.rod(pin_, pin_ + ds_ * 0.1, 0.012, "steel", sides=4)                                              # the shackle
        m.rod(pin_ + ds_ * 0.09, pin_ + ds_ * 0.4, 0.024, "steel", sides=6)                                 # the turnbuckle
        yard.wire(pin_ + ds_ * 0.38, top_, 0.016)
        m.use(yard.half(fx))
        for j in range(-3, 4):                               # the grating over its mouth
            span_ = FW * 0.86 * math.sqrt(max(0.05, 1.0 - (j * 0.27) ** 2))
            m.box((fx + j * FL * 0.13, 0, ftop(fx + j * FL * 0.13) + 0.06), (0.06, span_, 0.05), "steel")
        S.ladder(m, (fx + 0.9, FW * 0.5 - 0.02, base_z), ftop(fx + 0.9) - 0.1, (0.0, 1.0, 0.0), wide=0.36, off=0.12)
    m.socket("funnel.1", (fx, 0, ztop0 + 0.4), (-0.25, 0, 1), yard.half(fx), "the funnel's mouth: her smoke rises here, more when she works up speed")
    yard.soot_at.append((fx, 0, ztop0, FL))
    yard.fire_points.append((fx + 3.0, 0.0, Z1))
    for hand in (PORT, STBD):                                # the 20 mm guns abreast the funnel
        tub20(F(0.48), hand * 2.85, Z1, -hand * 95.0)
    for vx_, vy_, hh_, fac in ((F(0.445), 2.6, 1.9, 0.0), (F(0.505), 2.4, 1.6, 180.0)):
        for hand in (PORT, STBD):
            cowl_vent(yard, vx_, hand * vy_, Z1 - 0.02, hh_, 0.28, fac)
    for vx_ in (F(0.42), F(0.525)):
        mushroom(yard, vx_, 0.0, Z1 - 0.02, r=0.3, high=0.8)

    # ---- the motor whaleboat on her radial davits, starboard side, at the 01 deck's edge --------------------------
    bx = F(0.43)
    blong, bbeam, bdeep = 7.9, 2.2, 1.0
    by_ = STBD * (HH + 1.15)
    bz = Z1 + 0.35
    m.use(yard.half(bx))
    ts = (-0.5, -0.46, -0.38, -0.25, -0.1, 0.1, 0.25, 0.38, 0.46, 0.5) if fine else (-0.5, -0.2, 0.2, 0.5)
    brings = []
    for t in ts:
        w = bbeam * 0.5 * max(0.04, 1.0 - abs(t / 0.5) ** 2.3) ** 0.55
        sheer_ = 0.16 * (abs(t) / 0.5) ** 2
        brings.append([Vector((bx + t * blong, by_ + w * c_, bz + (bdeep + sheer_) * s_)) for c_, s_ in
                       ((1, 1.0), (0.97, 0.6), (0.82, 0.26), (0.45, 0.05), (0, 0.0), (-0.45, 0.05), (-0.82, 0.26), (-0.97, 0.6), (-1, 1.0))])
    m.skin(brings, "upper", (True, True), closed=False)
    m.skin([[r_[-1], r_[0]] for r_ in brings], "upper", (False, False), closed=False)            # (its inside, under the cover)
    cov = [[r_[0] + Z * 0.02, (r_[0] + r_[-1]) * 0.5 + Z * (0.04 + bbeam * 0.1), r_[-1] + Z * 0.02] for r_ in brings]
    k_end = 3 if fine else 2                                 # (her short decks at bow and stern, canvas-covered)
    m.sheet(cov[:k_end], "canvas", Z)
    m.sheet(cov[-k_end:], "canvas", Z)
    if fine:
        for r in (0, -1):                                    # her gunwales and rubbing strake
            m.strip([ring_[r] + Z * 0.02 for ring_ in brings], [Vector((0, (1 if r == 0 else -1), 0.3))] * len(brings), 0.035, "upper", 0.01)
        eh = Vector((bx + 0.3, by_, bz + bdeep - 0.05))                                              # her engine's house and its canopy
        eased_box(m, eh + Z * 0.35, X, Z, (2.2, 1.5, 0.75), "upper", r=0.12, bevel=0.06)
        eased_box(m, eh + Z * 0.76 - X * 0.2, X, Z, (1.5, 1.4, 0.08), "canvas", r=0.04, bevel=0.03)
        m.lathe(eh + Vector((-0.6, 0.3, 0.7)), Z, [(0.0, 0.07), (0.45, 0.06)], "black", 8)            # her exhaust
        for k in range(3):                                   # thwarts and the coxswain's seat
            m.box((bx - 2.6 + k * 0.7, by_, bz + bdeep * 0.6), (0.2, bbeam * 0.8, 0.05), "upper")
        m.rod((bx - blong * 0.5 + 0.1, by_, bz + 0.3), (bx - blong * 0.5 - 0.2, by_, bz - 0.2), 0.05, "upper", sides=6)    # her rudder's stock
    # the radial davits: a post at the roof's edge curving out over her, the falls down to her, a griping spar
    y_in = STBD * (HH - 0.35)
    R_ = abs(by_ - y_in)
    for dxs in (-0.5, 0.5):
        dx_ = bx + dxs * 5.4
        pts = [Vector((dx_, y_in, Z1 - 0.02)), Vector((dx_, y_in, bz + bdeep + 0.6))]
        for k in range(1, 7 if fine else 3):
            aa = math.radians(90.0 * k / (6 if fine else 2))
            pts.append(Vector((dx_, y_in + STBD * (R_ - R_ * math.cos(aa)), bz + bdeep + 0.6 + R_ * math.sin(aa) * 0.8)))
        for p_, q_ in zip(pts, pts[1:]):
            m.rod(p_, q_, 0.09, "upper", sides=10 if fine else 4)
        feet.append((dx_, y_in, 0.15, 0.2))
        if fine:
            m.lathe(pts[0], Z, [(0.0, 0.25), (0.06, 0.25), (0.1, 0.12)], "upper", 12)
            head = pts[-1]
            hook = Vector((dx_ + (0.35 if dxs < 0 else -0.35), by_, bz + bdeep + 0.15))
            m.rod(head - Z * 0.05, hook + Z * 0.1, 0.018, "rope", sides=3, caps=(False, False), smooth=False)
            m.box(hook + Z * 0.05, (0.1, 0.08, 0.14), "steel")
    if fine:
        m.rod((bx - 2.7, by_ + STBD * (bbeam * 0.5 + 0.08), bz + bdeep * 0.65), (bx + 2.7, by_ + STBD * (bbeam * 0.5 + 0.08), bz + bdeep * 0.65), 0.05, "upper", sides=6)
        for t in (-0.25, 0.25):
            m.rod((bx + t * blong, by_ - STBD * bbeam * 0.45, bz + bdeep + 0.05), (bx + t * blong, by_ + STBD * (bbeam * 0.5 + 0.08), bz + bdeep * 0.65), 0.012, "rope",
                  sides=3, caps=(False, False))
        for t in (-0.3, 0.3):                                # her chocks on the roof's edge, when she is griped in
            m.box((bx + t * blong, STBD * (HH - 0.2), Z1 + 0.15), (0.3, 0.4, 0.3), "upper")

    # ---- the torpedo tubes: one triple 21-inch mount on the centreline on the deckhouse's roof, trained fore and
    # aft with their muzzles forward; a small platform for the trainer at the breech end --------------------------
    tx = F(0.55)
    TLONG, TR = 7.2, 0.3
    m.use(yard.half(tx))
    m.lathe((tx, 0, Z1 - 0.02), Z, [(0.0, 1.35), (0.12, 1.35), (0.16, 1.2), (0.32, 1.15)], "upper", 32 if fine else 8)
    feet.append((tx, 0.0, 1.4, 0.3))
    tn = m.part("tubes.1", yard.half(tx), (tx, 0, Z1 + 0.3), axis=(0, 0, -1), limits=[-100, 100], kind="turn",
                note="the triple torpedo tubes: train out abeam to fire; plus turns them clockwise seen from above; rest bearing 0 (muzzles forward)")
    m.parts[m.part_at[tn]].rest = 0.0
    m.use(tn)
    zt_ = Z1 + 1.05
    m.lathe((tx, 0, Z1 + 0.3), Z, [(0.0, 1.12), (0.08, 1.12), (0.12, 0.6), (0.45, 0.5)], "upper", 32 if fine else 8)
    for s in (-1, 1):                                        # the saddles
        m.box((tx + s * 1.6, 0, Z1 + 0.62), (0.3, 2.2, 0.5), "upper")
    for k in range(3):
        y = (k - 1) * 0.68
        m.lathe((tx - TLONG * 0.5, y, zt_), X, [(0.0, 0.0), (0.0, TR + 0.03), (0.12, TR + 0.03), (0.16, TR), (TLONG - 0.12, TR), (TLONG - 0.08, TR + 0.025),
                                                 (TLONG, TR + 0.025)], "upper", 24 if fine else 6, caps=(False, False))
        m.disc((tx + TLONG * 0.5 + 0.005, y, zt_), X, TR + 0.02, "black", 20 if fine else 6)
        if fine:
            for bx_ in (-1.8, -0.4, 1.0, 2.4):                # its bands
                m.lathe((tx + bx_, y, zt_), X, [(0.0, TR + 0.02), (0.1, TR + 0.02)], "upper", 24, caps=(False, False))
            m.lathe((tx - TLONG * 0.5 - 0.02, y, zt_), -X, [(0.0, TR + 0.04), (0.05, TR + 0.04), (0.08, TR - 0.05), (0.1, 0.0)], "upper", 24)   # the breech door
            m.rod((tx - TLONG * 0.5 + 0.2, y, zt_ + TR), (tx - TLONG * 0.5 + 1.0, y, zt_ + TR), 0.08, "upper", sides=10)                 # the impulse chamber
        m.socket(f"torpedo.tubes.1.{k + 1}", (tx + TLONG * 0.5, y, zt_), (1, 0, 0), tn, "a torpedo leaves here and splashes in abeam")
    if fine:
        # the trainer's platform at the breech end: a grating, his seat, the training handwheel and sight
        tp = Vector((tx - TLONG * 0.5 - 0.6, 0.0, Z1 + 0.75))
        m.box(tp, (0.9, 1.8, 0.06), "upper")
        for s in (-1, 1):
            m.rod((tp.x - 0.4, s * 0.85, tp.z), (tp.x - 0.4, s * 0.85, tp.z + 0.95), 0.025, "upper", sides=6)
            m.rod((tp.x - 0.4, s * 0.85, tp.z + 0.95), (tp.x + 0.4, s * 0.85, tp.z + 0.95), 0.02, "upper", sides=6)
            m.rod((tp.x + 0.2, s * 0.6, Z1 + 0.42), (tp.x - 0.3, s * 0.6, tp.z - 0.03), 0.04, "upper", sides=6)
        m.box((tp.x - 0.15, 0.5, tp.z + 0.3), (0.35, 0.35, 0.08), "rubber")
        m.rod((tp.x - 0.15, 0.5, tp.z), (tp.x - 0.15, 0.5, tp.z + 0.28), 0.03, "steel", sides=6)
        m.lathe((tp.x + 0.25, 0.5, tp.z + 0.85), -X, [(0.0, 0.2), (0.02, 0.2)], "steel", 20)
        m.rod((tp.x + 0.45, 0.5, tp.z + 0.85), (tp.x + 0.25, 0.5, tp.z + 0.85), 0.02, "steel", sides=6)
        m.rod((tp.x + 0.3, -0.3, tp.z + 1.05), (tp.x + 0.3, -0.3, tp.z + 1.25), 0.025, "steel", sides=6)
        m.rod((tp.x + 0.1, -0.3, tp.z + 1.3), (tp.x + 0.6, -0.3, tp.z + 1.3), 0.035, "steel", sides=8)
    tubes = [tn]
    m.use(yard.half(tx))
    yard.fire_points.append((tx, 0.0, Z1))

    # ---- abaft the tubes: two 20 mm guns on the deckhouse's sides with their lockers, the Mk 51 director in its tub,
    # and the twin 40 mm in its tub on the raised after end of the deckhouse, firing over gun 3 ---------------------
    for hand in (PORT, STBD):
        tub20(F(0.63), hand * 2.8, Z1, -hand * 110.0)
        m.use("aft")
        locker(F(0.605), hand * 2.75, Z1 - 0.02, hand, long=0.9, high=0.75, deep=0.55)
    dxr = F(0.665)
    m.use("aft")
    m.tub((dxr, 0, Z1), 0.8, 1.1, "upper", wall=0.05, sides=28 if fine else 8, floor="deck")
    if fine:
        hoop(m, (dxr, 0, Z1 + 1.1), Z, 0.78, 0.03, "upper", sides=28)
    dn = m.part("director.1", "aft", (dxr, 0, Z1), axis=(0, 0, -1), kind="turn", note="the Mk 51 director for the 40 mm: turns with the guns it serves; rest bearing 180")
    m.parts[m.part_at[dn]].rest = 180.0
    m.use(dn)
    m.lathe((dxr, 0, Z1), Z, [(0.0, 0.22), (0.08, 0.16), (0.95, 0.12), (1.0, 0.18)], "upper", 14 if fine else 6)
    m.box((dxr, 0, Z1 + 1.15), (0.36, 0.42, 0.3), "upper", yaw=180.0)
    if fine:
        m.disc((dxr - 0.19, 0, Z1 + 1.2), -X, 0.08, "lens", 10)
        for s in (-1, 1):
            m.rod((dxr + 0.1, s * 0.21, Z1 + 1.15), (dxr + 0.35, s * 0.45, Z1 + 1.1), 0.02, "steel", sides=6)
            m.lathe((dxr + 0.35, s * 0.45, Z1 + 1.1), Y * s, [(0.0, 0.03), (0.12, 0.03)], "rubber", 8)
    m.use("aft")
    gx40 = F(0.70)
    RT = 1.9
    m.tub((gx40, 0, Z1), RT, 1.1, "upper", wall=0.05, sides=48 if fine else 10, floor="deck")
    if fine:
        hoop(m, (gx40, 0, Z1 + 1.1), Z, RT - 0.02, 0.035, "upper", sides=48)
        for k in range(10):
            a_ = 2 * math.pi * (k + 0.5) / 10
            m.box((gx40 + math.cos(a_) * (RT - 0.08), math.sin(a_) * (RT - 0.08), Z1 + 0.55), (0.05, 0.1, 1.0), "upper", yaw=math.degrees(a_))
        for k in range(4):                                   # clip racks round the inside of its wall
            a_ = math.radians(60.0 + k * 80.0)
            c_ = Vector((gx40 + math.cos(a_) * (RT - 0.3), math.sin(a_) * (RT - 0.3), Z1 + 0.6))
            m.box(c_, (0.25, 0.6, 0.7), "upper", yaw=math.degrees(a_) + 90.0)
    rot40 = Matrix.Rotation(math.radians(180.0), 3, "Z")
    o40 = Vector((gx40, 0.0, Z1))

    def W40(p):
        return o40 + rot40 @ Vector(p)
    lx4, ly4 = rot40 @ X, rot40 @ Y
    m.lathe(o40, Z, [(0.0, 0.75), (0.1, 0.75), (0.15, 0.62), (0.45, 0.6), (0.5, 0.7), (0.58, 0.7)], "upper", 32 if fine else 8)
    if fine:
        eased_box(m, W40((0.0, 0.0, 0.85)), lx4, Z, (1.3, 1.25, 0.5), "upper", r=0.06, bevel=0.04)          # the carriage
        for s in (-1, 1):
            eased_box(m, W40((0.15, s * 0.58, 1.25)), lx4, Z, (0.9, 0.08, 0.55), "upper", r=0.02, bevel=0.015)
            m.box(W40((-0.45, s * 0.95, 0.75)), (0.45, 0.4, 0.05), "upper", yaw=180.0)                          # the layers' seats
            m.rod(W40((-0.45, s * 0.95, 0.45)), W40((-0.45, s * 0.95, 0.72)), 0.04, "upper", sides=6)
            m.box(W40((-0.65, s * 0.95, 1.0)), (0.06, 0.35, 0.45), "rubber", yaw=180.0)
            wh = W40((-0.15, s * 0.95, 1.2))
            m.rod(wh - ly4 * s * 0.25, wh, 0.018, "steel", sides=6)
            m.lathe(wh, ly4 * s, [(0.0, 0.17), (0.02, 0.17)], "steel", 20)
            m.rod(W40((0.1, s * 0.85, 1.45)), W40((0.35, s * 0.85, 1.6)), 0.03, "steel", sides=8)            # the ring sights' posts
            hoop(m, W40((0.4, s * 0.85, 1.65)), lx4, 0.12, 0.008, "steel", sides=12)
    e40 = math.radians(12.0)
    ax40 = (lx4 * math.cos(e40) + Z * math.sin(e40)).normalized()
    for s in (-1, 1):                                        # the two guns: slide, loader with its clip, barrel with its spring, flash hider
        g0 = W40((0.15, s * 0.3, 1.32))
        if fine:
            eased_box(m, g0, ax40, Z, (1.2, 0.3, 0.36), "upper", r=0.04, bevel=0.03)
            eased_box(m, g0 - ax40 * 0.15 + Z * 0.28, ax40, Z, (0.45, 0.2, 0.25), "steel", r=0.02, bevel=0.02)
            for k in range(4):                               # a clip of four rounds standing in the loader
                m.rod(g0 - ax40 * (0.28 - k * 0.09) + Z * 0.38, g0 - ax40 * (0.28 - k * 0.09) + Z * 0.72, 0.025, "brass", sides=6)
            m.rod(g0 + ax40 * 0.55, g0 + ax40 * 1.25, 0.075, "steel", sides=12)                          # the recoil spring's case
        else:
            m.box(g0, (1.2, 0.3, 0.36), "upper", yaw=180.0)
        m.lathe(g0 + ax40 * 0.55, ax40, [(0.0, 0.05), (2.2, 0.042), (2.22, 0.06), (2.5, 0.07), (2.52, 0.05)], "gun", 16 if fine else 5, caps=(False, True))
        if fine:
            m.disc(g0 + ax40 * 3.07, ax40, 0.03, "black", 8)
    m.socket(f"aa.{sum(1 for sk in m.sockets if sk['name'].startswith('aa.')) + 1}", W40((0.15, 0.0, 1.32)) + ax40 * 3.07, ax40, "aft",
             "the twin 40 mm guns' muzzles: tracer starts here")
    yard.fire_points.append((gx40, 0.0, Z1))
    blocks.append((gx40 - RT, gx40 + RT, -RT, RT))

    # ---- gun 3, on the main deck aft, its shield facing astern; its lockers ----------------------------------------
    gx3 = F(0.77)
    three_inch(gx3, deck_at(gx3, 0.0) - 0.02, "Y", True)
    blocks.append((gx3 - 1.0, gx3 + 1.0, -1.0, 1.0))
    for hand in (PORT, STBD):
        lx_ = gx3 + 1.0
        m.use("aft")
        locker(lx_, hand * 3.3, deck_at(lx_, 3.3) - 0.02, hand, long=1.1, high=0.85, deep=0.6)
    yard.fire_points.append((gx3, 0.0, deck(gx3)))

    # ---- the K-guns: four Mk 6 projectors each side at the deck's edge, 2.3 m apart, each a squat barrel angled out
    # 45 degrees with a charge on its arbor, a loading davit, and a ready rack of three charges inboard ----------------
    KX = [F(0.795), F(0.82), F(0.845), F(0.87)]

    def kgun(kx, hand, socket):
        mm = yard.on(kx)
        y = hand * (half_near(kx) - 0.78)
        zd = deck_at(kx, y) - 0.02
        mm.box((kx, y, zd + 0.04), (0.8, 0.8, 0.08), "steel")
        mm.lathe((kx, y, zd + 0.08), Z, [(0.0, 0.3), (0.06, 0.3), (0.1, 0.22), (0.32, 0.2)], "upper", 16 if fine else 5)
        d = Vector((0.0, hand * math.sin(math.radians(45.0)), math.cos(math.radians(45.0))))
        foot = Vector((kx, y, zd + 0.42))
        mm.lathe(foot - d * 0.16, d, [(0.0, 0.0), (0.0, 0.2), (0.05, 0.24), (0.12, 0.24), (0.16, 0.2), (0.78, 0.18), (0.82, 0.21), (0.9, 0.21)], "steel", 16 if fine else 6,
                 caps=(False, False))
        mm.disc(foot + d * 0.74, d, 0.16, "black", 12 if fine else 5)
        mm.box(foot, (0.3, 0.5, 0.36), "upper")
        tip = foot + d * 0.74
        mm.rod(tip - d * 0.3, tip + d * 0.3, 0.07, "steel", sides=8 if fine else 4)                  # the arbor
        if fine:
            mm.box(tip + d * 0.33, (0.55, 0.12, 0.06), "steel", roll=-hand * 45.0)                   # its cradle
        charge(mm, tip + d * 0.6, X, sides=14 if fine else 6)
        if fine:
            post = Vector((kx - 0.85, y - hand * 0.25, zd))
            mm.rod(post, post + Z * 1.8, 0.05, "upper", sides=8)
            arm_tip = Vector((kx - 0.1, y + hand * 0.15, zd + 1.85))
            mm.rod(post + Z * 1.68, arm_tip, 0.035, "upper", sides=6)
            mm.rod(post + Z * 0.95, (post + Z * 1.68).lerp(arm_tip, 0.5), 0.025, "upper", sides=5)
            mm.rod(arm_tip, arm_tip - Z * 0.5, 0.012, "rope", sides=3, caps=(False, False))
            mm.box(arm_tip - Z * 0.55, (0.08, 0.05, 0.12), "steel")
            # the ready rack inboard: a sloping tray with three charges and their arbors
            ry = y - hand * 1.15
            rz_ = deck_at(kx, ry) - 0.02
            for s in (-1, 1):
                mm.box((kx + s * 0.42, ry, rz_ + 0.45), (0.06, 0.5, 0.9), "upper")
            mm.box((kx, ry, rz_ + 0.1), (0.9, 0.5, 0.05), "upper")
            mm.box((kx, ry, rz_ + 0.58), (0.9, 0.5, 0.05), "upper")
            for dz2 in (0.36, 0.84, 1.32):
                charge(mm, (kx, ry, rz_ + dz2), X, sides=12)
            mm.box((kx, ry, rz_ + 1.06), (0.9, 0.5, 0.05), "upper")
        feet.append((kx, y, 0.5, 0.3))
        mm.socket(socket, tip + d * 0.6, (0, hand, 0.7), yard.half(kx), "a K-gun throws a depth charge out abeam")
    for hand in (PORT, STBD):
        for k, kx in enumerate(reversed(KX)):
            kgun(kx, hand, "depth.thrower." + ("port" if hand == PORT else "starboard") + ("" if k == 0 else f".{k + 1}"))

    # ---- the fantail: two 20 mm tubs, the two depth-charge tracks over the transom, smoke generators at her corners,
    # the Foxer reel on her centreline (from late 1943), bitts, a hatch ------------------------------------------------
    for hand in (PORT, STBD):
        fz_ = deck_at(F(0.9), 3.0) - 0.02
        tub20(F(0.9), hand * 3.0, fz_, -hand * 140.0)
    TRX0, TRX1 = F(0.905), XT - 0.7                          # (the tracks: forward end, after end overhanging the transom)
    for k, hand in enumerate((PORT, STBD)):
        m.use("aft")
        y = hand * 1.2
        A = Vector((TRX0, y, deck_at(TRX0, 1.2) + 1.05))
        B = Vector((TRX1, y, deck_at(XT + 0.3, 1.2) + 0.42))
        run = B - A
        dirn = run.normalized()
        up = run.cross(Y).normalized()
        if up.z < 0:
            up = -up
        hw = 0.36
        for s in (-1, 1):                                    # its side rails (angle iron), the cross ties, the legs
            plate(m, [A + Y * s * hw, B + Y * s * hw, B + Y * s * hw + up * 0.3, A + Y * s * hw + up * 0.3], 0.03, "upper")
            m.rod(A + Y * s * hw + up * 0.3, B + Y * s * hw + up * 0.3, 0.025, "upper", sides=6)
        legs = 5 if fine else 2
        for i in range(legs + 1):
            p = A.lerp(B, i / legs)
            if p.x < XT + 0.15:
                continue
            zd = deck_at(p.x, 1.2) - 0.02
            for s in (-1, 1):
                m.rod(Vector((p.x, y + s * (hw - 0.03), zd)), p + Y * s * (hw - 0.03), 0.04, "upper", sides=6)
            m.rod(p + Y * hw, p - Y * hw, 0.03, "upper", sides=6)
            feet.append((p.x, y, 0.45, 0.2))
        if fine:
            for i in range(int(run.length / 0.6)):           # the rollers the charges roll on
                q = A + dirn * (0.3 + i * 0.6) + up * 0.04
                m.rod(q + Y * (hw - 0.02), q - Y * (hw - 0.02), 0.035, "steel", sides=8)
        m.box(B + up * 0.25 - dirn * 0.05, (0.06, hw * 2, 0.4), "steel", pitch=-math.degrees(math.atan2(run.z, -run.x)))       # the release gear's trap
        n_ = 12 if fine else 4
        for i in range(n_):
            t = (0.38 + i * 0.58) / run.length
            if t > 0.95:
                break
            charge(m, A.lerp(B, t) + up * 0.26, Y, sides=12 if fine else 6)
        m.socket(f"depth.{k + 1}", B - dirn * 0.3 + up * 0.3, (-1, 0, 0), "aft", "a depth charge rolls off the stern here, from her track")
        blocks.append((TRX1, TRX0, y - 0.5, y + 0.5))
    if fine:
        for hand in (PORT, STBD):                            # the smoke generators at her stern's corners
            sx_, sy_ = XT + 0.85, hand * 2.85
            sz_ = deck_at(sx_, sy_) - 0.02
            m.use("aft")
            m.box((sx_, sy_, sz_ + 0.05), (0.7, 0.7, 0.1), "steel")
            m.lathe((sx_, sy_, sz_ + 0.1), Z, [(0.0, 0.26), (0.05, 0.28), (1.05, 0.28), (1.15, 0.2), (1.25, 0.08)], "upper", 16)
            m.rod((sx_, sy_ + hand * 0.15, sz_ + 1.25), (sx_ - 0.45, sy_ + hand * 0.15, sz_ + 1.4), 0.04, "steel", sides=6)
            feet.append((sx_, sy_, 0.4, 0.3))
    fxr = m.part("foxer", "aft", (XT + 3.6, 0.0, deck_at(XT + 3.6, 0.0)), kind="fixed",
                 note="the Foxer noise-maker's reel and its towing cable over the stern: Atlantic ships from late 1943 (her file's `fits`)")
    m.use(fxr)
    fx0 = XT + 3.6
    fzr = deck_at(fx0, 0.0) - 0.02
    for s in (-1, 1):
        m.box((fx0, s * 0.55, fzr + 0.45), (0.9, 0.08, 0.9), "upper")
    m.lathe((fx0, -0.5, fzr + 0.65), Y, [(0.0, 0.5), (0.06, 0.5), (0.08, 0.32), (0.92, 0.32), (0.94, 0.5), (1.0, 0.5)], "steel", 20 if fine else 6)
    if fine:
        m.lathe((fx0, -0.42, fzr + 0.65), Y, [(0.0, 0.4), (0.84, 0.4)], "rope", 20, caps=(False, False))
        m.rod((fx0 - 0.1, 0.0, fzr + 0.95), (XT + 0.2, 0.0, deck_at(XT + 0.2, 0.0) + 0.35), 0.02, "rope", sides=4)
        m.lathe((XT + 0.25, -0.2, deck_at(XT + 0.2, 0.0) + 0.3), Y, [(0.0, 0.08), (0.4, 0.08)], "steel", 10)
    m.use("aft")
    for bx_, by_ in ((XT + 2.2, 3.1), (F(0.88), 4.5)):
        for hand in (PORT, STBD):
            y_ = hand * min(by_, half_near(bx_) - 0.7)
            bitts(yard, bx_, y_, deck_at(bx_, y_) - 0.02, k=0.62)
            feet.append((bx_, y_, 0.55, 0.3))
    for cx_ in (XT + 1.1,):
        for hand in (PORT, STBD):
            chock(cx_, hand)
    m.use("aft")
    hx2 = F(0.93)
    zh2 = deck_at(hx2, 0.0) - 0.02
    m.box((hx2, 0, zh2 + 0.25), (1.2, 1.0, 0.5), "upper")                                         # the steering gear's hatch
    m.box((hx2, 0, zh2 + 0.52), (1.26, 1.06, 0.05), "upper")
    if fine:
        for s in (-1, 1):
            m.rod((hx2 + s * 0.3, -0.54, zh2 + 0.5), (hx2 + s * 0.3, -0.54, zh2 + 0.45), 0.03, "steel", sides=6)
    feet.append((hx2, 0.0, 0.7, 0.5))
    m.use("aft")
    hx3 = F(0.81)
    zh3 = deck_at(hx3, 0.0) - 0.02
    m.box((hx3, 0, zh3 + 0.3), (1.6, 1.4, 0.6), "upper")                                          # the depth-charge magazine's hatch
    m.box((hx3, 0, zh3 + 0.62), (1.66, 1.46, 0.05), "upper")
    feet.append((hx3, 0.0, 0.9, 0.5))
    yard.fire_points.append((F(0.92), 0.0, deck(F(0.92))))
    # (vents on the quarterdeck)
    for vx_, vy_ in ((F(0.785), 1.9), (F(0.84), 1.5)):
        for hand in (PORT, STBD):
            mushroom(yard, vx_, hand * vy_, deck_at(vx_, vy_) - 0.02, r=0.26, high=0.8)
            feet.append((vx_, hand * vy_, 0.2, 0.25))

    # ---- lifelines along her whole deck's edge aft of the bow's bulwark (gaps where the K-guns fire), and round her
    # stern's corners to the tracks -------------------------------------------------------------------------------------
    gaps = sorted([(kx - 0.65, kx + 0.65) for kx in KX])
    for hand in (PORT, STBD):
        stops = [BWX + 0.05]
        for g0, g1 in reversed(gaps):
            stops += [g1, g0]
        stops.append(XT + 0.25)
        for a_, b_ in zip(stops[0::2], stops[1::2]):
            pts = []
            n_ = max(2, int((a_ - b_) / 1.55) + 1)
            for i in range(n_ + 1):
                x = a_ + (b_ - a_) * i / n_
                y = hand * (half_near(x) - 0.22)
                pts.append((x, y, deck_at(x, y) - 0.02))
            lifeline(pts, every=1.6)
        y0_ = hand * (h.half_at(XT + 0.25) - 0.22)
        lifeline([(XT + 0.25, y0_, deck_at(XT + 0.25, abs(y0_)) - 0.02), (XT + 0.25, hand * 1.75, deck_at(XT + 0.25, 1.75) - 0.02)], every=1.0)
    if fine:                                                 # rails along the 01 roof's edges and its after end
        for hand in (PORT, STBD):
            S.railing(m.use("fore"), [(F(0.317), hand * (HH - 0.12), Z1), (F(0.398) + 1.25, hand * (HH - 0.12), Z1)], high=1.0, every=1.4)
            S.railing(m.use("fore"), [(F(0.398) - 0.2, hand * (HH - 0.12), Z1), (BX + 0.4, hand * (HH - 0.12), Z1)], high=1.0, every=1.5)
            S.railing(m.use("aft"), [(BX - 0.4, hand * (HH - 0.12), Z1), (HX1 + 0.25, hand * (HH - 0.12), Z1), (HX1 + 0.25, hand * 2.3, Z1)], high=1.0, every=1.5)

    # ---- scuttles in her side: a row forward under her forecastle's deck and another aft, each with its rigol ------
    def scuttles(x_hi, x_lo, drop, every, skip=()):
        if not fine:
            return
        x = x_hi
        while x >= x_lo - 1e-6:
            if not any(a_ <= x <= b_ for a_, b_ in skip):
                for hand in (PORT, STBD):
                    z = deck(x) - drop
                    if z < 1.3 or abs(x - BX) < 1.6:
                        continue
                    p, n = h.side(x, z, hand)
                    holes.append((x, z, hand))
                    m.use(yard.half_of(p, hand))
                    m.lathe(p - n * 0.02, n, [(0.0, 0.23), (0.05, 0.23), (0.064, 0.19)], "hull", 20, caps=(False, True))
                    m.disc(p + n * 0.066, n, 0.155, "glass", 20)
                    arc_ = []
                    for a in (25.0, 62.0, 90.0, 118.0, 155.0):
                        q, nq = h.side(x + math.cos(math.radians(a)) * 0.34, z + math.sin(math.radians(a)) * 0.34, hand)
                        arc_.append(q + nq * 0.012)
                    for a_, b_ in zip(arc_, arc_[1:]):
                        m.rod(a_, b_, 0.022, "hull", sides=4, caps=(False, False), smooth=False)
            x -= every
    NUM_X = F(0.095)
    scuttles(F(0.03), F(0.33), 1.05, 2.1, skip=((NUM_X - 2.6, NUM_X + 2.6), (F(0.06), F(0.04))))
    scuttles(F(0.735), F(0.94), 1.0, 2.4)

    # ---- under her: two three-bladed screws turning outward on their shafts in bossings, held by A-brackets; a skeg
    # on her middle line; two rudders, one behind each screw; bilge keels --------------------------------------------
    m.use("aft")
    r_s = 1.3
    xs = h.frame_x(-0.86)
    ys = 2.15
    zc = 0.0
    for dy in [d / 10.0 for d in range(-13, 14)]:
        zb = h.bottom_z(xs, ys + dy)
        if zb is not None:
            zc = min(zc, zb - math.sqrt(max(r_s * r_s - dy * dy, 0.0)) - 0.25)
    for k, hand in enumerate((PORT, STBD)):
        y = hand * ys
        x_out = xs + 1.0
        while x_out < xs + 16.0:
            zb = h.bottom_z(x_out, ys)
            if zb is not None and zb < zc - 0.15:
                break
            x_out += 0.25
        m.rod((x_out + 1.5, y, zc + 0.08), (xs + 0.35, y, zc), 0.16, "antifoul", sides=12 if fine else 5)
        m.lathe((x_out + 1.8, y, zc + 0.1), -X, [(0.0, 0.05), (0.6, 0.38), (2.2, 0.34), (3.0, 0.19)], "antifoul", 14 if fine else 6)
        bx_ = xs + 1.1
        m.lathe((bx_ + 0.45, y, zc), -X, [(0.0, 0.2), (0.15, 0.27), (0.75, 0.27), (0.9, 0.2)], "antifoul", 14 if fine else 6)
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
        m.lathe((xs + 0.42, y, zc), -X, [(0.0, 0.28), (0.55, 0.26), (0.95, 0.06)], "brass", 16 if fine else 6)
        for b in range(3):
            a = 2.0 * math.pi * b / 3 + 0.3
            along = Vector((0, math.cos(a), math.sin(a)))
            across = X.cross(along)
            rings_ = []
            for sh, chord, twist in ((0.2, 0.3, 58.0), (0.45, 0.48, 42.0), (0.75, 0.46, 30.0), (0.93, 0.3, 24.0), (1.0, 0.1, 22.0)):
                tw = math.radians(twist) * (1 if hand == PORT else -1)
                flat = across * math.cos(tw) + X * math.sin(tw)
                upv = flat.cross(along)
                mid = Vector((xs, y, zc)) + along * r_s * sh
                nb = 8 if fine else 4
                rings_.append([mid + flat * (math.cos(2 * math.pi * j / nb) * chord * r_s * 0.5) + upv * (math.sin(2 * math.pi * j / nb) * 0.028 * r_s) for j in range(nb)])
            m.skin(rings_, "brass", (True, True))
        m.socket(f"wash.{k + 1}", (xs - 1.0, y, 0.0), (-1, 0, 0), "ship", "over a screw: the churned water rises here")
        # her rudder behind this screw, hung from her bottom
        m.use("aft")
        xr = xs - r_s - 0.75
        top = (h.bottom_z(xr, abs(y)) or -0.8) + 0.12
        rn_ = m.part(f"rudder.{k + 1}", "aft", (xr + 0.2, y, top), axis=(0, 0, -1), limits=[-35, 35], kind="turn", note="a rudder: plus is helm to starboard")
        m.use(rn_)
        long_ = 2.1
        plan_r = [(xr + 0.5, y), (xr + 0.2, y + 0.18), (xr - long_ * 0.5, y + 0.13), (xr - long_ + 0.5, y + 0.04), (xr - long_ + 0.5, y - 0.04),
                  (xr - long_ * 0.5, y - 0.13), (xr + 0.2, y - 0.18)]
        m.prism(plan_r, zc - r_s * 0.55, top, "antifoul", bottom=True, smooth=fine)
        m.rod((xr + 0.2, y, top - 0.1), (xr + 0.2, y, top + 0.8), 0.13, "antifoul", sides=10 if fine else 5)
        m.use("aft")
    x0 = h.frame_x(-0.48)                                     # the skeg: a deep fin, thick where it meets her bottom
    xe = xs - 0.6                                            # and thin at its foot, rising from her keel forward to
    kz0, kz1 = -h.keel(-0.48), zc - r_s * 0.4                # under her screws' shafts aft, its after edge square
    rings_ = []
    nk_ = 10 if fine else 3
    for i in range(nk_ + 1):
        t = i / nk_
        x = x0 + (xe - x0) * t
        top = (h.bottom_z(x, 0.05) or kz0) + 0.3
        bot = kz0 + (kz1 - kz0) * t
        bot = min(bot, top - 0.45)
        th = 0.2
        rings_.append([Vector((x, -th, top)), Vector((x, -th * 0.75, (top + bot) * 0.5)), Vector((x, -0.06, bot)),
                       Vector((x, 0.06, bot)), Vector((x, th * 0.75, (top + bot) * 0.5)), Vector((x, th, top))])
    m.skin(rings_, "antifoul", (True, True), smooth=False)
    for hand in (PORT, STBD):                                # her bilge keels, from 0.3 of her length to 0.65
        pts = []
        for i in range(25):
            x = F(0.3) + (F(0.65) - F(0.3)) * i / 24
            u = h.u_of(x)
            p = h.point(u, -0.45, hand)
            q = h.point(u, -0.4, hand) - h.point(u, -0.5, hand)
            n_ = Vector((0, q.z, -q.y)).normalized() * hand * -1.0
            if n_.y * hand < 0:
                n_ = -n_
            n_ = (n_ - Z * 0.35).normalized()
            deep = 0.45 * min(1.0, i / 3.0, (24 - i) / 3.0) + 0.02
            pts.append((p, p + n_ * deep))
        for (a0, a1), (b0_, b1_) in zip(pts, pts[1:]):
            m.use(yard.half(a0.x))
            m.add([a0, b0_, b1_, a1], [(0, 1, 2, 3)], "antifoul", False, lambda q, hand=hand: Vector((0, hand, -0.4)))
            m.add([a0, b0_, b1_, a1], [(0, 3, 2, 1)], "antifoul", False, lambda q, hand=hand: Vector((0, -hand, 0.4)))

    # ---- her sonar dome under her forefoot: the QC set's streamlined dome on its short faired trunk, hung under her
    # keel at 0.12 of her length (hidden at sea, but her endings lift her bottom into view: the ASW ship's tell)
    sx0 = F(0.12)
    kz_ = h.bottom_z(sx0, 0.0)
    kz_ = -h.T if kz_ is None else kz_
    m.use("fore")
    dc = Vector((sx0, 0.0, kz_ - 0.72))
    m.lathe(dc + X * 1.15, -X, [(0.0, 0.0), (0.12, 0.3), (0.35, 0.47), (0.75, 0.55), (1.3, 0.53), (1.85, 0.36), (2.3, 0.08), (2.4, 0.0)], "antifoul",
            24 if fine else 8, caps=(False, False))
    tr_ = [(sx0 + 0.75, 0.0), (sx0 + 0.45, 0.14), (sx0 - 0.4, 0.12), (sx0 - 0.85, 0.03), (sx0 - 0.85, -0.03), (sx0 - 0.4, -0.12), (sx0 + 0.45, -0.14)]
    m.prism(tr_, kz_ - 0.72 + 0.3, kz_ + 0.15, "antifoul", smooth=fine)

    # ---- her hull number: plain block figures 1.5 m high on both bows, their tops 0.8 m under the deck's edge, and
    # small ones 0.45 m high on her transom -------------------------------------------------------------------------
    avoid = []

    def figures(text, high):
        """The strokes of `text` in block figures `high` tall, as (s, t) in metres along and up from its foot's start."""
        stroke = high * 0.14
        adv, w = [], 0.0
        for ch in text:
            adv.append(w)
            w += (0.36 if ch == " " else 0.62 + 0.26) * high
        w -= 0.26 * high
        out = []
        for ch, a0 in zip(text, adv):
            lines_ = []
            for line in GLYPHS.get(ch, []):                  # (a line that starts where the last ended carries it on)
                if lines_ and lines_[-1][-1] == tuple(line[0]):
                    lines_[-1] += [tuple(q) for q in line[1:]]
                else:
                    lines_.append([tuple(q) for q in line])
            for line in lines_:
                out.append([(a0 + s * high, t * high) for s, t in line])
        return out, w, stroke
    def glyph_runs(pts, stroke):
        """A figure's line in runs, broken at its sharp corners (a curve stays one run, so its bends show no teeth).
        A run's free end, and its end at a square corner, is carried half a stroke on so that the strokes meet square;
        at any other corner the runs stop on the corner and a round dot fills it (the joins, returned with the runs)."""
        out, cur, joins = [], [pts[0]], []
        for i in range(1, len(pts) - 1):
            cur.append(pts[i])
            if (pts[i] - pts[i - 1]).normalized().dot((pts[i + 1] - pts[i]).normalized()) < math.cos(math.radians(50.0)):
                out.append(cur)
                cur = [pts[i]]
        cur.append(pts[-1])
        out.append(cur)
        for k, r_ in enumerate(out):
            a_, b_ = (r_[1] - r_[0]).normalized(), (r_[-1] - r_[-2]).normalized()
            square0 = k == 0 or abs((out[k - 1][-1] - out[k - 1][-2]).normalized().dot(a_)) < 0.17
            square1 = k == len(out) - 1 or abs((out[k + 1][1] - out[k + 1][0]).normalized().dot(b_)) < 0.17
            if k < len(out) - 1 and not square1:
                joins.append(r_[-1].copy())
            r_[0] = r_[0] - a_ * stroke * 0.5 if square0 else r_[0]
            r_[-1] = r_[-1] + b_ * stroke * 0.5 if square1 else r_[-1]
        return out, joins
    if usa:
        hi_ = 1.5
        strokes, w_, stroke = figures(DE_NUMBER, hi_)
        for hand in (PORT, STBD):
            zc_top = deck(NUM_X) - 0.8
            start = NUM_X + w_ / 2 if hand == PORT else NUM_X - w_ / 2
            way = -1.0 if hand == PORT else 1.0
            m.use("fore")
            npaint = "number_dark" if tone_at(NUM_X, zc_top - hi_ * 0.5, hand) == 2 else "number"   # (white on the dark, black on the pale)
            lift_ = 0.016                                    # (each run a little proud of the last, so none shares a plane
            for line in strokes:                             #  with another where they overlap at a corner)
                pts = [Vector((start + way * s, 0.0, zc_top - hi_ + t)) for s, t in line]
                runs_, joins_ = glyph_runs(pts, stroke)
                for q_ in joins_:
                    p, n = h.side(q_.x, q_.z, hand)
                    m.disc(p + n * (lift_ + 0.004), n, stroke * 0.5, npaint, 14 if fine else 6)
                for run_ in runs_:
                    ps, ns = [], []
                    for a_, b_ in zip(run_, run_[1:]):
                        k_ = max(2, int((b_ - a_).length / 0.08) + 1) if fine else 2
                        for i in range(0 if not ps else 1, k_):
                            q_ = a_.lerp(b_, i / (k_ - 1))
                            p, n = h.side(q_.x, q_.z, hand)
                            ps.append(p)
                            ns.append(n)
                    m.strip(ps, ns, stroke * 0.5, npaint, lift_)
                    lift_ += 0.0015
            avoid.append((NUM_X - w_ * 0.5 - 0.25, NUM_X + w_ * 0.5 + 0.25, zc_top - hi_ - 0.25, zc_top + 0.15, hand))
        hi_ = 0.45
        strokes, w_, stroke = figures(DE_NUMBER, hi_)
        zt0 = deck(XT) - 0.75 - hi_
        m.use("aft")
        npaint = "number_dark" if 2 in {tone_at(XT + 0.05, zt0 + hi_ * 0.5, hd) for hd in (PORT, STBD)} else "number"
        lift_ = 0.012
        for line in strokes:                                 # (read from astern: from her port side to her starboard)
            pts = [Vector((XT, w_ / 2 - s, zt0 + t)) for s, t in line]
            runs_, joins_ = glyph_runs(pts, stroke)
            for q_ in joins_:
                m.disc(q_ - X * (lift_ + 0.004), -X, stroke * 0.5, npaint, 12 if fine else 6)
            for run_ in runs_:
                m.strip([q - X * lift_ for q in run_], [-X] * len(run_), stroke * 0.5, npaint, 0.0)
                lift_ += 0.0015

    # ---- her side's plating: welded strakes, a faint seam along each at a fixed depth under her deck's edge (so they
    # rise with her sheer), and the plates' butts every 6 m, staggered strake by strake -----------------------------
    ub = h.u_of(BX)
    SEAMS = (0.95, 2.05, 3.2, 4.35)                          # (how far under her deck's edge)

    def side_normal(u, w, hand):
        a = h.point(min(u + 0.01, 1.0), w, hand) - h.point(max(u - 0.01, -1.0), w, hand)
        b = h.point(u, min(w + 0.05, 1.0), hand) - h.point(u, max(w - 0.05, 0.0), hand)
        n = a.cross(b).normalized()
        return n if n.y * hand > 0 else -n

    def on_frame(u, z, hand):
        zd = zdeck(u)
        p = h.point(u, z / zd, hand)
        if abs(u - ub) < 1e-9:
            p = p + X * yard.jag_at(z / zd, hand)
        return p, side_normal(u, z / zd, hand)

    def holes_near(x, z0, z1, hand, gap=0.5):
        return any(hd_ == hand and abs(hx_ - x) < gap and z0 - 0.4 < hz < z1 + 0.4 for hx_, hz, hd_ in holes)
    if fine:
        for hand in (PORT, STBD):
            for off in SEAMS:
                for part, sel in (("aft", [u for u in us if u <= ub]), ("fore", [u for u in us if u >= ub])):
                    m.use(part)
                    good = [ZB + 0.25 < zdeck(u) - off and -0.985 < u < 0.97 for u in sel]
                    i = 0
                    while i < len(sel):
                        if not good[i]:
                            i += 1
                            continue
                        j = i
                        while j + 1 < len(sel) and good[j + 1]:
                            j += 1
                        run = sel[i:j + 1]
                        if len(run) > 1:
                            got_ = [on_frame(u, zdeck(u) - off, hand) for u in run]
                            m.strip([q[0] for q in got_], [q[1] for q in got_], 0.014, "seam", 0.011)
                        i = j + 1
            for strake in range(len(SEAMS)):
                x = -45.6 + 3.05 * (strake % 2) + (0.7 if hand < 0 else 0.0)
                while x < 45.0:
                    zd = h.deck_z(x)
                    z1 = zd - (SEAMS[strake - 1] if strake else 0.25) - 0.03
                    z0 = max(ZB + 0.05, zd - SEAMS[strake] + 0.03) if strake < len(SEAMS) else ZB + 0.05
                    z0 = max(z0, ZB + 0.05)
                    if strake == len(SEAMS) - 1:
                        z0 = ZB + 0.05 if zd - SEAMS[strake] < ZB + 0.25 else z0
                    if z1 - z0 > 0.4 and abs(x - BX) > 2.0 and h.half_water(h.u_of(x)) > 1.2 and not holes_near(x, z0, z1, hand):
                        m.use(yard.half(x))
                        nz_ = max(2, int((z1 - z0) / 0.3) + 1)
                        got_ = [h.side(x, z0 + (z1 - z0) * t / (nz_ - 1), hand) for t in range(nz_)]
                        m.strip([q[0] for q in got_], [q[1] for q in got_], 0.014, "seam", 0.011)
                    x += 6.1
            # (under the last seam the plating runs on to the boot topping: those butts too)
            x = -42.6 + (0.7 if hand < 0 else 0.0)
            while x < 40.0:
                zd = h.deck_z(x)
                z1 = zd - SEAMS[-1] - 0.03 if zd - SEAMS[-1] > ZB + 0.6 else None
                if z1 is not None and z1 - ZB > 0.5 and not holes_near(x, ZB, z1, hand):
                    got_ = [h.side(x, ZB + 0.05 + (z1 - ZB - 0.05) * t / 3.0, hand) for t in range(4)]
                    m.use(yard.half(x))
                    m.strip([q[0] for q in got_], [q[1] for q in got_], 0.014, "seam", 0.011)
                x += 6.1

    # ---- her decks: steel plates in strakes 1.83 m wide fore and aft, their butts every 6 m staggered, the seams scribed
    def deck_free(x, y):
        if abs(y) > half_near(x) - 0.5 or abs(x - BX) < 1.2:
            return False
        return not any(x0_ <= x <= x1_ and y0_ <= y <= y1_ for x0_, x1_, y0_, y1_ in blocks)
    if fine:
        for yl in (0.0, 1.83, -1.83, 3.66, -3.66, 4.75, -4.75):
            x = XT + 0.3
            run = []
            while x < F(0.03):
                if deck_free(x, yl):
                    run.append(x)
                elif run:
                    if len(run) > 2:
                        m.use(yard.half(run[0]))
                        m.strip([Vector((q, yl, deck_near(q, yl) + 0.006)) for q in run], [Z] * len(run), 0.012, "deck_seam", 0.0)
                    run = []
                if run and yard.half(x) != yard.half(run[0]):
                    if len(run) > 2:
                        m.use(yard.half(run[0]))
                        m.strip([Vector((q, yl, deck_near(q, yl) + 0.006)) for q in run], [Z] * len(run), 0.012, "deck_seam", 0.0)
                    run = []
                x += 0.6
            if len(run) > 2:
                m.use(yard.half(run[0]))
                m.strip([Vector((q, yl, deck_near(q, yl) + 0.006)) for q in run], [Z] * len(run), 0.012, "deck_seam", 0.0)
        for k in range(-3, 4):                               # the butts across each strake
            y0_, y1_ = k * 1.83 - 0.915, k * 1.83 + 0.915
            x = XT + 1.5 + (3.0 if k % 2 else 0.0)
            while x < F(0.04):
                ys_ = [y0_ + (y1_ - y0_) * t / 4.0 for t in range(5)]
                if all(deck_free(x, yy) for yy in ys_):
                    m.use(yard.half(x))
                    m.strip([Vector((x, yy, deck_near(x, yy) + 0.006)) for yy in ys_], [Z] * 5, 0.012, "deck_seam", 0.0)
                x += 6.0

    # ---- her coat's pattern cut into her: every face of her side, her houses and her fittings that a patch's edge
    # crosses is cut along it, and every face is painted the tone of the patch it lies in (upright faces), or Deck
    # Blue (horizontal ones)
    fams = {}
    for fam in ("hull", "upper", "seam", "door"):
        for suf in DE_TONE:
            if fam + suf in m.paint_at:
                fams[m.paint_at[fam + suf]] = fam

    def face_info(i):
        vs = [m.verts[j] for j in m.faces[i]]
        mid = sum(vs, Vector()) / len(vs)
        nrm = Vector()
        for k_ in range(1, len(vs) - 1):
            nrm += (vs[k_] - vs[0]).cross(vs[k_ + 1] - vs[0])
        hand = PORT if (mid.y > 0.02 or (abs(mid.y) <= 0.02 and nrm.y >= 0)) else STBD
        return (min(v.x for v in vs), max(v.x for v in vs), min(v.z for v in vs), max(v.z for v in vs), hand), mid, nrm

    def cut_faces(fids, d_of):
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
                        t_ = da / (da - db)
                        made[key_] = len(m.verts)
                        m.verts.append(m.verts[ja].lerp(m.verts[jb], t_))
                        m.vcoat.append(-1)
                        m.vblend.append(lerp(m.vblend[ja], m.vblend[jb], t_))
                        m.vsoot.append(lerp(m.vsoot[ja], m.vsoot[jb], t_))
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
    cand = [i for i in range(len(m.faces)) if m.fpaint[i] in fams]
    info = {i: face_info(i)[0] for i in cand}
    for hand in (PORT, STBD):
        for tone, poly in pattern[hand]:
            for a, b in zip(poly, poly[1:] + poly[:1]):
                if (abs(a[0]) > 48.5 and abs(b[0]) > 48.5) or (a[1] > 29.0 and b[1] > 29.0):
                    continue                                 # (an edge outside her)
                x0_, x1_, z0_, z1_ = min(a[0], b[0]) - 0.02, max(a[0], b[0]) + 0.02, min(a[1], b[1]) - 0.02, max(a[1], b[1]) + 0.02
                near = [i for i in cand if info[i][4] == hand and info[i][1] >= x0_ and info[i][0] <= x1_ and info[i][3] >= z0_ and info[i][2] <= z1_]
                touched = cut_faces(near, lambda q, a=a, b=b: (b[0] - a[0]) * (q.z - a[1]) - (b[1] - a[1]) * (q.x - a[0]))
                for i in near + touched:
                    info[i] = face_info(i)[0]
                cand += touched
    for i in cand:
        _, mid, nrm = face_info(i)
        fam = fams[m.fpaint[i]]
        if fam in ("upper", "hull") and nrm.length > 1e-12 and nrm.normalized().z > 0.8:
            m.fpaint[i] = m.paint_at["deck"]
            continue
        hand = PORT if (mid.y > 0.02 or (abs(mid.y) <= 0.02 and nrm.y >= 0)) else STBD
        m.fpaint[i] = m.paint_at[fam + DE_TONE[tone_at(mid.x, mid.z, hand)]]

    # ---- weathering. A destroyer escort in the Atlantic or the Pacific ran hard and was painted at sea when she
    # could be: rust weeps from her hawse pipes, her scuppers and her scuttles, the dark band where the sea washes her,
    # salt dried in a chalky bloom under her deck's edge, her dark blue faded in broad patches. The first review
    # (2026-11-24) found her "new from the yard" from the battle camera: soot cannot show on Navy Blue, so her dark coat
    # is weathered by fading, as Japan's black boat is; and her weeps read as salmon pinstripes. So her rust is her own
    # dark brown (5A361E, darker than her Navy Blue), each weep a brown core darker than the paint beside it.
    stains, pale, dark = dict(pre_wear), {}, {}
    laid = {PORT: [], STBD: []}
    rng = random.Random(1530)
    RUST = "5A361E"

    def band_seed(hand):
        return 3.1 if hand > 0 else 7.7

    def band_along(x, seed):
        fwd = smooth((x - F(0.30)) / 12.0)
        aft = smooth((F(0.85) - x) / 7.0)
        base = 0.45 + 0.55 * max(fwd, 0.85 * aft)
        g = min(1.0, max(0.0, 0.5 + 1.6 * noise.noise(Vector((x * 0.16, seed, 17.0)))))
        return min(1.0, max(0.25, base * (0.7 + 0.6 * g)))

    def band_ramp(x, dz, seed):
        reach_ = min(0.95, max(0.22, 0.55 + 0.5 * noise.noise(Vector((x * 0.19, seed, 11.0))) + 0.28 * noise.noise(Vector((x * 0.55, seed, 13.0)))))
        return min(1.0, max(0.0, (reach_ - dz) / 0.33))

    def band_at(x, z, seed):
        along = band_along(x, seed)
        if z <= ZB:
            return along
        return along * band_ramp(x, z - ZB, seed)

    def de_fade(x, z, hand):
        """How far her paint has faded here (0..1): broad uneven patches 4 to 12 m long, more at her bow and round her
        hawse, none of it lower than 0.4 m over her boot topping and all of it only from a metre up, so the band where
        the sea washes her reads dark by contrast; a little more toward her deck's edge."""
        s_ = 0.0 if hand > 0 else 2.7
        g = 0.5 + 0.38 * math.sin(x * 0.53 + 0.4 + s_) + 0.3 * math.sin(x * 0.23 + 2.2 + s_) + 0.22 * math.sin(x * 0.37 + 4.1 + 1.7 * s_)
        g = min(1.0, max(0.0, g))
        v = (0.15 + 0.85 * g) * (0.75 + 0.45 * smooth((x - 24.0) / 16.0))
        for p_, _ in hawse:
            d_ = math.hypot(x - p_.x, (z - p_.z) * 1.4)
            v += 0.45 * max(0.0, 1.0 - d_ / 3.2)
        zd = h.deck_z(x)
        v *= 0.8 + 0.35 * smooth((z - (zd - 1.2)) / 0.9)
        return min(1.25, v) * smooth((z - ZB - 0.4) / 0.6)

    def crossing_zs(x_at, z_top, z_bot, hand):
        """The heights at which a line down her side (x_at(z)) crosses from one tone of her pattern to another."""
        out, n_ = [], max(2, int((z_top - z_bot) / 0.04))
        prev = tone_at(x_at(z_top), z_top, hand)
        for i in range(1, n_ + 1):
            z = z_top - (z_top - z_bot) * i / n_
            t = tone_at(x_at(z), z, hand)
            if t != prev:
                lo_, hi_ = z, z + (z_top - z_bot) / n_
                for _ in range(16):
                    md = (lo_ + hi_) * 0.5
                    if tone_at(x_at(md), md, hand) == prev:
                        hi_ = md
                    else:
                        lo_ = md
                out.append((lo_ + hi_) * 0.5)
                prev = t
        return out

    def streak(x_, z_top, hand, long, wide, rust=0.0, salt=0.0, slant=0.0, rise=False, core_dark=0.3, floor=None):
        """A weep down her side from z_top, `long` at most, `wide` to either side at its head (rust: a brown core
        darker than the paint beside it, its shoulders softer, narrowing to half its width and fading out below its
        upper half); `rise`, a tongue of the dark band licking up from her boot topping, widest and strongest at its
        foot, its head blunt and soft; salt alone, a broad soft tongue. Its points are at the heights of her side's own
        rows and where it crosses from one tone of her pattern to another it is laid in pieces, each in the paint of
        the skin under it. It never lies over another (`laid`), nor over her number (`avoid`)."""
        if not fine:
            return False
        soft = bool(salt) and not rust
        if soft:
            wide *= 1.35
        low = ZB + 0.03 if floor is None else floor
        z_bot = max(z_top - long, low)
        for ax0, ax1, az0, az1, ah in avoid:
            if ah == hand and ax0 - wide < x_ < ax1 + wide and az0 < z_top:
                if z_top < az1 + 0.05:
                    return False
                z_bot = max(z_bot, az1 + 0.05)
        if z_top - z_bot < 0.12:
            return False

        def x_at(z):
            return x_ - slant * (z_top - z)
        kind = "rise" if rise else ("salt" if soft else "dry")

        def prof_of(k_, frac):
            if k_ == "rise":
                return max(0.45, frac) ** 0.5
            if k_ == "salt":
                return max(0.06, 1.0 - frac ** 2.4) ** 0.5
            return 1.0 - 0.5 * frac

        def prof(frac):
            return prof_of(kind, frac)
        for xo, wo, zt, zb, so, ko in laid[hand]:
            top, bot = min(z_top, zt), max(z_bot, zb)
            if top > bot:
                for i in range(5):
                    z = top + (bot - top) * i / 4.0
                    fo = (zt - z) / max(zt - zb, 1e-6)
                    wo_z = wo * prof_of(ko, fo)
                    d = abs(x_at(z) - (xo - so * (zt - z)))
                    room = d - wo_z - 0.03
                    wide = min(wide, room / max(prof((z_top - z) / max(z_top - z_bot, 1e-6)), 0.04))
        if wide < 0.05:
            return False
        laid[hand].append((x_, wide, z_top, z_bot, slant, kind))
        u_mid = uw(x_at((z_top + z_bot) * 0.5), (z_top + z_bot) * 0.5, hand)[0]
        rows_z = h.rows_z(u_mid)
        zs = [z_top] + [z for z in reversed(rows_z) if z_bot + 0.03 < z < z_top - 0.03] + [z_bot]
        for i in range(1, 7):
            z = z_top - (z_top - z_bot) * i / 7.0
            if all(abs(z - z_) > 0.03 for z_ in zs):
                zs.append(z)
        cz = crossing_zs(x_at, z_top, z_bot, hand)
        zs = sorted(set(zs + cz + [z + d_ for z in cz for d_ in (0.012, -0.012)]), reverse=True)
        line = [h.side(x_at(z), z, hand) for z in zs]
        n_ = len(zs)
        kinds = [side_paint(x_at((zs[k] + zs[k + 1]) * 0.5), (zs[k] + zs[k + 1]) * 0.5, hand) for k in range(n_ - 1)]
        got = [[None] * n_ for _ in range(5)]
        a = 0
        for k in range(1, n_):
            if k < n_ - 1 and kinds[k] == kinds[a]:
                continue
            seg = list(range(a, k + 1))
            run = yard.on(x_).ribbon([line[i][0] for i in seg], [line[i][1] for i in seg], wide, kinds[a], 0.016,
                                     taper=lambda q_, seg=seg: prof((z_top - zs[seg[min(int(round(q_ * (len(seg) - 1))), len(seg) - 1)]]) / max(z_top - z_bot, 1e-6)),
                                     core=0.4 if soft else 0.68)
            for j in range(5):
                for ii, i in enumerate(seg):
                    got[j][i] = run[j][ii]
            a = k
        if kind == "dry":
            # (rusted through and only a little darkened: her rust is darker than her blue, so the more rust the darker,
            #  and a little soot keeps it from going warm; at the old 0.85 rust over a lighter rust the weeps read salmon,
            #  and with more soot than this, or her faded coat's salt left over it, they read grey)
            cw, cb, sw, sb = 1.25, core_dark, 0.8, core_dark * 0.7          # (its core rusted through: wear capped at 1)
        elif rise:
            cw, cb, sw, sb = 0.18, core_dark, 0.12, core_dark * 0.75
        else:
            cw, cb, sw, sb = 0.0, 0.0, 0.0, 0.0
        runs_in = floor is None and z_top - long < low
        for k, z in enumerate(zs):
            frac_up = (z - z_bot) / (z_top - z_bot)
            if rise:
                fade = smooth(1.0 - frac_up) ** 0.6          # (its head soft and blunt: the top third fades in)
            elif kind == "dry":
                fade = min(1.0, frac_up / 0.55) ** 0.9
                if runs_in:
                    fade = 0.45 + 0.55 * fade
            else:
                fade = frac_up ** 1.2
            if rust:
                stains[_key(got[2][k])], dark[_key(got[2][k])] = min(1.0, cw * rust * fade), cb * rust * fade
                for j in (1, 3):
                    stains[_key(got[j][k])], dark[_key(got[j][k])] = min(1.0, sw * rust * fade), sb * rust * fade
            if salt:
                if soft:
                    fade *= 0.55 + 0.45 * min(1.0, (z_top - z) / (0.25 * (z_top - z_bot)))
                pale[_key(got[2][k])] = salt * fade
                pale[_key(got[1][k])] = pale[_key(got[3][k])] = (0.3 if soft else 0.75) * salt * fade
        return True

    # ---- what lies on her decks: rust in patches along her waterways, rings of it at the feet of what stands on them,
    # her men's feet wearing her passages paler. Each is a ribbon lying on the deck (`deck.on`), as a weep lies on her side
    deck_laid = []                                           # (what already lies on her deck: (x0, x1, y0, y1))

    def deck_free_for(x0, x1, y0, y1):
        return not any(x0 < b1 and x1 > b0 and y0 < c1 and y1 > c0 for b0, b1, c0, c1 in deck_laid)

    def on_deck(pts, values, paint_lines=3):
        """A band lying on her deck: `pts` are its lines across (each a row of points along it), `values` for each line
        a list of (wear, soot, salt) along it."""
        m.use(yard.half(pts[len(pts) // 2][len(pts[0]) // 2].x))
        got = m.bands(pts, [Z] * len(pts[0]), "deck", 0.012)
        for line_, vals in zip(got, values):
            for q_, (w_, s_, p_) in zip(line_, vals):
                k_ = _key(q_)
                if w_:
                    stains[k_] = max(stains.get(k_, 0.0), w_)
                if s_:
                    dark[k_] = max(dark.get(k_, 0.0), s_)
                if p_:
                    pale[k_] = max(pale.get(k_, 0.0), p_)

    if fine:
        # under each hawse hole: a broad weep from the anchor's crown and two narrower ones beside it where the cable
        # and the flukes chafe her, the long ones into the band at her waterline
        for (p, n), hand in zip(hawse, (PORT, STBD)):
            streak(p.x + 0.02, p.z - 0.55, hand, 99.0, 0.26, rust=0.95, slant=0.02)
            streak(p.x - 0.75, p.z - 0.25, hand, rng.uniform(1.6, 2.4), 0.13, rust=0.8, slant=0.03)
            streak(p.x + 0.7, p.z - 0.35, hand, rng.uniform(1.0, 1.6), 0.11, rust=0.7)
        # her scuppers along the deck's edge, unevenly spaced: dark slots, and weeps from them in clusters of two to
        # four with bare plating between, a third of them long and broad, a quarter of the long ones on to the band
        scup = {PORT: [], STBD: []}
        for hand in (PORT, STBD):
            x = BWX - 1.5 - rng.uniform(0.0, 1.0)
            while x > XT + 1.5:
                if not any(g0 - 0.3 < x < g1 + 0.3 for g0, g1 in gaps) and abs(x - BX) > 1.5 and not holes_near(x, deck(x) - 1.0, deck(x), hand, gap=0.55):
                    zd = h.deck_z(x)
                    pp, nn = h.side(x, zd - 0.16, hand)
                    S.slot(yard.on(x), pp, nn, 0.28, 0.08, lift=0.012)
                    scup[hand].append(x)
                r_ = rng.random()
                x -= 1.2 if r_ < 0.2 else (rng.uniform(4.5, 6.5) if r_ > 0.8 else rng.uniform(2.2, 3.6))
        for hand in (PORT, STBD):
            srcs = [(x, h.deck_z(x) - 0.22) for x in scup[hand]] + [(kx + rng.choice((-0.5, 0.5)), h.deck_z(kx) - 0.05) for kx in KX]
            srcs += [(BWX - 0.1, h.deck_z(BWX) - 0.05)]
            srcs.sort(key=lambda s_: -s_[0])
            want, done, bare_to, skipped = rng.randint(2, 4), 0, srcs[0][0] - rng.uniform(0.0, 4.0), True
            n_long, n_all = 0, 0
            for x, zt_ in srcs:
                if bare_to is not None:
                    if x > bare_to:
                        continue
                    bare_to, want, done = None, rng.randint(2, 4), 0
                if not skipped and rng.random() < 0.4:
                    skipped = True
                    continue
                skipped = False
                if rng.random() < 0.4 or n_long < 0.34 * (n_all + 1) - 0.6:
                    wide, long_ = rng.uniform(0.15, 0.23), (99.0 if rng.random() < 0.25 else rng.uniform(1.3, 2.4))
                else:
                    wide, long_ = rng.uniform(0.1, 0.15), rng.uniform(0.4, 1.0)
                if streak(x, zt_, hand, long_, wide, rust=rng.uniform(0.7, 0.95), slant=0.05 * smooth((x - 34.0) / 6.0)):
                    n_long += wide >= 0.15 and long_ > 1.2
                    n_all += 1
                    done += 1
                    if done >= want:
                        bare_to = x - rng.uniform(3.5, 8.0)
        # under her scuttles: half have none, most of the rest a short faint run that tapers away, one or two each side
        # long (a weep no wider than a third of the scuttle, its head under the rim)
        for hand in (PORT, STBD):
            row = [(x, z) for x, z, hd_ in holes if hd_ == hand]
            longs = set(rng.sample(range(len(row)), min(2, len(row)))) if row else set()
            for i, (x, z) in enumerate(row):
                if i in longs:
                    streak(x + rng.uniform(-0.03, 0.03), z - 0.27, hand, rng.uniform(1.1, 1.8), rng.uniform(0.07, 0.09), rust=rng.uniform(0.75, 0.9))
                elif rng.random() < 0.4:
                    streak(x + rng.uniform(-0.03, 0.03), z - 0.27, hand, rng.uniform(0.2, 0.55), rng.uniform(0.05, 0.07), rust=rng.uniform(0.45, 0.6))
        # salt: six to ten broad faint runs a side from her deck's edge, each its own length, clear of the weeps
        for hand in (PORT, STBD):
            x = BWX - rng.uniform(1.0, 4.0)
            while x > XT + 3.0:
                if abs(x - BX) > 1.5 and not holes_near(x, deck(x) - 1.6, deck(x), hand, gap=0.45):
                    streak(x, h.deck_z(x) - 0.2, hand, rng.uniform(1.0, 2.5), rng.uniform(0.28, 0.4), salt=rng.uniform(0.14, 0.22), slant=rng.uniform(-0.04, 0.04))
                x -= rng.uniform(7.0, 13.0)
        # the band's top edge, ragged: a few tongues of it licking up her side, of every reach and width, some in twos
        # and threes and some leaning, their heads blunt and soft, with long bare stretches between. (Short alike ones
        # evenly spaced read on her pale dazzle as a row of sharks' teeth.) Fainter where her coat is pale.
        for hand in (PORT, STBD):
            x = XT + 1.0 + rng.uniform(0.0, 3.0)
            while x < 40.0:
                al = band_along(x, band_seed(hand))
                if al > 0.35 and rng.random() < 0.75:
                    for g_ in range(rng.choice((1, 1, 1, 2, 2, 3))):
                        reach = rng.uniform(0.3, 1.6) if rng.random() < 0.7 else rng.uniform(0.3, 0.7)
                        st = min(0.65, (0.42 + 0.18 * rng.random()) * max(al, 0.5) * 1.2)
                        if tone_at(x, ZB + 0.3, hand) == 2:
                            st *= 0.45
                        streak(x, ZB + 0.03 + reach, hand, reach, rng.uniform(0.15, 0.5), rust=st, rise=True, slant=rng.uniform(-0.15, 0.15),
                               core_dark=0.8)
                        x += rng.uniform(0.7, 1.6)
                x += rng.uniform(2.0, 9.0)
        # salt: a chalky bloom dried under her deck's edge, in runs of three to twelve of her frames with clear gaps
        # between, laid on her side's own net from the deck's edge down; clear of the weeps from the edge and the
        # scuppers' slots
        TOP = len(h.rows_z(0.0)) - 1

        def bloom_net(u, hand):
            rz_ = h.rows_z(u)
            zd = rz_[TOP]
            j1 = max(j for j in range(TOP) if rz_[j] < zd - 0.08)
            w_ = zdeck(u)
            return [h.point(u, min(z_ / w_, 1.0), hand) for z_ in (zd, rz_[j1], rz_[j1 - 1])]
        for hand in (PORT, STBD):
            frames_ = sorted((h.point(u, 1.0, hand).x, u) for u in us)
            frames_ = [(x_, u) for x_, u in frames_ if XT + 1.0 < x_ < BWX - 0.5 and abs(x_ - BX) > 1.7]
            stops = [(xo - wo - abs(so) - 0.3, xo + wo + 0.3) for xo, wo, zt, zb, so, ko in laid[hand] if zt > h.deck_z(xo) - 1.1]
            stops += [(x_ - 0.4, x_ + 0.4) for x_ in scup[hand]]
            stops += [(ax0, ax1) for ax0, ax1, az0, az1, ah in avoid if ah == hand]
            free = [not any(a_ < x_ < b_ for a_, b_ in stops) for x_, _ in frames_]
            i = rng.randint(0, 3)
            while i < len(frames_) - 1:
                count = rng.randint(3, 12)
                j = i
                while j < len(frames_) and j - i <= count and free[j] and (j == i or frames_[j][0] - frames_[j - 1][0] < 1.2):
                    j += 1
                if j - i < 3:
                    i += 1
                    continue
                run = frames_[i:j]
                n_ = len(run) - 1
                peak = rng.uniform(0.45, 0.62)
                ph1, ph2, ph3 = (rng.uniform(0.0, 6.3) for _ in range(3))
                lines_, values, facing = [[] for _ in range(4)], [], []
                for k in range(2 * n_ + 1):
                    a_, b_ = bloom_net(run[k // 2][1], hand), bloom_net(run[(k + 1) // 2][1], hand)
                    e_, r1, r2 = ((p_ + q_) * 0.5 for p_, q_ in zip(a_, b_))
                    x_ = e_.x
                    along = max(0.0, math.sin(math.pi * k / (2 * n_))) ** 0.6
                    d_ = 0.03 + 0.82 * along * max(0.0, 0.6 * math.sin(x_ * 1.9 + ph1) + 0.45 * math.sin(x_ * 4.7 + ph2))
                    if any(hd_ == hand and abs(hx_ - x_) < 0.62 and hz > r2.z - 0.45 for hx_, hz, hd_ in holes):
                        d_ = min(d_, max(0.03, (0.5 - (e_.z - r1.z)) / max(r1.z - r2.z, 0.05)))
                    d_ = min(max(d_, 0.03), 0.85)
                    lines_[0].append(e_)
                    lines_[1].append(e_.lerp(r1, 0.45))
                    lines_[2].append(r1)
                    lines_[3].append(r1.lerp(r2, d_))
                    values.append((peak * along * (0.62 + 0.38 * math.sin(x_ * 1.3 + ph3)) * rng.uniform(0.85, 1.0), d_))
                    facing.append(h.side(x_, lines_[1][-1].z, hand)[1])
                paints_ = {side_paint(q_.x, q_.z, hand) for q_ in lines_[0] + lines_[1] + lines_[3]}
                if len(paints_) != 1:
                    i += 1
                    continue
                m.use(yard.half(run[0][0]))
                got = m.bands(lines_, facing, paints_.pop(), 0.016)
                for k, (v_, d_) in enumerate(values):
                    xk = got[0][k].x
                    pale[_key(got[0][k])] = v_ * (0.5 + 0.3 * (0.5 + 0.5 * math.sin(xk * 2.3 + ph2)))
                    pale[_key(got[1][k])] = v_
                    pale[_key(got[2][k])] = v_ * (0.3 + 0.5 * d_)
                    pale[_key(got[3][k])] = 0.0
                i = j - 1 + rng.randint(3, 11)

        # her waterways: rust in the last 0.2 m of her deck at its edge, in patches with gaps, most by her scuppers
        def edge_y(x):
            return half_near(x)
        for hand in (PORT, STBD):
            x = F(0.0) - 1.2
            hot = sorted(scup[hand] + list(KX) + [fx_ for fx_, fy_, fr_, fs_ in feet if fy_ * hand > 0 and abs(fy_) + fr_ + 0.22 > edge_y(fx_) - 0.26],
                         reverse=True)
            while x > XT + 0.6:
                near_s = any(abs(x - s_) < 1.0 for s_ in hot)
                long_ = rng.uniform(1.2, 2.6) if near_s else rng.uniform(0.8, 3.6)
                x1, x0 = x, max(XT + 0.5, x - long_)
                if (rng.random() < 0.7 or near_s) and x1 - x0 > 0.5 and (x1 < BX - 1.0 or x0 > BX + 1.0):
                    st = rng.uniform(0.5, 0.8) if near_s else rng.uniform(0.25, 0.55)
                    nx_ = max(3, int((x1 - x0) / 0.25) + 1)
                    xs_ = [x1 - (x1 - x0) * i_ / (nx_ - 1) for i_ in range(nx_)]
                    lines_ = []
                    for off in (0.02, 0.09, 0.22):
                        lines_.append([Vector((q_, hand * (edge_y(q_) - off), deck_near(q_, edge_y(q_) - off))) for q_ in xs_])
                    vals = []
                    for li, sh in enumerate((0.8, 1.0, 0.0)):
                        row_ = []
                        for i_, q_ in enumerate(xs_):
                            t_ = i_ / (nx_ - 1)
                            env = smooth(min(t_, 1.0 - t_) / 0.22) * (0.7 + 0.3 * math.sin(q_ * 2.1 + hand))
                            v_ = st * sh * env
                            row_.append((v_ * 0.95, v_ * 0.38, 0.0))
                        vals.append(row_)
                    on_deck(lines_, vals)
                    ya_, yb_ = hand * (edge_y(x0) - 0.3), hand * (edge_y(x0) + 0.05)
                    deck_laid.append((x0 - 0.1, x1 + 0.1, min(ya_, yb_), max(ya_, yb_)))
                x = x0 - (rng.uniform(0.3, 1.2) if rng.random() < 0.6 else rng.uniform(1.5, 4.0))
        # her passages either side of her deckhouse: her men's feet wear the Deck Blue paler and greyer down their
        # middles, broken where the seam of her deck's plating runs, most outside her doors
        for hand in (PORT, STBD):
            for y0_, y1_ in ((HH + 0.18, 4.68), (4.82, 5.22)):
                xa, xb = HX0 + 1.5, HX1 - 0.5
                x = xa
                while x > xb:
                    long_ = rng.uniform(3.0, 7.0)
                    x0, x1 = max(xb, x - long_), x
                    if not (x1 < BX - 1.0 or x0 > BX + 1.0) or x1 - x0 < 1.0:
                        x = x0 - 0.4
                        continue
                    nx_ = max(3, int((x1 - x0) / 0.35) + 1)
                    xs_ = [x1 - (x1 - x0) * i_ / (nx_ - 1) for i_ in range(nx_)]
                    ok = all(y1_ < edge_y(q_) - 0.3 for q_ in xs_)
                    if ok:
                        ym = (y0_ + y1_) * 0.5
                        lines_ = [[Vector((q_, hand * yy, deck_near(q_, yy))) for q_ in xs_] for yy in (y0_, ym, y1_)]
                        vals = []
                        for sh in (0.0, 1.0, 0.0):
                            row_ = []
                            for i_, q_ in enumerate(xs_):
                                t_ = i_ / (nx_ - 1)
                                env = smooth(min(t_, 1.0 - t_) / 0.3)
                                door_ = max([max(0.0, 1.0 - abs(q_ - d_) / 1.4) for d_ in DOORS] + [0.0])
                                g_ = 0.55 + 0.45 * noise.noise(Vector((q_ * 0.6, ym * hand, 61.0)))
                                v_ = sh * env * (0.045 + 0.03 * door_) * (0.6 + 0.5 * g_) * (1.0 if y0_ < 4.7 else 0.8)
                                row_.append((0.0, 0.0, v_))
                            vals.append(row_)
                        on_deck(lines_, vals)
                        deck_laid.append((x0, x1, min(hand * y0_, hand * y1_), max(hand * y0_, hand * y1_)))
                    x = x0 - rng.uniform(0.2, 0.8)
        # rings of rust at the feet of her bollards, fairleads, vents, hatches, K-guns and lockers, a short weep from
        # some of them running outboard with the deck's camber; none where the waterway's rust is, nor in a passage
        for fx_, fy_, fr_, fs_ in sorted(feet, key=lambda t: -t[0]):
            if HX1 - 0.3 < fx_ < HX0 + 0.3 and abs(fy_) < HH + 1.9:
                continue                                     # (on the deckhouse's roof, or in a passage)
            if fx_ > F(0.0) - 0.8 or fx_ < XT + 0.4 or abs(fx_ - BX) < 1.5:
                continue
            ey = edge_y(fx_)
            r0, r1, r2 = fr_ * 0.9, fr_ + 0.07, fr_ + 0.22
            if abs(fy_) + r2 > ey - 0.26:
                continue
            if not deck_free_for(fx_ - r2, fx_ + r2, fy_ - r2, fy_ + r2):
                continue
            nring = 28
            st = min(0.85, 0.45 + fs_ * 0.8) * rng.uniform(0.8, 1.1)
            ph = rng.uniform(0.0, 6.3)
            lines_ = []
            for rr in (r0, r1, r2):
                lines_.append([Vector((fx_ + math.cos(2 * math.pi * k / nring) * rr, fy_ + math.sin(2 * math.pi * k / nring) * rr * (1.0 if fr_ > 0.3 else 1.0), 0.0))
                               for k in range(nring + 1)])
            for ln in lines_:
                for q_ in ln:
                    q_.z = deck_near(q_.x, q_.y)
            vals = []
            for sh in (1.0, 0.55, 0.0):
                vals.append([(st * sh * (0.6 + 0.4 * math.sin(2 * math.pi * k / nring * 2.0 + ph)),
                              st * sh * (0.6 + 0.4 * math.sin(2 * math.pi * k / nring * 2.0 + ph)) * 0.38, 0.0) for k in range(nring + 1)])
            on_deck(lines_, vals)
            deck_laid.append((fx_ - r2, fx_ + r2, fy_ - r2, fy_ + r2))
            if rng.random() < 0.55 and abs(fy_) > 0.6:
                out_ = 1.0 if fy_ > 0 else -1.0
                ya, long_ = fy_ + out_ * (r2 - 0.02), rng.uniform(0.3, 0.8)
                yb = ya + out_ * long_
                if abs(yb) > ey - 0.3:
                    yb = out_ * (ey - 0.3)
                if abs(yb - ya) > 0.2 and deck_free_for(fx_ - 0.12, fx_ + 0.12, min(ya, yb) + 0.02, max(ya, yb)):
                    nw_ = max(3, int(abs(yb - ya) / 0.08) + 1)
                    ys_ = [ya + (yb - ya) * i_ / (nw_ - 1) for i_ in range(nw_)]
                    wd = rng.uniform(0.05, 0.09)
                    lines_ = [[Vector((fx_ + dx * (1.0 - 0.6 * i_ / (nw_ - 1)), q_, deck_near(fx_, q_))) for i_, q_ in enumerate(ys_)] for dx in (wd, 0.0, -wd)]
                    vals = [[(0.0, 0.0, 0.0)] * nw_, [(st * 0.85 * (1.0 - i_ / (nw_ - 1)) ** 0.8, st * 0.25 * (1.0 - i_ / (nw_ - 1)) ** 0.8, 0.0) for i_ in range(nw_)],
                            [(0.0, 0.0, 0.0)] * nw_]
                    on_deck(lines_, vals)
                    deck_laid.append((fx_ - wd, fx_ + wd, min(ya, yb), max(ya, yb)))

    # ---- her weather, point by point
    yard.fire_points.sort(key=lambda q: -q[0])               # (her fire.N run from her bow to her stern)
    S.sockets_common(yard)
    m.info["rust"] = RUST
    m.info.setdefault("file", {})["rust"] = m.info["rust"]
    hull_names = {"hull" + s for s in DE_TONE} | {"seam" + s for s in DE_TONE}
    upper_names = {"upper" + s for s in DE_TONE} | {"door" + s for s in DE_TONE} | {"mast", "gun"}
    FADE = 0.07                                              # (her paint faded toward the salt's pale grey at most so far:
                                                             #  on Navy Blue about fifteen levels lighter)

    def weather(p, n_, paint, part):
        if paint.endswith(Model.ON):
            paint = paint[:-len(Model.ON)]
        k = _key(p)
        salt = 0.0
        seed = 3.1 if p.y >= 0 else 7.7
        if paint == "boot":
            wear, soot = 0.02, 0.2
            if n_[0] < -0.9:
                soot = 0.12
        elif paint in hull_names:
            # (broad dinginess, more toward her bow and her waterline, and the dark band where the sea washes her,
            #  mostly soot: wet dark paint, never red; over it her coat faded in broad patches (`de_fade`))
            zd = max(h.deck_z(p.x), 0.5)
            up = min(max((p.z - ZB) / max(zd - ZB, 0.3), 0.0), 1.0)
            dim = 0.1 + 0.05 * noise.noise(Vector((p.x * 0.2, p.z * 0.3, seed))) + 0.04 * smooth((p.x - 10.0) / 32.0)
            dim *= 1.0 - 0.4 * up
            band = band_at(p.x, p.z, seed)
            patch = min(1.0, max(0.0, 0.5 + 0.8 * noise.noise(Vector((p.x * 0.3, p.z * 0.6, seed + 21.0)))))
            wear = 0.02 + (0.1 + 0.04 * patch - 0.02) * band
            soot = dim + (0.52 - 0.06 * patch - dim) * min(1.0, band * 1.3)
            if p.z < ZB + 0.02:
                wear = min(wear, 0.03)
            if p.z > zd - 0.12 and abs(p.y) > 0.3:          # (the deck's edge: a thin dark line of grime where the water runs)
                g = 0.5 + 0.5 * noise.noise(Vector((p.x * 0.35, seed, 41.0)))
                soot = max(soot, 0.16 + 0.12 * g)
                wear = max(wear, 0.05 + 0.1 * g)
            salt = FADE * de_fade(p.x, p.z, PORT if p.y >= 0 else STBD) * (1.0 - min(1.0, band * 1.5))
            salt *= 1.0 - 0.85 * min(1.0, stains.get(k, 0.0))  # (a weep runs over the faded coat: its rust is not bleached)
            wear = max(wear, stains.get(k, 0.0))
            soot = max(soot, dark.get(k, 0.0))
            salt = min(0.9, salt + pale.get(k, 0.0))
        elif paint == "antifoul":
            wear = 0.12 * max(0.0, noise.noise(Vector((p.x * 0.2, p.y * 0.5, p.z * 0.5))))
            soot = 0.0
        elif paint in ("deck", "deck_seam"):
            # (a worked deck: broad darker patches where her men and their gear stand most; salt dried on it in broad
            #  pale patches, most on her forecastle and her fantail, where the sea comes aboard; a faint grime at her
            #  waterways' very edge. Rust lies on it only where a ribbon carries it: the first review found a rust laid on
            #  her deck's points along her waterways spread over her whole side passages, a tan walkway)
            pt = smooth((noise.noise(Vector((p.x * 0.11, p.y * 0.2, 3.0))) + 0.12) / 0.45)
            soot = 0.03 + 0.03 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.3, p.y * 0.3, 0.0)))) + 0.1 * pt
            wear = 0.025 * max(0.0, noise.noise(Vector((p.x * 0.15, p.y * 0.12, 1.7))))
            salt = 0.09 + 0.07 * noise.noise(Vector((p.x * 0.1, p.y * 0.12, 5.0))) - 0.05 * pt
            ends = max(smooth((p.x - F(0.28)) / 6.0), smooth((F(0.8) - p.x) / 5.0))
            sp = smooth((noise.noise(Vector((p.x * 0.19, p.y * 0.3, 9.0))) + 0.08) / 0.42)
            salt += ends * 0.13 * sp
            if abs(p.y) > half_near(p.x) - 0.08 and p.z < h.deck_z(p.x) + 0.1:
                g = 0.5 + 0.5 * noise.noise(Vector((p.x * 0.35, seed, 43.0)))
                soot = max(soot, 0.08 + 0.08 * g)
            if p.z > Z1 + 0.5:                              # (her upper decks see less of the sea)
                salt *= 0.6
            wear = max(wear, stains.get(k, 0.0))
            soot = max(soot, dark.get(k, 0.0))
            salt = (salt + pale.get(k, 0.0)) * (1.0 - 0.9 * min(1.0, stains.get(k, 0.0)))   # (rust is not bleached by the salt round it)
        else:
            # (her houses and fittings: broad, for the same reason as her side; grime at the foot of every wall where it
            #  meets a deck, over its lowest 0.3 m; salt in faint broad patches on her upper works)
            soot = 0.035 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.07, p.y * 0.1, p.z * 0.1))))
            wear = 0.03 + 0.03 * noise.noise(Vector((p.x * 0.07, p.y * 0.1, p.z * 0.1 + 9.0)))
            if paint in upper_names:
                salt = max(0.0, 0.08 * noise.noise(Vector((p.x * 0.15, p.z * 0.4, seed + 3.0))))
            if abs(n_[2]) < 0.5 and paint not in ("glass", "black", "brass", "brass_dull", "lens"):
                floors = [deck_near(p.x, p.y)] + ([Z1] if abs(p.y) < HH + 0.2 and HX1 < p.x < HX0 else []) + ([Z2] if PA - 2.6 < p.x < OF + 0.1 else [])
                dzl = min((p.z - f_ for f_ in floors if p.z - f_ > -0.1), default=9.0)
                if -0.1 < dzl < 0.3:
                    gr = 0.75 + 0.25 * noise.noise(Vector((p.x * 0.9, p.y * 0.9, 23.0)))
                    soot = max(soot, 0.15 * gr * (1.0 - max(dzl, 0.0) / 0.3) ** 1.3)
                    wear = max(wear, 0.06 * gr * (1.0 - max(dzl, 0.0) / 0.3) ** 2)
            wear, soot, salt = max(wear, stains.get(k, 0.0)), max(soot, dark.get(k, 0.0)), max(salt, pale.get(k, 0.0))
        return wear, soot, salt
    m.weather = weather
    S.clips_for_ship(m, yard, mains, "destroyer")

    # ---- her coats and her fittings by the month (her file's `schemes` and `fits`; README, "Decks by the month"):
    # Measure 21 Navy Blue as she came to sea in 1943, the Measure 32 dazzle through 1944, Measure 21 again from 1945
    # (her own paint); the Foxer reel at her stern from late 1943
    if usa:
        def coat(colours):
            colours = {k_: v_ for k_, v_ in colours.items() if k_ in m.paints}
            for k_ in list(colours):
                if k_ + Model.ON in m.paints:
                    colours[k_ + Model.ON] = colours[k_]
            return colours
        m.info.setdefault("file", {})["schemes"] = [
            {"from": "1943-04", "name": "Measure 21: Navy Blue on every upright surface, Deck Blue on every horizontal one", "colours": coat(dict(DE_M21))},
            {"from": "1944-01", "name": "Measure 32 dazzle (our own pattern): Dull Black, Ocean Gray and Light Gray, unlike port and starboard", "colours": coat(dict(DE_M32))},
            {"from": "1945-01", "name": "Measure 21 again (the Pacific's answer to the suicide aircraft)", "colours": coat(dict(DE_M21))},
            {"from": "1945-09", "name": "Measure 13: Haze Gray all over, the war over", "colours": coat(dict(DE_M13))}]
        m.info["file"]["year"] = 1943
        m.info["file"]["year_note"] = "first commissioned 1943-04; before then show Destroyer_USA (her `models`)"
        m.info["file"]["models"] = [{"model": "Destroyer_USA"}, {"from": "1943-04", "model": "Escort_USA"}]
        m.info["file"]["fits"] = [{"part": "foxer", "from": "1943-10", "name": "the Foxer noise-maker's reel at her stern"},
                                  {"part": "radar.2", "from": "1944-01", "name": "the SA air-search aerial at the masthead"}]
        m.info["file"]["number"] = DE_NUMBER

    # ---- her own clips: a spread of torpedoes to either side, a pattern of depth charges, a Hedgehog salvo
    for side, sgn in (("port", -1.0), ("starboard", 1.0)):
        tracks, events = [], []
        for i, tn_ in enumerate(tubes):
            tracks.append({"part": tn_, "turn": [[0.0, 0.0], [2.6, 90.0 * sgn], [2.6 + 0.5 * 3 + 1.0, 90.0 * sgn], [2.6 + 0.5 * 3 + 3.6, 0.0]]})
            for k in range(3):
                events.append({"t": round(2.8 + k * 0.5, 2), "fx": "torpedo_launch", "socket": f"torpedo.{tn_}.{k + 1}", "cue": "torpedo_launch" if k == 0 else ""})
        long = max(tr["turn"][-1][0] for tr in tracks)
        m.clips[f"torpedoes.{side}"] = {"long": long, "loop": False, "about": f"she fires her torpedoes to {side}: the tubes train out, each fish leaves with a puff and splashes in, the tubes train back",
                                        "tracks": tracks, "events": events}
    ev = []
    for t_, sock, cue in ((0.0, "depth.1", "depth_charge_roll"), (0.3, "depth.2", None),
                          (0.6, "depth.thrower.port", "depth_charge_thrower"), (0.6, "depth.thrower.starboard", None),
                          (1.1, "depth.thrower.port.2", None), (1.1, "depth.thrower.starboard.2", None),
                          (1.6, "depth.1", "depth_charge_roll"), (1.9, "depth.2", None),
                          (2.2, "depth.thrower.port.3", "depth_charge_thrower"), (2.2, "depth.thrower.starboard.3", None),
                          (2.8, "depth.thrower.port.4", None), (2.8, "depth.thrower.starboard.4", None),
                          (3.4, "depth.1", None), (4.2, "depth.2", "depth_charge_roll")):
        e_ = {"t": t_, "fx": "depth_charge", "socket": sock}
        if cue:
            e_["cue"] = cue
        ev.append(e_)
    for t_ in (6.0, 6.7, 7.6):
        ev.append({"t": t_, "fx": "depth_charge_burst", "socket": "wake.stern", "cue": "depth_charge"})
    m.clips["depth_charges"] = {"long": 9.0, "loop": False, "about": "a fourteen-charge pattern: charges roll off both tracks over the stern, the eight "
                                                                    "K-guns fire in pairs, one each side; the sea heaves white astern some seconds after",
                                "tracks": [], "events": ev}
    ev = [{"t": 0.0, "fx": "gun_smoke", "socket": "hedgehog", "cue": "depth_charge_thrower"}]
    for k_ in range(6):
        ev.append({"t": 0.25 * k_, "fx": "muzzle_flash_small", "socket": "hedgehog"})
    m.clips["hedgehog"] = {"long": 2.0, "loop": False, "about": "the Hedgehog fires: its twenty-four bombs leave the spigots in a ripple, row by row, "
                                                                "in under a second and a half (no charge leaves her stern; the bombs burst only on a hit)",
                           "tracks": [], "events": ev}
    return m, yard


BUILDERS.update({
    "Corvette_UK": lambda fine: corvette("UK", fine),
    "Corvette": lambda fine: corvette("PLAIN", fine),
    "Frigate_UK": lambda fine: frigate("UK", fine),
    "Frigate": lambda fine: frigate("PLAIN", fine),
    "Escort_USA": lambda fine: destroyer_escort("USA", fine),
    "Escort": lambda fine: destroyer_escort("PLAIN", fine),
})


# ---- the kaibokan (Type D escort ship) ---------------------------------------------------------------------------
# Japan's mass-built convoy escort of 1944-45, the answer to the American submarines: a small, plain, welded ship of
# 69.5 m by 8.6 built in a few months. Our own model of the as-built 1944 ship from the historian's measurements of
# the class: a high forecastle with a hard knuckle at the bow and a straight raked stem; a single 12 cm high-angle gun
# on its platform behind a box shield forward, a breakwater, a raised tub with a triple 25 mm before a squared-off
# bridge; a tripod foremast carrying the Type 22 surface radar's two horns; one upright oval funnel on a long low
# casing with the boats turned out abreast it, a second triple 25 mm aft of it; a pole mainmast with the Type 13 air
# warning ladder; an after deckhouse and the second 12 cm gun, bare, on a bandstand facing aft; and a low quarterdeck
# crowded with twelve Type 3 depth-charge throwers in two staggered rows each side, their ready racks, and the stern
# chutes. Her sheer is straight lines, her sides upright, her stern a flat transom: a ship drawn for quick building.
# All dimensions from the stem head: F(f) = (0.5 - f) * 69.5.

KB_NUMBER = "46"                                             # (an even number, as the Type D boats had; our own)


def _kb_lin(pts, x):
    """A line through a table of (x, value) pairs sorted by x: straight between them, level beyond its ends."""
    if x <= pts[0][0]:
        return pts[0][1]
    for (x0, v0), (x1, v1) in zip(pts, pts[1:]):
        if x <= x1:
            return v0 + (v1 - v0) * (x - x0) / (x1 - x0)
    return pts[-1][1]


class KaibokanHull(EscortHull):
    """The kaibokan's hull: a forecastle to 0.37 of her length, its deck 2.0 m over her main deck, her sheer in straight
    lines (her main deck falling straight from 2.3 m at the break to 1.8 at her transom; her forecastle rising straight
    from 4.3 m at the break to 4.65 at 0.06 of her length, and more steeply to 5.0 at the stem head), upright sides with
    a hard bilge, a straight raked stem, and a hard knuckle 0.8 m under the forecastle's edge from the stem back to
    0.12 of her length (`knuckle`, `knuckle_to`; `knuckle_in`: how far the knuckle stands inboard of a fair flare, so
    that the strake above it flares out the harder). Her run rises to a shallow flat transom over her single screw
    (`rise_to`: the transom's draught). Her side is laid by height (`WhalerHull`), one of its rows on the knuckle."""
    MAIN = ((-34.75, 1.8), (8.6, 2.3))
    FOCSLE = ((8.6, 4.3), (30.58, 4.65), (34.75, 5.0))

    def __init__(self, *a, knuckle=0.8, knuckle_to=26.4, knuckle_in=0.3, rise_to=0.45, **kw):
        super().__init__(*a, **kw)
        self.knuckle, self.knuckle_to, self.knuckle_in, self.rise_to = knuckle, knuckle_to, knuckle_in, rise_to

    def deck_z(self, x):
        return _kb_lin(self.FOCSLE if x > self.step_at else self.MAIN, x)

    def half_water(self, u):
        d = self.beam(u)
        if u > 0.2:
            d *= lerp(1.0, self.wl_fore, smooth((u - 0.2) / 0.8))
            if u >= 0.97:
                d *= max(0.0, (1.0 - u) / 0.03) ** 0.5
        elif u < -0.5:
            d *= lerp(1.0, 0.92, smooth((-u - 0.5) / 0.5))
        return d

    def keel(self, u):
        t = self.T
        if u < -0.5:
            t = lerp(self.T, self.rise_to, smooth((-u - 0.5) / 0.34))
        if u > 0.8:
            t *= 1.0 - self.forefoot * ((u - 0.8) / 0.2) ** 2
        return max(t, 0.3)

    def point(self, u, where, hand=PORT):
        if where <= 0.0:
            return Hull.point(self, u, where, hand)
        x = self.frame_x(u)
        ln = self.lean(u)
        xs = x + ln
        zd = self.deck_z(xs)
        hw, hd = max(self.half_water(u), 0.12), max(self.half_deck(u), 0.12)
        z = zd * where
        px = x + ln * where ** self.stem_pow
        if xs <= self.step_at:
            return Vector((px, hand * (hw + (hd - hw) * where), z))
        fl = lerp(1.0, 1.0 + 1.6 * self.flare, smooth((u - 0.15) / 0.6)) if u > 0.15 else 1.0
        top = lerp(zd - self.step, zd, smooth((xs - self.step_at) / self.blend))

        def yn(zz):
            return hw + (hd - hw) * min(max(zz, 0.0) / top, 1.0) ** fl
        y = yn(z)
        s = smooth((xs - self.knuckle_to) / 4.0)
        if s > 0.0:
            kin = self.knuckle_in * min(1.0, hd / 1.6)
            zk = zd - self.knuckle
            yk = max(yn(zk) - kin, hw + 0.25 * (yn(zk) - hw))
            yk_ = hw + (yk - hw) * (z / zk) ** fl if z <= zk else yk + (hd - yk) * (z - zk) / self.knuckle
            y = lerp(y, yk_, s)
        return Vector((px, hand * y, z))


class _KbInPart:
    """A yard that lays everything in one part (for a fitting that came later and has a part of its own)."""

    def __init__(self, yard, part):
        self.yard, self.m, self.h, self.part = yard, yard.m, yard.h, part

    def on(self, x):
        self.m.use(self.part)
        return self.m

    def half(self, x):
        return self.part


def kb_tub(m, at, r, high, fine, paint="upper", stiff=8):
    """A light gun's tub: a round splinter wall `high` over its floor, a rolled lip round its top, stiffeners inside."""
    from ships import hoop
    at = Vector(at)
    m.tub(at, r, high, paint, wall=0.05, sides=36 if fine else 10, floor="deck")
    if fine:
        hoop(m, at + Z * high, Z, r - 0.02, 0.035, paint, sides=36)
        for k in range(stiff):
            a_ = 2 * math.pi * (k + 0.5) / stiff
            m.box(at + Vector((math.cos(a_) * (r - 0.09), math.sin(a_) * (r - 0.09), high * 0.5)), (0.05, 0.1, high - 0.08), paint,
                  yaw=math.degrees(a_))


def kb_triple25(yard, x, y, z, facing=0.0, lift=15.0, guns=3):
    """A triple 25 mm Type 96 (the historian, 2026-11-25): a pedestal 1 m high on a bolted foot, the carriage's turntable
    and its two side brackets up to the trunnions, one cradle across them carrying the three guns side by side 0.28 m
    apart (the mount 1.9 m across), each a receiver with its 15-round box magazine standing on top (never a drum), a
    barrel 1.5 m long with its conical flash hider and the recoil spring's casing under it; the layer's seat on the
    left and the trainer's on the right, each with his handwheels and his ring sight 0.3 m across. Gives aa.N.
    `guns` 2: the twin mount of the same family (`kb_twin25`), its two guns 0.3 m apart. Painted with her, a little
    darker than her grey (`aa_gun`), only the bores dark (the review of 2026-11-25: in steel and black, from above they
    read as black studs in grey cups)."""
    from ships import hoop
    m = yard.on(x)
    fine = m.fine
    gp = "aa_gun" if "aa_gun" in m.paints else "steel"
    a, e = math.radians(facing), math.radians(lift)
    flat = Vector((math.cos(a), math.sin(a), 0.0))
    side = Vector((-math.sin(a), math.cos(a), 0.0))         # (the gun's left)
    f = (flat * math.cos(e) + Z * math.sin(e)).normalized()
    up = f.cross(side).normalized()
    sd = 20 if fine else 6
    base = Vector((x, y, z))
    offs = (-0.28, 0.0, 0.28) if guns == 3 else (-0.15, 0.15)
    sb = 0.66 if guns == 3 else 0.52                         # (the side brackets)
    m.lathe(base, Z, [(0.0, 0.46), (0.05, 0.46), (0.09, 0.32), (0.16, 0.27), (0.62, 0.21), (0.7, 0.3), (0.78, 0.3)], "upper", sd)
    if fine:
        for k in range(8):
            a_ = 2 * math.pi * (k + 0.5) / 8
            m.lathe(base + Vector((math.cos(a_) * 0.4, math.sin(a_) * 0.4, 0.05)), Z, [(0.0, 0.025), (0.015, 0.025), (0.028, 0.01)], "upper", 6)
    m.lathe(base + Z * 0.78, Z, [(0.0, 0.5), (0.07, 0.5), (0.09, 0.44)], "upper", sd)          # (the carriage's turntable)
    c = base + Z * 1.05                                      # (the trunnions)
    for s in (-1, 1):
        if fine:
            eased_box(m, base + Z * 0.95 + side * s * sb, flat, Z, (0.52, 0.07, 0.36), "upper", r=0.015, bevel=0.01)
            m.lathe(c + side * s * (sb - 0.04), side * s, [(0.0, 0.085), (0.06, 0.085), (0.08, 0.06)], "upper", 12)
        else:
            m.box(base + Z * 0.95 + side * s * sb, (0.52, 0.07, 0.36), "upper", yaw=facing)
    cw = 1.25 if guns == 3 else 0.95
    if fine:
        eased_box(m, c, side, up, (cw, 0.34, 0.2), "upper", r=0.03, bevel=0.02)                     # (the cradle)
    else:
        m.box(c, (0.34, cw, 0.2), "upper", yaw=facing, pitch=lift)
    for k in offs:
        g = c + side * k + up * 0.13
        if fine:
            eased_box(m, g - f * 0.12, f, up, (0.74, 0.12, 0.17), gp, r=0.02, bevel=0.015)        # (the receiver)
        else:
            m.box(g - f * 0.12, (0.74, 0.12, 0.17), gp, yaw=facing, pitch=lift)
        m.rod(g + f * 0.25, g + f * 1.52, 0.024, gp, rb=0.021, sides=10 if fine else 4)          # (the barrel)
        m.lathe(g + f * 1.48, f, [(0.0, 0.027), (0.18, 0.056)], gp, 10 if fine else 4, caps=(False, False))     # (the flash hider)
        m.disc(g + f * 1.655, f, 0.05, "black", 10 if fine else 4)
        if fine:
            m.rod(g + f * 0.22 - up * 0.08, g + f * 0.72 - up * 0.08, 0.034, gp, sides=8)       # (the recoil spring's casing)
            mag = g - f * 0.1 + up * 0.25
            eased_box(m, mag, (f - up * 0.14).normalized(), up, (0.25, 0.07, 0.3), gp, r=0.01, bevel=0.01)   # (the box magazine)
    if fine:
        for s in (-1, 1):                                    # (the layer on the left, the trainer on the right)
            arm0 = base + Z * 0.86 + side * s * (sb - 0.04)
            seat = base - flat * 0.42 + side * s * (sb + 0.26) + Z * 0.68
            m.rod(arm0, seat - Z * 0.03, 0.03, "upper", sides=6)
            m.box(seat, (0.32, 0.3, 0.05), "upper", yaw=facing)
            m.box(seat - flat * 0.16 + Z * 0.2, (0.05, 0.3, 0.34), "upper", yaw=facing)
            m.box(base - flat * 0.1 + side * s * (sb + 0.29) + Z * 0.22, (0.36, 0.22, 0.04), "upper", yaw=facing)     # (his footrest)
            m.rod(base - flat * 0.1 + side * s * (sb + 0.29) + Z * 0.22, arm0 - Z * 0.3, 0.025, "upper", sides=5)
            w = c - f * 0.3 + side * s * (sb + 0.16) - up * 0.12
            hoop(m, w, side, 0.13, 0.012, gp, sides=14)                                               # (his handwheels)
            m.rod(w, w - side * s * 0.16, 0.016, gp, sides=4)
            sight = c + side * s * (sb - 0.04) + up * 0.42 + f * 0.1
            m.rod(c + side * s * (sb - 0.04) + up * 0.1, sight - up * 0.15, 0.014, gp, sides=4)
            hoop(m, sight, f, 0.15, 0.008, gp, sides=18)
            m.ball(sight + f * 0.55, 0.018, gp, 6, 4)
            m.rod(sight + f * 0.55 - up * 0.02, sight + f * 0.55 - up * 0.2, 0.01, gp, sides=4)
    n = sum(1 for sk in m.sockets if sk["name"].startswith("aa.")) + 1
    m.socket(f"aa.{n}", c + f * 1.7, f, yard.half(x), "a light gun's muzzles: tracer starts here")


def kb_twin25(yard, x, y, z, facing=0.0, lift=15.0):
    """A twin 25 mm Type 96, the older escorts' mount (`Escort_JAP_1943`): the triple's pedestal, carriage and seats, two
    guns 0.3 m apart in a narrower cradle. Gives aa.N."""
    kb_triple25(yard, x, y, z, facing, lift, guns=2)


def kb_dct(m, foot, hand, fine, socket, part, x_axis=X):
    """A Type 3 depth-charge thrower at the deck's edge (the historian): a bolted foot plate, a pedestal 0.4 m high, the
    trunnion block, a short mortar barrel 0.6 m long laid 45 degrees up and out over the side, the arbor's stalk out of
    its mouth and on the arbor's tray a charge (0.45 m across, 0.7 long) lying fore and aft, held by its two horns."""
    p = Vector(foot)
    d = Vector((0.0, hand * 0.7071, 0.7071))
    sd = 16 if fine else 6
    m.box(p + Z * 0.02, (0.62, 0.58, 0.04), "upper")
    m.lathe(p + Z * 0.03, Z, [(0.0, 0.2), (0.06, 0.15), (0.3, 0.12), (0.36, 0.17), (0.4, 0.17)], "upper", sd)
    tr = p + Z * 0.5
    m.box(tr - Z * 0.06, (0.36, 0.3, 0.14), "upper")
    if fine:
        for s in (-1, 1):
            m.lathe(tr + x_axis * s * 0.16, x_axis * s, [(0.0, 0.075), (0.05, 0.075), (0.065, 0.05)], "upper", 10)
            m.rod(p + Z * 0.04 + x_axis * s * 0.25 + Vector((0, hand * 0.2, 0)), tr - Z * 0.1 + x_axis * s * 0.12, 0.025, "upper", sides=5)
    b0 = tr - d * 0.14
    m.lathe(b0, d, [(0.0, 0.1), (0.04, 0.165), (0.13, 0.165), (0.15, 0.145), (0.52, 0.14), (0.55, 0.165), (0.6, 0.165)], "upper", sd)
    mouth = b0 + d * 0.6
    m.disc(mouth + d * 0.002, d, 0.13, "black", sd)
    m.rod(mouth - d * 0.05, mouth + d * 0.22, 0.055, "steel", sides=8)
    roll = -45.0 * hand
    m.box(mouth + d * 0.235, (0.62, 0.34, 0.03), "steel", roll=roll)                                   # (the arbor's tray)
    if fine:
        across = Vector((0.0, hand * 0.7071, -0.7071))
        for s in (-1, 1):
            m.box(mouth + d * 0.3 + across * s * 0.2, (0.5, 0.04, 0.16), "steel", roll=roll)        # (its horns)
    charge(m, mouth + d * 0.475, X, "charge", 14 if fine else 6)
    m.socket(socket, mouth + d * 0.5, d, part, "a depth-charge thrower: the charge leaves on its arbor, out and up over the side")


def kb_rack(m, c, fine):
    """A ready rack of six charges by a pair of throwers: two tiers of three lying athwartships on a frame of angle bar."""
    c = Vector(c)
    for z in (0.3, 0.8):
        for k in (-1, 0, 1):
            charge(m, c + Vector((k * 0.5, 0.0, z)), Y, "charge", 14 if fine else 6)
    for sx in (-0.79, 0.79):
        for sy in (-0.28, 0.28):
            m.box(c + Vector((sx, sy, 0.56)), (0.05, 0.05, 1.12), "upper")
    for z in (0.06, 0.555):
        for sy in (-0.22, 0.22):
            m.box(c + Vector((0.0, sy, z)), (1.63, 0.05, 0.05), "upper")
    if fine:
        m.box(c + Vector((0.0, 0.0, 0.02)), (1.7, 0.66, 0.04), "upper")
        for sy in (-0.3, 0.3):
            m.box(c + Vector((0.0, sy, 1.1)), (1.63, 0.04, 0.04), "upper")


def kb_boat(m, c, long, beam, motor, fine):
    """A ship's boat turned out on her davits at sea: her hull clinker-smooth and grey, her canvas cover laced over her
    gunwale, her rubbing strake, and on the motor cutter her exhaust's stub and her rudder. `c`: the middle of her
    gunwale line."""
    c = Vector(c)
    depth = 0.95 if motor else 0.82
    n = 16 if fine else 6
    ss = (-1.0, -0.85, -0.6, -0.3, 0.0, 0.3, 0.6, 0.85, 1.0) if fine else (-1.0, -0.6, 0.0, 0.6, 1.0)
    rings, tops, cover = [], [], []
    for i in range(n + 1):
        t = -1.0 + 2.0 * i / n
        x = c.x + t * long * 0.5
        if t >= 0.0:
            w = max(0.0, 1.0 - t ** 2.2) ** 0.55
        else:
            w = max(0.0, 1.0 - (-t) ** 3.2) ** 0.5
            if motor:
                w = max(w, 0.5)
        hb = max(beam * 0.5 * w, 0.03)
        top = c.z + 0.16 * t * t + (0.05 * t if t > 0 else 0.0)
        keel = c.z - depth + 0.25 * max(0.0, t) ** 3 + 0.12 * max(0.0, -t) ** 3
        rings.append([Vector((x, c.y + hb * s, top - (top - keel) * (1.0 - abs(s) ** 2.4))) for s in ss])
        tops.append(top)
        cover.append([Vector((x, c.y + hb * 1.02, top + 0.02)), Vector((x, c.y + hb * 0.5, top + 0.2 + 0.02 * w)), Vector((x, c.y, top + 0.26 * min(1.0, w * 1.6))),
                      Vector((x, c.y - hb * 0.5, top + 0.2 + 0.02 * w)), Vector((x, c.y - hb * 1.02, top + 0.02))])
    m.skin(rings, "boat", (True, True), closed=False)
    m.skin(cover, "canvas", (True, True), closed=False)
    if fine:
        for s in (-1, 1):                                    # (the rubbing strake)
            pts = [Vector((r_[-1 if s > 0 else 0].x, r_[-1 if s > 0 else 0].y + s * 0.02, r_[-1 if s > 0 else 0].z - 0.12)) for r_ in rings]
            for a_, b_ in zip(pts, pts[1:]):
                m.rod(a_, b_, 0.035, "boat", sides=6)
        for k in range(1, 5):                                # (the cover's lashings over it)
            r_ = cover[int(n * k / 5)]
            for a_, b_ in zip(r_, r_[1:]):
                m.rod(a_ + Z * 0.01, b_ + Z * 0.01, 0.012, "rope", sides=4)
    if motor:
        xs = c.x - long * 0.5
        m.box((xs + 0.9, c.y, tops[0] + 0.3), (0.9, 0.9, 0.5), "boat")                              # (her steering shelter's coaming)
        m.rod((xs + 1.7, c.y + 0.25, tops[0] + 0.2), (xs + 1.7, c.y + 0.25, tops[0] + 0.75), 0.05, "black", sides=8)   # (her exhaust)
        m.box((xs - 0.1, c.y, c.z - depth * 0.6), (0.4, 0.05, 0.6), "boat")                          # (her rudder)


def kb_ygun(m, foot, fine, part):
    """A Type 94 depth-charge projector, the older escorts' Y-gun (`Escort_JAP_1943`), on her middle line: a bolted foot
    plate, the stem with its powder chamber, and from its head two short barrels 0.7 m long laid 45 degrees up and out
    to either side, each with its arbor's stalk out of its mouth and a charge (0.45 m across, 0.7 long) lying fore and
    aft on the arbor's tray, held by its two horns. Gives `depth.thrower.port` and `depth.thrower.starboard`, so that
    the `depth_charges` clip fires it."""
    p = Vector(foot)
    sd = 16 if fine else 6
    m.box(p + Z * 0.02, (0.95, 0.85, 0.04), "upper")
    if fine:
        for sx in (-0.4, 0.4):
            for sy in (-0.35, 0.35):
                m.lathe(p + Vector((sx, sy, 0.04)), Z, [(0.0, 0.025), (0.015, 0.025), (0.028, 0.01)], "upper", 6)
    m.lathe(p + Z * 0.03, Z, [(0.0, 0.3), (0.06, 0.25), (0.12, 0.2), (0.48, 0.2), (0.55, 0.26), (0.66, 0.26), (0.7, 0.2)], "upper", sd)
    head = p + Z * 0.62
    if fine:
        eased_box(m, head, X, Z, (0.46, 0.46, 0.3), "upper", r=0.05, bevel=0.03)
        m.rod(head + X * 0.23 + Z * 0.05, head + X * 0.33 + Z * 0.05, 0.05, "steel", sides=8)       # (the firing lock)
    for hand, side_ in ((PORT, "port"), (STBD, "starboard")):
        d = Vector((0.0, hand * 0.7071, 0.7071))
        b0 = head + d * 0.08
        m.lathe(b0, d, [(0.0, 0.15), (0.04, 0.17), (0.12, 0.17), (0.14, 0.15), (0.62, 0.145), (0.65, 0.17), (0.7, 0.17)], "upper", sd)
        mouth = b0 + d * 0.7
        m.disc(mouth + d * 0.002, d, 0.13, "black", sd)
        m.rod(mouth - d * 0.05, mouth + d * 0.22, 0.055, "steel", sides=8)
        roll = -45.0 * hand
        m.box(mouth + d * 0.235, (0.62, 0.34, 0.03), "steel", roll=roll)                               # (the arbor's tray)
        if fine:
            across = Vector((0.0, hand * 0.7071, -0.7071))
            for s in (-1, 1):
                m.box(mouth + d * 0.3 + across * s * 0.2, (0.5, 0.04, 0.16), "steel", roll=roll)    # (its horns)
        charge(m, mouth + d * 0.475, X, "charge", 14 if fine else 6)
        m.socket(f"depth.thrower.{side_}", mouth + d * 0.5, d, part, "the Y-gun: a charge leaves on its arbor, out and up over the side")


def kb_winch(m, at, fine):
    """The minesweeping winch (`Escort_JAP_1943`): a bed on the deck, two side frames carrying the drum (0.7 m across,
    0.9 long) wound with its sweep wire, the drum's brake band and lever, and the motor's casing at one end."""
    c = Vector(at)
    sd = 20 if fine else 8
    m.box(c + Z * 0.04, (1.3, 1.3, 0.08), "gear")
    for s in (-1, 1):
        m.box(c + Vector((0.0, s * 0.5, 0.42)), (0.7, 0.08, 0.72), "gear")
    m.lathe(c + Vector((0.0, -0.46, 0.55)), Y, [(0.0, 0.38), (0.05, 0.38), (0.06, 0.3), (0.86, 0.3), (0.87, 0.38), (0.92, 0.38)], "gear", sd)
    m.lathe(c + Vector((0.0, -0.4, 0.55)), Y, [(0.0, 0.31), (0.8, 0.31)], "rope", sd, caps=(False, False))      # (its wire)
    m.rod(c + Vector((0.0, -0.62, 0.55)), c + Vector((0.0, 0.62, 0.55)), 0.06, "steel", sides=10 if fine else 4)
    eased_box(m, c + Vector((-0.1, 0.9, 0.42)), Y, Z, (0.55, 0.5, 0.6), "gear", r=0.05, bevel=0.03) if fine else m.box(c + Vector((-0.1, 0.9, 0.42)), (0.5, 0.55, 0.6), "gear")
    if fine:
        m.rod(c + Vector((0.45, -0.4, 0.1)), c + Vector((0.45, -0.4, 0.95)), 0.03, "steel", sides=6)        # (the brake's lever)
        m.ball(c + Vector((0.45, -0.4, 0.97)), 0.045, "black", 8, 4)
        m.box(c + Vector((0.42, 0.0, 0.25)), (0.06, 0.9, 0.06), "steel")


def kb_paravane(m, at, fine):
    """A paravane on its deck chocks (`Escort_JAP_1943`): a torpedo-shaped body 2 m long and 0.36 m across, nose
    forward, its broad hydroplane over its middle and its tail fins, painted with her."""
    c = Vector(at) + Z * 0.42
    sd = 16 if fine else 6
    m.lathe(c - X * 1.0, X, [(0.0, 0.04), (0.08, 0.1), (0.25, 0.16), (0.5, 0.18), (1.5, 0.18), (1.85, 0.12), (2.0, 0.05)], "gun", sd)
    plate(m, [c + Vector((0.45, -0.62, 0.2)), c + Vector((0.45, 0.62, 0.2)), c + Vector((-0.25, 0.62, 0.2)), c + Vector((-0.25, -0.62, 0.2))], 0.03, "gun")
    m.box(c + Vector((0.1, 0.0, 0.1)), (0.5, 0.05, 0.2), "gun")
    for a_ in (0.0, 90.0):
        r_ = math.radians(a_)
        plate(m, [c + Vector((-0.65, math.cos(r_) * 0.16, math.sin(r_) * 0.16)), c + Vector((-0.95, math.cos(r_) * 0.3, math.sin(r_) * 0.3)),
                  c + Vector((-0.95, -math.cos(r_) * 0.3, -math.sin(r_) * 0.3)), c + Vector((-0.65, -math.cos(r_) * 0.16, -math.sin(r_) * 0.16))], 0.02, "gun")
    for dx in (-0.55, 0.55):                                 # (its chocks)
        m.box(c + Vector((dx, 0.0, -0.3)), (0.12, 0.5, 0.24), "upper")
        if fine:
            m.rod(c + Vector((dx, -0.22, -0.3)), c + Vector((dx, -0.05, 0.2)), 0.012, "rope", sides=4)
            m.rod(c + Vector((dx, 0.22, -0.3)), c + Vector((dx, 0.05, 0.2)), 0.012, "rope", sides=4)


def kaibokan(tag="JAP", fine=True, year=1944):
    """A Type D escort ship (kaibokan), 69.5 m by 8.6 (see the notes above `KB_NUMBER`). `year` before 1944 gives the
    stand-in for the battles before the Type D came (`Escort_JAP_1943`): the same hull and both 12 cm guns with the older
    escorts' fit (the review of 2026-11-25: nothing covered 1939-43): no radar, twin 25 mm in the two tubs, one Type 94
    Y-gun on her quarterdeck and one stern chute, charges in racks along the after deckhouse, a minesweeping winch and
    two paravanes; no number on her bows."""
    S, MER = _pieces()
    from ships import hoop
    jap = tag == "JAP"
    early = year < 1944
    HULL = "5C6266"
    paints = livery("JAP", "destroyer")
    # (the review of 2026-11-25: the canvas read cream from the battle camera and the boats' covers were the brightest
    #  things on her: weathered grey-khaki, as the corvette's; the compass bridge's floor read as a black pit: its lino a
    #  little lighter and most of it under wooden grating; the depth charges and the 25 mm guns read as black studs from
    #  above: painted grey, a little darker than her own, only their bores dark)
    paints.update({"hull": HULL, "upper": HULL, "gun": HULL, "mast": HULL, "deck": "4A4F52", "boot": "1E1E1E", "antifoul": "6B2F26",
                   "funnel_top": "1A1A1A", "black": "151515", "canvas": "6B6A5E", "lino": "6A4A3C", "planks": "8A7A5E", "pennant": "E8E8E2",
                   "charge": "50565A", "gear": "3C4144", "steel": "33373A", "bright": "8E9194", "chain": "2B2826", "anchor": "2C2725",
                   "glass": "1B2A33", "lens": "26343C", "rubber": "232323", "brass_dull": "6E5A3A", "boat": "666D71", "rope": "3A3630",
                   "insulator": "7A6A58", "radar": "596064", "roof": "4A4F52"})
    paints["deck_seam"] = _dark(paints["deck"], 0.8)
    paints["seam"] = _dark(HULL, 0.88)
    paints["hseam"] = _dark(HULL, 0.8)                       # (her houses' welded butts and belts: a little darker, or they do not show)
    paints["door"] = _dark(HULL, 0.84)
    paints["aa_gun"] = _dark(HULL, 0.8)                      # (her 25 mm guns, painted with her)
    name, title = (("Escort_JAP_1943", "Escort ship (kaibokan), Japanese layout, the fit before 1944 (our own model)") if early
                   else ("Escort_JAP", "Escort ship (kaibokan), Japanese layout (our own model)"))
    m = Model(name, title, "ship", paints, fine)
    L = 69.5

    def F(f):                                                # (a place along her as a share of her length from the stem head)
        return (0.5 - f) * L
    KS = 1.0 - 0.8 / 2.06                                    # (the knuckle's row: 0.8 m under the forecastle's edge)
    lines = dict(L=L, B=8.5, D=2.3, T=3.05, step_at=8.6, step=2.0, rake=2.3, counter=0.0, stern="transom", flare=0.15, fine=1.7, full=0.74,
                 bilge=7.0, wl_fore=0.84, transom=0.75)
    lower = (0.12, 0.25, 0.37, 0.48, 0.58, 0.67, 0.75, 0.82, 0.88, 0.93, 0.97) if fine else (0.5, 0.9)
    upper = (0.22, 0.42, KS, 0.8, 0.9, 1.0) if fine else (KS, 1.0)
    h = KaibokanHull(**lines, trim=0.0, forefoot=0.4, boot_top=0.35, lower=lower, upper=upper, crowd=0.06, blend=6.0, stem_pow=1.0,
                     fore_body=0.3, aft_body=-0.55)
    ZB = h.boot_top
    BX = -2.6                                                # (her back breaks abaft her funnel)
    yard = Yard(m, h, break_x=BX)
    yard.soot_at, yard.rust_at = [], []
    FRAMES = 140 if fine else 44
    f0 = len(m.faces)
    yard.hull("deck", frames=FRAMES)
    us = hull_frames(h, FRAMES, BX)
    XT = h.frame_x(-1.0)                                     # (her transom)
    # ---- her transom: `Yard.hull` closes her stern with one fan; a flat transom wants a face of its own, laid in rows
    # across her at the heights of her side's own points, so that her boot topping runs on across it
    keep = [i for i in range(len(m.faces)) if not (i >= f0 and len(m.faces[i]) == 3 and all(abs(m.verts[j].x - XT) < 1e-3 for j in m.faces[i]))]
    for nm_ in ("faces", "fpaint", "fpart", "fsmooth", "fcoat"):
        setattr(m, nm_, [getattr(m, nm_)[i] for i in keep])
    used_ = {j for f_ in m.faces for j in f_}
    keepv = [j for j in range(len(m.verts)) if j in used_]
    if len(keepv) < len(m.verts):
        at_ = {j: k for k, j in enumerate(keepv)}
        for nm_ in ("verts", "vcoat", "vblend", "vsoot"):
            setattr(m, nm_, [getattr(m, nm_)[j] for j in keepv])
        m.faces = [tuple(at_[j] for j in f_) for f_ in m.faces]
        m.lying = {at_[j]: v for j, v in m.lying.items() if j in at_}
    below = [-1.0, -0.86, -0.68, -0.48, -0.3, -0.16] if fine else [-1.0, -0.7, -0.35]
    ring_p = [h.point(-1.0, w, PORT) for w in below + list(h.shares(-1.0))]
    cols_ = 8 if fine else 2
    m.use("aft")
    for a_, b_ in zip(ring_p, ring_p[1:]):
        za = (a_.z + b_.z) * 0.5
        paint_ = "antifoul" if za < EscortHull.BOOT_FOOT else ("boot" if za < ZB else "hull")
        verts_ = []
        for c in range(cols_ + 1):
            s_ = 1.0 - 2.0 * c / cols_
            verts_ += [Vector((XT, a_.y * s_, a_.z)), Vector((XT, b_.y * s_, b_.z))]
        m.add(verts_, [(2 * c, 2 * c + 1, 2 * c + 3, 2 * c + 2) for c in range(cols_)], paint_, False, lambda q: -X)
    f1 = len(m.faces)
    # (her side's faces: the boot topping from 0.6 m under her waterline to 0.35 over it, the red under it, her grey over
    #  it; the strip along the deck's edge, her waterway, is a horizontal surface and steel deck)
    side_i = {m.paint_at[k_] for k_ in ("hull", "boot", "antifoul")}
    for i in range(f0, f1):
        if i >= len(m.faces) or m.fpaint[i] not in side_i:
            continue
        vs = [m.verts[j] for j in m.faces[i]]
        mid = sum(vs, Vector()) / len(vs)
        nrm = (vs[1] - vs[0]).cross(vs[2] - vs[0])
        if len(vs) > 3:
            nrm += (vs[2] - vs[0]).cross(vs[3] - vs[0])
        if nrm.length > 1e-12 and abs(nrm.normalized().z) > 0.8 and mid.z > 1.5:
            m.fpaint[i] = m.paint_at["deck"]
        elif min(v.z for v in vs) >= ZB - 0.01:
            m.fpaint[i] = m.paint_at["hull"]
        elif mid.z > EscortHull.BOOT_FOOT:
            m.fpaint[i] = m.paint_at["boot"]
        else:
            m.fpaint[i] = m.paint_at["antifoul"]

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

    def deck_at(x, y):
        """Her deck's height at a place on it, its camber and all (as `Yard.hull` lays it)."""
        e = h.point(uw(x, h.deck_z(x))[0], 1.0, PORT)
        half = max(e.y - 0.35, e.y * 0.5)
        t = min(abs(y) / half, 1.0)
        return e.z + 0.02 + 0.22 * (1.0 - t * t) * min(1.0, half / 4.0)
    half_cache = {}

    def half_near(x):
        k_ = int(math.floor(x * 4.0))
        if k_ not in half_cache:
            half_cache[k_] = h.half_at((k_ + 0.5) / 4.0)
        return half_cache[k_]

    def deck_near(x, y):
        half = max(half_near(x) - 0.35, 0.5)
        t = min(abs(y) / half, 1.0)
        return h.deck_z(x) + 0.02 + 0.22 * (1.0 - t * t) * min(1.0, half / 4.0)

    feet = []                                                # (what stands on her decks: (x, y, r, strength))
    pre_wear = {}
    holes = []                                               # (scuttles and hawse holes in her side: (x, z, hand))
    blocks = []                                              # (what covers her deck: (x0, x1, y0, y1))
    mains = []

    # ---- small pieces of her own -------------------------------------------------------------------------------
    def dhouse(x0, x1, half, ztop, foot=None, r=0.3, steps=3, square=(False, False), part=None, every=1.1, top="deck",
               rows_=(0.0, 0.12, 0.35, 0.65, 1.0), paint="upper", y=0.0):
        """A deckhouse whose walls are a net of points (rows up it, a column every `every` metres along it), so that the
        grime at its foot is laid finely; its foot follows the deck under it. Returns its plan."""
        mm = m.use(part) if part else yard.on((x0 + x1) * 0.5)
        plan = Model.round_rect(x0, x1, y - half, y + half, r, steps if fine else 1)
        if (square[0] or square[1]) and len(plan) > 4:
            n_ = (steps if fine else 1) + 1
            fore, rear = max(x0, x1), min(x0, x1)
            c_ = [plan[i * n_:(i + 1) * n_] for i in range(4)]
            if square[0]:
                c_[0], c_[3] = [(fore, y + half)], [(fore, y - half)]
            if square[1]:
                c_[1], c_[2] = [(rear, y + half)], [(rear, y - half)]
            plan = [q for corner in c_ for q in corner]
        dense = []
        for (ax, ay), (bx, by) in zip(plan, plan[1:] + plan[:1]):
            k_ = max(1, int(round(math.hypot(bx - ax, by - ay) / (every if fine else 8.0))))
            dense += [(lerp(ax, bx, i / k_), lerp(ay, by, i / k_)) for i in range(k_)]
        fz = foot or (lambda px, py: deck_at(px, py) - 0.03)
        feet_z = [fz(px, py) for px, py in dense]
        rr = rows_ if fine else (0.0, 1.0)
        rings = [[Vector((px, py, zf + (ztop - zf) * t)) for (px, py), zf in zip(dense, feet_z)] for t in rr]
        mm.skin(rings, paint, (False, False), smooth=True)
        c_ = Vector((sum(p[0] for p in dense) / len(dense), sum(p[1] for p in dense) / len(dense), ztop))
        mm.add(rings[-1] + [c_], [(k, (k + 1) % len(dense), len(dense)) for k in range(len(dense))], top, False, lambda q: Z)
        return plan

    def house_plating(plan, z0, z1, belts=(), every=1.6):
        """Her houses are welded: a seam round a wall at each belt's height and upright butts every so far (`hseam`, a
        little darker than the hull's: the review of 2026-11-25 found her after deckhouse's walls plain from the battle
        camera)."""
        if not fine:
            return
        total, at = S.walk(plan)
        steps = max(8, int(total / 0.3))
        ring = [at(total * i / steps) for i in range(steps + 1)]
        for z in belts:
            m.strip([q + Z * z for q, _ in ring], [o for _, o in ring], 0.012, "hseam", 0.006)
        for i in range(int(total / every)):
            q, out = at((i + 0.5) * total / int(total / every))
            m.strip([q + Z * z0, q + Z * z1], [out, out], 0.012, "hseam", 0.006)

    # (weather laid in ribbons on her houses' walls, her tubs and her gun's shield as they are built: what each
    #  ribbon's points carry, handed to `kb_weather`)
    wxr = {"stains": {}, "dark": {}, "pale": {}}
    rg_w = random.Random(4611)

    def wall_run(top, down, out, long, wide, rust=0.0, salt=0.0, part=None, keep=0.45, wander=0.025, dark_k=0.72):
        """A weep of rust or a run of salt down a flat wall (the review of 2026-11-25: her houses, casing, tubs and gun
        shield were spotless): a ribbon seven points across lying on the wall (`upper.on`), from `top` along `down` for
        `long`, `wide` to either side at its head, faded in under its head over its first 0.12 m. Rust: a brown core
        darker than her grey, holding its strength over `keep` of its length and dying before its foot, narrowing to half
        its width, its rust fading faster than its darkening (as the 1.6th power, or its fading edges read salmon);
        salt: a broad soft tongue showing from the lip it runs from, palest at a fifth of its length and narrowing to
        nothing. (The second review of 2026-11-25 measured her salt runs 45-57 levels over her grey, white glints and
        lens highlights, not chalky salt: laid at full on three of seven lines and begun faint well under the lip. A
        run's strength is now its palest and falls off over the outer half of each side: on her grey a unit of it is
        about 120 levels close up, so 0.11-0.18 for the 12-25 levels of chalky salt)"""
        if not fine or long < 0.05:
            return
        top, down, out = Vector(top), Vector(down).normalized(), Vector(out).normalized()
        side = down.cross(out).normalized()
        n_ = max(4, int(long / 0.09) + 1)
        ph = rg_w.uniform(0.0, 6.3)
        soft = bool(salt) and not rust
        pts, wides = [], []
        for i in range(n_ + 1):
            t = i / n_
            pts.append(top + down * (long * t) + side * (wander * t * math.sin(t * 4.0 + ph)))
            wides.append(wide * (max(0.06, 1.0 - t ** 2.0) ** 0.55 if soft else 1.0 - 0.5 * t))
        lines = [[p + side * w * s_ for p, w in zip(pts, wides)] for s_ in (1.0, 0.62, 0.3, 0.0, -0.3, -0.62, -1.0)]
        if part:
            m.use(part)
        got = m.bands(lines, [out] * len(pts), "upper", 0.01)            # (over her houses' seams, `hseam`, 6 mm proud)
        for i in range(n_ + 1):
            t = i / n_
            if soft:                                         # (it shows from the lip, palest at a fifth of its length)
                fi = smooth(min(1.0, long * t / 0.03))
                body = lerp(0.55, 1.0, smooth(t / 0.2)) if t < 0.2 else max(0.0, (1.0 - t) / 0.8) ** 1.1
            else:
                fi = smooth(min(1.0, long * t / 0.12))
                body = 1.0 if t <= keep else max(0.0, 1.0 - smooth((t - keep) / max(1.0 - keep, 0.05)))
            f = fi * body
            for j, s_ in (((3, 1.0), (2, 0.7), (4, 0.7), (1, 0.35), (5, 0.35)) if soft else ((3, 1.0), (2, 1.0), (4, 1.0), (1, 0.45), (5, 0.45))):
                k_ = _key(got[j][i])
                if rust:
                    wxr["stains"][k_] = max(wxr["stains"].get(k_, 0.0), 0.95 * rust * (s_ * f) ** 1.6)
                    wxr["dark"][k_] = max(wxr["dark"].get(k_, 0.0), dark_k * rust * s_ * f)
                if salt:
                    wxr["pale"][k_] = max(wxr["pale"].get(k_, 0.0), salt * s_ * f)

    def house_sides(x0, x1, half, zfoot, ztop, stiff, part_of, runs):
        """A long house's two sides (the review of 2026-11-25: long smooth walls with no stiffeners or wear): a drip
        gutter under the roof's edge, flat-bar stiffeners standing outside it at `stiff`, and its weather: `runs`, each
        (x, kind, z_top, long, wide, strength), kind "rust" or "salt"; each side its own, mirrored with a little jitter."""
        if not fine:
            return
        for hand in (PORT, STBD):
            y = hand * half
            segs = sorted(set([x1 + 0.35] + [b_ for b_ in (BX - 0.08, BX + 0.08) if x1 + 0.35 < b_ < x0 - 0.35] + [x0 - 0.35]))
            for a_, b_ in zip(segs[::2], segs[1::2]):
                m.use(part_of((a_ + b_) * 0.5))
                m.rod((a_, y + hand * 0.03, ztop - 0.07), (b_, y + hand * 0.03, ztop - 0.07), 0.028, "upper", sides=6)
            for xs_ in stiff:
                m.use(part_of(xs_))
                zf = zfoot(xs_)
                m.box((xs_, y + hand * 0.028, (zf + 0.08 + ztop - 0.12) * 0.5), (0.06, 0.056, ztop - 0.2 - zf), "upper")
            for x_, kind, zt_, long_, wide_, st_ in runs:
                xj = x_ + rg_w.uniform(-0.06, 0.06) if hand == STBD else x_
                lj = long_ * (rg_w.uniform(0.75, 1.2) if hand == STBD else 1.0)
                wall_run(Vector((xj, y, zt_)), -Z, Vector((0, hand, 0)), min(lj, zt_ - zfoot(xj) - 0.3), wide_,
                         rust=st_ if kind == "rust" else 0.0, salt=st_ if kind == "salt" else 0.0, part=part_of(xj))

    def tub_runs(c, r, zrim, part, runs):
        """Weather down the outside of a tub or a bandstand from its rim: `runs`, each (bearing in degrees from ahead,
        kind, long, wide, strength)."""
        for a_, kind, long_, wide_, st_ in runs:
            q = math.radians(a_)
            o = Vector((math.cos(q), math.sin(q), 0.0))
            wall_run(Vector((c[0], c[1], zrim - 0.07)) + o * r, -Z, o, long_, wide_, rust=st_ if kind == "rust" else 0.0,
                     salt=st_ if kind == "salt" else 0.0, part=part, keep=0.4)

    def door(x, y, z, hand, wall_x=False):
        """A watertight door in a wall: the door, its frame, its dogs and hinges, the drip moulding over it. `wall_x`: in a
        wall that faces fore or aft (`hand` then +1 forward, -1 aft)."""
        if not fine:
            return
        o = Vector((hand, 0, 0)) if wall_x else Vector((0, hand, 0))
        a = Vector((0, 1, 0)) if wall_x else Vector((1, 0, 0))
        c = Vector((x, y, z + 0.88))
        yaw = 90.0 if wall_x else 0.0
        m.box(c + o * 0.025, (0.78, 0.05, 1.8), "upper", yaw=yaw)
        m.box(c + o * 0.06, (0.64, 0.04, 1.66), "door", yaw=yaw)
        for s in (-1, 1):
            for dz_ in (-0.5, 0.0, 0.5):
                m.box(c + o * 0.09 + a * s * 0.27 + Z * dz_, (0.08, 0.035, 0.035), "steel", yaw=yaw)
        for dz_ in (-0.55, 0.55):
            m.rod(c + o * 0.07 + a * 0.33 + Z * (dz_ - 0.07), c + o * 0.07 + a * 0.33 + Z * (dz_ + 0.07), 0.025, "steel", sides=6)
        m.box(c + o * 0.06 + Z * 0.96, (0.92, 0.1, 0.05), "upper", yaw=yaw)

    def chock(x, hand, zd=None):
        """An open fairlead at the deck's edge: a base plate with two horns curled in over the rope."""
        if not fine:
            return
        y = hand * (half_near(x) - 0.3)
        zd = deck_at(x, y) if zd is None else zd
        mm = yard.on(x)
        mm.box((x, y, zd + 0.04), (0.8, 0.3, 0.08), "gear")
        for s in (-1, 1):
            mm.lathe((x + s * 0.27, y, zd + 0.05), Z, [(0.0, 0.09), (0.22, 0.07)], "gear", 10)
            mm.rod((x + s * 0.27, y, zd + 0.26), (x + s * 0.12, y, zd + 0.33), 0.06, "gear", sides=8)
        feet.append((x, y, 0.5, 0.2))

    def lifeline(pts, high=1.0, every=1.5, wires=(0.36, 0.68, 1.0), part=None):
        """Guard rails on stanchions along a row of points on a deck: three wires, a stanchion every so far."""
        if not fine:
            return
        pts = [Vector(p) for p in pts]
        stan = []
        for a_, b_ in zip(pts, pts[1:]):
            k_ = max(1, int(round((b_ - a_).length / every)))
            stan += [a_.lerp(b_, j / k_) for j in range(k_)]
        stan.append(pts[-1])
        for p in stan:
            mm = m.use(part) if part else yard.on(p.x)
            mm.rod(p - Z * 0.03, p + Z * high, 0.026, "upper", sides=6, caps=(False, True))
            mm.box(p + Z * 0.01, (0.11, 0.11, 0.02), "upper")
        for a_, b_ in zip(stan, stan[1:]):
            mm = m.use(part) if part else yard.on((a_.x + b_.x) * 0.5)
            for hz in wires:
                sag = 0.02 * (b_ - a_).length / every
                mid_ = (a_ + b_) * 0.5 + Z * (hz - sag)
                mm.rod(a_ + Z * hz, mid_, 0.011, "rope", sides=3, caps=(False, False), smooth=False)
                mm.rod(mid_, b_ + Z * hz, 0.011, "rope", sides=3, caps=(False, False), smooth=False)

    def edge_pts(x0, x1, hand, inset=0.12, step=1.0):
        """Points along the deck's edge from x0 to x1 (x0 > x1), `inset` in from it."""
        n_ = max(1, int(abs(x0 - x1) / step))
        out = []
        for i in range(n_ + 1):
            x = lerp(x0, x1, i / n_)
            y = hand * (h.half_at(x) - inset)
            out.append(Vector((x, y, deck_at(x, y) - 0.02)))
        return out

    # ---- the forecastle: jackstaff, the bow's short bulwark and its bullnose, the hawse pipes and anchors, the
    # windlass and its two cables, bitts, fairleads, vents, a hatch ------------------------------------------------
    m.use("fore")
    jx = F(0.0) - 0.3
    jz = deck_at(jx, 0.0)
    m.rod((jx, 0, jz - 0.05), (jx + 0.1, 0, jz + 3.0), 0.05, "upper", rb=0.03, sides=8)
    if fine:
        for zz in (0.25, 1.1):
            m.box((jx + 0.01 * zz, 0, jz + zz), (0.12, 0.16, 0.05), "steel")
        m.lathe((jx + 0.1, 0, jz + 3.0), Z, [(0.0, 0.05), (0.06, 0.05), (0.08, 0.0)], "upper", 8)
    m.socket("jack", (jx + 0.1, 0, jz + 3.0), (1, 0, 0), "fore", "the jack flies from the staff at her stem head (in harbour)")
    BWX = F(0.10)                                            # (where the bow's bulwark ends)
    for hand in (PORT, STBD):                                # the bow's short bulwark: her side carried up 0.9 m, its cap rolled
        xs_ = sorted(set([h.point(u, 1.0, hand).x for u in us if BWX + 2.05 < h.point(u, 1.0, hand).x < F(0.0) - 0.06]
                         + [BWX + 0.25 * k for k in range(9)]))
        lo, hi, lo_in, hi_in = [], [], [], []
        for x in xs_:
            u = uw(x, h.deck_z(x), hand)[0]
            p = h.point(u, 1.0, hand)
            q = h.point(u, 0.95, hand)
            way = (p - q).normalized()
            out = Vector((0, hand, 0))
            rise_ = min(1.0, 0.1 + 0.9 * (x - BWX) / 2.0) ** 0.8
            top = p + way * 0.9 * rise_ + out * 0.02
            lo.append(p - Z * 0.04)
            hi.append(top)
            inn = Vector((0, -hand * 0.07, 0))
            lo_in.append(p - Z * 0.04 + inn)
            hi_in.append(top + inn)
        k_ = len(xs_)
        fc = [(k, k + 1, k_ + k + 1, k_ + k) for k in range(k_ - 1)]
        m.add(lo + hi, fc, "hull", True, lambda q, s=hand: Vector((0, s, 0)))
        m.add(lo_in + hi_in, fc, "upper", True, lambda q, s=hand: Vector((0, -s, 0)))
        if fine:
            caps_ = [[p + Vector((0, -hand * 0.035, 0)) + (Vector((0, math.cos(math.radians(a)), 0)) * hand * 0.055 + Z * math.sin(math.radians(a)) * 0.055)
                      for a in range(-90, 271, 45)] for p in hi]
            m.skin(caps_, "upper", (True, True))
            x = BWX + 2.2
            while x < F(0.0) - 1.4:                          # its stays
                y_ = hand * (h.half_at(x) - 0.12)
                m.box((x, y_, deck_at(x, y_) + 0.42), (0.06, 0.14, 0.78), "upper")
                x += 1.2
        else:
            m.add(hi + hi_in, fc, "upper", False, lambda q: Z)
        m.add([lo[0], lo_in[0], hi_in[0], hi[0]], [(0, 1, 2, 3)], "upper", False, lambda q: -X)
    if fine:                                                 # the bullnose: a closed fairlead through the stem head
        sx = F(0.0) - 0.45
        sz = deck_at(sx, 0.0) + 0.4
        m.lathe((sx - 0.2, 0, sz), X, [(0.0, 0.26), (0.04, 0.28), (0.36, 0.28), (0.4, 0.26)], "upper", 20, caps=(False, False))
        m.lathe((sx - 0.2, 0, sz), X, [(0.0, 0.18), (0.4, 0.18)], "black", 20, caps=(False, False))
        hoop(m, (sx + 0.2, 0, sz), X, 0.23, 0.04, "upper", sides=20)
        hoop(m, (sx - 0.2, 0, sz), X, 0.23, 0.04, "upper", sides=20)
        m.box((sx, 0, sz - 0.2), (0.4, 0.3, 0.4), "upper")
    # the hawse pipes' mouths on deck, the cables up to the windlass's two gypsies and on into the navel pipes; on her
    # bow the hawse holes with their bolsters and the stockless anchors housed in them
    xh, wx = F(0.045), F(0.07)
    hawse = []
    zw = deck_at(wx, 0.0)
    # the windlass: a low bed, the engine's casing between the gypsies, the two gypsies on their shaft across her (1.4 m
    # apart) with their brake bands, and a warping drum at each end
    m.box((wx, 0, zw + 0.04), (1.2, 2.6, 0.08), "gear")
    if fine:
        eased_box(m, (wx - 0.05, 0, zw + 0.42), X, Z, (0.8, 0.8, 0.66), "gear", r=0.06, bevel=0.03)
    else:
        m.box((wx - 0.05, 0, zw + 0.42), (0.8, 0.8, 0.66), "gear")
    sh_z = zw + 0.55
    m.rod((wx, -1.45, sh_z), (wx, 1.45, sh_z), 0.07, "gear", sides=12 if fine else 6)
    for hand in (PORT, STBD):
        gy = hand * 0.7
        m.lathe((wx, gy - hand * 0.14, sh_z), Y * hand, [(0.0, 0.3), (0.03, 0.36), (0.08, 0.36), (0.1, 0.27), (0.18, 0.27), (0.2, 0.36),
                                                        (0.25, 0.36), (0.28, 0.3)], "gear", 24 if fine else 8)
        if fine:
            for k in range(7):
                a_ = 2 * math.pi * k / 7
                m.box((wx + math.cos(a_) * 0.29, gy, sh_z + math.sin(a_) * 0.29), (0.1, 0.07, 0.07), "bright", pitch=-math.degrees(a_))
        m.lathe((wx, hand * 1.15, sh_z), Y * hand, [(0.0, 0.2), (0.03, 0.24), (0.06, 0.2), (0.24, 0.17), (0.27, 0.24), (0.3, 0.2)], "gear", 20 if fine else 6)
        m.box((wx, hand * 1.0, zw + 0.3), (0.5, 0.12, 0.5), "gear")                                   # (its plummer block)
        if fine:
            m.rod((wx - 0.45, hand * 0.45, zw + 0.08), (wx - 0.45, hand * 0.45, zw + 0.95), 0.03, "steel", sides=6)    # (the brake's lever)
            m.ball((wx - 0.45, hand * 0.45, zw + 0.97), 0.045, "black", 8, 4)
    feet.append((wx, 0.0, 1.0, 0.4))
    blocks.append((wx - 0.7, wx + 0.7, -1.5, 1.5))
    for hand in (PORT, STBD):
        yh = hand * min(0.95, half_near(xh) - 0.45)
        zh = deck_at(xh, yh)
        m.lathe((xh, yh, zh - 0.1), Z, [(0.0, 0.28), (0.14, 0.28), (0.17, 0.21)], "steel", 20 if fine else 6)
        m.disc((xh, yh, zh + 0.075), Z, 0.2, "black", 16 if fine else 6)
        g = Vector((wx, hand * 0.7, sh_z))
        nav = Vector((wx - 1.0, hand * 0.62, deck_at(wx - 1.0, 0.62)))
        m.lathe(nav - Z * 0.08, Z, [(0.0, 0.25), (0.12, 0.25), (0.15, 0.18)], "steel", 20 if fine else 6)
        m.disc(nav + Z * 0.075, Z, 0.16, "black", 16 if fine else 6)
        for a_, b_ in ((Vector((xh - 0.2, yh, zh + 0.09)), g + Vector((0.25, 0.0, 0.22))), (g + Vector((-0.3, 0.0, -0.1)), nav + Vector((0.1, 0, 0.09)))):
            if fine:
                nl = int((a_ - b_).length / 0.11)
                d_ = (b_ - a_).normalized()
                yaw = math.degrees(math.atan2(d_.y, d_.x))
                pitch = math.degrees(math.asin(max(-1.0, min(1.0, d_.z))))
                for k in range(nl + 1):
                    p = a_.lerp(b_, k / max(nl, 1))
                    p.z = max(p.z, deck_near(p.x, p.y) + 0.06)
                    m.box(p, (0.16, 0.1, 0.035) if k % 2 else (0.16, 0.035, 0.1), "chain", yaw=yaw, pitch=pitch)
            else:
                m.box((a_ + b_) * 0.5, ((a_ - b_).length, 0.12, 0.1), "chain", yaw=math.degrees(math.atan2(b_.y - a_.y, b_.x - a_.x)))
        p, n = h.side(F(0.03), deck(F(0.03)) - 1.3, hand)
        m.lathe(p - n * 0.04, n, [(0.0, 0.38), (0.11, 0.38), (0.14, 0.28)], "hull", 24 if fine else 6)
        m.disc(p + n * 0.145, n, 0.26, "black", 20 if fine else 6)
        along = Vector((n.y * -hand, n.x * hand, 0.0)).normalized() if abs(n.z) < 0.99 else X
        down = n.cross(along).normalized()
        if down.z > 0:
            down = -down
        stockless_anchor(m, p + n * 0.14, n, down, along, fine)
        hawse.append((p, n))
        holes.append((p.x, p.z, hand))
        yard.rust_at.append((p.x, p.y, p.z, 3.0))
        feet.append((xh, yh, 0.35, 0.4))
    for bx_, by_ in ((F(0.115), 2.3), (F(0.33), 3.4)):
        for hand in (PORT, STBD):
            y_ = hand * min(by_, half_near(bx_) - 0.75)
            bitts(yard, bx_, y_, deck_at(bx_, y_) - 0.02, k=0.58)
            feet.append((bx_, y_, 0.5, 0.3))
    for cx_ in (F(0.125), F(0.32)):
        for hand in (PORT, STBD):
            chock(cx_, hand)
    hx_ = F(0.13)
    zh_ = deck_at(hx_, 0.0) - 0.02
    m.use("fore")
    m.box((hx_, 0, zh_ + 0.2), (1.0, 1.0, 0.4), "upper")                                              # a hatch to the forepeak
    m.box((hx_, 0, zh_ + 0.42), (1.06, 1.06, 0.05), "upper")
    if fine:
        for s in (-0.28, 0.28):
            m.rod((hx_ - 0.53, s, zh_ + 0.46), (hx_ - 0.53, s + 0.12, zh_ + 0.46), 0.02, "steel", sides=6)
        for k in range(3):
            for s in (-1, 1):
                m.box((hx_ - 0.3 + 0.3 * k, s * 0.55, zh_ + 0.3), (0.05, 0.04, 0.12), "steel")
    feet.append((hx_, 0.0, 0.55, 0.5))
    blocks.append((hx_ - 0.6, hx_ + 0.6, -0.6, 0.6))
    for vx_, vy_ in ((F(0.14), 2.2), (F(0.205), 2.9)):
        for hand in (PORT, STBD):
            mushroom(yard, vx_, hand * vy_, deck_at(vx_, vy_) - 0.02, r=0.26, high=0.8)
            feet.append((vx_, hand * vy_, 0.2, 0.25))

    # ---- her two 12 cm/45 high-angle guns: single, on pedestal mountings; gun 1 forward behind a box shield, gun 2
    # aft bare on its bandstand, facing astern -------------------------------------------------------------------
    def gun12(letter, gx, zp, aft, shield, part0=None):
        """A 12 cm/45 high-angle gun on its pedestal (the historian): a bolted foot ring, the pedestal 1 m high with its
        training ring, the carriage and the cradle's cheeks, the trunnions 1.05 m over the platform; the gun 5.4 m from
        the breech's face to the muzzle, its jacket 0.35 m across at the breech tapering to 0.18 at the muzzle, in a slide
        1.8 m long with its recoil cylinders over and under; the fuze setter and the loading tray on its left; the layer's
        and the trainer's sights and handwheels; elevates -5 to 75. `shield`: gun 1's box shield, flat in front, open at
        the back and low behind (2.6 m across, 1.9 high, 2.2 deep, its front's top edge chamfered back, the slot 0.7 m
        wide up its front and into its roof); else a small splinter plate before the trainer."""
        rot = Matrix.Rotation(math.radians(180.0 if aft else 0.0), 3, "Z")
        o = Vector((gx, 0.0, zp))

        def W(p):
            return o + rot @ Vector(p)
        lx, ly = rot @ X, rot @ Y
        yaw0 = 180.0 if aft else 0.0
        part0 = part0 or yard.half(gx)
        m.use(part0)
        m.lathe(o - Z * 0.03, Z, [(0.0, 0.66), (0.06, 0.66), (0.09, 0.56), (0.15, 0.52)], "upper", 32 if fine else 8)
        if fine:
            for k in range(12):
                a_ = 2 * math.pi * (k + 0.5) / 12
                q = o + Vector((math.cos(a_) * 0.61, math.sin(a_) * 0.61, 0.03))
                m.lathe(q, Z, [(0.0, 0.028), (0.014, 0.028), (0.028, 0.012)], "steel", 6)
        tn = m.part(f"turret.{letter}", part0, tuple(o), axis=(0, 0, -1), limits=[-150, 150], kind="turn",
                    note="a 12 cm/45 high-angle gun's mounting: trains; plus turns it clockwise seen from above, so its bearing is its rest bearing plus "
                         f"the turn (0 ahead, 90 to starboard, 180 astern); rest bearing {int(yaw0)}; about 10 degrees a second")
        m.parts[m.part_at[tn]].rest, m.parts[m.part_at[tn]].rate = yaw0, 10.0
        m.use(tn)
        m.lathe(o + Z * 0.12, Z, [(0.0, 0.52), (0.03, 0.56), (0.12, 0.56), (0.16, 0.4), (0.62, 0.3), (0.7, 0.36)], "upper", 32 if fine else 8)
        TZ = 1.05
        if fine:
            eased_box(m, W((0.0, 0.0, 0.76)), lx, Z, (0.95, 0.8, 0.14), "upper", r=0.03, bevel=0.02)                 # the carriage
            for s in (-1, 1):
                eased_box(m, W((0.1, s * 0.33, TZ - 0.12)), lx, Z, (1.0, 0.07, 0.5), "upper", r=0.015, bevel=0.012)   # the cradle's cheeks
                m.lathe(W((0.25, s * 0.36, TZ)), ly * s, [(0.0, 0.1), (0.06, 0.1), (0.075, 0.075)], "upper", 16)       # trunnion bosses
                m.box(W((-0.45, s * 0.7, 0.3)), (0.5, 0.4, 0.04), "upper", yaw=yaw0)                                 # footrests
                m.rod(W((-0.15, s * 0.4, 0.6)), W((-0.38, s * 0.68, 0.32)), 0.03, "upper", sides=6)
        else:
            m.box(W((0.0, 0, 0.76)), (0.95, 0.8, 0.14), "upper", yaw=yaw0)
        if shield:
            TH = 0.035
            Z0 = 0.22                                        # (its foot over the platform)
            ZF, ZT = 1.6, 2.12                               # (the front's top; the roof)
            HW, SW = 1.3, 0.35                               # (half its breadth; half the slot's)
            XF = 1.15                                        # (its front, ahead of the pedestal's middle)
            XC, XR = XF - 0.45, XF - 2.2                     # (where the chamfer meets the roof; its back)
            XS = XF - 1.0                                    # (where its sides' feet rise behind)
            XK = XF - 1.35                                   # (how far back the slot runs into the roof)
            ZS = 0.55                                        # (the slot's foot)
            for y0, y1, z0, z1 in ((SW, HW, Z0, ZF), (-HW, -SW, Z0, ZF), (-SW, SW, Z0, ZS)):
                plate(m, [W((XF, y0, z0)), W((XF, y1, z0)), W((XF, y1, z1)), W((XF, y0, z1))], TH, "upper")
            for y0, y1 in ((SW, HW), (-HW, -SW)):
                plate(m, [W((XF, y0, ZF)), W((XF, y1, ZF)), W((XC, y1, ZT)), W((XC, y0, ZT))], TH, "upper")   # the chamfer
                plate(m, [W((XC, y0, ZT)), W((XC, y1, ZT)), W((XK, y1, ZT)), W((XK, y0, ZT))], TH, "upper")   # the roof beside the slot
            plate(m, [W((XK, -HW, ZT)), W((XK, HW, ZT)), W((XR, HW, ZT)), W((XR, -HW, ZT))], TH, "upper")       # the roof behind it
            for s in (-1, 1):                                # the sides, low behind
                plate(m, [W((XF, s * HW, Z0)), W((XS, s * HW, Z0)), W((XR, s * HW, 1.25)), W((XR, s * HW, ZT)), W((XC, s * HW, ZT)),
                          W((XF, s * HW, ZF))], TH, "upper")
            if fine:
                for s in (-1, 1):                            # the rolled lip along its open edges
                    path = [W((XF, s * (HW + 0.015), Z0)), W((XS, s * (HW + 0.015), Z0)), W((XR, s * (HW + 0.015), 1.25)), W((XR, s * (HW + 0.015), ZT))]
                    for a_, b_ in zip(path, path[1:]):
                        m.rod(a_, b_, 0.022, "upper", sides=8)
                    for p_ in path[1:-1]:
                        m.ball(p_, 0.022, "upper", 8, 4)
                    m.rod(W((XF + 0.02, s * SW, ZS)), W((XF + 0.02, s * SW, ZF)), 0.02, "upper", sides=8)      # the slot's edges
                    m.rod(W((XF + 0.02, s * SW, ZF)), W((XC, s * SW, ZT + 0.02)), 0.02, "upper", sides=8)
                    m.rod(W((XC, s * SW, ZT + 0.02)), W((XK, s * SW, ZT + 0.02)), 0.02, "upper", sides=8)
                m.rod(W((XF + 0.02, -SW, ZS)), W((XF + 0.02, SW, ZS)), 0.02, "upper", sides=8)
                m.rod(W((XR, -HW, ZT + 0.02)), W((XR, HW, ZT + 0.02)), 0.022, "upper", sides=8)
                for s in (-1, 1):                            # the sight ports under their hoods; stiffeners and stays inside
                    m.box(W((XF + 0.02, s * 0.7, 1.25)), (0.05, 0.2, 0.13), "black", yaw=yaw0)
                    hz_, hd_ = 1.37, 0.17                    # (the hood: a sloped top and two cheeks over the port)
                    plate(m, [W((XF + TH * 0.5, s * 0.7 - 0.16, hz_)), W((XF + TH * 0.5, s * 0.7 + 0.16, hz_)),
                              W((XF + hd_, s * 0.7 + 0.16, hz_ - 0.05)), W((XF + hd_, s * 0.7 - 0.16, hz_ - 0.05))], 0.016, "upper")
                    for c_ in (-0.155, 0.155):
                        plate(m, [W((XF + TH * 0.5, s * 0.7 + c_, hz_ - 0.005)), W((XF + hd_, s * 0.7 + c_, hz_ - 0.055)),
                                  W((XF + TH * 0.5, s * 0.7 + c_, 1.15))], 0.014, "upper")
                    m.box(W((XF - 0.05, s * 1.0, (Z0 + ZF) * 0.5)), (0.06, 0.05, ZF - Z0 - 0.1), "upper", yaw=yaw0)
                    m.rod(W((XF - 0.06, s * 0.95, 0.75)), W((0.2, s * 0.42, 0.8)), 0.03, "upper", sides=6)
                    m.rod(W((XC - 0.3, s * (HW - 0.06), ZT - 0.05)), W((XC - 0.3, s * (HW - 0.06), Z0 + 0.1)), 0.025, "upper", sides=6)
                    m.box(W((XR + 0.5, s * (HW - 0.04), ZT - 0.04)), (1.0, 0.05, 0.05), "upper", yaw=yaw0)
                # bolts down the front's corners
                zr = Z0 + 0.1
                while zr < ZF - 0.05:
                    for s in (-1, 1):
                        m.lathe(W((XF + TH * 0.5, s * (HW - 0.05), zr)), lx, [(0.0, 0.02), (0.012, 0.02), (0.02, 0.009)], "upper", 6)
                    zr += 0.18
                # (the review of 2026-11-25: the shield was plain plates) riveted angles along its edges and the roof's
                # joint, a butt across each side plate, a lip round the roof, lifting eyes, grab handles, its weather
                def flange(a_, b_, inn, nrm, wide=0.065, rivets=0.15, paint="upper"):
                    """An angle's flange lying on a face along an edge a_-b_ (local points), `inn` into the face, `nrm` out
                    of it: a strip 0.012 proud with a row of rivet heads down its middle."""
                    a_, b_, inn, nrm = Vector(a_), Vector(b_), Vector(inn), Vector(nrm)
                    off = nrm * (TH * 0.5 + 0.006)
                    plate(m, [W(a_ + off), W(b_ + off), W(b_ + off + inn * wide), W(a_ + off + inn * wide)], 0.012, paint)
                    if rivets:
                        k_ = max(1, int((b_ - a_).length / rivets))
                        wn = (rot @ nrm).normalized()
                        for j in range(k_ + 1):
                            q = a_.lerp(b_, (j + 0.5) / (k_ + 1)) + inn * wide * 0.5 + nrm * (TH * 0.5 + 0.012)
                            m.lathe(W(q), wn, [(0.0, 0.015), (0.006, 0.015), (0.012, 0.006)], "upper", 6)
                ch_n = Vector((ZT - ZF, 0.0, XF - XC)).normalized()                         # (the chamfer's outward way)
                ch_d = Vector((XC - XF, 0.0, ZT - ZF)).normalized()                         # (up it)
                for s in (-1, 1):
                    sv = Vector((0.0, s, 0.0))
                    flange((XF, s * HW, Z0 + 0.05), (XF, s * HW, ZF - 0.02), Vector((-1, 0, 0)), sv)          # the front's corners, on the sides
                    flange((XF, s * SW, ZF - 0.01), (XF, s * HW, ZF - 0.01), Vector((0, 0, -1)), Vector((1, 0, 0)), rivets=0.16)   # the chamfer's foot
                    flange((XC, s * SW, ZT), (XC, s * HW, ZT), Vector((-1, 0, 0)), Vector((0, 0, 1)), rivets=0.16)               # its head, on the roof
                    flange((XC, s * HW, ZT), (XR + 0.05, s * HW, ZT), -sv, Vector((0, 0, 1)), rivets=0.17)                       # the roof's sides
                    flange(Vector((XF, s * HW, ZF)) + ch_d * 0.04, Vector((XC, s * HW, ZT)) - ch_d * 0.03, -sv, ch_n, rivets=0.15)
                    zb_ = 1.0                                # a butt across the side plate, riveted
                    xb_ = XS + (XR - XS) * (zb_ - Z0) / (1.25 - Z0)
                    flange((XF - 0.06, s * HW, zb_), (xb_ + 0.04, s * HW, zb_), Vector((0, 0, -1)), sv, wide=0.05, rivets=0.13, paint="hseam")
                    # a lip round the roof: its edge turned down 6 cm, standing 3 cm out from the sides
                    yl = s * (HW + 0.035)
                    plate(m, [W((XC + 0.02, yl, ZT + 0.02)), W((XR, yl, ZT + 0.02)), W((XR, yl, ZT - 0.05)), W((XC + 0.02, yl, ZT - 0.05))], 0.012, "upper")
                    plate(m, [W((XC + 0.02, s * (HW - 0.01), ZT + TH * 0.5 + 0.005)), W((XR, s * (HW - 0.01), ZT + TH * 0.5 + 0.005)),
                              W((XR, yl, ZT + TH * 0.5 + 0.005)), W((XC + 0.02, yl, ZT + TH * 0.5 + 0.005))], 0.01, "upper")
                    # a lifting eye on the roof near each front corner, a grab handle on each side near the back
                    ey_ = W((XC - 0.22, s * (HW - 0.28), ZT + TH * 0.5 + 0.06))
                    m.box(W((XC - 0.22, s * (HW - 0.28), ZT + TH * 0.5 + 0.01)), (0.12, 0.05, 0.02), "upper", yaw=yaw0)
                    hoop(m, ey_, ly, 0.045, 0.014, "upper", sides=10)
                    hx_, hy_ = XR + 0.22, s * (HW + TH * 0.5 + 0.075)
                    for hz2 in (1.42, 1.82):
                        m.rod(W((hx_, s * (HW + TH * 0.5), hz2)), W((hx_, hy_, hz2)), 0.014, "steel", sides=5)
                    m.rod(W((hx_, hy_, 1.42)), W((hx_, hy_, 1.82)), 0.016, "steel", sides=6)
                    m.ball(W((hx_, hy_, 1.42)), 0.016, "steel", 6, 3)
                    m.ball(W((hx_, hy_, 1.82)), 0.016, "steel", 6, 3)
                # its weather: rust from the hoods and the chamfer's foot down the front, salt off its top, rust from the
                # butts and the eyes down the sides (one side the heavier). (The second review of 2026-11-25: a salt run
                # in the middle of each side, begun under the roof's lip, read as a lens highlight: two faint unequal
                # runs by the after corner from under the lip instead, and the front's clear of the hoods)
                for s in (-1, 1):
                    fo = rot @ Vector((1, 0, 0))
                    so = rot @ Vector((0, s, 0))
                    k_ = 1.0 if s > 0 else 0.7
                    wall_run(W((XF + TH * 0.5, s * 0.7 + 0.08 * s, 1.15)), -Z, fo, 0.55 * k_, 0.05, rust=0.55 * k_, part=tn, keep=0.3)
                    wall_run(W((XF + TH * 0.5, s * 1.02, ZF - 0.08)), -Z, fo, 0.85 * k_, 0.07, rust=0.5, part=tn, keep=0.35)
                    wall_run(W((XF + TH * 0.5, s * 0.45, ZF - 0.06)), -Z, fo, 0.9 if s > 0 else 0.55, 0.08, salt=0.16 if s > 0 else 0.13, part=tn)
                    wall_run(W((XF - 0.45, s * (HW + TH * 0.5), 0.96)), -Z, so, 0.5 * k_, 0.05, rust=0.6 * k_, part=tn, keep=0.3)
                    wall_run(W((XF - 0.95, s * (HW + TH * 0.5), 0.96)), -Z, so, 0.42, 0.045, rust=0.45, part=tn, keep=0.3)
                    wall_run(W((XR + (0.42 if s > 0 else 0.47), s * (HW + TH * 0.5), ZT - 0.06)), -Z, so, 0.65 if s > 0 else 0.45, 0.1,
                             salt=0.17 if s > 0 else 0.16, part=tn)
                    wall_run(W((XR + 0.13, s * (HW + TH * 0.5), ZT - 0.06)), -Z, so, 0.38 if s > 0 else 0.5, 0.07, salt=0.15 if s > 0 else 0.18, part=tn)
                    wall_run(W((XC - 0.75, s * (HW + TH * 0.5), ZT - 0.1)), -Z, so, 0.5 * k_, 0.05, rust=0.4, part=tn, keep=0.3)
                m.use(tn)
        elif fine:
            # a small splinter plate before the trainer (on the right), on two stays
            plate(m, [W((0.75, -0.55, 0.65)), W((0.75, -1.05, 0.65)), W((0.6, -1.15, 1.25)), W((0.75, -0.55, 1.25))], 0.02, "upper")
            m.rod(W((0.72, -0.8, 0.7)), W((0.2, -0.45, 0.7)), 0.025, "upper", sides=6)
        if fine:                                             # the fuze setter and the ready tray on the left; the loaders' platform
            m.box(W((-0.75, 0.95, 0.75)), (0.42, 0.34, 0.6), "upper", yaw=yaw0)
            m.rod(W((-0.75, 0.95, 0.45)), W((-0.3, 0.45, 0.6)), 0.03, "upper", sides=6)
            m.box(W((-0.75, 0.95, 1.08)), (0.3, 0.25, 0.06), "steel", yaw=yaw0)
            m.lathe(W((-0.68, 0.88, 1.11)), Z, [(0.0, 0.05), (0.08, 0.05)], "steel", 8)
        # the gun: the trunnions 1.4 m ahead of the breech's face, the muzzle 4.0 ahead of them
        piv = W((0.25, 0.0, TZ))
        gn = m.part(f"turret.{letter}.gun.1", tn, tuple(piv), axis=tuple(-ly), limits=[-5, 75], slide=tuple(-lx), slide_limits=[0.0, 0.45], kind="turn",
                    note="a gun: plus lifts the muzzle (-5 to 75: a high-angle gun); slides back along its own length when it fires")
        m.use(gn)
        el = 3.0
        e = math.radians(el)
        ax = (lx * math.cos(e) + Z * math.sin(e)).normalized()
        upg = ax.cross(ly).normalized()
        if upg.z < 0:
            upg = -upg
        sd = 28 if fine else 8
        m.lathe(piv - ax * 1.4, ax, [(0.0, 0.17), (0.04, 0.2), (0.38, 0.2), (0.42, 0.175), (1.0, 0.165), (2.2, 0.14), (4.9, 0.09), (5.25, 0.088),
                                     (5.3, 0.1), (5.4, 0.1)], "gun", sd, caps=(True, False))
        tip = piv + ax * 4.0
        m.disc(tip, ax, 0.1, "gun", sd)
        m.disc(tip + ax * 0.004, ax, 0.06, "black", 20 if fine else 6)
        if fine:
            eased_box(m, piv + ax * 0.05, ax, upg, (1.8, 0.42, 0.4), "upper", r=0.07, bevel=0.04)                   # the slide
            m.rod(piv - ax * 0.75 + upg * 0.27, piv + ax * 0.95 + upg * 0.27, 0.075, "upper", sides=14)            # recoil cylinders
            m.rod(piv - ax * 0.6 - upg * 0.26, piv + ax * 0.8 - upg * 0.26, 0.08, "upper", sides=14)
            m.box(piv - ax * 1.52, (0.28, 0.42, 0.42), "steel", yaw=yaw0, pitch=el if not aft else -el)            # the breech block
            m.rod(piv - ax * 1.5 + ly * 0.24, piv - ax * 1.5 + ly * 0.24 - upg * 0.25, 0.025, "steel", sides=6)    # its lever
            m.box(piv - ax * 1.95 - upg * 0.1 + ly * 0.12, (0.85, 0.22, 0.05), "steel", yaw=yaw0, pitch=el if not aft else -el)   # the tray
            for s in (-1, 1):                                # sights, handwheels: the layer left, the trainer right
                tel = piv + ly * s * 0.48 + upg * 0.15
                m.rod(tel - ax * 0.4, tel + ax * 0.45, 0.045, "steel", sides=10)
                m.disc(tel + ax * 0.45, ax, 0.04, "lens", 10)
                m.box(tel - ax * 0.15 - upg * 0.1 + ly * s * -0.08, (0.14, 0.18, 0.14), "steel", yaw=yaw0)
                wh = piv - ax * 0.5 + ly * s * 0.6 - upg * 0.25
                m.rod(wh - ly * s * 0.15, wh, 0.018, "steel", sides=6)
                m.lathe(wh, ly * s, [(0.0, 0.18), (0.02, 0.18)], "steel", 20)
                m.rod(wh + ly * s * 0.01 + upg * 0.18, wh + ly * s * 0.01 + upg * 0.18 + ly * s * 0.09, 0.016, "steel", sides=4)
                m.rod(piv - ax * 0.55 + ly * s * 0.48 + upg * 0.1, piv - ax * 0.95 + ly * s * 0.62 + upg * 0.16, 0.026, "steel", sides=6)
                m.box(piv - ax * 0.98 + ly * s * 0.62 + upg * 0.16, (0.08, 0.17, 0.22), "rubber", yaw=yaw0)
        else:
            m.box(piv + ax * 0.05, (1.8, 0.42, 0.4), "upper", yaw=yaw0)
        if shield and fine:                                  # a canvas blast bag over the slide's mouth where the gun leaves the shield
            ls_ = ax.cross(upg).normalized()
            rings = []
            for j, (d_, r_) in enumerate(((0.9, 0.37), (0.97, 0.355), (1.03, 0.31), (1.09, 0.262), (1.15, 0.215), (1.21, 0.178), (1.27, 0.152))):
                wr = 1.0 + (0.035 if j % 2 else -0.02) * (1.0 if 0 < j < 6 else 0.0)
                ring = []
                for k in range(20):
                    q = 2 * math.pi * k / 20
                    wob = 1.0 + 0.025 * math.sin(3 * q + j * 1.7)
                    ring.append(piv + ax * d_ + (ls_ * math.cos(q) * 0.94 + upg * math.sin(q)) * r_ * wr * wob)
                rings.append(ring)
            m.skin(rings, "canvas", (False, False))
            for d_, r_ in ((0.92, 0.372), (1.255, 0.158)):
                hoop(m, piv + ax * d_, ax, r_, 0.014, "rope", sides=20)
        m.socket(f"muzzle.turret.{letter}.1", tip, ax, gn, "flash, smoke and the shell leave here")
        mains.append((tn, [gn], gx, aft))
        m.use(part0)
        return tn

    # gun 1 on its round platform (3.2 m across, 0.4 high) on the forecastle; ready lockers abaft it
    gx1 = F(0.155)
    zp1 = deck_at(gx1, 0.0) + 0.4
    m.use("fore")
    m.lathe((gx1, 0, deck_at(gx1, 1.6) - 0.06), Z, [(0.0, 1.6), (zp1 - deck_at(gx1, 1.6) + 0.06, 1.6)], "upper", 40 if fine else 10, caps=(False, False))
    m.disc((gx1, 0, zp1), Z, 1.6, "deck", 40 if fine else 10)
    if fine:
        hoop(m, (gx1, 0, zp1 - 0.01), Z, 1.6, 0.025, "upper", sides=40)
        for k in range(16):
            a_ = 2 * math.pi * k / 16
            m.box((gx1 + math.cos(a_) * 1.63, math.sin(a_) * 1.63, zp1 - 0.2), (0.05, 0.08, 0.36), "upper", yaw=math.degrees(a_))
        for k in range(3):                                   # treads up to it
            m.box((gx1 - 1.75 - 0.0, 0.0, zp1 - 0.1 - 0.13 * k), (0.25, 0.9, 0.04), "upper")
    gun12("A", gx1, zp1, False, True, "fore")
    blocks.append((gx1 - 1.7, gx1 + 1.7, -1.7, 1.7))
    feet.append((gx1, 0.0, 1.62, 0.55))
    for hand in (PORT, STBD):
        lx_ = gx1 - 2.0
        ly_ = hand * (half_near(lx_) - 0.9)
        zl = deck_at(lx_, ly_) - 0.02
        m.box((lx_, ly_, zl + 0.42), (1.2, 0.6, 0.84), "upper")
        if fine:
            m.box((lx_, ly_, zl + 0.865), (1.25, 0.65, 0.05), "upper")
            for s in (-0.35, 0.35):
                m.box((lx_ + s, ly_ - hand * 0.315, zl + 0.72), (0.05, 0.02, 0.12), "steel")
        feet.append((lx_, ly_, 0.7, 0.3))
    yard.fire_points.append((gx1, 0.0, deck(gx1)))

    # ---- the breakwater: a V of plate 0.7 m high across 70% of her beam, its point forward, braced behind --------
    bwx = F(0.2)
    hb_ = 0.7 * half_near(bwx)
    m.use("fore")
    for hand in (PORT, STBD):
        a_ = Vector((bwx + 0.7, 0.0, 0.0))
        b_ = Vector((bwx - 0.6, hand * hb_, 0.0))
        n_ = 6
        lo, hi = [], []
        for i in range(n_ + 1):
            q = a_.lerp(b_, i / n_)
            zq = deck_near(q.x, q.y) - 0.03
            lo.append(Vector((q.x, q.y, zq)))
            hi.append(Vector((q.x, q.y, zq + 0.7)))
        fc = [(k, k + 1, n_ + 1 + k + 1, n_ + 1 + k) for k in range(n_)]
        th = Vector((-0.04, 0, 0))
        m.add(lo + hi, fc, "upper", False, lambda q: Vector((1.0, 0.0, 0.0)))
        m.add([p + th for p in lo] + [p + th for p in hi], fc, "upper", False, lambda q: Vector((-1.0, 0.0, 0.0)))
        m.add(hi + [p + th for p in hi], [(k, k + 1, n_ + 1 + k + 1, n_ + 1 + k) for k in range(n_)], "upper", False, lambda q: Z)
        if fine:
            for i in range(1, n_ + 1, 2):
                q = lo[i]
                m.box((q.x - 0.25, q.y, q.z + 0.3), (0.45, 0.04, 0.5), "upper", yaw=0.0)
            m.rod(hi[0] + Z * 0.02, hi[-1] + Z * 0.02, 0.025, "upper", sides=6)
        feet.append((bwx, hand * hb_ * 0.5, 0.4, 0.2))
    blocks.append((bwx - 0.7, bwx + 0.8, -hb_, hb_))

    # ---- the bridge: a squared-off house from the forecastle deck to 7.4 m, the wheelhouse its upper half with a row
    # of seven small square ports across its front; on its roof the open compass bridge, its wings out over her side,
    # a solid screen 1.1 m high with a canvas dodger over it, the binocular stands, the 1.5 m rangefinder on its post
    # at the after end and a 60 cm signal lamp at each wing's end; before it the raised tub with gun A's triple 25 mm
    BF, BA = F(0.255), F(0.345)                              # (17.0, 10.8)
    ZR1 = 7.4                                                # (the wheelhouse's roof: the compass bridge's floor)
    HB = 2.5
    m.use("fore")
    plan_b = dhouse(BF, BA, HB, ZR1, r=0.35, part="fore", every=0.9, rows_=(0.0, 0.1, 0.3, 0.46, 0.62, 0.8, 1.0))
    house_plating(plan_b, deck_at(14.0, 0.0), ZR1, belts=(5.35,), every=1.55)
    blocks.append((BA - 0.1, BF + 0.1, -HB - 0.1, HB + 0.1))
    if fine:                                                 # a gutter strip across its front at the wheelhouse's foot
        m.strip([Vector((BF + 0.015, -HB + 0.4, 5.3)), Vector((BF + 0.015, HB - 0.4, 5.3))], [X, X], 0.04, "upper", 0.01)
    # the wheelhouse's ports across its front: seven small squares in their frames (their middles 6.98 m up, so that their
    # sills clear the rim of the tub before the bridge: the review of 2026-11-25 found the helmsman looking at its wall)
    PZW = 6.98
    for k in range(7):
        yy = (k - 3) * 0.66
        c_ = Vector((BF + 0.0, yy, PZW))
        if fine:
            m.box(c_ + X * 0.03, (0.06, 0.5, 0.5), "upper")
            m.box(c_ + X * 0.055, (0.02, 0.4, 0.4), "glass")
            m.box(c_ + X * 0.07 + Z * 0.3, (0.12, 0.56, 0.04), "upper")              # (its eyebrow)
        else:
            m.box(c_ + X * 0.03, (0.04, 0.42, 0.42), "glass")
    for hand in (PORT, STBD):                                # side ports of the wheelhouse and scuttles below
        for xx in (16.0, 15.2):
            c_ = Vector((xx, hand * HB, PZW))
            if fine:
                m.box(c_ + Vector((0, hand * 0.03, 0)), (0.5, 0.06, 0.5), "upper")
                m.box(c_ + Vector((0, hand * 0.055, 0)), (0.4, 0.02, 0.4), "glass")
            else:
                m.box(c_ + Vector((0, hand * 0.03, 0)), (0.42, 0.04, 0.42), "glass")
        for xx in (16.3, 14.9, 13.5):
            wall_scuttle(m, (xx, hand * HB, 5.0), (0, hand, 0), "upper")
        door(12.2, hand * HB, deck_at(12.2, HB) - 0.02, hand)
        wall_scuttle(m, (11.4, hand * HB, 6.6), (0, hand, 0), "upper")
    # its weather (the review of 2026-11-25: her houses were spotless): rust from the scuttles and the ports' sills,
    # from under the wings' edges, salt down its sides; under two of the front's ports
    house_sides(BF, BA, HB, lambda x: deck_at(x, HB), ZR1, (), lambda x: "fore",
                [(14.9, "rust", 4.76, 0.7, 0.05, 0.75), (13.5, "rust", 4.76, 0.3, 0.04, 0.6), (16.3, "rust", 4.76, 0.1, 0.035, 0.45),
                 (15.6, "rust", PZW - 0.3, 1.3, 0.055, 0.7), (11.4, "rust", 6.36, 0.5, 0.045, 0.65), (11.0, "rust", ZR1 - 0.15, 0.6, 0.05, 0.6),
                 (12.9, "salt", ZR1 - 0.15, 1.9, 0.17, 0.17), (14.25, "salt", ZR1 - 0.15, 0.6, 0.12, 0.13), (16.6, "salt", ZR1 - 0.15, 0.45, 0.1, 0.12)])
    wall_run(Vector((BF, -1.32, PZW - 0.3)), -Z, X, 1.0, 0.05, rust=0.6, part="fore")
    wall_run(Vector((BF, 0.76, PZW - 0.3)), -Z, X, 0.75, 0.045, rust=0.5, part="fore")
    m.use("fore")
    # the compass bridge: its floor overhanging the house into wings 6 m across, its after part railed
    CF, CA, CW = BF + 0.15, BA - 0.2, 3.0
    plan_c = Model.round_rect(CA, CF, -CW, CW, 0.9, 4 if fine else 1)
    # (its after corners square)
    plan_c = [(px, py) if px > (CA + CF) * 0.5 else (px, math.copysign(CW, py)) for px, py in plan_c]
    plan_c = [q for i, q in enumerate(plan_c) if i == 0 or (abs(q[0] - plan_c[i - 1][0]) + abs(q[1] - plan_c[i - 1][1])) > 1e-6]
    m.prism(plan_c, ZR1 - 0.1, ZR1, "upper", top_paint="lino", bottom=True)
    if fine:
        # wooden grating over most of its floor (the review of 2026-11-25: the bare lino, mostly in the screen's shadow, read
        # from the battle camera as a black pit), in three panels with walkways of lino between, its slats' gaps across it
        for x0g, x1g, yg in ((CF - 2.75, CF - 0.35, 2.55), (CA + 1.75, CF - 2.95, 2.2), (CA + 0.35, CA + 1.55, 1.25)):
            plank = Model.round_rect(x0g, x1g, -yg, yg, 0.06, 2)
            m.prism(plank, ZR1, ZR1 + 0.04, "planks", top_paint="planks")
            for k in range(1, int((x1g - x0g) / 0.3)):
                m.box((x0g + 0.3 * k, 0.0, ZR1 + 0.045), (0.025, 2 * yg - 0.1, 0.01), "deck_seam")
        for hand in (PORT, STBD):                            # brackets under the wings
            for xx in (CF - 1.0, CF - 2.6, CA + 0.6):
                plate(m, [Vector((xx, hand * (HB - 0.02), ZR1 - 0.1)), Vector((xx, hand * (CW - 0.05), ZR1 - 0.1)), Vector((xx, hand * (HB - 0.02), ZR1 - 0.75))],
                      0.04, "upper")
    # the screen: solid, 1.1 m high round its front and wings back to the rangefinder, a canvas dodger along its top
    SCR = 1.1
    total_c, at_c = S.walk(plan_c)
    scr_pts = []
    nsc = 80 if fine else 16
    for i in range(nsc + 1):
        q, out = at_c(total_c * i / nsc)
        scr_pts.append((q, out))
    screen = [(q, o) for q, o in scr_pts if q.x > CA + 1.25]
    # (order the screen's points from the port wing round the front to the starboard wing)
    screen.sort(key=lambda qo: math.atan2(qo[0].y, qo[0].x - (CA + 1.25)))
    if screen:
        lo_ = [q + Z * (ZR1 - 0.02) for q, _ in screen]
        hi_ = [q + Z * (ZR1 + SCR) for q, _ in screen]
        k_ = len(screen)
        fcs = [(k, k + 1, k_ + k + 1, k_ + k) for k in range(k_ - 1)]
        outs = [o for _, o in screen]
        m.add(lo_ + hi_, fcs, "upper", True, lambda q: (q - Vector((CA + 1.25, 0, q.z))).normalized())
        ins = [q - o * 0.05 for q, o in zip(lo_, outs)], [q - o * 0.05 for q, o in zip(hi_, outs)]
        m.add(ins[0] + ins[1], fcs, "upper", True, lambda q: -(q - Vector((CA + 1.25, 0, q.z))).normalized())
        m.add(hi_ + ins[1], fcs, "upper", False, lambda q: Z)
        if fine:
            # the canvas dodger: a strip of canvas 0.3 m high on light stanchions along the screen's top, leaning out
            dod_lo = [q + o * 0.02 + Z * 0.01 for q, o in zip(hi_, outs)]
            dod_hi = [q + o * 0.1 + Z * 0.3 for q, o in zip(hi_, outs)]
            m.add(dod_lo + dod_hi, fcs, "canvas", True, lambda q: (q - Vector((CA + 1.25, 0, q.z))).normalized())
            m.add([q - o * 0.03 for q, o in zip(dod_lo, outs)] + [q - o * 0.03 for q, o in zip(dod_hi, outs)], fcs, "canvas", True,
                  lambda q: -(q - Vector((CA + 1.25, 0, q.z))).normalized())
            for k in range(0, k_, 5):
                q, o = screen[k]
                m.rod(hi_[k] - o * 0.06, dod_hi[k] - o * 0.06 + Z * 0.02, 0.012, "steel", sides=4)
            for k in range(k_ - 1):
                m.rod(dod_hi[k], dod_hi[k + 1], 0.015, "canvas", sides=4, caps=(False, False))
            # a rolled lip along the screen's top, a moulding round the compass bridge's edge
            for k in range(k_ - 1):
                m.rod(hi_[k] + outs[k] * 0.01, hi_[k + 1] + outs[k + 1] * 0.01, 0.03, "upper", sides=6, caps=(False, False))
            m.strip([q + Z * (ZR1 - 0.05) + o * 0.012 for q, o in screen], outs, 0.05, "upper", 0.0)
            # its plating's butts outside, a stiffening rib at each, and a belt along its middle
            for k in range(3, k_ - 2, 4):
                q, o = screen[k]
                m.box(q + o * 0.02 + Z * (ZR1 + SCR * 0.5), (0.05, 0.05, SCR - 0.12), "upper", yaw=math.degrees(math.atan2(o.y, o.x)))
            m.strip([q + Z * (ZR1 + 0.55) + o * 0.012 for q, o in screen], outs, 0.02, "seam", 0.0)
            # the screen's stiffeners inside
            for k in range(2, k_ - 1, 6):
                q, o = screen[k]
                m.box(q - o * 0.1 + Z * (ZR1 + SCR * 0.5), (0.05, 0.05, SCR - 0.05), "upper")
    # rails round its after part
    if fine:
        rail_pts = [q + Z * (ZR1 - 0.02) for q, _ in scr_pts if q.x <= CA + 1.25]
        rail_pts.sort(key=lambda q: math.atan2(q.y, -(q.x - (CA + 1.25))))
        if len(rail_pts) > 2:
            S.railing(m, rail_pts, high=1.0, every=1.0)
    # binocular stands, the compass binnacle, voice pipes
    if fine:
        for yy in (-2.2, -0.9, 0.9, 2.2):
            bx = CF - 0.55 if abs(yy) < 1.5 else CF - 1.4
            m.lathe((bx, yy, ZR1), Z, [(0.0, 0.12), (0.04, 0.08), (1.05, 0.06), (1.1, 0.09)], "upper", 10)
            m.box((bx, yy, ZR1 + 1.2), (0.12, 0.3, 0.12), "steel", yaw=0.0)
            for s in (-1, 1):
                m.rod((bx - 0.02, yy + s * 0.08, ZR1 + 1.2), (bx + 0.3, yy + s * 0.09, ZR1 + 1.22), 0.04, "steel", sides=8)
                m.disc((bx + 0.3, yy + s * 0.09, ZR1 + 1.22), X, 0.035, "lens", 8)
        m.lathe((CF - 1.9, 0, ZR1 + 0.04), Z, [(0.0, 0.25), (0.06, 0.2), (0.95, 0.2), (1.0, 0.24)], "upper", 16)                 # the binnacle
        m.lathe((CF - 1.9, 0, ZR1 + 1.04), Z, [(0.0, 0.24), (0.1, 0.24), (0.22, 0.18), (0.3, 0.0)], "brass_dull", 16)
        for s in (-1, 1):
            m.rod((CF - 1.4, s * 0.6, ZR1), (CF - 1.4, s * 0.6, ZR1 + 1.0), 0.04, "brass_dull", sides=8)      # voice pipes
            m.lathe((CF - 1.4, s * 0.6, ZR1 + 1.0), Z, [(0.0, 0.04), (0.1, 0.08), (0.12, 0.08)], "brass_dull", 8)
    # the rangefinder: a bar 1.5 m long on its post at the after end, with its eyepieces and a canvas hood
    RX = CA + 1.0
    m.lathe((RX, 0, ZR1), Z, [(0.0, 0.25), (0.06, 0.15), (1.5, 0.12), (1.6, 0.2), (1.7, 0.2)], "upper", 16 if fine else 6)
    m.box((RX, 0, ZR1 + 1.85), (0.38, 0.4, 0.3), "upper")
    m.rod((RX, -0.75, 9.45), (RX, 0.75, 9.45), 0.09, "upper", sides=14 if fine else 6)
    for s in (-1, 1):
        m.lathe((RX, s * 0.75, 9.45), Y * s, [(0.0, 0.13), (0.1, 0.13), (0.12, 0.08)], "upper", 14 if fine else 6)
        if fine:
            m.disc((RX + 0.13, s * 0.74, 9.45), X, 0.06, "black", 10)
    if fine:
        m.rod((RX - 0.15, -0.18, 9.4), (RX - 0.35, -0.18, 9.4), 0.03, "steel", sides=6)
        m.rod((RX - 0.15, 0.18, 9.4), (RX - 0.35, 0.18, 9.4), 0.03, "steel", sides=6)
        m.box((RX - 0.4, 0.0, ZR1 + 0.6), (0.3, 0.3, 0.04), "upper")
    # the signal lamps at the wings' ends
    for hand in (PORT, STBD):
        lxp = CF - 2.0
        lyp = hand * (CW - 0.35)
        m.lathe((lxp, lyp, ZR1), Z, [(0.0, 0.15), (0.05, 0.1), (1.15, 0.07), (1.2, 0.12)], "upper", 12 if fine else 6)
        m.lathe((lxp - 0.25, lyp, ZR1 + 1.48), X, [(0.0, 0.2), (0.08, 0.3), (0.45, 0.3), (0.5, 0.31)], "upper", 18 if fine else 6, caps=(True, False))
        m.disc((lxp + 0.26, lyp, ZR1 + 1.48), X, 0.27, "lens", 18 if fine else 6)
        if fine:
            m.box((lxp, lyp, ZR1 + 1.24), (0.2, 0.7, 0.05), "steel")
            for s in (-1, 1):
                m.box((lxp, lyp + s * 0.33, ZR1 + 1.36), (0.12, 0.04, 0.26), "steel")
            m.rod((lxp - 0.25, lyp, ZR1 + 1.48), (lxp - 0.6, lyp, ZR1 + 1.38), 0.02, "steel", sides=5)
            for k in range(5):
                m.box((lxp + 0.27, lyp, ZR1 + 1.27 + 0.085 * k), (0.02, 0.56, 0.02), "black")
    # ladders up her bridge's after end, port and starboard
    for hand in (PORT, STBD):
        inclined_ladder(m, (BA - 1.6, hand * 1.65, deck_at(BA - 1.6, 1.65) - 0.02), (BA + 0.05, hand * 1.65, ZR1), wide=0.6)
        feet.append((BA - 1.6, hand * 1.65, 0.35, 0.2))
    # a door in its after wall, a vent and a locker
    door(BA, 0.0, deck_at(BA, 0.0) - 0.02, -1, wall_x=True)

    # the tub before the bridge: a round tub 3.2 m across on a short round trunk, its floor 1.2 m over the deck and its
    # wall 0.4 m clear of the bridge's front (the review of 2026-11-25: it ran into the bridge's front and stood over the
    # wheelhouse's ports), with gun A's triple 25 mm in it (a twin before 1944)
    TX = F(0.235) + 0.6
    tz0 = deck_at(TX, 0.0) - 0.03
    TF = tz0 + 1.2
    m.use("fore")
    m.lathe((TX, 0, tz0), Z, [(0.0, 0.95), (0.08, 0.9), (TF - tz0 - 0.2, 0.9), (TF - tz0, 1.6)], "upper", 32 if fine else 8, caps=(False, False))
    m.disc((TX, 0, TF - 0.01), -Z, 1.6, "upper", 32 if fine else 8)
    kb_tub(m, (TX, 0, TF), 1.6, 1.0, fine)
    tub_runs((TX, 0, TF), 1.6, TF + 1.0, "fore", [(55, "rust", 0.6, 0.05, 0.7), (95, "salt", 0.85, 0.14, 0.16), (140, "rust", 0.4, 0.045, 0.6),
                                                   (-50, "rust", 0.75, 0.05, 0.75), (-100, "salt", 0.45, 0.12, 0.13), (-140, "rust", 0.3, 0.04, 0.55),
                                                   (-20, "rust", 0.5, 0.045, 0.6)])
    m.use("fore")
    if fine:
        S.ladder(m, (TX + 0.0, -0.9, tz0), TF + 1.0, (0, -1, 0), wide=0.42)
    (kb_twin25 if early else kb_triple25)(yard, TX, 0.0, TF + 0.02, facing=0.0, lift=15.0)
    feet.append((TX, 0.0, 0.95, 0.4))
    blocks.append((TX - 1.0, TX + 1.0, -1.0, 1.0))

    # ---- the tripod foremast abaft the bridge: its main leg upright, two legs splayed to the forecastle's edges
    # either side and raked aft; the railed platform at 12.3 m with the Type 22 radar's two horns side by side on their
    # office, looking ahead (trained by hand: `radar.1`); the signal yard at 14.5 m and the topmast to 17.5 ----------
    MX = F(0.355)
    mz0 = deck_at(MX, 0.0) - 0.03
    PZ = 12.3
    m.use("fore")
    m.rod((MX, 0, mz0), (MX, 0, PZ), 0.18, "mast", rb=0.16, sides=16 if fine else 6)
    m.lathe((MX, 0, mz0), Z, [(0.0, 0.32), (0.05, 0.28), (0.12, 0.2)], "mast", 16 if fine else 6)
    LX0 = 8.95
    for hand in (PORT, STBD):
        fy = hand * (half_near(LX0) - 0.4)
        fz = deck_at(LX0, fy) - 0.03
        top_ = Vector((MX - 0.05, 0.0, PZ - 1.0))
        m.rod((LX0, fy, fz), top_, 0.13, "mast", rb=0.11, sides=12 if fine else 6)
        m.box((LX0, fy, fz + 0.03), (0.45, 0.45, 0.06), "mast")
        if fine:
            for t in (0.35, 0.68):                           # its stays across to the main leg
                q = Vector((LX0, fy, fz)).lerp(top_, t)
                m.rod(q, Vector((MX, 0, q.z + 0.4)), 0.04, "mast", sides=6)
        feet.append((LX0, fy, 0.3, 0.3))
    # the platform: 2.4 m by 2.0, railed, on brackets (not before 1944: a plain tripod and its yard)
    PX0, PX1, PHW = MX + 1.6, MX - 0.8, 1.0
    plan_p = Model.round_rect(PX1, PX0, -PHW, PHW, 0.15, 2 if fine else 1)
    if not early:
        m.prism(plan_p, PZ - 0.08, PZ, "upper", top_paint="deck", bottom=True)
    if fine:
        if not early:
            S.railing(m, [Vector((px, py, PZ)) for px, py in plan_p] + [Vector((plan_p[0][0], plan_p[0][1], PZ))], high=0.95, every=0.8)
            for s in (-1, 1):
                m.rod((MX, s * 0.15, PZ - 1.6), (PX0 - 0.1, s * 0.85, PZ - 0.08), 0.045, "mast", sides=6)
                m.rod((MX, s * 0.15, PZ - 1.6), (PX1 + 0.1, s * 0.85, PZ - 0.08), 0.045, "mast", sides=6)
        S.ladder(m, (MX - 0.18, 0, mz0 + 0.3), PZ if not early else 13.9, (-1, 0, 0), wide=0.36)
    # the Type 22: its office (a box 1 m high) on the platform's fore part, the two horns side by side on it
    RX2 = MX + 0.95
    if not early:
        rad = m.part("radar.1", "fore", (RX2, 0.0, PZ), axis=(0, 0, -1), limits=[-180, 180], kind="turn",
                     note="the Type 22 surface-search radar's two horns: trained by hand toward a contact (plus clockwise from above); rests looking ahead")
        m.use(rad)
        if fine:
            eased_box(m, (RX2, 0, PZ + 0.5), X, Z, (1.0, 1.1, 1.0), "radar", r=0.06, bevel=0.03)
            m.box((RX2 - 0.51, 0.0, PZ + 0.45), (0.04, 0.55, 0.8), "door")
        else:
            m.box((RX2, 0, PZ + 0.5), (1.0, 1.1, 1.0), "radar")
    for s in ((-1, 1) if not early else ()):                 # (sending to port, receiving to starboard: two horns 1.2 m long, 0.6 m across)
        hy = s * 0.36
        back, mouth = RX2 - 0.45, RX2 + 0.75
        hz = PZ + 1.0 + 0.36

        def ring(xx, w_, h_, hy=hy, hz=hz):
            return [Vector((xx, hy + w_ * sy * 0.5, hz + h_ * sz * 0.5)) for sy, sz in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
        m.skin([ring(back, 0.14, 0.14), ring(mouth, 0.6, 0.6)], "radar", caps=(True, False), smooth=False)
        m.add(ring(mouth - 0.03, 0.56, 0.56) + [Vector((mouth - 0.03, hy, hz))], [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)], "black", False, lambda q: X)
        m.box((back - 0.1, hy, hz), (0.2, 0.12, 0.12), "radar")
        m.rod((RX2 - 0.1, hy, PZ + 1.0), (RX2 - 0.1, hy, hz - 0.05), 0.05, "radar", sides=8)
        if fine:
            for t_ in (0.35, 0.7):                           # (the horns' flanges)
                m.skin([ring(lerp(back, mouth, t_) - 0.015, lerp(0.14, 0.6, t_) + 0.03, lerp(0.14, 0.6, t_) + 0.03),
                        ring(lerp(back, mouth, t_) + 0.015, lerp(0.14, 0.6, t_) + 0.03, lerp(0.14, 0.6, t_) + 0.03)], "radar", caps=(False, False), smooth=False)
    m.use("fore")
    # above the platform: the main leg on up to the signal yard and the topmast to the truck
    m.rod((MX, 0, PZ), (MX, 0, 14.6), 0.14, "mast", rb=0.12, sides=12 if fine else 6)
    m.rod((MX, 0, 14.4), (MX, 0, 17.5), 0.075, "mast", rb=0.045, sides=10 if fine else 4)
    m.lathe((MX, 0, 17.5), Z, [(0.0, 0.07), (0.06, 0.07), (0.09, 0.0)], "mast", 8)
    m.rod((MX, -2.25, 14.5), (MX, 2.25, 14.5), 0.06, "mast", rb=0.06, sides=8 if fine else 4)          # the signal yard, 4.5 m
    if fine:
        m.box((MX, 0, 14.5), (0.22, 0.3, 0.2), "mast")
        for s in (-1, 1):
            m.rod((MX, 0, 13.7), (MX, s * 1.6, 14.47), 0.025, "mast", sides=5)       # (its braces)
            for t in (0.45, 0.85):
                m.ball((MX, s * 2.25 * t, 14.45), 0.05, "steel", 6, 4)             # (halyard blocks)
            # halyards from the yard down to the bridge's after rail
            m.rod((MX, s * 2.1, 14.45), (CA + 0.1, s * 2.6, ZR1 + 1.0), 0.008, "rope", sides=3)
        m.lathe((MX, 0, 16.2), Z, [(0.0, 0.12), (0.08, 0.12)], "mast", 10)          # (a light's platform)
        m.rod((MX, 0, 16.3), (MX + 0.3, 0, 16.3), 0.02, "mast", sides=4)
        m.lathe((MX + 0.3, 0, 16.25), Z, [(0.0, 0.06), (0.15, 0.06)], "lens", 8)
    blocks.append((MX - 0.4, MX + 0.4, -0.4, 0.4))
    yard.fire_points.append((BA + 1.0, 0.0, ZR1))

    # ---- the break of the forecastle: its bulkhead down to the main deck, two doors in it, a ladder each side up to
    # the forecastle and a rail along its edge ----------------------------------------------------------------------
    KX = h.step_at
    zlow = deck_at(KX - 0.2, 0.0)
    m.use("fore")
    hk = half_near(KX - 0.1) - 0.04
    pl = [Vector((KX - 0.02, -hk, deck(KX - 0.1) - 0.06)), Vector((KX - 0.02, hk, deck(KX - 0.1) - 0.06)),
          Vector((KX - 0.02, hk, deck(KX + 0.1) - 0.0)), Vector((KX - 0.02, -hk, deck(KX + 0.1) - 0.0))]
    m.add(pl, [(0, 1, 2, 3)], "upper", False, lambda q: -X)
    if fine:
        m.strip([Vector((KX - 0.03, -hk + 0.1, 3.2)), Vector((KX - 0.03, hk - 0.1, 3.2))], [-X, -X], 0.01, "seam", 0.006)
        for yy in (-3.4, -1.8, 1.8, 3.4):
            m.strip([Vector((KX - 0.03, yy, zlow + 0.05)), Vector((KX - 0.03, yy, 4.25))], [-X, -X], 0.01, "seam", 0.006)
    for hand in (PORT, STBD):
        door(KX - 0.02, hand * 1.25, zlow - 0.02, -1, wall_x=True)
        wall_scuttle(m, (KX - 0.02, hand * 3.6, 3.55), (-1, 0, 0), "upper")
    for hand in (PORT, STBD):
        yl = hand * 2.95
        foot_ = (KX - 1.55, yl, deck_at(KX - 1.55, 2.95) - 0.02)
        yard.on(KX - 1.0)
        inclined_ladder(m, foot_, (KX + 0.05, yl, deck(KX + 0.1) + 0.2), wide=0.6)
        feet.append((KX - 1.55, yl, 0.35, 0.2))
    m.use("fore")
    if fine:
        for y0_, y1_ in ((-hk + 0.08, -3.3), (-2.6, 2.6), (3.3, hk - 0.08)):
            S.railing(m, [Vector((KX + 0.08, y0_, deck_at(KX + 0.1, y0_) - 0.02)), Vector((KX + 0.08, y1_, deck_at(KX + 0.1, y1_) - 0.02))], high=1.0, every=1.4)

    # ---- the casing over her machinery: 2 m high, 4.8 m across (her gangways 1.8 m clear), in two lengths either
    # side of her break; on it the funnel, two cowls, the engine room's skylight, the searchlight on its raised
    # platform and gun B's triple 25 mm in its tub ------------------------------------------------------------------
    CX0, CX1, CH = 6.95, F(0.62), 2.4
    ZC = 4.3                                                 # (its roof)
    plan_k1 = dhouse(CX0, BX, CH, ZC, r=0.3, square=(False, True), part="fore", every=1.0, rows_=(0.0, 0.12, 0.4, 0.75, 1.0))
    plan_k2 = dhouse(BX, CX1, CH, ZC, r=0.3, square=(True, False), part="aft", every=1.0, rows_=(0.0, 0.12, 0.4, 0.75, 1.0))
    house_plating(plan_k1, 2.3, ZC, belts=(3.3,), every=1.5)
    house_plating(plan_k2, 2.2, ZC, belts=(3.3,), every=1.5)
    blocks.append((CX1 - 0.1, CX0 + 0.1, -CH - 0.1, CH + 0.1))
    DOORS = []
    for hand in (PORT, STBD):
        for dx_ in (5.4, -6.4):
            yard.on(dx_)
            door(dx_, hand * CH, deck_at(dx_, CH) - 0.02, hand)
            DOORS.append(dx_)
        for sx_ in (4.0, 2.4, -1.0, -3.4, -4.6):
            yard.on(sx_)
            wall_scuttle(m, (sx_, hand * CH, 3.45), (0, hand, 0), "upper", r=0.13)
    # its stiffeners, its gutters and its weather: rust from two of its scuttles and the doors' hinges, from under the
    # roof's edge; salt in broad runs between
    house_sides(CX0, CX1, CH, lambda x: deck_at(x, CH), ZC, (6.3, 3.2, 0.4, -5.3, -7.6), lambda x: "fore" if x > BX else "aft",
                [(2.4, "rust", 3.25, 0.75, 0.045, 0.75), (-3.4, "rust", 3.25, 0.9, 0.05, 0.8), (4.0, "rust", 3.25, 0.12, 0.035, 0.5),
                 (5.85, "rust", deck_at(5.85, CH) + 1.36, 0.55, 0.04, 0.6), (-5.95, "rust", deck_at(-5.95, CH) + 1.36, 0.6, 0.04, 0.65),
                 (1.5, "rust", ZC - 0.1, 1.2, 0.06, 0.7), (-7.0, "rust", ZC - 0.1, 1.5, 0.07, 0.8),
                 (4.75, "salt", ZC - 0.1, 0.55, 0.12, 0.14), (1.0, "salt", ZC - 0.1, 1.6, 0.17, 0.17), (-0.45, "salt", ZC - 0.1, 0.7, 0.13, 0.13),
                 (-4.05, "salt", ZC - 0.1, 0.45, 0.11, 0.12), (-7.3, "salt", ZC - 0.1, 1.2, 0.12, 0.16)])
    yard.on(CX0)
    door(CX0, 0.0, deck_at(CX0, 0.0) - 0.02, 1, wall_x=True)
    if fine:                                                 # rails round the casing's roof
        for part_, pts_ in (("fore", [(CX0 - 0.15, -CH + 0.1), (CX0 - 0.15, CH - 0.1)]),):
            m.use(part_)
            S.railing(m, [Vector((px, py, ZC)) for px, py in pts_], high=0.9, every=1.2)
        for hand in (PORT, STBD):
            for x0_, x1_ in ((CX0 - 0.15, BX + 0.12), (BX - 0.12, CX1 + 0.6)):
                m.use(yard.half((x0_ + x1_) * 0.5))
                S.railing(m, [Vector((x0_, hand * (CH - 0.1), ZC)), Vector((x1_, hand * (CH - 0.1), ZC))], high=0.9, every=1.4)
    # the engine room's skylight: a low box with its glazed lids, forward of the funnel
    SKX = 3.0 + 2.2
    m.use("fore")
    m.box((SKX, 0, ZC + 0.3), (1.6, 1.3, 0.6), "upper")
    if fine:
        for s in (-1, 1):
            hinge = Vector((SKX, 0.0, ZC + 0.62))
            lid = Vector((0, s * math.cos(math.radians(25.0)), -math.sin(math.radians(25.0))))
            plate(m, [hinge - X * 0.75, hinge + X * 0.75, hinge + X * 0.75 + lid * 0.7, hinge - X * 0.75 + lid * 0.7], 0.03, "upper")
            for k in range(3):
                m.box((SKX - 0.5 + 0.5 * k, s * 0.33, ZC + 0.56), (0.25, 0.25, 0.04), "glass", roll=25.0 * s)
    # the funnel: one, upright and oval (3.0 m by 2.2), from the casing's roof to 9.4 m, a black band round its top
    # half metre, a thin cap band, its steam pipe up its after face; welded, in three belts
    fx = F(0.5)
    FL, FW = 3.0, 2.2
    ztop0 = 9.4
    m.use(yard.half(fx))
    nf_ = 36 if fine else 12

    def fpt(i, k=1.0):
        a_ = 2 * math.pi * i / nf_
        return fx + math.cos(a_) * FL * 0.5 * k, math.sin(a_) * FW * 0.5 * k
    base_z = ZC + 0.35
    hs = (0.0, 0.12, 0.26, 0.38, 0.48, 0.57, 0.65, 0.72, 0.78, 0.83, 0.88, 0.92) if fine else (0.0, 0.5)     # (closer near the top, where its soot runs out in tongues)
    frings = []
    for t in hs:
        frings.append([Vector((px, py, base_z + (ztop0 - 0.5 - base_z) * t / 0.92)) for px, py in (fpt(i) for i in range(nf_))])
    frings.append([Vector((px, py, ztop0 - 0.5)) for px, py in (fpt(i) for i in range(nf_))])
    frings.append([Vector((px, py, ztop0 - 0.25)) for px, py in (fpt(i) for i in range(nf_))])
    frings.append([Vector((px, py, ztop0)) for px, py in (fpt(i) for i in range(nf_))])
    first = len(m.verts)
    m.skin(frings, lambda mid, n_: "funnel_top" if mid.z > ztop0 - 0.52 else "upper", (False, False))
    rg_f = random.Random(911)
    tongue = [rg_f.uniform(-1.0, 1.0) for _ in range(nf_)]
    tongue = [0.6 * tongue[j] + 0.2 * (tongue[j - 1] + tongue[(j + 1) % nf_]) for j in range(nf_)]
    for ri, ring in enumerate(frings):
        for j, q in enumerate(ring):
            # (its soot in uneven tongues, longest down its after face, each fading softly to nothing: the review of
            #  2026-11-25 found a ruled band)
            aft_ = 0.5 - (q.x - fx) / FL
            reach = 1.2 + 2.5 * aft_ ** 1.3 + 0.9 * tongue[j] * (0.4 + aft_) + 0.3 * noise.noise(Vector((q.x * 1.1, q.y * 1.1, 4.2)))
            dz_ = ztop0 - q.z
            v_ = min(1.0, max(0.0, 1.0 - dz_ / max(reach, 0.5))) ** 1.3
            m.vsoot[first + ri * nf_ + j] = 0.8 * v_
            pre_wear[_key(q)] = 0.35 * v_
    lip = [[Vector((px, py, ztop0 + dz)) for px, py in (fpt(i, k) for i in range(nf_))] for k, dz in ((1.03, 0.0), (1.03, 0.15), (0.98, 0.17))]
    m.skin([frings[-1]] + lip, "funnel_top", (False, False))               # (the cap band, 0.15 m)
    mouth = [Vector((px, py, ztop0 + 0.17)) for px, py in (fpt(i, 0.92) for i in range(nf_))]
    m.add(lip[-1] + mouth, [(k, (k + 1) % nf_, nf_ + (k + 1) % nf_, nf_ + k) for k in range(nf_)], "black", False, lambda q: Z)
    low = [Vector((px, py, ztop0 - 1.4)) for px, py in (fpt(i, 0.92) for i in range(nf_))]
    m.skin([low, mouth], "black", (True, False), inside=True, cap_paint="black")
    cas = [[Vector((px, py, z_)) for px, py in (fpt(i, k) for i in range(nf_))] for k, z_ in ((1.18, ZC - 0.03), (1.18, base_z - 0.1), (1.0, base_z))]
    m.skin(cas, "upper", (False, False))
    if fine:
        nrm_ = [Vector((math.cos(2 * math.pi * i / nf_) / FL, math.sin(2 * math.pi * i / nf_) / FW, 0.0)).normalized() for i in range(nf_)]

        def fz_at(t):
            return base_z + (ztop0 - 0.5 - base_z) * t
        belts_t = (0.35, 0.7)
        for t in belts_t:
            rings_b = [[Vector((px, py, fz_at(t) + dz)) for px, py in (fpt(i, k) for i in range(nf_))] for k, dz in ((1.0, -0.03), (1.008, -0.025), (1.008, 0.025), (1.0, 0.03))]
            m.skin(rings_b, "upper", (False, False))
        for bi, (t0, t1) in enumerate(zip((0.0,) + belts_t, belts_t + (1.0,))):
            for k in range(4):
                i = int(round((k + 0.5 * (bi % 2)) * nf_ / 4 + 2)) % nf_
                px, py = fpt(i, 1.004)
                z0, z1 = fz_at(t0) + 0.06, fz_at(t1) - 0.06
                if z1 - z0 > 0.3:
                    m.strip([Vector((px, py, z0)), Vector((px, py, (z0 + z1) * 0.5)), Vector((px, py, z1))], [nrm_[i]] * 3, 0.01, "seam", 0.006)
        # the steam pipe up its after face, clipped to it; the siren's pipe forward
        for side_, off, r_, over in ((-1, 0.0, 0.12, 0.5), (1, 0.3, 0.055, -0.6)):
            px_ = fx + side_ * (FL * 0.5 + r_ + 0.06)
            b0 = Vector((px_, off, base_z - 0.1))
            b1 = Vector((px_, off, ztop0 + over))
            m.rod(b0, b1, r_, "upper", sides=10)
            m.lathe(b1 - Z * 0.02, Z, [(0.0, r_), (0.08, r_ * 1.4), (0.18, r_ * 1.4)], "black", 10)
            for share in (0.3, 0.6, 0.85):
                q = b0.lerp(b1, share)
                m.box(q - X * side_ * (r_ + 0.04), (r_ + 0.1, r_ * 2.2, 0.05), "upper")
            if side_ > 0:
                m.lathe(b1 + Z * 0.12, Z, [(0.0, 0.07), (0.2, 0.1), (0.24, 0.04)], "brass_dull", 8)
        # its foot's ladder rungs up its side (for the men who clean its top)
        for k in range(14):
            zz = base_z + 0.4 + 0.33 * k
            if zz > ztop0 - 0.3:
                break
            px, py = fx - 0.6, FW * 0.5 * math.sqrt(max(0.0, 1.0 - (0.6 / (FL * 0.5)) ** 2))
            m.rod((px - 0.15, py + 0.12, zz), (px + 0.15, py + 0.12, zz), 0.015, "upper", sides=4)
            m.rod((px - 0.15, py, zz), (px - 0.15, py + 0.12, zz), 0.015, "upper", sides=4)
            m.rod((px + 0.15, py, zz), (px + 0.15, py + 0.12, zz), 0.015, "upper", sides=4)
    m.socket("funnel.1", (fx, 0, ztop0 + 0.4), (-0.2, 0, 1), yard.half(fx), "the funnel's mouth: her smoke rises here, more when she works up speed")
    yard.soot_at.append((fx, 0, ztop0, FL))
    yard.fire_points.append((fx, 0.0, ZC))
    # two cowl ventilators forward of the funnel, their bells to the wind
    for hand in (PORT, STBD):
        cowl_vent(yard, F(0.45), hand * 1.35, ZC - 0.02, high=1.9, r=0.35, facing=0.0 if hand == PORT else 0.0)
        feet.append((F(0.45), hand * 1.35, 0.3, 0.2))
    # the searchlight: a 90 cm lamp on a round platform raised 1.5 m on its post, railed, a ladder up to it
    SLX = BX - 1.6
    SLZ = ZC + 1.5
    m.use("aft")
    m.lathe((SLX, 0, ZC - 0.02), Z, [(0.0, 0.3), (0.06, 0.22), (1.42, 0.2), (1.5, 0.3)], "upper", 16 if fine else 6)
    m.lathe((SLX, 0, SLZ - 0.08), Z, [(0.0, 0.95), (0.08, 0.95)], "upper", 28 if fine else 8, caps=(True, True))
    m.disc((SLX, 0, SLZ + 0.002), Z, 0.94, "deck", 28 if fine else 8)
    if fine:
        S.railing(m, [Vector((SLX + math.cos(2 * math.pi * k / 12) * 0.9, math.sin(2 * math.pi * k / 12) * 0.9, SLZ)) for k in range(12)]
                  + [Vector((SLX + 0.9 * math.cos(2 * math.pi * 11.6 / 12), 0.9 * math.sin(2 * math.pi * 11.6 / 12), SLZ))], high=0.9, every=0.6)
        for s in (-1, 1):
            m.rod((SLX + s * 0.7, 0.0, ZC), (SLX + s * 0.2, 0.0, SLZ - 0.5), 0.04, "upper", sides=6)
        S.ladder(m, (SLX + 0.3, 0.92, ZC), SLZ, (0, 1, 0), wide=0.36)
    m.lathe((SLX, 0, SLZ), Z, [(0.0, 0.25), (0.08, 0.18), (0.5, 0.15), (0.55, 0.0)], "upper", 14 if fine else 6)
    m.box((SLX, 0, SLZ + 0.6), (0.3, 1.25, 0.12), "upper")
    for s in (-1, 1):
        m.box((SLX, s * 0.58, SLZ + 0.85), (0.18, 0.08, 0.6), "upper")
    m.lathe((SLX - 0.45, 0, SLZ + 1.05), X, [(0.0, 0.25), (0.15, 0.5), (0.8, 0.5), (0.85, 0.52), (0.9, 0.52)], "upper", 24 if fine else 8, caps=(True, False))
    m.disc((SLX + 0.45, 0, SLZ + 1.05), X, 0.48, "lens", 24 if fine else 8)
    if fine:
        m.lathe((SLX - 0.1, 0, SLZ + 1.5), Z, [(0.0, 0.1), (0.2, 0.08), (0.24, 0.0)], "upper", 10)
        for k in range(6):
            m.box((SLX + 0.465, 0, SLZ + 0.65 + 0.16 * k), (0.02, 0.98 * math.sqrt(max(0.0, 1.0 - ((0.16 * k - 0.4) / 0.5) ** 2)), 0.02), "black")
    # gun B's triple 25 mm in its tub at the casing's after end, facing aft
    TBX = F(0.6) + 0.1
    m.use("aft")
    kb_tub(m, (TBX, 0, ZC), 1.55, 1.0, fine)
    tub_runs((TBX, 0, ZC), 1.55, ZC + 1.0, "aft", [(70, "rust", 0.7, 0.05, 0.75), (120, "salt", 0.7, 0.14, 0.17), (-55, "salt", 0.4, 0.12, 0.12),
                                                    (-100, "rust", 0.6, 0.05, 0.7), (-150, "rust", 0.35, 0.04, 0.55), (160, "rust", 0.5, 0.045, 0.6)])
    m.use("aft")
    (kb_twin25 if early else kb_triple25)(yard, TBX, 0.0, ZC + 0.02, facing=180.0, lift=15.0)
    blocks.append((TBX - 1.6, TBX + 1.6, -1.6, 1.6))
    yard.fire_points.append((TBX, 0.0, ZC))

    # ---- her boats, turned out on radial davits at the main deck's edge abreast the casing's after end: the 7 m motor
    # cutter to port, the 6 m cutter to starboard ---------------------------------------------------------------------
    dav_feet = []                                            # (where her davits stand at the deck's edge: (x, hand), for the weeps from them)
    for hand, long_, beam_, motor in ((PORT, 7.0, 2.05, True), (STBD, 6.0, 1.85, False)):
        bx_ = F(0.585)
        ed = half_near(bx_)
        zd_ = deck(bx_)
        by_ = hand * (ed + beam_ * 0.5 + 0.35)
        gz = zd_ + 1.25
        m.use("aft")
        kb_boat(m, Vector((bx_, by_, gz)), long_, beam_, motor, fine)
        heads = []
        for dxs in (-1, 1):
            dx_ = bx_ + dxs * (long_ * 0.5 - 0.75)
            foot_ = Vector((dx_, hand * (half_near(dx_) - 0.18), deck_at(dx_, half_near(dx_) - 0.18) - 0.03))
            headz = gz + 2.0
            pts = [foot_, foot_ + Z * (headz - 0.7 - foot_.z)]
            for k in range(1, 7):                            # (its arm curving out over the boat: `by_ - foot_.y` carries the side's sign)
                a_ = math.radians(90.0 * k / 6)
                pts.append(Vector((dx_, foot_.y + (by_ - foot_.y) * (1.0 - math.cos(a_)), headz - 0.7 + 0.7 * math.sin(a_))))
            for a_, b_ in zip(pts, pts[1:]):
                m.rod(a_, b_, 0.085, "upper", rb=0.075, sides=10 if fine else 4)
            m.lathe(foot_, Z, [(0.0, 0.22), (0.05, 0.16), (0.2, 0.11)], "upper", 12 if fine else 4)
            head = pts[-1]
            heads.append(head)
            m.ball(head, 0.09, "upper", 8, 4)
            hook = Vector((dx_, by_, gz + 0.35))
            m.box(head - Z * 0.25, (0.12, 0.1, 0.22), "steel")
            m.rod(head - Z * 0.35, hook, 0.02, "rope", sides=4)
            m.rod(head - Z * 0.35 + X * 0.08, hook + X * 0.08, 0.02, "rope", sides=4)
            m.box(hook, (0.12, 0.12, 0.15), "steel")
            m.rod(hook - Z * 0.07, hook - Z * 0.4, 0.02, "steel", sides=4)
            feet.append((dx_, foot_.y, 0.25, 0.4))
            dav_feet.append((dx_, hand))
        if fine:                                             # (the gripes over her, to the davits' heads)
            for dxs in (-1, 1):
                dx_ = bx_ + dxs * (long_ * 0.5 - 1.3)
                m.rod(Vector((dx_, by_ - hand * beam_ * 0.5, gz + 0.1)), Vector((dx_, by_ + hand * beam_ * 0.5 * 0.4, gz + 0.3)), 0.02, "canvas", sides=4)
            # (the span wire between the davits' heads, its ends in their balls: the review of 2026-11-25 found a spar
            #  hanging in the air 0.7 m under where the heads should be)
            m.rod(heads[0] - Z * 0.03, heads[1] - Z * 0.03, 0.018, "rope", sides=5)

    # ---- the mainmast: a pole stepped on the main deck between the casing and the after deckhouse, to 13.5 m; a gaff
    # for her ensign at sea, a short spreader for her aerials, the Type 13 air-warning ladder on its head (`radar.2`) --
    MMX = F(0.63)
    mmz = deck_at(MMX, 0.0) - 0.03
    m.use("aft")
    m.rod((MMX, 0, mmz), (MMX, 0, 13.5), 0.13, "mast", rb=0.07, sides=14 if fine else 6)
    m.lathe((MMX, 0, mmz), Z, [(0.0, 0.3), (0.05, 0.26), (0.3, 0.14)], "mast", 14 if fine else 6)
    m.lathe((MMX, 0, 13.5), Z, [(0.0, 0.07), (0.05, 0.08), (0.1, 0.0)], "mast", 8)
    if fine:
        for s in (-1, 1):                                    # (its shrouds to the deck's edges, with their bottlescrews)
            fz_ = Vector((MMX - 0.8, s * (half_near(MMX - 0.8) - 0.2), deck_at(MMX - 0.8, half_near(MMX - 0.8) - 0.2) - 0.02))
            m.rod(fz_, Vector((MMX, s * 0.08, 11.0)), 0.014, "rope", sides=4)
            m.rod(fz_, fz_ + (Vector((MMX, s * 0.08, 11.0)) - fz_).normalized() * 0.45, 0.03, "steel", sides=6)
            m.box(fz_ + Z * 0.02, (0.2, 0.12, 0.05), "steel")
        S.ladder(m, (MMX + 0.13, 0, mmz + 0.4), 10.2, (1, 0, 0), wide=0.34)
    m.rod((MMX, -1.4, 11.6), (MMX, 1.4, 11.6), 0.045, "mast", sides=8 if fine else 4)                         # (the spreader)
    gaff_end = Vector((MMX - 2.6, 0, 11.9))
    m.rod((MMX - 0.1, 0, 10.4), gaff_end, 0.05, "mast", rb=0.035, sides=8 if fine else 4)                       # (the gaff)
    if fine:
        m.box((MMX - 0.12, 0, 10.4), (0.12, 0.2, 0.2), "mast")
        m.rod((MMX, 0, 12.9), gaff_end + X * 0.2, 0.01, "rope", sides=3)                                       # (its peak halyard)
        m.ball(gaff_end, 0.05, "steel", 6, 4)
    m.socket("ensign", tuple(gaff_end - Z * 0.1), (-1, 0, 0), "aft", "her ensign flies from the mainmast's gaff at sea (from the stern staff in harbour)")
    # the Type 13: a ladder of light tubes 0.5 m wide and 2 m tall on brackets off the masthead's fore side
    if not early:
        r13 = m.part("radar.2", "aft", (MMX, 0.0, 13.0), kind="fixed", note="the Type 13 air-warning radar's ladder aerial on the mainmast's head (from mid 1944)")
        m.use(r13)
        lx13 = MMX + 0.45
        for s in (-1, 1):
            m.rod((lx13, s * 0.25, 12.4), (lx13, s * 0.25, 14.4), 0.028, "radar", sides=8 if fine else 4)
        for k in range(9 if fine else 3):
            zz = 12.5 + 1.8 * k / (8 if fine else 2)
            m.rod((lx13, -0.25, zz), (lx13, 0.25, zz), 0.018, "radar", sides=6 if fine else 4)
        for zz in (12.7, 14.0):
            m.rod((MMX + 0.05, 0, zz), (lx13, 0, zz), 0.035, "radar", sides=6)
            m.box((MMX + 0.06, 0, zz), (0.1, 0.18, 0.16), "radar")
        m.rod((lx13 - 0.05, 0.0, 12.4), (MMX + 0.05, 0.0, 10.8), 0.015, "black", sides=4)                     # (its feeder)
    m.use("aft")
    # her aerials: from the foremast's yard to the mainmast's spreader, an insulator at each end
    if fine:
        for s in (-1, 1):
            a_ = Vector((MX - 0.02, s * 2.1, 14.46))
            b_ = Vector((MMX + 0.02, s * 1.3, 11.58))
            d_ = (b_ - a_).normalized()
            m.use("fore")
            S.insulator(m, a_ + d_ * 0.3, d_, 0.8)
            m.use("aft")
            S.insulator(m, b_ - d_ * 0.3, d_, 0.8)
            mid_ = (a_ + b_) * 0.5 - Z * 0.35
            m.use("fore")
            m.rod(a_ + d_ * 0.45, mid_, 0.01, "rope", sides=3, caps=(False, False))
            m.use("aft")
            m.rod(mid_, b_ - d_ * 0.45, 0.01, "rope", sides=3, caps=(False, False))
            m.rod(a_, a_ + d_ * 0.16, 0.012, "rope", sides=3)
            m.rod(b_ - d_ * 0.16, b_, 0.012, "rope", sides=3)
            # the lead-in down to its trunk on the casing's roof, forward of the funnel
            li = Vector((3.0, s * 2.0, ZC))
            m.use(yard.half(li.x))
            m.rod(mid_, li + Z * 0.45, 0.01, "rope", sides=3, caps=(False, False))
            m.lathe(li, Z, [(0.0, 0.12), (0.3, 0.09), (0.32, 0.05)], "upper", 8)
            S.insulator(m, li + Z * 0.38, Z, 0.4)
    feet.append((MMX, 0.0, 0.35, 0.35))
    blocks.append((MMX - 0.4, MMX + 0.4, -0.4, 0.4))

    # ---- the after deckhouse: 4.6 m wide and 2.3 high, its roof with the depth-charge magazine's two hatches; gun 2's
    # bandstand against its after end -------------------------------------------------------------------------------
    AX0, AX1, AH = F(0.64), F(0.76), 2.3
    ZA = deck_at((AX0 + AX1) * 0.5, 0.0) + 2.3
    plan_a = dhouse(AX0, AX1, AH, ZA, r=0.3, part="aft", every=1.0, rows_=(0.0, 0.12, 0.4, 0.75, 1.0))
    house_plating(plan_a, 2.0, ZA, belts=(3.3,), every=1.5)
    blocks.append((AX1 - 0.1, AX0 + 0.1, -AH - 0.1, AH + 0.1))
    m.use("aft")
    door(AX0, 0.0, deck_at(AX0, 0.0) - 0.02, 1, wall_x=True)
    for hand in (PORT, STBD):
        door(AX0 - 2.0, hand * AH, deck_at(AX0 - 2.0, AH) - 0.02, hand)
        DOORS.append(AX0 - 2.0)
        for sx_ in (AX0 - 3.6, AX0 - 4.8, AX0 - 6.0, AX0 - 7.2):
            wall_scuttle(m, (sx_, hand * AH, ZA - 0.85), (0, hand, 0), "upper", r=0.13)
    house_sides(AX0, AX1, AH, lambda x: deck_at(x, AH), ZA, (-10.4, -17.55), lambda x: "aft",
                [(AX0 - 4.8, "rust", ZA - 1.03, 0.8, 0.05, 0.8), (AX0 - 7.2, "rust", ZA - 1.03, 0.6, 0.045, 0.7),
                 (AX0 - 3.6, "rust", ZA - 1.03, 0.12, 0.035, 0.5), (AX0 - 5.4, "rust", ZA - 0.1, 1.4, 0.065, 0.75),
                 (AX0 - 0.47, "rust", ZA - 0.1, 1.1, 0.06, 0.65), (AX0 - 1.0, "salt", ZA - 0.1, 0.5, 0.11, 0.13),
                 (AX0 - 4.2, "salt", ZA - 0.1, 1.8, 0.16, 0.17), (AX0 - 6.55, "salt", ZA - 0.1, 0.85, 0.13, 0.14)])
    m.use("aft")
    if fine:
        for hx2 in (AX0 - 2.6, AX0 - 5.4):                   # the magazine's hatches
            m.box((hx2, 0, ZA + 0.15), (1.2, 1.2, 0.3), "upper")
            m.box((hx2, 0, ZA + 0.32), (1.26, 1.26, 0.05), "upper")
            for s in (-0.3, 0.3):
                m.rod((hx2 - 0.63, s, ZA + 0.36), (hx2 - 0.63, s + 0.12, ZA + 0.36), 0.02, "steel", sides=6)
            for k in range(3):
                for s in (-1, 1):
                    m.box((hx2 - 0.4 + 0.4 * k, s * 0.65, ZA + 0.24), (0.05, 0.04, 0.12), "steel")
        for hand in (PORT, STBD):
            S.railing(m, [Vector((AX0 - 0.15, hand * (AH - 0.1), ZA)), Vector((AX1 + 0.4, hand * (AH - 0.1), ZA))], high=0.9, every=1.4)
        S.railing(m, [Vector((AX0 - 0.15, -AH + 0.1, ZA)), Vector((AX0 - 0.15, AH - 0.1, ZA))], high=0.9, every=1.2)
        S.ladder(m, (AX0, -1.4, deck_at(AX0, 1.4) - 0.02), ZA, (1, 0, 0), wide=0.42)
        mushroom(yard, AX0 - 1.0, 1.4, ZA, r=0.25, high=0.7)
        mushroom(yard, AX1 + 2.2, -1.5, ZA, r=0.25, high=0.7)
    yard.fire_points.append(((AX0 + AX1) * 0.5, 0.0, ZA))

    # gun 2 on its bandstand (3.4 m across, 1.3 high) against the deckhouse's after end, bare, facing astern
    gx2 = F(0.78)
    zb0 = deck_at(gx2, 0.0) - 0.03
    zp2 = deck_at(gx2, 0.0) + 1.3
    m.use("aft")
    m.lathe((gx2, 0, zb0), Z, [(0.0, 1.7), (zp2 - zb0, 1.7)], "upper", 40 if fine else 10, caps=(False, False))
    m.disc((gx2, 0, zp2), Z, 1.7, "deck", 40 if fine else 10)
    if fine:
        hoop(m, (gx2, 0, zp2 - 0.01), Z, 1.7, 0.025, "upper", sides=40)
        pts_ = [Vector((gx2 + math.cos(math.radians(a_)) * 1.62, math.sin(math.radians(a_)) * 1.62, zp2)) for a_ in range(60, 301, 20)]
        S.railing(m, pts_, high=0.95, every=0.9)
        S.ladder(m, (gx2 + 0.6, -1.6, zb0 + 0.03), zp2, (0, -1, 0), wide=0.42)
    tub_runs((gx2, 0, zb0), 1.7, zp2, "aft", [(90, "rust", 0.9, 0.06, 0.75), (128, "salt", 0.95, 0.15, 0.16), (-110, "rust", 0.8, 0.055, 0.7),
                                              (-135, "salt", 0.5, 0.13, 0.13), (60, "salt", 0.35, 0.11, 0.12), (180, "rust", 0.7, 0.05, 0.6),
                                              (160, "rust", 0.35, 0.04, 0.5), (-160, "rust", 0.5, 0.045, 0.55)])
    m.use("aft")
    gun12("Y", gx2, zp2, True, False, "aft")
    blocks.append((gx2 - 1.8, gx2 + 1.8, -1.8, 1.8))
    feet.append((gx2, 0.0, 1.72, 0.55))
    yard.fire_points.append((gx2, 0.0, zp2))

    # ---- the quarterdeck: twelve Type 3 throwers in two staggered rows each side (from 0.81 to 0.96 of her length,
    # 1.0 and 1.3 m in from her edge), a ready rack of six by each pair, a loading davit by each pair at the edge; two
    # stern chutes either side of her middle line over the transom, eight charges in each. Before 1944 (`early`): one
    # Type 94 Y-gun on her middle line, one stern chute, her charges in racks along the after deckhouse, and her
    # minesweeping gear: the winch and two paravanes ---------------------------------------------------------------
    DX = [] if early else [F(f) for f in (0.81, 0.84, 0.87, 0.90, 0.93, 0.96)]
    for hand, side_ in ((PORT, "port"), (STBD, "starboard")):
        for i, x in enumerate(DX):
            inset = 1.0 if i % 2 == 0 else 1.3
            y = hand * (half_near(x) - inset)
            sock = f"depth.thrower.{side_}" + ("" if i == 0 else f".{i + 1}")
            m.use("aft")
            kb_dct(m, (x, y, deck_at(x, y) - 0.03), hand, fine, sock, "aft")
            feet.append((x, y, 0.35, 0.45))
        for j in range(3 if DX else 0):
            xa, xb = DX[2 * j], DX[2 * j + 1]
            xm = (xa + xb) * 0.5
            if j == 2:
                xm = xa + 0.9
            ry = hand * (half_near(xm) - 2.35)
            m.use("aft")
            kb_rack(m, (xm, ry, deck_at(xm, ry) - 0.03), fine)
            feet.append((xm, ry, 0.85, 0.5))
            blocks.append((xm - 0.85, xm + 0.85, ry - 0.35, ry + 0.35))
            # the loading davit: a post 2 m high at the deck's edge, its jib, the purchase and its hook
            dx_ = (xa + xb) * 0.5
            dy_ = hand * (half_near(dx_) - 0.22)
            dz_ = deck_at(dx_, dy_) - 0.03
            m.rod((dx_, dy_, dz_), (dx_, dy_, dz_ + 2.0), 0.06, "upper", rb=0.05, sides=10 if fine else 4)
            m.lathe((dx_, dy_, dz_), Z, [(0.0, 0.16), (0.05, 0.12), (0.15, 0.08)], "upper", 10 if fine else 4)
            jib = Vector((dx_, dy_ - hand * 1.1, dz_ + 2.15))
            m.rod((dx_, dy_, dz_ + 1.95), jib, 0.04, "upper", sides=8 if fine else 4)
            if fine:
                m.rod((dx_, dy_, dz_ + 1.3), jib - (jib - Vector((dx_, dy_, dz_ + 1.95))).normalized() * 0.1, 0.025, "upper", sides=5)
                m.box(jib - Z * 0.12, (0.1, 0.1, 0.18), "steel")
                m.rod(jib - Z * 0.2, jib - Z * 1.0, 0.012, "rope", sides=3)
                m.lathe(jib - Z * 1.05, Z, [(0.0, 0.0), (0.03, 0.05), (0.08, 0.04)], "steel", 6)
                m.rod((dx_, dy_, dz_ + 0.9), (dx_, dy_ - hand * 0.12, dz_ + 0.9), 0.02, "steel", sides=4)
            feet.append((dx_, dy_, 0.18, 0.5))
    if early:
        m.use("aft")
        yx = F(0.88)
        kb_ygun(m, (yx, 0.0, deck_at(yx, 0.0) - 0.03), fine, "aft")
        feet.append((yx, 0.0, 0.5, 0.45))
        blocks.append((yx - 0.5, yx + 0.5, -0.5, 0.5))
        # her charges in racks along the after deckhouse's sides, three racks a side (36 charges), clear of its doors
        for hand in (PORT, STBD):
            for xr_ in (AX0 - 2.95, AX0 - 4.75, AX0 - 6.55):
                ry = hand * (AH + 0.42)
                kb_rack(m, (xr_, ry, deck_at(xr_, ry) - 0.03), fine)
                feet.append((xr_, ry, 0.85, 0.5))
                blocks.append((xr_ - 0.85, xr_ + 0.85, ry - 0.35, ry + 0.35))
        # the minesweeping winch on her middle line forward of the chute, and the two paravanes on their chocks aft
        kb_winch(m, (F(0.915), 0.6, deck_at(F(0.915), 0.6) - 0.03), fine)
        feet.append((F(0.915), 0.6, 0.75, 0.45))
        blocks.append((F(0.915) - 0.7, F(0.915) + 0.7, -0.2, 1.4))
        for hand in (PORT, STBD):
            px_ = F(0.965)
            py_ = hand * (half_near(px_) - 1.0)
            kb_paravane(m, (px_, py_, deck_at(px_, py_) - 0.03), fine)
            feet.append((px_, py_, 0.6, 0.35))
            blocks.append((px_ - 1.1, px_ + 1.1, py_ - 0.45, py_ + 0.45))
    # the chutes: each a trough 4.5 m long sloping 10 degrees down over the transom on its legs, eight charges in it;
    # the port chute came later (mid 1944: `chute.2`). Its walls stand 0.8 m apart, clear of the charges' ends (the
    # review of 2026-11-25: at 0.62 each end was buried in a wall and read as an open pipe's end)
    chutes = []
    for k, hand in enumerate((STBD,) if early else (STBD, PORT)):
        cy = hand * 1.25
        x_aft, x_fore = XT - 0.25, XT - 0.25 + 4.5 * math.cos(math.radians(10.0))
        z_aft = deck_at(XT + 0.3, cy) + 0.25
        z_fore = z_aft + 4.5 * math.sin(math.radians(10.0))
        part_ = "aft"
        if k == 1:
            part_ = m.part("chute.2", "aft", (x_fore, cy, z_fore), kind="fixed", note="her second (port) stern chute, from mid 1944")
        m.use(part_)
        a_ = Vector((x_fore, cy, z_fore))
        b_ = Vector((x_aft, cy, z_aft))
        d_ = (b_ - a_).normalized()
        pitch = math.degrees(math.atan2(z_fore - z_aft, x_fore - x_aft))
        mid_ = (a_ + b_) * 0.5
        m.box(mid_, (4.5, 0.84, 0.05), "upper", pitch=pitch)
        for s in (-1, 1):
            m.box(mid_ + Vector((0, s * 0.41, 0.14)), (4.5, 0.04, 0.32), "upper", pitch=pitch)
            if fine:
                m.box(mid_ + Vector((0, s * 0.43, 0.3)), (4.5, 0.06, 0.04), "upper", pitch=pitch)
        # its legs
        for t in (0.05, 0.35, 0.65, 0.92):
            q = a_.lerp(b_, t)
            if q.x < XT + 0.15:
                continue
            for s in (-1, 1):
                qz = deck_at(q.x, cy + s * 0.34) - 0.03
                m.rod((q.x, cy + s * 0.34, qz), (q.x, cy + s * 0.34, q.z - 0.02), 0.04, "upper", sides=6 if fine else 4)
            feet.append((q.x, cy, 0.45, 0.4))
        # the charges in it, rolling athwartships, and a stop at its end
        nrm = Vector((-d_.z, 0.0, d_.x)) if d_.x < 0 else Vector((d_.z, 0.0, -d_.x))
        if nrm.z < 0:
            nrm = -nrm
        for j in range(8):
            q = a_ + d_ * (0.35 + 0.5 * j) + nrm * 0.25
            charge(m, q, Y, "charge", 14 if fine else 6)
        if fine:
            m.box(b_ + d_ * -0.12 + nrm * 0.15, (0.05, 0.78, 0.25), "steel", pitch=pitch - 90.0)
            m.rod(b_ - d_ * 0.12 + Vector((0, -0.4, 0.32)), b_ - d_ * 0.12 + Vector((0, 0.4, 0.32)), 0.03, "steel", sides=6)
        m.socket(f"depth.{k + 1}", tuple(b_ + nrm * 0.25), tuple(d_), part_, "a stern chute's end: a charge rolls off here into her wake")
        chutes.append((x_fore, cy))
        blocks.append((x_aft, x_fore, cy - 0.48, cy + 0.48))
    m.use("aft")
    # the ensign staff at the transom (her ensign flies from it in harbour), bitts and fairleads at the stern
    ez = deck_at(XT + 0.25, 0.0)
    m.rod((XT + 0.25, 0, ez - 0.05), (XT + 0.05, 0, ez + 4.0), 0.055, "upper", rb=0.03, sides=8 if fine else 4)
    if fine:
        for zz in (0.25, 1.0):
            m.box((XT + 0.22, 0, ez + zz), (0.14, 0.16, 0.05), "steel")
        m.lathe((XT + 0.05, 0, ez + 4.0), Z, [(0.0, 0.05), (0.06, 0.05), (0.08, 0.0)], "upper", 8)
    for hand in (PORT, STBD):
        bx_ = XT + 1.6
        y_ = hand * (half_near(bx_) - 0.75)
        bitts(yard, bx_, y_, deck_at(bx_, y_) - 0.02, k=0.55)
        feet.append((bx_, y_, 0.45, 0.3))
        chock(XT + 0.6, hand)
        bx2 = F(0.72)
        y2 = hand * (half_near(bx2) - 0.7)
        bitts(yard, bx2, y2, deck_at(bx2, y2) - 0.02, k=0.55)
        feet.append((bx2, y2, 0.45, 0.3))
        chock(bx2 + 1.0, hand)
    # the guard rails along her deck's edges: the forecastle's from the bow's bulwark to the break, the main deck's
    # from the break to the transom with gaps where the throwers fire, and across the transom either side of the chutes
    if fine:
        for hand in (PORT, STBD):
            lifeline(edge_pts(BWX + 0.1, KX + 0.15, hand))
            xs_gap = sorted([x for x in DX], reverse=True)
            runs = []
            x0_ = KX - 0.15
            for gxp in xs_gap:
                runs.append((x0_, gxp + 0.6))
                x0_ = gxp - 0.6
            runs.append((x0_, XT + 0.15))
            for a_, b_ in runs:
                if a_ - b_ > 0.8:
                    lifeline(edge_pts(a_, b_, hand, step=1.0))
        for y0_, y1_ in ((-half_near(XT + 0.1) + 0.15, -1.7), (-0.8, 0.8), (1.7, half_near(XT + 0.1) - 0.15)):
            lifeline([Vector((XT + 0.12, y0_, deck_at(XT + 0.12, y0_) - 0.02)), Vector((XT + 0.12, y1_, deck_at(XT + 0.12, y1_) - 0.02))])

    # ---- her late fit (from mid 1944): a third triple on the after deckhouse's roof and single 25 mm guns, a pair
    # beside the bridge on sponsons at the forecastle's edge, a pair on the casing abreast the funnel, a pair aft on
    # sponsons abreast the after deckhouse (the review of 2026-11-25: on discs 0.75 m in from her edge they cut her
    # gangways to half a metre, the after pair the only way to her quarterdeck; and they pointed inboard)
    if not early:
        lf = m.part("aa.late.fore", "fore", (14.0, 0.0, 5.0), kind="fixed", note="her single 25 mm guns forward, added from mid 1944")
        la = m.part("aa.late.aft", "aft", (-14.0, 0.0, 4.0), kind="fixed", note="her third triple 25 mm on the after deckhouse and her single 25 mm guns aft, added from mid 1944")
        yf, ya = _KbInPart(yard, lf), _KbInPart(yard, la)
        f_aa = len(m.faces)

        def sponson(x, hand, part):
            """A round plate 1.4 m across at the deck's edge, its middle 0.35 m outboard of her side, two knees down her
            side under it, a rolled lip round it and a rail round its outer half. Returns where the gun stands."""
            m.use(part)
            ye = half_near(x)
            zt = h.deck_z(x) + 0.03
            c = Vector((x, hand * (ye + 0.35), zt))
            m.lathe(c - Z * 0.07, Z, [(0.0, 0.7), (0.07, 0.7)], "upper", 28 if fine else 8, caps=(True, True))
            m.disc(c + Z * 0.003, Z, 0.68, "deck", 28 if fine else 8)
            if fine:
                hoop(m, c, Z, 0.7, 0.022, "upper", sides=28)
                for s in (-1, 1):
                    xs_ = x + s * 0.38
                    top_in = h.side(xs_, zt - 0.08, hand)[0]
                    low_in = h.side(xs_, zt - 0.95, hand)[0]
                    out_ = Vector((xs_, hand * (ye + 0.95 * math.sqrt(max(0.0, 1.0 - (0.38 / 0.7) ** 2))), zt - 0.08))
                    plate(m, [top_in - Vector((0, hand * 0.03, 0)), out_, low_in - Vector((0, hand * 0.03, 0))], 0.03, "upper")
                rail_ = [c + Vector((math.cos(math.radians(a_)) * 0.64, hand * math.sin(math.radians(a_)) * 0.64, 0.0)) for a_ in range(-70, 71, 20)]
                S.railing(m, rail_, high=0.9, every=0.5)
            return c
        for hand in (PORT, STBD):
            c = sponson(F(0.3) - 0.6, hand, lf)
            S.kd_single25(yf, c.x, c.y, c.z, facing=75.0 * hand, lift=20.0)
            m.use(lf)
            fx_ = F(0.5) + 0.5
            S.kd_single25(yf, fx_, hand * 1.85, ZC + 0.0, facing=90.0 * hand, lift=20.0)
            c = sponson(F(0.74) - 0.6, hand, la)
            S.kd_single25(ya, c.x, c.y, c.z, facing=105.0 * hand, lift=20.0)
        m.use(la)
        T3X = F(0.70) + 0.2
        kb_tub(m, (T3X, 0, ZA), 1.5, 1.0, fine)
        tub_runs((T3X, 0, ZA), 1.5, ZA + 1.0, la, [(80, "rust", 0.6, 0.05, 0.7), (-85, "rust", 0.75, 0.05, 0.75), (125, "salt", 0.65, 0.13, 0.15),
                                                   (-140, "salt", 0.4, 0.12, 0.12), (180, "rust", 0.4, 0.045, 0.55)])
        m.use(la)
        kb_triple25(ya, T3X, 0.0, ZA + 0.02, facing=180.0, lift=15.0)
        for i_ in range(f_aa, len(m.faces)):                # (the singles painted with her, as the triples: never black studs)
            if m.fpaint[i_] == m.paint_at["steel"]:
                m.fpaint[i_] = m.paint_at["aa_gun"]
    m.use("aft")

    # ---- scuttles in her side: a row along the forecastle a metre under its edge, a short row aft ------------------
    def side_scuttle(x, z, hand, part=None):
        p, n = h.side(x, z, hand)
        mm = m.use(part) if part else yard.on(x)
        if fine:
            mm.lathe(p - n * 0.02, n, [(0.0, 0.23), (0.035, 0.23), (0.05, 0.19)], "hull", 16, caps=(False, True))
            mm.disc(p + n * 0.052, n, 0.17, "glass", 16)
            # (its rigol, the eyebrow over it)
            t_ = Z.cross(n).normalized()
            pts = [p + n * 0.025 + t_ * math.cos(math.radians(a_)) * 0.32 + Z * (0.25 + 0.06 * math.sin(math.radians(a_))) for a_ in range(0, 181, 30)]
            mm.strip(pts, [n] * len(pts), 0.018, "hull", 0.01)
        else:
            mm.disc(p + n * 0.02, n, 0.18, "glass", 6)
        holes.append((p.x, p.z, hand))
    for hand in (PORT, STBD):
        x = 25.4
        while x > 10.5:
            side_scuttle(x, h.deck_z(x) - 1.05, hand)
            x -= 1.9
        x = F(0.64) - 0.8
        while x > F(0.76):
            side_scuttle(x, h.deck_z(x) - 0.75, hand)
            x -= 1.8
        x = 7.6
        while x > -1.5:
            side_scuttle(x, h.deck_z(x) - 0.8, hand)
            x -= 3.2

    # ---- under her: one screw on its shaft out of the skeg, a balanced rudder abaft it, the sonar dome under her
    # forefoot ----------------------------------------------------------------------------------------------------
    m.use("aft")
    SX = F(0.925)
    r_s = 1.1
    sz = -h.keel(h.u_of(SX)) - r_s - 0.15
    # the skeg: a thin fin under her run, from her keel's line to the screw's boss
    x0s = h.frame_x(-0.5)
    kz = -h.T
    top0, top1 = -h.keel(-0.5) + 0.4, -h.keel(h.u_of(SX + 1.0)) + 0.3
    for s in (-1, 1):
        m.add([Vector((x0s, s * 0.2, top0)), Vector((SX + 1.0, s * 0.2, top1)), Vector((SX + 1.0, s * 0.2, sz - 0.35)), Vector((x0s, s * 0.2, kz))],
              [(0, 1, 2, 3)], "antifoul", False, lambda q, s=s: Vector((0, s, 0)))
    m.add([Vector((x0s, 0.2, kz)), Vector((SX + 1.0, 0.2, sz - 0.35)), Vector((SX + 1.0, -0.2, sz - 0.35)), Vector((x0s, -0.2, kz))],
          [(0, 1, 2, 3)], "antifoul", False, lambda q: -Z)
    m.add([Vector((SX + 1.0, 0.2, top1)), Vector((SX + 1.0, -0.2, top1)), Vector((SX + 1.0, -0.2, sz - 0.35)), Vector((SX + 1.0, 0.2, sz - 0.35))],
          [(0, 1, 2, 3)], "antifoul", False, lambda q: -X)
    m.lathe((SX + 1.0, 0, sz), -X, [(0.0, 0.3), (0.4, 0.25)], "antifoul", 12 if fine else 6)
    scr = m.part("screw.1", "aft", (SX, 0.0, sz), axis=(1, 0, 0), kind="spin", note="her screw: turns while she is under way")
    m.use(scr)
    m.lathe((SX + 0.6, 0, sz), -X, [(0.0, 0.25), (0.45, 0.25), (0.85, 0.05)], "brass", 14 if fine else 6)
    for b in range(4):
        a = 2.0 * math.pi * b / 4 + 0.3
        along = Vector((0, math.cos(a), math.sin(a)))
        across = X.cross(along)
        rings = []
        for sh, chord, twist in ((0.2, 0.3, 55.0), (0.45, 0.48, 40.0), (0.8, 0.42, 28.0), (1.0, 0.14, 22.0)):
            tw = math.radians(twist)
            flat = across * math.cos(tw) + X * math.sin(tw)
            upv = flat.cross(along)
            mid = Vector((SX, 0.0, sz)) + along * r_s * sh
            rings.append([mid + flat * (math.cos(2 * math.pi * j / 6) * chord * r_s * 0.5) + upv * (math.sin(2 * math.pi * j / 6) * 0.035 * r_s)
                          for j in range(6)])
        m.skin(rings, "brass", (True, True))
    m.socket("wash.1", (SX - 1.0, 0, 0.0), (-1, 0, 0), "ship", "over her screw: the churned water rises here")
    m.use("aft")
    xr = SX - r_s - 0.5
    sole_z = sz - r_s - 0.35
    m.box(((SX + 1.0 + xr) * 0.5, 0, sole_z), (SX + 1.0 - xr + 0.4, 0.28, 0.22), "antifoul")
    top_r = -h.keel(h.u_of(xr)) + 0.05
    rud = m.part("rudder", "aft", (xr, 0.0, top_r), axis=(0, 0, -1), limits=[-35, 35], kind="turn", note="the rudder: plus is helm to starboard")
    m.use(rud)
    long_r = 1.7
    plan_r = [(xr + 0.45, 0.0), (xr + 0.2, 0.14), (xr - long_r * 0.5, 0.11), (xr - long_r, 0.04), (xr - long_r, -0.04), (xr - long_r * 0.5, -0.11), (xr + 0.2, -0.14)]
    m.prism(plan_r, top_r - 2.6, top_r, "antifoul", bottom=True)
    m.rod((xr, 0, top_r - 0.1), (xr, 0, top_r + 0.8), 0.13, "antifoul", sides=8)
    m.use("fore")
    dxs = h.frame_x(0.86)
    dz = -h.keel(0.86)
    m.lathe((dxs + 0.9, 0, dz - 0.35), -X, [(0.0, 0.0), (0.15, 0.25), (0.45, 0.4), (1.2, 0.42), (1.7, 0.3), (1.9, 0.0)], "antifoul", 16 if fine else 6)
    m.box((dxs, 0, dz + 0.05), (1.6, 0.3, 0.5), "antifoul")

    # ---- her number on both bows (white, 1.4 m high, painted on her side: `pennant`'s `on`; painted out in 1945). The
    # older ships she stands for before 1944 carried names, not numbers: none on `Escort_JAP_1943` -------------------
    avoid = []
    if jap and not early:
        NX = F(0.10)
        pennant(m, yard, KB_NUMBER, NX, 1.4, 1.6, fine, on=True)
        wn = (0.62 + 0.24) * 1.4 * len(KB_NUMBER) - 0.24 * 1.4
        for hand in (PORT, STBD):
            avoid.append((NX - wn * 0.5 - 0.15, NX + wn * 0.5 + 0.15, h.deck_z(NX) - 1.6 - 0.85, h.deck_z(NX) - 1.6 + 0.85, hand))

    # ---- her side's plating: welded strakes, a faint seam at fixed depths under her deck's edge, and butts ---------
    if fine:
        for hand in (PORT, STBD):
            for dz_, x0_, x1_ in ((0.95, KX + 0.3, F(0.02)), (1.0, XT + 0.2, KX - 0.3), (2.1, KX + 0.3, F(0.06))):
                for part_, a_, b_ in MER.split(yard, x0_, x1_) if hasattr(MER, "split") else ((None, x0_, x1_),):
                    xs = [b_ + (a_ - b_) * i / max(1, int((a_ - b_) / 0.5)) for i in range(int((a_ - b_) / 0.5) + 1)]
                    pts, nrm = [], []
                    for x in xs:
                        p, n = h.side(x, h.deck_z(x) - dz_, hand)
                        pts.append(p)
                        nrm.append(n)
                    m.use(part_ or yard.half(xs[0]))
                    m.strip(pts, nrm, 0.012, "seam", 0.006)
            x = XT + 3.0
            while x < F(0.03):
                if abs(x - KX) > 0.6 and abs(x - BX) > 1.0:
                    zt = h.deck_z(x) - 0.1
                    zs = [zt - 0.1 * i for i in range(int((zt - ZB - 0.15) / 0.1))]
                    pts, nrm = [], []
                    for z in zs:
                        p, n = h.side(x, z, hand)
                        pts.append(p)
                        nrm.append(n)
                    if len(pts) > 1:
                        yard.on(x)
                        m.strip(pts, nrm, 0.01, "seam", 0.006)
                x += 6.1
        # her deck's plating: strakes fore and aft, butts every 6 m, scribed, round what covers it
        def covered(x, y):
            return any(b0 - 0.05 < x < b1 + 0.05 and c0 - 0.05 < y < c1 + 0.05 for b0, b1, c0, c1 in blocks)
        for yy in (-3.0, -1.5, 0.0, 1.5, 3.0):
            x = F(0.0) - 2.0
            run = []
            while x > XT + 0.3:
                ok = abs(yy) < half_near(x) - 0.5 and not covered(x, yy) and abs(x - KX) > 0.25 and abs(x - BX) > 0.9
                if ok:
                    run.append(Vector((x, yy, deck_near(x, yy))))
                if (not ok or x - 0.5 <= XT + 0.3) and len(run) > 1:
                    yard.on(run[0].x)
                    m.strip(run, [Z] * len(run), 0.012, "deck_seam", 0.006)
                if not ok:
                    run = []
                x -= 0.5
    m.use("aft")

    # ==== weathering =================================================================================================
    kb_weather(m, yard, h, F, fine, ZB, BWX, BX, KX, XT, us, hawse, holes, feet, blocks, avoid, pre_wear, zdeck, uw, half_near, deck_near,
                DOORS, (BA, BF, HB, ZR1), (CX0, CX1, CH, ZC), (AX0, AX1, AH, ZA), chutes, DX, S, dav_feet, wxr)

    # ---- her clips, her file -------------------------------------------------------------------------------------
    S.clips_for_ship(m, yard, mains, "destroyer")
    ev = []
    for k in range(0 if early else 6):
        for side_, cue_ in (("port", "depth_charge_thrower" if k % 2 == 0 else None), ("starboard", None)):
            e_ = {"t": round(0.6 + 0.55 * k, 2), "fx": "depth_charge", "socket": f"depth.thrower.{side_}" + ("" if k == 0 else f".{k + 1}")}
            if cue_:
                e_["cue"] = cue_
            ev.append(e_)
    if early:                                                # (the Y-gun fires both its charges at once, twice; charges roll off the chute)
        for t_ in (0.6, 3.2):
            for side_, cue_ in (("port", "depth_charge_thrower"), ("starboard", None)):
                e_ = {"t": t_, "fx": "depth_charge", "socket": f"depth.thrower.{side_}"}
                if cue_:
                    e_["cue"] = cue_
                ev.append(e_)
    for j in range(5 if early else 6):
        e_ = {"t": round(0.3 + 0.75 * j, 2), "fx": "depth_charge", "socket": "depth.1" if (early or j % 2 == 0) else "depth.2"}
        if j in (0, 3):
            e_["cue"] = "depth_charge_roll"
        ev.append(e_)
    for t_ in (6.2, 6.8, 7.5, 8.1):
        ev.append({"t": t_, "fx": "depth_charge_burst", "socket": "wake.stern", "cue": "depth_charge"})
    ev.sort(key=lambda e: e["t"])
    if early:
        m.clips["depth_charges"] = {"long": 9.5, "loop": False, "about": "a nine-charge pattern: the Y-gun throws a charge to either side twice while charges roll "
                                                                         "off the stern chute; the sea heaves white astern some seconds after",
                                    "tracks": [], "events": ev}
    else:
        m.clips["depth_charges"] = {"long": 9.5, "loop": False, "about": "an eighteen-charge pattern: the twelve throwers fire in pairs from forward aft, one each side, "
                                                                         "while charges roll off both stern chutes (the game skips the events at depth.2 in a month "
                                                                         "before its part chute.2 is fitted: one chute then); the sea heaves white astern some seconds after",
                                    "tracks": [], "events": ev}
    file_ = m.info.setdefault("file", {})
    if early:
        file_["year_note"] = ("the stand-in for Japan's convoy escorts before the Type D came (1939-43): the older escort fit "
                              "on the Type D's hull; Escort_JAP's `models` shows her before 1944-02")
    else:
        file_["year"] = 1944
        file_["year_note"] = "the Type D boats came into service from 1944-02; before then show Escort_JAP_1943 (her `models`)"
        file_["models"] = [{"model": "Escort_JAP_1943"}, {"from": "1944-02", "model": "Escort_JAP"}]
        file_["fits"] = [{"part": "radar.2", "from": "1944-07", "name": "the Type 13 air-warning radar's ladder on the mainmast"},
                         {"part": "aa.late.fore", "from": "1944-07", "name": "single 25 mm guns on sponsons beside the bridge and on the casing by the funnel"},
                         {"part": "aa.late.aft", "from": "1944-07", "name": "a third triple 25 mm on the after deckhouse, single 25 mm guns on sponsons aft"},
                         {"part": "chute.2", "from": "1944-07", "name": "her second stern chute"}]
    if jap and not early:
        file_["number"] = KB_NUMBER
        file_["schemes"] = [{"from": "1944-02", "name": "IJN grey all over, her number in white on both bows", "colours": {}},
                            {"from": "1945-01", "name": "IJN grey, her number painted out", "colours": {"pennant": HULL, "pennant" + Model.ON: HULL}}]
    return m, yard


def kb_weather(m, yard, h, F, fine, ZB, BWX, BX, KX, XT, us, hawse, holes, feet, blocks, avoid, pre_wear, zdeck, uw, half_near, deck_near,
                DOORS, bridge, casing, after, chutes, DX, S, dav_feet, wxr):
    """A kaibokan's weather. She ran the convoy routes hard, under-manned, and was painted when she could be: rust weeps
    from her hawse pipes, her scuppers, her scuttles and the deck's edge under her throwers, in the historian's
    red-brown (darker than her grey), each weep a dark core and softer shoulders; the dark band where the sea washes
    her; salt dried in a chalky bloom under her deck's edge and in broad faint runs; her grey faded in broad patches;
    her decks worked dark where her men stand, rust in patches along her waterways and in rings at the feet of what
    stands on them. Every weep lies on her skin as a ribbon (`Model.ribbon`) at her side's own row heights, never over
    another nor over her number. Her paint is matt (`rough`)."""
    BA, BF, HB, ZR1 = bridge
    CX0, CX1, CH, ZC = casing
    AX0, AX1, AH, ZA = after
    m.info["rust"] = "6E4229"                                 # (the historian's 7A4A2E a shade darker: lit, it read orange)
    m.info["salt"] = "C8CBC6"
    m.info["rough"] = (0.72, 0.88)
    m.info.setdefault("file", {})["rust"] = m.info["rust"]
    stains, pale, dark = dict(pre_wear), {}, {}
    for got_, into_ in ((wxr["stains"], stains), (wxr["dark"], dark), (wxr["pale"], pale)):      # (what her houses', tubs' and shield's ribbons carry)
        for k_, v_ in got_.items():
            into_[k_] = max(into_.get(k_, 0.0), v_)
    laid = {PORT: [], STBD: []}
    rng = random.Random(4610)
    rv = random.Random(4613)                                  # (dice for how each weep looks, so the second review's mends move none of them)

    def band_seed(hand):
        return 3.1 if hand > 0 else 7.7

    def band_along(x, seed):
        fwd = smooth((x - F(0.30)) / 10.0)
        aft = smooth((F(0.85) - x) / 6.0)
        base = 0.45 + 0.55 * max(fwd, 0.85 * aft)
        g = min(1.0, max(0.0, 0.5 + 1.6 * noise.noise(Vector((x * 0.19, seed, 17.0)))))
        return min(1.0, max(0.25, base * (0.7 + 0.6 * g)))

    def band_ramp(x, dz, seed):
        reach_ = min(0.9, max(0.2, 0.5 + 0.5 * noise.noise(Vector((x * 0.22, seed, 11.0))) + 0.28 * noise.noise(Vector((x * 0.6, seed, 13.0)))))
        return min(1.0, max(0.0, (reach_ - dz) / 0.33))

    def band_at(x, z, seed):
        along = band_along(x, seed)
        if z <= ZB:
            return along
        return along * band_ramp(x, z - ZB, seed)

    def fade_at(x, z, hand):
        """How far her grey has faded here (0..1): broad uneven patches 3 to 10 m long, more at her bow and round her
        hawse, none of it within 0.4 m of her boot topping, a little more toward her deck's edge."""
        s_ = 0.0 if hand > 0 else 2.7
        g = 0.5 + 0.38 * math.sin(x * 0.61 + 0.4 + s_) + 0.3 * math.sin(x * 0.27 + 2.2 + s_) + 0.22 * math.sin(x * 0.43 + 4.1 + 1.7 * s_)
        g = min(1.0, max(0.0, g))
        v = (0.15 + 0.85 * g) * (0.75 + 0.45 * smooth((x - 18.0) / 12.0))
        for p_, _ in hawse:
            d_ = math.hypot(x - p_.x, (z - p_.z) * 1.4)
            v += 0.45 * max(0.0, 1.0 - d_ / 3.0)
        zd = h.deck_z(x)
        v *= 0.8 + 0.35 * smooth((z - (zd - 1.0)) / 0.8)
        return min(1.25, v) * smooth((z - ZB - 0.4) / 0.6)

    def streak(x_, z_top, hand, long, wide, rust=0.0, salt=0.0, slant=0.0, rise=False, core_dark=0.45, floor=None, kind=None,
               keep=0.45, spread=None, fan=0.35, wander=0.0, short=False, head=None, fade_in=None):
        """A weep down her side from z_top, `long` at most, `wide` to either side once it has spread. `kind` (the review
        of 2026-11-25 found her weeps threads, invisible from the battle camera, and each begun at full strength under
        its hole): "dry", rust alone, seven points across: a brown core darker than her grey and softer shoulders,
        narrowing to half its width, faded in under its hole over its first 0.12-0.15 m (`fade_in`), holding its
        strength over `keep` of its length and dying before its foot, its rust as the 1.6th power of its strength (its
        fading edges darker, never salmon); "hold", her longest, 0.22-0.3 m to either side; "fan", a "hold" that runs on
        into her band and spreads there to `spread`, from `fan` over her boot topping; "tongue", dirty water: the salt
        tongue's profile, strongest a quarter of the way down and narrowing to nothing, wandering a little, never held
        into her band. The second review (2026-11-25) found her held weeps ruled brown bars, like paint tags or doors:
        full strength out to two thirds of their width, as wide at their head as at their foot, full strength a pixel
        under the scupper. So every weep's strength falls off over the outer half of each side; a held weep's head is
        as wide as its source (`head`, its share of `wide`: 0.15 m under a 0.3 m scupper) and spreads to `wide` over
        its first 30%, fading in over min(0.35 m, 0.3 of its length), and every held or dry weep wanders a little.
        `rise`: a tongue of the dark band licking up from her boot topping, its head blunt and soft; salt alone: a broad
        soft tongue. `short`: a scuttle's few centimetres. It never lies over another (`laid`), nor over her number
        (`avoid`)."""
        if not fine:
            return False
        kind = kind or ("rise" if rise else ("salt" if salt and not rust else "dry"))
        soft = kind == "salt"
        if soft:
            wide *= 1.35
        low = ZB + 0.03 if floor is None else floor
        z_bot = max(z_top - long, low)
        for ax0, ax1, az0, az1, ah in avoid:
            if ah == hand and ax0 - wide < x_ < ax1 + wide and az0 < z_top:
                if z_top < az1 + 0.05:
                    return False
                z_bot = max(z_bot, az1 + 0.05)
        if z_top - z_bot < (0.03 if short else 0.12):
            return False
        L_ = z_top - z_bot
        fan_top = ZB + fan
        into_ = kind == "fan" and z_bot < fan_top - 0.05
        spread = max(wide, spread or wide)

        def x_at(z):
            return x_ - slant * (z_top - z)

        def prof_of(k_, frac, h0=1.0):
            # (`h0`: how wide its head is against `wide`; another weep's is taken at 1, the widest it could be)
            if k_ == "rise":
                return max(0.45, frac) ** 0.5
            if k_ == "salt":
                return max(0.06, 1.0 - frac ** 2.4) ** 0.5
            if k_ == "tongue":
                return max(0.06, 1.0 - frac ** 2.0) ** 0.55
            if k_ in ("hold", "fan"):
                return lerp(h0, 1.0, smooth(frac / 0.3)) * (1.0 - 0.4 * frac ** 1.5)
            return lerp(h0, 1.0, smooth(frac / 0.25)) * (1.0 - 0.5 * frac)
        h0_ = head if head is not None else (0.5 if kind in ("hold", "fan") else 1.0)

        def prof(frac):
            return prof_of(kind, frac, h0_)
        w0 = wide
        for xo, wo, zt, zb, so, ko in laid[hand]:
            top, bot = min(z_top, zt), max(z_bot, zb)
            if top > bot:
                for i in range(5):
                    z = top + (bot - top) * i / 4.0
                    fo = (zt - z) / max(zt - zb, 1e-6)
                    wo_z = wo * prof_of(ko, fo)
                    d = abs(x_at(z) - (xo - so * (zt - z)))
                    room = d - wo_z - 0.03
                    wide = min(wide, room / max(prof((z_top - z) / L_), 0.04))
        if wide < (0.025 if short else 0.05):
            return False
        spread *= wide / w0
        laid[hand].append((x_, spread if into_ else wide, z_top, z_bot, slant, "hold" if kind == "fan" else kind))
        u_mid = uw(x_at((z_top + z_bot) * 0.5), (z_top + z_bot) * 0.5, hand)[0]
        rows_z = h.rows_z(u_mid)
        zs = [z_top] + [z for z in reversed(rows_z) if z_bot + 0.03 < z < z_top - 0.03] + [z_bot]
        for i in range(1, 7):
            z = z_top - L_ * i / 7.0
            if all(abs(z - z_) > 0.03 for z_ in zs):
                zs.append(z)
        if kind != "rise":                                    # (stations under its head, where it fades in and spreads)
            for d_ in (0.03, 0.07, 0.12, 0.18, 0.25, 0.33, 0.42):
                if d_ < 0.6 * L_ and all(abs(z_top - d_ - z_) > 0.012 for z_ in zs):
                    zs.append(z_top - d_)
        if into_:
            for z in [fan_top] + [fan_top - (fan_top - z_bot) * i / 3.0 for i in (1, 2)]:
                if z_bot < z < z_top and all(abs(z - z_) > 0.02 for z_ in zs):
                    zs.append(z)
        zs = sorted(set(zs), reverse=True)
        n_ = len(zs)
        if kind in ("rise", "salt"):
            line = [h.side(x_at(z), z, hand) for z in zs]
            got = yard.on(x_).ribbon([q[0] for q in line], [q[1] for q in line], wide, "hull", 0.016,
                                     taper=lambda q_: prof((z_top - zs[min(int(round(q_ * (n_ - 1))), n_ - 1)]) / L_),
                                     core=0.4 if soft else 0.68)
            for k, z in enumerate(zs):
                frac_up = (z - z_bot) / L_
                if rise:
                    fade = smooth(1.0 - frac_up) ** 0.6
                    stains[_key(got[2][k])], dark[_key(got[2][k])] = min(1.0, 0.16 * rust * fade), core_dark * rust * fade
                    for j in (1, 3):
                        stains[_key(got[j][k])], dark[_key(got[j][k])] = min(1.0, 0.1 * rust * fade), 0.75 * core_dark * rust * fade
                else:
                    fade = frac_up ** 1.2 * (0.55 + 0.45 * min(1.0, (z_top - z) / (0.25 * L_))) * smooth(min(1.0, (z_top - z) / 0.15))
                    pale[_key(got[2][k])] = salt * fade
                    pale[_key(got[1][k])] = pale[_key(got[3][k])] = 0.3 * salt * fade
            return True
        ph = rng.uniform(0.0, 6.3)

        def width(z):
            if into_ and z < fan_top:
                return wide * lerp(prof((z_top - fan_top) / L_), spread / wide, ((fan_top - z) / max(fan_top - z_bot, 0.05)) ** 0.7)
            return wide * prof((z_top - z) / L_)

        def x_mid(z):
            t_ = z_top - z
            xm = x_at(z) + (wander * math.sin(t_ * 2.3 + ph) * min(1.0, t_ / 0.3) if wander else 0.0)
            if x_ > BWX - 1.0:    # (by her stem her side runs out forward of it, the more so low down: the weep bends aft along it)
                w_ = width(z) + 0.03
                lo_, hi_ = xm - 3.0, xm + w_
                if abs(h.side(hi_, z, hand)[0].x - hi_) > 0.01:
                    for _ in range(14):
                        mid_ = (lo_ + hi_) * 0.5
                        if abs(h.side(mid_, z, hand)[0].x - mid_) > 0.01:
                            hi_ = mid_
                        else:
                            lo_ = mid_
                    xm = min(xm, lo_ - w_)
            return xm
        S7 = (1.0, 0.72, 0.38, 0.0, -0.38, -0.72, -1.0)
        lines = [[h.side(x_mid(z) + width(z) * s_, z, hand)[0] for z in zs] for s_ in S7]
        facings = [h.side(x_mid(z), z, hand)[1] for z in zs]
        got = yard.on(x_).bands(lines, facings, "hull", 0.016)
        # (which of the seven lines across carry what share of the middle's: its strength falls off over the outer half
        #  of each side. The second review of 2026-11-25 measured the held weeps, five of seven lines at full strength,
        #  going from full to bare grey in one pixel from the battle camera: ruled bars)
        across = {"tongue": ((3, 1.0), (2, 0.8), (4, 0.8), (1, 0.4), (5, 0.4))}.get(kind, ((3, 1.0), (2, 0.85), (4, 0.85), (1, 0.45), (5, 0.45)))
        fin_ = fade_in if fade_in is not None else (min(0.35, 0.3 * L_) if kind in ("hold", "fan") else min(0.15, 0.35 * L_))
        for k, z in enumerate(zs):
            t_ = (z_top - z) / L_
            fi = smooth(min(1.0, (z_top - z) / max(0.03, fin_)))
            if kind == "tongue":
                body = (t_ / 0.25) ** 0.7 if t_ < 0.25 else max(0.0, (1.0 - t_) / 0.75) ** 1.1
            elif into_:
                if z >= fan_top:
                    body = 1.0 - 0.3 * ((z_top - z) / max(z_top - fan_top, 0.05)) ** 1.3
                else:
                    body = 0.7 * ((z - z_bot) / max(fan_top - z_bot, 0.05)) ** 0.8
            else:
                body = 1.0 if t_ <= keep else max(0.0, 1.0 - smooth((t_ - keep) / max(1.0 - keep, 0.05)))
            f = fi * body
            for j, sh in across:
                k_ = _key(got[j][k])
                stains[k_] = max(stains.get(k_, 0.0), min(1.0, rust * (sh * f) ** 1.6))
                dark[k_] = max(dark.get(k_, 0.0), core_dark * rust * sh * f)
        return True

    def holes_near(x, z0, z1, hand, gap=0.5):
        return any(hd_ == hand and abs(hx_ - x) < gap and z0 - 0.3 < hz < z1 + 0.3 for hx_, hz, hd_ in holes)

    deck_laid = []

    def deck_free_for(x0, x1, y0, y1):
        return not any(x0 < b1 and x1 > b0 and y0 < c1 and y1 > c0 for b0, b1, c0, c1 in deck_laid)

    def on_deck(pts, values):
        """A band lying on her deck: `pts` its lines across, `values` for each line a list of (wear, soot, salt) along it."""
        m.use(yard.half(pts[len(pts) // 2][len(pts[0]) // 2].x))
        got = m.bands(pts, [Z] * len(pts[0]), "deck", 0.012)
        for line_, vals in zip(got, values):
            for q_, (w_, s_, p_) in zip(line_, vals):
                k_ = _key(q_)
                if w_:
                    stains[k_] = max(stains.get(k_, 0.0), w_)
                if s_:
                    dark[k_] = max(dark.get(k_, 0.0), s_)
                if p_:
                    pale[k_] = max(pale.get(k_, 0.0), p_)

    CHX = [F(0.125), F(0.32), F(0.72) + 1.0, XT + 0.6]
    if fine:
        # her held weeps, laid first (the review of 2026-11-25: from the battle camera none of her weeps read): five or
        # six a side, 0.22-0.3 m to either side, seven points across, from her hawse, the forecastle's break, two
        # scuppers under her throwers and her davits' feet. The hawse's and the forward scupper's run on into her band
        # and fan out over it; the rest hold their strength over their first half and stop 40-75% of the way down
        HSC = [F(0.84), F(0.92)]                             # (the two scuppers under her throwers)
        scup = {PORT: [], STBD: []}
        for hand in (PORT, STBD):
            for x in HSC:
                x += rng.uniform(-0.25, 0.25)
                pp, nn = h.side(x, h.deck_z(x) - 0.16, hand)
                S.slot(yard.on(x), pp, nn, 0.3, 0.09, lift=0.012)
                scup[hand].append(x)
        # (the second review of 2026-11-25: each a brown 15-30 levels darker than her grey, not 45; its head as wide as
        #  what it runs from, spreading over its first 30%; wandering a little)
        for (p, n), hand in zip(hawse, (PORT, STBD)):
            streak(p.x + 0.02, p.z - 0.55, hand, 99.0, rng.uniform(0.27, 0.3), rust=rv.uniform(0.8, 0.92), kind="fan", spread=rng.uniform(0.45, 0.55),
                   slant=0.02, core_dark=rv.uniform(0.4, 0.45), head=0.75, wander=rv.uniform(0.03, 0.05))
        for hand in (PORT, STBD):
            # (x, how far under the deck's edge it starts, kind, its length's share of the side under it, how wide its
            #  head is against its spread: a scupper's 0.15 m to either side, the break's corner and a davit's foot less)
            held = [(KX + 0.35 + rng.uniform(-0.1, 0.1), 0.08, "hold", rng.uniform(0.5, 0.65), rv.uniform(0.4, 0.48)),
                    (scup[hand][0], 0.22, "fan", None, 0.53),
                    (scup[hand][1], 0.22, "hold", rng.uniform(0.6, 0.75), 0.53)]
            held += [(x_ + 0.3 * (1.0 if x_ > BX else -1.0) * (1.0 if abs(x_ - BX) < 1.3 else 0.0), 0.08, "hold", rng.uniform(0.45, 0.75),
                      rv.uniform(0.45, 0.55)) for x_, hd_ in dav_feet if hd_ == hand]
            for x, dz_, kind_, frac, head_ in held:
                if abs(x - BX) < 0.8:
                    x = BX + (0.8 if x > BX else -0.8)
                zt_ = h.deck_z(x) - dz_
                long_ = 99.0 if frac is None else frac * (zt_ - ZB - 0.03)
                streak(x, zt_, hand, long_, rng.uniform(0.27, 0.3), rust=rng.uniform(0.7, 0.92), kind=kind_, keep=0.55,
                       spread=rng.uniform(0.45, 0.55), core_dark=rv.uniform(0.4, 0.45), slant=rng.uniform(-0.015, 0.015),
                       head=head_, wander=rv.uniform(0.03, 0.05))
        # under each hawse hole two narrower weeps beside the held one, where the cable and the flukes chafe her
        for (p, n), hand in zip(hawse, (PORT, STBD)):
            streak(p.x - 0.7, p.z - 0.25, hand, rng.uniform(1.4, 2.0), 0.12, rust=0.85, slant=0.03, head=0.6, fade_in=0.2,
                   wander=rv.uniform(0.03, 0.05), core_dark=rv.uniform(0.4, 0.45))
            streak(p.x + 0.6, p.z - 0.35, hand, rng.uniform(0.8, 1.3), 0.1, rust=0.75, head=0.6, fade_in=0.2,
                   wander=rv.uniform(0.03, 0.05), core_dark=rv.uniform(0.4, 0.45))
        # her scuppers along the deck's edges, unevenly spaced: dark slots, and weeps from them in clusters of two to
        # four with bare plating between
        for hand in (PORT, STBD):
            x = BWX - 1.5 - rng.uniform(0.0, 1.0)
            while x > XT + 1.5:
                if (abs(x - BX) > 1.5 and abs(x - KX) > 0.7 and all(abs(x - s_) > 1.0 for s_ in scup[hand])
                        and not holes_near(x, h.deck_z(x) - 1.0, h.deck_z(x), hand, gap=0.55)):
                    zd = h.deck_z(x)
                    pp, nn = h.side(x, zd - 0.16, hand)
                    S.slot(yard.on(x), pp, nn, 0.28, 0.08, lift=0.012)
                    scup[hand].append(x)
                r_ = rng.random()
                x -= 1.2 if r_ < 0.2 else (rng.uniform(4.0, 6.0) if r_ > 0.8 else rng.uniform(2.0, 3.4))
        # under her throwers the deck's edge weeps: about one in three, in a cluster, of mixed lengths. (The second review
        # of 2026-11-25: weeps from the deck's edge all begun at one height with hard heads read as a row of ticks; each
        # now begins 0.05-0.3 m under the edge, fades in over 0.2 m from a narrow head and wanders)
        for hand in (PORT, STBD):
            free_ = [x for x in DX if all(abs(x - s_) > 1.0 for s_ in scup[hand][:2])]
            if not free_:
                continue
            i0 = rng.randint(0, max(0, len(free_) - 2))
            for j, x in enumerate(free_[i0:i0 + 2]):
                for g_ in range(rng.choice((1, 2))):
                    xx = x + rng.uniform(-0.45, 0.45)
                    long_ = rng.uniform(0.9, 1.4) if (j + g_) == 0 else rng.uniform(0.15, 0.6)
                    streak(xx, h.deck_z(xx) - 0.05 - rv.uniform(0.0, 0.25), hand, long_, rng.uniform(0.12, 0.18), rust=rng.uniform(0.7, 0.95),
                           keep=0.45, slant=rng.uniform(-0.03, 0.03), head=0.6, fade_in=0.2, wander=rv.uniform(0.03, 0.05),
                           core_dark=rv.uniform(0.4, 0.45))
        # dirty water: long dark runs from her deck's edge, wider than a weep, rusty water and grime: tongues,
        # strongest a quarter of the way down and narrowing to nothing, never into her band
        for hand in (PORT, STBD):
            x = BWX - rng.uniform(2.0, 5.0)
            while x > XT + 2.0:
                if abs(x - BX) > 1.5 and abs(x - KX) > 0.8 and not holes_near(x, h.deck_z(x) - 1.4, h.deck_z(x), hand, gap=0.5):
                    zt_ = h.deck_z(x) - 0.1
                    streak(x, zt_, hand, rng.uniform(0.45, 0.8) * (zt_ - ZB), rng.uniform(0.24, 0.32), rust=rng.uniform(0.5, 0.6),
                           core_dark=rng.uniform(0.85, 0.95), kind="tongue", wander=0.03, slant=rng.uniform(-0.03, 0.03))
                x -= rng.uniform(3.5, 8.0)
        for hand in (PORT, STBD):
            # (x, where it starts, how wide what it runs from is to either side: a scupper's 0.14 m; the deck's edge none)
            srcs = [(x, h.deck_z(x) - 0.22, 0.14) for x in scup[hand][2:]]
            srcs += [(kx + rng.choice((-0.5, 0.5)), h.deck_z(kx) - 0.05 - rv.uniform(0.0, 0.25), None) for kx in CHX]
            srcs += [(BWX - 0.1, h.deck_z(BWX) - 0.05 - rv.uniform(0.0, 0.25), None)]
            srcs.sort(key=lambda s_: -s_[0])
            want, done, bare_to, skipped = rng.randint(3, 5), 0, srcs[0][0] - rng.uniform(0.0, 3.0), True
            for x, zt_, src_ in srcs:
                if bare_to is not None:
                    if x > bare_to:
                        continue
                    bare_to, want, done = None, rng.randint(3, 5), 0
                if not skipped and rng.random() < 0.25:
                    skipped = True
                    continue
                skipped = False
                if rng.random() < 0.35:
                    wide, long_ = rng.uniform(0.15, 0.2), rng.uniform(1.0, 1.8)
                else:
                    wide, long_ = rng.uniform(0.09, 0.14), rng.uniform(0.3, 1.0)
                if streak(x, zt_, hand, long_, wide, rust=rng.uniform(0.7, 1.0), slant=0.05 * smooth((x - 26.0) / 5.0),
                          head=min(1.0, src_ / wide) if src_ else 0.6, fade_in=0.2, wander=rv.uniform(0.03, 0.05),
                          core_dark=rv.uniform(0.4, 0.45)):
                    done += 1
                    if done >= want:
                        bare_to = x - rng.uniform(3.0, 6.5)
        # under her scuttles: half have none, most of the rest a faint run of a few centimetres, one or two a side long
        for hand in (PORT, STBD):
            row = [(x, z) for x, z, hd_ in holes if hd_ == hand and all(abs(x - p_.x) > 0.5 for p_, _ in hawse)]
            order_ = list(range(len(row)))
            rng.shuffle(order_)
            longs = set(order_[:rng.choice((1, 2))])
            for i, (x, z) in enumerate(row):
                xj = x + rng.uniform(-0.03, 0.03)
                if i in longs:
                    streak(xj, z - 0.24, hand, rng.uniform(0.8, 1.3), rng.uniform(0.06, 0.075), rust=rng.uniform(0.75, 0.9), keep=0.35,
                           wander=rv.uniform(0.02, 0.03))
                elif rng.random() < 0.5:
                    continue
                elif rng.random() < 0.8:
                    streak(xj, z - 0.24, hand, rng.uniform(0.03, 0.15), rng.uniform(0.035, 0.05), rust=rng.uniform(0.35, 0.55), keep=0.3, short=True)
                else:
                    streak(xj, z - 0.24, hand, rng.uniform(0.25, 0.5), rng.uniform(0.045, 0.06), rust=rng.uniform(0.5, 0.65), keep=0.35,
                           wander=rv.uniform(0.02, 0.03))
        # salt: broad runs a side from her deck's edge, each its own length, clear of the weeps (more of them than first
        # built: the review of 2026-11-25; 0.2-0.3, so that at their palest they are 12-25 levels over her grey: the
        # second review found them glints)
        for hand in (PORT, STBD):
            x = BWX - rng.uniform(1.0, 3.0)
            while x > XT + 2.5:
                if abs(x - BX) > 1.5 and abs(x - KX) > 0.8 and not holes_near(x, h.deck_z(x) - 1.6, h.deck_z(x), hand, gap=0.45):
                    streak(x, h.deck_z(x) - 0.2, hand, rng.uniform(1.0, 2.2), rng.uniform(0.26, 0.38), salt=rng.uniform(0.2, 0.3), slant=rng.uniform(-0.04, 0.04))
                x -= rng.uniform(3.0, 6.0)
        # the band's top edge, ragged: tongues of it licking up her side, of every reach and width, some in twos and
        # threes and some leaning, with long bare stretches between
        for hand in (PORT, STBD):
            x = XT + 1.0 + rng.uniform(0.0, 3.0)
            while x < F(0.03):
                al = band_along(x, band_seed(hand))
                if al > 0.35 and rng.random() < 0.75:
                    for g_ in range(rng.choice((1, 1, 1, 2, 2, 3))):
                        reach = rng.uniform(0.3, 1.3) if rng.random() < 0.7 else rng.uniform(0.3, 0.6)
                        st = min(0.7, (0.45 + 0.2 * rng.random()) * max(al, 0.5) * 1.2)
                        streak(x, ZB + 0.03 + reach, hand, reach, rng.uniform(0.15, 0.45), rust=st, rise=True, slant=rng.uniform(-0.15, 0.15), core_dark=0.8)
                        x += rng.uniform(0.7, 1.6)
                x += rng.uniform(2.0, 7.0)
        # salt: a chalky bloom dried under her deck's edge, in runs of three to ten of her frames with clear gaps
        # between, laid on her side's own net from the deck's edge down
        TOP = len(h.rows_z(0.0)) - 1

        def bloom_net(u, hand):
            rz_ = h.rows_z(u)
            zd = rz_[TOP]
            j1 = max(j for j in range(TOP) if rz_[j] < zd - 0.08)
            w_ = zdeck(u)
            return [h.point(u, min(z_ / w_, 1.0), hand) for z_ in (zd, rz_[j1], rz_[j1 - 1])]
        for hand in (PORT, STBD):
            frames_ = sorted((h.point(u, 1.0, hand).x, u) for u in us)
            frames_ = [(x_, u) for x_, u in frames_ if XT + 1.0 < x_ < BWX - 0.5 and abs(x_ - BX) > 1.7 and abs(x_ - KX) > 0.8]
            stops = [(xo - wo - abs(so) - 0.3, xo + wo + 0.3) for xo, wo, zt, zb, so, ko in laid[hand] if zt > h.deck_z(xo) - 1.1]
            stops += [(x_ - 0.4, x_ + 0.4) for x_ in scup[hand]]
            stops += [(ax0, ax1) for ax0, ax1, az0, az1, ah in avoid if ah == hand]
            free = [not any(a_ < x_ < b_ for a_, b_ in stops) for x_, _ in frames_]
            i = rng.randint(0, 3)
            while i < len(frames_) - 1:
                count = rng.randint(3, 10)
                j = i
                while j < len(frames_) and j - i <= count and free[j] and (j == i or frames_[j][0] - frames_[j - 1][0] < 1.2):
                    j += 1
                if j - i < 3:
                    i += 1
                    continue
                run = frames_[i:j]
                n_ = len(run) - 1
                peak = rng.uniform(0.3, 0.42)                    # (the second review of 2026-11-25 found 0.7-0.9 frost-white, 65 levels over
                #                                                  her grey; it lies on her faded grey, up to 0.25 by the deck's edge)
                ph1, ph2, ph3 = (rng.uniform(0.0, 6.3) for _ in range(3))
                lines_, values, facing = [[] for _ in range(4)], [], []
                for k in range(2 * n_ + 1):
                    a_, b_ = bloom_net(run[k // 2][1], hand), bloom_net(run[(k + 1) // 2][1], hand)
                    e_, r1, r2 = ((p_ + q_) * 0.5 for p_, q_ in zip(a_, b_))
                    x_ = e_.x
                    along = max(0.0, math.sin(math.pi * k / (2 * n_))) ** 0.6
                    d_ = 0.03 + 0.82 * along * max(0.0, 0.6 * math.sin(x_ * 1.9 + ph1) + 0.45 * math.sin(x_ * 4.7 + ph2))
                    if any(hd_ == hand and abs(hx_ - x_) < 0.62 and hz > r2.z - 0.45 for hx_, hz, hd_ in holes):
                        d_ = min(d_, max(0.03, (0.5 - (e_.z - r1.z)) / max(r1.z - r2.z, 0.05)))
                    d_ = min(max(d_, 0.03), 0.85)
                    lines_[0].append(e_)
                    lines_[1].append(e_.lerp(r1, 0.45))
                    lines_[2].append(r1)
                    lines_[3].append(r1.lerp(r2, d_))
                    values.append((peak * along * (0.62 + 0.38 * math.sin(x_ * 1.3 + ph3)) * rng.uniform(0.85, 1.0), d_))
                    facing.append(h.side(x_, lines_[1][-1].z, hand)[1])
                m.use(yard.half(run[0][0]))
                got = m.bands(lines_, facing, "hull", 0.016)
                for k, (v_, d_) in enumerate(values):
                    xk = got[0][k].x
                    pale[_key(got[0][k])] = v_ * (0.5 + 0.3 * (0.5 + 0.5 * math.sin(xk * 2.3 + ph2)))
                    pale[_key(got[1][k])] = v_
                    pale[_key(got[2][k])] = v_ * (0.3 + 0.5 * d_)
                    pale[_key(got[3][k])] = 0.0
                i = j - 1 + rng.randint(3, 10)

        # her waterways: rust in the last 0.2 m of her decks at their edges, in patches with gaps, most by her scuppers
        def edge_y(x):
            return half_near(x)
        for hand in (PORT, STBD):
            x = BWX - 0.3
            hot = sorted(scup[hand] + CHX + DX + [fx_ for fx_, fy_, fr_, fs_ in feet if fy_ * hand > 0 and abs(fy_) + fr_ + 0.22 > edge_y(fx_) - 0.26],
                         reverse=True)
            while x > XT + 0.6:
                near_s = any(abs(x - s_) < 1.0 for s_ in hot)
                long_ = rng.uniform(1.2, 2.6) if near_s else rng.uniform(0.8, 3.4)
                x1, x0 = x, max(XT + 0.5, x - long_)
                if x1 > KX > x0:
                    x0 = KX + 0.15 if x1 > KX + 0.8 else x0
                    if x1 <= KX + 0.8:
                        x = KX - 0.15
                        continue
                if (rng.random() < 0.75 or near_s) and x1 - x0 > 0.5 and (x1 < BX - 1.0 or x0 > BX + 1.0):
                    st = rng.uniform(0.55, 0.85) if near_s else rng.uniform(0.3, 0.6)
                    nx_ = max(3, int((x1 - x0) / 0.25) + 1)
                    xs_ = [x1 - (x1 - x0) * i_ / (nx_ - 1) for i_ in range(nx_)]
                    lines_ = []
                    for off in (0.02, 0.09, 0.22):
                        lines_.append([Vector((q_, hand * (edge_y(q_) - off), deck_near(q_, edge_y(q_) - off))) for q_ in xs_])
                    vals = []
                    for li, sh in enumerate((0.8, 1.0, 0.0)):
                        row_ = []
                        for i_, q_ in enumerate(xs_):
                            t_ = i_ / (nx_ - 1)
                            env = smooth(min(t_, 1.0 - t_) / 0.22) * (0.7 + 0.3 * math.sin(q_ * 2.1 + hand))
                            v_ = st * sh * env
                            row_.append((v_ * 0.95, v_ * 0.38, 0.0))
                        vals.append(row_)
                    on_deck(lines_, vals)
                    ya_, yb_ = hand * (edge_y(x0) - 0.3), hand * (edge_y(x0) + 0.05)
                    deck_laid.append((x0 - 0.1, x1 + 0.1, min(ya_, yb_), max(ya_, yb_)))
                x = x0 - (rng.uniform(0.3, 1.2) if rng.random() < 0.6 else rng.uniform(1.5, 3.5))
        # her gangways either side of the casing: her men's feet wear the deck paler down their middles
        for hand in (PORT, STBD):
            y0_, y1_ = CH + 0.25, CH + 1.35
            x = CX0 - 0.3
            while x > CX1 + 0.3:
                long_ = rng.uniform(2.5, 6.0)
                x0, x1 = max(CX1 + 0.3, x - long_), x
                if not (x1 < BX - 1.0 or x0 > BX + 1.0) or x1 - x0 < 1.0:
                    x = x0 - 0.4
                    continue
                nx_ = max(3, int((x1 - x0) / 0.35) + 1)
                xs_ = [x1 - (x1 - x0) * i_ / (nx_ - 1) for i_ in range(nx_)]
                if all(y1_ < edge_y(q_) - 0.3 for q_ in xs_):
                    ym = (y0_ + y1_) * 0.5
                    lines_ = [[Vector((q_, hand * yy, deck_near(q_, yy))) for q_ in xs_] for yy in (y0_, ym, y1_)]
                    vals = []
                    for sh in (0.0, 1.0, 0.0):
                        row_ = []
                        for i_, q_ in enumerate(xs_):
                            t_ = i_ / (nx_ - 1)
                            env = smooth(min(t_, 1.0 - t_) / 0.3)
                            door_ = max([max(0.0, 1.0 - abs(q_ - d_) / 1.4) for d_ in DOORS] + [0.0])
                            g_ = 0.55 + 0.45 * noise.noise(Vector((q_ * 0.6, ym * hand, 61.0)))
                            v_ = sh * env * (0.05 + 0.03 * door_) * (0.6 + 0.5 * g_)
                            row_.append((0.0, 0.0, v_))
                        vals.append(row_)
                    on_deck(lines_, vals)
                    deck_laid.append((x0, x1, min(hand * y0_, hand * y1_), max(hand * y0_, hand * y1_)))
                x = x0 - rng.uniform(0.2, 0.8)

        # rings of rust at the feet of her bollards, fairleads, vents, hatches, throwers and racks, a short weep from
        # some of them running outboard with the deck's camber; none on a roof, nor where the waterway's rust is
        def on_roof(x, y):
            return ((CX1 - 0.3 < x < CX0 + 0.3 and abs(y) < CH + 0.2) or (AX1 - 0.3 < x < AX0 + 0.3 and abs(y) < AH + 0.2)
                    or (BA - 0.3 < x < BF + 0.3 and abs(y) < HB + 0.2))
        for fx_, fy_, fr_, fs_ in sorted(feet, key=lambda t: -t[0]):
            if on_roof(fx_, fy_) or fx_ > F(0.0) - 0.8 or fx_ < XT + 0.4 or abs(fx_ - BX) < 1.5 or abs(fx_ - KX) < 0.6 + fr_:
                continue
            ey = edge_y(fx_)
            r0, r1, r2 = fr_ * 0.9, fr_ + 0.07, fr_ + 0.22
            if abs(fy_) + r2 > ey - 0.26:
                continue
            if not deck_free_for(fx_ - r2, fx_ + r2, fy_ - r2, fy_ + r2):
                continue
            nring = 28
            st = min(0.9, 0.5 + fs_ * 0.8) * rng.uniform(0.8, 1.1)
            ph = rng.uniform(0.0, 6.3)
            lines_ = []
            for rr in (r0, r1, r2):
                lines_.append([Vector((fx_ + math.cos(2 * math.pi * k / nring) * rr, fy_ + math.sin(2 * math.pi * k / nring) * rr, 0.0)) for k in range(nring + 1)])
            for ln in lines_:
                for q_ in ln:
                    q_.z = deck_near(q_.x, q_.y)
            vals = []
            for sh in (1.0, 0.55, 0.0):
                vals.append([(st * sh * (0.6 + 0.4 * math.sin(2 * math.pi * k / nring * 2.0 + ph)),
                              st * sh * (0.6 + 0.4 * math.sin(2 * math.pi * k / nring * 2.0 + ph)) * 0.38, 0.0) for k in range(nring + 1)])
            on_deck(lines_, vals)
            deck_laid.append((fx_ - r2, fx_ + r2, fy_ - r2, fy_ + r2))
            if rng.random() < 0.55 and abs(fy_) > 0.6:
                out_ = 1.0 if fy_ > 0 else -1.0
                ya, long_ = fy_ + out_ * (r2 - 0.02), rng.uniform(0.3, 0.8)
                yb = ya + out_ * long_
                if abs(yb) > ey - 0.3:
                    yb = out_ * (ey - 0.3)
                if abs(yb - ya) > 0.2 and deck_free_for(fx_ - 0.12, fx_ + 0.12, min(ya, yb) + 0.02, max(ya, yb)):
                    nw_ = max(3, int(abs(yb - ya) / 0.08) + 1)
                    ys_ = [ya + (yb - ya) * i_ / (nw_ - 1) for i_ in range(nw_)]
                    wd = rng.uniform(0.05, 0.09)
                    lines_ = [[Vector((fx_ + dx * (1.0 - 0.6 * i_ / (nw_ - 1)), q_, deck_near(fx_, q_))) for i_, q_ in enumerate(ys_)] for dx in (wd, 0.0, -wd)]
                    vals = [[(0.0, 0.0, 0.0)] * nw_, [(st * 0.85 * (1.0 - i_ / (nw_ - 1)) ** 0.8, st * 0.25 * (1.0 - i_ / (nw_ - 1)) ** 0.8, 0.0) for i_ in range(nw_)],
                            [(0.0, 0.0, 0.0)] * nw_]
                    on_deck(lines_, vals)
                    deck_laid.append((fx_ - wd, fx_ + wd, min(ya, yb), max(ya, yb)))

    # ---- her weather, point by point
    yard.fire_points.sort(key=lambda q: -q[0])
    S.sockets_common(yard)
    hull_names = {"hull", "seam", "pennant"}                 # (her number weathers as her side does: painted out, it is gone)
    upper_names = {"upper", "door", "mast", "gun", "radar"}
    FADE = 0.2                                               # (her grey faded toward the salt's pale grey at most so far: the review of
    #                                                          2026-11-25 found 0.11 invisible from the battle camera)
    FX, FZ = F(0.5), 9.4

    def grime_at(x, hand):
        """How much her grey is dulled here: broad patches between the faded ones, where a convoy's grime has stayed on
        her (up to 0.14), so that from the battle camera her side is mottled, not one even grey."""
        s_ = 0.0 if hand > 0 else 1.9
        return 0.14 * smooth((0.05 + 0.35 * math.sin(x * 0.53 + 0.7 + s_) + 0.3 * math.sin(x * 0.23 + 2.9 + s_)
                              + 0.2 * math.sin(x * 0.91 + 1.2 + 1.3 * s_)) / 0.45)

    # (what lies on a skin, a weep, a run of salt, her number, takes the skin's own weather under it, read off the
    #  corners of the skin's face there, and carries its own on top: worked out at its own place, its edge showed against
    #  the skin wherever her weather changes faster than her skin's points are spaced; the review of 2026-11-25 found
    #  her painted-out number a ghost)
    sk_ = {}

    def under(p, base_, part):
        if not sk_:
            from mathutils.bvhtree import BVHTree
            names = list(m.paints)
            lying = m.lying
            sk_["keys"] = {_key(m.verts[v]) for v in lying}
            sk_["lies"] = m.info.get("lies_on", {})
            polys = {}
            for i, f in enumerate(m.faces):
                nm = names[m.fpaint[i]]
                if nm in ("hull", "upper") and not any(v in lying for v in f):
                    polys.setdefault(nm, []).append(f)
            pts_ = [tuple(v) for v in m.verts]
            sk_["polys"] = polys
            sk_["trees"] = {nm: BVHTree.FromPolygons(pts_, fs) for nm, fs in polys.items()}
            sk_["corner"] = {}
        if _key(p) not in sk_["keys"]:
            return None
        on_ = sk_["lies"].get(base_, base_)
        tree = sk_["trees"].get(on_)
        if tree is None:
            return None
        loc, nrm, idx, dist = tree.find_nearest(p)
        if loc is None or dist > 0.25:
            return None
        from mathutils.interpolate import poly_3d_calc
        f = sk_["polys"][on_][idx]
        w = poly_3d_calc([m.verts[j] for j in f], loc)
        got = [0.0, 0.0, 0.0]
        for j, share in zip(f, w):
            c = sk_["corner"].get((on_, j))
            if c is None:
                c = sk_["corner"][(on_, j)] = own(m.verts[j], nrm, on_, part)
            for i_ in range(3):
                got[i_] += c[i_] * share
        return got

    def weather(p, n_, paint, part):
        if paint.endswith(Model.ON):
            paint = paint[:-len(Model.ON)]
        k = _key(p)
        got = under(p, paint, part) if paint in ("hull", "pennant", "upper") else None
        if got is None:
            got = own(p, n_, paint, part)
        wear, soot, salt = got
        if paint in hull_names:
            salt *= 1.0 - 0.85 * min(1.0, stains.get(k, 0.0))
            wear = max(wear, stains.get(k, 0.0))
            soot = max(soot, dark.get(k, 0.0))
            salt = min(0.9, salt + pale.get(k, 0.0))
        elif paint in ("deck", "deck_seam", "lino"):
            wear = max(wear, stains.get(k, 0.0))
            soot = max(soot, dark.get(k, 0.0))
            salt = (salt + pale.get(k, 0.0)) * (1.0 - 0.9 * min(1.0, stains.get(k, 0.0)))
        elif paint not in ("boot", "antifoul"):
            wear, soot, salt = max(wear, stains.get(k, 0.0)), max(soot, dark.get(k, 0.0)), max(salt, pale.get(k, 0.0))
        return wear, soot, salt

    def own(p, n_, paint, part):
        """Her weather at a point of her own, before what a ribbon lying there carries."""
        salt = 0.0
        seed = 3.1 if p.y >= 0 else 7.7
        if paint == "boot":
            wear, soot = 0.03, 0.2
            if n_[0] < -0.9:
                soot = 0.12
        elif paint in hull_names:
            # (broad dinginess, more toward her bow and her waterline; the dark band where the sea washes her, wet dark
            #  paint and never red; over it her grey faded in broad patches)
            zd = max(h.deck_z(p.x), 0.5)
            up = min(max((p.z - ZB) / max(zd - ZB, 0.3), 0.0), 1.0)
            dim = 0.1 + 0.05 * noise.noise(Vector((p.x * 0.25, p.z * 0.35, seed))) + 0.04 * smooth((p.x - 8.0) / 24.0)
            dim *= 1.0 - 0.4 * up
            band = band_at(p.x, p.z, seed)
            patch = min(1.0, max(0.0, 0.5 + 0.8 * noise.noise(Vector((p.x * 0.35, p.z * 0.6, seed + 21.0)))))
            wear = 0.03 + (0.12 + 0.05 * patch - 0.02) * band
            soot = dim + (0.5 - 0.06 * patch - dim) * min(1.0, band * 1.3)
            soot += grime_at(p.x, PORT if p.y >= 0 else STBD) * (1.0 - min(1.0, band * 1.3)) * (0.7 + 0.3 * up)
            if p.z < ZB + 0.02:
                wear = min(wear, 0.04)
            if p.z > zd - 0.12 and abs(p.y) > 0.3:          # (the deck's edge: a thin dark line of grime and rust where the water runs)
                g = 0.5 + 0.5 * noise.noise(Vector((p.x * 0.4, seed, 41.0)))
                soot = max(soot, 0.16 + 0.12 * g)
                wear = max(wear, 0.1 + 0.3 * g)
            # (water run down her side from the deck's edge: faint upright streaks of grime, broadest near the edge)
            vs_ = noise.noise(Vector((p.x * 1.6, p.z * 0.1, seed + 31.0)))
            soot = max(soot, soot + 0.09 * max(0.0, vs_ + 0.1) * smooth((p.z - ZB - 0.3) / 1.0))
            # (a light speckle of rust over her whole side: a ship that was not painted for months)
            sp = max(0.0, noise.noise(Vector((p.x * 0.8, p.z * 1.1, seed + 5.0))) - 0.25)
            wear = max(wear, 0.24 * sp)
            salt = FADE * fade_at(p.x, p.z, PORT if p.y >= 0 else STBD) * (1.0 - min(1.0, band * 1.5))
        elif paint == "antifoul":
            wear = 0.12 * max(0.0, noise.noise(Vector((p.x * 0.2, p.y * 0.5, p.z * 0.5))))
            soot = 0.0
        elif paint in ("deck", "deck_seam", "lino"):
            # (a worked steel deck: broad darker patches where her men and their gear stand most; salt dried on it in
            #  broad pale patches, most on her forecastle and her quarterdeck; rust only where a ribbon carries it)
            pt = smooth((noise.noise(Vector((p.x * 0.13, p.y * 0.22, 3.0))) + 0.12) / 0.45)
            soot = 0.04 + 0.03 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.35, p.y * 0.35, 0.0)))) + 0.1 * pt
            wear = 0.03 * max(0.0, noise.noise(Vector((p.x * 0.17, p.y * 0.14, 1.7))))
            salt = 0.09 + 0.07 * noise.noise(Vector((p.x * 0.12, p.y * 0.14, 5.0))) - 0.05 * pt
            ends = max(smooth((p.x - F(0.25)) / 5.0), smooth((F(0.8) - p.x) / 4.0))
            sp = smooth((noise.noise(Vector((p.x * 0.21, p.y * 0.33, 9.0))) + 0.08) / 0.42)
            salt += ends * 0.13 * sp
            if abs(p.y) > half_near(p.x) - 0.08 and p.z < h.deck_z(p.x) + 0.1:
                g = 0.5 + 0.5 * noise.noise(Vector((p.x * 0.35, seed, 43.0)))
                soot = max(soot, 0.08 + 0.08 * g)
            if p.z > h.deck_z(p.x) + 1.0:                   # (her roofs and platforms see less of the sea)
                salt *= 0.6
        else:
            # (her houses and fittings: broad dinginess; grime at the foot of every wall where it meets a deck, over its
            #  lowest 0.3 m; rust at their edges here and there; salt in faint broad patches; the funnel's soot on what
            #  stands abaft it)
            soot = 0.04 * (0.5 + 0.5 * noise.noise(Vector((p.x * 0.07, p.y * 0.1, p.z * 0.1))))
            wear = 0.04 + 0.04 * noise.noise(Vector((p.x * 0.07, p.y * 0.1, p.z * 0.1 + 9.0)))
            if paint in upper_names:
                salt = max(0.0, 0.09 * noise.noise(Vector((p.x * 0.15, p.z * 0.4, seed + 3.0))))
                sp = max(0.0, noise.noise(Vector((p.x * 0.7, p.y * 0.7 + p.z * 0.6, 15.0))) - 0.3)
                wear = max(wear, 0.22 * sp)
                d_ = Vector((p.x - FX, p.y, p.z - FZ))
                if -9.0 < d_.x < 1.0 and abs(d_.y) < 3.0 and -4.5 < d_.z < 1.0:
                    near = max(0.0, 1.0 - abs(d_.z + 0.5) / 4.5) * max(0.0, 1.0 - max(0.0, -d_.x - 1.0) / 8.0) * max(0.0, 1.0 - abs(d_.y) / 3.0)
                    soot = max(soot, 0.25 * near)
            if abs(n_[2]) < 0.5 and paint not in ("glass", "black", "brass", "brass_dull", "lens"):
                floors = [deck_near(p.x, p.y)]
                if CX1 - 0.1 < p.x < CX0 + 0.1 and abs(p.y) < CH + 0.2:
                    floors.append(ZC)
                if AX1 - 0.1 < p.x < AX0 + 0.1 and abs(p.y) < AH + 0.2:
                    floors.append(ZA)
                if BA - 0.2 < p.x < BF + 0.4 and abs(p.y) < 3.2:
                    floors.append(ZR1)
                dzl = min((p.z - f_ for f_ in floors if p.z - f_ > -0.1), default=9.0)
                if -0.1 < dzl < 0.3:
                    gr = 0.75 + 0.25 * noise.noise(Vector((p.x * 0.9, p.y * 0.9, 23.0)))
                    soot = max(soot, 0.16 * gr * (1.0 - max(dzl, 0.0) / 0.3) ** 1.3)
                    wear = max(wear, 0.08 * gr * (1.0 - max(dzl, 0.0) / 0.3) ** 2)
        return wear, soot, salt
    m.weather = weather


BUILDERS.update({
    "Escort_JAP": lambda fine: kaibokan("JAP", fine),
    "Escort_JAP_1943": lambda fine: kaibokan("JAP", fine, year=1943),
})
