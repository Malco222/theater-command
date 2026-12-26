#!/usr/bin/env python3
"""M_AirPaint's nodes against AirSheen's law (rows flyB17Sheen, flyMustangMetal and flySkyFill; AIR-SCENE items 101, 102).

Runs Tools/build_content.py's own "if air:" block (the nodes of M_AirPaint) on stand-in node functions, as plain
numbers, and compares its roughness, specular, metal and emissive with AirSheen::Law, GuardOf and FillLaw as
air_metal_grid prints them, case for case. So a node wired to the wrong pin, two inputs swapped, an output taken from
the wrong channel or a constant changed on one side alone fails here, where air_metal_test's M8 (names, defaults)
would pass. The parameters the game never sets (SheenEdge, SheenLowSun, SheenGlassBelow, FillEdition) take the
script's own defaults, so they are checked against AirSheen's too. Also: nothing carried (U = V = 0), no chips and no
fill is the ink exactly, and the emissive nothing.
The block's inputs from M_MapSurface above it are stand-ins: "tinted" the paint's colour, "chipped" the worn chips'
share, "given" the figures' own fill (left out of the battles' own form, build_map_surface's field, which M_AirPaint is).
No Unreal here: "unreal" is a stand-in that only names node kinds. Usage:
    air_metal_grid > grid.txt
    python3 -I -B Tools/air_show/air_metal_material.py Tools/build_content.py grid.txt
"""
import sys
import textwrap


class Kind:
    def __init__(self, name):
        self.name = name


class Unreal:
    """The stand-in for the unreal module: unreal.MaterialExpressionX is a kind named X."""

    def __getattr__(self, name):
        return Kind(name)

    class MaterialProperty:
        MP_ROUGHNESS = "rough"
        MP_SPECULAR = "spec"
        MP_METALLIC = "metal"
        MP_EMISSIVE_COLOR = "emissive"


class Node:
    def __init__(self, kind, **props):
        self.kind = kind
        self.ins = {}
        self.consts = {}
        self.props = props
        self.param = None
        self.default = None


def block_of(src):
    start = src.index("\n    if air:\n        # M_AirPaint")
    end = src.index("\n    finish(m)", start)
    return textwrap.dedent(src[start + 1:end])


def build(src):
    """The block run on stand-in nodes: the nodes behind roughness, specular, metal and emissive."""
    out = {}

    def node(m, kind, x, y, **props):
        return Node(kind.name, **props)

    def scalar(m, name, default, x, y):
        n = Node("Scalar")
        n.param, n.default = name, default
        return n

    def vector(m, name, default, x, y):
        n = Node("Vector")
        n.param, n.default = name, default
        return n

    def connect(s, o, t, pin):
        t.ins[pin] = (s, o)

    def _feed(m, t, pin, v):
        if isinstance(v, (int, float)):
            t.consts[pin] = float(v)
        else:
            s, o = v if isinstance(v, tuple) else (v, "")
            connect(s, o, t, pin)

    def one_in(m, kind, s, x=0, y=0):
        n = Node(kind.name)
        _feed(m, n, "", s)
        return n

    def node_from(m, kind, s, x, y, **props):
        n = Node(kind.name, **props)
        _feed(m, n, "", s)
        return n

    def two(name):
        def make(m, a, b, x=0, y=0):
            n = Node(name)
            _feed(m, n, "A", a)
            _feed(m, n, "B", b)
            return n
        return make

    def lerp(m, a, b, t, x=0, y=0):
        n = Node("MaterialExpressionLinearInterpolate")
        _feed(m, n, "A", a)
        _feed(m, n, "B", b)
        _feed(m, n, "Alpha", t)
        return n

    def to_property(s, o, prop):
        if prop in out:
            raise ValueError("%s connected twice" % prop)
        out[prop] = (s, o)

    def stand_in(name):
        n = Node("Input")
        n.param = name
        return n

    env = dict(unreal=Unreal(), node=node, scalar=scalar, vector=vector, connect=connect, _feed=_feed, one_in=one_in,
               node_from=node_from, times=two("MaterialExpressionMultiply"), plus=two("MaterialExpressionAdd"), lerp=lerp,
               to_property=to_property, chipped=stand_in("chipped"), tinted=stand_in("tinted"), given=stand_in("given"),
               m=None, air=True, field=True)
    exec(compile(block_of(src), "build_content.py if-air block", "exec"), env)
    return out


