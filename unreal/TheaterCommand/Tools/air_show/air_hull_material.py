#!/usr/bin/env python3
"""M_AirHull's and M_AirHullInk's nodes on plain numbers (row flyB17New; AIR-SCENE item 120).

Runs Tools/build_content.py's own build_air_hull() on air_metal_material.py's stand-in nodes. An aircraft that wears
painted sheets keeps M_AirPaint's two laws, the glare guard and the fill, so on the cases of air_metal_grid that both can
hold (a point with a finish of its own, no worn chips) her roughness, specular, metal and emissive are AirSheen::Law's and
FillLaw's to the last figure: a node wired to the wrong pin or a number changed on one side alone fails here. And the
paint laid over her: its own colour on plain skin, darker in a seam, never more than a third lighter on a worn edge; over
any other aircraft's, by the sheet's dirt alone. And their far forms (row flyFarPaint): with six numbers in the copy the
same to the last figure as the near ones with those numbers in the ink, without the rivets, and her panes plain.
No Unreal here. Usage:
    air_metal_grid > grid.txt
    python3 -I -B Tools/air_show/air_hull_material.py Tools/build_content.py grid.txt
"""
import importlib.util
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("air_metal_material", os.path.join(HERE, "air_metal_material.py"))
metal = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(metal)
_metal_ev = metal.ev


def ev(n, ctx, memo):
    """air_metal_material's evaluator taught these materials' own kinds."""
    if id(n) in memo:
        return memo[id(n)]

    def pin(p):
        if p in n.ins:
            s, o = n.ins[p]
            return metal.pick(ev(s, ctx, memo), s.kind, o)
        return n.consts[p]
    if n.kind == "MaterialExpressionVertexColor":
        r = ctx["points"]
    elif n.kind == "MaterialExpressionPower":
        r = metal.op(lambda a, b: a ** b, pin("Base"), n.props["const_exponent"])
    elif n.kind == "MaterialExpressionSine":
        r = math.sin(2.0 * math.pi * pin("") / n.props["period"])
    elif n.kind == "MaterialExpressionDivide":
        r = metal.op(lambda a, b: a / b, pin("A"), pin("B"))
    elif n.kind == "MaterialExpressionMin":
        r = metal.op(min, pin("A"), pin("B"))
    elif n.kind == "MaterialExpressionConstant3Vector":
        r = n.props["constant"][:3]
    elif n.kind == "MaterialExpressionPixelNormalWS":
        r = ctx["N"]
    elif n.kind == "MaterialExpressionPerInstanceCustomData":
        r = ctx["hers"][n.props["data_index"]]
    elif n.kind == "MaterialExpressionTextureSampleParameter2D":
        r = ctx[n.props["parameter_name"] + (" about" if "const_mip_value" in n.props else "")]
    else:
        return _metal_ev(n, ctx, memo)
    memo[id(n)] = r
    return r


_metal_pick = metal.pick
metal.ev = ev  # (its own calls for a node's inputs come here too, and a picture's "RGB" is all of it)
# (and each point's colour is its RGB, its place across her the "A")
metal.pick = lambda value, kind, o: _metal_pick(value, "Vector" if kind == "MaterialExpressionVertexColor" else kind, "" if o == "RGB" else o)


class Unreal(metal.Unreal):
    class MaterialProperty(metal.Unreal.MaterialProperty):
        MP_BASE_COLOR = "colour"
        MP_NORMAL = "normal"

    class TextureMipValueMode:
        TMVM_MIP_BIAS = "bias"

    @staticmethod
    def LinearColor(*rgba):
        return rgba

    @staticmethod
    def load_asset(path):
        return path


class Material:
    """what is set on the material itself"""
    def __init__(self):
        self.has = {}

    def set_editor_property(self, name, value):
        self.has[name] = value


