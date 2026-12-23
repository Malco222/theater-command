"""The fine ships the French and Italian navies still lacked (see fineships.py, which writes them out): France's big
destroyer with her four funnels in two pairs and her cruiser with one broad funnel behind a tall tower, Italy's destroyer
with one great funnel and her guns in pairs. Our own models, from published measurements of the types; no name, no number,
and their paint never depends on the year.
"""
import math

import finebig as big  # noqa: I001  (it brings bpy, and mathutils with it)
import fineships as fs
import shipfit as fit
from finebig import alley, deck_boats, light, lights, tub_on
from fineships import Ship
from mathutils import Vector
from rigid import PORT, STBD, Y, Z
from shipfit import Frame, man, rail, rpoly, rr, sym

FRENCH = {"hull": "828E99", "upper": "93A0AB", "deck": "50585F", "planks": "9C8F78", "roof": "6D7883", "door": "7A8691", "boat": "93A0AB", "bag": "C9C4B4", "plane": "74828E"}
ITALIAN = {"hull": "9CA2A1", "upper": "A4AAA8", "deck": "575E60", "roof": "7F8685", "door": "8A908F", "boat": "A4AAA8", "bag": "D8D5C8", "red": "9C2F2A", "white": "D8D8D2"}


# =========================================================================================================================
# What the two destroyers share
# =========================================================================================================================
def round_bridge(S, x0, zb, half, long, wing, arm, wing_gun, seed, stack=1, open_top=True):
    """A destroyer's round-fronted bridge standing on `zb`, its fore end at `x0`: a block `half` broad and `long` deep, a
    platform on it with wings out to `wing` and a screen, the glazed wheelhouse, on its roof the open bridge and the
    director with an arm of `arm` metres (`stack` of them, one on the other). `wing_gun`: the light gun at the platform's
    after end. Returns the wheelhouse roof's height and the platform's."""
    m, y = S.m, S.y
    S.on(x0)
    F0 = Frame(m, (0, 0, 0))
    R = lambda a, b, h: rpoly(sym([(x0 - a, h * .38, 1.5), (x0 - a - h * .72, h, 1.8), (x0 - b, h, .4)]), 1.0, 6)
    z2, _ = fit.house(m, 0, 0, 0, zb, 2.35, plan=R(0.0, long, half))
    pl = rpoly(sym([(x0 + .6, 1.1, 1.5), (x0 - 1.4, half + .1, .9), (x0 - 2.2, wing, .5), (x0 - 4.8, wing, .5), (x0 - 5.7, half + .2, .5), (x0 - long + .2, half + .2, .3)]), .6, 4)
    m.prism(pl, z2 - .1, z2 + .03, "upper", top_paint="deck", bottom=True)
    zf = z2 + .03
    edge = [Vector((*v, zf)) for v in fit._offset(pl, -.05)]
    front = sorted((v for v in edge if v.x > x0 - 5.8), key=lambda v: math.atan2(v.y, v.x - (x0 - 5.8)))
    fit.bulwark(m, front, 1.12, centre=(x0 - 5.4, 0, zf), ribs=1.0)
    aft = x0 - long + .3
    rail(m, [(x0 - 5.9, half + .1, zf), (aft, half + .1, zf), (aft, -half - .1, zf), (x0 - 5.9, -half - .1, zf)], 1.0, 1.4, 3)
    hw = half * .78
    pw = R(.4, 6.0, hw)
    z3, _ = fit.house(m, 0, 0, 0, zf, 2.25, plan=pw, roof="deck")
    fit.windows(m, fit.band_of(pw, x0 - 3.4), zf + 1.15, .64, .64, .1, .2, centre=(x0 - 3, 0))
    for hand in (PORT, STBD):
        fit.dress(m, x0 - half * .9, x0 - long + .4, hand * half, zb, 2.35, hand, seed + hand, doors=(.3, .8))
        fit.door(Frame(m, (x0 - 4.8, hand * hw, zf), 90 * hand), (0, 0, 0), .66, 1.6, .2, ajar=95 if hand < 0 else 0)
        for xx in (x0 - 2.6, x0 - 4.5):
            F0.bar((xx, hand * (half - .05), zb + .8), (xx, hand * (wing - .25), z2 - .1), .08, .1, "upper")
        fit.glasses(Frame(m, (x0 - 2.7, hand * (wing - .6), zf), 50 * hand), (0, 0, 0), 1.25, 1.4)
        man(Frame(m, (x0 - 3.15, hand * (wing - .95), zf), 50 * hand), "look")
        man(Frame(m, (x0 - 4.2, hand * (wing - 1.5), zf), 90 * hand), "ease", hat="cap")
        fit.lamp(Frame(m, (x0 - 4.35, hand * (wing - .45), zf), 80 * hand), (0, 0, 0), .17, 1.3)
        fit.ladder(Frame(m, (x0 - long - .02, hand * 1.7, zb), 180), (0, 0, 0), 2.4, .42)
        light(S, wing_gun, x0 - long + 2.0, hand * (half - .95), zf, hand * 75)
        fit.raft(Frame(m, (x0 - long + 3.4, hand * (half + .07), zb + 1.2)), (0, 0, 0), 2.1, 1.0, .14, tilt=-hand * 84, legs=False)
    # the open bridge over it, and the director behind the men
    top = fit._offset(pw, -.08)
    if open_top:
        v3 = [Vector((*v, z3)) for v in top]
        front = sorted((v for v in v3 if v.x > x0 - 3.4), key=lambda v: math.atan2(v.y, v.x - (x0 - 3.4)))
        fit.bulwark(m, front, 1.05, centre=(x0 - 3.4, 0, z3), ribs=1.0)
        rail(m, [(x0 - 3.5, hw - .1, z3), (x0 - 5.9, hw - .1, z3), (x0 - 5.9, -hw + .1, z3), (x0 - 3.5, -hw + .1, z3)], .95, 1.2, 2)
    else:
        rail(m, [(x0 - 5.9, -hw + .1, z3), (x0 - 2.6, -hw + .1, z3), (x0 - 1.1, -hw * .62, z3), (x0 - .6, 0, z3), (x0 - 1.1, hw * .62, z3), (x0 - 2.6, hw - .1, z3), (x0 - 5.9, hw - .1, z3)], .95, 1.2, 2)
    man(Frame(m, (x0 - 1.4, .75, z3), 10), "look")
    man(Frame(m, (x0 - 1.5, -.8, z3), -30), "look", hat="cap")
    fit.compass(Frame(m, (x0 - 1.1, 0, z3)), (0, 0, 0), 1.1)
    xd = x0 - 4.4
    r = arm * .56
    m.lathe((xd, 0, z3 - .04), Z, [(0, r * 1.05), (.85, r * .96), (.9, r * 1.08), (1.0, r * 1.08)], "upper", 28, (False, True))
    dn = fit.director(y, "director.fore", xd, z3 + .96, arm, style="drum", r=r, high=1.5)
    if stack > 1:
        fit.director(y, "director.fore.2", xd, z3 + .96 + 1.9, arm * .68, style="drum", r=r * .66, high=1.05, parent=dn, hoods=False)
    y.fire_points.append((x0 - 4.0, 0.0, zb))
    return z3, zf


