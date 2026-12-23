"""Pictures of the battle's bombs and torpedoes (Battle/AirBombs.h, the row "flyBombLook"), drawn in Blender from the very
shapes the game draws: Tools/air_show/air_bombs_test --dump FOLDER writes each kind's points, facings, paints and
triangles, and this reads them.

    python bomb_look.py DUMP_FOLDER OUT_FOLDER stick   [--model Content/Models/B17Fine.json] [--size 1600x1200]
    python bomb_look.py DUMP_FOLDER OUT_FOLDER close   (the old grey rod beside the American 500 lb, close to)
    python bomb_look.py DUMP_FOLDER OUT_FOLDER lineup  (every kind side by side, to one scale)
    python bomb_look.py HANG_FOLDER OUT_FOLDER hang --model FILE [--torpedo] [--side]   (her load before it falls, item 106)

hang: an aircraft from below, her doors open (none where she carries it outside), the load still in her: the file's own
plain shapes (<model>-before.png), and the real ones as the game hangs them (<model>-after.png): air_bombs_test
--models Content/Models --hang HANG_FOLDER writes them (Battle/AirBombRacks.h).

stick: a B-17 with her doors open and her stick of twelve a moment after the last has left, each bomb where the flight
core puts it (AirShow's Bays: 0.15 s apart, two rows, from the racked load's place; falling as SmallThings moves them)
and standing as the game stands it (along its velocity, turned by AirBombs::Sway, which Sway below repeats).
"""
import json
import math
import os
import sys

import numpy as np
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import plane_shade_look as plane  # noqa: E402  (the aircraft drawn as the battle draws her)

GEE = 9.81