def build(src, name, ink, far=False):
    start = src.index("\ndef build_air_hull(") + 1
    body = src[start:src.index("\ndef build_air_hull_or_tell", start)]
    metal.block_of = lambda _: "import builtins\nbuiltins._hull_env = dict(globals())\n"
    metal.build("")
    import builtins
    env = dict(builtins._hull_env)
    del builtins._hull_env
    made, kept, material = {}, {}, Material()

    def to_property(s, o, prop):
        if prop in kept:
            raise ValueError("%s connected twice" % prop)
        kept[prop] = (s, o)

    def new_material(named):
        made["name"] = named
        return material
    env.update(unreal=Unreal(), new_material=new_material, finish=lambda m: made.update(finished=True), to_property=to_property,
               AIR_TEXTURES="/Air", sampler_for=lambda t: "how " + t)
    exec(compile(body, "build_content.py build_air_hull", "exec"), env)
    env["build_air_hull"](name, ink, far)
    if made != {"name": name, "finished": True}:
        raise ValueError("it made %s" % made)
    if material.has != ({"used_with_instanced_static_meshes": True} if far else {}):
        raise ValueError("%s has %s" % (name, material.has))
    return kept


def nodes_of(out):
    seen = {}

    def walk(n):
        if id(n) not in seen:
            seen[id(n)] = n
            for s, _ in n.ins.values():
                walk(s)
    for s, _ in out.values():
        walk(s)
    return seen.values()