def signal_mast(S, x, z, high, bags, legs, lean, lamp_up):
    """The foremast: its legs, a searchlight's platform on its face, the flag lockers at `bags` (x, y, z) with the hoists up to
    its yard."""
    m, y = S.m, S.y
    S.on(x)
    head, ends = fit.mast(y, x, z, high, lean=lean, legs=legs, spread=1.9, yards=((.62, .27), (.82, .16)), r=.25)
    G = Frame(m, (x - lean * lamp_up, 0, z + lamp_up))
    G.slab(rr(1.9, -.5, -1.05, 1.05, .3, 3), 0, .08, "upper", "deck", bottom=True)
    rail(m, [G.p((a, b, .08)) for a, b in ((-.4, .95), (1.8, .95), (1.8, -.95), (-.4, -.95))], .95, 1.0, 2)
    fit.searchlight(G.sub((1.1, 0, .08)), (0, 0, 0), .46, 6, .55)
    bx, by, bz = bags
    for s in (-1, 1):
        G.bar((1.5, s * .7, 0), (.2, s * .1, -1.6), .08, .08, "upper")
        fit.flagbag(Frame(m, (bx, s * by, bz), 90 * s), (0, 0, 0), 1.3, 2, 5 + s)
        fit.halyards(m, (bx, s * by, bz + 1.05), [v + Vector((-.05, -s * .5 * i, 0)) for v in ends if v.y * s > 0 and v.z < z + high * .72 for i in range(4)])
    S.head = head
    return head


