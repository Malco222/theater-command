"""Test pictures of any aircraft: as she flies today, and painted (skin.py's pack), from the same place in the same light.

    python shot.py KIND today|0|1|2 VIEW OUT.png [--game unreal/TheaterCommand] [--hull FOLDER] [--dirt N] [--w 1600] [--h 900] [--spp 48] [--no-marks] [--quick] [--open]

`today` is the near shape of Content/Models/<Kind>.json with painted glass, in its paints; a number is that level of
<hull>/<Kind>.hull with its sheets. VIEW is one of V below. --dirt N wears her as the Nth of a squadron's dozen
(Battle/AirHullOwn.h, DirtOf), as the game does; the middle one unless told. Her country's marks are laid from the file's own `marks`, and
her airscrew's disc from its near shape: in the game both come from the game's code, not from the pack.
Needs the bpy module (Blender) beside what tools/b17-next/flight.py needs. --quick leaves
the sky behind her plain grey; --open leaves today's painted glass out, to see her men. A test picture: never the game's own.
"""
import sys, os, json, math
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "b17-next"))
import numpy as np
from shapely.geometry import Point, box
from shapely.ops import unary_union

# view: from where, in lengths of her: ahead, to starboard, up; at what, in the same; the lens; the sky's turn
V = {"hero": ((0.95, -1.05, 0.38), (0.02, -0.05, 0.02), 50, -30.0),
     "rear": ((-1.05, -0.85, 0.42), (-0.05, 0.0, 0.03), 50, 62.0),
     "top": ((0.15, -0.55, 1.35), (0.0, 0.0, 0.0), 50, -30.0),
     "under": ((0.5, -0.95, -0.75), (0.0, 0.0, 0.0), 50, 0.0),
     "nose": ((0.72, -0.50, 0.14), (0.17, -0.02, 0.0), 50, -30.0), "front": ((1.25, -0.16, 0.06), (0.0, 0.0, 0.0), 50, -30.0),
     "wide": ((1.25, -1.45, 0.52), (0.0, 0.0, 0.0), 50, -30.0),
     "side": ((0.05, -1.55, 0.06), (0.05, 0.0, 0.03), 50, 0.0)}
# the cockpit's own views, from her first man's head, in metres
CLOSE = {"cockpit": ((2.2, -3.6, 0.9), (-0.1, -0.1, -0.25), 50, -30.0),
     "flank": ((0.1, -4.7, 0.75), (-1.05, 0.0, -0.38), 50, -30.0),
     "face": ((0.75, -1.25, 0.12), (0.03, 0.0, -0.04), 70, -30.0),
     "goggles": ((0.42, -0.60, 0.10), (0.06, 0.0, 0.0), 85, -30.0),
     "elbow": ((1.0, -2.6, 0.30), (0.05, 0.0, -0.32), 50, -30.0),
     "elbow-low": ((0.4, -2.6, -0.35), (0.05, 0.0, -0.30), 50, 0.0)}
SQUADRON = 11                                          # (the middle one of AirHullOwn::DirtOf's dozen)


def mark(tag, r, px, ink="F2F0E8"):
    """a country's mark, r metres its radius: (picture, width, height) or None for one that is not drawn here"""
    import marks as K
    disc = lambda q: Point(0, 0).buffer(q, 96)
    if tag.startswith("USA"): return K.star_bar(r, px)
    if tag.startswith("GER"):
        a, b = r * 0.36, r * 0.60                      # the cross's arm and the white about it: an open cross, black within
        black = unary_union([box(-r, -a / 2, r, a / 2), box(-a / 2, -r, a / 2, r)])
        white = unary_union([box(-r, -b / 2, r, b / 2), box(-b / 2, -r, b / 2, r)])
        w = 2 * r + 0.02
        return K.draw([(white, K.WHITE), (black, K.BLACK)], w, w, px), w, w
    if tag.startswith("JAP"):
        w = 2 * r + 0.02
        return K.draw([(disc(r), (150, 28, 26))], w, w, px), w, w
    if tag.startswith("SOV"):
        import shapely.affinity as F
        from shapely.geometry import Polygon
        a = np.radians(90 + 36 * np.arange(10)); q = np.where(np.arange(10) % 2 == 0, r, r * 0.381966)
        w = 2.1 * r
        s = Polygon(np.stack([q * np.cos(a), q * np.sin(a)], 1))
        return K.draw([(s, K.WHITE), (F.scale(s, 0.86, 0.86, origin=(0, 0)), (150, 28, 26))], w, w, px), w, w
    if tag.startswith("UK") or tag.startswith("FRA"):
        w = 2 * r + 0.02; out, inn = ((22, 32, 58), (140, 30, 26)) if tag.startswith("UK") else ((140, 30, 26), (22, 32, 58))
        return K.draw([(disc(r), out), (disc(r * 0.66), K.WHITE), (disc(r * 0.34), inn)], w, w, px), w, w
    if tag == "#": return K.word("24", r, 0.15 * r, px, tuple(int(ink[i:i + 2], 16) for i in (0, 2, 4)))      # (r is a number's whole height: CampaignMiniatures.cpp, PaintedNumerals)
    return None


