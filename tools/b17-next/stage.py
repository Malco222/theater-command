"""Puts the pieces into Blender and takes pictures."""
import math
import numpy as np
import bpy
from mathutils import Vector


def put(kit, names=None, merge=True, tag="b17", sheets=True):
    """One Blender object a material (and moving part when merge is off)."""
    groups = {}
    for p in kit.pieces:
        if names and p.name not in names:
            continue
        groups.setdefault((p.mat, p.part if not merge or p.part.startswith("prop") else "all"), []).append(p)
    obs = {}
    for (mat, part), ps in groups.items():
        P = np.concatenate([p.P for p in ps]); N = np.concatenate([p.N for p in ps])
        o = np.cumsum([0] + [len(p.P) for p in ps[:-1]])
        T = np.concatenate([p.T + k for p, k in zip(ps, o)])
        uv = np.concatenate([p.uv if p.uv is not None else np.zeros((len(p.P), 2)) for p in ps])
        me = bpy.data.meshes.new(f"{tag}.{mat}.{part}")
        me.vertices.add(len(P)); me.vertices.foreach_set("co", P.astype(np.float32).ravel() * np.tile([1, -1, 1], len(P)).astype(np.float32))
        T = T[:, [0, 2, 1]]                       # (Blender is right-handed: her starboard is -y there)
        me.loops.add(T.size); me.loops.foreach_set("vertex_index", T.astype(np.int32).ravel())
        me.polygons.add(len(T)); me.polygons.foreach_set("loop_start", np.arange(0, T.size, 3, dtype=np.int32))
        me.polygons.foreach_set("use_smooth", np.ones(len(T), bool))
        l = me.uv_layers.new(name="UVMap"); l.data.foreach_set("uv", uv[T.ravel()].astype(np.float32).ravel())
        if any(p.col is not None for p in ps):
            c = np.concatenate([np.broadcast_to(np.asarray(p.col if p.col is not None else (1, 1, 1), float), (len(p.P), 3)) for p in ps])
            a = me.color_attributes.new("Col", "FLOAT_COLOR", "POINT"); a.data.foreach_set("color", np.c_[c, np.ones(len(c))].astype(np.float32).ravel())
        me.update(calc_edges=True)
        n = N * [1, -1, 1]
        L = np.linalg.norm(n, axis=1, keepdims=True); n = np.where(L > 1e-6, n / np.maximum(L, 1e-9), [0, 0, 1.0])
        a = me.attributes.new('custom_normal', 'FLOAT_VECTOR', 'POINT'); a.data.foreach_set('vector', n.astype(np.float32).ravel())
        me.update()
        ob = bpy.data.objects.new(me.name, me)
        bpy.context.scene.collection.objects.link(ob)
        me.materials.append(bpy.data.materials.get(mat) or bpy.data.materials.new(mat))
        obs[(mat, part)] = ob
    return obs