def fore_house(S, plan, x0, x1, half, seed, gaps):
    """The long house on the forecastle that the second gun and the bridge stand on; rails along its edge at `gaps`."""
    m, y = S.m, S.y
    xm = (x0 + x1) / 2
    zb = y.deck(x0) + 2.3
    S.on(x0)
    fit.house(m, 0, 0, 0, y.deck(x1) - .1, zb - y.deck(x1) + .1, plan=plan, on=S.D)
    xd = x0 - .6
    while S.edge(xd) < half + .85:                               # (nothing hangs on her wall where the walk past it is narrow)
        xd -= .2
    for hand in (PORT, STBD):
        fit.dress(m, xd, x1 + .6, hand * half, y.deck(xm) + .05, 2.25, hand, seed + hand, doors=(.12, .5, .85))
        for run in gaps:
            rail(m, [(a, hand * b, zb) for a, b in run], 1.0, 1.3, 3)
    return zb


def gun_foot(S, x, r):
    """The ring on her deck that a gun turns on."""
    S.on(x)
    S.m.lathe((x, 0, S.y.deck(x) - .05), Z, [(0, r), (.3, r)], "upper", 28)


def mine_rails(S, x0, x1, off=3.3):
    """Two pairs of rails for mines along her quarterdeck, on their sleepers."""
    S.m.use("aft")
    F = Frame(S.m, (0, 0, 0))
    at = lambda x: min(off, S.edge(x) - 1.15)
    n = max(3, int((x0 - x1) / 3.4))
    xs = [x0 + (x1 - x0) * k / n for k in range(n + 1)]
    for hand in (PORT, STBD):
        for o in (-.5, .5):
            F.pipe([(x, hand * (at(x) + o), S.D(x, at(x) + o) + .07) for x in xs], .05, "steel", 5)
        x = x0 - .8
        while x > x1 + .3:
            b = hand * at(x)
            F.bar((x, b - .62, S.D(x, b) + .03), (x, b + .62, S.D(x, b) + .03), .1, .05, "steel")
            x -= 2.0


