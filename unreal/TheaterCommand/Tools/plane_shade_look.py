"""Before and after pictures of an aircraft's baked shade (Tools/plane_shade.py), drawn as the battle draws her: each
point its paint's colour (the camouflage's soft blend and the exhaust's soot mixed in as the game mixes them) as a vertex
colour, times its shade in the after picture, on a plain satin surface, in daylight (a sun and the sky). Neither picture
lets the machine shadow herself, so the only difference between the two is the file's shade.

    python plane_shade_look.py Content/Models/Fw190.json OUT_FOLDER [--views front,rear] [--size 1280x720]

Writes OUT_FOLDER/<model>-<view>-before.png and -after.png.
"""
import json
import math
import os
import sys

import numpy as np
import bpy
from mathutils import Vector


def srgb_to_lin(c):
    c = np.asarray(c, float)
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def hexes(cols):
    return np.array([[int(h[k:k + 2], 16) / 255.0 for k in (0, 2, 4)] for h in cols])


def colours(D, M, shaded):
    """Each point's linear colour, as CampaignMiniatures paints an aircraft: its paint; the upper coat blended toward
    upper2; soot toward the soot paint (0.72 of it); times the shade when `shaded`."""
    pal = srgb_to_lin(hexes(D["colours"]))
    pa = np.clip(np.array(M["paints"], int), 0, len(pal) - 1)
    c = pal[pa].copy()
    n = len(pa)
    blend = np.array(M.get("blend") or [0] * n, float)
    soot = np.array(M.get("soot") or [0] * n, float)
    up = (pa == 0) & (blend > 0)
    t = np.minimum(blend, 100) / 100.0
    c[up] = pal[0] * (1 - t[up, None]) + pal[1] * t[up, None]
    st = soot > 0
    a = 0.72 * np.minimum(soot, 100) / 100.0
    if len(pal) > 11:
        c[st] = c[st] * (1 - a[st, None]) + pal[11] * a[st, None]
    if os.environ.get("SHADE_ONLY"):
        c = np.full_like(c, 0.6)
    if shaded and M.get("shade"):
        c *= np.array(M["shade"], float)[:, None]
    return c


def build(D, shaded):
    M = D["near"]
    P = np.array(M["points"], float).reshape(-1, 3)
    P[:, 1] *= -1.0
    T = np.array(M["triangles"], np.int64).reshape(-1, 3)
    # (the airscrews' blur discs are left out: the battle draws them see-through, these pictures could only draw them solid)
    names = D.get("paint_names") or []
    blur = [k for k, n in enumerate(names) if n in ("blur", "blur_tip")]
    T = T[~np.isin(np.array(M["paints"], int)[T[:, 0]], blur)]
    me = bpy.data.meshes.new("plane")
    me.from_pydata(P.tolist(), [], T[:, [0, 2, 1]].tolist())
    me.update()
    c = colours(D, M, shaded)
    attr = me.color_attributes.new("Col", "FLOAT_COLOR", "POINT")
    attr.data.foreach_set("color", np.concatenate([c, np.ones((len(c), 1))], 1).ravel())
    me.polygons.foreach_set("use_smooth", np.ones(len(T), bool))
    # (the file's points are already split where the skin turns a corner, so the faces' own smooth normals serve; its
    # facings set as custom normals crashed Blender 5.3 on a mesh with the blur discs' points left loose)
    me.update()
    ob = bpy.data.objects.new("plane", me)
    bpy.context.scene.collection.objects.link(ob)
    ob.visible_shadow = False
    mat = bpy.data.materials.new("paint")
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    vc = nt.nodes.new("ShaderNodeVertexColor")
    vc.layer_name = "Col"
    nt.links.new(vc.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.55
    me.materials.append(mat)
    return ob, P


def scene(size):
    sc = bpy.context.scene
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 48
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 2
    sc.render.resolution_x, sc.render.resolution_y = size
    sc.render.film_transparent = False
    world = bpy.data.worlds.new("sky")
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.50, 0.58, 0.70, 1.0)
    bg.inputs["Strength"].default_value = 1.0
    sc.world = world
    sun = bpy.data.lights.new("sun", "SUN")
    sun.energy = 3.2
    sun.angle = math.radians(1.0)
    so = bpy.data.objects.new("sun", sun)
    so.rotation_euler = (math.radians(38), math.radians(0), math.radians(140))
    sc.collection.objects.link(so)
    return sc


def look(sc, P, view):
    span = P[:, 1].max() - P[:, 1].min()
    mid = Vector(((P[:, 0].max() + P[:, 0].min()) / 2, 0.0, (P[:, 2].max() + P[:, 2].min()) / 2))
    # (front: ahead, to her left and a little above; rear: behind, to her right and above; side: beam on, level)
    at = {"front": (1.0, -0.85, 0.42), "rear": (-1.0, 0.7, 0.5), "side": (0.12, -1.0, 0.08), "under": (0.5, -0.8, -0.45),
          "close": (0.9, -1.0, 0.55)}[view]
    d = Vector(at).normalized()
    far = 1.6
    if view == "close":
        # (close to her left wing's root: the cockpit, the inner engines and where the wing meets the body)
        mid = mid + Vector((0.0, -0.16 * span, 0.0))
        far = 0.55
    cam = bpy.data.cameras.new("cam")
    cam.lens = 50
    co = bpy.data.objects.new("cam", cam)
    co.location = mid + d * span * far
    co.rotation_euler = (mid - co.location).to_track_quat("-Z", "Y").to_euler()
    sc.collection.objects.link(co)
    sc.camera = co


def main(argv):
    if "--" in argv:
        argv = argv[argv.index("--") + 1:]
    path, out = argv[0], argv[1]
    views = ["front", "rear"]
    size = (1280, 720)
    for i, a in enumerate(argv):
        if a == "--views":
            views = argv[i + 1].split(",")
        if a == "--size":
            size = tuple(int(x) for x in argv[i + 1].split("x"))
    D = json.load(open(path))
    name = os.path.splitext(os.path.basename(path))[0]
    os.makedirs(out, exist_ok=True)
    sc = scene(size)
    ob, P = build(D, False)
    attr = ob.data.color_attributes["Col"]
    for shaded in (False, True):
        c = colours(D, D["near"], shaded)
        attr.data.foreach_set("color", np.concatenate([c, np.ones((len(c), 1))], 1).ravel())
        ob.data.update()
        for view in views:
            for old in [o for o in sc.collection.objects if o.type == "CAMERA"]:
                bpy.data.objects.remove(old)
            look(sc, P, view)
            sc.render.filepath = os.path.join(os.path.abspath(out), f"{name}-{view}-{'after' if shaded else 'before'}.png")
            bpy.ops.render.render(write_still=True)
            print("wrote", sc.render.filepath, flush=True)

if __name__ == "__main__":
    main(sys.argv[1:])
