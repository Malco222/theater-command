"""Makes the light copy of her that turns in a web page, and today's game model beside it.

    python web.py new|old|sky OUT_FOLDER [--tex FOLDER]
"""
import sys, os, json, struct, pickle, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np

WORK = "/home/user/look"


def glb(path, meshes, materials, images=()):
    """meshes: (node name, material number, P, N, UV or None, colour or None, T, where its node stands). Her axes become glTF's: y up."""
    bin_, views, acc, ms, nodes = bytearray(), [], [], [], []
    def put(a, target, kind, comp, norm=False, mm=False):
        while len(bin_) % 4: bin_.append(0)
        views.append({"buffer": 0, "byteOffset": len(bin_), "byteLength": a.nbytes, "target": target}); bin_.extend(a.tobytes())
        q = {"bufferView": len(views) - 1, "componentType": comp, "count": len(a) if kind != "SCALAR" else a.size, "type": kind}
        if norm: q["normalized"] = True
        if mm: q["min"], q["max"] = a.min(0).tolist(), a.max(0).tolist()
        acc.append(q); return len(acc) - 1
    ax = lambda v: np.stack([v[:, 0], v[:, 2], v[:, 1]], 1)              # x ahead, z up, y starboard  ->  x ahead, y up, z starboard
    for name, mat, P, N, UV, C, T, at in meshes:
        at = np.asarray(at, float)
        A = {"POSITION": put(ax(P - at).astype(np.float32), 34962, "VEC3", 5126, mm=True)}
        n = ax(N); n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9); n[~np.isfinite(n).all(1)] = [0, 1, 0]
        A["NORMAL"] = put(n.astype(np.float32), 34962, "VEC3", 5126)
        if UV is not None: A["TEXCOORD_0"] = put(np.stack([UV[:, 0], 1 - UV[:, 1]], 1).astype(np.float32), 34962, "VEC2", 5126)
        if C is not None: A["COLOR_0"] = put(np.c_[(np.clip(C, 0, 1) * 65535).astype(np.uint16), np.full(len(C), 65535, np.uint16)], 34962, "VEC4", 5123, norm=True)
        i = put(T[:, [0, 2, 1]].astype(np.uint32).ravel(), 34963, "SCALAR", 5125)
        ms.append({"name": name, "primitives": [{"attributes": A, "indices": i, "material": mat}]})
        nodes.append({"name": name, "mesh": len(ms) - 1, "translation": ax(at[None])[0].tolist()})
    j = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": list(range(len(nodes)))}], "nodes": nodes, "meshes": ms, "materials": materials,
         "accessors": acc, "bufferViews": views, "buffers": [{"byteLength": len(bin_)}]}
    js = json.dumps(j).encode(); js += b" " * (-len(js) % 4); bin_ += b"\0" * (-len(bin_) % 4)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(bin_)) + struct.pack("<II", len(js), 0x4E4F534A) + js + struct.pack("<II", len(bin_), 0x004E4942) + bin_)
    print(path, round(os.path.getsize(path) / 1e6, 1), "MB", sum(len(m[6]) for m in meshes), "triangles", len(meshes), "pieces")


def lin(h):
    c = np.array([int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)])
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def new(out):
    import bpy, stage as G, shape as S
    bpy.ops.wm.read_factory_settings(use_empty=True)
    kit = pickle.load(open(f"{WORK}/kit.pkl", "rb"))
    obs = G.put(kit); G.materials()
    for n in ("skinA", "skinB"): G.pbr(n, "7a7a60", 0.5, 0)
    # how much open sky each point sees: the shading of every corner, laid down once
    sc = G.cycles(64, 64, 48, 2); sc.world = bpy.data.worlds.new("w"); sc.world.light_settings.distance = 1.6
    for (m, part), ob in obs.items():
        ob.hide_render = m.startswith("glass") or part.startswith("prop")
    ao = {}; keep = f"{WORK}/ao.pkl"          # (kept: it only depends on her shape)
    if os.path.exists(keep) and "--again" not in sys.argv: ao = pickle.load(open(keep, "rb"))
    for k, ob in ({} if ao else obs).items():
        n = len(ob.data.vertices); ao[k] = np.ones(n)
        if ob.hide_render: continue
        a = ob.data.color_attributes.new("ao", "FLOAT_COLOR", "POINT"); ob.data.color_attributes.active_color = a
        bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); bpy.context.view_layer.objects.active = ob
        bpy.ops.object.bake(type="AO", target="VERTEX_COLORS")
        q = np.empty(n * 4, np.float32); a = ob.data.color_attributes["ao"]; a.data.foreach_get("color", q); ao[k] = q.reshape(-1, 4)[:, 0]
        print(k, n, ao[k].mean().round(2), flush=True)
    pickle.dump(ao, open(keep, "wb"))
    mats, ix, ms = [], {}, []
    def material(m):
        if m in ix: return ix[m]
        if m in G.PLAIN: c, r, t = G.PLAIN[m]; c = lin(c)
        elif m == "crew": c, r, t = (1, 1, 1), 0.65, 0
        elif m.startswith("skin"): c, r, t = (1, 1, 1), 1, 1
        else: c, r, t = (0.02, 0.03, 0.03), 0.04, 0
        q = {"name": m, "doubleSided": m.startswith("glass"), "pbrMetallicRoughness": {"baseColorFactor": [*map(float, c), 1], "roughnessFactor": r, "metallicFactor": t}}
        if m.startswith("glass"): q["alphaMode"] = "BLEND"
        mats.append(q); ix[m] = len(mats) - 1; return ix[m]
    groups = {}
    for p in kit.pieces: groups.setdefault((p.mat, p.part if p.part.startswith("prop") else "all"), []).append(p)
    for (m, part), ps in groups.items():
        P = np.concatenate([p.P for p in ps]); N = np.concatenate([p.N for p in ps]); o = np.cumsum([0] + [len(p.P) for p in ps[:-1]])
        T = np.concatenate([p.T + k for p, k in zip(ps, o)])
        uv = np.concatenate([p.uv for p in ps]) if m.startswith("skin") else None
        a = np.clip(ao[(m, part)], 0, 1)[:, None] ** (1.0 if m.startswith("skin") else 1.15)
        C = np.concatenate([np.broadcast_to(np.asarray(p.col if p.col is not None else (1, 1, 1), float), (len(p.P), 3)) for p in ps]) * a
        at = (0, 0, 0)
        if part.startswith("prop"):
            y = P[:, 1].mean(); e = min(S.ENG.values(), key=lambda e: abs(e.y - abs(y))); at = (0, math.copysign(e.y, y), e.z)
        ms.append((f"{part}|{m}".replace(".", "").replace("|", "_"), material(m), P, N, uv, C, T, at))
    glb(f"{out}/new-full.glb", ms, mats)