# =========================================================================================================================
# France's destroyer
# =========================================================================================================================
def destroyer_fra():
    """The big French destroyer: five single guns in shields, two forward and three aft; four raked funnels in two pairs with
    the side torpedo tubes between them, a third bank on the middle line; a round-fronted bridge of three levels and a
    tripod."""
    S = Ship("Destroyer_FRA", "Destroyer, French layout (our own model)", "destroyer", "FRA",
             dict(L=129.3, B=11.8, D=3.6, T=3.9, step_at=15.8, step=2.4, sheer=2.0, rake=6.0, counter=2.4, flare=.6, fine=1.66, full=.72, rows=(1.45, 2.1, 2.8), upper=4), break_x=-2.0, colours=FRENCH)
    m, y = S.m, S.y
    Z0 = y.deck(0.0)
    bore, long, big_s = .1386, 5.9, 3.4
    single = lambda letter, x, up, bear: fit.shield_gun(y, f"turret.{letter}", x, y.deck(x), up, bear, bore, long, S=big_s, style="FRA", crew=6)
    zb = fore_house(S, rpoly(sym([(40.4, 2.1, 1.0), (35.2, 3.35, 3.0), (17.4, 3.35, 1.0)]), 1.0, 6), 36.8, 18.0, 3.35, 213,
                    (((33.6, 3.2), (35.2, 3.15), (39.5, 2.2), (40.2, 1.4)), ((17.6, 3.2), (20.6, 3.2))))
    single("A", 45.2, 0.0, 0.0)
    single("B", 36.8, 2.3, 0.0)
    gun_foot(S, 45.2, 1.5)
    z3, zf = round_bridge(S, 32.4, zb, 3.15, 10.4, 5.35, 2.9, "f13", 223)
    signal_mast(S, 20.3, zb, 18.6, (22.8, 2.75, zf), 2.6, .06, 7.4)
    for hand in (PORT, STBD):
        light(S, "f37", 18.0, hand * 4.55, S.D(18.0, 4.55), hand * 72)
    fs.forecastle_break(S, 15.8, (-2.8, 2.8))
    # ---- the four funnels
    for k, (x0, x1, fa, fb) in enumerate(((14.2, 1.8, 11.4, 4.8), (-5.6, -18.2, -8.6, -15.2))):
        z = fs.funnel_house(S, (x0 + x1) / 2, x0, x1, 2.35, 1.35, 35 + k)
        for i, fx in enumerate((fa, fb)):
            fit.funnel(y, fx, z, 7.3 - .25 * k, 4.3, 3.0, .13, .10, "FRA", platform=.44, whistle=k == 0 and i == 0)
        y.fire_points.append((fa + 2.7, 0.0, Z0 + 1.3))
        for hand in (PORT, STBD):
            fit.cowl(Frame(S.on((fa + fb) / 2), ((fa + fb) / 2, hand * 1.35, z)), (0, 0, 0), .36, 1.8)
    fs.hung_boats(S, 8.6, 4.2, ("motor", "whaler"), 7.4)
    # ---- torpedo tubes: two at each side between the pairs of funnels, three on the middle line
    for hand, side in ((PORT, "P"), (STBD, "S")):
        fit.tube_bank(y, f"tubes.{side}", -1.9, Z0 + .05, 2, 7.4, .31, .74, .95, "GER", y=hand * 3.8, limits=(-125, 5) if hand > 0 else (-5, 125))
    fit.tube_bank(y, "tubes.1", -31.7, Z0 + .05, 3, 7.4, .31, .74, .95, "GER")
    fs.side_gun(S, -11.9, 4.15, Z0 + 2.4, 1.65, lambda x, yy, zz, b: light(S, "f37", x, yy, zz, b, 1.65), face=92)
    # ---- the third gun on a house of its own abaft the funnels
    fs.after_house(S, -20.4, -26.8, 2.7, Z0 + 2.3, 241, doors=(.5,), rails_=((-20.7, -22.2),))
    single("W", -24.2, 2.3, 180.0)
    # ---- the after house: the light's tower, the mainmast, the fourth gun over the fifth
    zh = fs.after_house(S, -36.4, -46.2, 2.9, Z0 + 2.3, 251, doors=(.12, .5, .9), rails_=((-37.0, -40.4), (-44.6, -45.7)))
    single("X", -42.4, 2.3, 180.0)
    single("Y", -52.4, 0.0, 180.0)
    gun_foot(S, -52.4, 1.5)
    fs.light_tower(S, -38.9, zh, 2.5, .48)
    main, _ = fit.mast(y, -37.1, zh, 10.5, lean=.02, yards=((.84, .15),), r=.17)
    y.fire_points.append((-41.0, 0.0, zh))
    # ---- her decks
    fs.stern_charges(S, -62.8, 5, 1.25, guns=(-47.6,), thrower_at=-47.6)
    fs.deck_litter(S, ((14.4, 13.4), (-19.2, -21.8)), seed=45)
    fs.hands_on_deck(S, ((29.6, .87, 90, "rail"), (3.4, .8, 160, "stand"), (-27.6, .5, -100, "stand"), (-36.0, .74, 120, "point"), (-57.4, .5, 30, "haul"), (52.2, .5, 60, "stand"), (-44.4, .8, 90, "ease")))
    for hand in (PORT, STBD):
        fit.reel(S.F(41.6, hand * 2.9), (0, 0, 0), .4, .7)
        fit.reel(S.F(-57.8, hand * 2.3), (0, 0, 0), .38, .6)
        fit.mushroom(S.F(51.0, hand * 1.5), (0, 0, 0), .26, .7)
        fit.raft(S.F(-23.8, hand * (S.edge(-23.8) - .9)), (0, 0, .1), 2.2, 1.0, .14, stack=2)
        fit.raft(S.F(-40.4, hand * (S.edge(-40.4) - .9)), (0, 0, .1), 2.2, 1.0, .14, stack=2)
        fit.locker(S.F(-26.6, hand * (S.edge(-26.6) - .75), None, 90), (0, 0, 0), (.6, 1.4, .9))
    fit.hatch(S.F(-57.4, 0), (0, 0, 0), .9, .8, .42)
    fs.forecastle(S, 58.4, 53.0, 50.0, .66, hatch_x=55.6, bitts_=(55.8, 32.0, 14.0, -28.6, -55.4), bw_half=3.1)
    S.deck_rails(16.2, 62.6)
    S.deck_rails(-63.0, 15.4, gaps=((-64, -61.6),))
    S.scuttles(17.5, 53, 1.2, 2.2)
    S.scuttles(20, 51, 3.5, 2.2, low=2.6)
    S.scuttles(-56, 14, 1.1, 2.5, low=1.5, skip=((-20, 13),))
    S.cable(-59, 15.4, .48)
    S.prop_guards(-54.6)
    ens, jack = S.staffs()
    S.screws(2, 3, 1.6)
    top = S.head
    S.wires([(top - Z * .3, jack - Z * .1, 0), (top - Z * .4 + Y * .2, main - Z * 1.68 + Y * .8, .8), (top - Z * .4 - Y * .2, main - Z * 1.68 - Y * .8, .8), (main - Z * .2, ens + Z * 4.0, .6)])
    return S.done(1.3)


