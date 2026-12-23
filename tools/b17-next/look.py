"""Pictures of the game's own copy of her, straight from the files the game reads: the pack, its sheets and the far shape.

    python look.py LEVEL|far|near VIEW OUT.png GAME [--ink air_hull_test] [--scheme N] [--art N] [--w 1600] [--h 900] [--spp 48] [--plain] [--threads N]
                   [--own GROUP,NTH] [--finish FLOOR,SPEC,TONE,MARKS,THROUGH] [--dirt N]

Everything the game lays on top (stars, numbers, nose art, the turning discs) is the game's and is not in the pack. For a
picture for people they are laid here: with --ink the stars, and a group's colours (--scheme), by the game's own code
(Tools/air_show/air_hull_test.cpp, built; its --lay) with M_AirHullInk's law; else as pictures thrown on her from the
file's own marks, as her number is; --art the nose art of that number on her panel (Content/Data/NoseArt/panels-new.json);
the discs of her near shape. --own lays what the nth bomber of a group wears of her own as well (Battle/AirHullOwn.h, with
--ink). --finish is the game's -TheaterAirHullLook, --dirt how worn the Nth of the game's dozen is (AirHullOwn::DirtOf). --plain leaves all of it out.
"""
import sys, os, re, json, struct, math, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np


FINISH = "0.62,0.12,1.0,0.68,1.0"      # (AirHull::FLook: no smoother than, thrown straight back, her tone, her marks' tone, the dirt through them)


def dirt(A, game):
    """(worn, lean, phase, tone, tint, marks, through) of the one asked for, out of the game's own table; as painted if none is"""
    if "--dirt" not in A: return 0, 0, 0, 1, (1, 1, 1), None, None
    t = open(f"{game}/Source/TheaterCommand/Battle/AirHullOwn.h").read(); t = t[t.index("constexpr Dirt DirtOf"):]; t = t[:t.index("} };") + 1]
    v = [[float(q) for q in re.findall(r"-?\d+\.\d+(?=f)", l)] for l in t.split("\n")[1:]]; w = v[int(A[A.index("--dirt") + 1]) % len(v)]
    return w[0], w[1], w[2], w[3], w[4:7], w[7], w[8]


def read(path):
    """{group: (pivot, [level: [A, B, glass]])} with each a dict of corners and corner numbers"""
    d = open(path, "rb").read(); assert zlib.crc32(d[:-4]) == struct.unpack("<I", d[-4:])[0], "the pack is damaged"
    m, ng, nl, ns = struct.unpack_from("<8s3I", d, 0); assert m == b"TCHULL02"; o = 44; G = []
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