def main(argv):
    if len(argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    with open(argv[0]) as f:
        src = f.read()
    bad = 0

    def check(ok, what):
        nonlocal bad
        bad += 0 if ok else 1
        print("  %s %s" % ("ok  " if ok else "FAIL", what))

    def run(out, ctx):
        memo = {}
        return {k: metal.pick(ev(s, ctx, memo), s.kind, o) for k, (s, o) in out.items()}
    hull, ink = build(src, "M_AirHull", False), build(src, "M_AirHullInk", True)
    feeds = ["colour", "emissive", "metal", "normal", "rough", "spec"]
    check(sorted(hull) == feeds and sorted(ink) == feeds, "both feed colour, normal, roughness, specular, metal and their own light")
    check(src.count('("M_AirHull", lambda: build_air_hull_or_tell("M_AirHull", False))') == 1 and src.count('("M_AirHullInk", lambda: build_air_hull_or_tell("M_AirHullInk", True))') == 1,
          "both in the build's list of materials, by their own names")
    # ANY OTHER AIRCRAFT'S SHEETS (Battle/AirHullKinds.h): which of Content/Models/Hull's files are brought in with them.
    space = {}
    exec(compile(src[src.index("\ndef painted_sheets("):src.index("\ndef hull_texture(")], "build_content.py", "exec"), space)
    hers = ["B17New.hull", "B17New.json"] + ["B17New_%s_%s.png" % (s, k) for s in "AB" for k in ("Colour", "Normal", "Finish")]
    others = ["Bf109.hull", "Bf109_A_Colour.png", "Bf109_A_Colour_ITA.png", "Bf109_A_Normal.png", "Bf109_A_Finish.png", "Bf109_A_Normal_GER.png", "Bf109_old.png",
              "MustangBare.hull", "MustangBare_A_Colour.png", "MustangBare_B_Finish.png", "Zero_A_Colour.png"]
    check(space["painted_sheets"](hers) == {} and space["painted_sheets"](others + hers) == {
        "Bf109": [("Bf109", "A", "Colour"), ("Bf109", "A", "Colour_ITA"), ("Bf109", "A", "Finish"), ("Bf109", "A", "Normal")],
        "MustangBare": [("MustangBare", "A", "Colour"), ("MustangBare", "B", "Finish")]},
        "every other painted aircraft's sheets found by its pack, and the new B-17's brought in as before")
    known = {"SheenSun", "SheenLowSun", "SheenGlare", "SheenFloor", "SheenSpec", "Roughness", "Specular", "FillSky", "FillBelow", "FillSun", "FillMirror",
             "HullTone", "HullRelief", "HullEdition"}
    for named, out, more in (("M_AirHull", hull, {"HullWorn", "HullLean", "HullRuns", "HullPhase", "HullMost", "HullTint"}), ("M_AirHullInk", ink, {"InkThrough", "InkPlain"})):
        params = {n.param: n.default for n in nodes_of(out) if n.param}
        sheets = sorted({n.props["parameter_name"] for n in nodes_of(out) if n.kind == "MaterialExpressionTextureSampleParameter2D"})
        check(set(params) == known | more and params["HullEdition"] == 3.0 and sheets == ["Colour", "Finish", "Normal"], "%s: the numbers and pictures the game knows, edition 3" % named)

    def ctx_of(x):
        tune, inks, s, e, n, u, v = x[0:7], x[7:9], tuple(x[9:12]), tuple(x[12:15]), tuple(x[15:18]), x[18], x[19]
        params = {"Roughness": inks[0], "Specular": inks[1], "SheenFloor": tune[1], "SheenSpec": tune[2], "SheenGlare": tune[5],
                  "SheenSun": s + (0.0,), "FillSky": tuple(x[28:31]) + (0.0,), "FillBelow": tuple(x[31:34]) + (0.0,), "FillSun": s + (x[34],), "FillMirror": x[35]}
        return {"N": n, "E": e, "points": (1.0, 1.0, 1.0, 0.3), "params": params, "Normal": (0.0, 0.0, 1.0),
                "Colour": tuple(x[25:28]), "Colour about": tuple(x[25:28]), "Finish": (1.0, 0.9 - u, v)}
    worst, cases, guarded = 0.0, 0, 0
    with open(argv[1]) as f:
        for line in f:
            x = [float(t) for t in line.split()]
            gain, metal_all, metal_from, graze, u, v, chips = x[0], x[3], x[4], x[6], x[18], x[19], x[20]
            if gain != 1.0 or metal_all != 1.0 or graze != 0.0 or chips != 0.0 or not 0.05 <= u <= 0.78 or 0.0 < v < metal_from + 0.05:
                continue
            got = run(hull, ctx_of(x))
            worst = max([worst, abs(got["rough"] - x[22]), abs(got["spec"] - x[23]), abs(got["metal"] - x[24])] + [abs(a - b) for a, b in zip(got["emissive"], x[36:39])])
            guarded += 1 if abs(got["rough"] - max(0.9 - u, x[1])) > 1e-6 else 0
            cases += 1
    check(cases > 200 and guarded > 20 and worst <= 1e-9, "her finish and her light are M_AirPaint's laws: %d cases (%d where the low sun's guard speaks), worst difference %.3g" % (cases, guarded, worst))
    plain = {"N": (0.0, 0.0, 1.0), "E": (0.0, 0.6, 0.8), "points": (0.5, 0.25, 1.0, 1.0), "params": {}, "Normal": (0.1, 0.2, 0.97), "Colour": (0.06, 0.06, 0.04),
             "Colour about": (0.06, 0.06, 0.04), "Finish": (1.0, 0.5, 0.0)}
    linear = tuple(c ** 2.2 for c in plain["points"][:3])
    near = lambda a, b: max(abs(p - q) for p, q in zip(a, b)) <= 1e-12
    got = run(hull, plain)
    check(near(got["colour"], tuple(a * b for a, b in zip(plain["Colour"], linear))) and near(got["normal"], plain["Normal"]) and got["emissive"] == (0.0, 0.0, 0.0),
          "her colour is the sheet's times the point's, her facing the sheet's, and with nothing set she gives no light of her own")
    # HOW WORN: the sheet's red, in doublings of light 32 steps each about 128 (paint.py's worn).
    red = lambda doublings: (128.0 + 32.0 * doublings) / 255.0
    soot, chip = dict(plain, Finish=(red(-1.5), 0.5, 0.0)), dict(plain, Finish=(red(2.0), 0.5, 0.8))
    of = lambda ctx, **asked: run(hull, dict(ctx, params=asked))
    share = lambda ctx, **asked: of(ctx, **asked)["colour"][0] / (ctx["Colour"][0] * linear[0])
    check(share(soot) == 1.0 and share(chip) == 1.0 and of(chip)["metal"] == 0.8, "as painted unless she is asked otherwise, whatever the sheet's red")
    check(2.5 < share(soot, HullWorn=-1.0) < 2.0 ** 1.5 and 0.21 < share(chip, HullWorn=-1.0) < 0.26 and of(chip, HullWorn=-1.0)["metal"] == 0.0 and share(plain, HullWorn=-1.0) < 1.01,
          "nearly new: soot %.2f times lighter, a chip %.2f of itself and none of it metal, plain paint alike" % (share(soot, HullWorn=-1.0), share(chip, HullWorn=-1.0)))
    hub = dict(plain, Finish=(red(0.0), 0.5, 1.0))
    check(of(hub, HullWorn=-1.0)["metal"] == 1.0 and of(hub, HullWorn=1.4)["metal"] == 1.0, "a part that is bare metal by nature stays metal on any of them")
    check(0.46 < share(soot, HullWorn=0.7) < 2.0 ** -1.04 and share(chip, HullWorn=0.7, HullMost=0.35) < 2.0 ** 0.36 and of(chip, HullWorn=0.7)["metal"] == 0.8,
          "worn further: soot %.2f of itself, a chip at most %.2f times lighter" % (share(soot, HullWorn=0.7), share(chip, HullWorn=0.7, HullMost=0.35)))
    sways = [share(dict(soot, points=(0.5, 0.25, 1.0, k / 200.0)), HullLean=0.5, HullPhase=0.2) for k in range(201)]
    turns = sum(1 for a, b, c in zip(sways, sways[1:], sways[2:]) if b > a and b >= c)
    check(turns in (5, 6) and 1.5 < max(sways) < 1.72 and 0.58 < min(sways) < 0.65, "and swayed across her: %d clean places from tip to tip, her soot %.2f to %.2f of itself" % (turns, min(sways), max(sways)))
    check(all(abs(a - b) < 1e-12 for a, b in zip(of(plain, HullTint=(0.9, 1.0, 0.8, 1.0))["colour"], (plain["Colour"][k] * linear[k] * (0.9, 1.0, 0.8)[k] for k in range(3))))
          and near(of(hub, HullTint=(0.9, 1.0, 0.8, 1.0))["colour"], run(hull, hub)["colour"]), "her tint is times her colour, and the bare metal has none of it")
    seam = dict(plain, Colour=(0.012, 0.012, 0.008))
    edge = dict(plain, Colour=(0.5, 0.5, 0.5))
    even, dark, pale = (run(ink, c)["colour"] for c in (plain, seam, edge))
    check(near(even, linear) and all(0.3 * a < b < 0.6 * a for a, b in zip(linear, dark)) and near(pale, tuple(1.35 * a for a in linear)),
          "paint laid over her: its own colour on plain skin, %.2f of it in a seam a fifth as light, 1.35 at the most on a worn edge" % (dark[0] / linear[0]))
    # ANY OTHER AIRCRAFT'S ("InkPlain"): the dirt under it and not the colours, and never metal.
    laid = lambda ctx, plainly: run(ink, dict(ctx, params={"InkPlain": plainly}))
    black = dict(plain, Colour=(0.012, 0.012, 0.012), Finish=(red(0.0), 0.5, 0.0))
    check(all(laid(c, 0.0) == run(ink, c) for c in (plain, seam, edge, chip, hub, black)) and run(ink, hub)["metal"] == 1.0 and all(laid(c, 1.0)["metal"] == 0.0 for c in (chip, hub)),
          "on the new B-17 as before; on any other it is paint, over bare metal too")
    clean, sooty, bright = (laid(c, 1.0)["colour"][0] / linear[0] for c in (black, soot, chip))
    check(abs(clean - 1.0) < 1e-12 and run(ink, black)["colour"][0] < 0.5 * linear[0] and 0.5 < sooty < 0.56 and bright == 1.35,
          "a squadron's colour over a nose the sheet has black is that colour (%.2f of it by the sheet's light), over soot %.2f of it, 1.35 at the most" % (run(ink, black)["colour"][0] / linear[0], sooty))
    # PAST 300 M (Battle/AirFar.h, the row flyFarPaint): the same two drawn as copies, each one's six numbers in her copy.
    far, far_ink = build(src, "M_AirHullFar", False, True), build(src, "M_AirHullFarInk", True, True)
    check(src.count('("M_AirHullFar", lambda: build_air_hull_or_tell("M_AirHullFar", False, True))') == 1 and src.count('("M_AirHullFarInk", lambda: build_air_hull_or_tell("M_AirHullFarInk", True, True))') == 1,
          "the far two in the build's list of materials, by their own names")
    for named, out, near_form, gone in (("M_AirHullFar", far, hull, {"HullRelief", "HullWorn", "HullLean", "HullPhase", "HullMost"}), ("M_AirHullFarInk", far_ink, ink, {"HullRelief"})):
        params, before = ({n.param: n.default for n in nodes_of(each) if n.param} for each in (out, near_form))
        pictures = sorted({n.props["parameter_name"] for n in nodes_of(out) if n.kind == "MaterialExpressionTextureSampleParameter2D"})
        check(params == {k: v for k, v in before.items() if k not in gone} and pictures == ["Colour", "Finish"] and "normal" not in out,
              "%s: the near one's numbers but what comes with the copy, the same edition, and no rivets read" % named)
    grids, dirts = [], ((-0.56, 0.14, 0.10, 0.90, 0.76 / 0.68, 0.72), (-0.30, 0.16, 0.90, 0.93, 0.70 / 0.68, 0.84), (-0.78, 0.10, 0.35, 0.85, 0.81 / 0.68, 0.62))
    with open(argv[1]) as f:
        for k, line in enumerate(f):
            if k % 37 == 0:
                grids.append([float(t) for t in line.split()])
    off = {"sheet": 0.0, "ink": 0.0}
    apart = lambda a, b: max(abs(p - q) for p, q in zip(a, b)) if isinstance(a, tuple) else abs(a - b)
    for k, x in enumerate(grids):
        worn, lean, phase, tone, marks, through = dirts[k % len(dirts)]
        ctx = dict(ctx_of(x), points=(0.5, 0.25, 0.75, (k * 7 % 11) / 11.0), hers=(worn, lean, phase, tone, marks, through), Finish=(red((k % 9 - 4) / 2.0), 0.9 - x[18], x[19]))
        ctx["Colour about"] = tuple(c * 1.3 for c in ctx["Colour"])
        look = dict(ctx["params"], HullTone=1.1, HullRuns=2.4, HullTint=(0.9, 1.0, 0.8, 1.0))
        a = run(far, dict(ctx, params=look))
        b = run(hull, dict(ctx, params=dict(look, HullWorn=worn, HullLean=lean, HullPhase=phase, HullTone=1.1 * tone)))
        off["sheet"] = max([off["sheet"]] + [apart(a[p], b[p]) for p in a])
        for plainly in (0.0, 1.0):
            look = dict(ctx["params"], HullTone=0.68, InkThrough=0.9, InkPlain=plainly)
            solid = dict(ctx, points=(0.5, 0.25, 0.75, 1.0))
            a = run(far_ink, dict(solid, params=look))
            b = run(ink, dict(solid, params=dict(look, HullTone=0.68 * marks, InkThrough=0.9 * through)))
            off["ink"] = max([off["ink"]] + [apart(a[p], b[p]) for p in a])
    check(len(grids) > 100 and off["sheet"] <= 1e-9 and off["ink"] <= 1e-9,
          "each the near one's paint, finish and light with her numbers in the ink: %d cases, worst difference %.3g on her sheets, %.3g on what is laid over them" % (len(grids), off["sheet"], off["ink"]))
    pane = dict(soot, points=(43 / 255.0, 66 / 255.0, 84 / 255.0, 0.0), hers=dirts[0], params={"SheenFloor": 0.62, "SheenSpec": 0.12, "HullTone": 0.68, "InkPlain": 1.0}, Finish=(red(-2.0), 0.95, 1.0))
    got = run(far_ink, pane)
    check(near(got["colour"], tuple(c ** 2.2 for c in pane["points"][:3])) and got["metal"] == 0.0 and got["rough"] == 0.62, "her panes the colour they are given, whatever dirt and metal the sheet has there, no metal and as dull as her paint may be at the least")
    print("air_hull_material: %s" % ("FAILED" if bad else "ok"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