def sat(x):
    return tuple(sat(p) for p in x) if isinstance(x, tuple) else min(max(x, 0.0), 1.0)


def op(f, a, b):
    if isinstance(a, tuple) and isinstance(b, tuple):
        if len(a) != len(b):
            raise ValueError("vector sizes differ: %d and %d" % (len(a), len(b)))
        return tuple(f(p, q) for p, q in zip(a, b))
    if isinstance(a, tuple):
        return tuple(f(p, b) for p in a)
    if isinstance(b, tuple):
        return tuple(f(a, q) for q in b)
    return f(a, b)


def pick(value, kind, o):
    """A node's output by name: a vector parameter's "" is its RGB (as Unreal's), "A" its alpha; R G B A of any vector."""
    if o == "":
        return value[:3] if kind == "Vector" else value
    if not isinstance(value, tuple):
        raise ValueError("output %s of a scalar" % o)
    return value["RGBA".index(o)]


def ev(n, ctx, memo):
    if id(n) in memo:
        return memo[id(n)]

    def pin(p):
        if p in n.ins:
            s, o = n.ins[p]
            return pick(ev(s, ctx, memo), s.kind, o)
        if p in n.consts:
            return n.consts[p]
        raise KeyError("%s: pin %s not fed" % (n.kind, p))
    k = n.kind
    if k == "Scalar":
        r = ctx["params"].get(n.param, n.default)
    elif k == "Vector":
        r = tuple(ctx["params"].get(n.param, n.default))
    elif k == "Input":
        r = ctx[n.param]
    elif k == "MaterialExpressionTextureCoordinate":
        r = (ctx["U"], ctx["V"])
    elif k == "MaterialExpressionVertexNormalWS":
        r = ctx["N"]
    elif k == "MaterialExpressionCameraVectorWS":
        r = ctx["E"]
    elif k == "MaterialExpressionComponentMask":
        s = pin("")
        picks = [c for c, key in enumerate("rgba") if n.props.get(key)]
        r = s[picks[0]] if len(picks) == 1 else tuple(s[c] for c in picks)
    elif k == "MaterialExpressionMultiply":
        r = op(lambda p, q: p * q, pin("A"), pin("B"))
    elif k == "MaterialExpressionAdd":
        r = op(lambda p, q: p + q, pin("A"), pin("B"))
    elif k == "MaterialExpressionSubtract":
        r = op(lambda p, q: p - q, pin("A"), pin("B"))
    elif k == "MaterialExpressionMax":
        r = op(max, pin("A"), pin("B"))
    elif k == "MaterialExpressionLinearInterpolate":
        a, b, t = pin("A"), pin("B"), pin("Alpha")
        if isinstance(t, tuple):
            raise ValueError("a lerp's alpha a vector")
        r = op(lambda p, q: p + (q - p) * t, a, b)
    elif k == "MaterialExpressionSaturate":
        r = sat(pin(""))
    elif k == "MaterialExpressionOneMinus":
        r = op(lambda p, q: p - q, 1.0, pin(""))
    elif k == "MaterialExpressionDotProduct":
        a, b = pin("A"), pin("B")
        if not isinstance(a, tuple) or not isinstance(b, tuple) or len(a) != len(b):
            raise ValueError("a dot of two sizes")
        r = sum(p * q for p, q in zip(a, b))
    else:
        raise ValueError("a node kind this check does not know: %s (teach it, do not skip it)" % k)
    memo[id(n)] = r
    return r