def over(A, o, which, game, hull, D, obj, mats, G, bpy):
    """what the game lays over her close to: her stars and colours, her nose art, her airscrews' discs"""
    from PIL import Image
    fin = [float(q) for q in o("--finish", FINISH).split(",")]; w = dirt(A, game); fin[3:] = [w[5] or fin[3], w[6] or fin[4]]
    if "--ink" in A:
        import subprocess, tempfile
        f = os.path.join(tempfile.mkdtemp(), "ink.bin"); subprocess.run([o("--ink", ""), "--lay", f"{game}/Content", which, o("--scheme", "-1"), f, *(o("--own", "").split(",") if "--own" in A else ())], check=True); d = open(f, "rb").read(); at = 0
        for s in "AB":
            nv, ni = struct.unpack_from("<2I", d, at); at += 8; R = np.frombuffer(d, "<f4", nv * 15, at).reshape(nv, 15); at += R.nbytes; T = np.frombuffer(d, "<u4", ni, at).reshape(-1, 3); at += T.nbytes
            if not ni: continue
            # (M_AirHullInk: the sheet's light here over its light about here, 0.7 of it, 1.35 at most)
            m = mats[s].copy(); m.name = "ink" + s; nt = m.node_tree; N, L = nt.nodes.new, nt.links.new; b = nt.nodes["Principled BSDF"]
            q = Image.open(f"{hull}/B17New_{s}_Colour.png").convert("RGB"); w = q.width; q = q.resize((w // 32, w // 32), Image.BOX); a = np.asarray(q)[::-1] / 255.0; r = bpy.data.images.new("about" + s, *q.size); r.pixels.foreach_set(np.dstack([a, np.ones(a.shape[:2])]).astype(np.float32).ravel()); r.pack()
            def lit(image):
                t = N("ShaderNodeTexImage"); t.image = image; v = N("ShaderNodeVectorMath"); v.operation = "DOT_PRODUCT"; v.inputs[1].default_value = (.3, .59, .11); L(t.outputs[0], v.inputs[0]); return v.outputs["Value"]
            def mt(op, *x):
                n = N("ShaderNodeMath"); n.operation = op
                for i, v in enumerate(x):
                    if isinstance(v, (int, float)): n.inputs[i].default_value = v
                    else: L(v, n.inputs[i])
                return n.outputs[0]
            k = mt("MINIMUM", mt("MULTIPLY_ADD", mt("DIVIDE", lit(bpy.data.images.load(f"{hull}/B17New_{s}_Colour.png", check_existing=True)), mt("MAXIMUM", lit(r), .004)), fin[4], 1 - fin[4]), 1.35); k = mt("MULTIPLY", k, fin[3])
            v = N("ShaderNodeVertexColor"); v.layer_name = "Col"; x = N("ShaderNodeVectorMath"); x.operation = "SCALE"; L(v.outputs[0], x.inputs[0]); L(k, x.inputs["Scale"]); L(x.outputs[0], b.inputs["Base Color"])
            obj("ink" + s, R[:, :3], R[:, 3:6], T, R[:, 12:15] / 255, m, R[:, 10:12])
    if "--art" in A:
        n = o("--art", 1); q = json.load(open(f"{game}/Content/Data/NoseArt/panels-new.json"))["models"]["Hull/B17New"]; c, r = q["cols"], q["rows"]
        m = G.pbr("art", (1, 1, 1), .6); nt = m.node_tree; t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(f"{game}/Content/Data/NoseArt/art-{n:03d}.png"); b = nt.nodes["Principled BSDF"]; nt.links.new(t.outputs[0], b.inputs["Base Color"]); nt.links.new(t.outputs[1], b.inputs["Alpha"]); b.inputs["Specular IOR Level"].default_value = .15
        R = np.array(q["port"]["points"]); i = (np.arange(r - 1)[:, None] * c + np.arange(c - 1)).ravel(); T = np.concatenate([np.stack([i, i + 1, i + c + 1], 1), np.stack([i, i + c + 1, i + c], 1)])
        P = R[:, :3]; F = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); T = np.where(((F * R[T[:, 0], 3:6]).sum(1) < 0)[:, None], T[:, [0, 2, 1]], T); obj("art", P, R[:, 3:6], T, np.ones((len(P), 3)), m, R[:, 6:8])
    M = D["near"]; T = np.array(M["triangles"]).reshape(-1, 3); T = T[np.isin(np.array(M["paints"])[T[:, 0]], (20, 21))]
    if len(T):
        m = bpy.data.materials.new("disc"); m.use_nodes = True; nt = m.node_tree; b = nt.nodes["Principled BSDF"]; b.inputs["Base Color"].default_value = (.02, .02, .02, 1); b.inputs["Alpha"].default_value = .16; b.inputs["Roughness"].default_value = .6
        P, F = (np.array(M[k], float).reshape(-1, 3) for k in ("points", "facings")); obj("discs", P, F, T, np.ones((len(P), 3)), m)


def main():
    import bpy, stage as G, flight as F, marks as K
    A = sys.argv; o = lambda k, d: type(d)(A[A.index(k) + 1]) if k in A else d
    finish = [float(q) for q in o("--finish", FINISH).split(",")]; worn = dirt(A, A[4])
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
            if k["tag"] != "#" and "--ink" in A and which not in ("far", "near"): continue
            if k["tag"] == "#": pic = K.word("11", .55, .09, 200, K.WHITE)
            elif k["tag"] == "USA-GROUP": pic = np.full((8, 8, 4), 255, np.uint8) * np.uint8(1), 2 * k["radius"], 2 * k["radius"]; pic[0][..., :3] = (206, 204, 192)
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
        blur = np.isin(pa[T[:, 0]], (20, 21)); m = G.pbr("paint", (1, 1, 1), .9); m.node_tree.nodes["Principled BSDF"].inputs["Specular IOR Level"].default_value = .15; a = m.node_tree.nodes.new("ShaderNodeVertexColor"); a.layer_name = "Col"
        m.node_tree.links.new(decals(m, a.outputs[0]), m.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
        obj(which, P, N, T[~blur], srgb(C), m); n = (~blur).sum()
    else:
        mats = {}
        for s in "AB":
            m = G.pbr("hull" + s, (1, 1, 1), .5); nt = m.node_tree; b = nt.nodes["Principled BSDF"]; N, L = nt.nodes.new, nt.links.new
            def im(k, data):
                t = N("ShaderNodeTexImage"); t.image = bpy.data.images.load(f"{hull}/B17New_{s}_{k}.png", check_existing=True); t.image.colorspace_settings.name = "Non-Color" if data else "sRGB"; return t.outputs[0]
            v = N("ShaderNodeVertexColor"); v.layer_name = "Col"; x = N("ShaderNodeMix"); x.data_type = "RGBA"; x.blend_type = "MULTIPLY"; x.inputs[0].default_value = 1; L(decals(m, im("Colour", False)) if True else 0, x.inputs[6]); L(v.outputs[0], x.inputs[7]); t = N("ShaderNodeVectorMath"); t.operation = "SCALE"; L(x.outputs[2], t.inputs[0]); u = N("ShaderNodeVectorMath"); u.operation = "MULTIPLY"; u.inputs[1].default_value = worn[4]; L(t.outputs[0], u.inputs[0]); L(u.outputs[0], b.inputs["Base Color"])
            f = N("ShaderNodeSeparateColor"); L(im("Finish", True), f.inputs[0])
            # (M_AirHull's "HullWorn": the sheet's red in doublings of light, more or less of it, swayed across her)
            def mt(op, *x):
                n = N("ShaderNodeMath"); n.operation = op
                for i, q in enumerate(x):
                    if isinstance(q, (int, float)): n.inputs[i].default_value = q
                    else: L(q, n.inputs[i])
                return n.outputs[0]
            tc = N("ShaderNodeTexCoord"); at = N("ShaderNodeSeparateXYZ"); L(tc.outputs["Object"], at.inputs[0]); place = mt("ADD", mt("MULTIPLY_ADD", at.outputs[0], .55 / 48, .5), mt("MULTIPLY", at.outputs[1], -1 / 48))
            d = mt("MULTIPLY_ADD", mt("SINE", mt("MULTIPLY_ADD", place, 2 * math.pi * 5.3, 2 * math.pi * worn[2])), worn[1], worn[0]); e = mt("MINIMUM", mt("MULTIPLY", mt("MULTIPLY_ADD", f.outputs[0], 255 / 32, -4.0), d), .35 if worn[0] > 0 else 4.0)
            L(mt("MULTIPLY", mt("POWER", mt("MULTIPLY_ADD", e, math.log(2) / 16, 1.0), 16.0), finish[2] * worn[3]), t.inputs["Scale"]); c = mt("MULTIPLY_ADD", f.outputs[0], 255 / 32, -4.0); c.node.use_clamp = True; k = mt("MULTIPLY_ADD", d, c, 1.0); k.node.use_clamp = True; L(mt("MULTIPLY", f.outputs[2], k), b.inputs["Metallic"])
            r = N("ShaderNodeMath"); r.operation = "MAXIMUM"; r.inputs[1].default_value = finish[0]; L(f.outputs[1], r.inputs[0]); L(r.outputs[0], b.inputs["Roughness"])      # (M_AirHull's SheenFloor and SheenSpec)
            c = N("ShaderNodeSeparateColor"); L(im("Normal", True), c.inputs[0]); i = N("ShaderNodeMath"); i.operation = "SUBTRACT"; i.inputs[0].default_value = 1; L(c.outputs[1], i.inputs[1]); d = N("ShaderNodeCombineColor"); L(c.outputs[0], d.inputs[0]); L(i.outputs[0], d.inputs[1]); L(c.outputs[2], d.inputs[2])
            q = N("ShaderNodeNormalMap"); L(d.outputs[0], q.inputs["Color"]); L(q.outputs[0], b.inputs["Normal"]); b.inputs["Specular IOR Level"].default_value = finish[1]; mats[s] = m
        for name, (pivot, lv) in read(f"{hull}/B17New.hull").items():
            for k, x in enumerate(lv[int(which)]):
                if x is not None: obj(name + "AB-"[k], x["P"], x["N"], x["T"], x["C"][:, :3] / 255, (mats["A"], mats["B"], bpy.data.materials["glass"])[k], x["UV"]); n += len(x["T"])
        if "--plain" not in A: over(A, o, which, game, hull, D, obj, mats, G, bpy)
    w, h, spp = o("--w", 1600), o("--h", 900), o("--spp", 48); v = F.V[view]
    F.air(v, w, h); G.camera(v["at"], v["to"], v["lens"], v.get("roll", 0)); sc = G.cycles(w, h, spp, 6); sc.view_settings.look = "AgX - High Contrast"; sc.view_settings.exposure = v.get("ev", 0.0)
    if "--threads" in A: sc.render.threads_mode = "FIXED"; sc.render.threads = o("--threads", 1)
    G.shoot(out); print(out, n, "triangles")


if __name__ == "__main__": main()