def old(out):
    sys.path.insert(0, "/home/user/tc")
    import flight as F, marks as K
    D, M, P, T, pa, names, parts, c = F.old()
    N = np.array(M["facings"], float).reshape(-1, 3)
    pt = np.array(M["part"], int)[T[:, 0]]
    is_ = lambda *n: np.isin(pa, [k for k, q in enumerate(names) if q in n])
    disc = is_("blur", "blur_tip"); drop = is_("decal", "decal_rim", "torn", "patch")
    prop = np.isin(pt, [i for i, n in enumerate(parts) if n.startswith("prop.")])
    mats = [{"name": "paint", "pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 1], "roughnessFactor": 0.5, "metallicFactor": 0}},
            {"name": "disc", "alphaMode": "BLEND", "doubleSided": True, "pbrMetallicRoughness": {"baseColorFactor": [.62, .64, .66, .2], "roughnessFactor": .5, "metallicFactor": 0}}]
    ms = []
    def add(name, mat, sel, uv=None, col=True, lift=0.0):
        u, i = np.unique(T[sel], return_inverse=True)
        ms.append((name, mat, P[u] + N[u] * lift, N[u], uv[u] if uv is not None else None, c[u] if col else None, i.reshape(-1, 3), (0, 0, 0)))
    blade = prop & is_("blade", "blade_tip")
    add("body", 0, ~disc & ~drop & ~blade); add("blades", 0, blade); add("discs", 1, disc, col=False)
    for tag, pic, ax, face, c0 in (("star", (.52,), 1, 1, (-3.74, .03)), ("star", (.52,), 1, -1, (-3.74, .03)), ("11", (), 1, 1, (-7.39, .12)), ("11", (), 1, -1, (-7.39, .12)), ("star", (.98,), 2, -1, (.6, 11.2)), ("star", (.98,), 2, 1, (.6, -11.2))):
        a, w, h = K.star_bar(pic[0], 200) if tag == "star" else K.word("11", .55, .09, 200, K.WHITE)
        U = np.stack([(P[:, 0] - c0[0]) * face / w + .5, (P[:, 2] - c0[1]) / h + .5], 1) if ax == 1 else np.stack([(P[:, 1] - c0[1]) / w + .5, (P[:, 0] - c0[0]) / h + .5], 1)
        t = U[T]; ok = (t.max(1) > 0).all(1) & (t.min(1) < 1).all(1) & (N[T].mean(1)[:, ax] * face > .4) & ~disc & ~prop & ~drop
        if ax == 1: ok &= np.abs(P[T].mean(1)[:, 1]) < 1.6
        if tag not in [m["name"] for m in mats]:
            mats.append({"name": tag, "alphaMode": "BLEND", "pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 1], "roughnessFactor": .5, "metallicFactor": 0}})
            from PIL import Image
            q = a.copy(); q[[0, -1]] = 0; q[:, [0, -1]] = 0; Image.fromarray(q).save(f"{out}/{tag}.png")
        add("mark_" + tag, [m["name"] for m in mats].index(tag), ok, U, False, 0.004)
    glb(f"{out}/old-full.glb", ms, mats)


def sky(out, W=4096):
    import bpy, sky as K, flight as F, stage as G
    f = f"{WORK}/pano-{F.SUN[0]:.0f}.npy"; P = np.load(f).astype(np.float32)
    s = np.roll(P.reshape(256, 4, 512, 4, 3).mean((1, 3)), 256, 1)[::-1]; s.astype(np.float16).tofile(f"{out}/light.bin")            # 512 x 256, lowest row first, the middle column looks along her nose
    h = f"{WORK}/pano-{F.SUN[0]:.0f}-{W}.npy"
    if not os.path.exists(h): np.save(h, K.look(K.around(W), *F.SUN).astype(np.float16))
    B = np.load(h).astype(np.float32)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = G.cycles(64, 64, 1, 1); sc.view_settings.look = "AgX - High Contrast"; sc.render.image_settings.file_format = "JPEG"; sc.render.image_settings.quality = 88
    F.image("s", np.roll(B, W // 2, 1)).save_render(f"{out}/sky.jpg", scene=sc)
    print("sky", os.path.getsize(f"{out}/sky.jpg") / 1e6)


if __name__ == "__main__":
    os.makedirs(sys.argv[2], exist_ok=True)
    {"new": new, "old": old, "sky": sky}[sys.argv[1]](sys.argv[2])