def main(argv):
    if len(argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    with open(argv[0]) as f:
        out = build(f.read())
    fails = []
    if sorted(out) != ["emissive", "metal", "rough", "spec"]:
        fails.append("the block feeds %s, not roughness, specular, metal and emissive" % sorted(out))
        print("air_metal_material: FAILED", fails)
        return 1

    def material(x):
        tune, ink, s, e, n, u, v, chips = x[0:7], x[7:9], tuple(x[9:12]), tuple(x[12:15]), tuple(x[15:18]), x[18], x[19], x[20]
        albedo, sky, below, hold, mirror = tuple(x[25:28]), tuple(x[28:31]), tuple(x[31:34]), x[34], x[35]
        params = {"Roughness": ink[0], "Specular": ink[1], "SheenGain": tune[0], "SheenFloor": tune[1], "SheenSpec": tune[2],
                  "SheenMetal": tune[3], "SheenMetalFrom": tune[4], "SheenGlare": tune[5], "SheenGraze": tune[6],
                  "SheenSun": (s[0], s[1], s[2], 0.0), "FillSky": sky + (0.0,), "FillBelow": below + (0.0,),
                  "FillSun": (s[0], s[1], s[2], hold), "FillMirror": mirror}
        ctx = dict(U=u, V=v, N=n, E=e, params=params, chipped=chips, tinted=albedo, given=(0.0, 0.0, 0.0))
        memo = {}
        return {k: pick(ev(src, ctx, memo), src.kind, o) for k, (src, o) in out.items()}

    worst, worst_fill, cases, plain, plain_bad, lit = 0.0, 0.0, 0, 0, 0, 0
    with open(argv[1]) as f:
        for line in f:
            x = [float(t) for t in line.split()]
            if len(x) != 39:
                fails.append("a grid line of %d numbers" % len(x))
                break
            got = material(x)
            worst = max(worst, abs(got["rough"] - x[22]), abs(got["spec"] - x[23]), abs(got["metal"] - x[24]))
            worst_fill = max([worst_fill] + [abs(a - b) for a, b in zip(got["emissive"], x[36:39])])
            lit += 1 if max(x[36:39]) > 0.0 else 0
            cases += 1
            if x[18] == 0.0 and x[19] == 0.0 and x[20] == 0.0:
                plain += 1
                plain_bad += 0 if (got["rough"], got["spec"], got["metal"]) == (x[7], x[8], 0.0) else 1
    ok = cases > 0 and worst <= 1e-9
    print("  %s M_AirPaint's nodes give AirSheen::Law and GuardOf's numbers (the worn chips too): %d cases, worst difference %.3g" % ("ok  " if ok else "FAIL", cases, worst))
    if not ok:
        fails.append("the material and the law differ")
    ok = cases > 0 and lit > cases // 2 and worst_fill <= 1e-9
    print("  %s its emissive gives AirSheen::FillLaw's (the sky's and the cloud's light, bare metal's mirror): %d cases lit, worst difference %.3g" % ("ok  " if ok else "FAIL", lit, worst_fill))
    if not ok:
        fails.append("the fill and its law differ")
    ok = plain > 0 and plain_bad == 0
    print("  %s nothing carried (U = V = 0) and no chips is the ink exactly in the nodes: %d of %d cases otherwise" % ("ok  " if ok else "FAIL", plain_bad, plain))
    if not ok:
        fails.append("U = V = 0 is not the ink")
    # (the defaults alone: no fill set by C++, the emissive is the given fill, nothing on an aircraft)
    ctx = dict(U=0.3, V=1.0, N=(0.0, 0.0, 1.0), E=(0.0, 0.6, 0.8), params={}, chipped=0.2, tinted=(0.5, 0.5, 0.5), given=(0.0, 0.0, 0.0))
    memo = {}
    emissive = pick(ev(out["emissive"][0], ctx, memo), out["emissive"][0].kind, out["emissive"][1])
    ok = emissive == (0.0, 0.0, 0.0)
    print("  %s with no fill set (FillSky, FillBelow and FillSun at their defaults) the emissive nothing: %s" % ("ok  " if ok else "FAIL", emissive))
    if not ok:
        fails.append("the defaults light the paint")
    print("air_metal_material: %s" % ("FAILED" if fails else "ok"))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
