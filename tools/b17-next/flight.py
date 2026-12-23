"""Takes pictures of her in the air, and of today's game model from the same place in the same light.

    python flight.py new|old VIEW OUT.png [--w 1600] [--h 900] [--spp 48] [--tex FOLDER]
"""
import sys, os, json, math, pickle, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import bpy
from mathutils import Matrix, Vector
import stage as G, sky as K, shape as S

SUN = (20.0, -100.0)          # height and bearing of the sun over the made-up clouds
WORK = "/home/user/look"
# view: camera, looked at, lens, roll, turn of the sky, height and bearing of the sun over HER
V = {"hero": dict(at=(27.0, -23.0, 6.2), to=(-0.6, -3.0, 0.6), lens=43, turn=-30.0),
     # the very place his Mac's picture of a bomb run was taken from (worked out from the picture: wing tips, nose, fin, turrets)
     "game": dict(at=(25.5, 96.4, -27.07), to=(1.72, 0, 1.37), lens=132.66, roll=0.86, turn=205.0, ev=-0.3),
     "low": dict(at=(24.0, -19.0, -2.6), to=(0.4, -3.1, 0.95), lens=39, turn=-35.0, ev=-0.15),
     "nose": dict(at=(13.4, -5.2, 1.3), to=(5.6, -0.4, .45), lens=48, turn=20.0),
     "tail": dict(at=(-22.5, -11.5, 5.4), to=(-5.0, 0.6, 1.0), lens=46, turn=62),
     # her fin alone, to see where its marks end
     "fin": dict(at=(-15.2, -10.4, 5.0), to=(-10.55, 0.1, 3.05), lens=70, turn=62),
     "waist": dict(at=(-3.0, -9.0, 1.7), to=(-4.6, 0, 0.25), lens=50, turn=0),
     "engine": dict(at=(10.4, -8.2, 1.7), to=(3.9, -4.3, -0.1), lens=50, turn=0),
     # five of them in a loose box, the nearest one filling the left of the picture
     "fleet": dict(at=(23.0, -27.0, 3.4), to=(-9.0, 4.0, 2.2), lens=40, turn=-38.0, more=[(-54.8, 25.3, 11.7, 2), (-56.7, 106.6, 10.4, -2), (-98.8, 114.2, 27.1, 3), (-122.5, 38.7, 9.1, 1), (-172.3, 145.9, 20.6, 2), (-100.5, 234.8, 32.2, 0), (-253.5, 120.6, 46.2, 1), (-251.3, 164.3, 4.5, -1)]),
     "under": dict(at=(8.0, -17.0, -10.5), to=(0.2, -0.4, 0.0), lens=46, turn=0)}


def image(name, I):
    h, w = I.shape[:2]
    im = bpy.data.images.new(name, w, h, float_buffer=True, alpha=False)
    im.colorspace_settings.name = "Linear Rec.709"
    q = np.ones((h, w, 4), np.float32); q[..., :3] = I[::-1]
    im.pixels.foreach_set(q.ravel()); im.update(); im.pack()
    return im


def more(obs, spots):
    """others of her box: the same machine standing elsewhere (x, y, z, bank)"""
    c = bpy.data.collections.new("her")
    for ob in [o for o in bpy.context.scene.collection.objects if o.type in ("MESH", "EMPTY")]: c.objects.link(ob)
    for x, y, z, b in spots:
        e = bpy.data.objects.new("mate", None); e.instance_type = "COLLECTION"; e.instance_collection = c
        e.location = (x, -y, z); e.rotation_euler = (math.radians(b), 0, 0); bpy.context.scene.collection.objects.link(e)


def air(v, w, h, strength=0.85, sun=6.2):
    """the round sky lights her; behind her stands the same sky drawn as sharp as the picture"""
    f = f"{WORK}/pano-{SUN[0]:.0f}.npy"
    if not os.path.exists(f): np.save(f, K.look(K.around(2048), *SUN))
    P = np.load(f)
    import hashlib
    key = f"{WORK}/back-" + hashlib.md5(repr((v["at"], v["to"], v["lens"], v.get("roll", 0), v["turn"], w, h, SUN, open(K.__file__).read())).encode()).hexdigest()[:12] + ".npy"
    if not os.path.exists(key): np.save(key, K.look(K.through(v["at"], v["to"], v["lens"], w, h, v.get("roll", 0), v["turn"]), *SUN).astype(np.float16))
    B = np.load(key).astype(np.float32)          # (kept: old and new are taken against the very same sky)
    wd = bpy.data.worlds.new("air"); wd.use_nodes = True; bpy.context.scene.world = wd
    nt = wd.node_tree; N = nt.nodes.new; L = nt.links.new
    out = nt.nodes["World Output"]; b1 = nt.nodes["Background"]; b2 = N("ShaderNodeBackground")
    env = N("ShaderNodeTexEnvironment"); env.image = image("pano", P); mp = N("ShaderNodeMapping"); tc = N("ShaderNodeTexCoord")
    # (Blender's round pictures run the other way about: its middle column is +x, and its y is minus ours)
    mp.inputs["Rotation"].default_value = (0, 0, math.radians(180 + v["turn"]))
    L(tc.outputs["Generated"], mp.inputs[0]); L(mp.outputs[0], env.inputs[0]); L(env.outputs[0], b1.inputs[0]); b1.inputs[1].default_value = strength
    bp = N("ShaderNodeTexImage"); bp.image = image("back", B); bp.extension = "EXTEND"; L(tc.outputs["Window"], bp.inputs[0]); L(bp.outputs[0], b2.inputs[0]); b2.inputs[1].default_value = 1.0
    lp = N("ShaderNodeLightPath"); mx = N("ShaderNodeMixShader"); L(lp.outputs["Is Camera Ray"], mx.inputs[0]); L(b1.outputs[0], mx.inputs[1]); L(b2.outputs[0], mx.inputs[2]); L(mx.outputs[0], out.inputs[0])
    wd.cycles.sampling_method = "MANUAL"; wd.cycles.sample_map_resolution = 1024
    l = bpy.data.lights.new("sun", "SUN"); l.energy = sun; l.angle = math.radians(0.55); l.color = K.WARM
    o = bpy.data.objects.new("sun", l); bpy.context.scene.collection.objects.link(o)
    d = K.sunward(SUN[0], SUN[1] + v["turn"])
    o.rotation_mode = "QUATERNION"; o.rotation_quaternion = Vector((d[0], -d[1], d[2])).to_track_quat("Z", "Y")