def srgb_to_lin(c):
    c = np.asarray(c, float)
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def material(name, rough=0.6):
    mat = bpy.data.materials.get(name)
    if mat:
        return mat
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    vc = nt.nodes.new("ShaderNodeVertexColor")
    vc.layer_name = "Col"
    nt.links.new(vc.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = rough
    return mat


def mesh_of(name, points, facings, colours, triangles):
    """A mesh of the game's own arrays: its points, each with its facing (kept as the mesh's own normals, as the game
    keeps them) and its linear colour."""
    me = bpy.data.meshes.new(name)
    me.from_pydata(points.tolist(), [], triangles.tolist())
    me.update()
    attr = me.color_attributes.new("Col", "FLOAT_COLOR", "POINT")
    attr.data.foreach_set("color", np.concatenate([colours, np.ones((len(colours), 1))], 1).ravel())
    me.polygons.foreach_set("use_smooth", np.ones(len(triangles), bool))
    me.normals_split_custom_set_from_vertices(facings.tolist())
    me.update()
    me.materials.append(material("bomb-paint"))
    return me


def bomb_mesh(folder, kind, far=False):
    key = f"{kind}-{'far' if far else 'near'}"
    if key in bpy.data.meshes:
        return bpy.data.meshes[key], json.load(open(os.path.join(folder, key + ".json")))
    D = json.load(open(os.path.join(folder, key + ".json")))
    P = np.array(D["points"], float).reshape(-1, 3)
    F = np.array(D["facings"], float).reshape(-1, 3)
    C = srgb_to_lin(np.array(D["paints"], float).reshape(-1, 3) / 255.0)
    T = np.array(D["triangles"], np.int64).reshape(-1, 3)
    return mesh_of(key, P, F, C, T), D


def rod_mesh(long=2.0, radius=0.2, sides=6):
    """The rod every bomb was before: six sides, in the game's casing colour (linear 0.12, 0.13, 0.12)."""
    pts, fac, tri = [], [], []
    for end, x in enumerate((-long / 2, long / 2)):
        for k in range(sides):
            a = 2 * math.pi * k / sides
            pts.append((x, radius * math.cos(a), radius * math.sin(a)))
            fac.append((0.0, math.cos(a), math.sin(a)))
    for k in range(sides):
        a, b = k, (k + 1) % sides
        tri += [(a, b, sides + b), (a, sides + b, sides + a)]
    for end, x in enumerate((-long / 2, long / 2)):
        base = len(pts)
        pts.append((x, 0.0, 0.0))
        fac.append((-1.0 if end == 0 else 1.0, 0.0, 0.0))
        for k in range(sides):
            a = 2 * math.pi * k / sides
            pts.append((x, radius * math.cos(a), radius * math.sin(a)))
            fac.append((-1.0 if end == 0 else 1.0, 0.0, 0.0))
        for k in range(sides):
            a, b = base + 1 + k, base + 1 + (k + 1) % sides
            tri.append((base, b, a) if end == 0 else (base, a, b))
    P, F, T = np.array(pts), np.array(fac), np.array(tri)
    C = np.tile(np.array([[0.12, 0.13, 0.12]]), (len(P), 1))
    return mesh_of("rod", P, F, C, T)


def place(me, at, rot=None, name="bomb"):
    ob = bpy.data.objects.new(name, me)
    ob.location = at
    if rot is not None:
        ob.rotation_euler = rot.to_euler()
    bpy.context.scene.collection.objects.link(ob)
    return ob


def scene(size, samples=64, sky=True):
    sc = bpy.context.scene
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 3
    sc.render.resolution_x, sc.render.resolution_y = size
    sc.render.film_transparent = False
    sc.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("sky")
    world.use_nodes = True
    nt = world.node_tree
    bg = nt.nodes["Background"]
    if sky:
        # (a plain high-altitude sky: pale at the horizon, deep blue overhead, and pale again below as a far cloud deck)
        geo = nt.nodes.new("ShaderNodeNewGeometry")
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        nt.links.new(geo.outputs["Incoming"], sep.inputs[0])
        ramp = nt.nodes.new("ShaderNodeValToRGB")
        mp = nt.nodes.new("ShaderNodeMapRange")
        mp.inputs["From Min"].default_value = -1.0
        mp.inputs["From Max"].default_value = 1.0
        nt.links.new(sep.outputs["Z"], mp.inputs["Value"])
        nt.links.new(mp.outputs["Result"], ramp.inputs["Fac"])
        el = ramp.color_ramp.elements
        el[0].position, el[0].color = 0.0, (0.80, 0.84, 0.88, 1.0)
        el[1].position, el[1].color = 1.0, (0.16, 0.30, 0.62, 1.0)
        for pos, col in ((0.42, (0.86, 0.89, 0.92, 1.0)), (0.5, (0.70, 0.80, 0.92, 1.0)), (0.62, (0.40, 0.58, 0.86, 1.0))):
            e = el.new(pos)
            e.color = col
        nt.links.new(ramp.outputs["Color"], bg.inputs["Color"])
        bg.inputs["Strength"].default_value = 1.0
    else:
        bg.inputs["Color"].default_value = (0.62, 0.66, 0.70, 1.0)
        bg.inputs["Strength"].default_value = 1.0
    sc.world = world
    sun = bpy.data.lights.new("sun", "SUN")
    sun.energy = 3.4
    sun.angle = math.radians(1.2)
    so = bpy.data.objects.new("sun", sun)
    sc.collection.objects.link(so)
    return sc, so


def camera(sc, at, look_at, lens=50.0, ortho=None):
    cam = bpy.data.cameras.new("cam")
    cam.lens = lens
    if ortho:
        cam.type = "ORTHO"
        cam.ortho_scale = ortho
    co = bpy.data.objects.new("cam", cam)
    co.location = at
    co.rotation_euler = (Vector(look_at) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    sc.collection.objects.link(co)
    sc.camera = co
    return co


def sun_from(so, direction):
    """The sun shining from this direction (a vector from the scene toward the sun)."""
    so.rotation_euler = Vector(direction).normalized().to_track_quat("Z", "Y").to_euler()


def sway(age, seed, tail_first=False, torpedo=False):
    """AirBombs::Sway, repeated: how a bomb's nose stands off its fall (up, side), radians."""
    t = max(0.0, age)
    if t > 6.0:
        return 0.0, 0.0
    rock = 0.02 if torpedo else 0.07 + 0.07 * (0.5 + 0.5 * math.sin(seed * 3.7 + 1.3))
    beat = 2.0 * math.pi * (1.1 + 0.3 * math.sin(seed * 5.1))
    still = math.exp(-t / 0.9)
    up = rock * still * math.cos(beat * t + seed)
    side = 0.7 * rock * still * math.sin(beat * t + 1.7 * seed)
    if tail_first and not torpedo:
        up += 0.5 * math.pi * math.exp(-t / 0.45) * math.cos(2.0 * math.pi * 0.8 * t)
    return max(-math.pi / 2, min(math.pi / 2, up)), side


def loaded(path, load, torpedo=False, hung=None):
    """The aircraft with her load aboard: the file's own part `load`, or, with hung (the game's shape of it), that in its
    place. Returns her and the middle of her load."""
    D = json.load(open(path))
    M = D["near"]
    P = np.array(M["points"], float).reshape(-1, 3)
    part = np.array(M["part"], int)
    names = [p["name"] for p in D["parts"]]
    own = P[part == names.index(load)]
    for door in ("bay.port", "bay.starboard"):
        if door in names and not torpedo:
            k = names.index(door)
            piv, axis = Vector(D["parts"][k]["pivot"]), Vector(D["parts"][k]["axis"]).normalized()
            R = np.array(Matrix.Rotation(math.radians(min(80.0, D["parts"][k]["limits"][1])), 3, axis))
            sel = part == k
            P[sel] = (P[sel] - np.array(piv)) @ R.T + np.array(piv)
    M["points"] = P.ravel().tolist()
    out = [names.index(n) for n in ("bombs", "torpedo") if n in names and (n != load or hung)]
    if torpedo:
        out += [names.index(n) for n in ("bay.port", "bay.starboard") if n in names]
    keep = np.array(M["triangles"], np.int64).reshape(-1, 3)
    M["triangles"] = keep[~np.isin(part[keep[:, 0]], out)].ravel().tolist()
    ob, _ = plane.build(D, True)
    ob.visible_shadow = True
    if hung:
        # (her right hand is -Y once drawn, as plane_shade_look mirrors the file: the load the same, its corners turned)
        L = json.load(open(hung))
        flip = np.array([1.0, -1.0, 1.0])
        place(mesh_of("hung", np.array(L["points"], float).reshape(-1, 3) * flip, np.array(L["facings"], float).reshape(-1, 3) * flip,
                      srgb_to_lin(np.array(L["paints"], float).reshape(-1, 3) / 255.0), np.array(L["triangles"], np.int64).reshape(-1, 3)[:, [0, 2, 1]]),
              (0.0, 0.0, 0.0), None, "hung")
    return 0.5 * (own.min(0) + own.max(0))


def hang(folder, out, model, size, torpedo):
    name = os.path.splitext(os.path.basename(model))[0] + ("-torpedo" if torpedo else "")
    load = "torpedo" if torpedo else "bombs"
    real = os.path.join(folder, os.path.splitext(os.path.basename(model))[0] + "-" + load + ".json")
    for when, hung in (("before", None), ("after", real)):
        sc, so = scene(size, samples=64)
        mid = loaded(model, load, torpedo, hung)
        sun_from(so, (0.35, -0.75, 0.56))
        # (from under her, a little ahead and to her left; the sky's light a stop up, both pictures alike, to see into
        # the shade of the bay)
        sc.world.node_tree.nodes["Background"].inputs["Strength"].default_value = 2.0
        look = Vector((mid[0], 0.0, mid[2] - 0.15))
        camera(sc, look + (Vector((2.6, -4.8, -2.6)) if "--side" in sys.argv else Vector((2.4, -1.7, -6.4))), look, lens=50.0)
        sc.render.filepath = os.path.join(os.path.abspath(out), f"{name}-{when}.png")
        bpy.ops.render.render(write_still=True)
        print("wrote", sc.render.filepath, flush=True)


def aircraft(path):
    """The aircraft as the battle draws her on her bomb run: her shade on, her bay's doors open, her racked load gone
    (it is hidden as her stick begins). Returns the racked load's box, for where her bombs leave her."""
    D = json.load(open(path))
    M = D["near"]
    P = np.array(M["points"], float).reshape(-1, 3)
    part = np.array(M["part"], int)
    names = [p["name"] for p in D["parts"]]
    load = P[part == names.index("bombs")]
    box = (load.min(0), load.max(0))
    for door in ("bay.port", "bay.starboard"):
        k = names.index(door)
        piv, axis = Vector(D["parts"][k]["pivot"]), Vector(D["parts"][k]["axis"]).normalized()
        R = np.array(Matrix.Rotation(math.radians(D["parts"][k]["limits"][1]), 3, axis))
        sel = part == k
        P[sel] = (P[sel] - np.array(piv)) @ R.T + np.array(piv)
    M["points"] = P.ravel().tolist()
    # (her racked load left out: it is gone with the stick. Her airscrews stand as a fast shutter catches them)
    keep = np.array(M["triangles"], np.int64).reshape(-1, 3)
    keep = keep[part[keep[:, 0]] != names.index("bombs")]
    M["triangles"] = keep.ravel().tolist()
    ob, _ = plane.build(D, True)
    ob.visible_shadow = True
    return ob, box


def stick(folder, out, model, size, kind="us-500", count=12, speed=85.0, at=1.72, name="stick"):
    sc, so = scene(size, samples=96)
    ob, (lo, hi) = aircraft(model)
    # (the file's right hand is -Y once drawn, as plane_shade_look mirrors it; the bay is on her middle line)
    fore, aft, up = hi[0], lo[0], 0.5 * (lo[2] + hi[2])
    half = min(0.4, max(0.1, 0.5 * (hi[1] - lo[1]) * 0.5))
    me, _ = bomb_mesh(folder, kind)
    rows = max(1, (count + 1) // 2)
    lowest = 0.0
    for k in range(count):
        age = at - 0.15 * k
        if age < 0.0:
            continue
        share = (min(max(k // 2, 0), rows - 1) + 0.5) / rows
        x0, y0 = fore + (aft - fore) * share, (1.0 if k % 2 else -1.0) * half
        # (SmallThings: its velocity shrinks 2% a second and gains the fall; seen from the aircraft, flying on at speed)
        vx, vz, x, z, dt = speed, 0.0, 0.0, 0.0, 1.0 / 120.0
        for _ in range(int(round(age / dt))):
            vx, vz = vx * (1.0 - 0.02 * dt), vz * (1.0 - 0.02 * dt) - GEE * dt
            x, z = x + (vx - speed) * dt, z + vz * dt
        pitch = math.atan2(vz, vx)
        rock_up, rock_side = sway(age, (k * 2.399963 + 0.754877) % (2 * math.pi))
        rot = Matrix.Rotation(pitch + rock_up, 3, "Y").inverted() @ Matrix.Rotation(rock_side, 3, "Z")
        place(me, (x0 + x, y0, up + z), rot, f"bomb{k}")
        lowest = min(lowest, up + z)
    sun_from(so, (0.35, -0.75, 0.56))
    # (from off her left side, a little ahead and below, as the wartime photographs from the next aircraft in the box)
    mid = Vector((0.5, 0.0, 0.5 * lowest + 0.3))
    camera(sc, mid + Vector((9.0, -44.0, -5.5)), mid, lens=50.0)
    sc.render.filepath = os.path.join(os.path.abspath(out), f"{name}.png")
    bpy.ops.render.render(write_still=True)
    print("wrote", sc.render.filepath, flush=True)
    # (and close under her bay)
    for old in [o for o in sc.collection.objects if o.type == "CAMERA"]:
        bpy.data.objects.remove(old)
    near = Vector((0.9, 0.0, up - 3.2))
    camera(sc, near + Vector((6.5, -10.5, -1.6)), near, lens=50.0)
    sc.render.filepath = os.path.join(os.path.abspath(out), f"{name}-close.png")
    bpy.ops.render.render(write_still=True)
    print("wrote", sc.render.filepath, flush=True)


def close(folder, out, size):
    sc, so = scene(size, samples=128)
    sun_from(so, (0.5, -0.6, 0.62))
    new, _ = bomb_mesh(folder, "us-500")
    tilt = Matrix.Rotation(math.radians(-6.0), 3, "Y")
    place(rod_mesh(), (0.0, 0.0, 0.62), tilt, "old")
    place(new, (0.0, 0.0, -0.5), tilt, "new")
    camera(sc, Vector((3.1, -5.6, 0.75)), Vector((0.0, 0.0, 0.05)), lens=50.0)
    sc.render.filepath = os.path.join(os.path.abspath(out), "close.png")
    bpy.ops.render.render(write_still=True)
    W, H = size
    write_on(sc.render.filepath, [(W * 0.5, H * 0.09, "Before: every bomb was this plain grey bar"),
                                  (W * 0.5, H * 0.86, "Now: the American 500 lb bomb, to its real size and paint")], size=max(16, W // 44))
    print("wrote", sc.render.filepath, flush=True)


LABELS = {
    "rod": "Before: a grey bar", "us-500": "US 500 lb", "us-1000": "US 1,000 lb", "gb-500": "British 500 lb",
    "gb-1000": "British 1,000 lb", "de-250": "German 250 kg", "de-500": "German 500 kg", "jp-250": "Japanese 250 kg",
    "jp-800": "Japanese 800 kg", "su-100": "Soviet 100 kg", "it-250": "Italian 250 kg", "us-mk13": "US torpedo",
    "jp-91": "Japanese torpedo, with its wooden tail plates", "torp-18": "Torpedo of the other navies",
}


def write_on(path, lines, size=30):
    """Words written on a finished picture: (x, y, text) each, in pixels from its top left."""
    from PIL import Image, ImageDraw, ImageFont
    im = Image.open(path).convert("RGB")
    draw = ImageDraw.Draw(im)
    try:
        font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", size)
    except OSError:
        font = ImageFont.load_default(size)
    for x, y, text in lines:
        w = draw.textlength(text, font=font)
        draw.text((x - w / 2 + 2, y + 2), text, font=font, fill=(255, 255, 255))
        draw.text((x - w / 2, y), text, font=font, fill=(24, 28, 34))
    im.save(path)


def lineup(folder, out, size):
    """Every kind lying level, nose to the right, to one scale, each with its name under it; the old rod first."""
    sc, so = scene(size, samples=96, sky=False)
    sun_from(so, (0.45, -0.55, 0.7))
    bombs = ["rod", "us-500", "us-1000", "gb-500", "gb-1000", "de-250", "de-500", "jp-250", "jp-800", "su-100", "it-250"]
    torps = ["us-mk13", "jp-91", "torp-18"]
    tip = Matrix.Rotation(math.radians(20.0), 3, "X")
    places = {}
    for i, kind in enumerate(bombs):
        me = rod_mesh() if kind == "rod" else bomb_mesh(folder, kind)[0]
        x, z = (i % 4 - 1.5) * 2.9, -(i // 4) * 1.0
        place(me, (x, 0.0, z), tip, kind)
        places[kind] = (x, z - 0.36)
    for i, kind in enumerate(torps):
        me = bomb_mesh(folder, kind)[0]
        x, z = ((i % 2) - 0.5) * 5.9 if i < 2 else 2.95, -3.05 - (i // 2) * 1.05
        if i == 2:
            x = -2.95
        place(me, (x, 0.0, z), tip, kind)
        places[kind] = (x, z - 0.42)
    wide, mid_z = 12.2, -2.15
    camera(sc, Vector((0.0, -30.0, mid_z)), Vector((0.0, 0.0, mid_z)), ortho=wide)
    sc.render.filepath = os.path.join(os.path.abspath(out), "lineup.png")
    bpy.ops.render.render(write_still=True)
    W, H = size
    write_on(sc.render.filepath, [(W / 2 + x / wide * W, H / 2 - (z - mid_z) / wide * W, LABELS[k]) for k, (x, z) in places.items()], size=max(14, W // 62))
    print("wrote", sc.render.filepath, flush=True)


def main(argv):
    if "--" in argv:
        argv = argv[argv.index("--") + 1:]
    folder, out, what = argv[0], argv[1], argv[2]
    model = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content", "Models", "B17Fine.json")
    size = (1600, 1200)
    kind, count, name = "us-500", 12, "stick"
    for i, a in enumerate(argv):
        if a == "--model":
            model = argv[i + 1]
        if a == "--size":
            size = tuple(int(x) for x in argv[i + 1].split("x"))
        if a == "--kind":
            kind = argv[i + 1]
        if a == "--count":
            count = int(argv[i + 1])
        if a == "--name":
            name = argv[i + 1]
    os.makedirs(out, exist_ok=True)
    if what == "stick":
        stick(folder, out, model, size, kind=kind, count=count, name=name)
    elif what == "close":
        close(folder, out, size)
    elif what == "hang":
        hang(folder, out, model, size, "--torpedo" in argv)
    elif what == "lineup":
        lineup(folder, out, size)


if __name__ == "__main__":
    main(sys.argv[1:])