def main():
    import bpy, stage as G, flight as F, look as K
    from game import lin, srgb
    A = sys.argv; o = lambda k, d: type(d)(A[A.index(k) + 1]) if k in A else d
    kind, which, view, out = A[1:5]
    game = o("--game", os.path.join(HERE, "..", "..", "unreal", "TheaterCommand")); hull = o("--hull", f"{game}/Content/Models/Hull")
    models = o("--models", f"{game}/Content/Models")
    D = json.load(open(f"{models}/{kind}.json")); M = D["near"]; names = D["paint_names"]
    P, N = (np.array(M[k], float).reshape(-1, 3) for k in ("points", "facings")); T = np.array(M["triangles"]).reshape(-1, 3); pa = np.array(M["paints"])
    kinds = open(f"{game}/Source/TheaterCommand/Battle/AirHullKinds.h").read()
    floor, spec = (0.40, 0.20) if f'"{kind}", Metal' in kinds else (0.62, 0.12)
    worn = K.dirt(A if "--dirt" in A else A + ["--dirt", str(SQUADRON)], game)
    bpy.ops.wm.read_factory_settings(use_empty=True); G.materials()

    def decals(nt, colour):
        """her marks thrown on her from the file's own places, over the colour given"""
        if "--no-marks" in A: return colour
        nn, L = nt.nodes.new, nt.links.new; geo, sp, sn = nn("ShaderNodeNewGeometry"), nn("ShaderNodeSeparateXYZ"), nn("ShaderNodeSeparateXYZ")
        L(geo.outputs["Position"], sp.inputs[0]); L(geo.outputs["Normal"], sn.inputs[0])
        def mt(op, *x):
            n = nn("ShaderNodeMath"); n.operation = op
            for i, q in enumerate(x):
                if isinstance(q, (int, float)): n.inputs[i].default_value = q
                else: L(q, n.inputs[i])
            return n.outputs[0]
        for k in D["marks"]:
            got = mark(k["tag"], k["radius"], 240, D.get("number_ink", "F2F0E8"))
            if got is None: continue
            a, w, h = got; im = bpy.data.images.new("mark", a.shape[1], a.shape[0], alpha=True); im.pixels.foreach_set((a[::-1].astype(np.float32) / 255).ravel()); im.pack()
            x, y, z = k["at"]; wing = k.get("place") == "wing"
            for face in ((1 if k["facing"][2] > 0 else -1,) if wing else (1, -1)):
                t = nn("ShaderNodeTexImage"); t.image = im; t.extension = "CLIP"
                near = mt("LESS_THAN", mt("ABSOLUTE", mt("ADD", sp.outputs[1 if wing else 0], y if wing else -x)), w / 2 + 0.02)
                if wing:
                    u = mt("MULTIPLY_ADD", sp.outputs[1], 1 / w, .5 + y / w); v = mt("MULTIPLY_ADD", sp.outputs[0], 1 / h, .5 - x / h); on = mt("GREATER_THAN", mt("MULTIPLY", sn.outputs[2], face), .45)
                else:
                    u = mt("MULTIPLY_ADD", sp.outputs[0], face / w, .5 - face * x / w); v = mt("MULTIPLY_ADD", sp.outputs[2], 1 / h, .5 - z / h); on = mt("GREATER_THAN", mt("MULTIPLY", sn.outputs[1], -face), .45)
                    on = mt("MULTIPLY", on, mt("LESS_THAN", mt("ABSOLUTE", sp.outputs[1]), abs(y) + 0.25))     # (her body, not a wing's end behind it)
                q = nn("ShaderNodeCombineXYZ"); L(u, q.inputs[0]); L(v, q.inputs[1]); L(q.outputs[0], t.inputs[0])
                mx = nn("ShaderNodeMix"); mx.data_type = "RGBA"; L(mt("MULTIPLY", mt("MULTIPLY", t.outputs["Alpha"], on), near), mx.inputs[0]); L(colour, mx.inputs[6]); L(t.outputs["Color"], mx.inputs[7]); colour = mx.outputs[2]
        return colour

    def obj(name, P, N, T, C, mat, UV=None):
        me = bpy.data.meshes.new(name); P = P * [1, -1, 1]; T = T[:, [0, 2, 1]]
        me.vertices.add(len(P)); me.vertices.foreach_set("co", P.astype(np.float32).ravel()); me.loops.add(T.size); me.loops.foreach_set("vertex_index", T.astype(np.int32).ravel())
        me.polygons.add(len(T)); me.polygons.foreach_set("loop_start", np.arange(0, T.size, 3, dtype=np.int32)); me.polygons.foreach_set("use_smooth", np.ones(len(T), bool))
        l = me.uv_layers.new(name="UVMap")
        if UV is not None: l.data.foreach_set("uv", np.stack([UV[:, 0], 1 - UV[:, 1]], 1)[T.ravel()].astype(np.float32).ravel())
        a = me.color_attributes.new("Col", "BYTE_COLOR", "POINT"); a.data.foreach_set("color_srgb", np.c_[C, np.ones(len(C))].astype(np.float32).ravel())
        me.update(calc_edges=True); a = me.attributes.new("custom_normal", "FLOAT_VECTOR", "POINT"); a.data.foreach_set("vector", (N * [1, -1, 1]).astype(np.float32).ravel()); me.update()
        ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(mat); return ob

    named = np.array(names, object)[pa[T[:, 0]]]
    blur, blade = np.isin(named, ("blur", "blur_tip")), np.isin(named, ("blade", "blade_back", "blade_band", "blade_tip"))
    if which == "today":
        c = np.array([lin(h) for h in D["colours"]]); b = np.array(M["blend"])[:, None] / 100; s = np.array(M["soot"])[:, None] / 100 * .72
        c2 = c[names.index("upper2")] if "upper2" in names else c[0]; soot = c[names.index("soot")] if "soot" in names else c[0] * 0
        C = np.where((pa == names.index("upper"))[:, None], c[pa] * (1 - b) + c2 * b, c[pa]); C = (C * (1 - s) + soot * s) * np.array(M["shade"])[:, None]
        m = G.pbr("paint", (1, 1, 1), max(floor, .45)); nt = m.node_tree; pb = nt.nodes["Principled BSDF"]; pb.inputs["Specular IOR Level"].default_value = spec
        a = nt.nodes.new("ShaderNodeVertexColor"); a.layer_name = "Col"; nt.links.new(decals(nt, a.outputs[0]), pb.inputs["Base Color"])
        gone = blur | blade | (np.isin(named, ("glass", "glint")) if "--open" in A else False)
        obj("today", P, N, T[~gone], srgb(C), m); n = int((~blur).sum())
    else:
        m = G.pbr("skin", (1, 1, 1), .5); nt = m.node_tree; b = nt.nodes["Principled BSDF"]; nn, L = nt.nodes.new, nt.links.new
        def im(k, data):
            t = nn("ShaderNodeTexImage"); t.image = bpy.data.images.load(f"{hull}/{kind}_A_{k}.png", check_existing=True); t.image.colorspace_settings.name = "Non-Color" if data else "sRGB"; return t.outputs[0]
        def mt(op, *x):
            n = nn("ShaderNodeMath"); n.operation = op
            for i, q in enumerate(x):
                if isinstance(q, (int, float)): n.inputs[i].default_value = q
                else: L(q, n.inputs[i])
            return n.outputs[0]
        v = nn("ShaderNodeVertexColor"); v.layer_name = "Col"; x = nn("ShaderNodeMix"); x.data_type = "RGBA"; x.blend_type = "MULTIPLY"; x.inputs[0].default_value = 1
        L(decals(nt, im("Colour", False)), x.inputs[6]); L(v.outputs[0], x.inputs[7]); t = nn("ShaderNodeVectorMath"); t.operation = "SCALE"; L(x.outputs[2], t.inputs[0]); L(t.outputs[0], b.inputs["Base Color"])
        f = nn("ShaderNodeSeparateColor"); L(im("Finish", True), f.inputs[0])
        # (M_AirHull's "HullWorn", as tools/b17-next/look.py has it, without its sway)
        e = mt("MINIMUM", mt("MULTIPLY", mt("MULTIPLY_ADD", f.outputs[0], 255 / 32, -4.0), worn[0]), .35 if worn[0] > 0 else 4.0)
        L(mt("MULTIPLY", mt("POWER", mt("MULTIPLY_ADD", e, math.log(2) / 16, 1.0), 16.0), worn[3]), t.inputs["Scale"])
        c = mt("MULTIPLY_ADD", f.outputs[0], 255 / 32, -4.0); c.node.use_clamp = True; k = mt("MULTIPLY_ADD", worn[0], c, 1.0); k.node.use_clamp = True; L(mt("MULTIPLY", f.outputs[2], k), b.inputs["Metallic"])
        L(mt("MAXIMUM", f.outputs[1], floor), b.inputs["Roughness"])
        c = nn("ShaderNodeSeparateColor"); L(im("Normal", True), c.inputs[0]); d = nn("ShaderNodeCombineColor"); L(c.outputs[0], d.inputs[0]); L(mt("SUBTRACT", 1.0, c.outputs[1]), d.inputs[1]); L(c.outputs[2], d.inputs[2])
        q = nn("ShaderNodeNormalMap"); L(d.outputs[0], q.inputs["Color"]); L(q.outputs[0], b.inputs["Normal"]); b.inputs["Specular IOR Level"].default_value = spec
        n = 0
        for name, (pivot, lv) in K.read(f"{hull}/{kind}.hull").items():
            for k, x in enumerate(lv[int(which)]):
                if x is not None: obj(name + str(k), x["P"], x["N"], x["T"], x["C"][:, :3] / 255, bpy.data.materials["glass"] if k == 2 else m, x["UV"]); n += len(x["T"])
    if blur.any():
        m = bpy.data.materials.new("disc"); m.use_nodes = True; b = m.node_tree.nodes["Principled BSDF"]; b.inputs["Base Color"].default_value = (.02, .02, .02, 1); b.inputs["Alpha"].default_value = .14; b.inputs["Roughness"].default_value = .6
        obj("disc", P, N, T[blur], np.ones((len(P), 3)), m)
    if view in CLOSE:
        sys.path.insert(0, os.path.join(HERE, "..", "..", "unreal", "TheaterCommand", "Tools")); import planes_fine
        h = planes_fine.helmets_of(D); at = max(h, key=lambda q: q[1][0])[1]; unit = 1.0; (p, to, lens, turn) = CLOSE[view]
    else:
        body = np.isin(named, ("upper", "under", "upper2", "nose")); q = P[T[body]].reshape(-1, 3); at = (q.min(0) + q.max(0)) / 2; unit = float(np.ptp(q[:, 0])); (p, to, lens, turn) = V[view]
    v = dict(at=tuple(at + np.array(p) * unit), to=tuple(at + np.array(to) * unit), lens=lens, turn=turn)
    w, h, spp = o("--w", 1600), o("--h", 900), o("--spp", 48); os.makedirs(F.WORK, exist_ok=True)
    if "--quick" in A: F.K.look = lambda rays, *a: np.full((9, 16, 3), 0.35, np.float32)      # (what lights her is kept on disk)
    F.air(v, *((16, 9) if "--quick" in A else (w, h))); G.camera(v["at"], v["to"], lens); sc = G.cycles(w, h, spp, 6); sc.view_settings.look = "AgX - High Contrast"
    if "--threads" in A: sc.render.threads_mode = "FIXED"; sc.render.threads = o("--threads", 1)
    G.shoot(out); print(out, n, "triangles")


if __name__ == "__main__":
    main()
