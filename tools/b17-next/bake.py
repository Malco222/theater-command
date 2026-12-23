"""How much open sky each place on her painted skin sees, baked as two small sheets the painter's colours are darkened by.

    python bake.py KIT OUT_FOLDER [--px 1024] [--spp 32]     (skinA_sky.png, skinB_sky.png)
"""
import sys, os, pickle, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import stage as G


def main():
    A = sys.argv; o = lambda k, d: type(d)(A[A.index(k) + 1]) if k in A else d
    px, spp = o("--px", 1024), o("--spp", 32)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    kit = pickle.load(open(A[1], "rb")); obs = G.put(kit)
    sc = G.cycles(64, 64, spp, 2); sc.world = bpy.data.worlds.new("w"); sc.world.light_settings.distance = 1.6
    for (m, part), ob in obs.items(): ob.hide_render = m.startswith("glass") or part.startswith("prop")
    for (m, part), ob in obs.items():
        if not m.startswith("skin"): continue
        t = time.time(); mat = ob.data.materials[0]; mat.use_nodes = True
        im = bpy.data.images.new(m + "_sky", px, px, float_buffer=False); im.colorspace_settings.name = "Non-Color"
        n = mat.node_tree.nodes.new("ShaderNodeTexImage"); n.image = im; mat.node_tree.nodes.active = n
        bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); bpy.context.view_layer.objects.active = ob
        bpy.ops.object.bake(type="AO", target="IMAGE_TEXTURES", margin=12, margin_type="EXTEND")
        im.filepath_raw = f"{A[2]}/{m}_sky.png"; im.file_format = "PNG"; im.save(); print(m, round(time.time() - t, 1), "s", flush=True)


if __name__ == "__main__": main()
