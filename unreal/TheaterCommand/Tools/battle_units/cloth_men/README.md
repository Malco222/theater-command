# The soldiers dressed

Tools that turn today's soldier files (a bare body with colours painted on) into men in real cloth: all nine armies'
riflemen, the American and German men with special jobs, and the Italian desert dress. Everything is our own design;
nothing is copied from another game.

    ./make.sh USA                         one army, all steps: about 3 minutes on four cores
    ./picture.sh man USA_nco A run        a man from the game's own file, from three sides
    ./picture.sh section USA:1            a section in today's look and in the new one

They need Python with numpy, scipy, numba, trimesh, embreex, xatlas, pyfqmr, meshoptimizer and Pillow; the pictures need
Playwright. Each step reads the last one's file in `$CLOTH_WORK` (`/tmp/cloth_men`) and writes its own:

| Step | What it does | With |
|---|---|---|
| `sim.py ARMY` | cuts tunic, trousers, boots and gaiters from his body and lets them fall on it in his mean running pose | `cloth.py`, `garment.py`, `armies.py` (what each army wears) |
| `dress.py ARMY` | sews the rest: edges, collar, pockets, buttons, belt, kit, cap | `tailor_parts.py`, `parts.py`, `extras.py` |
| `fit.py ARMY` | the fine man (about 32,000 triangles with every choice of kit) and his pictures: relief, open sky, tone, dirt | `outfit.py` (his body, helmets, rifle), `rifles.py`, `guns.py`, `bake.py`, `cloths.py`, `fewer.py` |
| `levels.py ARMY` | the three smaller men for farther off | |
| `weigh.py ARMY` | binds every point to its best two bones over all his clips; keeps straps and packs on the cloth | `ride.py`, `settle.py`, `faces.py` |
| `export.py ARMY` | `Content/Models/Soldiers/Cloth/soldier_<ARMY>.json` and six pictures `T_Cloth_<ARMY>_*` | `export_paints.py` |
| `kin.py NAME` | a man of that army with another weapon or dress (USA_radio, GER_lmg, ITA_desert), in the army's pictures | `arms.py` |
| `limbs.py NAME` | his uniform torn at the elbows, shoulders, knees and hips: `Cloth/soldier_<NAME>_gore.json` | |

The ships' crews (Battle/DECK-CREW.md) are six more: `UK_sailor`, `USA_sailor`, `GER_sailor`, `ITA_sailor`, `JAP_sailor`
and `SOV_sailor`, `./make.sh UK_sailor` as any army. `sailors.py` cuts what is theirs: slacks over the shoes, a sewn life
jacket of the navy's kind and its tapes, the hats. The cloth falls on his army's soldier's body; the points go into the
sailor's own file, whose skeleton is the same. After a change look at him at rest and at a gun (`filed.py UK_sailor A
gun_loader`): a jacket's edge that is clean with his arms out may cut through his shirt once they are down.

A man's hair is made in two halves that the game multiplies: the picture (`cloths.py`) lays an army haircut that keeps
half of his skin's brightness, and his face's tint (`faces.py`) turns it into his own colour. Judge it from behind and in
the shade with the battle camera's contrast on: without that, hair that will come out black looks right.

Skin is weathered in the same tint (`weathered` in `faces.py`), at every size: sun and wind all over, a raw nose, ears and
cheekbones, and grime in the neck, along the jaw, under the eyes and on the hands, each man his own share, less of it on a
darker man. It is no part of the pictures, so a change to it needs `export.py`, `kin.py` and `limbs.py` and nothing else.

Judge cloth and skin in the light they are fought in. A winter battle has the sun 8 degrees up and warm: the Soviet winter
cotton, light enough to look right under a high sun, came out tan there and the necks nearly white. Its paints are dark
(`export_paints.py`) for that reason, and where snow lies the game lays wet earth on the men, not the summer's pale dust.

A man far off has to be looked at with every hat and kit he may wear, one size at a time (`filed.py NAME C`): what is thinned
badly shows there and in no test. A helmet is three sheets a few millimetres apart, so `fewer.py` thins its steel alone and
gives it a plain lid for an underside, and `settle.py` (`under_hats`) draws the skull in until every hat covers it. A side
cap's seams at the brow and the nape are edges that only touch; `sewn` joins them first, or they part and the field shows
through his head.

The Soviet winter dress is a man of its own, `SOV_winter`: the quilted jacket and trousers (`quilt` in `armies.py` is how far
apart its seams run), felt boots, wool gloves and the fur cap with its ear flaps tied up or, for a third of the men, let
down. He has his own row, `wintercloth` (`-TheaterLandWinterCloth`), and moves as the summer man does.

A man whose arm or leg a shell takes falls as his file's gore twin (`gore.py`), and `limbs.py` lets him do it in the uniform
he wore. Its file holds only what is added to his own: every sleeve and trouser leg comes whole, torn at its upper joint and
torn at its lower one, each a piece of kit, and the game (`Soldier::DressTorn` in `Battle/LandMen`) shows the one that fits
how his bones lie. So the file goes with his dressed file and is made again after any change to it; the game says so in its
log and draws him the old way where the two do not match. `-TheaterLandNoTornCloth` draws him the old way too.

The Soviet man was made first and has his own first two steps, `sov.py` and `dress_sov.py`. `weave.py` makes the threads
that all of them share (`T_Cloth_Weave.png`), once. `man.py` reads a soldier file, `scene.py`, `look2.py`, `squad.py`,
`draw.py`, `filed.py` and `render.cjs` draw one.

`gaits/` holds each man's extra ways of running, one file a soldier, from `run_styles/gaits.py`.

A section's machine gunner is made in five steps, here the British one with his Bren (`mg_gun_bren.py` draws the gun; the row
`gunners` shows him in the game):

    python3 ../mg_gunners.py --build UK --out OUT      his rifleman's file with the gun, and its gore twin
    python3 ../run_styles/gaits.py --stage OUT2 UK_lmg --src OUT      how he runs with it: soldier_UK_lmg.gaits.json
    (both of OUT's files into Content/Models/Soldiers, the gaits into gaits/)
    python3 kin.py UK_lmg                              dressed like the rest of his army
    python3 limbs.py UK_lmg                            and his uniform torn

`gaits.py` ends with FAIL where a gun's butt is too long or too deep: it runs into his hip as he runs tired.

After a change: `Tools/build_content.sh` brings the pictures in (`TC_REBUILD=M_LandCloth,M_LandClothFar` makes them and the
two materials again), and `Tools/land_show/run.sh` runs `land_cloth_test.cpp`, which reads every file here, draws whole
battles with them and checks that nothing in the battle moved. A man may have at most `MostBones` bones
(`Battle/LandClothPack.h`); the weapon's bones come last, so a file with more would lose its rifle first.

In the game: the row `clothmen` (`-TheaterLandClothMen`). `Battle/LandMen` gives each man his build, kit, wear and gaits;
`Battle/LandCloth` draws him, bent on the graphics chip (`Battle/LandClothChip.inl`).