def pbr(name, base, rough=0.5, metal=0.0, **k):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes.get("Principled BSDF")
    if isinstance(base, str):
        c = [int(base[i:i + 2], 16) / 255 for i in (0, 2, 4)]
        base = [(q / 12.92 if q <= 0.04045 else ((q + 0.055) / 1.055) ** 2.4) for q in c]
    b.inputs["Base Color"].default_value = (*base, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    for a, v in k.items():
        b.inputs[a.replace("_", " ")].default_value = v
    return m


def camera(at, to, lens=50, roll=0.0, dof=None):
    at, to = Vector((at[0], -at[1], at[2])), Vector((to[0], -to[1], to[2]))
    c = bpy.data.cameras.new("cam"); o = bpy.data.objects.new("cam", c)
    bpy.context.scene.collection.objects.link(o)
    o.location = at
    q = (to - at).to_track_quat("-Z", "Y")
    from mathutils import Quaternion
    o.rotation_mode = "QUATERNION"
    o.rotation_quaternion = q @ Quaternion((0, 0, 1), math.radians(roll))
    c.lens = lens; c.clip_end = 200000; c.clip_start = 0.05
    bpy.context.scene.camera = o
    return o


def cycles(w, h, spp=32, bounces=6):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"
    sc.cycles.samples = spp; sc.cycles.use_adaptive_sampling = True; sc.cycles.adaptive_threshold = 0.02
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = bounces; sc.cycles.transparent_max_bounces = 16
    sc.render.resolution_x, sc.render.resolution_y = w, h
    sc.render.resolution_percentage = 100
    sc.render.use_persistent_data = True
    sc.view_settings.view_transform = "AgX"
    return sc


def sky(strength=1.0, sun_el=35, sun_az=120, sun=4.0, colour=(0.45, 0.6, 0.85)):
    sc = bpy.context.scene
    w = bpy.data.worlds.new("w"); w.use_nodes = True; sc.world = w
    nt = w.node_tree; bg = nt.nodes["Background"]
    bg.inputs["Color"].default_value = (*colour, 1); bg.inputs["Strength"].default_value = strength
    l = bpy.data.lights.new("sun", "SUN"); l.energy = sun; l.angle = math.radians(0.6)
    o = bpy.data.objects.new("sun", l); sc.collection.objects.link(o)
    a, e = math.radians(sun_az), math.radians(sun_el)
    d = Vector((math.cos(e) * math.cos(a), -math.cos(e) * math.sin(a), math.sin(e)))
    o.rotation_mode = "QUATERNION"; o.rotation_quaternion = d.to_track_quat("Z", "Y")
    return o


def shoot(path):
    sc = bpy.context.scene
    sc.render.filepath = path
    sc.render.image_settings.file_format = "JPEG" if path.endswith("jpg") else "PNG"
    sc.render.image_settings.quality = 93
    bpy.ops.render.render(write_still=True)


# name: (colour, roughness, metal)
PLAIN = {"frame": ("4d4e38", .42, .35), "inside": ("66705a", .5, .15), "edge": ("6f7370", .4, .8), "duct": ("0b0b0a", .8, 0), "cowl_in": ("3f423a", .5, .3),
         "gunmetal": ("26272a", .34, .85), "steel": ("55575a", .33, .95), "alu": ("a9acae", .28, 1.0), "rubber": ("17171a", .72, 0), "black": ("141415", .42, 0),
         "blade": ("131314", .36, .15), "tip": ("c99a16", .42, 0), "steel2": ("6b6254", .42, .8), "crank": ("7d8286", .42, .55), "cylinder": ("37393b", .45, .7), "head": ("77797b", .42, .85), "lead": ("8d8a7c", .35, .8),
         "exhaust": ("3f342d", .55, .75), "hot": ("6b4a36", .42, .9), "olive": ("4b4a33", .5, 0), "gray": ("7e8286", .5, 0), "canvas": ("4b4531", .9, 0), "brass": ("a98438", .32, .95),
         "crate": ("4a4a30", .7, 0), "wood": ("7a5b38", .65, 0), "seat": ("3a2c1e", .7, 0), "lamp_blue": ("3d6fb0", .15, 0), "lamp_red": ("b3201a", .12, 0), "lamp_green": ("1c9a58", .12, 0), "lamp_white": ("d9dcd4", .08, .9)}


def materials():
    for n, (c, r, m) in PLAIN.items():
        pbr(n, c, r, m)
    m = pbr("crew", (1, 1, 1), 0.62)
    nt = m.node_tree; a = nt.nodes.new("ShaderNodeVertexColor"); a.layer_name = "Col"
    nt.links.new(a.outputs["Color"], nt.nodes["Principled BSDF"].inputs["Base Color"])
    for g, tint, dark in (("glass", (0.90, 0.95, 0.94), 0.0), ("glassdark", (0.25, 0.3, 0.3), 0.6)):
        m = bpy.data.materials.get(g) or bpy.data.materials.new(g)
        m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
        o = nt.nodes.new("ShaderNodeOutputMaterial"); mx = nt.nodes.new("ShaderNodeMixShader"); tr = nt.nodes.new("ShaderNodeBsdfTransparent"); gl = nt.nodes.new("ShaderNodeBsdfGlossy")
        fr = nt.nodes.new("ShaderNodeFresnel"); fr.inputs["IOR"].default_value = 1.5
        # (a sheet has two faces to shine from)
        k = nt.nodes.new("ShaderNodeMath"); k.operation = "MULTIPLY_ADD"; k.inputs[1].default_value = 1.15; k.inputs[2].default_value = 0.015; k.use_clamp = True
        geo = nt.nodes.new("ShaderNodeNewGeometry"); inv = nt.nodes.new("ShaderNodeMath"); inv.operation = "SUBTRACT"; inv.inputs[0].default_value = 1.0
        sel = nt.nodes.new("ShaderNodeMath"); sel.operation = "MULTIPLY"
        tr.inputs["Color"].default_value = (*tint, 1); gl.inputs["Roughness"].default_value = 0.07; gl.inputs["Color"].default_value = (1, 1, 1, 1)
        L = nt.links.new
        L(fr.outputs[0], k.inputs[0]); L(geo.outputs["Backfacing"], inv.inputs[1]); L(k.outputs[0], sel.inputs[0]); L(inv.outputs[0], sel.inputs[1])
        L(sel.outputs[0], mx.inputs[0]); L(tr.outputs[0], mx.inputs[1]); L(gl.outputs[0], mx.inputs[2]); L(mx.outputs[0], o.inputs[0])


def skin(name, folder, bump=1.0):
    """The painted sheets: colour, roughness + metal, and the small relief of joints and rivets."""
    m = pbr(name, (1, 1, 1), 0.5)
    nt = m.node_tree; b = nt.nodes["Principled BSDF"]; L = nt.links.new
    def im(k, data):
        n = nt.nodes.new("ShaderNodeTexImage"); n.image = bpy.data.images.load(f"{folder}/{name}_{k}.png", check_existing=True)
        n.image.colorspace_settings.name = "Non-Color" if data else "sRGB"; n.interpolation = "Cubic" if k == "normal" else "Linear"
        return n
    L(im("colour", False).outputs[0], b.inputs["Base Color"])
    s = nt.nodes.new("ShaderNodeSeparateColor"); L(im("orm", True).outputs[0], s.inputs[0]); L(s.outputs[1], b.inputs["Roughness"]); L(s.outputs[2], b.inputs["Metallic"])
    n = nt.nodes.new("ShaderNodeNormalMap"); n.inputs["Strength"].default_value = bump; L(im("normal", True).outputs[0], n.inputs["Color"]); L(n.outputs[0], b.inputs["Normal"])
    b.inputs["Specular IOR Level"].default_value = 0.45
    return m