def spin(ob, hub, deg, start=0.0, shutter=0.5):
    """turn an airscrew about its shaft while the shutter is open"""
    at = Vector((hub[0], -hub[1], hub[2]))
    e = bpy.data.objects.new(ob.name + ".hub", None); bpy.context.scene.collection.objects.link(e)
    e.location = at; ob.parent = e; ob.matrix_parent_inverse = Matrix.Translation(at).inverted()
    ax = Vector((1, 0, 0))
    e.rotation_mode = "XYZ"
    for f in (0, 1, 2):
        e.rotation_euler = (math.radians(start + deg / shutter * (f - 1)), 0, 0); e.keyframe_insert("rotation_euler", frame=f)
    act = e.animation_data.action
    try: fcs = act.fcurves
    except AttributeError: fcs = act.layers[0].strips[0].channelbag(act.slots[0]).fcurves
    for fc in fcs:
        for k in fc.keyframe_points: k.interpolation = "LINEAR"
    ob.cycles.motion_steps = 5


def new(tex, turning=17):
    kit = pickle.load(open(f"{WORK}/kit.pkl", "rb"))
    obs = G.put(kit); G.materials()
    for n in ("skinA", "skinB"): G.skin(n, tex)
    pr = {}
    for p in kit.pieces:
        if p.part.startswith("prop"): pr.setdefault(p.part, []).append(p.P)
    for (m, part), ob in obs.items():
        if part in pr:
            P = np.concatenate(pr[part])
            y = P[:, 1].mean(); c = min(((abs(abs(y) - S.ENG[i].y), i) for i in S.ENG))[1]
            spin(ob, (0, math.copysign(S.ENG[c].y, y), S.ENG[c].z), turning, start=17 * int(part[-1]))
    return obs


def old(far=False):
    """today's model as the battle draws her: each point its paint, no textures, solid blue glass, see-through discs for airscrews"""
    sys.path.insert(0, "/home/user/tc")
    import plane_shade_look as Q
    D = json.load(open("/home/user/tc/B17Fine.json")); M = D["near"]
    P = np.array(M["points"], float).reshape(-1, 3); T = np.array(M["triangles"], np.int64).reshape(-1, 3)
    names = D.get("paint_names") or []
    pa = np.array(M["paints"], int)[T[:, 0]]
    parts = [p["name"] for p in D["parts"]]
    c = Q.colours(D, M, True)
    return D, M, P, T, pa, names, parts, c