# =========================================================================================================================
# Italy's destroyer
# =========================================================================================================================
def destroyer_ita():
    """The Italian fleet destroyer: two pairs of 120 mm guns, one on the forecastle and one on the after house, a single one
    between her two banks of tubes; a rounded bridge under two directors; one great raked funnel; mines along her
    quarterdeck; red and white stripes on her forecastle."""
    S = Ship("Destroyer_ITA", "Destroyer, Italian layout (our own model)", "destroyer", "ITA",
             dict(L=106.7, B=10.2, D=3.4, T=3.6, step_at=13.6, step=2.3, sheer=1.9, rake=5.5, counter=2.2, flare=.6, fine=1.66, full=.72, rows=(1.4, 2.0, 2.65), upper=4), break_x=-1.2, colours=ITALIAN)
    m, y = S.m, S.y
    Z0 = y.deck(0.0)
    big.stripes(S, 40.6, 1.5, 7)
    pair = lambda letter, x, up, bear: fit.shield_gun(y, f"turret.{letter}", x, y.deck(x), up, bear, .12, 5.8, S=3.6, style="ITA", crew=6, barrels=2)
    zb = fore_house(S, rpoly(sym([(31.6, 1.4, 1.2), (27.8, 3.2, 2.2), (14.9, 3.2, 1.0)]), 1.0, 6), 28.6, 15.4, 3.2, 313, (((15.1, 3.05), (18.0, 3.05)),))
    pair("A", 36.2, 0.0, 0.0)
    gun_foot(S, 36.2, 1.6)
    z3, zf = round_bridge(S, 30.2, zb, 2.75, 10.2, 4.7, 2.5, "i20", 323, stack=2, open_top=False)
    signal_mast(S, 18.0, zb, 17.0, (20.8, 2.35, zf), 2.5, .10, 6.6)
    for hand in (PORT, STBD):
        fit.oerlikon(y, 15.6, hand * 4.05, S.D(15.6, 4.05), hand * 72, 24, 1)
    fs.forecastle_break(S, 13.6, (-2.4, 2.4))
    # ---- her one funnel
    z = fs.funnel_house(S, 6.6, 12.0, 1.4, 2.45, 1.4, 45)
    fit.funnel(y, 6.6, z, 8.2, 8.0, 3.7, .17, .10, "ITA", n=40, platform=.46)
    y.fire_points += [(11.2, 0.0, Z0 + 1.3), (2.0, 0.0, Z0 + 1.3)]
    fs.hung_boats(S, 8.2, 3.75, ("motor", "whaler"), 7.0)
    fs.side_gun(S, 1.6, 3.55, Z0 + 2.3, 1.4, lambda x, yy, zz, b: light(S, "i20", x, yy, zz, b, 1.4), face=88)
    # ---- the tubes, the single gun on its round stand between them
    for i, tx in enumerate((-4.9, -20.6)):
        fit.tube_bank(y, f"tubes.{i + 1}", tx, Z0 + .05, 3, 7.4, .30, .74, .95, "UK")
    S.on(-12.7)
    fit.house(m, 0, 0, 0, Z0, 1.5, plan=[(-12.7 + math.cos(t) * 2.0, math.sin(t) * 2.0) for t in [2 * math.pi * k / 28 for k in range(28)]], on=S.D)
    fit.shield_gun(y, "turret.X", -12.7, y.deck(-12.7), 1.5, 180.0, .12, 4.6, S=3.0, style="ITA", crew=5, limits=(-150, 150))
    # ---- the after house, the light's tower, the after pair
    zh = fs.after_house(S, -25.2, -38.0, 2.7, Z0 + 2.3, 351, doors=(.12, .5, .9), rails_=((-25.8, -30.6), (-36.2, -37.5)))
    pair("Y", -33.8, 2.3, 180.0)
    fs.light_tower(S, -28.0, zh, 2.4, .46)
    for hand in (PORT, STBD):
        light(S, "i20", -26.9, hand * 2.85, tub_on(S, -26.9, hand * 2.85, zh, 1.35, 2.7, open_to=-hand * 90), hand * 95, 1.35)
    main, _ = fit.mast(y, -25.9, zh, 10.0, lean=.02, yards=((.84, .15),), r=.16)
    y.fire_points.append((-31.6, 0.0, zh))
    # ---- her decks
    mine_rails(S, -39.4, -48.0)
    fs.stern_charges(S, -51.6, 4, 1.1, guns=(-39.6,), thrower_at=-39.6, stow=0)
    fs.deck_litter(S, ((12.4, 11.4), (-9.8, -11.8)), seed=55)
    fs.hands_on_deck(S, ((25.0, .86, 90, "rail"), (-1.0, .6, 160, "stand"), (-15.6, .55, -100, "stand"), (-24.8, .76, 120, "point"), (-43.4, .14, 30, "haul"), (42.4, .5, 60, "stand"), (-36.6, .82, 90, "ease")))
    for hand in (PORT, STBD):
        fit.reel(S.F(32.6, hand * 2.9), (0, 0, 0), .4, .7)
        fit.reel(S.F(-46.6, hand * .75), (0, 0, 0), .34, .6)
        fit.mushroom(S.F(41.4, hand * 1.5), (0, 0, 0), .26, .7)
        fit.raft(S.F(-30.6, hand * (S.edge(-30.6) - .85)), (0, 0, .1), 2.1, 1.0, .14, stack=2)
        fit.raft(S.F(-15.0, hand * (S.edge(-15.0) - .85)), (0, 0, .1), 2.1, 1.0, .14, stack=2)
        fit.locker(S.F(-24.4, hand * (S.edge(-24.4) - .7), None, 90), (0, 0, 0), (.55, 1.2, .8))
    fit.hatch(S.F(-44.8, 0), (0, 0, 0), .9, .8, .42)
    fs.forecastle(S, 47.6, 43.0, 40.4, .62, hatch_x=45.2, bitts_=(45.4, 26.0, 12.2, -10.6, -37.6), bw_half=2.8)
    S.deck_rails(14.0, 51.4)
    S.deck_rails(-51.8, 13.2, gaps=((-52.8, -50.4),))
    S.scuttles(15, 43, 1.2, 2.2)
    S.scuttles(17, 42, 3.4, 2.2, low=2.4)
    S.scuttles(-46, 12, 1.05, 2.5, low=1.4, skip=((-18, 11),))
    S.cable(-49, 13.2, .46)
    S.prop_guards(-44.8)
    ens, jack = S.staffs()
    S.screws(2, 3, 1.5)
    top = S.head
    S.wires([(top - Z * .3, jack - Z * .1, 0), (top - Z * .4 + Y * .2, main - Z * 1.6 + Y * .8, .7), (top - Z * .4 - Y * .2, main - Z * 1.6 - Y * .8, .7), (main - Z * .2, ens + Z * 4.0, .6)])
    return S.done(1.2)


