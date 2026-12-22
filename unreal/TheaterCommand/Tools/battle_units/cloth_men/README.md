# The soldiers dressed

Tools that turn today's soldier files (a bare body with colours painted on) into men in real cloth. Everything is our
own design; nothing is copied from another game.

Run them in a scratch folder with `TC_PROJECT` set to `unreal/TheaterCommand` (needs numpy, scipy, numba, trimesh,
embreex, xatlas, pyfqmr, meshoptimizer, bpy, Pillow; pictures need Playwright):

1. `sov.py` drops the tunic and trousers on the body by simulation (`cloth.py`, `garment.py`), in his mean running pose.
2. `dress_sov.py` sews the rest: collar, boards, boots, belt, kit (`parts.py`, `extras.py`), his rifle (`guns.py`).
3. `fit.py` the fine man (about 32,000 triangles with every choice of kit) and his 2048 pictures (`bake.py`, `cloths.py`).
4. `ride.py` binds every point to its best two bones over 28 clips, and keeps boards and straps on the cloth.
5. `levels.py` the three smaller men; `weigh.py` binds them too. `lods.py` draws all four side by side.
6. `export.py` writes `Content/Models/Soldiers/Cloth/soldier_SOV.json` and his six pictures, which
   `Tools/build_content.py` brings in as textures (T_Cloth_*).

`squad.py` and `pair.py` draw the before and after pictures. `gaits/` holds the gaits of 25 November made again for the
file (`run_styles/gaits.py`).
