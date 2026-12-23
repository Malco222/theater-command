#!/usr/bin/env python3
"""M_AirGlass's nodes against AirGlass::Look (row flyGlass; AIR-SCENE item 112).

Runs Tools/build_content.py's own build_air_glass() on air_metal_material.py's stand-in nodes, as plain numbers, and
compares its emissive and opacity with AirGlass::Look as "air_glass_test --grid" prints it, case for case: a node wired
to the wrong pin or a constant changed on one side alone fails here. Its defaults (the tune, the edition) are checked
against the numbers given. No Unreal here. Usage:
    air_glass_test --grid > grid.txt
    python3 -I -B Tools/air_show/air_glass_material.py Tools/build_content.py grid.txt
"""
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("air_metal_material", os.path.join(HERE, "air_metal_material.py"))
metal = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(metal)
_metal_ev = metal.ev


def ev(n, ctx, memo):
    """air_metal_material's evaluator taught this material's three other kinds."""
    if id(n) in memo:
        return memo[id(n)]

    def pin(p):
        if p in n.ins:
            s, o = n.ins[p]
            return metal.pick(ev(s, ctx, memo), s.kind, o)
        return n.consts[p]
    if n.kind == "MaterialExpressionVertexColor":
        r = ctx["colour"]
    elif n.kind == "MaterialExpressionPixelDepth":
        r = ctx["depth"]  # (the engine's units, a hundredth of a metre)
    elif n.kind == "MaterialExpressionPower":
        power = n.props["const_exponent"]
        r = metal.op(lambda a, b: a ** b, pin("Base"), power)
    elif n.kind == "MaterialExpressionDivide":
        r = metal.op(lambda a, b: a / b, pin("A"), pin("B"))
    else:
        return _metal_ev(n, ctx, memo)
    memo[id(n)] = r
    return r


metal.ev = ev  # (its own calls for a node's inputs come here too)


class Material:
    def __init__(self):
        self.props = {}

    def set_editor_property(self, name, value):
        self.props[name] = value


class Unreal(metal.Unreal):
    class MaterialProperty:
        MP_EMISSIVE_COLOR = "emissive"
        MP_OPACITY = "share"

    class BlendMode:
        BLEND_TRANSLUCENT = "translucent"

    class MaterialShadingModel:
        MSM_UNLIT = "unlit"


def build(src):
    start = src.index("\ndef build_air_glass():") + 1
    body = src[start:src.index("\ndef build_air_glass_or_tell", start)]
    made = {}

    def new_material(name):
        made["name"], made["m"] = name, Material()
        return made["m"]
    # (the stand-in node functions are air_metal_material's own: its build() runs a block it is given, here one that
    # hands them back; to_property and the material are this check's)
    kept = {}
    metal.block_of = lambda _: "import builtins\nbuiltins._glass_env = dict(globals())\n"
    metal.build("")
    import builtins
    env = dict(builtins._glass_env)
    del builtins._glass_env

    def to_property(s, o, prop):
        if prop in kept:
            raise ValueError("%s connected twice" % prop)
        kept[prop] = (s, o)
    env.update(unreal=Unreal(), new_material=new_material, finish=lambda m: made.update(finished=True), to_property=to_property)
    exec(compile(body, "build_content.py build_air_glass", "exec"), env)
    env["build_air_glass"]()
    return made, kept


def main(argv):
    if len(argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    with open(argv[0]) as f:
        src = f.read()
    made, out = build(src)
    bad = 0

    def check(ok, what):
        nonlocal bad
        bad += 0 if ok else 1
        print("  %s %s" % ("ok  " if ok else "FAIL", what))
    props = made["m"].props
    check(made["name"] == "M_AirGlass" and made.get("finished") and props == {"blend_mode": "translucent", "shading_model": "unlit"},
          "M_AirGlass: see-through, unlit, one face only")
    check(src.count('("M_AirGlass", build_air_glass_or_tell)') == 1, "in the build's list of materials, by its own name (TC_REBUILD=M_AirGlass)")
    check(sorted(out) == ["emissive", "share"], "it feeds its light and its share, nothing else")
    params = {}

    def walk(n, seen):
        if id(n) in seen:
            return
        seen.add(id(n))
        if n.param:
            params[n.param] = n.default
        for s, _ in n.ins.values():
            walk(s, seen)
    seen = set()
    for s, _ in out.values():
        walk(s, seen)
    check(params.get("GlassEdition") == 1.0 and (params.get("GlassVeil"), params.get("GlassFace"), params.get("GlassRim")) == (0.16, 0.08, 0.85)
          and (params.get("GlassVeilFar"), params.get("GlassVeilFromM"), params.get("GlassVeilPerM")) == (0.80, 12.0, 1.0 / 48.0),
          "its defaults AirGlass::Tune's and AirGlass's from afar, its edition AirGlass::Edition's (1)")
    check(sorted(params) == ["GlassBelow", "GlassEdition", "GlassFace", "GlassRim", "GlassSky", "GlassSun", "GlassVeil", "GlassVeilFar", "GlassVeilFromM", "GlassVeilPerM"],
          "its parameters the ten the game knows")
    worst, cases, glints, aways = 0.0, 0, 0, set()
    with open(argv[1]) as f:
        for line in f:
            x = [float(t) for t in line.split()]
            if len(x) != 28:
                check(False, "a grid line of %d numbers" % len(x))
                break
            ctx = dict(N=tuple(x[7:10]), E=tuple(x[10:13]), colour=tuple(c ** (1 / 2.2) for c in x[13:16]), depth=x[27] * 100.0,
                       params={"GlassVeil": x[0], "GlassVeilFar": x[26], "GlassFace": x[1], "GlassRim": x[2], "GlassSun": (x[4], x[5], x[6], x[3]),
                               "GlassSky": tuple(x[16:19]) + (0.0,), "GlassBelow": tuple(x[19:22]) + (0.0,)})
            memo = {}
            got = {k: metal.pick(ev(s, ctx, memo), s.kind, o) for k, (s, o) in out.items()}
            worst = max([worst, abs(got["share"] - x[25])] + [abs(a - b) for a, b in zip(got["emissive"], x[22:25])])
            glints += 1 if x[22] > 1.0 else 0
            aways.add(x[27])
            cases += 1
    check(cases > 1000 and glints > 50 and len(aways) >= 5 and worst <= 1e-9,
          "its nodes give AirGlass::Look's numbers: %d cases (%d in the sun's glint, %d distances from the eye), worst difference %.3g" % (cases, glints, len(aways), worst))
    print("air_glass_material: %s" % ("FAILED" if bad else "ok"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