def decals(m, colour):
    """the stars and numbers the battle lays on her, in the places the Mac's picture shows"""
    import marks as Mk
    nt = m.node_tree; N = nt.nodes.new; L = nt.links.new
    geo = N("ShaderNodeNewGeometry"); sp = N("ShaderNodeSeparateXYZ"); L(geo.outputs["Position"], sp.inputs[0]); sn = N("ShaderNodeSeparateXYZ"); L(geo.outputs["Normal"], sn.inputs[0])
    def maths(op, a, b=0.0, c=0.0):
        n = N("ShaderNodeMath"); n.operation = op
        for i, q in enumerate((a, b, c)):
            if isinstance(q, (int, float)): n.inputs[i].default_value = q
            else: L(q, n.inputs[i])
        return n.outputs[0]
    star = Mk.star_bar(0.52, 200); big = Mk.star_bar(0.98, 200); no = Mk.word("11", 0.55, 0.09, 200, Mk.WHITE)
    out = colour
    # axis looked along, which way she must face, middle (along, across), turned about, picture
    for ax, face, c, pic in ((1, 1, (-3.62, 0.05), star), (1, -1, (-3.62, 0.05), star), (1, 1, (-7.39, 0.12), no), (1, -1, (-7.39, 0.12), no), (2, 1, (0.6, 1 * 11.2), big), (2, -1, (0.6, -11.2), big)):
        a, w, h = pic
        im = bpy.data.images.new("decal", a.shape[1], a.shape[0], alpha=True); im.pixels.foreach_set((a[::-1].astype(np.float32) / 255).ravel()); im.pack()
        t = N("ShaderNodeTexImage"); t.image = im; t.extension = "CLIP"
        if ax == 1:          # on her side: Blender's y is minus ours, so facing starboard is facing -y there
            u = maths("MULTIPLY_ADD", sp.outputs[0], face / w, 0.5 - face * c[0] / w); v = maths("MULTIPLY_ADD", sp.outputs[2], 1 / h, 0.5 - c[1] / h)
            on = maths("GREATER_THAN", maths("MULTIPLY", sn.outputs[1], -face), 0.45)
        else:                # on a wing: her nose is the top of the star
            u = maths("MULTIPLY_ADD", sp.outputs[1], 1 / w, 0.5 - c[1] / w); v = maths("MULTIPLY_ADD", sp.outputs[0], 1 / h, 0.5 - c[0] / h)
            on = maths("GREATER_THAN", maths("MULTIPLY", sn.outputs[2], face), 0.45)
        cx = N("ShaderNodeCombineXYZ"); L(u, cx.inputs[0]); L(v, cx.inputs[1]); L(cx.outputs[0], t.inputs[0])
        mx = N("ShaderNodeMix"); mx.data_type = "RGBA"; L(maths("MULTIPLY", t.outputs["Alpha"], on), mx.inputs[0]); L(out, mx.inputs[6]); L(t.outputs["Color"], mx.inputs[7]); out = mx.outputs[2]
    L(out, nt.nodes["Principled BSDF"].inputs["Base Color"])


def old_scene():
    D, M, P, T, pa, names, parts, c = old()
    blur = [k for k, n in enumerate(names) if n in ("blur", "blur_tip")]
    pt = np.array(M["part"], int)
    def obj(name, T, c, mat):
        me = bpy.data.meshes.new(name)
        u, i = np.unique(T, return_inverse=True); q = P[u] * [1, -1, 1]; t = i.reshape(-1, 3)[:, [0, 2, 1]]
        me.from_pydata(q.tolist(), [], t.tolist()); me.update()
        a = me.color_attributes.new("Col", "FLOAT_COLOR", "POINT"); a.data.foreach_set("color", np.c_[c[u], np.ones(len(u))].astype(np.float32).ravel())
        me.polygons.foreach_set("use_smooth", np.ones(len(t), bool))
        n = np.array(M["facings"], float).reshape(-1, 3)[u] * [1, -1, 1]; n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
        a = me.attributes.new("custom_normal", "FLOAT_VECTOR", "POINT"); a.data.foreach_set("vector", n.astype(np.float32).ravel())
        ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(mat); return ob
    m = G.pbr("oldpaint", (1, 1, 1), 0.55); nt = m.node_tree; a = nt.nodes.new("ShaderNodeVertexColor"); a.layer_name = "Col"; nt.links.new(a.outputs[0], nt.nodes["Principled BSDF"].inputs["Base Color"])
    decals(m, a.outputs[0])
    b = G.pbr("olddisc", (.62, .64, .66), 0.5, Alpha=0.22)
    dead = np.isin(pa, blur); marks = np.isin(pa, [k for k, n in enumerate(names) if n in ("decal", "decal_rim", "torn", "patch")])
    prop = np.zeros(len(T), bool)
    if pt is not None:
        ids = [i for i, n in enumerate(parts) if n.startswith("prop.") and not n.endswith(".blur")]
        prop = np.isin(pt[T[:, 0]], ids) & np.isin(pa, [k for k, n in enumerate(names) if "blade" in n or "tip" in n])
    print("old model:", names, "| airscrew triangles", prop.sum(), "discs", dead.sum(), "| lists", [k for k in M])
    obj("old", T[~dead & ~prop & ~marks], c, m)
    if dead.any(): obj("discs", T[dead], c, b)


def main():
    A = sys.argv
    o = lambda k, d: type(d)(A[A.index(k) + 1]) if k in A else d
    which, view, out = A[1:4]
    w, h, spp = o("--w", 1600), o("--h", 900), o("--spp", 48)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    v = V[view]
    if which == "new": new(o("--tex", WORK + "/tex360"))
    else: old_scene()
    if v.get("more"): more(None, v["more"])
    air(v, w, h)
    G.camera(v["at"], v["to"], v["lens"], v.get("roll", 0))
    sc = G.cycles(w, h, spp, 7)
    sc.render.use_motion_blur = which == "new"; sc.render.motion_blur_shutter = 0.5; sc.frame_set(1)
    sc.view_settings.look = "AgX - High Contrast"; sc.view_settings.exposure = v.get("ev", 0.0)
    t = time.time(); G.shoot(out); print(out, round(time.time() - t, 1), "s")


if __name__ == "__main__": main()
