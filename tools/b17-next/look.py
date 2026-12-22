"""Pictures of the game's own copy of her, straight from the files the game reads: the pack, its sheets and the far shape.

    python look.py LEVEL|far|near VIEW OUT.png GAME [--w 1600] [--h 900] [--spp 48] [--plain]

Everything the game lays on top (stars, numbers, nose art, the turning discs) is the game's and is not in the pack; the
stars are laid here from the file's own marks so that a picture for people shows them (--plain leaves them out).
"""
import sys, os, json, struct, math, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np


def read(path):
    """{group: (pivot, [level: [A, B, glass]])} with each a dict of corners and corner numbers"""
    d = open(path, "rb").read(); assert zlib.crc32(d[:-4]) == struct.unpack("<I", d[-4:])[0], "the pack is damaged"
    m, ng, nl, ns = struct.unpack_from("<8s3I", d, 0); assert m == b"TCHULL01"; o = 20; G = []
    for _ in range(ng):
        q = struct.unpack_from("<24s9f", d, o); o += 60; c = [[struct.unpack_from("<2I", d, o + 8 * (k * ns + s)) for s in range(ns)] for k in range(nl)]; o += 8 * nl * ns
        G.append((q[0].rstrip(b"\0").decode(), q[1:4], c))
    out = {}
    def take(t, n, w):
        nonlocal o
        a = np.frombuffer(d, t, n * w, o).reshape(n, w); o += a.nbytes; return a
    for name, pivot, c in G:
        L = []
        for k in range(nl):
            L.append([None if not nv else dict(P=take("<f4", nv, 3), N=take("<i2", nv, 4)[:, :3] / 32767, X=take("<i2", nv, 4) / 32767, UV=take("<f4", nv, 2), C=take("u1", nv, 4), T=take("<u4", ni // 3, 3)) for nv, ni in c[k]])
        out[name] = (pivot, L)
    assert o == len(d) - 4
    return out


def main():
    import bpy, stage as G, flight as F, marks as K
    A = sys.argv; o = lambda k, d: type(d)(A[A.index(k) + 1]) if k in A else d
    which, view, out, game = A[1:5]; hull = f"{game}/Content/Models/Hull"
    bpy.ops.wm.read_factory_settings(use_empty=True)
    G.materials(); D = json.load(open(f"{hull}/B17New.json"))
    def decals(m, colour):
        if "--plain" in A: return colour
        nt = m.node_tree; N, L = nt.nodes.new, nt.links.new; geo, sp, sn = N("ShaderNodeNewGeometry"), N("ShaderNodeSeparateXYZ"), N("ShaderNodeSeparateXYZ")
        L(geo.outputs["Position"], sp.inputs[0]); L(geo.outputs["True Normal"], sn.inputs[0])
        def mt(op, a, b=0.0, c=0.0):
            n = N("ShaderNodeMath"); n.operation = op
            for i, q in enumerate((a, b, c)):
                if isinstance(q, (int, float)): n.inputs[i].default_value = q
                else: L(q, n.inputs[i])
            return n.outputs[0]
        for k in D["marks"]:
            if k["tag"] == "#": pic = K.word("11", .55, .09, 200, K.WHITE)
            else: pic = K.star_bar(k["radius"], 260)
            a, w, h = pic; im = bpy.data.images.new("decal", a.shape[1], a.shape[0], alpha=True); im.pixels.foreach_set((a[::-1].astype(np.float32) / 255).ravel()); im.pack()
            x, y, z = k["at"]
            for face in ((1, -1) if k["place"] != "wing" else (1 if k["facing"][2] > 0 else -1,)):
                t = N("ShaderNodeTexImage"); t.image = im; t.extension = "CLIP"
                if k["place"] != "wing":
                    u = mt("MULTIPLY_ADD", sp.outputs[0], face / w, .5 - face * x / w); v = mt("MULTIPLY_ADD", sp.outputs[2], 1 / h, .5 - z / h); on = mt("GREATER_THAN", mt("MULTIPLY", sn.outputs[1], -face), .45)
                else:
                    u = mt("MULTIPLY_ADD", sp.outputs[1], 1 / w, .5 + y / w); v = mt("MULTIPLY_ADD", sp.outputs[0], 1 / h, .5 - x / h); on = mt("GREATER_THAN", mt("MULTIPLY", sn.outputs[2], face), .45)
                q = N("ShaderNodeCombineXYZ"); L(u, q.inputs[0]); L(v, q.inputs[1]); L(q.outputs[0], t.inputs[0])
                mx = N("ShaderNodeMix"); mx.data_type = "RGBA"; L(mt("MULTIPLY", t.outputs["Alpha"], on), mx.inputs[0]); L(colour, mx.inputs[6]); L(t.outputs["Color"], mx.inputs[7]); colour = mx.outputs[2]
        return colour
    def obj(name, P, N, T, C, mat, UV=None):
        me = bpy.data.meshes.new(name); P = P * [1, -1, 1]; T = T[:, [0, 2, 1]]
        me.vertices.add(len(P)); me.vertices.foreach_set("co", P.astype(np.float32).ravel()); me.loops.add(T.size); me.loops.foreach_set("vertex_index", T.astype(np.int32).ravel())
        me.polygons.add(len(T)); me.polygons.foreach_set("loop_start", np.arange(0, T.size, 3, dtype=np.int32)); me.polygons.foreach_set("use_smooth", np.ones(len(T), bool))
        l = me.uv_layers.new(name="UVMap")
        if UV is not None: l.data.foreach_set("uv", np.stack([UV[:, 0], 1 - UV[:, 1]], 1)[T.ravel()].astype(np.float32).ravel())
        a = me.color_attributes.new("Col", "BYTE_COLOR", "POINT"); a.data.foreach_set("color_srgb", np.c_[C, np.ones(len(C))].astype(np.float32).ravel())
        me.update(calc_edges=True); n = N * [1, -1, 1]; a = me.attributes.new("custom_normal", "FLOAT_VECTOR", "POINT"); a.data.foreach_set("vector", n.astype(np.float32).ravel()); me.update()
        ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(mat); return ob
    n = 0
    if which in ("far", "near"):
        M = D[which]; P, N = (np.array(M[k], float).reshape(-1, 3) for k in ("points", "facings")); T = np.array(M["triangles"]).reshape(-1, 3); pa = np.array(M["paints"])
        from game import lin, srgb
        c = np.array([lin(h) for h in D["colours"]]); C = c[pa]; b = np.array(M["blend"])[:, None] / 100; C = np.where((pa == 0)[:, None], C * (1 - b) + c[1] * b, C); s = np.array(M["soot"])[:, None] / 100 * .72; C = (C * (1 - s) + c[11] * s) * np.array(M["shade"])[:, None]
        blur = np.isin(pa[T[:, 0]], (20, 21)); m = G.pbr("paint", (1, 1, 1), .5); a = m.node_tree.nodes.new("ShaderNodeVertexColor"); a.layer_name = "Col"
        m.node_tree.links.new(decals(m, a.outputs[0]), m.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
        obj(which, P, N, T[~blur], srgb(C), m); n = (~blur).sum()
    else:
        mats = {}
        for s in "AB":
            m = G.pbr("hull" + s, (1, 1, 1), .5); nt = m.node_tree; b = nt.nodes["Principled BSDF"]; N, L = nt.nodes.new, nt.links.new
            def im(k, data):
                t = N("ShaderNodeTexImage"); t.image = bpy.data.images.load(f"{hull}/B17New_{s}_{k}.png", check_existing=True); t.image.colorspace_settings.name = "Non-Color" if data else "sRGB"; return t.outputs[0]
            v = N("ShaderNodeVertexColor"); v.layer_name = "Col"; x = N("ShaderNodeMix"); x.data_type = "RGBA"; x.blend_type = "MULTIPLY"; x.inputs[0].default_value = 1; L(decals(m, im("Colour", False)) if True else 0, x.inputs[6]); L(v.outputs[0], x.inputs[7]); L(x.outputs[2], b.inputs["Base Color"])
            f = N("ShaderNodeSeparateColor"); L(im("Finish", True), f.inputs[0]); L(f.outputs[1], b.inputs["Roughness"]); L(f.outputs[2], b.inputs["Metallic"])
            c = N("ShaderNodeSeparateColor"); L(im("Normal", True), c.inputs[0]); i = N("ShaderNodeMath"); i.operation = "SUBTRACT"; i.inputs[0].default_value = 1; L(c.outputs[1], i.inputs[1]); d = N("ShaderNodeCombineColor"); L(c.outputs[0], d.inputs[0]); L(i.outputs[0], d.inputs[1]); L(c.outputs[2], d.inputs[2])
            q = N("ShaderNodeNormalMap"); L(d.outputs[0], q.inputs["Color"]); L(q.outputs[0], b.inputs["Normal"]); b.inputs["Specular IOR Level"].default_value = .45; mats[s] = m
        for name, (pivot, lv) in read(f"{hull}/B17New.hull").items():
            for k, x in enumerate(lv[int(which)]):
                if x is not None: obj(name + "AB-"[k], x["P"], x["N"], x["T"], x["C"][:, :3] / 255, (mats["A"], mats["B"], bpy.data.materials["glass"])[k], x["UV"]); n += len(x["T"])
    w, h, spp = o("--w", 1600), o("--h", 900), o("--spp", 48); v = F.V[view]
    F.air(v, w, h); G.camera(v["at"], v["to"], v["lens"], v.get("roll", 0)); sc = G.cycles(w, h, spp, 6); sc.view_settings.look = "AgX - High Contrast"; sc.view_settings.exposure = v.get("ev", 0.0)
    G.shoot(out); print(out, n, "triangles")


if __name__ == "__main__": main()