# =========================================================================================================================
# France's cruiser
# =========================================================================================================================
def cruiser_fra():
    """Four houses of two guns, a tall round-fronted tower with one broad funnel close behind it, six twin high-angle guns in
    shields along her sides, the aircraft on a catapult abaft the funnel, torpedo tubes in bays under the deck."""
    def more(S, spots):
        A, Z2 = S.A, S.Z2
        big.cross_catapult(S, -2.0, A, dict(span=10.6, paint="plane"), 14.6, (-7.6, 5.2, 7.2, 8.6, 20), 28.0)
        big.davit_boats(S, 9.6, 5.5, A, ("motor", "motor"), 8.4)
        deck_boats(S, ((-20.2, 2.3, 8.6, "motor", False), (-20.2, -2.3, 8.6, "whaler", True)), Z2)
        lights(S, -13.6, 3.6, Z2 + 2.4, .6, 92, foot=Z2)
        for hand in (PORT, STBD):
            fit.raft(Frame(S.on(17.6), (17.8, hand * 3.9, Z2)), (0, 0, 0), 2.3, 1.1, .15, stack=3)
            fit.raft(Frame(S.on(-25.6), (-25.6, hand * 3.6, Z2)), (0, 0, 0), 2.2, 1.0, .14, stack=2)
            fit.cowl(Frame(S.on(17.0), (17.2, hand * 1.4, Z2)), (0, 0, 0), .42, 1.9)
            fit.cowl(Frame(S.on(-11.2), (-11.0, hand * 1.3, Z2)), (0, 0, 0), .4, 1.8)
            man(Frame(S.m, (4.6, hand * 4.8, A), 30 * hand), "ease")
            man(Frame(S.m, (16.0, hand * 3.9, Z2), 90 * hand), "stand")
        alley(S, 37.0, -4.0, S.h1, 4, 4.6)
        alley(S, -16.0, -41.0, S.h1, 2, 4.5)
    L = dict(style="FRA", bridge=big.bridge_fra, stack=2, q=1.0, more=more, wells=((4.6, -8.8),), top_guns=("f13", 1.45), tube_style="GER", tube_lift=.62, tube_crew=False, deck="planks", colours=FRENCH,
             aa=[("f100", 17.6, 6.3, "A", 80, dict(pillar=True)), ("f100", -17.8, 6.3, "A", 92, dict(pillar=True)), ("f100", -26.6, 6.3, "A", 100, dict(pillar=True)), ("f37", 25.2, 6.4, "A", 76), ("f37", -33.6, 6.4, "A", 110),
                 ("f13", 36.2, 5.4, "A", 50), ("f13", -31.0, 3.6, "2", 105), ("f13", -73.0, 4.8, "D", 130, dict(bare=True))])
    return big.capital("cruiser", "FRA", L)


MED = {"Destroyer_FRA": destroyer_fra, "Destroyer_ITA": destroyer_ita, "Cruiser_FRA": cruiser_fra}
