"""
Creates the few Unreal assets the campaign needs that cannot be written as text:
three small materials and one empty level.

Everything else on the campaign table is built in C++ from the campaign data
when the game starts, so these assets are tiny and rarely change. Run it with
Tools/build_content.sh after changing this file. It makes what is missing and
leaves the rest alone; TC_REBUILD=all (or a material's name) remakes them.
"""
import functools

import unreal

MATERIALS = "/Game/Campaign/Materials"
LEVEL = "/Game/Campaign/Maps/CampaignMap"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary


def new_material(name):
    path = f"{MATERIALS}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    material = asset_tools.create_asset(name, MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    if material is None:
        raise RuntimeError(f"could not create {path}")
    return material


def scalar(material, name, default, x, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", default)
    return node


def vector(material, name, default, x, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", unreal.LinearColor(*default))
    return node


def finish(material):
    mel.layout_material_expressions(material)
    mel.recompile_material(material)
    eal.save_asset(material.get_path_name(), only_if_is_dirty=False)
    unreal.log(f"Theater Command: wrote {material.get_path_name()}")


def connect(source, output, target, target_input):
    if not mel.connect_material_expressions(source, output, target, target_input):
        raise RuntimeError(f"could not connect {source.get_name()}.{output} to {target.get_name()}.{target_input}")


def to_property(source, output, prop):
    if not mel.connect_material_property(source, output, prop):
        raise RuntimeError(f"could not connect {source.get_name()}.{output} to {prop}")


def node(material, kind, x, y, **properties):
    n = mel.create_material_expression(material, kind, x, y)
    for key, value in properties.items():
        n.set_editor_property(key, value)
    return n


def world_uv(material, tiling_name, tiling_default, x, y):
    """Texture coordinates taken from where a point is on the table, so a texture lies evenly over everything."""
    position = node(material, unreal.MaterialExpressionWorldPosition, x, y)
    flat = node(material, unreal.MaterialExpressionComponentMask, x + 220, y, r=True, g=True, b=False, a=False)
    connect(position, "", flat, "")
    scaled = node(material, unreal.MaterialExpressionMultiply, x + 440, y)
    connect(flat, "", scaled, "A")
    connect(scalar(material, tiling_name, tiling_default, x + 220, y + 120), "", scaled, "B")
    return scaled


def build_map_surface(name="M_MapSurface", soot=False, crowd=False, sway=False, worn=False, alpha_rough=False, air=False, shroud=False, walls=False,
                      field=False, grained=True, wears=True):
    """Land, sea and inked lines: the colour comes from the mesh itself, painted point by point in C++.
    The material adds what paint on a model has and a computer colour does not: a little unevenness and a slight tooth.
    (TK1: with soot, M_LandSteel, the far tanks', guns' and lorries' instanced pieces: the same surface, each point's
    paint taken toward "BurntColour" by its soot weight, the mesh's first texture coordinate's U, times how far her
    burning has gone, the instance's custom number 0, in the sRGB the mesh keeps, as the near meshes' colours are in C++.
    The burnt coat, release 2: where "BurntByPoint" is 1 the colour is each point's own, soot, rust or ash, its red in the
    first coordinate's V and its green and blue in the second coordinate (LandCrowd.cpp, PieceMesh); 0, the default, the
    one "BurntColour" as before.)
    (SO1: with crowd, M_LandCrowd, the ground battle's mid and far men as instances in the pose bank's poses: see
    crowd_poses.)
    (With sway, M_LandBlades, the ground battle's grass, corn, shrubs and trees that the wind bends: the same surface,
    leaning and springing with the gusts (wind_sway), and the gusts' sheen over its colour (wind_sheen). Brian, 23
    November: "can we make the grass, trees, and sky more visually realistic and epic?")
    (With worn, M_LandWorn, the ground battle's vehicles' worn paint, release 2's tc.Look.Worn (Look/WholeLook.h): the
    same surface with the soot, its mottle in two layers at periods that are no multiple of each other ("Blot2Tiling",
    mixed by "Blot2Mix") so no patch comes round on one hull, each layer shifted by "BlotShift" (red and green the first
    layer's, blue and alpha the second's; C++ gives each vehicle her own, so a troop in line is not stamped alike), and the
    roughness moved with the mottle by "WearRough": the darker patches smoother, the paler rougher, as worn paint is (the
    art director, 25 November 05:45Z). Every other material is built as before: nothing here runs without worn.)
    (With alpha_rough, M_LandManWorn and M_LandCrowdWorn, the men's inks under tc.Look.Worn: the mesh's alpha is each
    paint's roughness, which the men's looks write with the switch on (cloth about 0.9, skin 0.55, leather 0.45), so
    neither painted metal nor a wake is read from it; a point left whole, 255, keeps "Roughness". Every other material is
    built as before.)
    (With air, M_AirPaint, the air battle's aircraft ink for the Battle rules card's "B-17 paint sheen" (flyB17Sheen),
    "Silver Mustang" (flyMustangMetal) and "Light from the sky and the cloud below on aircraft" (flySkyFill): the same
    surface, worn paint and all, its roughness, specular and metal from each point's own finish carried in the mesh's
    first texture coordinate by Battle/AirSheen, and the light of the sky above and the cloud or sea below on the side
    the sun does not reach (its emissive, AirSheen::FillOf). At nothing carried and no fill set it gives M_MapSurface's
    numbers exactly. Brian, 26 November 2026: "make the new ones work"; 27 November, of the Mustang: "it should be shiny
    silver"; 15 December: "even more realistic".)
    (With shroud, M_MapShroud, the campaign map's towns, works and trees under the soft fog of war, release 2's
    tc.Map.SoftFog (Campaign/CampaignSoftFog.h): the same surface, and on ground out of sight a share, "DrawnMist", of
    the haze's own slate, "DrawnMistColour", laid over its paint, as it is laid over the ground. A town there was a
    block of near black: its dark roofs were only made darker. "DrawnMist" 0, the default, gives M_MapSurface's
    numbers exactly.)
    (With walls, M_LandWall, the ground battle's buildings, garden walls and bridges, the row "wallwork": the same surface,
    its paint, its lean and its roughness worked out by what each point is made of, which the mesh's alpha says: see
    wall_work.)
    (With field, the battles' own form, 25 December 2026 (Brian: "removing waste", "i dont want to compromise the
    graphics but finding ways to make it run smoother"): without what only the campaign map ever sets, its fog and
    weather's sky over a town, "Grey", "WakeTone", a figure's fill and rim, and the paper's tooth, which no battle draws. A
    number at 0 costs the chip the same sums and pictures a pixel as at 1. grained=False leaves out the unevenness too,
    where the game sets "Grain" 0, and wears=False the worn paint, chips and paler top, where it never sets "Wear". Told
    what the game tells it, it gives M_MapSurface's numbers exactly: Tools/sea_waves/field_paint_test.py. A battle that
    comes to need one of these takes it back here, or draws on M_MapSurface: a number set that is not here does nothing.)"""
    if not wears and (worn or air) or not field and not (grained and wears):
        raise ValueError(f"{name}: only the battles' own form (field) leaves out the grain or the worn paint, and worn and air need theirs")
    m = new_material(name)
    # (the air battle draws its aircraft past 300 m with this surface by instancing, AS1; the ground battle its hedges,
    # trees and grass)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    colour = node(m, unreal.MaterialExpressionVertexColor, -900, 0)
    # The mesh stores its colours the way a picture file does (sRGB); the renderer wants them linear.
    to_linear = node(m, unreal.MaterialExpressionPower, -700, 0, const_exponent=2.2)
    posed_facing = None
    if crowd:
        # SO1
        m.set_editor_property("tangent_space_normal", False)  # his posed facing is given in the world
        toned, posed_facing = crowd_poses(m, colour)
        connect(toned, "", to_linear, "Base")
    elif soot:
        # TK1
        first = node(m, unreal.MaterialExpressionTextureCoordinate, -1500, 150)
        weight = node_from(m, unreal.MaterialExpressionComponentMask, first, -1300, 150, r=True, g=False, b=False, a=False)
        burnt = one_in(m, unreal.MaterialExpressionSaturate, times(m, weight, node(m, unreal.MaterialExpressionPerInstanceCustomData, -1300, 250), -1150, 200), -1050, 200)
        own_red = node_from(m, unreal.MaterialExpressionComponentMask, first, -1300, 400, r=False, g=True, b=False, a=False)
        own = pair(m, own_red, node(m, unreal.MaterialExpressionTextureCoordinate, -1500, 500, coordinate_index=1), -1150, 450)
        to = lerp(m, vector(m, "BurntColour", (38.0 / 255.0, 33.0 / 255.0, 29.0 / 255.0, 1.0), -1150, 50), own, scalar(m, "BurntByPoint", 0.0, -1150, 600), -1000, 300)
        connect(lerp(m, colour, to, burnt, -850, 100), "", to_linear, "Base")
    elif walls:
        m.set_editor_property("tangent_space_normal", False)  # its lean is worked out in the world, from the mesh's normal
        made, posed_facing, dull = wall_work(m, colour)
        connect(made, "", to_linear, "Base")
    else:
        connect(colour, "", to_linear, "Base")

    noise = unreal.load_asset("/Engine/MapTemplates/TilingNoise05")
    if grained:
        # Unevenness: a soft noise at two sizes, multiplied together so the repeat does not show.
        coarse = node(m, unreal.MaterialExpressionTextureSample, -1100, 300, texture=noise, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        connect(world_uv(m, "GrainTilingCoarse", 0.0011, -1800, 300), "", coarse, "UVs")
        fine = node(m, unreal.MaterialExpressionTextureSample, -1100, 600, texture=noise, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        connect(world_uv(m, "GrainTilingFine", 0.0083, -1800, 600), "", fine, "UVs")
        both = node(m, unreal.MaterialExpressionAdd, -850, 450)
        connect(coarse, "R", both, "A")
        connect(fine, "R", both, "B")
        # 'both' runs from 0 to 2 around 1. Pull it toward 1 by the grain strength.
        one = node(m, unreal.MaterialExpressionConstant, -850, 650, r=1.0)
        grain = node(m, unreal.MaterialExpressionLinearInterpolate, -650, 450)
        connect(one, "", grain, "A")
        connect(both, "", grain, "B")
        connect(scalar(m, "Grain", 0.14, -850, 750), "", grain, "Alpha")
        painted = node(m, unreal.MaterialExpressionMultiply, -450, 0)
        connect(to_linear, "", painted, "A")
        connect(grain, "", painted, "B")
    else:
        painted = to_linear
    # A tint over the whole of it, white unless C++ says otherwise: the woods take a cool one by moonlight, so that
    # the yellow of autumn does not shine out of the dark like lamps.
    # (and it can be greyed, nothing unless C++ says so: the pieces' paint by moonlight)
    if field:
        greyed = painted
    else:
        weights = node(m, unreal.MaterialExpressionConstant3Vector, -450, -420, constant=unreal.LinearColor(0.3, 0.59, 0.11, 0.0))
        brightness = node(m, unreal.MaterialExpressionDotProduct, -350, -420)
        connect(painted, "", brightness, "A")
        connect(weights, "", brightness, "B")
        greyed = lerp(m, painted, brightness, scalar(m, "Grey", 0.0, -350, -540), -300, -300)
    tinted = node(m, unreal.MaterialExpressionMultiply, -150, 0)
    connect(greyed, "", tinted, "A")
    connect(vector(m, "Tint", (1.0, 1.0, 1.0, 1.0), -450, -200), "", tinted, "B")
    if not field:
        # On ground nobody of the player's can see (art fix 11) the towns and the woods are drawn on the paper, not
        # modelled in colour: they lose about half of it. Where that ground lies is in the "Fog" picture, read by where
        # a point stands on the table ("FogFrame" turns the table's measure into the picture's); "Drawn" is nothing
        # unless C++ says so, so the armies and everything else keep their paint.
        where = node(m, unreal.MaterialExpressionWorldPosition, -1500, -900)
        north = node(m, unreal.MaterialExpressionComponentMask, -1300, -950, r=True, g=False, b=False, a=False)
        connect(where, "", north, "")
        east = node(m, unreal.MaterialExpressionComponentMask, -1300, -850, r=False, g=True, b=False, a=False)
        connect(where, "", east, "")
        frame = vector(m, "FogFrame", (0.0, 0.0, 0.0, 0.0), -1300, -1150)
        fog_u = plus(m, times(m, east, (frame, "R"), -1100, -850), (frame, "G"), -950, -850)
        fog_v = plus(m, times(m, north, (frame, "B"), -1100, -950), (frame, "A"), -950, -950)
        fog = picture(m, "Fog", pair(m, fog_u, fog_v, -800, -900), -650, -900, numbers=True)
        drawn = times(m, (fog, "R"), scalar(m, "Drawn", 0.0, -650, -700), -450, -800)
        weights2 = node(m, unreal.MaterialExpressionConstant3Vector, -450, -1000, constant=unreal.LinearColor(0.3, 0.59, 0.11, 0.0))
        light2 = node(m, unreal.MaterialExpressionDotProduct, -300, -1000)
        connect(tinted, "", light2, "A")
        connect(weights2, "", light2, "B")
        # (The fog of war as a haze: what stands on unseen ground, a town or a wood, is in shadow with the ground it stands
        # on: two thirds as bright, half its colour gone, the same cold cast. It was drawn on paper there before.)
        sketched = times(m, vector(m, "DrawnTone", (0.92, 1.0, 1.07, 1.0), -300, -1150), lerp(m, tinted, light2, 0.5, -300, -1050), -150, -1050)
        shaded = times(m, sketched, scalar(m, "DrawnDark", 0.67, -150, -1150), 0, -950)
        if shroud:
            shaded = lerp(m, shaded, vector(m, "DrawnMistColour", (0.13, 0.165, 0.21, 1.0), -150, -1400), scalar(m, "DrawnMist", 0.0, -150, -1280), 80, -1050)
        tinted = lerp(m, tinted, shaded, drawn, 150, -500)
        # (The weather's sky lies on the towns and the woods as it lies on the ground they stand on; never on a piece or
        # a flag, whose materials never say "SkyOn".)
        tinted = sky_over(m, tinted, node_from(m, unreal.MaterialExpressionComponentMask, where, -1300, -2400, r=True, g=True, b=False, a=False), -1100, -5200, full=False)
    chipped = None  # (paint that is never worn has no chips)
    if wears:
        # The paint job of a piece (art fix 12): worn painted metal. "Wear" is nothing unless C++ says so (the pieces'
        # own material does). All paint is mottled a little, as paint is that has seen weather. Where the mesh marks
        # itself as painted metal (its alpha at a half: the tanks, guns, lorries, ships and aircraft), the paint is
        # chipped down to the bare metal in small patches, and the metal shines where the paint has gone. The marks are
        # laid out in the piece's own space, so they stay put on it when it is picked up and carried.
        wear = scalar(m, "Wear", 0.0, 300, -1500)
        # (A ship's wake and bow wave are paint laid on the water, which the mesh marks by an alpha of 240: no metal, and
        # by night it is dimmed with the sea by "WakeTone", which is white unless C++ says otherwise.)
        if alpha_rough or walls:
            # (the men's alpha is their paint's roughness, a building's what it is made of: no metal and no wake in it)
            on_water = node(m, unreal.MaterialExpressionConstant, -700, -1380, r=0.0)
            metal = node(m, unreal.MaterialExpressionConstant, -500, -1480, r=0.0)
        else:
            on_water = one_in(m, unreal.MaterialExpressionSaturate,
                              plus(m, times(m, one_in(m, unreal.MaterialExpressionAbs, plus(m, (colour, "A"), -0.9412, -1100, -1380), -1000, -1380), -60.0, -900, -1380), 1.0, -800, -1380), -700, -1380)
            metal = times(m, one_in(m, unreal.MaterialExpressionSaturate, times(m, one_in(m, unreal.MaterialExpressionOneMinus, (colour, "A"), -900, -1500), 2.0, -750, -1500), -600, -1500),
                          one_in(m, unreal.MaterialExpressionOneMinus, on_water, -600, -1420), -500, -1480)
        own = node(m, unreal.MaterialExpressionTransformPosition, -1500, -1700,
                   transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                   transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
        connect(node(m, unreal.MaterialExpressionWorldPosition, -1750, -1700), "", own, "")
        own_xy = node(m, unreal.MaterialExpressionComponentMask, -1300, -1750, r=True, g=True, b=False, a=False)
        connect(own, "", own_xy, "")
        own_z = node(m, unreal.MaterialExpressionComponentMask, -1300, -1650, r=False, g=False, b=True, a=False)
        connect(own, "", own_z, "")
        skew = node(m, unreal.MaterialExpressionConstant2Vector, -1300, -1550, r=0.37, g=0.61)
        spread = plus(m, own_xy, times(m, own_z, skew, -1100, -1600), -950, -1700)
        chip_uv = times(m, spread, scalar(m, "ChipTiling", 0.035, -950, -1580), -800, -1700)
        blot_uv = times(m, spread, scalar(m, "BlotTiling", 0.009, -950, -1480), -800, -1560)
        if worn:
            blot_shift = vector(m, "BlotShift", (0.0, 0.0, 0.0, 0.0), -1100, -1380)
            blot_uv = plus(m, blot_uv, pair(m, (blot_shift, "R"), (blot_shift, "G"), -950, -1380), -700, -1480)
        speck = node(m, unreal.MaterialExpressionTextureSample, -600, -1750, texture=noise, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        connect(chip_uv, "", speck, "UVs")
        blot = node(m, unreal.MaterialExpressionTextureSample, -600, -1560, texture=noise, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        connect(blot_uv, "", blot, "UVs")
        mottle_n = (blot, "R")
        if worn:
            blot2_uv = plus(m, times(m, spread, scalar(m, "Blot2Tiling", 0.0016, -950, -1300), -800, -1300),
                            pair(m, (blot_shift, "B"), (blot_shift, "A"), -950, -1240), -700, -1280)
            blot2 = node(m, unreal.MaterialExpressionTextureSample, -600, -1300, texture=noise, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
            connect(blot2_uv, "", blot2, "UVs")
            mottle_n = lerp(m, (blot, "R"), (blot2, "R"), scalar(m, "Blot2Mix", 0.5, -600, -1200), -450, -1250)
        # (a chip where the fine noise and the broad one are both high: chips come in patches, not evenly. They gather
        # where a vehicle is knocked about, its nose, its track guards and its hatches, which the mesh marks by taking
        # its alpha down from a half toward nothing: there the paint gives way far more readily.)
        gather = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, times(m, (colour, "A"), -1.0, -900, -1950), 0.5, -750, -1950), 2.56, -600, -1950), -450, -1950)
        chipped = times(m, times(m, one_in(m, unreal.MaterialExpressionSaturate,
                                           times(m, plus(m, plus(m, times(m, (speck, "R"), plus(m, (blot, "G"), 0.5, -350, -1650), -200, -1700), scalar(m, "ChipAt", -0.78, -350, -1800), -50, -1750),
                                                         times(m, gather, scalar(m, "ChipGather", 0.3, -350, -1900), -200, -1900), 50, -1800),
                                                 scalar(m, "ChipSharp", 9.0, -50, -1850), 150, -1750), 300, -1750), metal, 450, -1750), wear, 600, -1750)
        # (and what faces the sky is paler than what faces the side: the light from above, and the dust that settles)
        skyward = node(m, unreal.MaterialExpressionComponentMask, -900, -2100, r=False, g=False, b=True, a=False)
        connect(posed_facing if crowd or walls else node(m, unreal.MaterialExpressionVertexNormalWS, -1100, -2100), "", skyward, "")
        lit_top = plus(m, 1.0, times(m, times(m, one_in(m, unreal.MaterialExpressionSaturate, skyward, -750, -2100), scalar(m, "TopLight", 0.26, -750, -2000), -600, -2050),
                                     times(m, metal, wear, -600, -2150), -450, -2100), -300, -2100)
        # (worn's patches have their own depth, "Patches", so the vehicles' mottle can be made deeper without the chips and
        # the paler top that "Wear" also drives: the art director, 25 Nov 19:24Z, wanted 14 to 20 of 255 between dark and
        # pale on a sunlit panel, about 0.80 to 1.20 of the paint, never over 24; held inside "PatchLeast" to "PatchMost")
        patches = scalar(m, "Patches", 0.0, 150, -1400) if worn else wear
        mottle = lerp(m, 1.0, plus(m, times(m, mottle_n, 0.42, -350, -1500), 0.8, -200, -1500),
                      times(m, patches, plus(m, times(m, metal, 0.5, 100, -1450), 0.5, 200, -1450), 300, -1450), 450, -1500)
        if worn:
            least = node(m, unreal.MaterialExpressionMax, 520, -1560)
            connect(mottle, "", least, "A")
            connect(scalar(m, "PatchLeast", 0.78, 380, -1620), "", least, "B")
            mottle = node(m, unreal.MaterialExpressionMin, 600, -1560)
            connect(least, "", mottle, "A")
            connect(scalar(m, "PatchMost", 1.22, 460, -1660), "", mottle, "B")
        weathered = times(m, times(m, tinted, mottle, 600, -900), lit_top, 700, -1000)
        tinted = lerp(m, weathered, vector(m, "ChipColour", (0.13, 0.125, 0.12, 1.0), 450, -1300), chipped, 750, -900)
        if not field:
            tinted = times(m, tinted, lerp(m, 1.0, vector(m, "WakeTone", (1.0, 1.0, 1.0, 1.0), 600, -1250), on_water, 800, -1200), 900, -950)
    if sway:
        tinted = times(m, tinted, wind_sheen(m, -900, 3200), 1000, -950)
        to_property(wind_sway(m, -900, 3600), "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    to_property(tinted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    if not air and wears:
        to_property(times(m, chipped, 0.85, 750, -700), "", unreal.MaterialProperty.MP_METALLIC)
    if not field:
        # (The art director, 19 November 2026: a rifleman seen with the sun behind him stood darker on his shaded side
        # than the shadow he threw on the ground. What is not painted metal, the cloth and the flesh of a figure, gives
        # back a little of its own colour on the side turned from the sun: "FigureFill". And the edge of it that is
        # turned to the sun catches the light when the sun stands behind it: a thin rim, whose strength is
        # "FigureSun"'s alpha. The way to the sun is "FigureSun"'s red, green and blue. Both are nothing unless C++
        # says so, which only the pieces' material does: the land, the towns and the woods are as they were. No light
        # is added to the scene and nothing throws a new shadow.)
        figure_sun = vector(m, "FigureSun", (0.0, 0.0, 1.0, 0.0), 900, -2600)
        facing = posed_facing if crowd or walls else node(m, unreal.MaterialExpressionVertexNormalWS, 900, -2400)
        to_sun = node(m, unreal.MaterialExpressionDotProduct, 1100, -2500)
        connect(facing, "", to_sun, "A")
        connect(figure_sun, "", to_sun, "B")
        eye_way = node(m, unreal.MaterialExpressionCameraVectorWS, 900, -2250)
        to_eye = node(m, unreal.MaterialExpressionDotProduct, 1100, -2300)
        connect(facing, "", to_eye, "A")
        connect(eye_way, "", to_eye, "B")
        sun_behind = node(m, unreal.MaterialExpressionDotProduct, 1100, -2150)
        connect(eye_way, "", sun_behind, "A")
        connect(figure_sun, "", sun_behind, "B")
        away = one_in(m, unreal.MaterialExpressionSaturate, plus(m, times(m, to_sun, -3.0, 1300, -2500), 0.4, 1450, -2500), 1600, -2500)
        edge = one_in(m, unreal.MaterialExpressionOneMinus, one_in(m, unreal.MaterialExpressionSaturate, to_eye, 1300, -2300), 1450, -2300)
        edge = times(m, times(m, edge, edge, 1600, -2300), edge, 1750, -2300)
        rim = times(m, times(m, edge, one_in(m, unreal.MaterialExpressionSaturate, to_sun, 1300, -2400), 1900, -2350),
                    times(m, one_in(m, unreal.MaterialExpressionSaturate, plus(m, times(m, sun_behind, -1.0, 1300, -2150), 0.3, 1450, -2150), 1600, -2150), (figure_sun, "A"), 1750, -2150), 2050, -2250)
        cloth = times(m, one_in(m, unreal.MaterialExpressionOneMinus, metal, 1300, -2700), one_in(m, unreal.MaterialExpressionOneMinus, on_water, 1300, -2800), 1450, -2750)
        given = times(m, times(m, tinted, cloth, 2050, -2600), plus(m, times(m, away, scalar(m, "FigureFill", 0.0, 1600, -2650), 1750, -2600), rim, 2200, -2450), 2350, -2500)
    if not air and not field:
        # (M_AirPaint wires its emissive below: this, and the sky's and the cloud's light on the aircraft)
        to_property(given, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    if not field:
        # Tooth: the engine's paper bump, laid flat and faded in by a strength.
        paper = unreal.load_asset("/Engine/EngineMaterials/PaperNormal")
        bump = node(m, unreal.MaterialExpressionTextureSample, -1100, 950, texture=paper, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        connect(world_uv(m, "ToothTiling", 0.021, -1800, 950), "", bump, "UVs")
        flat = node(m, unreal.MaterialExpressionConstant3Vector, -1100, 1200, constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0))
        tooth = node(m, unreal.MaterialExpressionLinearInterpolate, -650, 1000)
        connect(flat, "", tooth, "A")
        connect(bump, "RGB", tooth, "B")
        connect(scalar(m, "Tooth", 0.35, -850, 1250), "", tooth, "Alpha")
    # (a posed man: his facing as posed, in the world; the men's ink has no tooth. A building's: as its stones and boards lean)
    if crowd or walls:
        to_property(posed_facing, "", unreal.MaterialProperty.MP_NORMAL)
    elif not field:
        to_property(tooth, "", unreal.MaterialProperty.MP_NORMAL)

    # (bare metal is smoother than paint: the lamp glints on the chips)
    rough = scalar(m, "Roughness", 0.9, -450, 200)
    if wears:
        rough = lerp(m, rough, 0.34, chipped, -250, 200)
    if alpha_rough:
        # (each paint's own roughness from the mesh's alpha; a point left whole keeps "Roughness")
        whole = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, (colour, "A"), -0.996, -450, 440), 1000.0, -300, 440), -150, 440)
        rough = lerp(m, (colour, "A"), rough, whole, 0, 400)
    if worn:
        # (the mottle is 1 where the paint is as painted, under 1 where it is darker, over 1 where paler: the roughness
        # moves with it, so a dark oily patch has a little sheen and a pale dusty one none, and stays within 0 to 1)
        rough = one_in(m, unreal.MaterialExpressionSaturate,
                       plus(m, rough, times(m, plus(m, mottle, -1.0, -250, 320), scalar(m, "WearRough", 1.3, -250, 380), -100, 340), 0, 260), 150, 260)
    if walls:  # (a slate, a glazed tile and cut stone are smoother than daub)
        rough = times(m, rough, dull, 150, 200)
    if not air:
        # (M_AirPaint wires its own roughness and specular below; the ground's roughness above is left unwired there)
        to_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
        to_property(scalar(m, "Specular", 0.25, -450, 300), "", unreal.MaterialProperty.MP_SPECULAR)
    if air:
        # M_AirPaint (rows flyB17Sheen and flyMustangMetal): an aircraft's own finish a point, carried in the mesh's first
        # texture coordinate by Battle/AirSheen (U: how far below 0.9 her roughness is; V: her metal). U = V = 0 is the
        # ink's own Roughness and Specular exactly, as M_MapSurface gives them. The sums are AirSheen::Law's;
        # air_metal_test reads this block's names and defaults (keep each scalar(...) on one line) and
        # air_metal_material.py runs it on plain numbers against the law. "SheenEdge" is the game's stale-asset sentinel
        # for the finish and "FillEdition" for the fill (it reads the asset's defaults against AirSheen's): whoever changes
        # these nodes changes that default and AirSheen's number with it, or a Mac that keeps an older M_AirPaint is not
        # told. A material that saves but does not compile is not caught by them: the content build's log says so.
        rough_ink = scalar(m, "Roughness", 0.9, -450, 200)
        spec_ink = scalar(m, "Specular", 0.25, -450, 300)
        carried = node(m, unreal.MaterialExpressionTextureCoordinate, -1500, 1500)
        depth = node_from(m, unreal.MaterialExpressionComponentMask, carried, -1300, 1450, r=True, g=False, b=False, a=False)
        bare = node_from(m, unreal.MaterialExpressionComponentMask, carried, -1300, 1600, r=False, g=True, b=False, a=False)
        on = one_in(m, unreal.MaterialExpressionSaturate, times(m, depth, scalar(m, "SheenEdge", 20.0, -1300, 1700), -1150, 1700), -1000, 1700)
        own = plus(m, times(m, depth, -1.0, -1150, 1450), 0.9, -1000, 1450)
        mixed = lerp(m, rough_ink, own, times(m, on, scalar(m, "SheenGain", 1.0, -1000, 1800), -850, 1750), -700, 1500)
        glass = one_in(m, unreal.MaterialExpressionSaturate,
                       times(m, plus(m, plus(m, depth, -0.9, -1000, 1950), scalar(m, "SheenGlassBelow", 0.12, -1150, 2000), -850, 1950), 20.0, -700, 1950), -550, 1950)
        floor = times(m, times(m, scalar(m, "SheenFloor", 0.45, -700, 2100), on, -550, 2100),
                      one_in(m, unreal.MaterialExpressionOneMinus, glass, -400, 1950), -400, 2100)
        rough = node(m, unreal.MaterialExpressionMax, -250, 1600)
        _feed(m, rough, "A", mixed)
        _feed(m, rough, "B", floor)
        spec = lerp(m, spec_ink, scalar(m, "SheenSpec", 0.25, -550, 2250), on, -250, 2250)
        # (metal only from SheenMetalFrom up, 0.5 (the art director, 27 November 00:16Z: metal on true fittings only): a
        # point at 0.45 carries none, one at 0.55 all of its own; the B-17's sheen file itself holds metal on her fittings
        # alone, so no rivet, seam or paint point of hers carries any: air_metal_test counts them)
        fitting = one_in(m, unreal.MaterialExpressionSaturate,
                         times(m, plus(m, bare, times(m, scalar(m, "SheenMetalFrom", 0.5, -1150, 2550), -1.0, -1000, 2550), -850, 2500), 20.0, -700, 2500), -550, 2500)
        metal = times(m, times(m, one_in(m, unreal.MaterialExpressionSaturate, times(m, bare, scalar(m, "SheenMetal", 1.0, -1000, 2400), -850, 2400), -700, 2400),
                               fitting, -550, 2450), on, -400, 2400)
        # THE GLARE GUARD: where a low sun mirrors in her skin, her finish goes back to the ink's, the one the art director
        # passed (no sand, 22 November). "SheenSun" is the way to the sun, set by C++ as M_DeckShade's "SunWay" is; its
        # default (0,0,0) makes the mirror term 0. The grazing term is off unless "SheenGraze" is set.
        sun = vector(m, "SheenSun", (0.0, 0.0, 0.0, 0.0), -1500, 2600)
        facing = node(m, unreal.MaterialExpressionVertexNormalWS, -1500, 2750)
        eye = node(m, unreal.MaterialExpressionCameraVectorWS, -1500, 2900)
        n_dot_s = node(m, unreal.MaterialExpressionDotProduct, -1300, 2650)
        connect(facing, "", n_dot_s, "A")
        connect(sun, "", n_dot_s, "B")
        mirror_way = plus(m, times(m, facing, times(m, n_dot_s, 2.0, -1150, 2650), -1000, 2700), times(m, sun, -1.0, -1150, 2600), -850, 2650)
        mirror = node(m, unreal.MaterialExpressionDotProduct, -700, 2700)
        connect(eye, "", mirror, "A")
        connect(mirror_way, "", mirror, "B")
        n_dot_v = node(m, unreal.MaterialExpressionDotProduct, -1300, 2850)
        connect(facing, "", n_dot_v, "A")
        connect(eye, "", n_dot_v, "B")
        sun_up = node_from(m, unreal.MaterialExpressionComponentMask, sun, -1300, 3000, r=False, g=False, b=True, a=False)
        low = one_in(m, unreal.MaterialExpressionSaturate,
                     times(m, plus(m, times(m, sun_up, -1.0, -1150, 3000), scalar(m, "SheenLowSun", 0.5, -1150, 3100), -1000, 3000), 4.1667, -850, 3000), -700, 3000)
        glare = times(m, one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, mirror, -0.9, -550, 2700), 10.0, -400, 2700), -250, 2700),
                      scalar(m, "SheenGlare", 1.0, -400, 2620), -100, 2700)
        graze = times(m, one_in(m, unreal.MaterialExpressionOneMinus,
                                one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, n_dot_v, -0.15, -1150, 2850), 4.0, -1000, 2850), -850, 2850), -700, 2850),
                      scalar(m, "SheenGraze", 0.0, -700, 2950), -550, 2850)
        worst = node(m, unreal.MaterialExpressionMax, -250, 2800)
        _feed(m, worst, "A", glare)
        _feed(m, worst, "B", graze)
        guard = one_in(m, unreal.MaterialExpressionSaturate, times(m, worst, low, -100, 2850), 50, 2900)
        rough = lerp(m, rough, rough_ink, guard, 350, 1700)
        spec = lerp(m, spec, spec_ink, guard, 350, 2250)
        metal = lerp(m, metal, 0.0, guard, 350, 2400)
        # (the worn paint's chips, with the row flyPlaneWorn's "Wear" set: bare aluminium, smoother, as M_MapSurface's)
        to_property(lerp(m, rough, 0.34, chipped, 500, 1600), "", unreal.MaterialProperty.MP_ROUGHNESS)
        to_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
        metal_any = node(m, unreal.MaterialExpressionMax, 500, 2400)
        _feed(m, metal_any, "A", metal)
        _feed(m, metal_any, "B", times(m, chipped, 0.85, 350, 2500))
        to_property(metal_any, "", unreal.MaterialProperty.MP_METALLIC)
        # THE FILL (row flySkyFill, AIR-SCENE item 102): the light of the sky over her and of the cloud deck, sea or
        # ground under her, as two even halves of the world split at her horizon: "FillSky" the radiance of the half
        # above, "FillBelow" of the half below (linear colour, in the scene's own units: C++ sets them from the key's
        # strength and the day's weather, AirSheen::FillOf). A face of her paint turned up gives back its colour times
        # FillSky, turned down times FillBelow, a side half of each (the exact light of two even half-worlds on a face,
        # (1 + up) / 2 of the one above); on the side the sun lights, FillSun's alpha holds a share of it back, so a
        # sunlit side stays as the art director passed it. Bare metal gives back no colour of its own: it mirrors the same
        # two halves in its own colour, by the way it reflects the eye (FillMirror). Both nothing by default.
        # "FillEdition" is the fill's stale-asset sentinel, never set by the game.
        fill_sky = vector(m, "FillSky", (0.0, 0.0, 0.0, 0.0), 300, 3200)
        fill_below = vector(m, "FillBelow", (0.0, 0.0, 0.0, 0.0), 300, 3350)
        fill_sun = vector(m, "FillSun", (0.0, 0.0, 0.0, 0.0), 300, 3500)
        face_up = node_from(m, unreal.MaterialExpressionComponentMask, facing, 450, 3200, r=False, g=False, b=True, a=False)
        face_half = plus(m, times(m, face_up, 0.5, 600, 3200), 0.5, 750, 3200)
        lit_round = lerp(m, fill_below, fill_sky, face_half, 900, 3250)
        n_dot_fill = node(m, unreal.MaterialExpressionDotProduct, 450, 3500)
        connect(facing, "", n_dot_fill, "A")
        connect(fill_sun, "", n_dot_fill, "B")
        held = one_in(m, unreal.MaterialExpressionOneMinus,
                      times(m, one_in(m, unreal.MaterialExpressionSaturate, times(m, n_dot_fill, 2.0, 600, 3500), 750, 3500), (fill_sun, "A"), 900, 3500), 1050, 3500)
        no_metal = one_in(m, unreal.MaterialExpressionOneMinus, metal_any, 650, 2450)
        diffuse_fill = times(m, times(m, times(m, tinted, lit_round, 1100, 3250), held, 1250, 3300), no_metal, 1400, 3300)
        # (the mirror: the eye's way reflected about her facing, 2 (N.E) N - E, and which half of the world it meets)
        e_twice = times(m, facing, times(m, n_dot_v, 2.0, 450, 3800), 600, 3800)
        mirrored = node(m, unreal.MaterialExpressionSubtract, 750, 3800)
        connect(e_twice, "", mirrored, "A")
        connect(eye, "", mirrored, "B")
        mirror_up = node_from(m, unreal.MaterialExpressionComponentMask, mirrored, 900, 3800, r=False, g=False, b=True, a=False)
        mirror_half = one_in(m, unreal.MaterialExpressionSaturate, plus(m, times(m, mirror_up, 0.5, 1050, 3800), 0.5, 1200, 3800), 1350, 3800)
        seen_round = lerp(m, fill_below, fill_sky, mirror_half, 1500, 3700)
        mirror_fill = times(m, times(m, times(m, tinted, seen_round, 1650, 3700), metal_any, 1800, 3750), scalar(m, "FillMirror", 1.0, 1650, 3850), 1950, 3750)
        # (the fill times "FillEdition", 1, the sentinel: wired, so that the asset keeps it)
        sky_fill = times(m, plus(m, diffuse_fill, mirror_fill, 2100, 3300), scalar(m, "FillEdition", 1.0, 2100, 3450), 2250, 3300)
        to_property(sky_fill if field else plus(m, given, sky_fill, 2400, 3000), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


def build_solid():
    """Pieces, the table and its fittings: one plain colour, set from C++. Glow keeps a banner readable when it is in shadow."""
    m = new_material("M_Solid")
    m.set_editor_property("used_with_instanced_static_meshes", True)
    colour = vector(m, "Color", (0.5, 0.5, 0.5, 1.0), -650, 0)
    to_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
    glow = node(m, unreal.MaterialExpressionMultiply, -350, 450)
    connect(colour, "", glow, "A")
    connect(scalar(m, "Glow", 0.0, -650, 500), "", glow, "B")
    to_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(scalar(m, "Roughness", 0.5, -650, 250), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(scalar(m, "Metallic", 0.0, -650, 350), "", unreal.MaterialProperty.MP_METALLIC)
    finish(m)


def build_highlight():
    """The glow over a territory under the pointer or picked: light that is not shaded, see-through by the mesh's own alpha."""
    m = new_material("M_Highlight")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    colour = mel.create_material_expression(m, unreal.MaterialExpressionVertexColor, -700, 0)
    glow = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -450, 0)
    mel.connect_material_expressions(colour, "", glow, "A")
    mel.connect_material_expressions(scalar(m, "Brightness", 1.6, -700, 200), "", glow, "B")
    # (a tint, white unless C++ says otherwise: the province lines go blue-grey by moonlight)
    tinted = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, 0)
    mel.connect_material_expressions(glow, "", tinted, "A")
    mel.connect_material_expressions(vector(m, "Tint", (1.0, 1.0, 1.0, 1.0), -450, -160), "", tinted, "B")
    mel.connect_material_property(tinted, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # (the inked lines of the map use this too, with "Opacity" turned down as the eye rises)
    faded = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -450, 200)
    mel.connect_material_expressions(colour, "A", faded, "A")
    mel.connect_material_expressions(scalar(m, "Opacity", 1.0, -700, 320), "", faded, "B")
    mel.connect_material_property(faded, "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def build_screw_haze():
    """AN AIRSCREW TURNING, ON THE AIR BATTLE'S COPIES (release 2, the Battle rules card's "Turning airscrews", rule
    flyPropSpin; Brian, 26 November 2026 04:00Z: "the b-17 propellers didnt look like they were spinning"). M_Highlight's
    look, light that is not shaded and see-through by the mesh's own alpha, made usable on instanced meshes: past 300 m
    each aircraft is a copy in its shape's instanced mesh, and M_Highlight is not flagged for them, so the engine would
    draw its default material there. A material of its own so that the map's M_Highlight is left as it is. Without it
    the air battle takes the still blades out past 300 m and draws no haze, said once."""
    m = new_material("M_ScrewHaze")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    colour = mel.create_material_expression(m, unreal.MaterialExpressionVertexColor, -700, 0)
    glow = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -450, 0)
    connect(colour, "", glow, "A")
    connect(scalar(m, "Brightness", 1.0, -700, 200), "", glow, "B")
    to_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(colour, "A", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def build_screw_haze_or_tell():
    """M_ScrewHaze is the air battle's turning airscrews' alone, and the battle draws no far haze without it: whatever
    goes wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_screw_haze()
    except Exception:
        unreal.log_error("Theater Command: M_ScrewHaze was not built (no far airscrew haze):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_ScrewHaze"):
                eal.delete_asset(f"{MATERIALS}/M_ScrewHaze")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_ScrewHaze could not be removed:\n" + traceback.format_exc())


def build_cloud():
    """THE AIR BATTLES' CLOUDS (the art director's brief, item 4, 20 November 2026: torn fragments with crisp sunlit
    rims in place of soft discs). Each puff is one shape from the sheet the game paints when a battle opens
    ("Sheet", AirSky::MakeFragments): its first texture coordinate is the place on the sheet, its second how far the
    sun is behind the eye (the first part) or ahead of it (the second). The sheet holds plain numbers, each half the
    share of the cloud's light: red with the sun to one side, green with it behind the eye, blue with it ahead (thin
    edges bright), alpha how much cloud there is. The mesh's colour is the cloud's own paint, its alpha how much of
    the puff is shown. Light of its own, see-through, seen from both sides."""
    m = new_material("M_Cloud")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    sheet = picture(m, "Sheet", None, -1100, 0, numbers=True)
    sun = node(m, unreal.MaterialExpressionTextureCoordinate, -1300, 400, coordinate_index=1)
    behind = node_from(m, unreal.MaterialExpressionComponentMask, sun, -1100, 400, r=True, g=False, b=False, a=False)
    ahead = node_from(m, unreal.MaterialExpressionComponentMask, sun, -1100, 520, r=False, g=True, b=False, a=False)

    def less(a, b, x, y):
        n = node(m, unreal.MaterialExpressionSubtract, x, y)
        _feed(m, n, "A", a)
        _feed(m, n, "B", b)
        return n

    # light = 2 (side + (front - side) behind + (back - side) ahead)
    toward = times(m, less((sheet, "G"), (sheet, "R"), -850, 200), behind, -650, 250)
    against = times(m, less((sheet, "B"), (sheet, "R"), -850, 450), ahead, -650, 450)
    light = times(m, plus(m, plus(m, (sheet, "R"), toward, -450, 150), against, -300, 250), 2.0, -150, 250)
    colour = node(m, unreal.MaterialExpressionVertexColor, -700, -300)
    lit = times(m, times(m, colour, light, -150, -200), scalar(m, "Brightness", 1.3, -350, -100), 50, -200)
    tinted = times(m, lit, vector(m, "Tint", (1.0, 1.0, 1.0, 1.0), -150, -400), 250, -250)
    to_property(tinted, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    shown = times(m, times(m, (colour, "A"), (sheet, "A"), -450, 650), scalar(m, "Opacity", 1.0, -450, 780), -250, 650)
    to_property(one_in(m, unreal.MaterialExpressionSaturate, shown, -50, 650), "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def build_hit_mark():
    """A STRIKE ON AN AIRCRAFT (Brian, 22 November 2026: "if a plane gets hit make sure the bullet holes and damage
    shows on the wing or fuselage"): a deferred decal the air battle lays where rounds struck an aircraft that is near
    the eye, carried with it. Across the decal, from its middle: the hole, black; a narrow lip of torn skin, bare metal
    that shines; and soot blown back over the paint, thinning to nothing at the decal's edge. The edges are ragged
    (the engine's own noise), so no two strikes look stamped. "Hole" is the hole's share of the decal's half width
    (a rifle round's small, a cannon shell's or a flak splinter's tear large); "Soot" how dark the soot lies; "Ragged"
    how torn the edges are. The C++ turns each decal its own way about the strike."""
    m = new_material("M_HitMark")
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    try:
        m.set_editor_property("decal_blend_mode", unreal.DecalBlendMode.DBM_TRANSLUCENT)
    except Exception:
        pass  # (newer engines take the decal's blend from the blend mode and the outputs connected)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1600, 0)
    middle = node(m, unreal.MaterialExpressionConstant2Vector, -1600, 150, r=0.5, g=0.5)
    out = node(m, unreal.MaterialExpressionDistance, -1400, 0)
    connect(uv, "", out, "A")
    connect(middle, "", out, "B")
    # (0 at the strike, 1 at the decal's edge; pushed in and out by the noise, two sizes of it)
    noise = unreal.load_asset("/Engine/MapTemplates/TilingNoise05")
    coarse = node(m, unreal.MaterialExpressionTextureSample, -1400, 300, texture=noise, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    connect(times(m, uv, 0.9, -1600, 300), "", coarse, "UVs")
    fine = node(m, unreal.MaterialExpressionTextureSample, -1400, 550, texture=noise, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    connect(times(m, uv, 3.1, -1600, 550), "", fine, "UVs")
    tear = plus(m, plus(m, (coarse, "R"), times(m, (fine, "R"), 0.5, -1200, 550), -1050, 400), -0.75, -900, 400)
    ragged = times(m, tear, scalar(m, "Ragged", 0.45, -900, 520), -750, 400)
    # (a shell's tear torn out in points, its petals of skin bent back: "Star" how far they reach out past the hole, 0 a
    # round hole. Five points, turned and pushed about by the noise so no two tears are alike; the art director on
    # a1acb552's frames, 22 November 2026, "a 20 mm hit: a 15-25 cm star-shaped tear")
    off = plus(m, uv, -0.5, -1600, 800)
    off_x = node_from(m, unreal.MaterialExpressionComponentMask, off, -1450, 760, r=True, g=False, b=False, a=False)
    off_y = node_from(m, unreal.MaterialExpressionComponentMask, off, -1450, 860, r=False, g=True, b=False, a=False)
    turn = node(m, unreal.MaterialExpressionArctangent2, -1300, 800)
    _feed(m, turn, "Y", off_y)
    _feed(m, turn, "X", off_x)
    points = node_from(m, unreal.MaterialExpressionCosine, plus(m, times(m, turn, 0.7958, -1150, 800), times(m, (coarse, "G"), 0.6, -1150, 900), -1000, 850), -850, 850, period=1.0)
    petal = plus(m, times(m, points, 0.5, -700, 850), 0.5, -550, 850)
    star = times(m, times(m, times(m, petal, petal, -400, 850), scalar(m, "Star", 0.0, -400, 950), -250, 900), -0.6, -100, 900)
    r = plus(m, plus(m, times(m, out, 2.0, -1200, 0), ragged, -600, 0), star, -450, 0)
    hole_at = scalar(m, "Hole", 0.3, -600, 200)
    # The hole: black where r is inside it, its edge a little soft.
    hole = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, hole_at, times(m, r, -1.0, -450, 100), -300, 150), 24.0, -150, 150), 0, 150)
    # The lip: torn skin bent out round the hole, half as wide again as the hole.
    lip_at = times(m, hole_at, 1.55, -450, 300)
    lip = times(m, one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, lip_at, times(m, r, -1.0, -450, 400), -300, 350), 16.0, -150, 350), 0, 350),
                one_in(m, unreal.MaterialExpressionOneMinus, hole, 0, 450), 150, 400)
    # The soot: darkest at the lip, gone at the edge.
    left = one_in(m, unreal.MaterialExpressionSaturate, plus(m, 1.0, times(m, r, -1.0, -450, 600), -300, 600), -150, 600)
    soot = times(m, times(m, left, left, 0, 600), scalar(m, "Soot", 0.85, 0, 700), 150, 650)
    opacity = one_in(m, unreal.MaterialExpressionSaturate, plus(m, plus(m, hole, lip, 300, 300), soot, 450, 450), 600, 450)
    soot_colour = vector(m, "SootColour", (0.018, 0.016, 0.014, 1.0), 300, -300)
    metal_colour = vector(m, "MetalColour", (0.5, 0.51, 0.52, 1.0), 300, -150)
    hole_colour = vector(m, "HoleColour", (0.004, 0.004, 0.004, 1.0), 300, 0)
    colour = lerp(m, lerp(m, soot_colour, metal_colour, lip, 500, -200), hole_colour, hole, 700, -100)
    to_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
    to_property(times(m, lip, 0.9, 700, 100), "", unreal.MaterialProperty.MP_METALLIC)
    to_property(lerp(m, 0.92, 0.3, lip, 700, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def build_deck_shade():
    """THE DECK'S SHADE (the art director, 20 November 2026 22:37Z: under a broken deck the ground and the sea darker
    and flat, sunlit patches where the sun comes through its holes, about 5 km down-sun of each with Bremen's 13 degree
    sun; under an overcast all of it flat, shadowless grey). A light function on the battle's sun: each lit point is
    read up the sun's way to where that ray crosses the deck's middle ("DeckZ"), and the picture the game paints
    ("Shade", AirSky::ShadeOf, laid over the sky's square "Origin" to "Period", repeating) says how much of the sun
    comes through there; over the deck's tops ("DeckTop", faded over "Fade") the whole sun. "SunWay" is the way to the
    sun, never lower than 0.05 up. Lengths in the world's own units."""
    m = new_material("M_DeckShade")
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    position = node(m, unreal.MaterialExpressionWorldPosition, -2000, 0)
    flat = node_from(m, unreal.MaterialExpressionComponentMask, position, -1800, 0, r=True, g=True, b=False, a=False)
    high = node_from(m, unreal.MaterialExpressionComponentMask, position, -1800, 200, r=False, g=False, b=True, a=False)
    sun = vector(m, "SunWay", (0.0, 0.0, 1.0, 0.0), -2000, 400)
    sun_flat = node_from(m, unreal.MaterialExpressionComponentMask, sun, -1800, 400, r=True, g=True, b=False, a=False)
    sun_up = node_from(m, unreal.MaterialExpressionComponentMask, sun, -1800, 520, r=False, g=False, b=True, a=False)
    below = node(m, unreal.MaterialExpressionSubtract, -1600, 250)
    _feed(m, below, "A", scalar(m, "DeckZ", 140000.0, -1800, 300))
    _feed(m, below, "B", high)
    along = node(m, unreal.MaterialExpressionDivide, -1400, 300)
    _feed(m, along, "A", below)
    _feed(m, along, "B", sun_up)
    ahead = node(m, unreal.MaterialExpressionMax, -1250, 300)
    _feed(m, ahead, "A", along)
    _feed(m, ahead, "B", 0.0)
    crossed = plus(m, flat, times(m, sun_flat, ahead, -1100, 400), -950, 100)
    origin = node_from(m, unreal.MaterialExpressionComponentMask, vector(m, "Origin", (0.0, 0.0, 0.0, 0.0), -1100, 600), -950, 600,
                       r=True, g=True, b=False, a=False)
    off = node(m, unreal.MaterialExpressionSubtract, -800, 200)
    _feed(m, off, "A", crossed)
    _feed(m, off, "B", origin)
    uv = node(m, unreal.MaterialExpressionDivide, -650, 200)
    _feed(m, uv, "A", off)
    _feed(m, uv, "B", scalar(m, "Period", 4400000.0, -800, 400))
    shade = picture(m, "Shade", uv, -450, 200, numbers=True)
    # (over the tops: (high - (top - fade)) / fade, held to 0..1)
    fade = scalar(m, "Fade", 10000.0, -1100, 900)
    rise = node(m, unreal.MaterialExpressionSubtract, -650, 600)
    _feed(m, rise, "A", high)
    _feed(m, rise, "B", plus(m, scalar(m, "DeckTop", 200000.0, -950, 800), times(m, fade, -1.0, -950, 900), -800, 800))
    over_by = node(m, unreal.MaterialExpressionDivide, -500, 600)
    _feed(m, over_by, "A", rise)
    _feed(m, over_by, "B", fade)
    over = one_in(m, unreal.MaterialExpressionSaturate, over_by, -350, 600)
    light = lerp(m, (shade, "R"), 1.0, over, -200, 300)
    to_property(light, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


def build_stage_sea(name="M_StageSea", sky=True, shored=True, caps=True):
    """THE AIR BATTLE'S SEA (Brian, 21 November 2026 05:53Z: "make the water more detailed in the pearl harbor air
    battle scene"). The stage's sea (AirStage::BuildSea, and the shallows and reef over it) keeps its colour from the
    mesh, the deep paint and its long patches, and over it a surface that moves: the ripples picture the game paints
    ("Ripples", CampaignTextures::MakeWaterBumps: two sets of slopes, red-green and blue-alpha, four sizes in each)
    read six times, at three sizes (a swell, a chop and ripples), each twice at its own heading off the wind, all
    travelling downwind at the speed of their waves, so that the sun breaks into glitter that moves and nothing is
    seen to slide or repeat. Each read is a vector the game sets ("SwellA" ... "RippleB"): red and green its heading
    over its length in the world's units, blue how many of its lengths it travels a second, alpha how much it leans
    the water. Far off ("FarDepth") the waves fold into a rougher, broader sun path instead of shimmering. Over it the
    wind's gusts roughen the chop in long patches and leave glassy slicks between ("Gusts", from the waves picture
    the game paints, "Waves", CampaignTextures::MakeWaves); whitecaps break and leave their foam on the open sea
    ("FoamA", "FoamB", from the whitecaps' picture, "Foam", SeaFace::MakeFoam); and the shore's picture ("Shore",
    SeaFace::MakeShore) keeps a harbour, a loch or a lagoon calm and greener, the sea under a lee shore quiet for a
    few kilometres, and breaks the surf along an open reef (the art director's notes on v2, 21 November 07:20Z).

    Waste, 26 December 2026 (tc.Speed.PlainSea, Battle/PlainSea.h): the same sea without the parts that come to nothing
    where it is laid, as materials of their own, so that the chip does not work them out at every point of the water.
    Nothing else differs: what stands between them is the same nodes with the same numbers.
      sky=False     without the sky it mirrors: an air battle's sea, whose "SkyReflect" is 0;
      shored=False  without the shore's picture and all it does (surf, harbour, reef, coral, the lee and the calm): a sea
                    with no land in it, whose picture is one point of open sea (SeaFace::Shore: 1, 1, 1, 0);
      caps=False    without the whitecaps: water that lies past "FoamFadeFrom" + "FoamFadeSpan" and past "FoamNear" +
                    "FoamSpan" at every one of its points.
    Tools/plain_sea/run.sh works all of them out side by side and holds them to the whole one's numbers."""
    m = new_material(name)
    m.set_editor_property("tangent_space_normal", False)  # (the waves are summed in the world's own frame)
    MASK, DOT, SAT = unreal.MaterialExpressionComponentMask, unreal.MaterialExpressionDotProduct, unreal.MaterialExpressionSaturate
    colour = node(m, unreal.MaterialExpressionVertexColor, -900, -400)
    to_linear = node(m, unreal.MaterialExpressionPower, -700, -400, const_exponent=2.2)
    connect(colour, "", to_linear, "Base")
    position = node(m, unreal.MaterialExpressionWorldPosition, -4000, 0)
    flat = node_from(m, MASK, position, -3800, 0, r=True, g=True, b=False, a=False)
    clock = node(m, unreal.MaterialExpressionTime, -4000, 200)

    def read(name, first, second, y):
        """One read of the picture: its slopes, turned from the picture's frame into the world's and weighted."""
        p = vector(m, name, (0.0001, 0.0, 0.0, 0.0), -3800, y)
        way = node_from(m, MASK, p, -3600, y, r=True, g=True, b=False, a=False)
        rate = node_from(m, MASK, p, -3600, y + 80, r=False, g=False, b=True, a=False)
        # (alpha from the vector's RGBA pin: its first pin, RGB, holds only three, and a mask of its alpha fails on Metal)
        weight = node_from(m, MASK, (p, "RGBA"), -3600, y + 160, r=False, g=False, b=False, a=True)
        across = pair(m, times(m, node_from(m, MASK, p, -3600, y + 240, r=False, g=True, b=False, a=False), -1.0, -3450, y + 240),
                      node_from(m, MASK, p, -3600, y + 320, r=True, g=False, b=False, a=False), -3300, y + 280)
        u = node(m, DOT, -3300, y)
        connect(flat, "", u, "A")
        connect(way, "", u, "B")
        v = node(m, DOT, -3300, y + 140)
        connect(flat, "", v, "A")
        connect(across, "", v, "B")
        # (downwind: the picture read where the water was rate x time lengths upwind)
        gone = plus(m, u, times(m, times(m, clock, rate, -3150, y + 60), -1.0, -3000, y + 60), -2850, y)
        sample = picture(m, "Ripples", pair(m, gone, v, -2700, y), -2550, y, numbers=True)
        lean = leaning(m, sample, first, second, -2300, y)
        along = one_in(m, unreal.MaterialExpressionNormalize, way, -2300, y + 200)
        aside = one_in(m, unreal.MaterialExpressionNormalize, across, -2300, y + 280)
        turned = plus(m, times(m, along, node_from(m, MASK, lean, -1900, y, r=True, g=False, b=False, a=False), -1750, y),
                      times(m, aside, node_from(m, MASK, lean, -1900, y + 120, r=False, g=True, b=False, a=False), -1750, y + 120), -1600, y + 60)
        return times(m, turned, weight, -1450, y + 60)

    def slid(name, y):
        """Where to read a picture laid along a vector the game sets (as read's), sliding downwind."""
        p = vector(m, name, (0.0001, 0.0, 0.0, 0.0), -3800, y)
        way = node_from(m, MASK, p, -3600, y, r=True, g=True, b=False, a=False)
        across = pair(m, times(m, node_from(m, MASK, p, -3600, y + 240, r=False, g=True, b=False, a=False), -1.0, -3450, y + 240),
                      node_from(m, MASK, p, -3600, y + 320, r=True, g=False, b=False, a=False), -3300, y + 280)
        u = node(m, DOT, -3300, y)
        connect(flat, "", u, "A")
        connect(way, "", u, "B")
        v = node(m, DOT, -3300, y + 140)
        connect(flat, "", v, "A")
        connect(across, "", v, "B")
        rate = node_from(m, MASK, p, -3600, y + 80, r=False, g=False, b=True, a=False)
        gone = plus(m, u, times(m, times(m, clock, rate, -3150, y + 60), -1.0, -3000, y + 60), -2850, y)
        return pair(m, gone, v, -2700, y), node_from(m, MASK, (p, "RGBA"), -3600, y + 160, r=False, g=False, b=False, a=True)

    def comp(source, channel, x, y):
        """One number of a vector or a picture's four (read from the RGBA pin: the first pin, RGB, holds only three)."""
        return node_from(m, MASK, (source, "RGBA"), x, y, r=channel == "R", g=channel == "G", b=channel == "B", a=channel == "A")

    swell = plus(m, read("SwellA", "R", "G", 0), read("SwellB", "B", "A", 500), -1250, 250)
    chop = plus(m, read("ChopA", "R", "G", 1000), read("ChopB", "B", "A", 1500), -1250, 1250)
    ripples = plus(m, read("RippleA", "R", "G", 2000), read("RippleB", "B", "A", 2500), -1250, 2250)
    # THE SHORE (Battle/SeaFace, MakeShore; the art director, 07:20Z: "calm should follow the shore"). A picture the
    # game works out from the stage's land and reef and lays over it ("Shore"; where each point of the sea and the
    # shallows falls on it is the mesh's own first texture coordinate, worked out by the game in doubles: placed from
    # the world's position here, it missed Pearl Harbor on the Mac): red how far the water lies from the edge (0.5 at
    # it, 1/1000 a metre), green how much of the whitecaps the trade wind's fetch raises there, blue how open it lies
    # to the ocean, alpha how closely it is shut in. A harbour, a loch or a lagoon keeps only its cat's-paws and
    # ripples; under a lee shore the swell is low and the whitecaps few for some kilometres; the surf breaks along an
    # open reef or shore.
    if shored:
        shore = picture(m, "Shore", node(m, unreal.MaterialExpressionTextureCoordinate, -3200, 7100, coordinate_index=0), -3000, 7100, numbers=True)
        edge = times(m, plus(m, (shore, "R"), -0.5, -2750, 7000), 1000.0, -2600, 7000)
        shut = comp(shore, "A", -2750, 7300)
        calm = one_in(m, unreal.MaterialExpressionOneMinus, shut, -2600, 7300)
        fetched = times(m, (shore, "G"), calm, -2450, 7200)
    # Cat's-paws and slicks: the wind's gusts roughen the water in patches some hundreds of metres across and drawn
    # out three to five times as long along the wind ("Gusts": the waves picture's slow unevenness, alpha, read
    # along the wind by "Gusts" and across it by "GustsAcross"; Gusts' alpha how much they vary, 0 none). In a gust
    # the chop leans more, the water is rougher and a little darker; a slick lies glassy and a little lighter, which
    # carries from high up.
    gusts = vector(m, "Gusts", (0.0001, 0.0, 0.0, 0.0), -3800, 4600)
    gust_u = node(m, DOT, -3500, 4600)
    connect(flat, "", gust_u, "A")
    connect(node_from(m, MASK, gusts, -3650, 4600, r=True, g=True, b=False, a=False), "", gust_u, "B")
    gust_gone = plus(m, gust_u, times(m, times(m, clock, comp(gusts, "B", -3650, 4700), -3350, 4700), -1.0, -3200, 4700), -3050, 4600)
    gust_v = node(m, DOT, -3500, 4850)
    connect(flat, "", gust_v, "A")
    connect(node_from(m, MASK, vector(m, "GustsAcross", (0.0, 0.0001, 0.0, 0.0), -3800, 4850), -3650, 4850, r=True, g=True, b=False, a=False), "", gust_v, "B")
    gust_read = picture(m, "Waves", pair(m, gust_gone, gust_v, -2900, 4700), -2700, 4700, numbers=True)
    # (their edges broken into fingers some 50 to 200 m across, riding with them: "GustFingers", the same unevenness
    # 600 m to it, its alpha how much; the art director on v3, 08:07Z: "so they read as wind on water")
    fingers_uv, fingers_amount = slid("GustFingers", 3900)
    fingers = times(m, plus(m, (picture(m, "Waves", fingers_uv, -2550, 3900, numbers=True), "A"), -0.5, -2350, 3900), fingers_amount, -2200, 3900)
    gusting = plus(m, (gust_read, "A"), fingers, -2550, 4600)
    # (with none, every patch as the usual one)
    gust = lerp(m, 0.65, one_in(m, SAT, plus(m, times(m, gusting, 1.6, -2450, 4600), -0.15, -2300, 4600), -2150, 4600), comp(gusts, "A", -2300, 4750), -2000, 4600)
    gusty = lerp(m, 0.45, 1.4, gust, -1850, 4600)
    if shored:
        swell = times(m, swell, times(m, lerp(m, scalar(m, "LeeSwell", 0.3, -1400, 2900), 1.0, (shore, "G"), -1250, 2900), calm, -1100, 2900), -950, 300)
        # (on a reef flat, within 300 m or so of its edge, the chop is kept at more than half: "ReefChop" of the calm taken
        # off; a lagoon or a loch farther in lies calm)
        reef_flat = times(m, one_in(m, SAT, times(m, edge, -1.0 / 30.0, -1700, 3300), -1550, 3300),
                     one_in(m, SAT, times(m, plus(m, edge, 450.0, -1700, 3400), 1.0 / 150.0, -1550, 3400), -1400, 3400), -1250, 3350)
        stilled = times(m, shut, lerp(m, 1.0, one_in(m, unreal.MaterialExpressionOneMinus, scalar(m, "ReefChop", 0.5, -1400, 3500), -1250, 3500), reef_flat, -1100, 3400), -950, 3300)
        chop = times(m, chop, times(m, gusty, lerp(m, 1.0, scalar(m, "CalmChop", 0.3, -1400, 3100), stilled, -1250, 3100), -1100, 3100), -950, 1250)
    else:
        chop = times(m, chop, gusty, -950, 1250)
    slope = plus(m, plus(m, swell, chop, -800, 800), times(m, ripples, gusty, -950, 2250), -650, 1500)
    over = node(m, unreal.MaterialExpressionDivide, -950, -150)
    connect(node(m, unreal.MaterialExpressionPixelDepth, -1250, -200), "", over, "A")
    connect(scalar(m, "FarDepth", 600000.0, -1250, -100), "", over, "B")
    far = one_in(m, SAT, over, -800, -150)
    slope = times(m, slope, lerp(m, 1.0, scalar(m, "FarLean", 0.35, -800, 50), far, -650, 0), -500, 200)
    up = node(m, unreal.MaterialExpressionVertexNormalWS, -500, 400)
    if caps:
        # WHITECAPS (the art director, 07:20Z): the whitecaps' picture (SeaFace::MakeFoam, "Foam": red its foam, green
        # when each breaks, blue how far its crest has run, alpha a mottle) read twice ("FoamA", "FoamB": along the wind,
        # drifting downwind as the water does; their alpha how many). Each whitecap breaks once in its read's cycle (13
        # and 17 seconds, put out of step from place to place by "FoamShift", a slow unevenness, so that the picture's
        # repeats do not break together): its crest runs down its length over "FoamRun" seconds as a short bright streak
        # across the wind, brightening over the first 0.4 s, each point of it bright for "HeadHold" and fading over
        # "HeadFade", and leaves behind it a see-through mottled tail that is gone 3 to 6 s later. More of them where the
        # gusts blow (each breaks only where the gusts' share reaches its own, a figure drawn from its green), none where
        # the water is shut in, few in a lee, none past "FoamFadeFrom" + "FoamFadeSpan".
        # Far off (from "FoamNear", fully "FoamSpan" beyond it) a whitecap is a speck a pixel or two across and the
        # picture's smaller pictures blur its crest's run away: there the whole whitecap flashes, as bright as the share
        # of the pixel it covers above a fifth ("FarShare" of a near head's white), and only a few of them break
        # ("FarCount" of the share near), so that the specks are as few as the art director passed in v2 and bright by
        # their size.
        run = scalar(m, "FoamRun", 1.8, -2350, 5000)
        # (how long a whitecap's foam lasts behind it, times its 3 to 6 s: "TailLife", 1 for Pearl; little foam in a light
        # breeze, grey-white foam for 10 to 20 s in a strong one, within the read's cycle)
        tail_life = scalar(m, "TailLife", 1.0, -1450, 5500)
        depth = node(m, unreal.MaterialExpressionPixelDepth, -3200, 4300)

        def beyond(start, span, x, y):
            """0 nearer than a distance, rising to 1 a span beyond it."""
            over = node(m, unreal.MaterialExpressionDivide, x + 300, y)
            connect(plus(m, depth, times(m, start, -1.0, x, y), x + 150, y), "", over, "A")
            connect(span, "", over, "B")
            return one_in(m, SAT, over, x + 450, y)

        blend = beyond(scalar(m, "FoamNear", 40000.0, -3200, 4400), scalar(m, "FoamSpan", 110000.0, -3200, 4480), -3000, 4400)
        close = one_in(m, unreal.MaterialExpressionOneMinus, blend, -2400, 4400)
        fade = one_in(m, unreal.MaterialExpressionOneMinus, beyond(scalar(m, "FoamFadeFrom", 400000.0, -3200, 4200), scalar(m, "FoamFadeSpan", 600000.0, -3200, 4280), -3000, 4200), -2400, 4200)
        gather = times(m, times(m, fetched, fade, -2250, 4250) if shored else fade, one_in(m, SAT, times(m, plus(m, gusty, -0.6, -1700, 4400), 1.6, -1550, 4400), -1400, 4400), -1250, 4300)
        # (how many of them break, by the wind: "CapShare", 1 for Pearl's trade wind, the fleet battle's own wind setting
        # it by the share of the sea whitecaps cover, Monahan's 3.84e-6 U^3.41, against the trade wind's; the art
        # director's fleet water targets, 21 November 23:44Z)
        gather = times(m, gather, scalar(m, "CapShare", 1.0, -1400, 4150), -1100, 4250)
        count = times(m, gather, lerp(m, 1.0, scalar(m, "FarCount", 0.12, -1400, 4500), blend, -1250, 4500), -1100, 4400)
        share = lerp(m, 1.0, scalar(m, "FarShare", 0.75, -1400, 4600), blend, -1250, 4600)
        run_close = times(m, run, close, -2200, 5000)
        hold = plus(m, scalar(m, "HeadHold", 0.1, -2350, 5080), times(m, run, blend, -2200, 5080), -2050, 5080)
        head_fade = scalar(m, "HeadFade", 1.2, -2350, 5160)
        head_lace = scalar(m, "HeadLace", 0.08, -2350, 5320)
        rag = times(m, scalar(m, "HeadRag", 0.3, -2350, 5240), close, -2200, 5240)
        shift_uv, shift_amount = slid("FoamShift", 4300)
        shift = times(m, (picture(m, "Waves", shift_uv, -2550, 4300, numbers=True), "A"), shift_amount, -2350, 4300)

        def caps(name, period, y):
            uv, amount = slid(name, y)
            sample = picture(m, "Foam", uv, -2550, y, numbers=True)
            turn = plus(m, plus(m, times(m, clock, 1.0 / period, -2350, y + 200), (sample, "G"), -2200, y + 200), shift, -2100, y + 200)
            cycle = times(m, one_in(m, unreal.MaterialExpressionFrac, turn, -2000, y + 200), period, -1900, y + 200)
            # (how long since the crest ran over this point; a little ragged, so the streak's edges are not ruled)
            age = plus(m, plus(m, cycle, times(m, times(m, (sample, "B"), run_close, -2050, y + 320), -1.0, -1900, y + 320), -1750, y + 260),
                       times(m, plus(m, (sample, "A"), -0.5, -2050, y + 380), rag, -1900, y + 380), -1650, y + 300)
            grown = one_in(m, SAT, times(m, age, 12.0, -1600, y + 260), -1450, y + 260)
            young = node(m, unreal.MaterialExpressionDivide, -1500, y + 400)
            connect(plus(m, age, times(m, hold, -1.0, -1650, y + 440), -1600, y + 400), "", young, "A")
            connect(head_fade, "", young, "B")
            fresh = one_in(m, SAT, plus(m, 1.0, times(m, young, -1.0, -1400, y + 400), -1300, y + 400), -1150, y + 400)
            rising = one_in(m, SAT, times(m, cycle, 2.5, -1600, y + 480), -1450, y + 480)
            # (whether this one breaks: its own figure against the gusts' share; far off, against a few of it)
            rank = one_in(m, unreal.MaterialExpressionFrac, times(m, (sample, "G"), 13.37, -1750, y + 140), -1600, y + 140)
            breaks = one_in(m, SAT, times(m, plus(m, count, times(m, rank, -1.0, -1450, y + 140), -1300, y + 140), 6.0, -1150, y + 140), -1000, y + 140)
            # (far off, only where the whitecap covers more than a fifth of the pixel: its foam above that, from 0 to 1; and
            # only its head and the start of its tail, where how far its crest has run, over how much foam there is, reads
            # past three quarters: the Mac's release 2 check saw the whole whitecap, a tail up to 20 m long, flash at
            # once as a hard slab 10 to 25 m long at 1.3 km)
            some = node(m, unreal.MaterialExpressionMax, -2050, y - 40)
            _feed(m, some, "A", (sample, "R"))
            _feed(m, some, "B", 0.04)
            run_over = node(m, unreal.MaterialExpressionDivide, -1900, y - 20)
            _feed(m, run_over, "A", (sample, "B"))
            _feed(m, run_over, "B", some)
            heady = one_in(m, SAT, times(m, plus(m, run_over, -0.75, -1750, y - 20), 5.0, -1600, y - 20), -1450, y - 20)
            far_cover = times(m, one_in(m, SAT, times(m, plus(m, (sample, "R"), -0.2, -1750, y + 60), 1.25, -1600, y + 60), -1450, y + 60), heady, -1400, y + 20)
            cover = lerp(m, (sample, "R"), far_cover, blend, -1300, y + 60)
            foam = times(m, times(m, cover, grown, -1150, y + 200), times(m, breaks, amount, -1000, y + 200), -850, y + 220)
            # (only the crest's own line solid white: behind it, after "HeadLace" seconds, the foam is lacy, with holes)
            mottle = one_in(m, SAT, plus(m, times(m, (sample, "A"), 1.6, -1150, y + 800), -0.2, -1000, y + 800), -850, y + 800)
            behind = node(m, unreal.MaterialExpressionDivide, -1300, y + 520)
            connect(age, "", behind, "A")
            connect(head_lace, "", behind, "B")
            laced = lerp(m, 1.0, mottle, times(m, one_in(m, SAT, behind, -1150, y + 520), close, -1000, y + 520), -850, y + 520)
            head = times(m, foam, times(m, times(m, times(m, fresh, rising, -1000, y + 440), laced, -850, y + 480), share, -850, y + 440), -700, y + 300)
            life = times(m, lerp(m, 3.0, 6.0, one_in(m, unreal.MaterialExpressionFrac, times(m, (sample, "G"), 7.31, -1600, y + 560), -1450, y + 560), -1300, y + 560), tail_life, -1200, y + 560)
            fading = node(m, unreal.MaterialExpressionDivide, -1300, y + 640)
            connect(age, "", fading, "A")
            connect(life, "", fading, "B")
            lasting = one_in(m, SAT, plus(m, 1.0, times(m, fading, -1.0, -1150, y + 640), -1000, y + 640), -850, y + 640)
            after = one_in(m, SAT, times(m, plus(m, age, -0.1, -1150, y + 720), 3.3, -1000, y + 720), -850, y + 720)
            tail = times(m, times(m, foam, times(m, lasting, after, -700, y + 680), -550, y + 500), times(m, mottle, 0.5, -700, y + 800), -400, y + 600)
            return head, tail, sample

        head_a, tail_a, foam_a = caps("FoamA", 13.0, 5200)
        head_b, tail_b, _ = caps("FoamB", 17.0, 6100)
        # (the two reads laid over each other: where both have foam, the more of it)
        head = lerp(m, head_a, 1.0, head_b, -250, 5300)
        tail = lerp(m, tail_a, 1.0, tail_b, -250, 5700)
        # (near the eye the whitecaps fade, to "CapNearKeep" of themselves nearer than "CapNearFrom", wholly back
        # "CapNearSpan" beyond it: close up their picture showed as flat white patches with hard edges, the art director on
        # the Mac's Samar frames of 22 November, 01, 04, 05 and 07; the fleet action's stage sets 30 m, 60 m and 0.3, and
        # elsewhere, as made, they keep all of themselves: Pearl's sea as it was)
        near_keep = lerp(m, scalar(m, "CapNearKeep", 1.0, -700, 5900), 1.0,
                         beyond(scalar(m, "CapNearFrom", 3000.0, -1000, 5960), scalar(m, "CapNearSpan", 6000.0, -1000, 6040), -900, 5980), -500, 5940)
        head = times(m, head, near_keep, -100, 5300)
        tail = times(m, tail, near_keep, -100, 5700)
        # (or, in the fleet action's scene, torn near the eye into bubbles and threads as the ships' foam is, by the same text and
        # the same picture (the row "seafoam", AAirStage::TearCaps): "CapLace" 1 there; elsewhere, as made, 0, and they stay as
        # they are. "CapCrisp" 1 in a sea battle, whose waves are close by made anew out of that foam (Battle/SeaCaps.h); elsewhere 0)
        torn = custom(m, 100, 5500, "SeaCapsTorn", _sea_foam_texts()[1],
                      {"CapPlace": sea_metres(m, position, scalar(m, "LaceUnits", 100.0, -1500, 6100), -1300, 6100), "CapHead": head, "CapTail": tail,
                       "CapHow": times(m, scalar(m, "CapLace", 0.0, -300, 6200), close, -100, 6200),
                       "CapCrisp": times(m, scalar(m, "CapCrisp", 0.0, -300, 6400), close, -100, 6400), "Lace": lace_picture(m, -300, 6300)},
                      (), unreal.CustomMaterialOutputType.CMOT_FLOAT2)
        head = node_from(m, MASK, torn, 300, 5400, r=True, g=False, b=False, a=False)
        tail = node_from(m, MASK, torn, 300, 5700, r=False, g=True, b=False, a=False)
    if shored:
        # THE SURF on an open reef or shore (the art director: "a broken surf line on the reef"): a band about 90 m wide
        # about the edge, more on the reef than off it, where the shore lies open to the ocean, broken into sections
        # some hundreds of metres long that come and go ("SurfRead": the waves picture's slow unevenness, alpha, and its
        # swell, red, read along the wind) and, near, the foam's mottle.
        sets_uv, surf_amount = slid("SurfRead", 7600)
        sets = picture(m, "Waves", sets_uv, -2550, 7600, numbers=True)
        band = one_in(m, SAT, plus(m, 1.0, times(m, one_in(m, unreal.MaterialExpressionAbs, plus(m, edge, 20.0, -2450, 7900), -2300, 7900), -1.0 / 45.0, -2150, 7900), -2000, 7900), -1850, 7900)
        exposed = one_in(m, SAT, times(m, plus(m, (shore, "B"), -0.3, -2450, 8000), 2.0, -2300, 8000), -2150, 8000)
        sections = plus(m, plus(m, times(m, (sets, "A"), 2.2, -2350, 7500), -0.55, -2200, 7500), times(m, plus(m, (sets, "R"), -0.5, -2350, 7700), 0.6, -2200, 7700), -2050, 7600)
        # (without the whitecaps the water is far off, where the mottle is gone: "close" 0, "blend" 1)
        mottled = plus(m, sections, times(m, times(m, plus(m, (foam_a, "A"), -0.5, -2050, 7800), 0.8, -1900, 7800), close, -1750, 7800), -1600, 7700) if caps else sections
        broken = one_in(m, SAT, mottled, -1450, 7700)
        surf = times(m, times(m, times(m, band, exposed, -1700, 7950), broken, -1300, 7850), times(m, surf_amount, lerp(m, 1.0, 0.75, far, -1300, 8050), -1150, 8000), -1000, 7900)
        # (and inside the break its whitewater, lacy, fading over the next 60 m toward the shore, so the line reads from
        # 1,500 m: "Wash" how white; the art director on v3)
        wash = times(m, one_in(m, SAT, times(m, plus(m, edge, 80.0, -1700, 8200), 1.0 / 60.0, -1550, 8200), -1400, 8200),
                     one_in(m, SAT, times(m, plus(m, edge, 10.0, -1700, 8300), -0.1, -1550, 8300), -1400, 8300), -1250, 8250)
        lacy = lerp(m, one_in(m, SAT, plus(m, times(m, (foam_a, "A"), 1.6, -1700, 8400), -0.2, -1550, 8400), -1400, 8400), 0.6, blend, -1250, 8400) if caps else 0.6
        washed = times(m, times(m, times(m, wash, exposed, -1100, 8250), broken, -950, 8250), times(m, lacy, scalar(m, "Wash", 0.55, -1250, 8500), -1100, 8450), -800, 8300)
        surf = lerp(m, surf, 1.0, washed, -650, 8000)
        head = lerp(m, head, 1.0, surf, 50, 5400) if caps else surf
    # The colour: the mesh's paint; a harbour's water greener and greyer ("HarbourColour", "HarbourShare") away from
    # its edge; a slick a little lighter and a gust a little darker ("SlickLight", "GustDark"); the whitecaps' tails
    # aqua and see-through ("TailColour") and their heads and the surf white ("HeadColour").
    painted = times(m, to_linear, vector(m, "Tint", (1.0, 1.0, 1.0, 1.0), -700, -250), -500, -400)
    if shored:
        harbour = times(m, times(m, shut, one_in(m, SAT, times(m, plus(m, edge, -60.0, -1250, -700), 1.0 / 150.0, -1100, -700), -950, -700), -800, -650),
                        scalar(m, "HarbourShare", 0.85, -950, -550), -650, -650)
        painted = lerp(m, painted, vector(m, "HarbourColour", (0.06, 0.11, 0.075, 1.0), -650, -550), harbour, -400, -550)
        # (a reef flat or lagoon a clearer, deeper turquoise-green, "ReefColour" by "ReefShare", with darker coral heads
        # some tens of metres across where the waves picture's slow unevenness, 900 m to it and still, runs high:
        # "CoralRead", "CoralDark"; the art director on v3: Ewa's reef read as pale ice)
        reef = one_in(m, SAT, times(m, edge, -1.0 / 30.0, -950, -1000), -800, -1000)
        coral_uv, _ = slid("CoralRead", -1300)
        coral = times(m, one_in(m, SAT, times(m, plus(m, (picture(m, "Waves", coral_uv, -2550, -1300, numbers=True), "A"), -0.52, -2350, -1300), 4.0, -2200, -1300), -2050, -1300), reef, -800, -1150)
        painted = lerp(m, painted, vector(m, "ReefColour", (0.021, 0.30, 0.26, 1.0), -650, -1000), times(m, reef, scalar(m, "ReefShare", 0.6, -800, -900), -650, -900), -400, -950)
        painted = times(m, painted, one_in(m, unreal.MaterialExpressionOneMinus, times(m, coral, scalar(m, "CoralDark", 0.45, -800, -1250), -650, -1200), -500, -1200), -300, -1000)
    painted = times(m, painted, lerp(m, scalar(m, "SlickLight", 1.12, -550, -800), scalar(m, "GustDark", 0.88, -550, -700), gust, -400, -750), -250, -600)
    if sky:
        # THE SKY ON THE WATER (the sea battle's low eye, Brian, 21 November 23:37Z: "make the water more realistic"; the
        # art director's fleet water targets, 23:44Z). Water mirrors the sky, more the lower it is looked at (Schlick's
        # Fresnel, a fiftieth straight down). But the sea is rough: of its facets, a low eye sees those leaning toward it
        # (the others hide behind them), which mirror higher, darker sky, and less of it. So each point is seen as a facet
        # leaning toward the eye by "SkyTilt" (radians: the wind's slopes, Cox and Munk's, set by the game), less the lower
        # it is looked at ("SkyTiltFall"), and by the drawn waves' own slope toward the eye at "SkyLean" of it (so near
        # water keeps dark faces and bright backs). The sky it mirrors falls off above the horizon: "SkyColour" there,
        # going to "SkyHigh" over "SkyBend" radians up (both light, as the engine takes it, not a still's pixels). Far off
        # the air between lifts the sea toward "HazeTop" of the sky's colour (half way at "HazeReach", in the world's
        # units), so the horizon stays a line, a little darker than the sky, and the wave detail is gone into it. Fitted
        # to the Mac's first frames (22 November): the sea 0.85 of the sky at the horizon, 0.5 to 0.7 of it where the
        # ships are, a third to a half of it near. "SkyReflect" how much (0 for Pearl, which keeps the engine's own
        # reflection alone); the foam covers it.
        reflect = scalar(m, "SkyReflect", 0.0, -650, 1400)
        eye = node(m, unreal.MaterialExpressionCameraVectorWS, -900, 1650)
        low = node(m, unreal.MaterialExpressionMax, -600, 1650, const_b=0.0)
        connect(node_from(m, MASK, eye, -750, 1650, r=False, g=False, b=True, a=False), "", low, "A")
        eye_flat = node_from(m, MASK, eye, -750, 1800, r=True, g=True, b=False, a=False)
        flat_sq = node(m, DOT, -600, 1800)
        connect(eye_flat, "", flat_sq, "A")
        connect(eye_flat, "", flat_sq, "B")
        flat_len = node(m, unreal.MaterialExpressionMax, -300, 1800, const_b=0.2)
        connect(one_in(m, unreal.MaterialExpressionSquareRoot, flat_sq, -450, 1800), "", flat_len, "A")
        lean_dot = node(m, DOT, -600, 1950)
        connect(slope, "", lean_dot, "A")
        connect(eye_flat, "", lean_dot, "B")
        toward = node(m, unreal.MaterialExpressionDivide, -300, 1950)
        connect(lean_dot, "", toward, "A")
        connect(flat_len, "", toward, "B")
        unseen = node(m, unreal.MaterialExpressionMax, -150, 1700, const_b=0.0)
        connect(plus(m, scalar(m, "SkyTilt", 0.124, -600, 1550), times(m, low, times(m, scalar(m, "SkyTiltFall", 0.1, -600, 1500), -1.0, -450, 1500), -300, 1550), -200, 1600), "", unseen, "A")
        tilt = plus(m, unseen, times(m, toward, scalar(m, "SkyLean", 0.5, -300, 2050), -150, 1950), 0, 1750)
        graze_low = node(m, unreal.MaterialExpressionMax, 250, 1650, const_b=0.002)
        connect(plus(m, low, tilt, 150, 1650), "", graze_low, "A")
        graze = node(m, unreal.MaterialExpressionMin, 350, 1650, const_b=1.5)
        connect(graze_low, "", graze, "A")
        # (the sine of the grazing angle, to its cube)
        sine = times(m, graze, plus(m, times(m, times(m, graze, graze, 450, 1750), -1.0 / 6.0, 600, 1750), 1.0, 750, 1750), 900, 1650)
        fifth = node(m, unreal.MaterialExpressionPower, 1200, 1650, const_exponent=5.0)
        connect(one_in(m, SAT, one_in(m, unreal.MaterialExpressionOneMinus, sine, 1000, 1650), 1100, 1650), "", fifth, "Base")
        schlick = plus(m, times(m, fifth, 0.98, 1300, 1650), 0.02, 1400, 1650)
        rise = node(m, unreal.MaterialExpressionMax, 300, 1900, const_b=0.0)
        connect(plus(m, low, times(m, tilt, 2.0, 150, 1950), 200, 1900), "", rise, "A")
        bend = node(m, unreal.MaterialExpressionDivide, 450, 1900)
        connect(rise, "", bend, "A")
        connect(scalar(m, "SkyBend", 0.105, 300, 2000), "", bend, "B")
        open_sky = node(m, unreal.MaterialExpressionDivide, 750, 1900, const_a=1.0)
        connect(plus(m, times(m, bend, bend, 600, 1950), 1.0, 650, 1900), "", open_sky, "B")
        sky_colour = vector(m, "SkyColour", (0.56, 0.60, 0.70, 1.0), 900, 2100)
        sky_at = lerp(m, vector(m, "SkyHigh", (0.095, 0.12, 0.16, 1.0), 900, 2000), sky_colour, open_sky, 1050, 1950)
        seen = times(m, sky_at, schlick, 1500, 1800)
        reach = node(m, unreal.MaterialExpressionDivide, 300, 2200)
        connect(node(m, unreal.MaterialExpressionPixelDepth, 150, 2200), "", reach, "A")
        connect(scalar(m, "HazeReach", 500000.0, 150, 2300), "", reach, "B")
        reach_sq = times(m, reach, reach, 450, 2200)
        hazed = node(m, unreal.MaterialExpressionDivide, 750, 2200)
        connect(reach_sq, "", hazed, "A")
        connect(plus(m, reach_sq, 1.0, 600, 2250), "", hazed, "B")
        lit = lerp(m, seen, times(m, sky_colour, scalar(m, "HazeTop", 0.6, 1050, 2300), 1200, 2250), hazed, 1650, 1900)
        mirrored = one_in(m, SAT, times(m, schlick, reflect, 1500, 1450), 1600, 1450)
        painted = times(m, painted, one_in(m, unreal.MaterialExpressionOneMinus, mirrored, -400, -300), -300, -450)
        # (the air between dims the water's own colour as it lifts it)
        painted = times(m, painted, one_in(m, unreal.MaterialExpressionOneMinus, times(m, hazed, one_in(m, SAT, reflect, -500, -250), -450, -250), -350, -250), -250, -350)
    # (a whitecap's tail "TailShare" as strong: Pearl's from high up whole; the fleet camera's low look at a darker sea
    # wants it faint, the water +15 to +40 at first, the art director's targets)
    if caps:
        tail = times(m, tail, scalar(m, "TailShare", 1.0, -400, -550), -300, -550)
        painted = lerp(m, painted, vector(m, "TailColour", (0.50, 0.62, 0.62, 1.0), -250, -450), tail, -100, -500)
    if caps or shored:
        painted = lerp(m, painted, vector(m, "HeadColour", (0.79, 0.81, 0.82, 1.0), -100, -350), head, 50, -450)
    to_property(painted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    level = node(m, unreal.MaterialExpressionConstant, -500, 300, r=0.0)
    normal = one_in(m, unreal.MaterialExpressionNormalize, plus(m, up, pair(m, slope, level, -350, 250), -200, 300), -50, 300)
    to_property(normal, "", unreal.MaterialProperty.MP_NORMAL)
    # (the gusts roughen what is too fine to draw as well, so that far off they break the sun's path into brighter and
    # darker patches; the slicks lie glassy; foam is rough)
    rough = times(m, lerp(m, scalar(m, "Roughness", 0.07, -500, 600), scalar(m, "RoughFar", 0.22, -500, 700), far, -300, 650),
                  lerp(m, scalar(m, "SlickRough", 0.3, -500, 800), scalar(m, "GustRough", 1.35, -500, 900), gust, -300, 850), -200, 700)
    frothy = lerp(m, head, 1.0, times(m, tail, 0.8, -300, 1000), -150, 950) if caps else head if shored else None
    if sky:
        glint = times(m, lit, reflect, 1800, 1800)
        if frothy is not None:
            glint = times(m, glint, one_in(m, unreal.MaterialExpressionOneMinus, frothy, 1800, 1900), 1950, 1850)
        to_property(glint, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(lerp(m, rough, 0.6, frothy, -100, 650) if frothy is not None else rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(lerp(m, scalar(m, "SlickSpecular", 0.7, -500, 1100), scalar(m, "GustSpecular", 0.4, -500, 1200), gust, -300, 1150),
                "", unreal.MaterialProperty.MP_SPECULAR)
    finish(m)


def build_tally_mark():
    """AN AIRCRAFT'S RECORD ON HER SIDE (named aces, release 2; the bombers' tallies after them): each mark a small square
    of the modeller's tally sheet, handed in as 'Sheet', cut out by the sheet's own edge and lit as her paint is. Each
    square's corners carry the paint under it (their colour, stored as a picture stores it, as M_MapSurface's) and the
    mark's strength (their alpha: 1 the newest, an old kill 0.85, an old bomb 0.67): the mark is drawn that far from her
    paint toward its own colour. 'Tin' tints it (a bomb's yellow; white for a kill); 'Roughness' and 'Specular' are her
    paint's (the air battle sets them from its PlaneInk)."""
    m = new_material("M_TallyMark")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    picture = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0,
                   parameter_name="Sheet",
                   texture=unreal.load_asset("/Engine/EngineResources/DefaultTexture"),
                   sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    colour = node(m, unreal.MaterialExpressionVertexColor, -900, 300)
    skin = node(m, unreal.MaterialExpressionPower, -700, 300, const_exponent=2.2)
    connect(colour, "", skin, "Base")
    mark = times(m, (picture, "RGB"), vector(m, "Tin", (1.0, 1.0, 1.0, 1.0), -700, 150), -450, 50)
    # ('Strength' takes the whole mark back into the paint as it shrinks on the screen, the air battle's own reckoning:
    # the art director, "let a mark fade into the paint once it falls under about 4 px")
    painted = lerp(m, skin, mark, times(m, (colour, "A"), scalar(m, "Strength", 1.0, -700, 450), -450, 400), -250, 150)
    to_property(painted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    to_property(scalar(m, "Roughness", 0.9, -250, 350), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(scalar(m, "Specular", 0.15, -250, 450), "", unreal.MaterialProperty.MP_SPECULAR)
    to_property(picture, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    finish(m)


def _sky_chip_code():
    """GS6: M_CloudTurned's Custom node: Battle/AirSkyChip.inl as it stands (the clouds' arithmetic, which the cloud test
    also compiles as C++ and checks against the painter's), then a few lines that read one puff's texels from the
    table and hand back where the point goes (the mesh's own units, its own frame) with its colour and its place on
    the sheet."""
    import os
    places = []
    try:
        places.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Source", "TheaterCommand", "Battle", "AirSkyChip.inl"))
    except NameError:  # (run where the script's own path is not given)
        pass
    places.append(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Source", "TheaterCommand", "Battle", "AirSkyChip.inl"))
    for path in places:
        if os.path.isfile(path):
            with open(path, encoding="utf-8") as f:
                maths = f.read()
            break
    else:
        raise RuntimeError("Battle/AirSkyChip.inl was not found at " + " or ".join(places))
    texels = ", ".join(f"SkyTable.Load(int3({k}, 0, 0))" for k in range(5)) + ",\n    " + \
        ", ".join(f"SkyTable.Load(int3(SkyCol + {k}, SkyRow, 0))" for k in range(8))
    return maths + f"""
// (the glue: one point of one puff, for the eye where it is this frame)
FSkyChip SkyChip;
SkyChip.Pad = 0.0f;
int SkyCol = (int)(SkySlot.x + 0.5f);
int SkyRow = (int)(SkySlot.y + 0.5f);
float3 SkyLocal = SkyEye / SkyUnits;
FSkyChipOut SkyOut = SkyChip.Vertex({texels},
    float3(SkyLocal.y, SkyLocal.x, SkyLocal.z), SkyCol / 8 + (SkyRow - 1) * 256, (int)(SkyRing.x + 0.5f), (int)(SkyRing.y + 0.5f));
SkyColour = SkyOut.Colour;
SkySheet = SkyOut.Sheet;
return float3(SkyOut.At.y, SkyOut.At.x, SkyOut.At.z) * SkyUnits;
"""


def build_cloud_turned():
    """GS6, THE CLOUDS TURNED ON THE GRAPHICS CHIP (the speed gate's sky: the same clouds as M_Cloud, with nothing turned
    or sent from the game's thread as the eye moves). One mesh, made once, a puff's room for each slot of the table:
    each point's first texture coordinate is its place round its puff (the point round the ring, and which ring: 0 the
    middle, 1 the heart, 2 the rim), its second its slot's first texel in "Table" (a float picture the game lays, far
    to near: AirSky::Chip). Where the points are placed (the vertex shader) the Custom node runs Battle/AirSkyChip.inl,
    the painter's own arithmetic, for the eye as it is this frame ("UnitsPerMetre": the scene's), and the point is
    moved there; its colour and its place on the sheet are carried to the pixels, which are M_Cloud's (the "Sheet" of
    shapes, "Brightness", "Tint", "Opacity"). Light of its own, see-through, seen from both sides.
    "Twice" (1): the mesh holds both faces of every triangle, so each dot is painted twice running at its strength s.
    0: the mesh holds one face, painted once at 1 - (1 - s)^2, which is what two coats leave (tc.Speed.SkyOnce)."""
    m = new_material("M_CloudTurned")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)

    chip = node(m, unreal.MaterialExpressionCustom, -2400, 900)
    chip.set_editor_property("description", "AirSkyChip")
    chip.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    chip.set_editor_property("code", _sky_chip_code())
    inputs = []
    for name in ("SkyTable", "SkyRing", "SkySlot", "SkyEye", "SkyUnits"):
        each = unreal.CustomInput()
        each.set_editor_property("input_name", name)
        inputs.append(each)
    chip.set_editor_property("inputs", inputs)
    outputs = []
    for name in ("SkyColour", "SkySheet"):
        each = unreal.CustomOutput()
        each.set_editor_property("output_name", name)
        each.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
        outputs.append(each)
    chip.set_editor_property("additional_outputs", outputs)

    stand = stand_in(True)
    table = node(m, unreal.MaterialExpressionTextureObjectParameter, -2900, 700, parameter_name="Table", texture=stand, sampler_type=sampler_for(stand))
    connect(table, "", chip, "SkyTable")
    connect(node(m, unreal.MaterialExpressionTextureCoordinate, -2900, 850, coordinate_index=0), "", chip, "SkyRing")
    connect(node(m, unreal.MaterialExpressionTextureCoordinate, -2900, 950, coordinate_index=1), "", chip, "SkySlot")
    eye = node(m, unreal.MaterialExpressionTransformPosition, -2700, 1050,
               transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
               transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    connect(node(m, unreal.MaterialExpressionCameraPositionWS, -2950, 1050), "", eye, "")
    connect(eye, "", chip, "SkyEye")
    connect(scalar(m, "UnitsPerMetre", 100.0, -2900, 1150), "", chip, "SkyUnits")

    # The point moved from where the mesh made it to where the chip puts it, in the world.
    away = node(m, unreal.MaterialExpressionSubtract, -2100, 900)
    connect(chip, "", away, "A")
    connect(node(m, unreal.MaterialExpressionPreSkinnedPosition, -2300, 1050), "", away, "B")
    moved = node(m, unreal.MaterialExpressionTransform, -1900, 900,
                 transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    connect(away, "", moved, "")
    to_property(moved, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    # The pixels: M_Cloud's, from the colour and the sheet's place carried from the points.
    colour = one_in(m, unreal.MaterialExpressionVertexInterpolator, (chip, "SkyColour"), -1700, -300)
    carried = one_in(m, unreal.MaterialExpressionVertexInterpolator, (chip, "SkySheet"), -1700, 300)
    paint = node_from(m, unreal.MaterialExpressionComponentMask, colour, -1500, -300, r=True, g=True, b=True, a=False)
    alpha = node_from(m, unreal.MaterialExpressionComponentMask, colour, -1500, 650, r=False, g=False, b=False, a=True)
    place = node_from(m, unreal.MaterialExpressionComponentMask, carried, -1400, 0, r=True, g=True, b=False, a=False)
    sheet = picture(m, "Sheet", place, -1100, 0, numbers=True)
    behind = node_from(m, unreal.MaterialExpressionComponentMask, carried, -1100, 400, r=False, g=False, b=True, a=False)
    ahead = node_from(m, unreal.MaterialExpressionComponentMask, carried, -1100, 520, r=False, g=False, b=False, a=True)

    def less(a, b, x, y):
        n = node(m, unreal.MaterialExpressionSubtract, x, y)
        _feed(m, n, "A", a)
        _feed(m, n, "B", b)
        return n

    # light = 2 (side + (front - side) behind + (back - side) ahead), as M_Cloud
    toward = times(m, less((sheet, "G"), (sheet, "R"), -850, 200), behind, -650, 250)
    against = times(m, less((sheet, "B"), (sheet, "R"), -850, 450), ahead, -650, 450)
    light = times(m, plus(m, plus(m, (sheet, "R"), toward, -450, 150), against, -300, 250), 2.0, -150, 250)
    lit = times(m, times(m, paint, light, -150, -200), scalar(m, "Brightness", 1.3, -350, -100), 50, -200)
    tinted = times(m, lit, vector(m, "Tint", (1.0, 1.0, 1.0, 1.0), -150, -400), 250, -250)
    to_property(tinted, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    shown = times(m, times(m, alpha, (sheet, "A"), -450, 650), scalar(m, "Opacity", 1.0, -450, 780), -250, 650)
    # (one coat's strength s; painted once in place of twice, s + s (1 - s) = 1 - (1 - s)^2: exactly s where "Twice" is 1)
    coat = one_in(m, unreal.MaterialExpressionSaturate, shown, -50, 650)
    second = times(m, one_in(m, unreal.MaterialExpressionOneMinus, coat, 100, 780),
                   one_in(m, unreal.MaterialExpressionOneMinus, scalar(m, "Twice", 1.0, -50, 900), 100, 900), 250, 820)
    to_property(times(m, coat, plus(m, second, 1.0, 400, 780), 550, 650), "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)
    try:  # (what the points' shader costs, for the next Mac run's notes; an engine without the call says nothing)
        stats = mel.get_statistics(m)
        unreal.log(f"Theater Command: M_CloudTurned: {stats.get_editor_property('num_vertex_shader_instructions')} vertex shader instructions, "
                   f"{stats.get_editor_property('num_pixel_shader_instructions')} pixel")
    except Exception:
        pass


def build_cloud_turned_or_tell():
    """GS6: M_CloudTurned is the clouds' on the graphics chip only; without it the scenes turn them on the game's thread
    as before (LandBattle's LaySky says so). Whatever goes wrong in it is told, and the rest is built as before."""
    import traceback
    try:
        build_cloud_turned()
    except Exception:
        unreal.log_error("Theater Command: M_CloudTurned was not built (the clouds are turned on the game's thread, as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_CloudTurned"):
                eal.delete_asset(f"{MATERIALS}/M_CloudTurned")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_CloudTurned could not be removed:\n" + traceback.format_exc())


def _fall_chip_text():
    """G10: Effects/WeatherFallChip.inl as it stands (the drops' arithmetic, which the cloud test, Tools/land_weather,
    also compiles as C++ and checks)."""
    import os
    places = []
    try:
        places.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Source", "TheaterCommand", "Effects", "WeatherFallChip.inl"))
    except NameError:  # (run where the script's own path is not given)
        pass
    places.append(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Source", "TheaterCommand", "Effects", "WeatherFallChip.inl"))
    for path in places:
        if os.path.isfile(path):
            with open(path, encoding="utf-8") as f:
                return f.read()
    raise RuntimeError("Effects/WeatherFallChip.inl was not found at " + " or ".join(places))


def build_land_fall():
    """RELEASE 2, THE LOOK BIBLE'S G10: RAIN AND SNOW SEEN FALLING (Effects/WeatherFall). One mesh a layer, made once:
    each drop four points at its home in a box about the mesh's middle (all four at the home), each point's first
    texture coordinate its corner, its second the drop's fall in steps and its phase, its third its size and its turn
    to show. Where the points are placed (the vertex shader) the Custom node runs Effects/WeatherFallChip.inl for the
    eye as it is this frame: the drop fallen and carried by the clock, wrapped round the box about the eye, turned to
    it (a streak along its way for rain, a soft flake square to the eye for snow), never thinner than a pixel and a
    quarter (its light kept), faded near the lens and toward the box's edge; the drops past the strength's share are
    folded to a point. The numbers a frame: "Box", "Move", "Look", "Lens" (WeatherFall::Params), "UnitsPerMetre".
    The pixels: the streak's or the flake's soft shape (the same file's Shape), "Ink" (linear: the haze's colour as
    the day lights it) times "Brightness" and the drop's own, see-through by "Opacity". Light of its own, seen from
    both sides, the engine's responsive anti-aliasing on (thin moving streaks are not smeared into the frames
    before)."""
    m = new_material("M_LandFall")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    try:
        m.set_editor_property("enable_responsive_aa", True)
    except Exception:
        unreal.log_warning("Theater Command: M_LandFall: no responsive anti-aliasing flag in this engine; left as it is")
    maths = _fall_chip_text()

    def four(name, default, x, y):
        v = vector(m, name, default, x, y)
        return pair(m, v, (v, "A"), x + 200, y)

    chip = node(m, unreal.MaterialExpressionCustom, -2400, 900)
    chip.set_editor_property("description", "WeatherFallChip")
    chip.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    chip.set_editor_property("code", maths + """
// (the glue: one point of one drop, for the eye where it is this frame; the mesh's own frame is the world's, unturned,
// in metres here)
FFallChip FallChip;
FallChip.Pad = 0.0f;
float3 FallHomeM = FallHome / FallUnits;
float3 FallEyeM = FallEye / FallUnits;
FFallOut FallOut = FallChip.Vertex(FallHomeM, FallCorner, float4(FallSteps.x, FallSteps.y, FallSize.x, FallSize.y), FallEyeM, FallBox, FallMove, FallLook, FallLens);
FallSeen = FallOut.Look;
return FallOut.At * FallUnits;
""")
    inputs = []
    for name in ("FallHome", "FallCorner", "FallSteps", "FallSize", "FallEye", "FallUnits", "FallBox", "FallMove", "FallLook", "FallLens"):
        each = unreal.CustomInput()
        each.set_editor_property("input_name", name)
        inputs.append(each)
    chip.set_editor_property("inputs", inputs)
    seen_out = unreal.CustomOutput()
    seen_out.set_editor_property("output_name", "FallSeen")
    seen_out.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    chip.set_editor_property("additional_outputs", [seen_out])

    connect(node(m, unreal.MaterialExpressionPreSkinnedPosition, -2900, 600), "", chip, "FallHome")
    connect(node(m, unreal.MaterialExpressionTextureCoordinate, -2900, 700, coordinate_index=0), "", chip, "FallCorner")
    connect(node(m, unreal.MaterialExpressionTextureCoordinate, -2900, 800, coordinate_index=1), "", chip, "FallSteps")
    connect(node(m, unreal.MaterialExpressionTextureCoordinate, -2900, 900, coordinate_index=2), "", chip, "FallSize")
    eye = node(m, unreal.MaterialExpressionTransformPosition, -2700, 1000,
               transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
               transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    connect(node(m, unreal.MaterialExpressionCameraPositionWS, -2950, 1000), "", eye, "")
    connect(eye, "", chip, "FallEye")
    connect(scalar(m, "UnitsPerMetre", 100.0, -2900, 1100), "", chip, "FallUnits")
    # (strength 0 until the game sets it: no drop shows)
    connect(four("Box", (8.0, 0.0, 48.0, 0.0), -3300, 1200), "", chip, "FallBox")
    connect(four("Move", (0.0, 0.0, 1.0 / 6.0, 0.0), -3300, 1350), "", chip, "FallMove")
    connect(four("Look", (0.003, 0.55, 0.6, 1.6), -3300, 1500), "", chip, "FallLook")
    lens = vector(m, "Lens", (0.0008, 1.25, 0.0, 0.55), -3300, 1650)
    connect(pair(m, lens, (lens, "A"), -3100, 1650), "", chip, "FallLens")

    # The point moved from where the mesh made it to where the chip puts it, in the world.
    away = node(m, unreal.MaterialExpressionSubtract, -2100, 900)
    connect(chip, "", away, "A")
    connect(node(m, unreal.MaterialExpressionPreSkinnedPosition, -2300, 1050), "", away, "B")
    moved = node(m, unreal.MaterialExpressionTransform, -1900, 900,
                 transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    connect(away, "", moved, "")
    to_property(moved, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    # The pixels: how much of the drop shows (carried from its points), its shape there, its colour.
    seen = one_in(m, unreal.MaterialExpressionVertexInterpolator, (chip, "FallSeen"), -1700, 0)
    shown = node_from(m, unreal.MaterialExpressionComponentMask, seen, -1500, 200, r=True, g=False, b=False, a=False)
    own = node_from(m, unreal.MaterialExpressionComponentMask, seen, -1500, -200, r=False, g=True, b=False, a=False)
    corner = node_from(m, unreal.MaterialExpressionComponentMask, seen, -1500, 400, r=False, g=False, b=True, a=True)
    kind = node_from(m, unreal.MaterialExpressionComponentMask, lens, -1500, 550, r=False, g=False, b=True, a=False)
    shape = node(m, unreal.MaterialExpressionCustom, -1250, 450)
    shape.set_editor_property("description", "WeatherFallShape")
    shape.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    shape.set_editor_property("code", maths + """
FFallChip FallChip;
FallChip.Pad = 0.0f;
return FallChip.Shape(FallCorner, FallKind);
""")
    shape_inputs = []
    for name in ("FallCorner", "FallKind"):
        each = unreal.CustomInput()
        each.set_editor_property("input_name", name)
        shape_inputs.append(each)
    shape.set_editor_property("inputs", shape_inputs)
    connect(corner, "", shape, "FallCorner")
    connect(kind, "", shape, "FallKind")
    alpha = times(m, times(m, shown, shape, -1000, 300), scalar(m, "Opacity", 0.3, -1200, 650), -800, 350)
    to_property(one_in(m, unreal.MaterialExpressionSaturate, alpha, -600, 350), "", unreal.MaterialProperty.MP_OPACITY)
    lit = times(m, times(m, vector(m, "Ink", (0.5, 0.52, 0.55, 1.0), -1200, -400), scalar(m, "Brightness", 1.0, -1200, -250), -1000, -300), own, -800, -250)
    to_property(lit, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)
    try:  # (what the points' and the pixels' shaders cost, for the next Mac run's notes)
        stats = mel.get_statistics(m)
        unreal.log(f"Theater Command: M_LandFall: {stats.get_editor_property('num_vertex_shader_instructions')} vertex shader instructions, "
                   f"{stats.get_editor_property('num_pixel_shader_instructions')} pixel")
    except Exception:
        pass


def build_land_fall_or_tell():
    """G10: M_LandFall is the falling rain and snow only; without it nothing falls and the battle says so (the haze, the
    light and the wet ground are laid as asked). Whatever goes wrong in it is told, and the rest is built as before."""
    import traceback
    try:
        build_land_fall()
    except Exception:
        unreal.log_error("Theater Command: M_LandFall was not built (no rain or snow will be seen falling):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandFall"):
                eal.delete_asset(f"{MATERIALS}/M_LandFall")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandFall could not be removed:\n" + traceback.format_exc())


def build_wake():
    """The foam of a ship's wake, lying on the water: light of its own, see-through. The mesh's own colour says how
    white the foam is (red), how whole it still is (green: 1 unbroken by the stern, falling as it breaks up) and how
    much of it there is (alpha: nothing at a soft edge). Its texture coordinate runs astern (u) and across (v) in
    ship's beams. Where the foam is no longer whole, only the heights of a noise keep it: drawn out along the ship's
    track they are streaks, and they drift slowly astern."""
    m = new_material("M_Wake")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    noise = unreal.load_asset("/Engine/MapTemplates/TilingNoise05")
    colour = node(m, unreal.MaterialExpressionVertexColor, -1500, 0)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1900, 400)
    drift = scalar(m, "Drift", 0.022, -1900, 620)

    def streaks(tile_u, tile_v, speed, x, y):
        scaled = times(m, uv, node(m, unreal.MaterialExpressionConstant2Vector, x - 420, y + 120, r=tile_u, g=tile_v), x - 250, y)
        moved = node(m, unreal.MaterialExpressionPanner, x - 100, y, speed_x=-1.0, speed_y=0.0)
        connect(scaled, "", moved, "Coordinate")
        clock = times(m, node(m, unreal.MaterialExpressionTime, x - 420, y + 240), times(m, drift, speed, x - 420, y + 320), x - 250, y + 240)
        connect(clock, "", moved, "Time")
        # (The noise is drawn out fifteen times longer than it is wide. Left to itself the sampler takes it from a
        # picture small enough for the long way, which is a flat grey: no heights, no streaks. It is told to take a
        # picture nearer the size of the short way.)
        sample = node(m, unreal.MaterialExpressionTextureSample, x + 80, y, texture=noise, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                      mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_BIAS, const_mip_value=-3.4)
        connect(moved, "", sample, "UVs")
        return sample

    # (two scales of streak: long thin ones, and a broader breaking-up under them that drifts a little slower)
    fine = streaks(0.11, 1.7, 1.0, -1400, 300)
    broad = streaks(0.045, 0.55, 0.7, -1400, 700)
    mix = plus(m, times(m, (fine, "R"), 0.62, -1000, 300), times(m, (broad, "G"), 0.38, -1000, 700), -850, 500)
    # (stretched about its middle, so that the heights and hollows of the noise reach both ends)
    # (the noise is a dark one, with its middle near a fifth: "Centre" is where that middle is taken to be)
    mix = plus(m, times(m, plus(m, mix, times(m, scalar(m, "Centre", 0.23, -900, 560), -1.0, -820, 560), -750, 500), scalar(m, "Contrast", 2.4, -900, 640), -650, 500), 0.5, -550, 500)
    kept = one_in(m, unreal.MaterialExpressionSaturate,
                  times(m, plus(m, plus(m, mix, -1.0, -450, 500), times(m, (colour, "G"), 1.6, -650, 300), -350, 420), scalar(m, "Sharp", 3.0, -500, 640), -250, 460), -120, 460)
    # (a point that says it is of the band under the foam, in its blue, takes the band's colour: the sea's own, lifted and a touch greener)
    foam = times(m, times(m, times(m, lerp(m, vector(m, "Foam", (0.6, 0.66, 0.68, 1.0), -900, -260), vector(m, "Band", (0.3, 0.62, 0.58, 1.0), -900, -380), (colour, "B"), -780, -300), (colour, "R"), -650, -200),
                          scalar(m, "Brightness", 1.0, -900, -80), -450, -160),
                 vector(m, "Tint", (1.0, 1.0, 1.0, 1.0), -650, -20), -250, -120)
    to_property(foam, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # (a wake stops at the west edge of the map: a fleet near it trailed its foam out over the table's frame)
    east = node_from(m, unreal.MaterialExpressionComponentMask, node(m, unreal.MaterialExpressionWorldPosition, -500, 820), -300, 820, r=False, g=True, b=False, a=False)
    on_the_map = one_in(m, unreal.MaterialExpressionSaturate,
                        times(m, plus(m, east, times(m, scalar(m, "WestEdge", -10000000.0, -500, 940), -1.0, -400, 940), -200, 860), scalar(m, "EdgeSoft", 0.01, -400, 1020), -100, 900), 0, 900)
    to_property(times(m, times(m, times(m, kept, (colour, "A"), 0, 380), scalar(m, "Opacity", 1.0, -200, 640), 150, 420), on_the_map, 300, 500), "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def build_wake_true():
    """THE TORN FOAM of a ship's wake on the campaign map's true sea (release 2, tc.Map.TrueShips with tc.Map.TrueSea and
    tc.Map.ShipRide). M_Wake's foam is a noise drawn out along the ship's track: from close by, streaks. This one is out of the
    true sea's own foam (T_MapFoam, made by Tools/true_sea/make_sea_pictures.py): lace at the ship's own scale by her stern,
    the same lace three times as wide where it has begun to go, and holes that open where the picture's slow patches have them.
    The mesh says the same things as M_Wake's: red how white, green how whole, blue the band of churned water under the foam,
    alpha how much; its texture coordinate runs astern (u) and across (v) in the ship's beams. Every read repeats in twelve
    beams, or in a whole share of them, so that the game can carry the coordinate astern as she sails and the foam stays on the
    water (AArmyPiece::BendWake). It takes the numbers M_Wake takes, but for the three that set how a noise breaks up."""
    SAT = unreal.MaterialExpressionSaturate
    MASK = unreal.MaterialExpressionComponentMask
    lace = unreal.load_asset("/Game/Campaign/Textures/Sea/T_MapFoam") or sea_film_sheet("T_MapFoam", "true_sea", "make_sea_pictures.py")
    m = new_material("M_WakeTrue")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    colour = node(m, unreal.MaterialExpressionVertexColor, -2600, 0)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -3000, 400)
    v = node_from(m, MASK, uv, -2800, 600, r=False, g=True, b=False, a=False)
    gone = times(m, node(m, unreal.MaterialExpressionTime, -3000, 200), times(m, scalar(m, "Drift", 0.06, -3000, 280), -1.0, -2850, 280), -2700, 240)
    u = plus(m, node_from(m, MASK, uv, -2800, 440, r=True, g=False, b=False, a=False), gone, -2600, 400)

    def read(long, wide, along, across, y):
        """The foam's picture, one turn of it `long` beams astern and `wide` across. (Its small copies go flat: it is told to
        take one twice as fine as it would, since the table is mostly seen from a slant.)"""
        at = pair(m, plus(m, times(m, u, 1.0 / long, -2400, y), along, -2250, y), plus(m, times(m, v, 1.0 / wide, -2400, y + 90), across, -2250, y + 90), -2100, y)
        n = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -1900, y, parameter_name="MapFoam", texture=lace, sampler_type=sampler_for(lace),
                 mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_BIAS, const_mip_value=-1.0)
        connect(at, "", n, "UVs")
        return n

    fine, broad, patches = read(4.0, 4.0, 0.0, 0.5, 400), read(12.0, 3.0, 0.31, 0.13, 700), read(12.0, 6.0, 0.0, 0.0, 1000)
    whole = (colour, "G")
    # (the fine lace where the foam is whole, the wide where it is going)
    share = plus(m, times(m, one_in(m, SAT, times(m, whole, 1.1, -1700, 300), -1600, 300), 0.4, -1500, 300), 0.35, -1400, 300)
    height = plus(m, times(m, lerp(m, (broad, "R"), (fine, "R"), share, -1250, 500), 1.3, -1100, 500), -0.15, -1000, 500)
    # (what of it is left: more holes the less whole it is, and they come in patches)
    ragged = times(m, plus(m, (patches, "B"), -0.5, -1600, 1000), plus(m, times(m, whole, -0.231, -1600, 1100), 0.42, -1500, 1100), -1400, 1000)
    edge = plus(m, plus(m, times(m, whole, -1.12, -1250, 900), times(m, ragged, -1.0, -1250, 1000), -1100, 900), 1.0, -1000, 900)
    # (From high up a dot of the screen covers so much of the picture that its lace is one grey, and a hard edge would keep all
    # of the foam or none of it: the edge goes soft as far as that grey tells how much there is.)
    steps = []
    for k, way in enumerate((unreal.MaterialExpressionDDX, unreal.MaterialExpressionDDY)):
        step = one_in(m, way, uv, -2800, 1300 + 150 * k)
        size = node(m, unreal.MaterialExpressionDotProduct, -2650, 1300 + 150 * k)
        connect(step, "", size, "A")
        connect(step, "", size, "B")
        steps.append(size)
    # (in dots of the fine read's picture, 256 to a beam: from 8 of them to 40)
    dots = times(m, one_in(m, unreal.MaterialExpressionSquareRoot, plus(m, steps[0], steps[1], -2500, 1350), -2350, 1350), 256.0, -2200, 1350)
    far = one_in(m, SAT, plus(m, times(m, dots, 1.0 / 32.0, -2050, 1350), -0.25, -1900, 1350), -1750, 1350)
    way_up = over(m, plus(m, plus(m, height, times(m, edge, -1.0, -900, 900), -800, 600), lerp(m, 0.1, 0.5, far, -900, 1100), -650, 600), lerp(m, 0.32, 1.0, far, -900, 1250), -500, 600)
    t = one_in(m, SAT, way_up, -400, 600)
    kept = times(m, times(m, t, t, -250, 600), plus(m, times(m, t, -2.0, -250, 700), 3.0, -150, 700), 0, 600)
    band = (colour, "B")
    # (the foam: its high threads lighter than its low ones, whitest by her stern; the band under it lighter and thicker in patches)
    white = times(m, times(m, vector(m, "Foam", (0.54, 0.6, 0.62, 1.0), -900, -400), plus(m, times(m, height, 0.56, -900, -250), 0.672, -780, -250), -600, -350), (colour, "R"), -450, -350)
    churned = times(m, vector(m, "Band", (0.13, 0.3, 0.31, 1.0), -900, -100), plus(m, times(m, (patches, "B"), 0.5, -900, 50), 0.75, -780, 50), -600, -50)
    ink = times(m, times(m, lerp(m, white, churned, band, -300, -200), scalar(m, "Brightness", 1.0, -300, -50), -150, -200), vector(m, "Tint", (1.0, 1.0, 1.0, 1.0), -300, 50), 0, -200)
    to_property(ink, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    under = one_in(m, SAT, plus(m, times(m, (patches, "B"), 1.1, -300, 800), 0.35, -150, 800), 0, 800)
    # (a wake stops at the west edge of the map, as M_Wake's does)
    east = node_from(m, MASK, node(m, unreal.MaterialExpressionWorldPosition, -500, 1000), -300, 1000, r=False, g=True, b=False, a=False)
    on_the_map = one_in(m, SAT, times(m, plus(m, east, times(m, scalar(m, "WestEdge", -10000000.0, -500, 1120), -1.0, -400, 1120), -200, 1040), scalar(m, "EdgeSoft", 0.01, -400, 1200), -100, 1080), 0, 1080)
    much = times(m, times(m, lerp(m, kept, under, band, 150, 650), (colour, "A"), 300, 650), scalar(m, "Opacity", 1.0, 150, 850), 450, 700)
    to_property(times(m, much, on_the_map, 600, 750), "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def build_flag():
    """A nation's flag on the cloth of a standard. The picture is painted in C++ and handed in as 'Flag'.
    The cloth shows from both sides and, like the old plain banners, carries a little light of its own so it reads in shadow."""
    m = new_material("M_Flag")
    m.set_editor_property("two_sided", True)
    picture = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0,
                   parameter_name="Flag",
                   texture=unreal.load_asset("/Engine/EngineResources/DefaultTexture"),
                   sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    # (A battered army's flag is dirtied, a very little: its colours are drawn toward a dark dun by "Fade". It is not
    # bleached: a faded black-white-red read as Poland's white and red. Its wear is told by its shape, and by soot,
    # which the cloth's own points carry as their colour: white where the cloth is clean.)
    cloth = lerp(m, (picture, "RGB"), vector(m, "Faded", (0.1, 0.09, 0.07, 1.0), -700, 180), scalar(m, "Fade", 0.0, -700, 260), -450, 60)
    # (Ruling 154; the art director's review of the haze.) The flag of an army only glimpsed through the haze: a
    # quarter of its colour is drained ("Drain") and a tenth of the haze's own colour lies over it ("Veiled", toward
    # "Veil"). Her rule is worked on the colours as they are seen, so the cloth is taken to the screen's own measure
    # for it and back again.
    seen = node(m, unreal.MaterialExpressionPower, -450, 600, const_exponent=0.4545)
    connect(cloth, "", seen, "Base")
    seen_weights = node(m, unreal.MaterialExpressionConstant3Vector, -450, 760, constant=unreal.LinearColor(0.299, 0.587, 0.114, 0.0))
    seen_grey = node(m, unreal.MaterialExpressionDotProduct, -300, 700)
    connect(seen, "", seen_grey, "A")
    connect(seen_weights, "", seen_grey, "B")
    veiled = lerp(m, lerp(m, seen, seen_grey, scalar(m, "Drain", 0.0, -300, 860), -150, 650),
                  vector(m, "Veil", (0.47, 0.5, 0.53, 1.0), -150, 860), scalar(m, "Veiled", 0.0, -150, 960), 0, 700)
    unseen = node(m, unreal.MaterialExpressionPower, 150, 700, const_exponent=2.2)
    connect(veiled, "", unseen, "Base")
    cloth = unseen
    cloth = times(m, cloth, node(m, unreal.MaterialExpressionVertexColor, -700, -150), -300, 0)
    to_property(cloth, "", unreal.MaterialProperty.MP_BASE_COLOR)
    glow = node(m, unreal.MaterialExpressionMultiply, -350, 300)
    connect(cloth, "", glow, "A")
    connect(scalar(m, "Glow", 0.5, -700, 350), "", glow, "B")
    to_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(scalar(m, "Roughness", 0.75, -700, 500), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(m)


def build_air_town():
    """The target of a raid seen close (the row flySharpTown; Battle/AirBattleTown.cpp): M_Flag as the air battle's ground wears
    it, its picture handed in as 'Flag', and the picture's fourth byte a light of its own: none where it is whole, and the
    less there is of it the hotter a burning house glows there, "Fire" times its colour."""
    m = new_material("M_AirTown")
    m.set_editor_property("two_sided", True)
    picture = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0,
                   parameter_name="Flag",
                   texture=unreal.load_asset("/Engine/EngineResources/DefaultTexture"),
                   sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    to_property(picture, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    burns = node(m, unreal.MaterialExpressionOneMinus, -450, 200)
    connect(picture, "A", burns, "")
    to_property(times(m, times(m, (picture, "RGB"), burns, -250, 150), scalar(m, "Fire", 2.5, -450, 350), -50, 200), "",
                unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(scalar(m, "Roughness", 0.92, -450, 500), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(m)


def build_air_town_or_tell():
    """M_AirTown is the row flySharpTown's alone: without it the target's close picture wears M_Flag, and a burning house is only as
    bright as the sun makes its colour. Whatever goes wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_air_town()
    except Exception:
        unreal.log_error("Theater Command: M_AirTown was not built (a bombed city's houses burn without a light of their own):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_AirTown"):
                eal.delete_asset(f"{MATERIALS}/M_AirTown")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_AirTown could not be removed:\n" + traceback.format_exc())


def build_air_vapour():
    """THE HIGH BOMBERS' TRAILS (release 2, the row flyGrandTrails; Battle/AirBattleVapour.cpp). One mesh of flat ribbons turned to
    the eye, laid each frame by Battle/AirVapour. A point's four texture places are the eight numbers of AirVapour::Numbers:
    where the dot is across and along its ribbon, how much ice the eye looks through, how old it is; then how the sun
    stands to it. The Custom node is Battle/AirVapourChip.inl as it stands (the cloud's drawings and test compile the same text
    as C++) and two readings of "Sheet", the lumps the ribbons are torn by. "SunInk" and "SkyInk" are the light of the day,
    "Thickness" how solid they are. Light of its own, see-through, seen from both sides, as the clouds are (M_CloudTurned)."""
    O = unreal.CustomMaterialOutputType
    m = new_material("M_AirVapour")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    text = _battle_text("AirVapourChip.inl") + """
// (the glue: one dot of one ribbon. The smaller copies of the sheet are picked by the way along it, and only a third by the
// way across: a far ribbon is a few dots wide, and picked by that its lumps would melt into one grey line)
FVapourChip AvChip;
AvChip.Pad = 0.0f;
float4 AvRibbon = float4(AvA.x, AvA.y, AvB.x * AvThick, AvB.y);
float4 AvLight = float4(AvC.x, AvC.y, AvD.x, AvD.y);
float4 AvAt = AvChip.Places(AvRibbon);
float4 AvDx = ddx(AvAt) * float4(0.35f, 1.0f, 0.35f, 1.0f);
float4 AvDy = ddy(AvAt) * float4(0.35f, 1.0f, 0.35f, 1.0f);
FVapourLook AvLook = AvChip.Look(AvRibbon, AvLight, Sheet.SampleGrad(SheetSampler, AvAt.xy, AvDx.xy, AvDy.xy),
    Sheet.SampleGrad(SheetSampler, AvAt.zw, AvDx.zw, AvDy.zw), AvSun, AvSky);
AvAlpha = AvLook.Alpha;
return AvLook.Colour;
"""
    stand = stand_in(True)
    sheet = node(m, unreal.MaterialExpressionTextureObjectParameter, -1100, -300, parameter_name="Sheet", texture=stand, sampler_type=sampler_for(stand))
    pins = {"Sheet": sheet}
    for which, name in enumerate(("AvA", "AvB", "AvC", "AvD")):
        pins[name] = node(m, unreal.MaterialExpressionTextureCoordinate, -1100, -100 + which * 100, coordinate_index=which)
    pins["AvSun"] = vector(m, "SunInk", (1.09, 0.96, 0.82, 1.0), -1100, 350)
    pins["AvSky"] = vector(m, "SkyInk", (0.18, 0.25, 0.35, 1.0), -1100, 550)
    pins["AvThick"] = scalar(m, "Thickness", 1.0, -1100, 750)
    dot = custom(m, -600, 0, "AirVapourChip", text, pins, (("AvAlpha", O.CMOT_FLOAT1),))
    to_property(dot, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(one_in(m, unreal.MaterialExpressionSaturate, (dot, "AvAlpha"), -300, 200), "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def build_air_vapour_or_tell():
    """M_AirVapour is the row flyGrandTrails' alone: without it the effects kit's own contrails are drawn, as before. Whatever goes
    wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_air_vapour()
    except Exception:
        unreal.log_error("Theater Command: M_AirVapour was not built (the high bombers' trails are the effects kit's, as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_AirVapour"):
                eal.delete_asset(f"{MATERIALS}/M_AirVapour")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_AirVapour could not be removed:\n" + traceback.format_exc())


# ---- Helpers for the larger materials: small sums written the way they are said ----------------

def _feed(material, target, pin, value):
    """Connects something to a pin of a node. A number is set as the pin's constant; a (node, output) pair or a node is wired."""
    if isinstance(value, (int, float)):
        target.set_editor_property("const_" + pin.lower(), float(value))
        return
    source, output = value if isinstance(value, tuple) else (value, "")
    connect(source, output, target, pin)


def node_from(material, kind, source, x, y, **properties):
    """A node with one input, fed from another node: a mask, for the most part."""
    n = node(material, kind, x, y, **properties)
    connect(*(source if isinstance(source, tuple) else (source, "")), n, "")
    return n


def lerp(material, a, b, alpha, x=0, y=0):
    n = node(material, unreal.MaterialExpressionLinearInterpolate, x, y)
    _feed(material, n, "A", a)
    _feed(material, n, "B", b)
    _feed(material, n, "Alpha", alpha)
    return n


def times(material, a, b, x=0, y=0):
    n = node(material, unreal.MaterialExpressionMultiply, x, y)
    _feed(material, n, "A", a)
    _feed(material, n, "B", b)
    return n


def plus(material, a, b, x=0, y=0):
    n = node(material, unreal.MaterialExpressionAdd, x, y)
    _feed(material, n, "A", a)
    _feed(material, n, "B", b)
    return n


def pair(material, a, b, x=0, y=0):
    """Two numbers side by side, as one value with two parts."""
    n = node(material, unreal.MaterialExpressionAppendVector, x, y)
    connect(*(a if isinstance(a, tuple) else (a, "")), n, "A")
    connect(*(b if isinstance(b, tuple) else (b, "")), n, "B")
    return n


def one_in(material, kind, source, x=0, y=0):
    n = node(material, kind, x, y)
    connect(*(source if isinstance(source, tuple) else (source, "")), n, "")
    return n


def leaning(material, sample, first, second, x=0, y=0):
    """Two channels of a picture that hold which way a surface leans, from 0..1 back to -1..1."""
    both = pair(material, (sample, first), (sample, second), x, y)
    return plus(material, times(material, both, 2.0, x + 200, y), -1.0, x + 400, y)


def sampler_for(texture):
    """The way a material must be told to read a picture, which depends on how the picture is stored."""
    settings = texture.get_editor_property("compression_settings")
    srgb = texture.get_editor_property("srgb")
    T, S = unreal.TextureCompressionSettings, unreal.MaterialSamplerType
    if settings == T.TC_NORMALMAP:
        return S.SAMPLERTYPE_NORMAL
    if settings == T.TC_MASKS:
        return S.SAMPLERTYPE_MASKS
    if settings == T.TC_GRAYSCALE:
        return S.SAMPLERTYPE_GRAYSCALE if srgb else S.SAMPLERTYPE_LINEAR_GRAYSCALE
    if settings == T.TC_ALPHA:
        return S.SAMPLERTYPE_ALPHA
    return S.SAMPLERTYPE_COLOR if srgb else S.SAMPLERTYPE_LINEAR_COLOR


def stand_in(numbers):
    """A picture of the engine's to stand in for one the game paints when it starts: one that holds colours, or one that holds plain numbers."""
    wanted = (unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR) if numbers \
        else (unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,)
    for path in ("/Engine/EngineMaterials/T_Default_Material_Grid_M", "/Engine/EngineMaterials/T_Default_MacroVariation",
                 "/Engine/EngineResources/DefaultTexture", "/Engine/MapTemplates/TilingNoise05", "/Engine/EngineResources/WhiteSquareTexture"):
        texture = unreal.load_asset(path)
        if texture is not None and sampler_for(texture) in wanted:
            return texture
    raise RuntimeError("no stand-in picture of the right kind was found among the engine's own")


def picture(material, name, uv, x, y, numbers=False):
    """A picture the game hands in by name when it starts."""
    texture = stand_in(numbers)
    n = node(material, unreal.MaterialExpressionTextureSampleParameter2D, x, y,
             parameter_name=name, texture=texture, sampler_type=sampler_for(texture))
    if uv is not None:
        connect(uv, "", n, "UVs")
    return n


def over(material, a, b, x=0, y=0):
    n = node(material, unreal.MaterialExpressionDivide, x, y)
    _feed(material, n, "A", a)
    _feed(material, n, "B", b)
    return n


def crowd_poses(m, colour):
    """THE MEN AS ONE CROWD (the true-scale plan's SO1, the vertex-animation form; the soldiers thread's bake, LandMen's
    BankBody). Each body set of men alike out there is one mesh at rest, drawn by instancing; every pose of the bank is
    in one picture handed in by C++ ("Poses", plain numbers kept as half floats, read texel by texel): a row a pose, a
    column a point of the mesh, each point's way from its rest (Unreal's units, his own axes) in the first "PoseCount"
    rows and its facing in the next as many. The mesh's second texture coordinate's U is the point's number (a whole
    number, which a half float holds exactly up to 2048: C++ keeps a set under that), "Columns" the picture's width,
    "Rows" its height (two rows a pose), "PoseCount" how many.

    The instance's own numbers say what he shows (LandMen's BankShow): 0 and 1 the two poses and 2 the share of the
    second (so he goes smoothly between them), 3 to 5 the same a frame before (BankShowBefore, for the anti-aliasing's
    sense of movement), and 6 to 8 his face's tone, which multiplies his skin's colour (the mesh's first texture
    coordinate's U is 1 on skin) in the sRGB the mesh keeps, as LandMen's MakeLook does for a skinned man.

    All of it is read where the points are placed (the vertex shader), at the picture's first level; the facing and the
    toned colour are carried to the pixels. Returns the toned colour (sRGB, to be made linear as any other) and his
    facing in the world, unit length, in place of the mesh's."""
    stand = stand_in(True)
    columns = scalar(m, "Columns", 1.0, -4200, 1600)
    rows = scalar(m, "Rows", 2.0, -4200, 1700)
    poses = scalar(m, "PoseCount", 1.0, -4200, 1800)
    point = node_from(m, unreal.MaterialExpressionComponentMask, node(m, unreal.MaterialExpressionTextureCoordinate, -4400, 1500, coordinate_index=1), -4200, 1500,
                      r=True, g=False, b=False, a=False)
    u = over(m, plus(m, point, 0.5, -4000, 1500), columns, -3850, 1550)
    numbers = {}

    def own(index, default=0.0):
        if index not in numbers:
            n = node(m, unreal.MaterialExpressionPerInstanceCustomData, -4200, 2000 + 100 * index, data_index=index)
            if default != 0.0:
                try:
                    n.set_editor_property("const_default_value", default)
                except Exception:  # (an engine that names it otherwise: his tone is always handed in)
                    pass
            numbers[index] = n
        return numbers[index]

    def read(row, x, y):
        """The picture's numbers at this point in row 'row' (a node)."""
        v = over(m, plus(m, row, 0.5, x - 300, y), rows, x - 150, y)
        n = node(m, unreal.MaterialExpressionTextureSampleParameter2D, x, y, parameter_name="Poses", texture=stand, sampler_type=sampler_for(stand),
                 mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL, const_mip_value=0)
        connect(pair(m, u, v, x - 100, y + 60), "", n, "UVs")
        return (n, "RGB")

    def to_world(v, x, y):
        n = node(m, unreal.MaterialExpressionTransform, x, y,
                 transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        connect(*(v if isinstance(v, tuple) else (v, "")), n, "")
        return n

    def moved(first, y):
        """His points' way from rest, in the world, by the own numbers first (pose A), first + 1 (pose B), first + 2 (B's share)."""
        a = read(own(first), -3500, y)
        b = read(own(first + 1), -3500, y + 150)
        return to_world(lerp(m, a, b, own(first + 2), -3200, y + 75), -3000, y + 75)

    now = moved(0, 2000)
    before = moved(3, 2400)
    # (the frame before, where the anti-aliasing asks: an engine without the switch, or naming its pins otherwise,
    # takes this frame's for both, said in the log)
    offset = now
    try:
        switch = node(m, unreal.MaterialExpressionPreviousFrameSwitch, -2700, 2200)
        for current_pin, previous_pin in (("Current Frame", "Previous Frame"), ("CurrentFrame", "PreviousFrame")):
            if mel.connect_material_expressions(now, "", switch, current_pin) and mel.connect_material_expressions(before, "", switch, previous_pin):
                offset = switch
                break
        if offset is not switch:
            unreal.log_warning("Theater Command: M_LandCrowd: the frame-before switch's pins were not found; the men's poses give the anti-aliasing this frame's only")
    except Exception as e:
        unreal.log_warning(f"Theater Command: M_LandCrowd: no frame-before switch ({e}); the men's poses give the anti-aliasing this frame's only")
    to_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    # His facing as posed (the rows after the positions), turned into the world, carried to the pixels and made unit long.
    fa = read(plus(m, own(0), poses, -3800, 2800), -3500, 2800)
    fb = read(plus(m, own(1), poses, -3800, 2950), -3500, 2950)
    facing = to_world(lerp(m, fa, fb, own(2), -3200, 2875), -3000, 2875)
    facing = one_in(m, unreal.MaterialExpressionNormalize, one_in(m, unreal.MaterialExpressionVertexInterpolator, facing, -2800, 2875), -2600, 2875)

    # His face's tone on his skin, worked where the points are and carried to the pixels.
    skin = node_from(m, unreal.MaterialExpressionComponentMask, node(m, unreal.MaterialExpressionTextureCoordinate, -4400, 3200, coordinate_index=0), -4200, 3200,
                     r=True, g=False, b=False, a=False)
    tone = pair(m, pair(m, own(6, 1.0), own(7, 1.0), -4000, 3300), own(8, 1.0), -3850, 3300)
    toned = one_in(m, unreal.MaterialExpressionVertexInterpolator, lerp(m, colour, times(m, colour, tone, -3600, 3300), skin, -3400, 3250), -3200, 3250)
    return toned, facing


def build_land_crowd_or_tell():
    """SO1: M_LandCrowd (M_MapSurface's paint on the pose bank's men drawn as instances: crowd_poses) is the ground
    battle's alone, and the battle falls back to a mesh a set and pose without it (LandBattle's BankCopyFor; mid men
    then skinned as before): whatever goes wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_map_surface("M_LandCrowd", crowd=True, field=True, grained=False, wears=False)
    except Exception:
        unreal.log_error("Theater Command: M_LandCrowd was not built (far men are drawn a mesh a pose, mid men skinned):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandCrowd"):
                eal.delete_asset(f"{MATERIALS}/M_LandCrowd")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandCrowd could not be removed:\n" + traceback.format_exc())


def _map_sky_text(full):
    """The text of the Custom node that lays the weather over the campaign map: Campaign/MapSkyInk.inl, its words turned into the
    shader's, and the glue that hands it one point (Tools/map_sky compiles it in the cloud). full: with mist and rain."""
    ink = _shader_words("../Campaign/MapSkyInk.inl").replace("SK_BRANCH if (", "[branch] if (").replace("SK_GIVEN(Weather)", "Weather, WeatherSampler")
    if "SK_" in ink.split("struct MapSkyFns", 1)[1]:
        raise RuntimeError("Campaign/MapSkyInk.inl holds a word that _map_sky_text does not know")
    # (the slopes with the bias that the engine gives every picture it reads itself; the world's X is north and its Y east)
    return ink + """
// (the glue: one point of the map)
MapSkyFns Sk;
float SkSharp = exp2(View.MaterialTextureMipBias);
float2 SkStep = float2(SkyEye.y, SkyEye.x);
""" + ("""float2 SkPixel = View.ViewSizeAndInvSize.zw * SkSharp;
return Sk.Over(SkyC, SkyRead.x * SkyOn, SkyRead.y * SkyOn, SkyView, 1.0f, SkyAt, ddx(SkStep) * SkSharp, ddy(SkStep) * SkSharp, SkyTravel, SkyScreen, SkPixel,
	SkyShadeDim, SkyDrain, SkyCast, SkyDim, SkyMist, SkyMists, SkyPuffs, SkyPuff, SkySheets, SkySheet, RainTiles, RainFall, SkyRainInk, SkyRain, Weather, WeatherSampler);
""" if full else """return Sk.Over(SkyC, SkyRead.x * SkyOn, SkyRead.y * SkyOn, SkyView, 0.0f, SkyAt, ddx(SkStep) * SkSharp, ddy(SkStep) * SkSharp, SkyTravel, float2(0.0f, 0.0f), float2(0.0f, 0.0f),
	SkyShadeDim, SkyDrain, SkyCast, SkyDim, float3(0.0f, 0.0f, 0.0f), 0.0f, SkyPuffs, SkyPuff, SkySheets, SkySheet, float4(0.0f, 0.0f, 0.0f, 0.0f), float4(0.0f, 0.0f, 0.0f, 0.0f),
	float3(0.0f, 0.0f, 0.0f), 0.0f, Weather, WeatherSampler);
""")


# The weather's own numbers, as they are made (UpdateSky in CampaignMapActor.cpp sets them); the second table is that of the mist and
# the rain, which only the ground and the sea wear.
SKY_NUMBERS = {"SkyOn": 0.0, "SkyView": 0.0, "SkyTravel": 0.0, "SkyShadeDim": 0.72, "SkyDrain": 0.32, "SkyCast": (0.89, 0.977, 1.117, 1.0), "SkyDim": 0.57,
               "SkyPuffs": 0.12, "SkyPuff": (0.871, 0.896, 0.93, 1.0), "SkySheets": 0.095, "SkySheet": (0.617, 0.658, 0.73, 1.0)}
SKY_FALLING = {"SkyMist": (0.617, 0.658, 0.701, 1.0), "SkyMists": 0.02, "RainTiles": (3.125, 1.953, 0.0, 0.0), "RainFall": (0.0, 0.0, 0.0, 0.0),
               "SkyRainInk": (0.776, 0.823, 0.888, 1.0), "SkyRain": 0.2}


def sky_over(m, c, place, x, y, full=True):
    """The weather over the campaign map: sky_in_nodes' picture, sum for sum, worked out only where there is weather
    (Campaign/MapSkyInk.inl; Brian, 25 December 2026: "i dont want to compromise the graphics but finding ways to make it run
    smoother"). A material's nodes are all worked out at every point it covers; the text of a Custom node steps over what is behind an
    "if". So where the sky is clear, one picture is read and that is all.

    With TC_SKY_NODES set the nodes themselves are laid: for the cloud's tools that work a graph out as numbers, and for
    Tools/map_sky, which lays the two beside each other. Whoever changes the weather's look changes both."""
    import os
    if os.environ.get("TC_SKY_NODES"):
        return sky_in_nodes(m, c, place, x, y, full)
    MASK = unreal.MaterialExpressionComponentMask
    east = node_from(m, MASK, place, x, y, r=False, g=True, b=False, a=False)
    north = node_from(m, MASK, place, x, y + 120, r=True, g=False, b=False, a=False)
    frame = vector(m, "SkyFrame", (0.0, 0.0, 0.0, 0.0), x, y + 260)
    sky = picture(m, "Sky", pair(m, plus(m, times(m, east, (frame, "R"), x + 200, y), (frame, "G"), x + 350, y),
                                 plus(m, times(m, north, (frame, "B"), x + 200, y + 120), (frame, "A"), x + 350, y + 120), x + 500, y), x + 650, y, numbers=True)
    # (Where the point lies as plain numbers, for a Custom node takes no more: the world's own hold more places. In turns after which
    # both of the weather's pictures begin again, so that no turn's end is seen however wide the world.)
    turns = pair(m, one_in(m, unreal.MaterialExpressionFrac, times(m, east, 1.0 / 327600.0, x + 200, y + 400), x + 350, y + 400),
                 one_in(m, unreal.MaterialExpressionFrac, times(m, north, 1.0 / 1800.0, x + 200, y + 520), x + 350, y + 520), x + 500, y + 450)
    shapes = stand_in(True)
    pins = {"SkyC": c, "SkyRead": sky, "SkyAt": turns, "SkyEye": eye_relative(m, x + 200, y + 700)}
    if full:
        pins["SkyScreen"] = node(m, unreal.MaterialExpressionScreenPosition, x + 200, y + 850)
    for k, (name, value) in enumerate({**SKY_NUMBERS, **(SKY_FALLING if full else {})}.items()):
        # (a parameter's own first output is its three colours: the rain's four numbers are taken whole)
        pins[name] = scalar(m, name, value, x + 650, y + 400 + 130 * k) if isinstance(value, float) else \
            (vector(m, name, value, x + 650, y + 400 + 130 * k), "RGBA" if name.startswith("Rain") else "")
    pins["Weather"] = node(m, unreal.MaterialExpressionTextureObjectParameter, x + 200, y + 1000, parameter_name="Weather", texture=shapes, sampler_type=sampler_for(shapes))
    return custom(m, x + 1100, y, "MapSky", _map_sky_text(full), pins, ())


def sky_in_nodes(m, c, place, x, y, full=True):
    """THE WEATHER'S SKY (Brian, 16 November 2026: "weather and cloud cover would be interesting parts to. if the
    weather is bad then you cant do bombing raids and airplanes are grounded"; ruling 127; the art director's
    weather-sky brief). Each month every weather zone is clear, in cloud, or closed. Most of the time he sees only
    the weather's light on the ground: under cloud, soft shadows drift over about two fifths of it; under a closed
    sky the whole zone sits under an even lid, dimmer, cooler, a third of its colour drained, with thin flat bands of
    mist, and rain. In the sky view ("SkyView", nothing at rest) the cloud itself is drawn flat on the map: white
    broken cloud up and left of its shadows, or one pale grey sheet over a closed zone.

    Where each sky lies is in the "Sky" picture, read by where a point stands on the table ("SkyFrame"): its red is
    cloud and its green a closed sky, soft at the zones' edges. The shapes come from one picture that repeats,
    "Weather": red soft cloud shapes, green the billow inside a cloud, blue long flat bands of mist, alpha thin
    streaks of rain (or flakes of snow). It drifts east by the game's own clock ("SkyTravel"). All of it is nothing
    until the game says "SkyOn": a flag, a plate and a piece never wear it."""
    east = node_from(m, unreal.MaterialExpressionComponentMask, place, x, y, r=False, g=True, b=False, a=False)
    north = node_from(m, unreal.MaterialExpressionComponentMask, place, x, y + 120, r=True, g=False, b=False, a=False)
    frame = vector(m, "SkyFrame", (0.0, 0.0, 0.0, 0.0), x, y + 260)
    sky = picture(m, "Sky", pair(m, plus(m, times(m, east, (frame, "R"), x + 200, y), (frame, "G"), x + 350, y),
                                 plus(m, times(m, north, (frame, "B"), x + 200, y + 120), (frame, "A"), x + 350, y + 120), x + 500, y), x + 650, y, numbers=True)
    on = scalar(m, "SkyOn", 0.0, x + 650, y + 260)
    cloud = times(m, (sky, "R"), on, x + 850, y)
    closed = times(m, (sky, "G"), on, x + 850, y + 120)
    view = scalar(m, "SkyView", 0.0, x + 850, y + 260)
    upwind = plus(m, east, times(m, scalar(m, "SkyTravel", 0.0, x, y + 420), -1.0, x + 100, y + 420), x + 250, y + 420)

    def weather(wide, high, off_east, off_north, xx, yy):
        return picture(m, "Weather", pair(m, times(m, plus(m, upwind, off_east, xx, yy), 1.0 / wide, xx + 150, yy),
                                          times(m, plus(m, north, off_north, xx, yy + 120), 1.0 / high, xx + 150, yy + 120), xx + 300, yy), xx + 450, yy, numbers=True)

    def grey_of(v, xx, yy):
        weights = node(m, unreal.MaterialExpressionConstant3Vector, xx, yy, constant=unreal.LinearColor(0.3, 0.59, 0.11, 0.0))
        grey = node(m, unreal.MaterialExpressionDotProduct, xx + 150, yy)
        _feed(m, grey, "A", v)
        connect(weights, "", grey, "B")
        return grey

    # Cloud, at rest: shadows about 75 km across, wider than tall, soft edged; under one the ground is darker and a
    # little drained.
    shapes = weather(2520.0, 1800.0, 0.0, 0.0, x, y + 600)
    shaded = times(m, lerp(m, c, grey_of(c, x + 700, y + 760), 0.12, x + 900, y + 700), scalar(m, "SkyShadeDim", 0.72, x + 900, y + 820), x + 1050, y + 700)
    c = lerp(m, c, shaded, times(m, (shapes, "R"), cloud, x + 700, y + 600), x + 1200, y + 600)
    # Closed, at rest: the lid.
    lid = times(m, times(m, lerp(m, c, grey_of(c, x + 700, y + 1060), scalar(m, "SkyDrain", 0.32, x + 700, y + 1160), x + 900, y + 1000),
                         vector(m, "SkyCast", (0.89, 0.977, 1.117, 1.0), x + 900, y + 1120), x + 1050, y + 1000), scalar(m, "SkyDim", 0.57, x + 1050, y + 1120), x + 1200, y + 1000)
    if full:
        mist = weather(5200.0, 600.0, 300.0, 170.0, x, y + 1350)
        lid = lerp(m, lid, vector(m, "SkyMist", (0.617, 0.658, 0.701, 1.0), x + 700, y + 1480),
                   times(m, (mist, "B"), scalar(m, "SkyMists", 0.02, x + 700, y + 1580), x + 900, y + 1400), x + 1350, y + 1200)
    c = lerp(m, c, lid, closed, x + 1500, y + 900)
    # The sky view. Cloud: puffs up and left of their shadows, with a soft billow inside, and clear ground between.
    puffs = weather(2520.0, 1800.0, 45.0, -45.0, x, y + 1800)
    much = times(m, times(m, (puffs, "R"), plus(m, times(m, (puffs, "G"), 0.5, x + 500, y + 1900), 0.75, x + 600, y + 1900), x + 700, y + 1800),
                 scalar(m, "SkyPuffs", 0.12, x + 700, y + 1950), x + 850, y + 1800)
    c = lerp(m, c, vector(m, "SkyPuff", (0.871, 0.896, 0.93, 1.0), x + 850, y + 2000), times(m, much, times(m, cloud, view, x + 850, y + 2120), x + 1000, y + 1900), x + 1650, y + 1500)
    # Closed: one pale grey sheet, a little thicker here and thinner there so that it is not flat.
    sheet = times(m, plus(m, times(m, (shapes, "R"), 0.25, x + 700, y + 2300), 0.75, x + 800, y + 2300), scalar(m, "SkySheets", 0.095, x + 800, y + 2420), x + 950, y + 2300)
    c = lerp(m, c, vector(m, "SkySheet", (0.617, 0.658, 0.73, 1.0), x + 950, y + 2500), times(m, sheet, times(m, closed, view, x + 950, y + 2620), x + 1100, y + 2400), x + 1800, y + 1900)
    if full:
        # Rain (snow in the winter months) under a closed sky: one cheap layer across the screen, laid on the ground
        # and the sea only. "RainTiles" is how many of the picture the view is across and down; "RainFall" is how far
        # it has fallen, by the game's clock.
        screen = node(m, unreal.MaterialExpressionScreenPosition, x, y + 2800)
        tiles = node_from(m, unreal.MaterialExpressionComponentMask, vector(m, "RainTiles", (3.125, 1.953, 0.0, 0.0), x, y + 2950), x + 200, y + 2950, r=True, g=True, b=False, a=False)
        fall = node_from(m, unreal.MaterialExpressionComponentMask, vector(m, "RainFall", (0.0, 0.0, 0.0, 0.0), x, y + 3100), x + 200, y + 3100, r=True, g=True, b=False, a=False)
        drops = picture(m, "Weather", plus(m, times(m, screen, tiles, x + 400, y + 2850), fall, x + 550, y + 2900), x + 700, y + 2850, numbers=True)
        c = lerp(m, c, vector(m, "SkyRainInk", (0.776, 0.823, 0.888, 1.0), x + 900, y + 3000),
                 times(m, (drops, "A"), times(m, closed, scalar(m, "SkyRain", 0.2, x + 900, y + 3120), x + 1050, y + 3050), x + 1200, y + 2900), x + 1950, y + 2400)
    return c


def build_land():
    """The land. Its colour comes from pictures the game paints when it starts (CampaignGround.cpp), one pixel
    for every point of the terrain: the bare ground, the nations' paint, the lie of the land and where rock,
    snow and sand show through. Over that goes fine detail that repeats: grass, tree-tops, rock, sand."""
    m = new_material("M_Land")
    m.set_editor_property("tangent_space_normal", False)  # the picture says which way the ground leans in the world
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -3000, 0)
    tint = picture(m, "Tint", uv, -2600, -250)
    # The ownership paint (the art director's brief of 15 November 2026). Occupied ground keeps soft pinstripes of
    # its lawful owner's colour under its holder's: woven into the stain, not ruled over it. They fall to the right,
    # at right angles to the fog's ruled lines, sixteen pixels apart at working height (0.38 of the fog's spacing)
    # and four tenths of that wide, each edge fading over a quarter of the stripe's width. The picture says where
    # the ground is occupied and what colour a stripe takes there (the holder's stain mixed toward the owner's).
    # From higher, as the stripes close to less than eight pixels apart, they go into their flat average, and
    # below five they are that alone: so nothing shimmers. None on fogged ground.
    occupied = picture(m, "Occupied", uv, -2600, -3000)
    stripe_place = world_uv(m, "StripeTiling", 0.0158, -3000, -3300)
    stripe_one = node_from(m, unreal.MaterialExpressionComponentMask, stripe_place, -2400, -3300, r=True, g=False, b=False, a=False)
    stripe_other = node_from(m, unreal.MaterialExpressionComponentMask, stripe_place, -2400, -3220, r=False, g=True, b=False, a=False)
    stripe_along = plus(m, stripe_one, times(m, stripe_other, -1.0, -2250, -3220), -2100, -3260)
    stripe_off = one_in(m, unreal.MaterialExpressionAbs, plus(m, one_in(m, unreal.MaterialExpressionFrac, stripe_along, -1950, -3260), -0.5, -1800, -3260), -1650, -3260)
    stripe = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, times(m, stripe_off, -1.0, -1500, -3260), 0.25, -1350, -3260), 10.0, -1200, -3260), -1050, -3260)
    stripe_closeness = plus(m, one_in(m, unreal.MaterialExpressionAbs, one_in(m, unreal.MaterialExpressionDDX, stripe_along, -1950, -3400), -1800, -3400),
                            one_in(m, unreal.MaterialExpressionAbs, one_in(m, unreal.MaterialExpressionDDY, stripe_along, -1950, -3480), -1800, -3480), -1650, -3440)
    stripe_far = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, stripe_closeness, -0.125, -1500, -3440), 13.33, -1350, -3440), -1200, -3440)
    fog_picture = picture(m, "Fog", uv, -2600, -1800, numbers=True)
    striped = times(m, times(m, lerp(m, stripe, 0.4, stripe_far, -900, -3350), (occupied, "A"), -750, -3350),
                    times(m, scalar(m, "Stripes", 1.0, -900, -3200), one_in(m, unreal.MaterialExpressionOneMinus, (fog_picture, "R"), -900, -3120), -750, -3160), -600, -3300)
    # The detail, at two sizes so that its repeat does not show. (It is read here, ahead of its use, because the
    # shading of the hills, the edges of the woods and the lie of the fields are roughened by it.)
    fine_uv = world_uv(m, "DetailTiling", 0.0052, -3000, 700)
    coarse_uv = world_uv(m, "DetailTilingCoarse", 0.00137, -3000, 1000)
    fine = picture(m, "Detail", fine_uv, -2300, 700, numbers=True)
    coarse = picture(m, "Detail", coarse_uv, -2300, 1000, numbers=True)
    # (Beyond Europe the heights are known only every two map units, and the edge between a lit slope and a shaded
    # one ran in straight steps a cell long. There the place the shading and the rock are read at is shaken by the
    # fine detail, by about half a cell: "ReliefJitter" is that in the picture's own measure, and nothing in Europe.)
    jitter = vector(m, "ReliefJitter", (0.0, 0.0, 0.0, 0.0), -3300, 150)
    # (The art director's round 32: in West Texas the steps were back, about seven points long. The detail the place
    # was shaken by is a quiet grain round its middle grey: it moved the place by a sixth of a cell and broke
    # nothing. The place is now shaken by a number of its own, made from where the point lies on a grid of thirds of
    # a cell, which runs evenly from nought to one: by a little over half a cell each way. "ReliefJitter" carries
    # the shake in its red and green and that grid in its blue and alpha; all four are nothing in Europe.)
    third = one_in(m, unreal.MaterialExpressionFloor, times(m, uv, pair(m, (jitter, "B"), (jitter, "A"), -3250, 420), -3150, 420), -3050, 420)
    third_x = node_from(m, unreal.MaterialExpressionComponentMask, third, -2950, 400, r=True, g=False, b=False, a=False)
    third_y = node_from(m, unreal.MaterialExpressionComponentMask, third, -2950, 480, r=False, g=True, b=False, a=False)

    def scattered(u, v, plus_by, x, y):
        inner = one_in(m, unreal.MaterialExpressionFrac, plus(m, plus(m, times(m, u, 0.06711056, x, y), times(m, v, 0.00583715, x, y + 60), x + 100, y), plus_by, x + 200, y), x + 300, y)
        return one_in(m, unreal.MaterialExpressionFrac, times(m, inner, 52.9829189, x + 400, y), x + 500, y)
    shake = times(m, plus(m, pair(m, scattered(third_x, third_y, 0.0, -2850, 400), scattered(third_y, third_x, 0.37, -2850, 520), -2250, 460), -0.5, -2150, 460),
                  pair(m, (jitter, "R"), (jitter, "G"), -3150, 150), -2050, 200)
    # (The art director, 19 November 2026: from the nearest eye each third of a cell showed as a square about ten
    # points across, a checker along every edge of light and shade on Idaho's hills: its shading was read from a place
    # of its own. The throw is now blended between a third and its neighbours, eased at the joins, so the place moves
    # smoothly across the ground and no third has an edge. Blended throws keep to the middle more than single ones,
    # so the reach is half as much again: "ReliefShakeReach". "ReliefShakeSmooth" at nought is the old square shake.)
    # (Her ruling the same day: at that reach every edge of shade still showed a fine saw of steps from the usual
    # height, three or four points each: the read was moved by up to three quarters of a cell across a third of
    # one, and the edge folded back on itself. With no shake at all the land looked airbrushed. The reach is a half.)
    shake_place = times(m, uv, pair(m, (jitter, "B"), (jitter, "A"), -3250, 5200), -3150, 5200)
    shake_part = one_in(m, unreal.MaterialExpressionFrac, shake_place, -3050, 5200)
    shake_ease = times(m, times(m, shake_part, shake_part, -2950, 5200), plus(m, times(m, shake_part, -2.0, -2950, 5300), 3.0, -2850, 5300), -2750, 5250)
    ease_x = node_from(m, unreal.MaterialExpressionComponentMask, shake_ease, -2650, 5200, r=True, g=False, b=False, a=False)
    ease_y = node_from(m, unreal.MaterialExpressionComponentMask, shake_ease, -2650, 5300, r=False, g=True, b=False, a=False)

    def thrown(dx, dy, x, y):
        cx = plus(m, third_x, float(dx), x, y) if dx else third_x
        cy = plus(m, third_y, float(dy), x, y + 60) if dy else third_y
        return pair(m, scattered(cx, cy, 0.0, x + 100, y), scattered(cy, cx, 0.37, x + 100, y + 120), x + 700, y + 60)
    throw_near = lerp(m, thrown(0, 0, -2500, 5400), thrown(1, 0, -2500, 5700), ease_x, -1700, 5550)
    throw_far = lerp(m, thrown(0, 1, -2500, 6000), thrown(1, 1, -2500, 6300), ease_x, -1700, 6150)
    throw = lerp(m, throw_near, throw_far, ease_y, -1550, 5850)
    smooth_shake = times(m, times(m, plus(m, throw, -0.5, -1450, 5850), scalar(m, "ReliefShakeReach", 0.5, -1450, 5950), -1350, 5850),
                         pair(m, (jitter, "R"), (jitter, "G"), -1450, 6050), -1250, 5900)
    shake = lerp(m, shake, smooth_shake, scalar(m, "ReliefShakeSmooth", 1.0, -1250, 6000), -1150, 5900)
    relief_uv = plus(m, uv, shake, -2800, 150)
    # (Tried and taken out: shaking the ground's own colour on the world's coarse sheet by the coarser detail, against
    # the straight valleys of New England seen from high up. It combed the coasts and the woods and left the valleys
    # as they were: they are the Hudson, the Green Mountains and the Connecticut, which do run north and south.)
    ground = picture(m, "Ground", uv, -2600, -500)
    relief = picture(m, "Relief", relief_uv, -2600, 0, numbers=True)
    masks = picture(m, "Masks", relief_uv, -2600, 250, numbers=True)
    # (Her trim of round 29: under whole snow a stripe was up to a tenth darker than the snow beside it, and read like
    # a venetian blind. Where the snow lies whole it lies less thin on a stripe, which takes the darkness out; and
    # the stripe's colour is carried further from its holder's, so that it is warmer than its ground, not darker.)
    snow_whole = one_in(m, unreal.MaterialExpressionSaturate, times(m, (masks, "G"), 6.67, -1650, -3100), -1500, -3100)
    # (only where it lies deep: measured, a little of this goes a long way on open snow, and where the snow is thin,
    # at Kiev in January, the stripe needs none of it)
    snow_deep = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, (masks, "G"), -0.095, -1800, -3180), 40.0, -1650, -3180), -1500, -3180)
    stripe_colour = one_in(m, unreal.MaterialExpressionSaturate,
                           plus(m, (tint, "RGB"), times(m, plus(m, (occupied, "RGB"), times(m, (tint, "RGB"), -1.0, -1350, -3050), -1200, -3050),
                                                        plus(m, times(m, snow_deep, scalar(m, "StripesSnowWarm", 0.06, -1350, -2950), -1200, -2950), 1.0, -1050, -2950), -900, -3000), -750, -3050), -600, -3050)
    tint_rgb = lerp(m, (tint, "RGB"), stripe_colour, striped, -450, -3200)

    # The nation's colour is a stain over the bare ground: a wash everywhere (thicker for a nation of little colour,
    # which the Relief picture's alpha says) and a band along the national frontier (the Tint picture's alpha).
    # "Flat" lays the stain on whole, for the map view that shows the countries in flat colour.
    # (The art director's round 31, "blue beside gold": beyond Europe a blue or violet paint mixed into warm ground
    # cancels to grey, and Argentina read as ice. Such a country is marked in the same alpha as the boost, as a half
    # added: its ripe wheat, its trees and its palest ground take no wash, so that the blue lies beside the land's
    # warmth and not in it.)
    cool_paint = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, (relief, "A"), -0.45, -2300, -1000), 40.0, -2200, -1000), -2100, -1000)
    boost = plus(m, (relief, "A"), times(m, cool_paint, -0.5, -2300, -920), -2200, -920)
    wash = times(m, scalar(m, "Wash", 0.34, -2300, -760), plus(m, boost, 1.0, -2300, -700), -2150, -730)
    band = times(m, (tint, "A"), scalar(m, "Band", 0.4, -2300, -640), -2150, -640)
    stain = one_in(m, unreal.MaterialExpressionSaturate, plus(m, wash, band, -2050, -690), -1950, -690)
    stain = lerp(m, stain, 1.0, scalar(m, "Flat", 0.0, -2050, -600), -1850, -660)
    stain = times(m, stain, scalar(m, "Politics", 0.94, -1850, -570), -1750, -630)
    c = lerp(m, (ground, "RGB"), tint_rgb, stain, -2000, -400)
    cover = picture(m, "Cover", uv, -2600, 500, numbers=True)

    # Farmland: a quilt of fields on the low ground. Every field has a tone of its own, from pasture through
    # wheat to plough, read from a picture with one pixel to a field; the rows lean and wander a little so that it
    # is no chessboard. The quilt multiplies whatever is under it, so a nation's fields are still its own colour.
    # Small fields with hedges round them in the west, great open ones on the eastern plains.
    place = world_uv(m, "FieldTiling", 0.03, -3000, 1500)  # (a small field is a strip about three map units long and one wide)
    east0 = node(m, unreal.MaterialExpressionComponentMask, -2900, 1500, r=True, g=False, b=False, a=False)
    connect(place, "", east0, "")
    south0 = node(m, unreal.MaterialExpressionComponentMask, -2900, 1600, r=False, g=True, b=False, a=False)
    connect(place, "", south0, "")
    # Every province's fields are turned by an angle of its own and are a little larger or smaller than the next
    # province's (a picture the game paints says how, read without smoothing): the province lines are the natural
    # breaks between one field system and another, and the land is no tiled floor.
    lie = picture(m, "Lie", uv, -3000, 1750, numbers=True)
    cosine = plus(m, times(m, (lie, "R"), 2.0, -2800, 1750), -1.0, -2700, 1750)
    sine = plus(m, times(m, (lie, "G"), 2.0, -2800, 1850), -1.0, -2700, 1850)
    size = plus(m, times(m, (lie, "B"), -0.7, -2800, 1950), 1.35, -2700, 1950)  # 1.21 (small blocks) down to 0.79 (large)
    # (The whole-world map: the New World's fields are squares laid on the compass. Where the lie picture says "no
    # turn at all", to the last figure, the rows are not slanted, do not wander, are not strips and are not bonded
    # like brick. No province of Europe is given that turn.)
    square = times(m, one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, (lie, "R"), -0.998, -3300, 2100), 1000.0, -3150, 2100), -3000, 2100),
                   one_in(m, unreal.MaterialExpressionSaturate,
                          plus(m, times(m, one_in(m, unreal.MaterialExpressionAbs, plus(m, (lie, "G"), -0.502, -3300, 2200), -3150, 2200), -400.0, -3000, 2200), 1.0, -2850, 2200), -2700, 2200),
                   -2550, 2150)
    slant = one_in(m, unreal.MaterialExpressionOneMinus, square, -2400, 2150)
    # (a square's size is fixed: its blue says instead how wholly the country is square-field country, see "FieldsFlat")
    size = lerp(m, size, 1.0, square, -2550, 2000)
    east = times(m, plus(m, times(m, east0, cosine, -2600, 1500), times(m, south0, sine, -2600, 1560), -2500, 1500), size, -2400, 1500)
    south = times(m, plus(m, times(m, south0, cosine, -2600, 1640), times(m, times(m, east0, sine, -2600, 1700), -1.0, -2550, 1700), -2500, 1640), size, -2400, 1640)
    rows = pair(m, plus(m, east, times(m, times(m, south, 0.33, -2500, 1560), slant, -2420, 1560), -2350, 1500),
                times(m, plus(m, south, times(m, times(m, east, -0.22, -2500, 1660), slant, -2420, 1660), -2350, 1620), lerp(m, 1.389, 1.0, square, -2300, 1700), -2200, 1620), -2050, 1550)
    rows = plus(m, rows, times(m, times(m, leaning(m, coarse, "R", "G", -2300, 1800), scalar(m, "FieldWander", 0.3, -2000, 1900), -1700, 1800), slant, -1600, 1800), -1500, 1600)
    # Fields are strips, two to four times as long as they are wide, and each row of them is set off from the
    # last like a course of bricks, so that four corners seldom meet and the land does not read as squares.
    row_u = node(m, unreal.MaterialExpressionComponentMask, -1450, 1750, r=True, g=False, b=False, a=False)
    connect(rows, "", row_u, "")
    row_v = times(m, node_from(m, unreal.MaterialExpressionComponentMask, rows, -1450, 1850, r=False, g=True, b=False, a=False),
                  lerp(m, scalar(m, "FieldStrip", 2.2, -1450, 1950), 1.0, square, -1400, 2000), -1350, 1850)
    course = one_in(m, unreal.MaterialExpressionFloor, row_v, -1250, 1950)
    # ("FieldBond" is how far each course is set off. Release 2's tc.Map.TrueFields brings a picture of farmland whole, its
    # own strips, hedges and tracks in it (Campaign/MapFields.h), and sets it to nought, "FieldStrip" to one and
    # "FieldsCrisp" high: a country has small fields or great ones there, and never the one seen through the other.)
    rows = pair(m, plus(m, row_u, times(m, times(m, course, scalar(m, "FieldBond", 0.37, -1300, 2050), -1150, 1950), slant, -1100, 1950), -1050, 1750), row_v, -950, 1800)
    small = picture(m, "Fields", times(m, rows, 1.0 / 64.0, -1300, 1500), -1100, 1500, numbers=True)
    large = picture(m, "Fields", plus(m, times(m, rows, 0.42 / 64.0, -1300, 1700), 0.37, -1150, 1700), -950, 1700, numbers=True)
    greatness = one_in(m, unreal.MaterialExpressionSaturate,
                       plus(m, times(m, plus(m, (cover, "G"), -0.5, -1150, 1420), scalar(m, "FieldsCrisp", 1.0, -1150, 1360), -1000, 1420), 0.5, -900, 1420), -800, 1420)
    tone = times(m, lerp(m, (small, "RGB"), (large, "RGB"), greatness, -750, 1600), 2.0, -600, 1600)
    # (And the squares are the prairie's wheat, fallow and green, in place of Europe's pasture, wheat and plough.
    # A square is read on a grid of its own: the great open fields' grid where the fields are great, the small
    # fields' where they are small, never a blend of the two. About a third of the squares are split into halves or
    # quarters, each part with a crop of its own; one part in five is green, the rest wheat and fallow.)
    big = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, (cover, "G"), -0.5, -1300, 2500), 1000.0, -1150, 2500), -1000, 2500)
    grid = lerp(m, rows, plus(m, times(m, rows, 0.42, -1300, 2600), 0.37 * 64.0, -1150, 2600), big, -850, 2550)
    square_of = one_in(m, unreal.MaterialExpressionFloor, grid, -700, 2500)
    cell = one_in(m, unreal.MaterialExpressionFrac, grid, -700, 2620)
    # (The art director's ruling of 19 November 2026: "merge 1 to 4 squares into rectangles so it reads as
    # patchwork". The squares are taken in blocks of two by two, and each block throws its own dice: a quarter of the
    # blocks are one field, a quarter two fields side by side, a quarter one above the other, and a quarter four
    # single squares. A joined field reads its crop at the block's own corner, so its squares are one colour.
    # "SquareJoin" at nought lays every square alone, as before.)
    block = times(m, one_in(m, unreal.MaterialExpressionFloor, times(m, square_of, 0.5, -700, 2380), -550, 2380), 2.0, -400, 2380)
    block_dice = picture(m, "Fields", times(m, plus(m, block, 0.5, -250, 2380), 1.0 / 64.0, -100, 2380), 50, 2380, numbers=True)
    join_u = one_in(m, unreal.MaterialExpressionSaturate,
                    times(m, plus(m, one_in(m, unreal.MaterialExpressionFrac, times(m, (block_dice, "R"), 23.1, 200, 2340), 300, 2340), -0.5, 400, 2340), 1000.0, 500, 2340), 600, 2340)
    join_v = one_in(m, unreal.MaterialExpressionSaturate,
                    times(m, plus(m, one_in(m, unreal.MaterialExpressionFrac, times(m, (block_dice, "G"), 31.7, 200, 2420), 300, 2420), -0.5, 400, 2420), 1000.0, 500, 2420), 600, 2420)
    joined = scalar(m, "SquareJoin", 1.0, 600, 2300)
    home = pair(m,
                lerp(m, node_from(m, unreal.MaterialExpressionComponentMask, square_of, 700, 2340, r=True, g=False, b=False, a=False),
                     node_from(m, unreal.MaterialExpressionComponentMask, block, 700, 2380, r=True, g=False, b=False, a=False),
                     times(m, join_u, joined, 750, 2300), 850, 2340),
                lerp(m, node_from(m, unreal.MaterialExpressionComponentMask, square_of, 700, 2420, r=False, g=True, b=False, a=False),
                     node_from(m, unreal.MaterialExpressionComponentMask, block, 700, 2460, r=False, g=True, b=False, a=False),
                     times(m, join_v, joined, 750, 2460), 850, 2420),
                1000, 2380)
    lot = picture(m, "Fields", times(m, plus(m, home, 0.5, -550, 2500), 1.0 / 64.0, -400, 2500), -250, 2500, numbers=True)
    # (which squares are split, and how: a third of them; of those, half in two and half in four)
    dice = one_in(m, unreal.MaterialExpressionFrac, times(m, (lot, "R"), 13.7, -100, 2480), 50, 2480)
    split = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, times(m, dice, -1.0, 200, 2480), 0.33, 300, 2480), 1000.0, 400, 2480), 550, 2480)
    dice2 = one_in(m, unreal.MaterialExpressionFrac, times(m, (lot, "G"), 29.3, -100, 2580), 50, 2580)
    in_four = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, dice2, -0.5, 200, 2580), 1000.0, 300, 2580), 450, 2580)
    dice3 = one_in(m, unreal.MaterialExpressionFrac, times(m, (lot, "B"), 17.1, -100, 2680), 50, 2680)
    across = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, dice3, -0.5, 200, 2680), 1000.0, 300, 2680), 450, 2680)
    cell_u = node_from(m, unreal.MaterialExpressionComponentMask, cell, -550, 2760, r=True, g=False, b=False, a=False)
    cell_v = node_from(m, unreal.MaterialExpressionComponentMask, cell, -550, 2840, r=False, g=True, b=False, a=False)
    half_u = one_in(m, unreal.MaterialExpressionFloor, times(m, cell_u, 2.0, -400, 2760), -250, 2760)
    half_v = one_in(m, unreal.MaterialExpressionFloor, times(m, cell_v, 2.0, -400, 2840), -250, 2840)
    cut_u = times(m, split, lerp(m, across, 1.0, in_four, 600, 2700), 750, 2700)
    cut_v = times(m, split, lerp(m, one_in(m, unreal.MaterialExpressionOneMinus, across, 500, 2800), 1.0, in_four, 600, 2800), 750, 2800)
    part_at = pair(m, times(m, times(m, half_u, cut_u, 900, 2700), 19.0, 1000, 2700), times(m, times(m, half_v, cut_v, 900, 2800), 37.0, 1000, 2800), 1150, 2750)
    crop = picture(m, "Fields", times(m, plus(m, plus(m, home, 0.5, 1300, 2700), part_at, 1400, 2750), 1.0 / 64.0, 1550, 2750), 1700, 2750, numbers=True)
    # (which crop: a number from 0 to 1 made of the part's own tone; under 0.2 green, to 0.62 wheat, the rest fallow)
    lots = one_in(m, unreal.MaterialExpressionFrac, plus(m, times(m, (crop, "R"), 7.1, 1900, 2700), times(m, (crop, "G"), 3.3, 1900, 2800), 2050, 2750), 2200, 2750)
    is_green = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, times(m, lots, -1.0, 2350, 2700), lerp(m, scalar(m, "SquareGreen", 0.2, 2350, 2800), scalar(m, "CoolSquareGreen", 0.45, 2350, 2850), cool_paint, 2400, 2830), 2450, 2700), 1000.0, 2550, 2700), 2700, 2700)
    is_wheat = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, times(m, lots, -1.0, 2350, 2900), lerp(m, scalar(m, "SquareWheat", 0.8, 2350, 2980), scalar(m, "CoolSquareWheat", 0.7, 2350, 3030), cool_paint, 2400, 3010), 2450, 2900), 1000.0, 2550, 2900), 2700, 2900)
    grain = lerp(m, vector(m, "FieldFallow", (0.83, 0.63, 0.83, 1.0), 2700, 3000), vector(m, "FieldWheat", (1.49, 1.28, 1.09, 1.0), 2700, 3100), is_wheat, 2900, 3000)
    grain = lerp(m, grain, vector(m, "FieldGreen", (0.72, 0.91, 0.83, 1.0), 2700, 3200), is_green, 3050, 3050)
    # (each part a little paler or darker than the next of its kind)
    grain = times(m, grain, plus(m, times(m, (crop, "B"), 0.16, 3050, 3200), 0.92, 3150, 3200), 3250, 3100)
    # Furrows inside each part, north to south in some and east to west in others, at about a tenth of the
    # contrast between one square and the next. ("SquareWork" is nothing from high up, where they would shimmer.)
    work = scalar(m, "SquareWork", 1.0, 3250, 3400)
    dice4 = one_in(m, unreal.MaterialExpressionFrac, times(m, (crop, "G"), 11.3, 1900, 3300), 2050, 3300)
    upright = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, dice4, -0.5, 2200, 3300), 1000.0, 2300, 3300), 2450, 3300)
    along = lerp(m, cell_u, cell_v, upright, 2600, 3350)
    ridge = one_in(m, unreal.MaterialExpressionFrac, times(m, along, lerp(m, 7.0, 15.0, big, 2600, 3450), 2750, 3400), 2900, 3400)
    furrow = plus(m, times(m, one_in(m, unreal.MaterialExpressionAbs, plus(m, ridge, -0.5, 3050, 3400), 3150, 3400), 4.0, 3250, 3450), -1.0, 3350, 3450)
    grain = times(m, grain, plus(m, times(m, times(m, furrow, 0.03, 3450, 3450), work, 3550, 3450), 1.0, 3650, 3450), 3750, 3300)
    # (From high up the squares are smaller than a point of the screen and their crops only speckle it: there they
    # are drawn toward the plain's own mean, to about a third of their contrast.)
    grain = lerp(m, lerp(m, vector(m, "FieldMean", (1.5, 1.3, 0.9, 1.0), 3750, 3500), vector(m, "CoolFieldMean", (0.98, 0.98, 0.94, 1.0), 3750, 3560), cool_paint, 3800, 3530), grain,
                 # (the same ruling: "halve the step between neighbouring fields": from near, a field keeps under half of
                 # its own crop's tone over the plain's mean, where it kept all of it)
                 lerp(m, 0.33, scalar(m, "SquareNear", 0.7, 3850, 3560), work, 3850, 3500), 3950, 3400)
    # (The art director's world-detail order, item 2: the squares now end where the survey ended, across open
    # farmland, and their gold stopped there at a ruled line. A square's blue is how wholly the country is
    # square-field country, from nought at its edge to one well inside: at the edge a square's crops are taken back
    # to the ground's own colour (their tones kept, the plain's gold taken out), and the gold comes in with the blue.)
    square_mean = lerp(m, vector(m, "FieldMean", (1.5, 1.3, 0.9, 1.0), 3950, 3620), vector(m, "CoolFieldMean", (0.98, 0.98, 0.94, 1.0), 3950, 3680), cool_paint, 4000, 3650)
    plain_grain = node(m, unreal.MaterialExpressionDivide, 4150, 3550)
    _feed(m, plain_grain, "A", grain)
    _feed(m, plain_grain, "B", square_mean)
    grain = lerp(m, plain_grain, grain, one_in(m, unreal.MaterialExpressionSaturate, times(m, (lie, "B"), scalar(m, "SquareGoldIn", 1.0, 4150, 3700), 4250, 3700), 4350, 3700), 4450, 3550)
    tone = lerp(m, tone, grain, square, -80, 1700)
    # The section roads: a pale line on the squares' own grid, about a point of the screen wide at working height.
    back_u = one_in(m, unreal.MaterialExpressionOneMinus, cell_u, -550, 2920)
    back_v = one_in(m, unreal.MaterialExpressionOneMinus, cell_v, -550, 3000)
    near_u = node(m, unreal.MaterialExpressionMin, -400, 2920)
    connect(cell_u, "", near_u, "A")
    connect(back_u, "", near_u, "B")
    near_v = node(m, unreal.MaterialExpressionMin, -400, 3000)
    connect(cell_v, "", near_v, "A")
    connect(back_v, "", near_v, "B")
    to_road = node(m, unreal.MaterialExpressionMin, -250, 2960)
    connect(near_u, "", to_road, "A")
    connect(near_v, "", to_road, "B")
    road = times(m, times(m, one_in(m, unreal.MaterialExpressionOneMinus,
                                    one_in(m, unreal.MaterialExpressionSaturate, times(m, to_road, lerp(m, 26.0, 62.0, big, -250, 3080), -100, 3000), 50, 3000), 200, 3000),
                             times(m, square, (cover, "R"), 200, 3100), 350, 3050),
                 times(m, work, scalar(m, "SquareRoads", 0.55, 350, 3200), 500, 3200), 650, 3100)
    # (From high up the quilt's pattern is let go but not its colour: "FieldsFlat" draws every field toward the mean
    # of its own manner of field, the squares' gold or the strips' own, so that the plain keeps its colour when the
    # fields are too small to be seen.)
    tone = lerp(m, tone, lerp(m, vector(m, "QuiltMean", (1.0, 1.0, 1.0, 1.0), -400, 1850), lerp(m, vector(m, "FieldMean", (1.5, 1.3, 0.9, 1.0), -400, 1950), vector(m, "CoolFieldMean", (0.98, 0.98, 0.94, 1.0), -400, 2010), cool_paint, -350, 1980),
                              times(m, square, (lie, "B"), -330, 2050), -250, 1900),
                # (Release 2, tc.Map.TrueFields: under the fog of war single pale fields stood out of the haze like tiles.
                # "FieldsFogged" is how far they sink toward their mean on ground nobody of the player's can see.)
                lerp(m, scalar(m, "FieldsFlat", 0.0, -250, 2000), 1.0, times(m, (fog_picture, "R"), scalar(m, "FieldsFogged", 0.0, -400, 2130), -250, 2100), -150, 2050), -100, 1850)
    quilt = lerp(m, 1.0, tone, times(m, (cover, "R"), scalar(m, "FieldsStrength", 0.45, -750, 1800), -600, 1800), -400, 1650)
    # Hedges: a thin dark line round each small field, seen only close to.
    part = one_in(m, unreal.MaterialExpressionFrac, rows, -1300, 2000)
    back = one_in(m, unreal.MaterialExpressionOneMinus, part, -1150, 2100)
    near_edge = node(m, unreal.MaterialExpressionMin, -1000, 2000)
    connect(part, "", near_edge, "A")
    connect(back, "", near_edge, "B")
    edge_x = node(m, unreal.MaterialExpressionComponentMask, -850, 2000, r=True, g=False, b=False, a=False)
    connect(near_edge, "", edge_x, "")
    edge_y = node(m, unreal.MaterialExpressionComponentMask, -850, 2100, r=False, g=True, b=False, a=False)
    connect(near_edge, "", edge_y, "")
    edge = node(m, unreal.MaterialExpressionMin, -700, 2050)
    connect(edge_x, "", edge, "A")
    connect(edge_y, "", edge, "B")
    hedge_line = one_in(m, unreal.MaterialExpressionOneMinus,
                        one_in(m, unreal.MaterialExpressionSaturate, times(m, edge, scalar(m, "HedgeFine", 16.0, -700, 2200), -550, 2050), -400, 2050), -250, 2050)
    hedged = one_in(m, unreal.MaterialExpressionOneMinus,
                    times(m, times(m, hedge_line, scalar(m, "HedgeStrength", 0.0, -250, 2200), -100, 2100),
                          times(m, (cover, "R"), one_in(m, unreal.MaterialExpressionOneMinus, (cover, "G"), -250, 2350), -100, 2300), 50, 2150), 200, 2150)
    # (The same ruling.) The ripe-wheat squares of such a country are laid in wheat's own gold and take none of its
    # paint; from high up, where the squares' pattern is let go, they go back into the country's colour.
    ripe = times(m, times(m, times(m, is_wheat, one_in(m, unreal.MaterialExpressionOneMinus, is_green, -1900, -100), -1800, -100), times(m, square, work, -1800, -40), -1700, -80),
                 times(m, cool_paint, one_in(m, unreal.MaterialExpressionSaturate, times(m, (cover, "R"), 4.0, -1900, 20), -1800, 20), -1700, 0), -1600, -60)
    c = lerp(m, c, lerp(m, (ground, "RGB"), vector(m, "CoolWheat", (0.4, 0.27, 0.075, 1.0), -1900, 100), times(m, stain, scalar(m, "CoolWheatWash", 1.0, -1900, 180), -1800, 140), -1700, 100), ripe, -1500, -200)
    # And where there are no squares (the Patagonian steppe, the Chaco), the palest of the ground, its dry grass and
    # bare rock on the slopes that face the light, keeps its straw: about a fifth to a quarter of the surface stays
    # warm. (First tried by a fine noise, which left white specks that read as snow: it is the land's own light
    # places that stay straw, in patches as broad as the slopes. The ground's picture is read as a colour, so its
    # lightness here is the light's own measure and not the paint's: a dry plain is about a quarter. And the straw
    # is laid a full straw yellow, so that it is never taken for snow on the Andes. Its edge is crisp: brought in
    # softly, the straw and the blue mixed to grey again, which is the very fault. At 0.17 about a quarter of
    # Patagonia is straw; at 0.14 two thirds of the Chaco was, and the country lost its colour.)
    lightness = times(m, (ground, "G"), plus(m, times(m, (relief, "B"), scalar(m, "CoolStrawSun", 0.9, -2000, 420), -1900, 420), 0.55, -1800, 420), -1700, 400)
    straw = times(m, times(m, cool_paint, one_in(m, unreal.MaterialExpressionOneMinus, square, -1900, 260), -1800, 260),
                  one_in(m, unreal.MaterialExpressionSaturate,
                         times(m, plus(m, lightness, times(m, scalar(m, "CoolStraw", 0.17, -2000, 340), -1.0, -1900, 340), -1800, 320), scalar(m, "CoolStrawSharp", 30.0, -1900, 500), -1700, 340), -1600, 340), -1500, 300)
    straw_colour = lerp(m, (ground, "RGB"), vector(m, "CoolStrawColour", (0.46, 0.35, 0.15, 1.0), -1700, 520), scalar(m, "CoolStrawTint", 0.85, -1700, 600), -1600, 560)
    # (The art director's round 33, ruling B: "the quilt gone wild". A cool paint laid flat over open ground reads as
    # a lake, and patches shaped like the ground read as sandbanks in a sea. What reads as land is what the pampas
    # already has: crisp patches side by side. So flat wild ground under such a paint is laid in paddocks, about three
    # farm squares across, with crooked sides: the country's colour in three tones, about a quarter of them left
    # straw and about one in ten left as scrub, no blend anywhere. On a slope the lightness rule above stands: lit
    # sides in the land's own warm rock, shade in the country's colour.)
    rg = plus(m, times(m, pair(m, (relief, "R"), (relief, "G"), -2300, 700), 2.0, -2200, 700), -1.0, -2100, 700)
    steepness = node(m, unreal.MaterialExpressionDotProduct, -2000, 700)
    connect(rg, "", steepness, "A")
    connect(rg, "", steepness, "B")
    flat_here = one_in(m, unreal.MaterialExpressionOneMinus, one_in(m, unreal.MaterialExpressionSaturate,
                       times(m, plus(m, steepness, times(m, scalar(m, "WildFlat", 0.006, -2000, 780), -1.0, -1900, 780), -1800, 740), 400.0, -1700, 740), -1600, 740), -1500, 740)
    # (and only open ground: under a canopy the straw paddocks showed through the leaves as pale stars)
    open_ground = one_in(m, unreal.MaterialExpressionOneMinus, one_in(m, unreal.MaterialExpressionSaturate, times(m, (ground, "A"), 3.0, -2000, 920), -1900, 920), -1800, 920)
    wild = times(m, times(m, times(m, cool_paint, one_in(m, unreal.MaterialExpressionOneMinus, square, -1900, 860), -1800, 860), flat_here, -1400, 800), open_ground, -1350, 840)
    wild_scale = scalar(m, "WildPaddock", 0.5, -2400, 940)
    wild_u = times(m, east0, wild_scale, -2300, 900)
    wild_v = times(m, south0, wild_scale, -2300, 980)

    def wobble(a, b, f1, p1, f2, p2, x, y):
        s1 = one_in(m, unreal.MaterialExpressionSine, plus(m, times(m, b, f1, x, y), p1, x + 100, y), x + 200, y)
        s2 = one_in(m, unreal.MaterialExpressionSine, plus(m, times(m, b, f2, x, y + 60), p2, x + 100, y + 60), x + 200, y + 60)
        return plus(m, a, plus(m, times(m, s1, 0.2, x + 300, y), times(m, s2, 0.1, x + 300, y + 60), x + 400, y), x + 500, y)
    # (the engine's sine turns once for each whole number, so these are turns a paddock: a slow crook in each side
    # and a lesser one on it. Asked in radians at first, every side came out with five teeth, a field of stars.)
    wild_x = wobble(wild_u, wild_v, 0.33, 0.21, 0.84, 0.06, -2200, 1060)
    wild_y = wobble(wild_v, wild_u, 0.30, 0.11, 0.75, 0.35, -2200, 1200)
    # (its own corner of the picture of the fields' tones, read at the middle of a paddock)
    wild_cell = pair(m, plus(m, one_in(m, unreal.MaterialExpressionFloor, wild_x, -1600, 1060), 17.5, -1500, 1060),
                     plus(m, one_in(m, unreal.MaterialExpressionFloor, wild_y, -1600, 1200), 41.5, -1500, 1200), -1400, 1120)
    wild_lot = picture(m, "Fields", times(m, wild_cell, 1.0 / 64.0, -1300, 1160), -1150, 1160, numbers=True)
    wild_dice = one_in(m, unreal.MaterialExpressionFrac, plus(m, times(m, (wild_lot, "R"), 7.1, -1000, 1120), times(m, (wild_lot, "G"), 3.3, -1000, 1200), -900, 1160), -800, 1160)

    def under(value, edge, x, y):
        return one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, times(m, value, -1.0, x, y), edge, x + 100, y), 1000.0, x + 200, y), x + 300, y)
    wild_straw = under(wild_dice, scalar(m, "WildStraw", 0.25, -700, 1060), -700, 1100)
    wild_scrub = times(m, under(wild_dice, 0.36, -700, 1200), one_in(m, unreal.MaterialExpressionOneMinus, wild_straw, -400, 1240), -300, 1200)
    # (three tones of the country's colour: a paddock a fifth darker, one as it is, one a fifth lighter)
    wild_tone = plus(m, 0.8, plus(m, times(m, one_in(m, unreal.MaterialExpressionOneMinus, under(wild_dice, 0.58, -700, 1320), -400, 1320), 0.2, -300, 1320),
                                  times(m, one_in(m, unreal.MaterialExpressionOneMinus, under(wild_dice, 0.8, -700, 1420), -400, 1420), 0.2, -300, 1420), -200, 1370), -100, 1340)
    wild_washed = times(m, lerp(m, (ground, "RGB"), tint_rgb, scalar(m, "WildWash", 0.76, -700, 1520), -600, 1520), wild_tone, -400, 1520)
    wild_colour = lerp(m, wild_washed, straw_colour, wild_straw, -200, 1500)
    wild_colour = lerp(m, wild_colour, times(m, (ground, "RGB"), vector(m, "WildScrub", (0.5, 0.62, 0.4, 1.0), -400, 1620), -300, 1620), wild_scrub, -100, 1560)
    # (from high up the paddocks are too small to see: there the ground goes back to the country's colour whole)
    wild = times(m, wild, work, -1300, 860)
    c = lerp(m, c, straw_colour, times(m, straw, one_in(m, unreal.MaterialExpressionOneMinus, wild, -1400, -100), -1350, -130), -1300, -150)
    c = lerp(m, c, wild_colour, wild, -1200, -150)
    c = times(m, times(m, c, quilt, -1750, -330), hedged, -1650, -330)
    c = lerp(m, c, vector(m, "SquareRoadColour", (0.552, 0.479, 0.262, 1.0), -1750, -200), road, -1550, -330)
    # (The art director's review of build 1608: beyond Europe the crooked fields read as brushed cloth. There they are
    # whole plots on the great open fields' grid, about thirty-seven dots by twelve from playing height, and each has
    # a thin light edge: the plot's own colour, lifted. "PlotEdge" is nothing on Europe's own sheet, whose small
    # fields keep their hedges; the game sets it on the sheets beyond.)
    plot_grid = plus(m, times(m, rows, 0.42, -1300, 3300), 0.37 * 64.0, -1150, 3300)
    plot_part = one_in(m, unreal.MaterialExpressionFrac, plot_grid, -1000, 3300)
    plot_back = one_in(m, unreal.MaterialExpressionOneMinus, plot_part, -850, 3380)
    plot_near = node(m, unreal.MaterialExpressionMin, -700, 3300)
    connect(plot_part, "", plot_near, "A")
    connect(plot_back, "", plot_near, "B")
    plot_u = node_from(m, unreal.MaterialExpressionComponentMask, plot_near, -550, 3300, r=True, g=False, b=False, a=False)
    plot_v = node_from(m, unreal.MaterialExpressionComponentMask, plot_near, -550, 3380, r=False, g=True, b=False, a=False)
    # (a plot is about three times as long as it is wide: the edge is as thin across the narrow way as along the long)
    plot_to = node(m, unreal.MaterialExpressionMin, -400, 3340)
    connect(times(m, plot_u, scalar(m, "PlotEdgeFine", 62.0, -550, 3460), -450, 3300), "", plot_to, "A")
    connect(times(m, plot_v, times(m, scalar(m, "PlotEdgeFine", 62.0, -550, 3520), 1.0 / (2.2 * 1.389), -450, 3520), -350, 3420), "", plot_to, "B")
    plot_line = one_in(m, unreal.MaterialExpressionOneMinus, one_in(m, unreal.MaterialExpressionSaturate, plot_to, -250, 3340), -100, 3340)
    plot_edge = times(m, times(m, plot_line, scalar(m, "PlotEdge", 0.0, -100, 3440), 50, 3380),
                      times(m, times(m, (cover, "R"), big, 50, 3500), slant, 200, 3480), 350, 3420)
    c = times(m, c, plus(m, plot_edge, 1.0, 500, 3420), -1400, -330)

    # Woods are one dark cloth laid over the paint: a standing mass with a ragged edge, thick enough to read as
    # woods on any nation's colour, fir-dark in the north and on the high ground. The woods take the nation's
    # stain too, at about half its strength, so that a nation's wood is still seen to be its own.
    # (its edge is broken at two scales, a fine one and a broad one: the broad one cuts clearings into a big wood
    # and throws a copse or two out beyond its edge; then the edge is made firm, a shape and not a fade)
    ragged = plus(m, times(m, plus(m, (fine, "G"), -0.5, -2500, -1250), scalar(m, "WoodsRag", 0.5, -2500, -1150), -2350, -1250),
                  times(m, plus(m, (coarse, "G"), -0.5, -2500, -1400), scalar(m, "WoodsRagBroad", 1.1, -2500, -1320), -2350, -1400), -2250, -1320)
    def larger(a, b, x=0, y=0):
        n = node(m, unreal.MaterialExpressionMax, x, y)
        _feed(m, n, "A", a)
        _feed(m, n, "B", b)
        return n

    def over(a, b, x=0, y=0):
        n = node(m, unreal.MaterialExpressionDivide, x, y)
        _feed(m, n, "A", a)
        _feed(m, n, "B", b)
        return n

    def sat(v, x=0, y=0):
        return one_in(m, unreal.MaterialExpressionSaturate, v, x, y)

    def less(a, b, x=0, y=0):
        return plus(m, a, times(m, b, -1.0, x - 100, y), x, y)

    wet = picture(m, "Wet", uv, -2600, 2600, numbers=True)
    wet_ink = picture(m, "WetInk", uv, -2600, 2850)
    wet_reach = scalar(m, "WetReach", 4.0, -2600, 3080)
    wet_cell = scalar(m, "WetCell", 1.5, -2600, 3160)
    # (which way the water's own line lies and how far, in map units: read between the picture's points it comes to
    # nothing exactly on the line)
    to_line = times(m, times(m, plus(m, pair(m, (wet, "R"), (wet, "G"), -2450, 2600), -0.5, -2350, 2600), 2.0, -2250, 2600), wet_reach, -2150, 2600)
    squared_off = node(m, unreal.MaterialExpressionDotProduct, -2050, 2600)
    connect(to_line, "", squared_off, "A")
    connect(to_line, "", squared_off, "B")
    off = one_in(m, unreal.MaterialExpressionSquareRoot, squared_off, -1950, 2600)
    apart = times(m, (wet, "B"), wet_reach, -2350, 2700)
    half = times(m, (wet, "A"), 2.5, -2350, 2780)
    # (how many map units one pixel of the screen covers there)
    px = larger(plus(m, one_in(m, unreal.MaterialExpressionAbs, one_in(m, unreal.MaterialExpressionDDX, off, -1850, 2700), -1750, 2700),
                     one_in(m, unreal.MaterialExpressionAbs, one_in(m, unreal.MaterialExpressionDDY, off, -1850, 2780), -1750, 2780), -1650, 2740), 0.002, -1550, 2740)
    # (The art director's ruling of round 25: three ranks. A great river is never lost: from the top of the zoom it is
    # one even line two or three pixels across. A main tributary is gone by then, and a hairline sooner, by the time
    # the eye is a little above its working height: or from high up the land is a web of veins.)
    great = sat(times(m, plus(m, half, -0.8, -2150, 2880), 8.0, -2050, 2880), -1950, 2880)
    far = sat(times(m, plus(m, px, -0.3, -1700, 2960), 5.0, -1600, 2960), -1500, 2960)
    half_seen = lerp(m, half, larger(times(m, px, plus(m, scalar(m, "WetLeast", 1.25, -1700, 3040),
                                                                  # (The art director's round 31: from the top the Amazon should be the one river
                                                                  # to be picked out across its basin. Every great river was drawn there at the
                                                                  # one least width. The very greatest, half-broad beyond a map unit, are drawn
                                                                  # up to as broad again and a little more.)
                                                                  times(m, sat(times(m, plus(m, half, -1.0, -1900, 3120), 2.0, -1800, 3120), -1700, 3120), scalar(m, "WetGreatest", 2.5, -1700, 3180), -1600, 3140),
                                                                  -1600, 3060), -1550, 3040), times(m, half, 0.5, -1550, 3100), -1400, 3060), times(m, great, far, -1400, 2960), -1250, 2900)
    inside = less(sat(plus(m, over(less(half_seen, off, -1100, 2600), px, -950, 2600), 0.5, -800, 2600), -650, 2600),
                  sat(plus(m, over(less(times(m, half_seen, -1.0, -1100, 2700), off, -950, 2700), px, -800, 2700), 0.5, -650, 2700), -500, 2700), -350, 2650)
    # (the picture's points round about must all look to this one line: where they look to different waters, the
    # distance with no direction to it is far more than the one read with it, and no line is there)
    truly = sat(times(m, over(less(times(m, wet_cell, scalar(m, "WetTrue", 0.62, -1250, 2880), -1100, 2800), less(apart, off, -950, 2850), -800, 2800), wet_cell, -650, 2800), 4.0, -500, 2800), -350, 2800)
    # (deep inside a broad water, a lake above all, the distance with no direction to it says so by itself: along the
    # middle of a lake made of two stretches at a bend the points look to both, and a pale thread showed down it)
    truly = larger(truly, sat(over(less(half, apart, -950, 2900), px, -800, 2900), -650, 2900), -500, 2900)
    goes_at = lerp(m, scalar(m, "WetHairGoes", 0.19, -1100, 2950), scalar(m, "WetTributaryGoes", 0.36, -1100, 3010), sat(times(m, plus(m, half, -0.16, -950, 2950), 3.3, -850, 2950), -750, 2950), -650, 2950)
    seen_from_here = lerp(m, one_in(m, unreal.MaterialExpressionOneMinus, sat(over(less(px, goes_at, -500, 2950), times(m, goes_at, 0.4, -500, 3010), -400, 2950), -300, 2950), -200, 2950), 1.0, great, -100, 2950)

    def smaller(a, b, x=0, y=0):
        n = node(m, unreal.MaterialExpressionMin, x, y)
        _feed(m, n, "A", a)
        _feed(m, n, "B", b)
        return n

    # (The art director's ruling of round 27: from higher, red clearings are kept only beside the great river. A
    # clearing beside a lesser river closes over as that river goes from sight: the red earth is known by its colour
    # in the ground's picture, in the jungle and near a water, and the canopy is laid back over it by as much as
    # the eye has risen above its working height (a little before that river itself goes from sight: the art director
    # found the clearings beading the tributaries from higher, wider than the water they sat on). At working height,
    # where the river shows, so does its clearing.)
    # (red earth is more than half as red again as it is green: no other ground under the canopy is)
    red_earth = sat(times(m, less((ground, "R"), times(m, (ground, "G"), 1.6, -3400, -1500), -3200, -1500), 40.0, -3100, -1500), -3000, -1500)
    in_jungle = sat(smaller(times(m, one_in(m, unreal.MaterialExpressionOneMinus, (lie, "A"), -3300, -1420), 2.0, -3200, -1420),
                            times(m, plus(m, (lie, "A"), -0.5, -3300, -1340), 40.0, -3200, -1340), -3100, -1380), -3000, -1380)
    by_a_water = times(m, sat(times(m, half, 400.0, -3300, -1260), -3200, -1260), sat(less(plus(m, half, 4.0, -3300, -1180), off, -3200, -1180), -3100, -1180), -3000, -1220)
    closed_over = times(m, times(m, red_earth, in_jungle, -2900, -1440), times(m, by_a_water, times(m, one_in(m, unreal.MaterialExpressionOneMinus, great, -3000, -1100),
                                                                                       sat(times(m, less(px, scalar(m, "ClearingsGoFrom", 0.235, -3100, -1040), -3000, -1040), 20.0, -2950, -1040), -2900, -1040), -2850, -1080), -2900, -1160), -2800, -1300)
    wood_share = larger((ground, "A"), times(m, closed_over, scalar(m, "ClearingsClose", 0.97, -2800, -1180), -2700, -1240), -2600, -1240)
    # (Beyond Europe the painter lays the edge of a wood as a slow thinning-out, and "WoodsFringe" lets each
    # tree-top stand or fall by itself across it: most where the wood is half there, not at all where it is whole
    # or where there is none. It is nothing on Europe's own sheet, whose woods keep their firm edge.)
    thin = times(m, times(m, wood_share, one_in(m, unreal.MaterialExpressionOneMinus, wood_share, -2700, -1050), -2600, -1050), 4.0, -2500, -1050)
    # (How tall the tree-top at a point stands, 0 to 1, read back out of the detail's picture: across a thin edge
    # only the tallest crowns stand at first, as single trees, then more of them, until they close up.)
    crown_high = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, (fine, "G"), -0.2, -2850, -980), 2.94, -2750, -980), -2700, -980)
    ragged = plus(m, ragged, times(m, times(m, plus(m, crown_high, -0.5, -2650, -980), scalar(m, "WoodsFringe", 0.0, -2700, -900), -2600, -950), thin, -2450, -1000), -2300, -1100)
    # ("WoodsLift" asks more of a wood before it is drawn: from high up, on the world's coarse sheet, the smallest
    # patches are let go, where they were so many same-sized spots.)
    wooded = one_in(m, unreal.MaterialExpressionSaturate,
                    plus(m, times(m, plus(m, plus(m, wood_share, ragged, -2200, -1250),
                                          plus(m, times(m, scalar(m, "WoodsLift", 0.0, -2200, -1150), -1.0, -2120, -1150), -0.5, -2080, -1200), -2050, -1250),
                               scalar(m, "WoodsSharp", 6.0, -2050, -1150), -1900, -1250), 0.5, -1750, -1250), -1600, -1250)
    # (a warm stain, red or orange, turns dark green to brown-black: the woods of such a nation take less of it)
    tint_r = node(m, unreal.MaterialExpressionComponentMask, -2500, -1550, r=True, g=False, b=False, a=False)
    connect(tint, "RGB", tint_r, "")
    tint_g = node(m, unreal.MaterialExpressionComponentMask, -2500, -1480, r=False, g=True, b=False, a=False)
    connect(tint, "RGB", tint_g, "")
    warm = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, tint_r, times(m, tint_g, -1.0, -2350, -1480), -2250, -1520), 2.5, -2150, -1520), -2050, -1520)
    cool = plus(m, times(m, warm, scalar(m, "WoodsWarmLess", -0.45, -2050, -1440), -1950, -1500), 1.0, -1850, -1500)
    leaf = lerp(m, vector(m, "WoodsColour", (0.05, 0.09, 0.04, 1.0), -2000, -900),
                vector(m, "FirColour", (0.024, 0.056, 0.04, 1.0), -2000, -1050), (cover, "A"), -1800, -950)
    # (The whole-world map: the canopy of the tropics is a lighter, fuller green than Europe's woods. How much of the
    # canopy at a place is Europe's is in the alpha of the picture of the fields' lie: 1 everywhere in Europe.)
    # (One number carries two shares: from 1 down to a half, how far the canopy is the tropics'; from a half down to
    # nought, how far it is the northern forest's, a lifted and cooler green than a fir wood of the Alps.)
    not_a = one_in(m, unreal.MaterialExpressionOneMinus, (lie, "A"), -2250, -1250)
    is_north = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, not_a, -0.5, -2100, -1300), 400.0, -1950, -1300), -1800, -1300)
    tropic = times(m, one_in(m, unreal.MaterialExpressionSaturate, times(m, not_a, 2.04, -2100, -1220), -1950, -1220),
                   one_in(m, unreal.MaterialExpressionOneMinus, is_north, -1650, -1300), -1500, -1250)
    north = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, not_a, -0.51, -2100, -1380), 2.04, -1950, -1380), -1800, -1380)
    leaf = lerp(m, leaf, vector(m, "TropicColour", (0.05, 0.108, 0.074, 1.0), -2000, -1200), tropic, -1350, -1100)
    # (The northern share runs in two legs. Up to four tenths the canopy goes from Europe's woods to the broadleaf
    # woods of the temperate lands beyond Europe, darker and bluer than Europe's; from there on, to the northern
    # forest's. The painter gives temperate country four tenths and the northern forest the whole.)
    leaf = lerp(m, leaf, vector(m, "FarWoodsColour", (0.025, 0.047, 0.04, 1.0), -2000, -1600),
                one_in(m, unreal.MaterialExpressionSaturate, times(m, north, 2.5, -1650, -1380), -1500, -1380), -1280, -1100)
    leaf = lerp(m, leaf, vector(m, "NorthColour", (0.045, 0.085, 0.07, 1.0), -2000, -1450),
                one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, north, -0.4, -1650, -1460), 1.6667, -1500, -1460), -1350, -1460), -1200, -1100)
    # (on a warm stain the canopy itself is olive: a very dark green goes chocolate with the least red showing through)
    leaf = times(m, leaf, lerp(m, 1.0, vector(m, "WoodsWarmTint", (1.0, 1.0, 1.0, 1.0), -1800, -1180), warm, -1700, -1100), -1600, -1000)
    # (The art director's round 33, ruling A: a stain keeps the canopy's grain and takes the country's hue. A purple
    # or a magenta mixed part-way into green cancels to grey, which is what Peru's forest was: (88, 86, 83). The
    # canopy of the tropics takes such a paint nearly whole and a little deeper, so that it comes out the country's
    # own colour: Peru's at about (104, 70, 112).)
    tint_b = node(m, unreal.MaterialExpressionComponentMask, -2500, -1410, r=False, g=False, b=True, a=False)
    connect(tint, "RGB", tint_b, "")
    # (Which paints: those with as much blue as red and little green, Peru's violet above all. Not a red or a crimson,
    # which has red far above its blue: Britain's and Japan's jungles keep the olive canopy of a warm stain.)
    purple = times(m, times(m, one_in(m, unreal.MaterialExpressionSaturate,
                                      times(m, plus(m, plus(m, smaller(tint_r, tint_b, -2400, -1700), times(m, tint_g, -1.0, -2400, -1640), -2300, -1680), -0.07, -2200, -1680),
                                            scalar(m, "WoodsPurple", 40.0, -2200, -1600), -2100, -1660), -2000, -1660),
                             one_in(m, unreal.MaterialExpressionSaturate,
                                    plus(m, times(m, plus(m, tint_b, times(m, tint_r, -0.62, -2400, -1780), -2300, -1780), 12.0, -2200, -1780), 0.2, -2100, -1780), -2000, -1780), -1950, -1720), tropic, -1900, -1660)
    woods = lerp(m, leaf,
                 times(m, tint_rgb, lerp(m, scalar(m, "WoodsStainDepth", 0.5, -2300, -1000), scalar(m, "WoodsPurpleDepth", 1.0, -2300, -940), purple, -2200, -970), -2100, -1000),
                 # (round 31: the trees of a blue or violet country beyond Europe take no wash, or its creek lines read as channels of water)
                 times(m, times(m, times(m, stain, scalar(m, "WoodsStain", 0.5, -2300, -1080), -2100, -1080), cool, -1950, -1080),
                       # (but the canopy of the tropics still takes it: a jungle country that took none, as Colombia, lost its
                       # colour altogether, and every tile is a shade of its holder's)
                       one_in(m, unreal.MaterialExpressionOneMinus, times(m, cool_paint, one_in(m, unreal.MaterialExpressionOneMinus, tropic, -2050, -1180), -1950, -1140), -1850, -1140), -1850, -1100), -1650, -950)
    woods = lerp(m, woods, times(m, tint_rgb, scalar(m, "WoodsPurpleDepth", 1.0, -1700, -880), -1600, -880), times(m, purple, scalar(m, "WoodsPurpleShare", 0.84, -1700, -820), -1600, -820), -1500, -900)
    c = lerp(m, c, woods,
             one_in(m, unreal.MaterialExpressionSaturate,
                    times(m, times(m, wooded, scalar(m, "WoodsStrength", 0.84, -2300, -900), -2000, -700),
                          plus(m, times(m, warm, scalar(m, "WoodsWarmMore", 0.0, -2000, -620), -1900, -640), 1.0, -1800, -640), -1700, -680), -1600, -680), -1500, -500)
    # The rim of a wood: lighter on its sunward edge, and a strip of shade on the open ground in its lee.
    c = times(m, c, plus(m, 1.0, times(m, plus(m, (cover, "B"), -0.5, -1500, -700), scalar(m, "WoodsRim", 0.6, -1500, -600), -1350, -650), -1200, -650), -1100, -500)
    c = lerp(m, c, vector(m, "RockColour", (0.235, 0.205, 0.162, 1.0), -2000, -150), (masks, "R"), -1000, -400)

    # The waters of the world beyond Europe (the whole-world map): its rivers and its small lakes, laid over the
    # ground and whatever stain is on it, since water is nobody's colour. Europe's own rivers are ribbons laid by
    # the rules, and its picture of the waters says "none". (CampaignGround.h says what the two pictures hold.)
    # A river is drawn from how far each point stands from its line, which the picture knows to one side and the
    # other: read between the picture's points, that distance crosses nothing exactly on the line, so a river far
    # narrower than the picture's own points still has a clean bank at any height of the eye.
    # (A lake is a broad water made of two or three stretches. Round its edge the picture's points look to one stretch
    # or another, and where they disagreed the edge was bitten into: nicks, which the art director ruled out. A broad
    # water with a steady shore, which is a lake, is drawn from the distance alone, which has no direction to
    # disagree about and rounds every corner a little. Rivers, and every hairline, are drawn as before.)
    broad_shape = less(sat(plus(m, over(less(half_seen, apart, -1100, 3200), px, -950, 3200), 0.5, -800, 3200), -650, 3200), 0.0, -500, 3200)
    steady_water = sat(times(m, plus(m, (wet_ink, "A"), -0.495, -800, 3280), 100.0, -650, 3280), -500, 3280)
    broadly = times(m, sat(over(less(half, times(m, wet_cell, 0.7, -1100, 3360), -950, 3360), times(m, wet_cell, 0.5, -950, 3420), -800, 3360), -650, 3360), steady_water, -500, 3360)
    water_shape = lerp(m, times(m, inside, truly, -200, 2700), broad_shape, broadly, -150, 2720)
    river = times(m, times(m, water_shape, seen_from_here, -100, 2750), sat(times(m, half, 400.0, -350, 3020), -200, 3020), -50, 2750)
    # (its bed: dry sand from the banks inward, by the share the picture gives. Under six tenths, the bed comes and
    # goes along the river, as bars do.)
    bars_place = world_uv(m, "BarsTiling", 0.0045, -3000, 3300)
    bars_east = node_from(m, unreal.MaterialExpressionComponentMask, bars_place, -2300, 3300, r=True, g=False, b=False, a=False)
    bars_south = node_from(m, unreal.MaterialExpressionComponentMask, bars_place, -2300, 3380, r=False, g=True, b=False, a=False)
    swing = one_in(m, unreal.MaterialExpressionSine, plus(m, times(m, bars_south, 6.2832, -2150, 3380), times(m, one_in(m, unreal.MaterialExpressionSine, times(m, bars_east, 4.3, -2150, 3300), -2000, 3300), 1.9, -1850, 3300), -1700, 3340), -1550, 3340)
    swing2 = one_in(m, unreal.MaterialExpressionSine, plus(m, times(m, bars_east, 7.9, -2150, 3460), times(m, bars_south, 2.3, -2150, 3540), -2000, 3500), -1850, 3500)
    bars = sat(plus(m, times(m, plus(m, swing, swing2, -1400, 3420), 2.0, -1250, 3420), -2.1, -1100, 3420), -950, 3420)  # (a bar here and there, not a kerb)
    steady = sat(times(m, plus(m, (wet_ink, "A"), -0.495, -800, 3100), 100.0, -650, 3100), -500, 3100)
    share = lerp(m, times(m, times(m, (wet_ink, "A"), 2.04, -800, 3000), bars, -650, 3000), sat(times(m, plus(m, (wet_ink, "A"), -0.5, -800, 3160), 2.0, -650, 3160), -500, 3160), steady, -350, 3050)
    bed = sat(plus(m, over(less(off, times(m, half_seen, one_in(m, unreal.MaterialExpressionOneMinus, share, -350, 3150), -200, 3150), -50, 3100), px, 100, 3100), 0.5, 250, 3100), 400, 3100)
    water_colour = lerp(m, (wet_ink, "RGB"), vector(m, "BedColour", (0.36, 0.334, 0.2, 1.0), -200, 3250), bed, 550, 3050)
    # (The art director's round 30: by night the creeks were an electric cobalt, (3, 40, 112), darker than the ground
    # and far bluer. A lesser painted water sinks six tenths of the way toward the ground it runs over by moonlight
    # (at a half its thread still measured (13, 47, 101); the asking was about (25, 56, 104)). The great rivers keep
    # their pale ribbon, which is the accepted look.)
    lesser = one_in(m, unreal.MaterialExpressionOneMinus, sat(times(m, plus(m, half, -0.3, 300, 3400), 2.5, 400, 3400), 500, 3400), 600, 3400)
    water_colour = lerp(m, water_colour, c, times(m, times(m, scalar(m, "WetMoon", 0.0, 300, 3500), scalar(m, "WetNightGround", 0.6, 300, 3580), 450, 3540), lesser, 600, 3500), 700, 3150)
    # THE MOVING WATERS of the land's own paint (the moving-water brief, section 5). A lake takes the sea's recipe at
    # about 0.55 of the strength and 0.75 of the size: one swell and one chop from the game's picture of the waves,
    # sliding downwind. A painted river takes only a faint slide of the same. ("WatersMove" is the game's: half by
    # night, nothing from high up, nothing on the paper.)
    import math
    wet_place = node_from(m, unreal.MaterialExpressionComponentMask, node(m, unreal.MaterialExpressionWorldPosition, -3600, 3700), -3400, 3700, r=True, g=True, b=False, a=False)
    wet_wind = math.atan2(0.9, 0.25)

    def wet_slide(angle, length, speed, x, y):
        a = wet_wind + math.radians(angle)
        u = node(m, unreal.MaterialExpressionDotProduct, x, y)
        connect(wet_place, "", u, "A")
        connect(node(m, unreal.MaterialExpressionConstant2Vector, x - 220, y + 80, r=math.cos(a) / length, g=math.sin(a) / length), "", u, "B")
        v = node(m, unreal.MaterialExpressionDotProduct, x, y + 180)
        connect(wet_place, "", v, "A")
        connect(node(m, unreal.MaterialExpressionConstant2Vector, x - 220, y + 260, r=-math.sin(a) / length, g=math.cos(a) / length), "", v, "B")
        going = node(m, unreal.MaterialExpressionPanner, x + 440, y, speed_x=-speed / length, speed_y=0.0)
        connect(pair(m, u, v, x + 220, y), "", going, "Coordinate")
        return going

    wet_wave = plus(m, plus(m, times(m, (picture(m, "Waves", wet_slide(0.0, 198.0, 7.5, -3000, 3700), -2200, 3700, numbers=True), "R"), 1.3, -1900, 3700),
                            times(m, (picture(m, "Waves", wet_slide(25.0, 144.0, 3.75, -3000, 4150), -2200, 4150, numbers=True), "G"), 0.55, -1900, 4150), -1700, 3900), -0.925, -1550, 3900)
    wet_heave = plus(m, times(m, one_in(m, unreal.MaterialExpressionSaturate, plus(m, times(m, wet_wave, 1.7, -1400, 3850), -0.3, -1250, 3850), -1100, 3850), 0.34, -950, 3850),
                     times(m, one_in(m, unreal.MaterialExpressionSaturate, times(m, wet_wave, -1.2, -1400, 4000), -1100, 4000), -0.13, -950, 4000), -800, 3900)
    wet_moved = times(m, times(m, wet_heave, lerp(m, 0.2, 0.55, broadly, -800, 4100), -650, 3950), scalar(m, "WatersMove", 1.0, -800, 4250), -500, 3950)
    water_colour = times(m, water_colour, plus(m, wet_moved, 1.0, -350, 3950), 850, 3200)
    c = lerp(m, c, water_colour, river, -950, -400)
    waters = river
    wetness = times(m, river, one_in(m, unreal.MaterialExpressionOneMinus, bed, 550, 3250), 700, 3250)
    # (The art director's round 28: under snow the stripes of occupied ground went quiet, and in the snowed woods of
    # the East they could not be seen at all, where what could be liberated matters most. The snow lies thinner on a
    # stripe: the old owner's colour shows through the dusting, as a dark thread shows through frost on cloth.)
    # (Her trim of round 29: under full snow a stripe was up to a tenth darker than the snow beside it. Where the snow
    # lies full it lies less thin on a stripe, so that the stripe there is warmer than its ground and hardly darker.)
    thin_snow = lerp(m, scalar(m, "StripesThinSnow", 0.38, -1500, -40), scalar(m, "StripesThinSnowFull", 0.28, -1500, 100), snow_whole, -1350, 20)
    snow_lying = times(m, (masks, "G"), one_in(m, unreal.MaterialExpressionOneMinus, times(m, striped, thin_snow, -1350, -60), -1200, -60), -1050, -100)
    c = lerp(m, c, vector(m, "SnowColour", (0.888, 0.871, 0.823, 1.0), -1700, -150), snow_lying, -900, -400)
    # (The art director's ruling of round 19: in winter the snow took a wood's dark floor away, and every tree stood
    # alone on white like salt. A wood keeps a cool grey floor under the snow, like pencil shading on the map, about
    # a tenth below the snow round it; and so the woods can be found in winter, which matters, since they change a fight.)
    c = lerp(m, c, times(m, c, vector(m, "SnowWoodFloor", (0.62, 0.66, 0.71, 1.0), -1700, -60), -1300, -330),
             times(m, wooded, (masks, "G"), -1300, -260), -850, -330)
    c = lerp(m, c, vector(m, "SandColour", (0.694, 0.597, 0.371, 1.0), -1400, -150), (masks, "B"), -800, -400)

    # Which kind of detail shows where: grass by default, tree-tops where it is wooded, rock where rock shows,
    # sand on the shore and in the desert, nothing on snow.
    sandy = one_in(m, unreal.MaterialExpressionSaturate, plus(m, (masks, "B"), (masks, "A"), -2300, 500), -2100, 500)

    # (On a great roof of canopy the one picture of tree-tops, repeating, shows as a lattice. Near to, the tree-tops
    # are read a second time, a third finer and turned a quarter round, and a crown is wherever either has one.)
    fine_u = node_from(m, unreal.MaterialExpressionComponentMask, fine_uv, -3000, 850, r=True, g=False, b=False, a=False)
    fine_v = node_from(m, unreal.MaterialExpressionComponentMask, fine_uv, -3000, 930, r=False, g=True, b=False, a=False)
    turned_uv = pair(m, times(m, fine_v, 1.37, -2850, 930), times(m, fine_u, -1.37, -2850, 850), -2700, 890)
    turned = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -2500, 890, parameter_name="Detail", texture=stand_in(True),
                  sampler_type=sampler_for(stand_in(True)), sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    connect(turned_uv, "", turned, "UVs")
    crowns = node(m, unreal.MaterialExpressionMax, -2250, 890)
    connect(fine, "G", crowns, "A")
    connect(turned, "G", crowns, "B")

    def kind_of_ground(sample, x, y, trees=None):
        v = lerp(m, (sample, "R"), trees if trees is not None else (sample, "G"), wooded, x, y)
        v = lerp(m, v, (sample, "B"), (masks, "R"), x + 200, y)
        v = lerp(m, v, (sample, "A"), sandy, x + 400, y)
        return lerp(m, v, 0.5, (masks, "G"), x + 600, y)

    near = times(m, kind_of_ground(fine, -2000, 700, crowns), 2.0, -1200, 700)
    far = lerp(m, 1.0, times(m, kind_of_ground(coarse, -2000, 1000), 2.0, -1200, 1000), scalar(m, "DetailCoarse", 0.45, -1200, 1150), -1000, 1000)
    detail = lerp(m, 1.0, times(m, near, far, -800, 850), scalar(m, "DetailStrength", 0.8, -800, 1000), -600, 850)
    detail = lerp(m, detail, 1.0, wetness, -500, 850)  # (no grass on water)

    # Shaded as a printed relief map is, on top of whatever the lamp does.
    # (the picture's blue is how squarely the ground faces a low sun in the north-west, shadows and all: the sun's
    # share of the light is warm and the shade's cool, so a lit slope and a shaded one differ in colour too)
    sun = times(m, (relief, "B"), scalar(m, "SunReach", 2.2, -1300, 180), -1100, 100)
    light = plus(m, vector(m, "ShadeColour", (0.43, 0.48, 0.58, 1.0), -1100, 260),
                 times(m, vector(m, "SunColour", (0.63, 0.56, 0.45, 1.0), -1100, 420), sun, -900, 300), -700, 200)
    c = times(m, times(m, c, detail, -400, -400), light, -200, -400)
    # The staff map (art fix 11): from the top of the zoom the land is a sheet of paper, as the staff's own map
    # is. The hills are shaded on it in sepia, as if printed (from the same picture that shades the living
    # ground); each country is tinted by hand, a wash all over and a firm band of colour inside its frontier.
    # "Paper" is nothing until the eye is high, and all of it at the top.
    # Ground that nobody of the player's can see is the same paper at any height (the "Fog" picture says where):
    # the map showing through where the living table is not known. There the paper is a shade darker and warm
    # whoever holds it, the wash is thin, and the holder's colour is carried by the ink: fine slanting lines ruled
    # across it, and the band inside the frontier.
    paper = scalar(m, "Paper", 0.0, 0, -900)
    fog = times(m, (fog_picture, "R"), scalar(m, "FogStrength", 1.0, -2300, -1700), -2100, -1800)
    # (only the staff map is a sheet of paper now: unseen ground keeps its real ground, under the haze below)
    sheeted = paper
    hill = one_in(m, unreal.MaterialExpressionSaturate,
                  plus(m, scalar(m, "PaperShade", 0.6, -600, -1000), times(m, (relief, "B"), scalar(m, "PaperSun", 0.92, -600, -900), -450, -950), -300, -950), -150, -950)
    sheet = lerp(m, vector(m, "PaperInk", (0.2, 0.135, 0.075, 1.0), -300, -1150), vector(m, "PaperColour", (0.74, 0.66, 0.5, 1.0), -300, -1300), hill, 0, -1100)
    tinted = one_in(m, unreal.MaterialExpressionSaturate,
                    plus(m, times(m, scalar(m, "PaperWash", 0.5, -600, -1450), plus(m, boost, 1.0, -600, -1380), -450, -1420),
                         times(m, (tint, "A"), scalar(m, "PaperBand", 0.62, -600, -1620), -450, -1620), -300, -1480), -150, -1480)
    stain_p = times(m, tint_rgb, plus(m, times(m, hill, 0.5, 0, -1380), 0.6, 100, -1380), 150, -1300)
    sheet = lerp(m, sheet, stain_p, tinted, 250, -1200)
    # (and on the paper the waters are drawn in a blue-grey ink)
    sheet = lerp(m, sheet, vector(m, "PaperWater", (0.13, 0.19, 0.27, 1.0), 300, -1750), times(m, waters, scalar(m, "PaperWaters", 0.75, 300, -1650), 450, -1700), 500, -1500)
    # (on the paper, ground nobody of his can see takes a flat darker wash of its own colour: no lines)
    sheet = times(m, sheet, lerp(m, 1.0, scalar(m, "PaperUnseen", 0.76, 500, -1850), fog, 650, -1800), 800, -1500)
    # THE FOG OF WAR AS A HAZE (Brian, 16 November 2026: "i dont like the lines across. can we make it dark and hazy
    # almost where you can see the map"; the art director's brief; ruling 154). A lamp over a dark table: where he
    # sees, the lamp is on; everywhere else the map is still there, in shadow and haze. The real ground stays under
    # it: two thirds as bright, about half its colour drained (so the holder's stain still shows at half), a cold
    # slate cast; and over it a soft veil of wisps, long and low, that drifts slowly one way. The "Fog" picture says
    # where, and is soft at its edge. From high up the wisps fade into a flat veil, so that they never turn to grain.
    grey_weights = node(m, unreal.MaterialExpressionConstant3Vector, 600, -2300, constant=unreal.LinearColor(0.3, 0.59, 0.11, 0.0))
    grey = node(m, unreal.MaterialExpressionDotProduct, 800, -2300)
    connect(c, "", grey, "A")
    connect(grey_weights, "", grey, "B")
    drained = lerp(m, c, grey, scalar(m, "HazeDrain", 0.5, 800, -2450), 1000, -2300)
    shaded = times(m, times(m, drained, vector(m, "HazeCast", (0.92, 1.0, 1.07, 1.0), 1000, -2450), 1200, -2300), scalar(m, "HazeDark", 0.67, 1200, -2450), 1400, -2300)
    haze_place = node_from(m, unreal.MaterialExpressionComponentMask, node(m, unreal.MaterialExpressionWorldPosition, 0, -2900), 200, -2900, r=True, g=True, b=False, a=False)

    # (The art director's review of the haze as built, 16 November 2026.) A wisp is twice as long as it was and a
    # quarter deeper, about 400 by 150 px from where he plays. The broad wisps and the fine travel one way at one pace,
    # about 5 px a second, the fine riding on the broad: at two paces the veil stirred in place and did not travel.
    # Its run from pocket to wisp is drawn in, so that it reads as haze and not as cloud, which is the weather's sign:
    # a floor of haze lies over the pockets ("HazeFloor"), and the wisps rise out of it more gently.
    # (The art director's ruling of 17 November 2026: the haze travelled at the pace set and nobody could see it,
    # because a wisp was 900 px long and smooth along the way it went. The fix is shape, not speed. The wisps are a
    # picture of their own now, "Haze", which the game makes: bands about 400 px long from where he plays, each with a
    # blunt head and a thinning tail, with lumps about every 150 px that ride with the band. They travel about twenty
    # degrees off their own long axis, so that their edges creep across the province lines. The picture's values are
    # spread exactly as the old wisps' were: no more contrast than before. How far the haze has travelled, east and
    # north, the game says from its own clock ("HazeGone"), so that the pace can be set and held by measure.)
    gone = vector(m, "HazeGone", (0.0, 0.0, 0.0, 0.0), -200, -3050)
    haze_east = node_from(m, unreal.MaterialExpressionComponentMask, haze_place, 0, -2700, r=False, g=True, b=False, a=False)
    haze_north = node_from(m, unreal.MaterialExpressionComponentMask, haze_place, 0, -2580, r=True, g=False, b=False, a=False)
    haze_uv = pair(m, times(m, plus(m, haze_east, times(m, (gone, "R"), -1.0, 100, -2800), 250, -2700), 1.0 / 2920.0, 400, -2700),
                   times(m, plus(m, haze_north, times(m, (gone, "G"), -1.0, 100, -2500), 250, -2580), 1.0 / 2920.0, 400, -2580), 550, -2650)
    wisp = lerp(m, scalar(m, "HazeFloor", 0.55, 1650, -3300), 1.0, (picture(m, "Haze", haze_uv, 800, -2650, numbers=True), "R"), 1720, -3250)
    wisp = times(m, lerp(m, scalar(m, "HazeFlat", 0.72, 1650, -3050), wisp, scalar(m, "HazeWispy", 1.0, 1650, -3150), 1800, -2950), scalar(m, "HazeWisps", 0.38, 1800, -3100), 1950, -2950)
    hazed = lerp(m, shaded, vector(m, "HazeColour", (0.21, 0.24, 0.27, 1.0), 1800, -2600), wisp, 2100, -2500)
    c = lerp(m, c, hazed, fog, 2250, -1500)
    c = sky_over(m, c, haze_place, 2600, -7000)
    c = lerp(m, c, sheet, paper, 2400, -600)
    to_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Which way the surface leans: the ground itself, and the tree-tops and the rock on it.
    bumps = picture(m, "Bumps", fine_uv, -2300, 1400, numbers=True)
    trees = times(m, times(m, leaning(m, bumps, "R", "G", -2000, 1400), wooded, -1400, 1400), scalar(m, "TreeBump", 0.55, -1600, 1550), -1200, 1400)
    crags = times(m, times(m, leaning(m, bumps, "B", "A", -2000, 1700), (masks, "R"), -1400, 1700), scalar(m, "RockBump", 0.5, -1600, 1850), -1200, 1700)
    lean = plus(m, plus(m, leaning(m, relief, "R", "G", -2000, 2000), trees, -1000, 1500), crags, -800, 1500)
    squared = node(m, unreal.MaterialExpressionDotProduct, -600, 1500)
    connect(lean, "", squared, "A")
    connect(lean, "", squared, "B")
    upward = one_in(m, unreal.MaterialExpressionSquareRoot,
                    one_in(m, unreal.MaterialExpressionSaturate, plus(m, times(m, squared, -1.0, -400, 1500), 1.0, -250, 1500), -100, 1500), 50, 1500)
    normal = one_in(m, unreal.MaterialExpressionNormalize, pair(m, lean, upward, 200, 1500), 400, 1500)
    # (paper lies flat: the hills are printed on it, not modelled)
    level = node(m, unreal.MaterialExpressionConstant3Vector, 400, 1700, constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0))
    # (and water lies flat too)
    normal = one_in(m, unreal.MaterialExpressionNormalize, lerp(m, normal, level, larger(times(m, sheeted, 0.85, 500, 1650), times(m, wetness, 0.9, 500, 1750), 550, 1700), 600, 1550), 750, 1550)
    to_property(normal, "", unreal.MaterialProperty.MP_NORMAL)

    # (water takes the lamp's light as water does, a little: but none of it on the paper)
    shine = times(m, wetness, one_in(m, unreal.MaterialExpressionOneMinus, sheeted, -350, 380), -250, 380)
    to_property(lerp(m, scalar(m, "Roughness", 0.92, -200, 200), scalar(m, "WetRoughness", 0.32, -200, 260), shine, -50, 220), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(lerp(m, scalar(m, "Specular", 0.22, -200, 300), 0.5, shine, -50, 320), "", unreal.MaterialProperty.MP_SPECULAR)
    finish(m)


# THE LAND'S PAINT WITHOUT WHAT NEVER SHOWS (waste, 26 December 2026; tc.Speed.PlainLand; Tools/plain_paint.py). M_Land is one paint
# for all the campaign map's land, 801 sums and 28 pictures at every point: the New World's squares, the painted rivers, the
# tropics' canopy, straw under a blue country, each worked out over Germany too, where a number or a picture has made it nought.
# These are build_land's own graph again, less what comes to nothing on the ground each is laid on. What is known of that ground
# stands here, and the game lays a form only where it is so (Campaign/PlainLand.h, which reads the pictures it has painted):
# a picture's four parts by their least and greatest, a parameter by its one value.
# (No country's blue is marked for the New World's wheat beside it: the film look's rule, FCampaignGround::MarksCool.)
PLAIN_LAND_UNMARKED = [(0.0, 1.0), (0.0, 1.0), (0.0, 1.0), (0.0, 114.0 / 255.0)]
# (No square field: the picture of the fields' lie never says "no turn", red 255 and green 128. Either its red is less or its green more.)
PLAIN_LAND_TURNED = ([(0.0, 254.0 / 255.0), (0.0, 1.0), (0.0, 1.0)], [(0.0, 1.0), (129.0 / 255.0, 1.0), (0.0, 1.0)])
PLAIN_LANDS = {
    # Europe's own sheet with the picture of farmland: no shake in its shading, no fringe to its woods, no plots with an edge and no
    # hedges drawn, no painted waters, and every wood of Europe's canopy (ground of another bears no wood and has none near: HasEuropesCanopy).
    "M_PlainLandHome": (
        {"ReliefJitter": (0.0, 0.0, 0.0, 0.0), "WoodsFringe": 0.0, "PlotEdge": 0.0, "HedgeStrength": 0.0, "FieldBond": 0.0},
        [{"Relief": PLAIN_LAND_UNMARKED, "Lie": turned + [(1.0, 1.0)], "Wet": [(1.0, 1.0), (1.0, 1.0), (0.0, 0.0), (0.0, 0.0)],
          "WetInk": [(1.0, 1.0), (1.0, 1.0), (0.0, 0.0), (0.0, 0.0)]} for turned in PLAIN_LAND_TURNED]),
    # A sheet beyond Europe with no square field on it.
    "M_PlainLandPlots": ({}, [{"Relief": PLAIN_LAND_UNMARKED, "Lie": turned + [(0.0, 1.0)]} for turned in PLAIN_LAND_TURNED]),
    # Any sheet.
    "M_PlainLandWide": ({}, [{"Relief": PLAIN_LAND_UNMARKED}]),
}


def build_plain_land_or_tell(name):
    """One of PLAIN_LANDS, laid only with tc.Speed.PlainLand on: without it the land wears M_Land, and the game says so. Whatever goes
    wrong in it is told, and the rest of the content is built as before."""
    import runpy
    import traceback
    try:
        plain = runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "plain_paint.py"))
        numbers, pictures = PLAIN_LANDS[name]
        plain["make"](globals(), build_land, name, numbers, pictures)
    except Exception:
        unreal.log_error(f"Theater Command: {name} was not built (the campaign map's land keeps M_Land):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/{name}"):
                eal.delete_asset(f"{MATERIALS}/{name}")
        except Exception:
            unreal.log_error(f"Theater Command: and the half-built {name} could not be removed:\n" + traceback.format_exc())


# The breakers' measures (release 2, surf on the coasts: the art director's campaign map upgrade 4, 25 November 2026;
# tc.Map.Surf). In one place, so that the cloud's check (Tools/sea_surf) builds the material from the same numbers
# and compares what it draws with the picture they were judged on. Distances from the shore are the Water picture's
# alpha (1 at sixty of the table's units); lengths along the table are its own units; times are seconds.
SEA_BREAKERS = {
    "Every": 5.0,       # from a breaker's rising to its last wash; there are three sets, a third of that apart
    "Uneven": 0.7,      # how far the slow unevenness puts one stretch of coast ahead of the next, in beats
    "From": 0.85,       # where she rises ...
    "To": 0.09,         # ... and where she ends
    "Slows": 0.75,      # under 1: she comes in fast and slows on the beach
    "Wob": 0.18,        # how far a crest bows out of the line of equal depth
    "BowLong": 520.0,   # one turn of the Waves picture for the bows
    "GapLong": 1100.0,  # and for the gaps along a crest
    "Gap": 0.43,        # how much of a crest's length is missing (at a half, half of it)
    "Lace": 0.55,       # how far the chop tears the foam
    "Front": 0.035,     # how sharp she is on the side nearer the land
    "Tail": 0.2,        # the foam she leaves behind her, seaward
    "Young": 0.35,      # how much of that tail she has as she rises
    "Gain": 2.0,        # how much foam a breaker is, beside the wash's line
    "Lee": 0.2,         # what is left of it in a bay's lee (the Shore picture's red is how open the coast is)
    "White": 0.9,       # how far a crest goes from the surf's pale blue toward white
    "Deep": 0.08,       # none at all where the Water picture's alpha is 1: this far inside it they are whole
}


def sea_by_hour(m, water):
    """The sea's colour out of the picture the game paints, graded by the hour. Shared by M_Sea and M_SeaTrue."""
    # The hour's grading of the water, all of it nothing by day: by moonlight the game greys it (lit by a blue moon,
    # blue water goes cobalt), tints it and lifts the deeps a little.
    weights = node(m, unreal.MaterialExpressionConstant3Vector, -1250, -760, constant=unreal.LinearColor(0.3, 0.59, 0.11, 0.0))
    brightness = node(m, unreal.MaterialExpressionDotProduct, -1100, -760)
    connect(water, "RGB", brightness, "A")
    connect(weights, "", brightness, "B")
    greyed = lerp(m, (water, "RGB"), brightness, scalar(m, "Grey", 0.0, -1100, -880), -950, -760)
    graded = plus(m, times(m, greyed, vector(m, "Tint", (1.0, 1.0, 1.0, 1.0), -950, -960), -800, -760), vector(m, "Lift", (0.0, 0.0, 0.0, 1.0), -800, -960), -650, -760)
    return graded, brightness


def sea_on_paper(m, water, brightness):
    """The sea of the staff map, and how much of it is asked for ("Paper"). Shared by M_Sea and M_SeaTrue."""
    # The staff map (art fix 11): from the top of the zoom the sea is pale blue-grey paper, a little darker over the
    # deeps, with the coast drawn in ink and a second line ruled round it a little way out, as a chart has.
    paper = scalar(m, "Paper", 0.0, 0, -900)

    def ruled(at, wide, x, y):
        off = one_in(m, unreal.MaterialExpressionAbs, plus(m, (water, "A"), -at, x, y), x + 150, y)
        return one_in(m, unreal.MaterialExpressionSaturate, plus(m, times(m, off, -1.0 / wide, x + 300, y), 1.0, x + 450, y), x + 600, y)

    lines = plus(m, ruled(0.03, 0.09, -1000, -1300), times(m, ruled(0.62, 0.1, -1000, -1450), 0.55, -250, -1450), -100, -1350)
    sheet = lerp(m, vector(m, "PaperSea", (0.3, 0.37, 0.37, 1.0), -300, -1100), vector(m, "PaperDeep", (0.24, 0.31, 0.33, 1.0), -300, -1200),
                 one_in(m, unreal.MaterialExpressionSaturate, plus(m, times(m, brightness, -6.0, -500, -1150), 1.0, -400, -1150), -300, -1050), -100, -1100)
    sheet = lerp(m, sheet, vector(m, "PaperSeaInk", (0.1, 0.15, 0.17, 1.0), -100, -1250), one_in(m, unreal.MaterialExpressionSaturate, lines, 0, -1350), 100, -1150)
    return sheet, paper


def build_sea(name="M_Sea", breakers=None):
    """The sea: its colour from a picture the game paints (pale over the shoals, dark over the deeps), glossy
    like poured resin, with two sets of small ripples sliding across each other so that the lamp glints and moves on it;
    and over that paint a swell, a chop, glints and a wash of foam that move (the moving sea, below).
    breakers (M_SeaSurf, release 2: SEA_BREAKERS): the same sea with breakers rolling in on an open coast (5, below).
    Its own material, so that the sea without them pays nothing for them; with none asked, every node of M_Sea is made
    as it was, in the order it was (Tools/sea_surf holds that to account)."""
    m = new_material(name)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1800, 0)
    water = picture(m, "Water", uv, -1400, 0)
    # A thin white line of surf just off every shore: the picture's alpha is how far offshore a point is (1 at six
    # map units), and the surf lies between about a tenth of a unit and two thirds of one.
    # (how strong it is on each stretch of shore is in a second picture: it comes and goes, and is strongest where
    # the open ocean runs in)
    shore = picture(m, "Shore", uv, -1400, -500, numbers=True)
    graded, brightness = sea_by_hour(m, water)
    # THE MOVING SEA (Brian, 16 November 2026: "can we make the ocean and water ripple and move so its not stagment?";
    # the art director's moving-water brief). The chart stays the chart: the colours and the depths he reads stay
    # where they are, and the surface moves. Four thin layers, all from one picture the game makes ("Waves": red a
    # swell's heights, green a chop's, blue scattered flecks, alpha a slow unevenness), read several times at
    # different headings, sizes and speeds, so that nothing is seen to slide or to repeat. Measures are the table's
    # own units: at playing height a pixel is about a unit and a half.
    import math
    SAT, INV, SUB = unreal.MaterialExpressionSaturate, unreal.MaterialExpressionOneMinus, unreal.MaterialExpressionSubtract
    position = node(m, unreal.MaterialExpressionWorldPosition, -3600, 1400)
    flat = node_from(m, unreal.MaterialExpressionComponentMask, position, -3400, 1400, r=True, g=True, b=False, a=False)
    wind = math.degrees(math.atan2(0.9, 0.25))  # (the way the flags fly and the smoke leans)
    offshore = (water, "A")  # (how far offshore: 1 at six map units, which are sixty of the table's)

    def along(angle, length, speed, x, y):
        """Where to read the picture so that it lies along a heading (degrees off the wind), one turn of it every
        `length` units, and slides that way at `speed` units a second."""
        a = math.radians(wind + angle)
        u = node(m, unreal.MaterialExpressionDotProduct, x, y)
        connect(flat, "", u, "A")
        connect(node(m, unreal.MaterialExpressionConstant2Vector, x - 220, y + 80, r=math.cos(a) / length, g=math.sin(a) / length), "", u, "B")
        v = node(m, unreal.MaterialExpressionDotProduct, x, y + 180)
        connect(flat, "", v, "A")
        connect(node(m, unreal.MaterialExpressionConstant2Vector, x - 220, y + 260, r=-math.sin(a) / length, g=math.cos(a) / length), "", v, "B")
        slide = node(m, unreal.MaterialExpressionPanner, x + 440, y, speed_x=-speed / length, speed_y=0.0)
        connect(pair(m, u, v, x + 220, y), "", slide, "Coordinate")
        return slide

    def waves(uv, x, y):
        return picture(m, "Waves", uv, x, y, numbers=True)

    def less(a, b, x, y):
        n = node(m, SUB, x, y)
        connect(*(a if isinstance(a, tuple) else (a, "")), n, "A")
        connect(*(b if isinstance(b, tuple) else (b, "")), n, "B")
        return n

    # 1. The swell and the chop: two fields that travel downwind, each read twice so that its crests are short and
    # broken and never ridges. The long swell is about 30 px from crest to crest and moves 5 to 10 px a second; the
    # chop about 11 px, 2 to 5 px a second, heading some 25 degrees off the swell.
    swell = plus(m, plus(m, (waves(along(0.0, 264.0, 10.0, -2800, 1400), -2000, 1400), "R"), (waves(along(12.0, 330.0, 7.5, -2800, 1850), -2000, 1850), "R"), -1700, 1600), -1.0, -1550, 1600)
    chop = plus(m, plus(m, (waves(along(25.0, 192.0, 5.0, -2800, 2300), -2000, 2300), "G"), (waves(along(7.0, 150.0, 3.5, -2800, 2750), -2000, 2750), "G"), -1700, 2500), -1.0, -1550, 2500)
    wave = plus(m, times(m, swell, scalar(m, "Swell", 1.3, -1550, 1750), -1350, 1600), times(m, chop, scalar(m, "Chop", 0.55, -1550, 2650), -1350, 2500), -1150, 2000)
    crest = one_in(m, SAT, plus(m, times(m, wave, 1.7, -1000, 1900), -0.42, -850, 1900), -700, 1900)
    trough = one_in(m, SAT, times(m, wave, -1.2, -1000, 2100), -700, 2100)
    # (the crests' light fades toward the shore, to about a third of its strength at the land)
    from_shore = lerp(m, 0.33, 1.0, one_in(m, SAT, times(m, offshore, 1.0 / 0.63, -1000, 2300), -850, 2300), -700, 2300)
    heave = times(m, plus(m, times(m, crest, scalar(m, "Crest", 0.34, -700, 1750), -500, 1900), times(m, trough, scalar(m, "Trough", -0.13, -700, 2200), -500, 2100), -350, 2000), from_shore, -200, 2000)
    # 2. The shallows flicker: within about 30 px of land a finer chop crosses the first. A flicker, never a net of lines.
    fine = plus(m, times(m, (waves(along(-40.0, 104.0, 4.0, -2800, 3200), -2000, 3200), "G"), 2.0, -1700, 3200), -1.0, -1550, 3200)
    shelf = one_in(m, INV, one_in(m, SAT, times(m, offshore, 1.0 / 0.73, -1400, 3400), -1250, 3400), -1100, 3400)
    flicker = times(m, times(m, plus(m, times(m, one_in(m, SAT, plus(m, times(m, fine, 1.5, -1400, 3100), -0.1, -1250, 3100), -1100, 3100), 0.3, -950, 3100),
                                     times(m, one_in(m, SAT, times(m, fine, -1.0, -1400, 3250), -1100, 3250), -0.17, -950, 3250), -800, 3150), shelf, -650, 3200),
                    scalar(m, "Shallows", 1.0, -800, 3400), -500, 3200)
    moving = times(m, graded, plus(m, plus(m, heave, flicker, -50, 2400), 1.0, 100, 2400), 250, 1200)
    # 3. Glints: tiny pale flecks that sit only on the chop's crests, where two scatterings of flecks cross (so a
    # spot of water stays lit for about a quarter of a second, and the band twinkles). Thick in one broad band, whose
    # heart the game moves with the eye, and thin everywhere else; they thin out toward the land.
    flecks = times(m, (waves(along(25.0, 96.0, 5.0, -2800, 3700), -2000, 3700), "B"), (waves(along(120.0, 77.0, 7.0, -2800, 4150), -2000, 4150), "B"), -1700, 3900)
    lit = one_in(m, SAT, plus(m, times(m, flecks, 8.0, -1550, 3900), -0.45, -1400, 3900), -1250, 3900)
    # (The review of build 1446: they were about three times too many and spread evenly, like snow. They gather on the
    # crests of the waves he sees, the swell's and the chop's together, and nowhere else.)
    on_crests = one_in(m, SAT, plus(m, times(m, wave, 3.4, -1550, 4100), -0.62, -1400, 4100), -1250, 4100)
    heart = vector(m, "GlintAt", (0.0, 0.0, 0.000006, 0.0), -1900, 4500)  # (where the band's heart lies on the table, and one over its reach squared)
    away = less(flat, node_from(m, unreal.MaterialExpressionComponentMask, heart, -1700, 4500, r=True, g=True, b=False, a=False), -1500, 4500)
    far = node(m, unreal.MaterialExpressionDotProduct, -1350, 4500)
    connect(away, "", far, "A")
    connect(away, "", far, "B")
    band = lerp(m, scalar(m, "GlintElsewhere", 0.1, -1200, 4650), 1.0, one_in(m, SAT, one_in(m, INV, times(m, far, (heart, "B"), -1200, 4500), -1050, 4500), -900, 4500), -750, 4500)
    glint = times(m, times(m, times(m, times(m, lit, on_crests, -1100, 4000), band, -950, 4000), one_in(m, SAT, times(m, offshore, 1.0 / 0.24, -1100, 4250), -950, 4250), -800, 4000),
                  scalar(m, "Glints", 1.0, -950, 4350), -650, 4000)
    glinting = lerp(m, moving, vector(m, "GlintColour", (0.68, 0.83, 0.96, 1.0), 100, 1450), glint, 400, 1200)
    # 4. Foam at the shore: a pale line that hugs the land, about 3 px wide at full strength and gone by about 8 px
    # out. It breathes: every three seconds the wash comes in and ebbs, each stretch of coast at its own moment (the
    # slow unevenness sets the moment), and a second, broken, fainter line rolls in from about 13 px out with each
    # wash. It never goes white.
    slow = waves(times(m, flat, 1.0 / 700.0, -2800, 5000), -2000, 5000)
    phase = plus(m, times(m, node(m, unreal.MaterialExpressionTime, -2000, 5300), 1.0 / 3.0, -1800, 5300), times(m, (slow, "A"), 2.5, -1800, 5100), -1600, 5200)
    wash = plus(m, times(m, one_in(m, unreal.MaterialExpressionSine, phase, -1450, 5200), 0.5, -1300, 5200), 0.5, -1150, 5200)
    inner = lerp(m, 0.02, 0.05, wash, -1000, 5100)
    outer = lerp(m, 0.075, 0.15, wash, -1000, 5300)
    reach = node(m, unreal.MaterialExpressionDivide, -700, 5200)
    connect(less(outer, offshore, -850, 5300), "", reach, "A")
    connect(less(outer, inner, -850, 5100), "", reach, "B")
    line = one_in(m, SAT, reach, -550, 5200)
    strength = times(m, times(m, times(m, lerp(m, 0.72, 1.28, wash, -1000, 5500), scalar(m, "Surf", 0.45, -1000, 5650), -850, 5550), 1.35, -700, 5550), lerp(m, 0.6, 1.0, (shore, "R"), -850, 5750), -550, 5600)
    roll = one_in(m, unreal.MaterialExpressionFrac, plus(m, phase, 0.75, -1450, 5900), -1300, 5900)
    near = one_in(m, SAT, one_in(m, INV, times(m, one_in(m, unreal.MaterialExpressionAbs, less(offshore, lerp(m, 0.32, 0.08, roll, -1150, 5900), -1000, 5900), -850, 5900), 1.0 / 0.035, -700, 5900), -550, 5900), -400, 5900)
    rolling = times(m, times(m, times(m, near, one_in(m, SAT, plus(m, times(m, chop, 2.0, -700, 6100), 0.3, -550, 6100), -400, 6100), -250, 6000),
                             node_from(m, unreal.MaterialExpressionSine, roll, -400, 6250, period=2.0), -100, 6000), 0.2, 50, 6000)
    surf = plus(m, line, rolling, 200, 5600)
    whiten = None
    if breakers:
        # 5. Breakers (release 2, the art director's campaign map upgrade 4, on Brian's "I want this to visually wow
        # people on how smooth and realistic and detailed grand it looks"). On an open coast white arcs rise some
        # fifty units out, come in over five seconds and die on the beach: three sets, a third of a beat apart, each
        # stretch of coast at its own moment. A crest is never a ruled line round the land (that reads as a depth
        # line on a chart): it bows in and out of the line of equal depth, it is missing along parts of its length,
        # it is sharp on the side nearer the land and leaves a tail of foam behind it, and the chop tears it. In a
        # bay's lee there is a fifth of it. Three more reads of the Waves picture: one for the bows, two for the gaps.
        b = breakers
        FRAC, ABS = unreal.MaterialExpressionFrac, unreal.MaterialExpressionAbs

        def eased(low, high, value, x, y):
            """Nothing below `low`, whole above `high`, eased between."""
            t = one_in(m, SAT, plus(m, times(m, value, 1.0 / (high - low), x, y), -low / (high - low), x + 150, y), x + 300, y)
            return times(m, times(m, t, t, x + 450, y), plus(m, times(m, t, -2.0, x + 450, y + 80), 3.0, x + 600, y + 80), x + 750, y)

        bow = waves(along(70.0, b["BowLong"], 1.5, -2800, 6600), -2000, 6600)
        gap_one = waves(along(160.0, b["GapLong"], 3.0, -2800, 7050), -2000, 7050)
        gap_two = waves(along(-35.0, b["GapLong"] * 0.83, 2.0, -2800, 7500), -2000, 7500)
        bows = [plus(m, (bow, "A"), -0.5, -1700, 6600), plus(m, (bow, "R"), -0.5, -1700, 6700), plus(m, (gap_two, "R"), -0.5, -1700, 7500)]
        gaps = [(gap_one, "R"), (gap_two, "R"),
                plus(m, plus(m, times(m, (gap_two, "R"), 0.5, -1700, 7050), times(m, (gap_one, "R"), -0.1, -1700, 7150), -1550, 7100), 0.3, -1400, 7100)]
        beat = plus(m, times(m, node(m, unreal.MaterialExpressionTime, -2000, 7900), 1.0 / b["Every"], -1800, 7900), times(m, (slow, "A"), b["Uneven"], -1800, 8000), -1600, 7950)
        lace = lerp(m, 1.0, one_in(m, SAT, plus(m, times(m, chop, 2.5, -1400, 7900), 0.55, -1250, 7900), -1100, 7900), b["Lace"], -950, 7900)
        # (a crest does not bow at the water's edge, where the wash's own line lies)
        shoaling = one_in(m, SAT, times(m, offshore, 6.0, -1400, 8050), -1250, 8050)
        foams, crests = None, None
        for k in range(3):
            y = 8300 + 500 * k
            run = one_in(m, FRAC, plus(m, beat, k / 3.0 + 0.4, -1450, y), -1300, y)  # (0 as she rises, 1 as she ends)
            bowed = plus(m, offshore, times(m, times(m, bows[k], b["Wob"], -1300, y + 100), shoaling, -1150, y + 100), -1000, y + 100)
            come = node(m, unreal.MaterialExpressionPower, -1150, y, const_exponent=b["Slows"])
            connect(run, "", come, "Base")
            off = less(bowed, lerp(m, b["From"], b["To"], come, -1000, y), -850, y)  # (over nothing: seaward of her, behind her)
            grown = lerp(m, b["Young"], 1.0, one_in(m, SAT, times(m, run, 2.0, -1150, y + 200), -1000, y + 200), -850, y + 200)
            reach = node(m, unreal.MaterialExpressionMax, -550, y)
            _feed(m, reach, "A", over(m, off, times(m, grown, b["Tail"], -700, y + 200), -700, y + 100))
            _feed(m, reach, "B", times(m, off, -1.0 / b["Front"], -700, y))
            body = one_in(m, SAT, one_in(m, INV, reach, -400, y), -250, y)
            life = times(m, times(m, one_in(m, SAT, times(m, run, 1.0 / 0.25, -1150, y + 300), -1000, y + 300),
                                     one_in(m, SAT, times(m, one_in(m, INV, run, -1150, y + 400), 1.0 / 0.15, -1000, y + 400), -850, y + 400), -700, y + 350),
                         eased(b["Gap"], b["Gap"] + 0.1, gaps[k], -1450, y + 450), -100, y + 350)
            foamed = times(m, times(m, times(m, body, body, -100, y), life, 50, y), lace, 200, y)
            edge = times(m, one_in(m, SAT, one_in(m, INV, times(m, one_in(m, ABS, off, -700, y - 80), 1.0 / b["Front"], -550, y - 80), -400, y - 80), -250, y - 80), life, 50, y - 80)
            foams = foamed if foams is None else plus(m, foams, foamed, 350, y)
            crests = edge if crests is None else plus(m, crests, edge, 350, y - 80)
        # (how much of them: the game's measure, tc.Map.SurfMuch, times the lee, and none over the open sea)
        much = times(m, times(m, scalar(m, "Breakers", 1.0, 350, 9900), lerp(m, b["Lee"], 1.0, (shore, "R"), 350, 10000), 500, 9950),
                     one_in(m, SAT, times(m, one_in(m, INV, offshore, 350, 10100), 1.0 / b["Deep"], 500, 10100), 650, 10100), 800, 10000)
        surf = plus(m, surf, times(m, times(m, foams, b["Gain"], 800, 9800), much, 950, 9900), 1100, 5700)
        whiten = times(m, one_in(m, SAT, times(m, crests, much, 950, 10100), 1100, 10100), b["White"], 1250, 10100)
    foam = one_in(m, SAT, times(m, surf, strength, 350, 5600), 500, 5600)
    surf_colour = vector(m, "SurfColour", (0.46, 0.74, 0.9, 1.0), 400, 1450)
    if whiten is not None:
        # (a breaker's crest goes toward white; the wash's line stays the surf's pale blue, as it was)
        surf_colour = lerp(m, surf_colour, vector(m, "BreakerColour", (0.8, 0.9, 0.95, 1.0), 400, 1600), whiten, 550, 1500)
    colour = lerp(m, glinting, surf_colour, foam, 700, 1200)
    sheet, paper = sea_on_paper(m, water, brightness)
    colour = lerp(m, sky_over(m, colour, flat, 600, -5200), sheet, paper, 250, -500)
    to_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)

    first_uv = node(m, unreal.MaterialExpressionPanner, -1400, 400, speed_x=0.011, speed_y=0.006)
    connect(world_uv(m, "RippleTiling", 0.0095, -2200, 400), "", first_uv, "Coordinate")
    second_uv = node(m, unreal.MaterialExpressionPanner, -1400, 700, speed_x=-0.007, speed_y=0.009)
    connect(world_uv(m, "RippleTilingSecond", 0.0061, -2200, 700), "", second_uv, "Coordinate")
    first = picture(m, "Ripples", first_uv, -1100, 400, numbers=True)
    second = picture(m, "Ripples", second_uv, -1100, 700, numbers=True)
    lean = times(m, plus(m, leaning(m, first, "R", "G", -800, 400), leaning(m, second, "B", "A", -800, 700), -200, 550),
                 times(m, scalar(m, "RippleStrength", 0.07, -400, 800), one_in(m, unreal.MaterialExpressionOneMinus, paper, -400, 900), -250, 850), 0, 550)
    up = node(m, unreal.MaterialExpressionConstant, 0, 750, r=1.0)
    normal = one_in(m, unreal.MaterialExpressionNormalize, pair(m, lean, up, 200, 550), 400, 550)
    to_property(normal, "", unreal.MaterialProperty.MP_NORMAL)

    # (paper does not shine)
    to_property(lerp(m, scalar(m, "Roughness", 0.16, -400, 100), 0.92, paper, -200, 100), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(lerp(m, scalar(m, "Specular", 0.75, -400, 200), 0.2, paper, -200, 200), "", unreal.MaterialProperty.MP_SPECULAR)
    finish(m)


# THE TRUE SEA of the campaign map (release 2, tc.Map.TrueSea; Brian, 23 December 2026: "remember i love the realistic view and
# i want this to look like a 3d movie production"): its measures, as they were judged on pictures of the Channel, the North
# Sea and Norway (Tools/true_sea). Lengths are the table's units (ten to a map unit; at playing height a pixel is about two and
# a half), leans are how much of the picture's lean is taken, shares of six map units are the Water picture's alpha.
SEA_TRUE = {
    # how the pictures are read: degrees off the wind, one turn of the picture, its pace a second
    "Swell": (0.0, 1150.0, 11.0), "Seas": (-24.0, 610.0, 8.0), "Chop": (19.0, 233.0, 5.0),
    "Gusts": (4.0, 2900.0, 3.0), "Lace": (31.0, 260.0, 1.2), "Shores": (63.0, 900.0, 1.0),
    "LeanSwell": 0.17, "LeanSeas": 0.15, "LeanChop": 0.13,
    "Body": 0.55,        # how much of the chart's colour the water keeps
    "Greyer": 0.08,
    "Heave": 0.55,       # crests lighter, troughs darker
    "Patches": 0.5,      # the gusts' dark water against the slicks
    "Sky": 0.9,          # the sky seen in a wave that leans away
    "Caps": 0.8,         # whitecaps: how many
    "Reach": (0.05, 0.36),  # how far out the foam at a shore lies, in a bay and on an open coast
    "Open": (0.12, 0.34),   # what the Shore picture calls a bay, and what an open coast
    "Lee": 0.2, "Faces": (-0.45, 0.6),  # how much of the surf a coast in the lee keeps; how far a coast must face the wind for all of it
    "Rough": 0.42, "Shine": 0.35,
}


def build_sea_true(name="M_SeaTrue"):
    """THE TRUE SEA: the campaign map's sea as it looks from a bomber (release 2, tc.Map.TrueSea). The chart's colours stay
    where they are, darkened; over them run three sizes of real waves out of one picture (T_MapSea: a wind's own spectrum, made
    by Tools/true_sea/make_sea_pictures.py), so that the lamp lights their sides and the sky shows in the ones that lean away.
    The wind's gusts lie on it as long dark patches with slicks between, whitecaps break where two seas meet in a gust, the
    water goes pale and green over the shallows, and on an open coast the swell breaks into torn foam. Nothing is ruled round
    the land. T_MapFoam holds the foam's lace, the gusts and the raggedness of a shore.

    It takes the numbers M_Sea takes ("Grey", "Tint", "Lift", "Swell", "Chop", "Surf", "GlintAt", "Paper" and the weather's), so
    the game drives both alike. The headings of its six reads are numbers too ("ReadSwell" ...: red and green the heading over
    the length, blue the pace over the length), since on the whole world's map each has to repeat a whole number of times round
    the world. Thirteen reads of pictures, the weather's five among them, where M_Sea has seventeen."""
    import math
    b = SEA_TRUE
    SAT, INV, MAX, DOT = unreal.MaterialExpressionSaturate, unreal.MaterialExpressionOneMinus, unreal.MaterialExpressionMax, unreal.MaterialExpressionDotProduct
    MASK = unreal.MaterialExpressionComponentMask
    pictures = {"MapSea": sea_film_sheet("T_MapSea", "true_sea", "make_sea_pictures.py"), "MapFoam": sea_film_sheet("T_MapFoam", "true_sea", "make_sea_pictures.py")}
    m = new_material(name)
    m.set_editor_property("tangent_space_normal", False)  # (the waves are summed in the world's own frame)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -1800, 0)
    water = picture(m, "Water", uv, -1400, 0)
    shore = picture(m, "Shore", uv, -1400, -500, numbers=True)
    graded, brightness = sea_by_hour(m, water)
    offshore = (water, "A")  # (how far offshore: 1 at six map units)
    flat = node_from(m, MASK, node(m, unreal.MaterialExpressionWorldPosition, -3600, 1400), -3400, 1400, r=True, g=True, b=False, a=False)
    clock = node(m, unreal.MaterialExpressionTime, -3600, 1600)
    wind = math.degrees(math.atan2(0.9, 0.25))  # (the way the flags fly and the smoke leans)
    row = [1400]

    def down():
        row[0] += 260
        return row[0]

    def eased(low, high, value):
        """Nothing at `low`, whole at `high`, eased between (and the other way round where low is the greater)."""
        y = down()
        t = one_in(m, SAT, plus(m, times(m, value, 1.0 / (high - low), -900, y), -low / (high - low), -780, y), -660, y)
        return times(m, times(m, t, t, -540, y), plus(m, times(m, t, -2.0, -540, y + 90), 3.0, -420, y + 90), -300, y)

    def eased_from(low, wide, value):
        """The same where the low end is itself a value: `wide` above it, whole."""
        y = down()
        t = one_in(m, SAT, times(m, plus(m, value, times(m, low, -1.0, -1020, y + 90), -900, y), 1.0 / wide, -780, y), -660, y)
        return times(m, times(m, t, t, -540, y), plus(m, times(m, t, -2.0, -540, y + 90), 3.0, -420, y + 90), -300, y)

    def read(which, name):
        """One read of a picture along its own heading, sliding down it."""
        angle, length, pace = b[which]
        a, y = math.radians(wind + angle), down()
        p = vector(m, "Read" + which, (math.cos(a) / length, math.sin(a) / length, pace / length, 0.0), -3200, y)
        way = node_from(m, MASK, p, -3000, y, r=True, g=True, b=False, a=False)
        across = pair(m, times(m, node_from(m, MASK, p, -3000, y + 90, r=False, g=True, b=False, a=False), -1.0, -2850, y + 90),
                      node_from(m, MASK, p, -3000, y + 180, r=True, g=False, b=False, a=False), -2700, y + 130)
        u, v = node(m, DOT, -2550, y), node(m, DOT, -2550, y + 130)
        for each, heading in ((u, way), (v, across)):
            connect(flat, "", each, "A")
            connect(heading, "", each, "B")
        gone = plus(m, u, times(m, times(m, clock, node_from(m, MASK, p, -2550, y + 220, r=False, g=False, b=True, a=False), -2400, y + 200), -1.0, -2280, y + 200), -2160, y)
        n = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -1900, y, parameter_name=name, texture=pictures[name], sampler_type=sampler_for(pictures[name]))
        connect(pair(m, gone, v, -2040, y), "", n, "UVs")
        return n, math.cos(a), math.sin(a)

    def lean(sample, c, s, much):
        """How the water leans in the world's own frame: the picture's slopes (a half is level, the whole range 1.6 either way)
        turned to its heading."""
        y = down()
        x = plus(m, times(m, (sample, "R"), c, -1600, y), times(m, (sample, "G"), -s, -1600, y + 90), -1480, y)
        z = plus(m, times(m, (sample, "R"), s, -1600, y + 180), times(m, (sample, "G"), c, -1600, y + 270), -1480, y + 180)
        level = (-0.5 * (c - s), -0.5 * (s + c))
        both = pair(m, plus(m, x, level[0], -1360, y), plus(m, z, level[1], -1360, y + 180), -1240, y)
        return times(m, times(m, both, 3.2, -1120, y), much, -1000, y)

    swell, seas, chop = read("Swell", "MapSea"), read("Seas", "MapSea"), read("Chop", "MapSea")
    gusts, lace, shores = read("Gusts", "MapFoam")[0], read("Lace", "MapFoam")[0], read("Shores", "MapFoam")[0]
    # (the game's own measures of the swell and the chop, 1.3 and 0.55 at the full: they go as the eye rises)
    swelling = times(m, scalar(m, "Swell", 1.3, -1800, 900), 1.0 / 1.3, -1650, 900)
    chopping = times(m, scalar(m, "Chop", 0.55, -1800, 1050), 1.0 / 0.55, -1650, 1050)
    windy = plus(m, times(m, (gusts, "G"), 1.15, -1650, 1150), 0.25, -1500, 1150)
    # (Which way the coast faces: offshore is the way the distance from land grows, worked out from how that distance and the
    # place on the table change from one pixel to the next. The swell runs with the wind: it breaks on the coasts it runs in
    # on and leaves the lee sides quiet, or every island wears the same white collar.)
    DDX, DDY = unreal.MaterialExpressionDDX, unreal.MaterialExpressionDDY
    px, py = one_in(m, DDX, flat, -3300, 5200), one_in(m, DDY, flat, -3300, 5350)
    ax, ay = one_in(m, DDX, offshore, -3300, 5500), one_in(m, DDY, offshore, -3300, 5650)

    def part(of, red, x, y):
        return node_from(m, MASK, of, x, y, r=red, g=not red, b=False, a=False)

    def minus(p, q, x, y):
        return plus(m, p, times(m, q, -1.0, x - 100, y + 60), x, y)

    turn = minus(times(m, part(px, True, -3100, 5200), part(py, False, -3100, 5260), -2950, 5200), times(m, part(px, False, -3100, 5320), part(py, True, -3100, 5380), -2950, 5320), -2800, 5200)
    out_x = minus(times(m, ax, part(py, False, -3100, 5500), -2950, 5500), times(m, ay, part(px, False, -3100, 5560), -2950, 5560), -2800, 5500)
    out_y = minus(times(m, ay, part(px, True, -3100, 5640), -2950, 5640), times(m, ax, part(py, True, -3100, 5700), -2950, 5700), -2800, 5640)
    # (times `turn` and not over it: only its sign matters, since the way is brought to a length of one; far out, where the
    # distance no longer grows, there is no way, and the coast faces neither to nor from the wind)
    out = times(m, pair(m, out_x, out_y, -2650, 5500), turn, -2500, 5500)
    long = node(m, DOT, -2350, 5650)
    connect(out, "", long, "A")
    connect(out, "", long, "B")
    against = node(m, DOT, -2350, 5500)
    connect(out, "", against, "A")
    connect(node(m, unreal.MaterialExpressionConstant2Vector, -2500, 5800, r=-math.cos(math.radians(wind)), g=-math.sin(math.radians(wind))), "", against, "B")
    facing = over(m, against, one_in(m, unreal.MaterialExpressionSquareRoot, plus(m, long, 1e-9, -2200, 5650), -2100, 5650), -1950, 5500)
    open_coast = times(m, eased(b["Open"][0], b["Open"][1], (shore, "R")), lerp(m, b["Lee"], 1.0, eased(b["Faces"][0], b["Faces"][1], facing), -200, 5500), -100, 5500)
    # 1. How the water leans: the long swell, the sea the wind raises on it, and the chop, all quieter close to land.
    rough_water = times(m, windy, swelling, -1350, 1150)
    leans = plus(m, plus(m, lean(*swell, times(m, swelling, b["LeanSwell"], -1350, 900)), lean(*seas, times(m, rough_water, b["LeanSeas"], -1200, 1150)), -850, 1500),
                 lean(*chop, times(m, times(m, windy, chopping, -1350, 1050), b["LeanChop"], -1200, 1050)), -700, 1500)
    leans = times(m, leans, lerp(m, 0.45, 1.0, eased(0.0, 0.5, offshore), -700, 1650), -550, 1500)
    normal = one_in(m, unreal.MaterialExpressionNormalize,
                    pair(m, times(m, leans, -1.0, -400, 1500), node(m, unreal.MaterialExpressionConstant, -400, 1620, r=1.0), -250, 1500), -100, 1500)
    # 2. Its colour: the chart's, darker; lighter on the crests, dark where the wind is on it; and the sky in every wave that
    # leans away from the eye.
    high = times(m, plus(m, times(m, plus(m, (swell[0], "B"), -0.5, -1650, 1300), 1.2, -1500, 1300),
                         times(m, times(m, plus(m, (seas[0], "B"), -0.5, -1650, 1400), windy, -1500, 1400), 1.0, -1350, 1400), -1200, 1300), swelling, -1050, 1300)
    light = times(m, plus(m, times(m, high, b["Heave"], -900, 1300), 1.0, -750, 1300), plus(m, times(m, (gusts, "G"), -b["Patches"], -900, 1400), 1.12 + 0.5 * b["Patches"], -750, 1400), -600, 1300)
    body = times(m, lerp(m, graded, brightness_of(m, graded, -600, -300), b["Greyer"], -450, -300), times(m, light, b["Body"], -450, 1300), -300, 0)
    body = plus(m, body, times(m, vector(m, "SeaDeep", (0.0012, 0.0045, 0.0105, 1.0), -600, 100), light, -450, 100), -300, 100)
    body = plus(m, body, times(m, vector(m, "SeaGreen", (0.005, 0.014, 0.0126, 1.0), -450, 200), one_in(m, SAT, times(m, high, 1.6, -900, 1200), -750, 1200), -300, 200), -150, 0)
    seen = node(m, DOT, 50, 1500)
    connect(normal, "", seen, "A")
    connect(node(m, unreal.MaterialExpressionCameraVectorWS, -100, 1650), "", seen, "B")
    away = one_in(m, INV, one_in(m, SAT, seen, 200, 1500), 350, 1500)
    mirrored = times(m, times(m, away, away, 500, 1500), times(m, away, b["Sky"], 500, 1600), 650, 1500)
    colour = plus(m, body, times(m, vector(m, "SeaSky", (0.265, 0.35, 0.435, 1.0), 500, 300), mirrored, 800, 300), 950, 0)
    # 3. The shallows: paler and greener, their edge as ragged as a sandbank's.
    ragged, uneven = (shores, "B"), (shores, "A")
    shoal = eased(0.55, 0.0, plus(m, plus(m, offshore, times(m, ragged, 0.25, -1050, 700), -900, 700), -0.125, -780, 700))
    colour = plus(m, times(m, colour, plus(m, times(m, shoal, 0.55, 950, 200), 1.0, 1100, 200), 1250, 0), times(m, vector(m, "SeaShoal", (0.012, 0.030, 0.024, 1.0), 1100, 350), shoal, 1250, 300), 1400, 0)
    # 4. Foam. At a shore: how far out it lies here (more on an open coast, more here than there), torn by the lace; seaward of
    # it, the swell's own crests break as they come in, on an open coast only, and not everywhere along it. On the open sea:
    # whitecaps, where two seas break at once in a gust.
    surf = times(m, scalar(m, "Surf", 0.45, -1200, 600), 1.0 / 0.45, -1050, 600)
    reach = times(m, plus(m, times(m, open_coast, b["Reach"][1], -900, 500), b["Reach"][0], -780, 500), plus(m, times(m, ragged, 1.3, -900, 600), 0.3, -780, 600), -640, 500)
    lies = one_in(m, SAT, one_in(m, INV, over(m, offshore, reach, -500, 500), -380, 500), -260, 500)
    breaking = plus(m, times(m, (seas[0], "A"), 0.6, -1650, 1900), times(m, (swell[0], "A"), 0.4, -1650, 2000), -1500, 1900)
    torn = plus(m, times(m, (lace, "R"), 0.7, -1500, 2100), 0.3, -1350, 2100)
    fringe = eased_from(plus(m, times(m, lies, -1.05, -1200, 2200), 1.0, -1080, 2200), 0.8, plus(m, times(m, (lace, "R"), 0.7, -1350, 2200), times(m, breaking, 0.3, -1350, 2300), -1200, 2300))
    zone = times(m, times(m, eased(0.7, 0.1, offshore), open_coast, -150, 2400), eased(0.22, 0.6, plus(m, times(m, uneven, 0.45, -1200, 2500), times(m, ragged, 0.55, -1200, 2600), -1080, 2500)), 0, 2400)
    rolling = times(m, eased_from(plus(m, times(m, zone, -0.52, 100, 2700), 1.0, 220, 2700), 0.24, breaking), torn, 350, 2700)
    much = plus(m, times(m, times(m, (gusts, "G"), (gusts, "G"), -1500, 2800), -0.10 * b["Caps"], -1350, 2800), 1.0 - 0.045 * b["Caps"] - 0.06, -1200, 2800)
    caps = times(m, times(m, eased_from(much, 0.12, plus(m, times(m, (swell[0], "A"), 0.55, -1500, 2900), times(m, (seas[0], "A"), 0.45, -1500, 3000), -1350, 2900)), torn, 100, 2900),
                 times(m, eased(0.15, 0.5, offshore), one_in(m, SAT, swelling, -100, 3000), 0, 3000), 250, 2900)
    milk = times(m, times(m, times(m, lies, 0.5, 400, 500), plus(m, times(m, ragged, 0.6, 400, 600), 0.4, 520, 600), 640, 500), surf, 760, 500)
    colour = lerp(m, colour, vector(m, "SeaMilk", (0.17, 0.24, 0.25, 1.0), 1400, 350), one_in(m, SAT, milk, 880, 500), 1550, 0)
    foam = one_in(m, SAT, plus(m, times(m, plus(m, times(m, fringe, 0.9, 500, 2400), times(m, rolling, 0.85, 500, 2600), 650, 2400), surf, 800, 2400), caps, 950, 2400), 1100, 2400)
    colour = lerp(m, colour, vector(m, "SeaFoam", (0.56, 0.61, 0.62, 1.0), 1550, 350), times(m, foam, 0.9, 1400, 500), 1700, 0)
    # 5. The lamp's path: the waves' own steep sides that face it shine, thick in one broad band whose heart the game moves
    # with the eye ("GlintAt"), thin elsewhere.
    heart = vector(m, "GlintAt", (0.0, 0.0, 0.000006, 0.0), -1900, 4500)
    apart = plus(m, flat, times(m, node_from(m, MASK, heart, -1700, 4500, r=True, g=True, b=False, a=False), -1.0, -1550, 4500), -1400, 4500)
    far = node(m, DOT, -1250, 4500)
    connect(apart, "", far, "A")
    connect(apart, "", far, "B")
    near = one_in(m, SAT, one_in(m, INV, times(m, far, (heart, "B"), -1100, 4500), -950, 4500), -800, 4500)
    band = lerp(m, scalar(m, "GlintElsewhere", 0.1, -800, 4650), 1.0, near, -650, 4500)
    toward = node(m, DOT, -500, 4300)
    connect(leans, "", toward, "A")
    connect(node(m, unreal.MaterialExpressionConstant2Vector, -650, 4300, r=0.36, g=0.93), "", toward, "B")
    shining = times(m, times(m, times(m, eased(0.62, 1.05, toward), band, 0, 4400), scalar(m, "Glints", 1.0, 0, 4550), 150, 4400),
                    times(m, one_in(m, INV, foam, 1250, 2550), eased(0.1, 0.4, offshore), 150, 4600), 300, 4400)
    colour = lerp(m, colour, times(m, vector(m, "GlintColour", (0.68, 0.83, 0.96, 1.0), 1700, 350), 1.1, 1850, 350), times(m, shining, 0.68, 1700, 500), 2000, 0)

    sheet, paper = sea_on_paper(m, water, brightness)
    to_property(lerp(m, sky_over(m, colour, flat, 2100, -5200), sheet, paper, 2300, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
    # (paper is flat and does not shine)
    to_property(one_in(m, unreal.MaterialExpressionNormalize, lerp(m, normal, node(m, unreal.MaterialExpressionConstant3Vector, 2150, 1650, constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0)), paper, 2300, 1500), 2450, 1500),
                "", unreal.MaterialProperty.MP_NORMAL)
    to_property(lerp(m, plus(m, times(m, foam, 0.5, 2000, 700), scalar(m, "SeaRough", b["Rough"], 2000, 800), 2150, 700), 0.92, paper, 2300, 700), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(lerp(m, scalar(m, "SeaShine", b["Shine"], 2000, 950), 0.2, paper, 2300, 950), "", unreal.MaterialProperty.MP_SPECULAR)
    finish(m)


def brightness_of(m, colour, x, y):
    """How bright a colour is, as one number."""
    n = node(m, unreal.MaterialExpressionDotProduct, x, y)
    connect(*(colour if isinstance(colour, tuple) else (colour, "")), n, "A")
    connect(node(m, unreal.MaterialExpressionConstant3Vector, x - 150, y + 90, constant=unreal.LinearColor(0.3, 0.59, 0.11, 0.0)), "", n, "B")
    return n


# ---- The ground battle's ground (release 2) -----------------------------------------------------------------------

LAND_TEXTURES = "/Game/Campaign/Textures/Land"


def land_texture(name, cut_out=False, plain=False, whole=False):
    """One of the ground's own detail pictures, painted by Tools/land_look/make_ground_textures.py (or, the leaves,
    make_leaf_textures.py) and kept beside it: brought in under /Game/Campaign/Textures/Land as plain numbers (not
    colours), wrapping, kept as BC7. A cut-out picture (the leaves) keeps its leaves in its smaller pictures: each
    made so that as much of it is over the material's clip (a half) as in the full one, so a hedge does not thin to
    twigs with distance. plain: kept unpacked, four times BC7's size, for a picture whose numbers must stay exact.
    whole: all of it always there, for the trees' pictures: read in piece by piece, a battle's first second showed them
    from their smallest copies (black torn paper at Orel, grey-blue lumps in Normandy, 24 December 2026), and the
    engine cannot tell how large a mesh made in the game stands on the screen."""
    import os
    source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", "land_look", name + ".png")
    if not os.path.isfile(source):
        raise RuntimeError(f"{source} is missing: run Tools/land_look/make_ground_textures.py")
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", LAND_TEXTURES)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    asset_tools.import_asset_tasks([task])
    texture = unreal.load_asset(f"{LAND_TEXTURES}/{name}")
    if texture is None:
        raise RuntimeError(f"{LAND_TEXTURES}/{name} was not imported")
    texture.set_editor_property("srgb", False)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP if plain
                                else unreal.TextureCompressionSettings.TC_BC7)
    if cut_out:
        try:
            texture.set_editor_property("do_scale_mips_for_alpha_coverage", True)
            texture.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0.0, 0.0, 0.0, 0.5))
        except Exception as e:  # (an engine without these: the leaves thin a little with distance, nothing worse)
            unreal.log_warning(f"Theater Command: {name}'s smaller pictures not scaled for their cut-out: {e}")
    if whole:
        texture.set_editor_property("never_stream", True)
    eal.save_asset(texture.get_path_name(), only_if_is_dirty=False)
    unreal.log(f"Theater Command: wrote {texture.get_path_name()}")
    return texture


_AIR = {}  # (the air's picture, brought in once a run)


def air_picture():
    """T_LandCloudWind: the clouds' shadows and their places in the day's order, and the wind's gusts. Kept unpacked: BC7
    shares each 4 x 4 block's few bits among the three, so a cloud's number came back two or three off by blocks 16 m
    across, and the clouds whose place lay next to the day's cover were let through or left out block by block: dark square
    tiles on Prokhorovka's plough, pale rings and hooks in the shade at Vinnitsa (the Mac, 24 December 2026)."""
    return _AIR.get("picture") or _AIR.setdefault("picture", land_texture("T_LandCloudWind", plain=True))


def wind_gust(m, x, y, vertex):
    """THE WIND'S GUSTS (release 2; Brian, 23 November: "can we make the grass, trees, and sky more visually realistic
    and epic?"). How hard the wind blows at a point now, 0 (a lull) to 1 (a gust): T_LandCloudWind's green
    (Tools/land_look/make_sky_textures.py), "GustSize" metres a repeat, carried downwind ("WindWay", the world's X and
    Y) at "WindTravel" metres a second on the game's clock, so the gusts run over the field as they do over corn.
    vertex: read for World Position Offset (its smallest picture never taken, as a vertex has no footprint; the point
    where it stands before any offset)."""
    air = air_picture()
    where = node(m, unreal.MaterialExpressionWorldPosition, x, y)
    if vertex:
        where.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    metres = times(m, node_from(m, unreal.MaterialExpressionComponentMask, where, x + 150, y, r=True, g=True, b=False, a=False), 0.01, x + 300, y)
    way = node_from(m, unreal.MaterialExpressionComponentMask, vector(m, "WindWay", (0.91, 0.41, 0.0, 0.0), x, y + 120), x + 150, y + 120,
                    r=True, g=True, b=False, a=False)
    run = times(m, times(m, way, scalar(m, "WindTravel", 5.0, x + 150, y + 220), x + 300, y + 150), node(m, unreal.MaterialExpressionTime, x + 300, y + 250), x + 450, y + 150)
    uv = over(m, plus(m, metres, times(m, run, -1.0, x + 600, y + 150), x + 750, y + 50), scalar(m, "GustSize", 150.0, x + 750, y + 200), x + 900, y + 50)
    gust = node(m, unreal.MaterialExpressionTextureSample, x + 1050, y, texture=air, sampler_type=sampler_for(air))
    if vertex:
        gust.set_editor_property("mip_value_mode", unreal.TextureMipValueMode.TMVM_MIP_LEVEL)
        gust.set_editor_property("const_mip_value", 0)
    connect(uv, "", gust, "UVs")
    return (gust, "G"), metres, way


def wind_sway(m, x, y, leaves=False):
    """The World Position Offset of a thing the wind bends: grass, corn, a shrub or a tree, about its foot (the instance's
    own origin; its height read in its own space, so a man or a house never moves, as their materials have none).
    It leans downwind by "Bend" (radians at a full gust; nothing unless C++ says, so the battle without the wind is as
    before) times the day's calm share ("WindCalm") and the gust over it, and springs back and forth a little in the gust
    ("Spring" of it, "SpringHz" a second). A blade leans as a whole from its root; a tree bends more toward its top
    ("BendCurve" 1: the lean grows as its height over "BendHeight" metres). leaves: each card also flutters on its own
    ("Flutter" metres at a gust, about "FlutterHz" a second)."""
    gust, metres, way = wind_gust(m, x, y, True)
    where = node(m, unreal.MaterialExpressionWorldPosition, x, y + 500)
    where.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    own = node(m, unreal.MaterialExpressionTransformPosition, x + 150, y + 500,
               transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
               transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    connect(where, "", own, "")
    high = node(m, unreal.MaterialExpressionMax, x + 450, y + 500)
    _feed(m, high, "A", times(m, node_from(m, unreal.MaterialExpressionComponentMask, own, x + 300, y + 500, r=False, g=False, b=True, a=False), 0.01, x + 400, y + 560))
    _feed(m, high, "B", 0.0)
    reach = times(m, high, lerp(m, 1.0, over(m, high, scalar(m, "BendHeight", 12.0, x + 450, y + 650), x + 600, y + 600),
                                scalar(m, "BendCurve", 0.0, x + 600, y + 700), x + 750, y + 600), x + 900, y + 550)
    time = node(m, unreal.MaterialExpressionTime, x + 1050, y + 300)
    along = node(m, unreal.MaterialExpressionDotProduct, x + 1050, y + 400)
    connect(metres, "", along, "A")
    connect(way, "", along, "B")
    spring = node(m, unreal.MaterialExpressionSine, x + 1350, y + 350, period=1.0)
    # (each copy on its own beat: a tree, a tuft, a sheaf of corn swings out of step with its neighbours; the art
    # director's round 1, 23 November)
    own_beat = node(m, unreal.MaterialExpressionPerInstanceRandom, x + 1050, y + 480)
    connect(plus(m, plus(m, times(m, time, scalar(m, "SpringHz", 0.55, x + 1050, y + 200), x + 1200, y + 300), times(m, along, 0.04, x + 1200, y + 400), x + 1300, y + 350),
                 own_beat, x + 1300, y + 450), "", spring, "")
    push = plus(m, lerp(m, scalar(m, "WindCalm", 0.3, x + 1200, y + 100), 1.0, gust, x + 1350, y + 100),
                times(m, times(m, spring, scalar(m, "Spring", 0.25, x + 1350, y + 450), x + 1500, y + 400), gust, x + 1650, y + 400), x + 1800, y + 200)
    lean = times(m, times(m, times(m, push, scalar(m, "Bend", 0.0, x + 1800, y + 300), x + 1950, y + 250), reach, x + 2100, y + 300), 100.0, x + 2250, y + 300)
    offset = pair(m, times(m, way, lean, x + 2400, y + 250), node(m, unreal.MaterialExpressionConstant, x + 2400, y + 400, r=0.0), x + 2550, y + 300)
    if leaves:
        # (each card on its own: three slow beats out of step, by where its corners stand)
        whole = times(m, node_from(m, unreal.MaterialExpressionComponentMask, where, x + 150, y + 800, r=True, g=True, b=True, a=False), 0.01, x + 300, y + 800)
        beats = []
        for k, (rate, ax, ay, az, share) in enumerate(((1.0, 1.7, 0.9, 2.3, 1.0), (0.83, 0.8, 2.1, 1.3, 0.8), (1.21, 2.6, 1.4, 0.7, 0.6))):
            phase = node(m, unreal.MaterialExpressionDotProduct, x + 450, y + 800 + 120 * k)
            connect(whole, "", phase, "A")
            connect(node(m, unreal.MaterialExpressionConstant3Vector, x + 300, y + 880 + 120 * k, constant=unreal.LinearColor(ax, ay, az, 0.0)), "", phase, "B")
            beat = node(m, unreal.MaterialExpressionSine, x + 900, y + 800 + 120 * k, period=1.0)
            connect(plus(m, times(m, time, times(m, scalar(m, "FlutterHz", 2.2, x + 450, y + 1200), rate, x + 600, y + 1200 + 40 * k), x + 750, y + 800 + 120 * k), phase, x + 800, y + 800 + 120 * k), "", beat, "")
            beats.append(times(m, beat, share, x + 1050, y + 800 + 120 * k))
        shake = pair(m, pair(m, beats[0], beats[1], x + 1200, y + 850), beats[2], x + 1350, y + 900)
        strength = times(m, times(m, scalar(m, "Flutter", 0.0, x + 1350, y + 1000), lerp(m, 0.4, 1.0, gust, x + 1350, y + 1100), x + 1500, y + 1000), 100.0, x + 1650, y + 1000)
        offset = plus(m, offset, times(m, shake, strength, x + 1800, y + 900), x + 2700, y + 500)
    return offset


def windy(name, make):
    """The wind's part of a material that stood before it (M_LandSurface, M_LandLeaves, M_LandStalks): made, or, if
    anything in it goes wrong, told and left out, so the material is built as it was without the wind."""
    import traceback
    try:
        return make()
    except Exception:
        unreal.log_error(f"Theater Command: {name} built without the wind:\n" + traceback.format_exc())
        return None


def wind_sheen(m, x, y, ripe=None):
    """What a gust does to a field's look from afar: the grass and the corn bent over show their paler sides, so each
    gust runs over a field as a light patch and each lull as a darker one, moving with the lean (the same gusts). A
    share about 1, by "Sheen" (nothing unless C++ says). ripe: where the paint is ripe grain (0..1), by "SheenRipe"
    there instead (the art director's round 1: ripe wheat, barley, gaoliang show it most)."""
    gust, _, _ = wind_gust(m, x, y, False)
    amount = scalar(m, "Sheen", 0.0, x + 1050, y + 100)
    if ripe is not None:
        amount = lerp(m, amount, scalar(m, "SheenRipe", 0.0, x + 1050, y + 200), ripe, x + 1200, y + 150)
    return plus(m, times(m, plus(m, gust, -0.5, x + 1200, y), times(m, amount, 2.0, x + 1350, y + 100), x + 1500, y), 1.0, x + 1650, y)



def _land_ground_text(tracks=False):
    """What M_LandFields' first Custom node runs for each pixel: Battle/LandRowsChip.inl as it stands (its Laid: the field's own
    tone, and the snow, sand, grass or scrub that lies over the land) and its glue, the same steps as the cloud painter's
    (Tools/land_field/land_surface_picture.h, Lay): keep the two alike. It hands on what it read of the fields' map, for the
    second (_land_rows_text). tracks: under a vehicle's marks, whose own points say nothing of where men had made the ground
    (a lane's floor), so that is asked of the map. Tools/land_field/rows_chip_check.py compiles both."""
    lane = """
// (nothing grows or drifts on a lane's floor)
float LgHalf = Lr.LaneHalf(LrNear);
if (LgHalf > 0.1f)
	LgOpen = LgOpen * saturate((abs(LgSaid.z * 255.0f - 128.0f) / 16.0f - LgHalf) / 0.5f);""" if tracks else ""
    return _battle_text("LandRowsChip.inl") + """
// (the glue: one pixel of the ground, LrWhere its metres north and east)
FLandRows Lr;
Lr.Pad = 0.0f;
float2 LrAt = (float2(LrWhere.y, LrWhere.x) - LrPlace.xy) * LrPlace.z - 0.5f;
float2 LrCell = floor(LrAt);
float2 LrPart = LrAt - LrCell;
int2 LrMost = int2(LrSize.xy + 0.5f) - int2(1, 1);
int2 LrOne = int2(LrCell);
float4 LrA = LrMap.Load(int3(clamp(LrOne, int2(0, 0), LrMost), 0));
float4 LrB = LrMap.Load(int3(clamp(LrOne + int2(1, 0), int2(0, 0), LrMost), 0));
float4 LrC = LrMap.Load(int3(clamp(LrOne + int2(0, 1), int2(0, 0), LrMost), 0));
float4 LrD = LrMap.Load(int3(clamp(LrOne + int2(1, 1), int2(0, 0), LrMost), 0));
// (which way the rows run and what lies there are no numbers to read between: the nearest point's own)
float4 LrLow = LrPart.x < 0.5f ? LrA : LrB;
float4 LrHigh = LrPart.x < 0.5f ? LrC : LrD;
float4 LrNear = LrPart.y < 0.5f ? LrLow : LrHigh;
LgNear = LrNear;
LgSaid = Lr.Between(LrA, LrB, LrC, LrD, LrPart.x, LrPart.y);
float LrWay = Lr.Way(LrNear);
float LrSharp = exp2(View.MaterialTextureMipBias);
float2 LrStepX = ddx(LrWhere);
float2 LrStepY = ddy(LrWhere);
// (a picture only where something is read of it: the long grass its blades, a worked field its rows)
LgRead = float4(0.5f, 0.5f, 0.5f, 0.5f);
if (Lr.Grown(LrNear) > 0.5f)
	LgRead = LrSward.SampleGrad(LrSwardSampler, LrWhere.yx / 32.0f, LrStepX.yx * (LrSharp / 32.0f), LrStepY.yx * (LrSharp / 32.0f));
else if (Lr.Rowed(LrNear) > 0.5f)
	LgRead = LrRows.SampleGrad(LrRowsSampler, Lr.Turned(LrWay, LrWhere.y, LrWhere.x),
		Lr.Turned(LrWay, LrStepX.y, LrStepX.x) * LrSharp, Lr.Turned(LrWay, LrStepY.y, LrStepY.x) * LrSharp);
// (the fields' plain tones there; and how far inside the map it is, metres: LandField::Ground's RimFrom and RimOver)
float2 LgSize = max(LrSize.xy, float2(1.0f, 1.0f));
float2 LgOnMap = (float2(LrWhere.y, LrWhere.x) - LrPlace.xy) * LrPlace.z;
float2 LgPer = float2(LrPlace.z, LrPlace.z) / LgSize;
float4 LgTone = LgPaint.SampleGrad(LgPaintSampler, LgOnMap / LgSize, LrStepX.yx * LgPer * LrSharp, LrStepY.yx * LgPer * LrSharp);
float2 LgRim = min(LgOnMap, LrSize.xy - LgOnMap) / max(LrPlace.z, 0.0001f);
float LgIn = saturate((min(LgRim.x, LgRim.y) - 4.0f) / 60.0f);
float LgOpen = LgNatural;""" + lane + """
// (what lies over the land, read as the wind blows, and once more wider where the wind drew it)
float4 LgOwnRead = float4(0.5f, 0.5f, 0.5f, 0.5f);
float4 LgWideRead = float4(0.5f, 0.5f, 0.5f, 0.5f);
if (LgHow.x > 0.5f && LgOpen * LgIn > 0.0f)
{
	float2 LgDrawn = Lr.Downwind(LrWhere.y, LrWhere.x);
	float2 LgDrawnX = Lr.Downwind(LrStepX.y, LrStepX.x) * LrSharp;
	float2 LgDrawnY = Lr.Downwind(LrStepY.y, LrStepY.x) * LrSharp;
	LgOwnRead = LgOver.SampleGrad(LgOverSampler, LgDrawn, LgDrawnX, LgDrawnY);
	if (LgHow.x < 5.5f && (LgHow.x < 2.5f || LgHow.x > 3.5f))
		LgWideRead = LgOver.SampleGrad(LgOverSampler, LgDrawn * 0.37f + float2(0.31f, 0.57f), LgDrawnX * 0.37f, LgDrawnY * 0.37f);
}
FLandLaid LgLaid = Lr.Laid(float4(LgOwn, LgWhole), LgOpen, LrNear, LgRead, LgTone, LgOwnRead, LgWideRead, LgUnder, LgHow, LgIn,
	sqrt(abs(LrStepX.x * LrStepY.y - LrStepX.y * LrStepY.x)), LgLit, LgFine.yx, float4(ddx(LgFine).yx, ddy(LgFine).yx), LgSaid.w);
LgLean = LgLaid.Lean;
LgCover = LgLaid.Cover;
LgEven = LgLaid.Even;
return LgLaid.Paint;
"""


def _land_rows_text():
    """What M_LandFields' second Custom node runs for each pixel: Battle/LandRowsChip.inl as it stands (its Tint: the rows, the
    field's rank edge, a lane's tracks, the grass) and its glue, on what the first read of the fields' map (_land_ground_text).
    The same steps as the cloud painter's (Tools/land_field/land_surface_picture.h, Lay): keep the two alike."""
    return _battle_text("LandRowsChip.inl") + """
// (the glue: one pixel of the ground, LrWhere its metres north and east; what lies over the land hides its rows)
FLandRows Lr;
Lr.Pad = 0.0f;
float LrWay = Lr.Way(LrNear);
float2 LrStepX = ddx(LrWhere);
float2 LrStepY = ddy(LrWhere);
float LrLongest = sqrt(max(dot(LrStepX, LrStepX), dot(LrStepY, LrStepY)));
return Lr.Tint(LrNear, LrSaid, LrRead, LrLieA, LrLieB, LrUp, LrHow.x * LrBare, LrHow.y * LrBare, LrHow.z, LrGreen,
	Lr.Turned(LrWay, LrWhere.y, LrWhere.x).x * 24.0f, (abs(Lr.Turned(LrWay, LrStepX.y, LrStepX.x).x) + abs(Lr.Turned(LrWay, LrStepY.y, LrStepY.x).x)) * 24.0f,
	LrLongest, LrLongest * LrLongest / max(abs(LrStepX.x * LrStepY.y - LrStepX.y * LrStepY.x), 0.0000001f), LrDeep, LrWorn, LrFine, LrEven);
"""


def _land_wet_text():
    """What M_LandFieldsWet's third Custom node runs for each pixel: Battle/LandRowsChip.inl as it stands (its Wetted: the
    ground as rain leaves it, water standing in its low places and the sky given back) and its glue, on the ground's finished
    colour and facing. The same steps as the cloud painter's (Tools/land_field/land_surface_picture.h, Lay): keep the two
    alike. The field's east and north are the world's Y and X."""
    return _battle_text("LandRowsChip.inl") + """
// (the glue: one pixel of the ground, LgFine its metres north and east, WeEye the way from it to the eye)
FLandRows Lr;
Lr.Pad = 0.0f;
float2 WeStepX = ddx(LgFine);
float2 WeStepY = ddy(LgFine);
float WePixel = sqrt(abs(WeStepX.x * WeStepY.y - WeStepX.y * WeStepY.x));
FLandWet WeMade = Lr.Wetted(WePaint, WeFacing.yxz, WeUp, -WeEye.yxz, LrNear, LrSaid, LrRead, WeNatural, LgCover < 0.999f ? 1.0f : 0.0f, LrGreen, LrWorn, LrFine, LrLieA,
	LgFine.yx, WePixel, float4(WetHow.x, WetHow.y, WeTime, WetHow.w), WetLow, WetHigh);
WeShine = WeMade.Shine;
WeNormal = WeMade.Facing.yxz;
WeDull = WeMade.Rough;
return WeMade.Paint;
"""


def plain_metres(m, metres, x, y, near=False):
    """The world's metres as plain numbers: the world's own hold more places than a Custom node takes; right for 32 km round,
    in steps of 4 mm. near: for a battle's own field, right from 512 m short of its corner to 3,584 m past it, in steps of a
    quarter of a millimetre: what is read by the centimetre close to the eye (a mark's print, a wall's stones) would
    stand in stairs else."""
    span, back = (4096.0, 0.125) if near else (65536.0, 0.5)
    return times(m, plus(m, one_in(m, unreal.MaterialExpressionFrac, plus(m, times(m, metres, 1.0 / span, x, y), back, x + 150, y), x + 300, y), -back, x + 450, y), span, x + 600, y)


def eye_relative(m, x, y):
    """Where a point is from the eye, in centimetres: a small number, whole and smooth, for how far it moves over a pixel
    (the slopes of its place in the world, however kept, are noise close by)."""
    where = node(m, unreal.MaterialExpressionWorldPosition, x, y)
    where.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    return where


def _shader_words(file):
    """A Battle/*.inl that the cloud's painter compiles as C++, its words for pictures turned into the shader's."""
    import re
    ink = _battle_text(file)
    ink = re.sub(r"LT_TEXTURE\((\w+)\)", r"Texture2D \1, SamplerState \1Sampler", ink)
    ink = re.sub(r"LT_READ_LOD\((\w+), ", r"\1.SampleLevel(\1Sampler, ", ink)
    ink = re.sub(r"LT_READ\((\w+), ", r"\1.SampleGrad(\1Sampler, ", ink)
    left = re.search(r"LT_\w+\(.{0,40}", re.sub(r"//[^\n]*", "", ink))
    if left:
        raise RuntimeError(f"Battle/{file} holds a word that _shader_words does not know: " + left.group(0))
    return ink


def _land_track_text():
    """The text of M_LandTracks' Custom node: Battle/LandTrackInk.inl, its words for pictures turned into the shader's, and
    the glue that hands it one point of a mark (Tools/land_field/track_chip_check.py compiles it in the cloud)."""
    return _shader_words("LandTrackInk.inl") + """
// (the glue: one point of a mark; the field's east and north are the world's Y and X)
LandTrackFns Lt;
float LtSharp = exp2(View.MaterialTextureMipBias);
float2 LtAt = float2(LtWhere.y, LtWhere.x), LtStep = float2(LtEye.y, LtEye.x) * (0.01f * LtSharp);
LandTrackLook LtMark = Lt.Look(LtUv, ddx(LtUv) * LtSharp, ddy(LtUv) * LtSharp, LtAt, ddx(LtStep), ddy(LtStep), LtCode, LtGround, TrackHow, Prints, PrintsSampler, Torn, TornSampler);
LtLean = LtMark.Lean;
LtKeep = LtMark.Keep;
return LtMark.Paint;
"""


def _land_wall_text():
    """The text of M_LandWall's Custom node: Battle/LandWallInk.inl and the glue that hands it one point of a building
    (Tools/land_field/wall_chip_check.py compiles it in the cloud)."""
    return _shader_words("LandWallInk.inl") + """
// (the glue: one point of a building; the field's east and north are the world's Y and X)
LandWallFns Lw;
float3 LwStep = float3(LwEye.y, LwEye.x, LwEye.z) * (0.01f * exp2(View.MaterialTextureMipBias));
LandWallLook LwMade = Lw.Look(float3(LwWhere.y, LwWhere.x, LwWhere.z), float3(LwFacing.y, LwFacing.x, LwFacing.z), ddx(LwStep), ddy(LwStep), LwCode, LwOwn, WallHow, Stone, StoneSampler, Daub, DaubSampler);
LwLean = float3(LwMade.Lean.y, LwMade.Lean.x, LwMade.Lean.z);
LwDull = LwMade.Rough;
return LwMade.Paint;
"""


def wall_work(m, colour):
    """WHAT BUILDINGS, GARDEN WALLS AND BRIDGES ARE MADE OF (release 2, the row "wallwork"; Brian, 24 December 2026, of all
    graphics: "Make it look great"): each was one smooth paint. The mesh's alpha says what a point is made of, and
    Battle/LandWallInk.inl lays stones and their joints, flaking limewash, brick, slates, tiles, boards or char on its paint,
    at their true size, out of T_LandStone and T_LandDaub. Gives back (paint, as the mesh keeps it; the facing leaned by the
    relief, in the world; how dull, times "Roughness"). "WallHow": how strong the relief is, how much of the wash is gone,
    how far stone differs from stone, how wet the rain has made it (LandBattle's SoakGround)."""
    O = unreal.CustomMaterialOutputType
    metres = times(m, node(m, unreal.MaterialExpressionWorldPosition, -3600, 100), 0.01, -3400, 100)
    outward = node(m, unreal.MaterialExpressionVertexNormalWS, -3000, 450)
    wires = {"LwWhere": plain_metres(m, metres, -3250, 100, near=True), "LwEye": eye_relative(m, -3000, 250), "LwFacing": outward,
             "LwCode": (colour, "A"), "LwOwn": colour, "WallHow": (vector(m, "WallHow", (1.0, 1.0, 1.0, 0.0), -3000, 600), "RGBA")}
    for k, (pin, picture) in enumerate((("Stone", land_texture("T_LandStone")), ("Daub", land_texture("T_LandDaub")))):
        wires[pin] = node(m, unreal.MaterialExpressionTextureObject, -3000, 800 + 260 * k, texture=picture, sampler_type=sampler_for(picture))
    made = custom(m, -2400, 100, "LandWallPicture", _land_wall_text(), wires, (("LwLean", O.CMOT_FLOAT3), ("LwDull", O.CMOT_FLOAT1)))
    leaned = one_in(m, unreal.MaterialExpressionNormalize, plus(m, outward, (made, "LwLean"), -2150, 450), -2000, 450)
    return made, leaned, (made, "LwDull")


def build_land_surface(rows=False, tracks=False, wet=False):
    """THE GROUND BATTLE'S GROUND (release 2; Brian on the first pictures of Normandy: "the graphics for the terrain
    need a lot of work"). The pastures and bare fields read as felt: one flat colour. This is M_MapSurface's ground
    (the same vertex colours, sRGB made linear, the same light on what faces the sky) with the ground's own grain over
    it, for the battle's ground tiles only; the hedges, trees, grass, houses, tanks and men keep M_MapSurface, and the
    campaign map never sees this material.

    - The grain (T_LandGrain, about 2 m a repeat): a grazed sward seen from above where the vertex colour is green, a
      loam's clods and crumbs where it is brown or gold, read at two sizes and two ways round and mixed, so its
      repeat never lines up. It multiplies the colour: strong close by, fading with distance ("DetailFadeStart" to
      "DetailFadeEnd", in metres, down to "DetailFar"), so the far fields stay calm.
    - The lie of the field (T_LandPatch, about 40 m and, turned, about 97 m): value and warmth broadly (dry, yellow
      and paler, or lush and blue-green), and in a pasture the trodden places where the soil shows.
    - Tussocks (T_LandPatch's alpha): the rank, darker, bluer clumps in a pasture, on grass only (bare earth, a
      cornfield's floor and a lane's dust have none), gathered in the picture itself and again where the turned
      reading is lush, missing where it is dry, so they never lie as an even rash.
    - Which way the ground leans (T_LandBump, from the grain's own heights), flattened with distance.
    All of it only where the surface faces up: a steep bank keeps its paint, unless C++ says "Faces" (the row "bankfaces";
    Brian, 24 December 2026, of all graphics: "Make it look great"): then a bank's side, a lane's wall or a trench's takes
    the same grain and lean, read by the face's own side (along the ground, and up it), with no texture read more. The
    mesh's alpha is not read (the ground is painted at 255, which M_MapSurface takes as "not metal").

    rows (M_LandFields, the row "fieldrows"; Brian, 24 December 2026: "improving the graphics", "like I'm watching a World
    War II movie"): from the general's height the fields were a blur, for the tiles' points lie four metres apart (far off
    seventeen) and T_LandPatch holds nothing finer than a metre. The same ground with a finer picture of the lie (T_LandLie),
    each field's own tone out of a picture with a point every two metres ("FieldPaint"; the mesh then keeps only what a place's
    colour differs from it, and says so in its alpha, which this one does read: 255 the colour itself, 0 open land), and over
    it what lies on the land (snow, sand, the steppe's grass, scrub, a meadow's tussocks: "FieldOver", one of T_LandDrift,
    T_LandSand, T_LandScrub, T_LandTall) and what each field was worked into, turned its own way: drill rows, swaths, furrows,
    plants in rows (T_LandRows), the rank edge of a field, a lane's two wheel tracks. C++ hands in the fields' map and all
    that goes with it (LandBattle's LayFieldRows, from LandField's Ground::MapFields); Battle/LandRowsChip.inl works it out in
    two Custom nodes: what the ground is, before its grain, and the rows, after it.

    tracks (M_LandTracks and, with rows, M_LandFieldTracks; the row "trackprints"; Brian, 24 December 2026, of all graphics:
    "Make it look great"): the marks of tanks and lorries (Battle/LandCrater, Ruts) were smooth brown bands. The same ground,
    but its paint is worked out where a track ran over it: the print of her own links or tyres, soil where they bit, turf and
    clods rolled up beside them, snow packed blue-grey. A mark is a strip wider than her track that carries the ground's paint;
    where nothing was thrown it is cut away, so the ground or an older mark shows. Battle/LandTrackInk.inl works it out in a
    Custom node from the mesh's first texture coordinates and its alpha (which this one does read), with
    Tools/land_look/make_track_textures.py's two pictures; the soil's or the sward's own grain then lies over it as above.

    wet (M_LandFieldsWet and M_LandFieldTracksWet, with rows only; the row "falling"; Brian, 25 December 2026, of the battles:
    "make it realistic and cinimatic feeling"): the same ground while rain falls on it. A third Custom node takes its finished
    colour and facing and lets water stand in its wheel ruts, furrows and gutters and a film of it lie on the rest, both giving
    back the grey sky as the ground's own light (the battle has no mirror of its own). A battle in the dry never sees it, so it
    costs nothing there. "WetHow": how wet the ground is, how hard it rains, nothing, how strong the mirror; "WetLow", its w how
    fast it falls off with height, and "WetHigh": the sky's light at the skyline and overhead (LandBattle's SoakGround)."""
    name = {(False, False): "M_LandSurface", (True, False): "M_LandFields", (False, True): "M_LandTracks", (True, True): "M_LandFieldTracks"}[(rows, tracks)] + ("Wet" if wet else "")
    m = new_material(name)
    # (the same usage as M_MapSurface)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("tangent_space_normal", False)  # the lean is worked out in the world, from the mesh's normal
    grain_picture = land_texture("T_LandGrain")
    bump_picture = land_texture("T_LandBump")
    patch_picture = land_texture("T_LandLie" if rows else "T_LandPatch")
    rows_picture = land_texture("T_LandRows") if rows else None
    sward_picture = land_texture("T_LandSward") if rows else None
    if rows:  # (what lies over the land: C++ picks the one, by its name, so all of each is always there)
        over_picture = [land_texture(name_of, whole=True) for name_of in ("T_LandDrift", "T_LandSand", "T_LandScrub", "T_LandTall")][0]

    def sample(texture, uv, x, y):
        n = node(m, unreal.MaterialExpressionTextureSample, x, y, texture=texture, sampler_type=sampler_for(texture))
        connect(uv, "", n, "UVs")
        return n

    def over(a, b, x, y):
        n = node(m, unreal.MaterialExpressionDivide, x, y)
        _feed(m, n, "A", a)
        _feed(m, n, "B", b)
        return n

    def sat(v, x, y):
        return one_in(m, unreal.MaterialExpressionSaturate, v, x, y)

    def mask(source, channel, x, y):
        return node_from(m, unreal.MaterialExpressionComponentMask, source, x, y,
                         r=channel == "R", g=channel == "G", b=channel == "B", a=False)

    def restored(value, by, x, y):
        """Two readings of a grain mixed are flatter than one: pushed back out from its middle (0.5)."""
        return plus(m, times(m, plus(m, value, -0.5, x, y), by, x + 150, y), 0.5, x + 300, y)

    colour = node(m, unreal.MaterialExpressionVertexColor, -2600, 0)
    # The mesh stores its colours the way a picture file does (sRGB); the renderer wants them linear.
    to_linear = node(m, unreal.MaterialExpressionPower, -2400, 0, const_exponent=2.2)

    # Where a point is on the ground, in metres, both ways round: (north, east) and, turned, (east, north).
    where = node(m, unreal.MaterialExpressionWorldPosition, -3600, 600)
    metres = times(m, node_from(m, unreal.MaterialExpressionComponentMask, where, -3400, 600, r=True, g=True, b=False, a=False), 0.01, -3250, 600)
    # The ground itself (rows): its field's own tone by the metre, and what lies over the land. Stands for the mesh's paint
    # from here on.
    land = plain = None
    if rows:
        O = unreal.CustomMaterialOutputType
        plain = plain_metres(m, metres, -6400, -2000)
        nothing = stand_in(True)
        # (a mark's points say in their alpha what mark they are of; its paint is the ground's own colour, on open land)
        whole = node(m, unreal.MaterialExpressionConstant, -5600, -2100, r=1.0) if tracks else (colour, "A")
        natural = node(m, unreal.MaterialExpressionConstant, -5600, -2000, r=1.0) if tracks else one_in(m, unreal.MaterialExpressionOneMinus, (colour, "A"), -5600, -2000)
        # (LgFine: the same place in finer steps, for what is read by the centimetre: thrown soil's crumbs, a street's setts)
        grounds = {"LrWhere": plain, "LgFine": plain_metres(m, metres, -6400, -2300, near=True), "LgOwn": colour, "LgWhole": whole, "LgNatural": natural,
                   "LrMap": node(m, unreal.MaterialExpressionTextureObjectParameter, -5600, -1900, parameter_name="FieldMap", texture=nothing, sampler_type=sampler_for(nothing)),
                   "LrRows": node(m, unreal.MaterialExpressionTextureObject, -5600, -1650, texture=rows_picture, sampler_type=sampler_for(rows_picture)),
                   "LrSward": node(m, unreal.MaterialExpressionTextureObject, -5600, -1400, texture=sward_picture, sampler_type=sampler_for(sward_picture)),
                   "LgPaint": node(m, unreal.MaterialExpressionTextureObjectParameter, -6000, -1900, parameter_name="FieldPaint", texture=nothing, sampler_type=sampler_for(nothing)),
                   "LgOver": node(m, unreal.MaterialExpressionTextureObjectParameter, -6000, -1650, parameter_name="FieldOver", texture=over_picture, sampler_type=sampler_for(over_picture)),
                   # (its corner's metres east and north, how many of its points go to a metre; how wide and high it is)
                   "LrPlace": vector(m, "FieldPlace", (0.0, 0.0, 0.5, 0.0), -6000, -1400), "LrSize": vector(m, "FieldSize", (0.0, 0.0, 0.0, 0.0), -6000, -1250),
                   # (under a shell's hole, what the ground's own colour is over its field's tone: LandField's ThinPaint)
                   "LgLit": node(m, unreal.MaterialExpressionConstant2Vector, -5600, -1150, r=0.0, g=0.0) if tracks else node(m, unreal.MaterialExpressionTextureCoordinate, -5600, -1150, coordinate_index=0),
                   # (the second ground's colour, and what lies over the land: LandField's FieldMap, Under and How)
                   "LgUnder": (vector(m, "FieldUnder", (0.0, 0.0, 0.0, 0.0), -6000, -1100), "RGBA"), "LgHow": (vector(m, "FieldHow", (0.0, 0.0, 0.0, 0.0), -6000, -950), "RGBA")}
        land = custom(m, -5000, -1900, "LandFieldGround", _land_ground_text(tracks), grounds,
                      (("LgNear", O.CMOT_FLOAT4), ("LgSaid", O.CMOT_FLOAT4), ("LgRead", O.CMOT_FLOAT4), ("LgLean", O.CMOT_FLOAT2), ("LgCover", O.CMOT_FLOAT1), ("LgEven", O.CMOT_FLOAT1)))
    paint = land if rows else colour
    if not tracks:
        connect(paint, "", to_linear, "Base")
    mark = None
    if tracks:
        # (the mark's own paint stands for the mesh's from here on)
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("opacity_mask_clip_value", 0.12)
        O = unreal.CustomMaterialOutputType
        pictures = {k: land_texture(k_name) for k, k_name in (("Prints", "T_LandTracks"), ("Torn", "T_LandTorn"))}
        wires = {"LtWhere": plain_metres(m, metres, -5200, -1000, near=True), "LtEye": eye_relative(m, -5200, -1150), "LtUv": node(m, unreal.MaterialExpressionTextureCoordinate, -4600, -800, coordinate_index=0),
                 "LtCode": (colour, "A"), "LtGround": paint,
                 # (how strong the relief is, how much soil shows, how dark damp earth is)
                 "TrackHow": (vector(m, "TrackHow", (1.0, 1.0, 1.0, 0.0), -4600, -650), "RGBA")}
        for k, (pin, picture) in enumerate(pictures.items()):
            wires[pin] = node(m, unreal.MaterialExpressionTextureObject, -4600, -450 + 260 * k, texture=picture, sampler_type=sampler_for(picture))
        mark = custom(m, -4200, -800, "LandTrackPicture", _land_track_text(), wires, (("LtLean", O.CMOT_FLOAT2), ("LtKeep", O.CMOT_FLOAT1)))
        to_property(mark, "LtKeep", unreal.MaterialProperty.MP_OPACITY_MASK)
        connect(mark, "", to_linear, "Base")
    if tracks or rows:
        # (its red, green and blue, each to be had by its letter as the mesh's own colour's are)
        inks = {each: node_from(m, unreal.MaterialExpressionComponentMask, mark if tracks else land, -3900, -900 + 80 * k, r=each == "R", g=each == "G", b=each == "B", a=False) for k, each in enumerate("RGB")}

    def ink(letter):
        return inks[letter] if tracks or rows else (colour, letter)

    cover = even = still = None
    if rows:
        # (how much of the ground lies hidden under snow, sand or scrub, and how even it is; none of it where a track tore it)
        still = 1.0
        if tracks:
            apart = node(m, unreal.MaterialExpressionDistance, -3700, -1250)
            connect(mark, "", apart, "A")
            connect(land, "", apart, "B")
            still = sat(plus(m, times(m, apart, -8.0, -3550, -1250), 1.0, -3400, -1250), -3250, -1250)
        cover = times(m, (land, "LgCover"), still, -3100, -1350)
        even = times(m, (land, "LgEven"), still, -3100, -1200)

    def bared(value, by, x, y):
        """A number of the ground's grain where what lies over the land hides so much of it."""
        return times(m, value, plus(m, times(m, cover, -by, x - 300, y + 50), 1.0, x - 150, y + 50), x, y) if rows else value

    # A steep face is read by its own side instead ("Faces": 0 none, 1 all of them): how high up it, and how far along it,
    # by the north or the east, whichever it does not look to. face: how much of a face it is; steep: 1 where it is read so.
    # Keep it as the cloud painter's (Tools/land_field/land_surface_picture.h, Lay).
    outward = node(m, unreal.MaterialExpressionVertexNormalWS, -4600, 200)
    face = times(m, sat(times(m, plus(m, times(m, mask(outward, "B", -4400, 200), -1.0, -4250, 200), 0.8, -4100, 200), 8.0, -3950, 200), -3800, 200),
                 scalar(m, "Faces", 0.0, -3800, 300), -3650, 200)
    steep = sat(times(m, plus(m, face, -0.5, -3500, 200), 10000.0, -3350, 200), -3200, 200)
    to_east = sat(times(m, plus(m, one_in(m, unreal.MaterialExpressionAbs, mask(outward, "G", -4400, 300), -4250, 300),
                                times(m, one_in(m, unreal.MaterialExpressionAbs, mask(outward, "R", -4400, 400), -4250, 400), -1.0, -4100, 400), -3950, 350), 10000.0, -3800, 400), -3650, 400)
    along = lerp(m, mask(metres, "G", -3100, 380), mask(metres, "R", -3100, 460), to_east, -2950, 400)
    height = times(m, mask(where, "B", -3400, 500), 0.01, -3250, 500)
    metres = lerp(m, metres, pair(m, height, along, -2950, 480), steep, -2900, 520)
    turned = pair(m, mask(metres, "G", -3100, 700), mask(metres, "R", -3100, 780), -2950, 740)
    uv_a = times(m, metres, scalar(m, "GrainTiling", 0.5, -2950, 560), -2800, 600)
    uv_b = plus(m, times(m, turned, scalar(m, "GrainTilingTurned", 0.365, -2800, 820), -2650, 740),
                node(m, unreal.MaterialExpressionConstant2Vector, -2800, 900, r=0.31, g=0.57), -2500, 740)
    patch_uv_a = times(m, metres, scalar(m, "PatchTiling", 0.025, -2950, 1100), -2800, 1100)
    patch_uv_b = plus(m, times(m, turned, scalar(m, "PatchTilingTurned", 0.0103, -2800, 1250), -2650, 1200),
                      node(m, unreal.MaterialExpressionConstant2Vector, -2800, 1320, r=0.43, g=0.11), -2500, 1200)
    grain_a = sample(grain_picture, uv_a, -2300, 500)
    grain_b = sample(grain_picture, uv_b, -2300, 700)
    bump_a = sample(bump_picture, uv_a, -2300, 1500)
    bump_b = sample(bump_picture, uv_b, -2300, 1700)
    patch_a = sample(patch_picture, patch_uv_a, -2300, 1050)
    patch_b = sample(patch_picture, patch_uv_b, -2300, 1250)

    # (how much the turned reading of the grain counts here, from the lie of the field's warmth: never one reading
    # alone)
    lead = plus(m, times(m, (patch_a, "G"), 0.4, -2100, 900), 0.3, -1950, 900)
    restore = scalar(m, "GrainRestore", 1.3, -1950, 980)
    grain = restored(lerp(m, (grain_a, "RGB"), (grain_b, "RGB"), lead, -1900, 600), restore, -1750, 600)
    grass_lum = mask(grain, "R", -1300, 500)
    soil_lum = mask(grain, "G", -1300, 600)
    grass_hue = mask(grain, "B", -1300, 700)

    # Only where the surface faces up: a bank's side or a lane's wall keeps its paint.
    skyward = mask(node(m, unreal.MaterialExpressionVertexNormalWS, -2600, -600), "B", -2400, -600)
    up = sat(times(m, plus(m, skyward, -0.55, -2250, -600), 4.0, -2100, -600), -1950, -600)
    # (and on a steep face where "Faces" asks for it: read by its own side, above)
    laid = node(m, unreal.MaterialExpressionMax, -1800, -600)
    connect(up, "", laid, "A")
    connect(face, "", laid, "B")
    # How far off it is, in metres: the grain fades from "DetailFadeStart" to "DetailFadeEnd".
    depth = times(m, node(m, unreal.MaterialExpressionPixelDepth, -2600, -400), 0.01, -2450, -400)
    fade_start = scalar(m, "DetailFadeStart", 12.0, -2450, -320)
    fade_span = plus(m, scalar(m, "DetailFadeEnd", 140.0, -2450, -240), times(m, fade_start, -1.0, -2300, -240), -2150, -240)
    fade = sat(over(plus(m, depth, times(m, fade_start, -1.0, -2300, -320), -2150, -400), fade_span, -2000, -400), -1850, -400)
    strength = times(m, times(m, scalar(m, "DetailGrain", 1.0, -1700, -500), lerp(m, 1.0, scalar(m, "DetailFar", 0.9 if rows else 0.35, -1850, -300), fade, -1700, -400), -1550, -450),
                     laid, -1400, -450)
    strength = bared(strength, 0.75, -1250, -450)

    # Grass or soil, from the vertex colour itself: green over red is a sward (a pasture, a meadow, a lane's grass),
    # red over green is ground (bare earth, a lane's dust, the floor of a cornfield, a stubble).
    green = sat(plus(m, times(m, plus(m, ink("G"), times(m, ink("R"), -1.0, -2400, -800), -2250, -800), 12.0, -2100, -800), 0.6, -1950, -800), -1800, -800)
    # The trodden places of a pasture, where the soil shows: only on grass, only facing up.
    wear = times(m, times(m, sat(times(m, (patch_a, "B"), scalar(m, "Wear", 1.0, -2100, -1000), -1950, -1000), -1800, -1000), green, -1650, -950), laid, -1500, -950)
    wear = bared(wear, 1.0, -1400, -1050)
    grassy = times(m, green, one_in(m, unreal.MaterialExpressionOneMinus, wear, -1500, -850), -1350, -850)

    # The broad lie: value and warmth from the two readings of the patch picture.
    patch = times(m, plus(m, (patch_a, "RGB"), (patch_b, "RGB"), -2000, 1150), 0.5, -1850, 1150)
    patch_value = times(m, plus(m, mask(patch, "R", -1700, 1100), -0.5, -1550, 1100), scalar(m, "PatchValue", 1.7 if rows else 0.8, -1550, 1000), -1400, 1100)
    evenly = lerp(m, scalar(m, "PatchCorn", 0.3, -1550, 940), 1.0, green, -1400, 960) if rows else None
    if rows:  # (a cornfield stands more even than a pasture)
        patch_value = times(m, patch_value, evenly, -1300, 1040)
    patch_warm = times(m, plus(m, mask(patch, "G", -1700, 1250), -0.5, -1550, 1250), scalar(m, "PatchWarmth", 1.3 if rows else 1.0, -1550, 1350), -1400, 1250)
    if rows:
        patch_warm = times(m, patch_warm, evenly, -1300, 1250)
    # (snow lies even: its paint near white, its blue high, the broad lie all but gone from it, so the lie's cool
    # patches are not blue-grey blotches over a snowfield (the art director's camouflage, Manchuria in January, 23
    # November); "PatchSnow" how much of it the snow loses)
    snowy = sat(times(m, plus(m, ink("B"), -0.7, -1700, 1480), 8.0, -1550, 1480), -1400, 1480)
    unsnowed = plus(m, times(m, snowy, times(m, scalar(m, "PatchSnow", 0.85, -1550, 1560), -1.0, -1400, 1560), -1250, 1500), 1.0, -1100, 1500)
    patch_on = times(m, times(m, scalar(m, "PatchStrength", 1.0, -1400, 1400), laid, -1250, 1400), unsnowed, -1100, 1420)
    if rows:  # (a worked field stands more even than a meadow, and what lies over the land has its own lie)
        patch_on = bared(times(m, patch_on, plus(m, times(m, even, -0.6, -1250, 1560), 1.0, -1100, 1560), -1000, 1480), 0.8, -900, 1420)
    # Tussocks: the 40 m reading's, and fewer from the turned reading (larger there, a rank patch rather than a clump),
    # thick where the turned reading is lush (its warmth low), none where it is dry; on grass only.
    lush = sat(plus(m, times(m, (patch_b, "G"), -4.0, -1700, 1500), 3.0, -1550, 1500), -1400, 1500)
    clumps = plus(m, (patch_a, "A"), times(m, (patch_b, "A"), scalar(m, "TussockBroad", 0.5, -1700, 1650), -1550, 1600), -1400, 1600)
    tussock = times(m, times(m, sat(times(m, clumps, lush, -1250, 1500), -1150, 1500), grassy, -1050, 1500), patch_on, -950, 1500)
    value_shift = plus(m, times(m, patch_value, patch_on, -1250, 1100),
                       times(m, tussock, scalar(m, "TussockDark", -0.55 if rows else -0.4, -950, 1600), -800, 1550), -1100, 1100)
    warm_shift = plus(m, times(m, patch_warm, patch_on, -1250, 1250),
                      times(m, tussock, scalar(m, "TussockCool", -0.3, -950, 1700), -800, 1650), -950, 1300)
    broad = times(m, plus(m, value_shift, 1.0, -950, 1100),
                  plus(m, times(m, vector(m, "PatchHue", (0.35, 0.1, -0.45, 0.0), -800, 1350), warm_shift, -800, 1250), 1.0, -650, 1250),
                  -650, 1150)

    # The grain: brightness, and its hue (a sward's own; a soil's follows its brightness: a dry clod's top is paler
    # and warmer, a damp parting darker and colder).
    lum = lerp(m, soil_lum, grass_lum, grassy, -1100, 550)
    factor = lerp(m, 1.0, times(m, lum, 2.0, -950, 550), strength, -800, 550)
    hue = lerp(m, times(m, plus(m, soil_lum, -0.5, -1100, 750), scalar(m, "SoilWarmth", 1.6, -1100, 850), -950, 750),
               times(m, plus(m, grass_hue, -0.5, -1100, 650), 2.0, -950, 650), grassy, -800, 700)
    tinted_by = plus(m, times(m, vector(m, "GrainHue", (0.3, 0.1, -0.35, 0.0), -800, 850), times(m, hue, strength, -650, 750), -500, 800), 1.0, -350, 800)

    # The colour: worn to the soil where it is trodden, the field's broad lie, the grain, and (as M_MapSurface) what
    # faces the sky a little paler.
    worn = times(m, wear, scalar(m, "WornMix", 0.6, -2200, -50), -2050, -100)
    base = lerp(m, to_linear, vector(m, "WornColour", (0.17, 0.14, 0.085, 1.0), -2200, -150), worn, -1900, 0)
    base = times(m, times(m, times(m, base, broad, -650, 0), tinted_by, -500, 0), factor, -350, 0)
    if rows:
        # (no rows up a steep face)
        level = times(m, up, one_in(m, unreal.MaterialExpressionOneMinus, face, -2150, 2200), -2000, 2200)
        pins = {"LrWhere": plain, "LrLieA": mask((patch_a, "RGB"), "R", -2000, 2300), "LrLieB": mask((patch_b, "RGB"), "R", -2000, 2380),
                "LrUp": level, "LrNear": (land, "LgNear"), "LrSaid": (land, "LgSaid"), "LrRead": (land, "LgRead"),
                # (how much of the ground lies bare of snow, sand or scrub; and no rows on soil that a shell or a track tore)
                "LrBare": times(m, one_in(m, unreal.MaterialExpressionOneMinus, cover, -2300, 2480), still if tracks else sat(times(m, natural, 4.0, -2450, 2560), -2300, 2560), -2000, 2480),
                # (how strong the rows are, the rank edge of a field, a lane's tracks; how green a lane's verge grows)
                "LrHow": vector(m, "FieldRows", (0.9, 0.6, 1.0, 0.0), -2000, 2580), "LrGreen": scalar(m, "LaneGreen", 1.0, -2000, 2730),
                # (how far off it is, metres, and where the sward is trodden bare: the rank grass past the standing clumps; and
                # how light the ground's own grain is there, which breaks the rows into lumps at a man's feet)
                "LrDeep": depth, "LrWorn": wear, "LrFine": lum,
                # (how much of it is the field's own ground: a beet field's soil tint is not for the soil a shell threw)
                "LrEven": even}
        base = times(m, base, custom(m, -1500, 2500, "LandFieldRows", _land_rows_text(), pins, ()), -250, 0)
    lit_top = plus(m, times(m, sat(skyward, -500, -200), scalar(m, "TopLight", 0.26, -500, -120), -350, -200), 1.0, -200, -200)
    # The wind's gusts running over the grass and the corn as a sheen (wind_sheen; nothing unless C++ says "Sheen"):
    # where the paint is a plant's, green or ripe gold (its green well over its blue, against its green), never bare
    # earth, sand, snow or a lane's dust; only where it faces up.
    plant = sat(plus(m, times(m, over(plus(m, ink("G"), times(m, ink("B"), -1.0, -2400, -2100), -2250, -2100),
                                      plus(m, ink("G"), 0.02, -2250, -2000), -2100, -2050), 5.0, -1950, -2050), -1.5, -1800, -2050), -1650, -2050)
    # (ripe grain's gold, its red well over its green; a green sward's red is under its green)
    ripe = sat(times(m, plus(m, over(ink("R"), plus(m, ink("G"), 0.01, -2400, -2300), -2250, -2300), -0.9, -2100, -2300), 3.3, -1950, -2300), -1800, -2300)
    sheen = windy(name, lambda: wind_sheen(m, -3600, -2600, ripe=ripe))
    lit = times(m, base, lit_top, -200, 0)
    lit = windy(name + "'s tone under a cloud", lambda: cloud_tone(m, lit, -3600, -4200)) or lit
    if sheen is not None:
        lit = times(m, lit, lerp(m, 1.0, sheen, times(m, plant, up, -1500, -2050), -1350, -2100), -100, -100)
    if not wet:
        to_property(lit, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Which way it leans: the sward's lean or the soil's (red and green, or blue and alpha, of the bump picture), each
    # read as the grain is, the turned reading's lean turned back. Added to the mesh's own normal; flattened with
    # distance.
    lean_a = lerp(m, leaning(m, bump_a, "B", "A", -2000, 1500), leaning(m, bump_a, "R", "G", -2000, 1600), grassy, -1400, 1550)
    lean_b = lerp(m, leaning(m, bump_b, "A", "B", -2000, 1750), leaning(m, bump_b, "G", "R", -2000, 1850), grassy, -1400, 1800)
    lean = times(m, lerp(m, lean_a, lean_b, lead, -1250, 1650), restore, -1100, 1650)
    lean = times(m, times(m, lean, scalar(m, "DetailBump", 0.8, -1100, 1750), -950, 1650),
                 times(m, lerp(m, 1.0, scalar(m, "DetailBumpFar", 0.15, -1100, 1900), fade, -950, 1850), laid, -800, 1850), -650, 1700)
    lean = bared(lean, 0.75, -580, 1700)
    flat_lean = pair(m, lean, node(m, unreal.MaterialExpressionConstant, -650, 1850, r=0.0), -500, 1750)
    # (a steep face's lean lies in its own plane: its first part up it, its second along it, to the north or to the east)
    lean_along = mask(lean, "G", -650, 1950)
    face_lean = pair(m, pair(m, times(m, lean_along, to_east, -500, 1950),
                             times(m, lean_along, one_in(m, unreal.MaterialExpressionOneMinus, to_east, -650, 2050), -500, 2050), -350, 1950),
                     mask(lean, "R", -500, 2150), -200, 2000)
    flat_lean = lerp(m, flat_lean, face_lean, steep, -100, 1800)
    def of_field(leans, x, y):
        """A lean given as the field's east and north, as the world has it: north, east, and none of it up."""
        both = pair(m, node_from(m, unreal.MaterialExpressionComponentMask, leans, x, y, r=False, g=True, b=False, a=False),
                    node_from(m, unreal.MaterialExpressionComponentMask, leans, x, y + 80, r=True, g=False, b=False, a=False), x + 150, y)
        return pair(m, both, node(m, unreal.MaterialExpressionConstant, x + 150, y + 100, r=0.0), x + 300, y)

    if rows:  # (the shapes of what lies over the land: a drift's crest, a bush)
        flat_lean = plus(m, flat_lean, times(m, times(m, of_field((land, "LgLean"), -900, 2350), laid, -450, 2350), still, -300, 2350), 0, 1850)
    if tracks:  # (the print's own lean)
        flat_lean = plus(m, flat_lean, of_field((mark, "LtLean"), -300, 2150), 100, 1900)
    normal = one_in(m, unreal.MaterialExpressionNormalize, plus(m, node(m, unreal.MaterialExpressionVertexNormalWS, -500, 1600), flat_lean, -350, 1700), -200, 1700)
    if wet:
        # (soil that a shell or a track tore lies as it fell: no rows, no ruts of a lane's own)
        torn = still if tracks else one_in(m, unreal.MaterialExpressionOneMinus, times(m, sat(times(m, mask(grounds["LgLit"], "R", -450, 2500), 100.0, -300, 2500), -150, 2500), (colour, "A"), 0, 2500), 150, 2500)
        waters = {"WePaint": lit, "WeFacing": normal, "WeUp": skyward, "WeEye": node(m, unreal.MaterialExpressionCameraVectorWS, 0, 2700), "WeTime": node(m, unreal.MaterialExpressionTime, 0, 2800),
                  "LrNear": (land, "LgNear"), "LrSaid": (land, "LgSaid"), "LrRead": (land, "LgRead"), "LgCover": cover, "WeNatural": torn, "LrGreen": green, "LrWorn": wear, "LrFine": lum,
                  "LrLieA": mask((patch_a, "RGB"), "R", 0, 2900), "LgFine": grounds["LgFine"], "WetHow": (vector(m, "WetHow", (0.8, 0.5, 0.0, 1.0), 0, 3000), "RGBA"),
                  "WetLow": (vector(m, "WetLow", (0.34, 0.36, 0.37, 5.0), 0, 3160), "RGBA"), "WetHigh": (vector(m, "WetHigh", (0.29, 0.31, 0.34, 1.0), 0, 3320), "RGBA")}
        water = custom(m, 600, 0, "LandFieldWater", _land_wet_text(), waters, (("WeShine", O.CMOT_FLOAT3), ("WeNormal", O.CMOT_FLOAT3), ("WeDull", O.CMOT_FLOAT1)))
        to_property(water, "", unreal.MaterialProperty.MP_BASE_COLOR)
        to_property(water, "WeShine", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        to_property(water, "WeNormal", unreal.MaterialProperty.MP_NORMAL)
        to_property(water, "WeDull", unreal.MaterialProperty.MP_ROUGHNESS)
        # (standing water has its mirror already: it takes no gleam of the lamps, nor of the table's room, besides)
        to_property(times(m, sat(plus(m, times(m, (water, "WeDull"), 1.6, 800, 300), -0.55, 950, 300), 1100, 300), scalar(m, "Specular", 0.15, 950, 400), 1250, 300), "", unreal.MaterialProperty.MP_SPECULAR)
        finish(m)
        return
    to_property(normal, "", unreal.MaterialProperty.MP_NORMAL)

    to_property(scalar(m, "Roughness", 0.95, -200, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(scalar(m, "Specular", 0.15, -200, 300), "", unreal.MaterialProperty.MP_SPECULAR)
    finish(m)


def not_edge_on(m, cut, x, y):
    """A card's cut-out (cut) let go as the card turns edge on to the eye: times 0 where its face is under 0.14 off the
    way to the eye (a cosine), whole from 0.39. Its shadow is cast by the cut-out alone. The painter's picture does the
    same (land_field_picture.cpp, Fill)."""
    where = node(m, unreal.MaterialExpressionWorldPosition, x, y)
    where.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    face = node(m, unreal.MaterialExpressionCrossProduct, x + 300, y)
    connect(one_in(m, unreal.MaterialExpressionDDX, where, x + 150, y), "", face, "A")
    connect(one_in(m, unreal.MaterialExpressionDDY, where, x + 150, y + 100), "", face, "B")
    # (the cross of two slopes is short, a pixel's ground across: made longer before it is made one, or it is nothing)
    face = one_in(m, unreal.MaterialExpressionNormalize, times(m, face, 1000.0, x + 400, y), x + 500, y)
    toward = node(m, unreal.MaterialExpressionDotProduct, x + 650, y)
    connect(face, "", toward, "A")
    connect(node(m, unreal.MaterialExpressionCameraVectorWS, x + 500, y + 150), "", toward, "B")
    seen = times(m, plus(m, one_in(m, unreal.MaterialExpressionAbs, toward, x + 800, y), -0.14, x + 900, y), 4.0, x + 1000, y)
    kept = times(m, cut, one_in(m, unreal.MaterialExpressionSaturate, seen, x + 1100, y), x + 1200, y)
    cast = node(m, unreal.MaterialExpressionShadowReplace, x + 1350, y)
    connect(kept, "", cast, "Default")
    connect(cut, "", cast, "Shadow")
    return cast


# The bare twigs of the boughs' picture (T_LandBoughs: its fifth row, and in its eighth the three in snow), told from the
# leaves by where a pixel lies in it. At is the place in the picture, Cut the picture's alpha as the eye has it, Deep how
# far off the pixel is (cm). Gives back the cut-out, and Shut: how much of the light from behind does not come through, 0
# on a leaf, 1 on a twig, 0.8 on a fir's bough under its snow (the first two of the sixth row).
#
# A leaf is cut out where the alpha is half or more. A twig is a hair: read from 200 m its picture is a blur, the middle
# of the bough a little over half and its rim a little under, and cut there a bough of twigs is a flat sheet with a torn
# edge (the MacBook Air at Orel, 24 December 2026: "a heap of paper scraps"). So a twig's alpha is taken for what it is,
# the share of the pixel that its twigs cover: the pixel is drawn that share of the frames, by a pattern that moves from
# frame to frame, and the frames laid over each other (the temporal anti-aliasing) show twigs with the sky and the snow
# between them; a little less than the share, or a crown, three boughs deep, closes again. The pattern turns with the
# distance, so that one bough behind another does not let the same pixels go. Close by a twig is as wide as a pixel and
# is cut out as a leaf is: drawn by shares there, with the lens flying past, it came apart into a lattice of dots (Orel
# again, noon). TwigFar: 0 where a pixel holds two of the picture's or fewer (some 6 m off), 1 where it holds eleven (35 m).
TWIG_CUT_HLSL = """float TwigRow = floor(At.y * 8.0f);
bool bTwig = TwigRow == 4.0f || (TwigRow == 7.0f && At.x < 0.75f);
Shut = bTwig ? 1.0f : (TwigRow == 5.0f && At.x < 0.5f) ? 0.8f : 0.0f;
float2 TwigAt = Parameters.SvPosition.xy + float(View.StateFrameIndex % 64u) * float2(32.665f, 11.815f);
float TwigLot = frac(52.9829189f * frac(dot(TwigAt, float2(0.06711056f, 0.00583715f))) + Deep * 0.0061803f);
float2 TwigX = ddx(At) * float2(2048.0f, 4096.0f);
float2 TwigY = ddy(At) * float2(2048.0f, 4096.0f);
float TwigFar = saturate((0.5f * log2(max(max(dot(TwigX, TwigX), dot(TwigY, TwigY)), 1e-6f)) - 1.0f) * 0.4f);
return bTwig ? lerp(Cut, pow(saturate(Cut), 1.5f) + 0.5f - (0.03f + 0.94f * TwigLot), TwigFar) : Cut;"""


def twigs_cut(m, cut, x, y):
    """The boughs' cut-out with its bare twigs drawn by their share of each pixel (TWIG_CUT_HLSL): the cut-out, and the
    (node, output) of what lets no light through. Its shadow is cast by the cut-out as it was. The painter's picture does
    the same (land_field_picture.cpp, Fill)."""
    O = unreal.CustomMaterialOutputType
    share = custom(m, x, y, "TwigCut", TWIG_CUT_HLSL,
                   {"At": node(m, unreal.MaterialExpressionTextureCoordinate, x - 200, y, coordinate_index=0),
                    "Cut": cut,
                    "Deep": node(m, unreal.MaterialExpressionPixelDepth, x - 200, y + 200)},
                   [("Shut", O.CMOT_FLOAT1)], kind=O.CMOT_FLOAT1)
    cast = node(m, unreal.MaterialExpressionShadowReplace, x + 300, y)
    connect(share, "", cast, "Default")
    connect(cut, "", cast, "Shadow")
    return cast, (share, "Shut")


# Which way each leaf of a bough looks (the trial "filmtrees", M_LandBoughsFilm). Crown is the card's own normal, bent
# round to its crown's; Lean the lean picture's three numbers (T_LandBoughsLean: how far the leaf there leans to the card's
# right and to its tip, 0.5 none), Where the pixel's place from the eye, At its place in the picture, Side 1 on the card's
# face and -1 on its back. The card's right and its foot are worked out from the slopes of the two places over the pixel,
# so the mesh needs no tangents. Not turned round on a card's back but for the leaf's own lean: the normal is the crown's,
# and a crown is lit from outside whichever face of a card one sees (the engine turns a normal given on the card's own
# axes, and such cards were black against the sky). Lift: how far what looks down is lit from the sky all the same.
LEAF_LEAN_HLSL = """float3 LlX = ddx(Where);
float3 LlY = ddy(Where);
float2 LlU = ddx(At);
float2 LlV = ddy(At);
float LlWay = LlU.x * LlV.y - LlV.x * LlU.y < 0.0f ? -1.0f : 1.0f;
float3 LlRight = (LlX * LlV.y - LlY * LlU.y) * LlWay;
float3 LlFoot = (LlY * LlU.x - LlX * LlV.x) * LlWay;
LlRight *= rsqrt(max(dot(LlRight, LlRight), 1e-20f));
LlFoot *= rsqrt(max(dot(LlFoot, LlFoot), 1e-20f));
float2 LlLean = (Lean.xy * 2.0f - 1.0f) * By * Side;
float3 LlOwn = normalize(normalize(Crown) + LlRight * LlLean.x - LlFoot * LlLean.y);
LlOwn.z += Lift * (1.0f - LlOwn.z);
return normalize(LlOwn);"""

# Each tree its own shade of its kind's green, by where it stands (Stands: metres in the world's X and Y, whole for one
# tree): a little lighter or darker, a little yellower or bluer than the next. The painter's picture does the same
# (land_field_picture.cpp, TreeTint, whose x is the world's Y).
TREE_TINT_HLSL = """float TtLight = frac(Stands.y * 0.7548777f + Stands.x * 0.5698403f) - 0.5f;
float TtWarm = frac(Stands.y * 0.3819660f + Stands.x * 0.8191725f) - 0.5f;
return 1.0f + (0.36f * TtLight + float3(0.2f, 0.02f, -0.16f) * TtWarm) * Most;"""


def leaf_lean(m, x, y):
    """The world's normal of each leaf on a bough's card (LEAF_LEAN_HLSL)."""
    lean = land_texture("T_LandBoughsLean", whole=True)
    read = node(m, unreal.MaterialExpressionTextureSample, x, y, texture=lean, sampler_type=sampler_for(lean))
    where = node(m, unreal.MaterialExpressionWorldPosition, x, y + 250)
    where.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    return custom(m, x + 300, y, "LeafLean", LEAF_LEAN_HLSL,
                  {"Crown": node(m, unreal.MaterialExpressionVertexNormalWS, x, y + 350),
                   "Lean": (read, "RGB"),
                   "Where": where,
                   "At": node(m, unreal.MaterialExpressionTextureCoordinate, x, y + 450, coordinate_index=0),
                   "Side": node(m, unreal.MaterialExpressionTwoSidedSign, x, y + 550),
                   "By": scalar(m, "LeafLean", 1.0, x, y + 650),
                   "Lift": scalar(m, "SkyLift", 0.2, x, y + 750)}, ())


def tree_tint(m, x, y):
    """What a tree's leaves are multiplied by (TREE_TINT_HLSL): worked out where the points are placed, from the copy's own
    foot, and handed on to the pixels."""
    foot = node(m, unreal.MaterialExpressionTransformPosition, x + 150, y,
                transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL,
                transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    connect(node(m, unreal.MaterialExpressionConstant3Vector, x, y, constant=unreal.LinearColor(0.0, 0.0, 0.0, 0.0)), "", foot, "")
    metres = times(m, node_from(m, unreal.MaterialExpressionComponentMask, foot, x + 300, y, r=True, g=True, b=False, a=False), 0.01, x + 450, y)
    # (as plain numbers: the world's own hold more places than a Custom node takes; right for 32 km round)
    plain = times(m, plus(m, one_in(m, unreal.MaterialExpressionFrac, plus(m, times(m, metres, 1.0 / 65536.0, x + 600, y), 0.5, x + 700, y), x + 800, y), -0.5, x + 900, y), 65536.0, x + 1000, y)
    tint = custom(m, x + 1150, y, "TreeTint", TREE_TINT_HLSL, {"Stands": plain, "Most": scalar(m, "OwnShade", 1.0, x + 1000, y + 150)}, ())
    return one_in(m, unreal.MaterialExpressionVertexInterpolator, tint, x + 1450, y)


# The bark round a tree's wood (M_LandBark). Which of T_LandBark's eight it is, is in the point's alpha: 255 none, and 20
# less for each (LandTree::Rind's order). At: how often the bark has been laid round the wood and up it. The picture holds
# its barks four across and two high, 512 pixels each, a bark's own 448 and its wrapped edge of 32 round them, so that it
# runs on where it is laid again, down to a picture 32 times smaller (the slopes are held to that: past it the paint is
# told by the last). Gives back the paint's share, and BarkNormal.
BARK_HLSL = """float3 BkUp = normalize(Trunk);
BarkNormal = BkUp;
float BkKind = floor((1.0f - Which) * 12.75f + 0.5f);
float2 BkX = ddx(At);
float2 BkY = ddy(At);
float BkMost = 448.0f * sqrt(max(max(dot(BkX, BkX), dot(BkY, BkY)), 1e-12f)) * exp2(View.MaterialTextureMipBias);
float BkHeld = min(1.0f, 22.0f / BkMost) * exp2(View.MaterialTextureMipBias);
float BkOne = clamp(BkKind, 1.0f, 8.0f) - 1.0f;
float2 BkCell = float2(fmod(BkOne, 4.0f), floor(BkOne * 0.25f));
float2 BkPart = float2(448.0f / 2048.0f, 448.0f / 1024.0f);
float2 BkPlace = (BkCell * 512.0f + 32.0f) / float2(2048.0f, 1024.0f) + frac(At) * BkPart;
float3 BkRead = Barks.SampleGrad(BarksSampler, BkPlace, BkX * BkPart * BkHeld, BkY * BkPart * BkHeld).xyz;
if (BkKind < 0.5f) return float3(1.0f, 1.0f, 1.0f);
float3 BkWx = ddx(Where);
float3 BkWy = ddy(Where);
float BkWay = BkX.x * BkY.y - BkY.x * BkX.y < 0.0f ? -1.0f : 1.0f;
float3 BkRound = (BkWx * BkY.y - BkWy * BkX.y) * BkWay;
float3 BkAlong = (BkWy * BkX.x - BkWx * BkY.x) * BkWay;
BkRound *= rsqrt(max(dot(BkRound, BkRound), 1e-20f));
BkAlong *= rsqrt(max(dot(BkAlong, BkAlong), 1e-20f));
float2 BkLean = (BkRead.xy * 2.0f - 1.0f) * By;
BarkNormal = normalize(BkUp + BkRound * BkLean.x + BkAlong * BkLean.y);
return BkRead.zzz * 2.0f;"""


def build_land_bark():
    """THE BARK OF THE GROUND BATTLE'S TREES (release 2, the trial "filmtrees"; Brian, 24 December 2026, on all graphics:
    "Make it look great", "Make this the new go forward standard"). The trees grown leaf by leaf (LandTree) stood on wood
    that was smooth paint. Near the eye their trunks and limbs now wear one of eight barks (T_LandBark,
    Tools/land_look/make_bark_textures.py: furrowed, netted, smooth, birch, plated, scaled, ringed, and the tangle of dead
    twigs inside a hedge or a spruce), its ridges lit by the way they lean (BARK_HLSL). The mesh gives how far round and up
    a point lies (its texture coordinate), which bark in its colour's alpha, and its paint in its colour (sRGB, made
    linear); wood with no bark, all of it from some way off, is that paint alone. It bends in the wind as M_LandBlades does.
    Instanced. Without it the game keeps the trees as they are without the trial, said once."""
    O = unreal.CustomMaterialOutputType
    m = new_material("M_LandBark")
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("tangent_space_normal", False)  # (the ridges' lean is worked out in the world)
    barks = land_texture("T_LandBark", whole=True)
    colour = node(m, unreal.MaterialExpressionVertexColor, -1500, 0)
    to_linear = node(m, unreal.MaterialExpressionPower, -1200, 0, const_exponent=2.2)
    connect(colour, "", to_linear, "Base")
    where = node(m, unreal.MaterialExpressionWorldPosition, -1500, 500)
    where.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    skin = custom(m, -1000, 300, "LandBark", BARK_HLSL,
                  {"Trunk": node(m, unreal.MaterialExpressionVertexNormalWS, -1500, 300),
                   "Which": (colour, "A"),
                   "At": node(m, unreal.MaterialExpressionTextureCoordinate, -1500, 400, coordinate_index=0),
                   "Where": where,
                   "Barks": node(m, unreal.MaterialExpressionTextureObject, -1500, 600, texture=barks, sampler_type=sampler_for(barks)),
                   "By": scalar(m, "BarkRelief", 1.4, -1500, 850)},
                  [("BarkNormal", O.CMOT_FLOAT3)])
    to_property(times(m, to_linear, skin, -600, 100), "", unreal.MaterialProperty.MP_BASE_COLOR)
    to_property(skin, "BarkNormal", unreal.MaterialProperty.MP_NORMAL)
    to_property(scalar(m, "Roughness", 0.9, -600, 500), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(scalar(m, "Specular", 0.2, -600, 600), "", unreal.MaterialProperty.MP_SPECULAR)
    sway = windy("M_LandBark", lambda: wind_sway(m, -2400, 1200))
    if sway is not None:
        to_property(sway, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    finish(m)


def build_land_leaves(name="M_LandLeaves", picture="T_LandLeaves", edges=False, film=False):
    """THE HEDGES' AND THE TREES' LEAVES (release 2; Brian, 22 November: "i want the grass and bushes and plants to
    look more realistic"). The ground battle's shrubs and trees carry their leaves on flat cards (LandField's LeafCard),
    each a spray of the leaves' picture (T_LandLeaves, Tools/land_look/make_leaf_textures.py): its twigs and leaves cut
    out by the picture's alpha, the gaps between them open to the sky and the light, both faces drawn. The card's
    vertex colour is its paint (sRGB, made linear, as M_MapSurface's), the picture's colour a number about it (0.5 as
    painted: each leaf a little lighter or darker, a pale midrib, the twigs dark). Lit as foliage: what the sun shines
    through from behind glows a little, yellow-green ("Through", "ThroughStrength"). Instanced, as the shrubs and trees
    are. Without it (build_content.py not run since it came) the game draws the old solid sprigs instead, said once.
    name, picture (M_LandBoughs, T_LandBoughs; Brian, 22 December: "the trees look blocky"): the same for the trees grown
    leaf by leaf (LandTree, the trial "leaftrees"), whose cards carry whole branch ends and boughs at every distance
    (Tools/land_look/make_bough_textures.py). edges: such a big card seen nearly edge on is a sliver of smeared leaves,
    so it is thinned away as it turns: whole from 23 degrees off its edge, gone under 15. By the card's own face, from
    the slope of the ground it covers in the picture, as its normals are bent round to the crown's. Its shadow keeps it.
    Its bare twigs are drawn by their share of each pixel (twigs_cut), and let no sun through, nor does snow on a fir but
    for a little: lit as a leaf is, a twig between the eye and a low sun is white, and the snow is mint green.
    film (M_LandBoughsFilm, T_LandBoughsFilm; the trial "filmtrees"): each leaf lit by the way it leans and not the card as
    one sheet (leaf_lean), and each tree its own shade of its kind's green (tree_tint)."""
    m = new_material(name)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    leaves_picture = land_texture(picture, cut_out=True, whole=edges)
    colour = node(m, unreal.MaterialExpressionVertexColor, -900, 0)
    to_linear = node(m, unreal.MaterialExpressionPower, -700, 0, const_exponent=2.2)
    connect(colour, "", to_linear, "Base")
    leaves = node(m, unreal.MaterialExpressionTextureSample, -900, 300, texture=leaves_picture, sampler_type=sampler_for(leaves_picture))
    # (the picture's numbers: 0.5 as painted)
    painted = times(m, times(m, to_linear, (leaves, "RGB"), -500, 100), scalar(m, "LeafValue", 2.0, -500, 220), -350, 100)
    if film:
        painted = times(m, painted, tree_tint(m, -2200, -500), -250, 50)
        m.set_editor_property("tangent_space_normal", False)
        to_property(leaf_lean(m, -1500, 1700), "", unreal.MaterialProperty.MP_NORMAL)
    to_property(painted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    through = times(m, times(m, painted, vector(m, "Through", (0.9, 1.0, 0.45, 1.0), -350, 300), -200, 250),
                    scalar(m, "ThroughStrength", 0.6, -350, 400), -50, 300)
    cut = node_from(m, unreal.MaterialExpressionComponentMask, (leaves, "A"), -500, 500, r=True, g=False, b=False, a=False)
    if edges:
        cut = windy(name + "'s cards seen edge on", lambda: not_edge_on(m, cut, -1500, 700)) or cut
        twigs = windy(name + "'s bare twigs", lambda: twigs_cut(m, cut, -500, 900))
        if twigs is not None:
            cut, shut = twigs
            through = times(m, through, one_in(m, unreal.MaterialExpressionOneMinus, shut, 100, 400), 200, 300)
    to_property(through, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    to_property(cut, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    to_property(scalar(m, "Roughness", 0.75, -200, 600), "", unreal.MaterialProperty.MP_ROUGHNESS)
    # (a bough hardly shines: a card of a crown mirrors the open sky as if no leaf stood before it, and at 0.3 that grey was
    # more than its green in the shade: pale blue plates cut like maple leaves, Normandy on the MacBook Air, 24 December 2026)
    to_property(scalar(m, "Specular", 0.08 if edges else 0.3, -200, 700), "", unreal.MaterialProperty.MP_SPECULAR)
    # (the wind: the tree or the shrub bends as its wood does, M_LandBlades with the same numbers, and each card
    # flutters besides; nothing unless C++ says. Brian, 23 November: grass, trees and sky "more visually realistic")
    sway = windy(name, lambda: wind_sway(m, -1800, 1000, leaves=True))
    if sway is not None:
        to_property(sway, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    finish(m)


def build_land_stalks():
    """THE CORN NEAR THE LENS, STALK BY STALK (release 2; the art director on cut 4, fix 4: "the near wheat reads as
    paper"). Within 3.5 m of a low lens the corn's bundles are taken away and each clump drawn as its own stalks
    (LandField's Stalks: thin stems, drooping leaves, an ear of crossed strips, the poppies' cups), painted by vertex
    colour (sRGB, made linear, as M_LandLeaves) times "Value", lit as foliage (what the sun shines through glows a
    little, "Through", "ThroughStrength"). Both faces are in the mesh, so it is drawn one-sided. It is faded in and out
    by dither (smoothed by the temporal anti-aliasing): in from "NearFrom" over "NearSpan" metres of depth, so no stalk
    stands across the lens itself, and out from "FarTo" less "FarSpan" to "FarTo" metres along the ground, where the
    bundles take over (the C++ sets all four, LandBattle::LoadInks). Its shadow ignores the fades. Instanced, as the
    clutter is. Without it the corn keeps its bundles to the lens, said once."""
    m = new_material("M_LandStalks")
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", False)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    colour = node(m, unreal.MaterialExpressionVertexColor, -900, 0)
    to_linear = node(m, unreal.MaterialExpressionPower, -700, 0, const_exponent=2.2)
    connect(colour, "", to_linear, "Base")
    painted = times(m, to_linear, scalar(m, "Value", 1.0, -700, 150), -500, 50)
    # (the wind, as the corn's bundles beyond: M_LandBlades' numbers; nothing unless C++ says)
    sheen = windy("M_LandStalks", lambda: wind_sheen(m, -2400, 1400))
    sway = windy("M_LandStalks", lambda: wind_sway(m, -2400, 1800)) if sheen is not None else None
    if sheen is not None and sway is not None:
        painted = times(m, painted, sheen, -450, 0)
        to_property(sway, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    to_property(painted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    through = times(m, times(m, painted, vector(m, "Through", (0.9, 1.0, 0.45, 1.0), -500, 250), -350, 200),
                    scalar(m, "ThroughStrength", 0.5, -500, 350), -200, 250)
    to_property(through, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)

    def over(a, b, x, y):
        n = node(m, unreal.MaterialExpressionDivide, x, y)
        _feed(m, n, "A", a)
        _feed(m, n, "B", b)
        return n

    def sat(v, x, y):
        return one_in(m, unreal.MaterialExpressionSaturate, v, x, y)

    # In by the depth from the lens (metres), out by the distance along the ground from it.
    depth = times(m, node(m, unreal.MaterialExpressionPixelDepth, -1600, 500), 0.01, -1450, 500)
    near_in = sat(over(plus(m, depth, times(m, scalar(m, "NearFrom", 0.6, -1450, 580), -1.0, -1300, 580), -1150, 500),
                       scalar(m, "NearSpan", 0.3, -1150, 600), -1000, 500), -850, 500)
    here = node_from(m, unreal.MaterialExpressionComponentMask, node(m, unreal.MaterialExpressionWorldPosition, -1750, 750), -1600, 750,
                     r=True, g=True, b=False, a=False)
    eye = node_from(m, unreal.MaterialExpressionComponentMask, node(m, unreal.MaterialExpressionCameraPositionWS, -1750, 850), -1600, 850,
                    r=True, g=True, b=False, a=False)
    apart = node(m, unreal.MaterialExpressionDistance, -1450, 800)
    connect(here, "", apart, "A")
    connect(eye, "", apart, "B")
    along = times(m, apart, 0.01, -1300, 800)
    far_out = sat(over(plus(m, scalar(m, "FarTo", 5.0, -1300, 900), times(m, along, -1.0, -1150, 800), -1000, 850),
                       scalar(m, "FarSpan", 1.5, -1000, 950), -850, 850), -700, 850)
    shown = node(m, unreal.MaterialExpressionMin, -550, 650)
    connect(near_in, "", shown, "A")
    connect(far_out, "", shown, "B")
    # (the engine's DitherTemporalAA is a material function, not a node: called, its "Alpha Threshold" the share shown)
    dither = node(m, unreal.MaterialExpressionMaterialFunctionCall, -400, 650)
    dither.set_material_function(unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA"))
    connect(shown, "", dither, "Alpha Threshold")
    # (the shadow ignores the fades: the stalks' shadows fall whole, and none flickers with the dither; the node shown
    # as ShadowPassSwitch is MaterialExpressionShadowReplace)
    cast = node(m, unreal.MaterialExpressionShadowReplace, -250, 650)
    connect(dither, "", cast, "Default")
    connect(scalar(m, "ShadowMask", 1.0, -400, 780), "", cast, "Shadow")
    to_property(cast, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    to_property(scalar(m, "Roughness", 0.8, -200, 400), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(scalar(m, "Specular", 0.3, -200, 500), "", unreal.MaterialProperty.MP_SPECULAR)
    finish(m)


def build_land_grass():
    """THE GRASS AND THE CORN AS SLABS OF THE FIELD (release 2, the trial "thickgrass"; Brian, 24 December 2026:
    "improving the graphics", "like I'm watching a World War II movie"). A clump of the meadow or a bundle of ripe wheat
    is a few standing cards a metre across (Battle/LandGrass.cpp), each a cell of T_LandGrass
    (Tools/land_look/make_grass_textures.py): a hundred blades, or forty stalks with nodding ears, cut out by the
    picture's alpha. The card's vertex colour is its paint (sRGB, made linear, as M_LandLeaves'), the picture's colour a
    number about it (0.5 as painted). Both faces are in the mesh, each with its normals to the sky, so it is drawn
    one-sided: a two-sided material turns the normal round on a card's back, and half the meadow would go dark. Lit as
    foliage (what the sun shines through glows a little, "Through", "ThroughStrength").
    It is faded in by dither from "NearFrom" over "NearSpan" metres of depth, so that no card stands across the lens. And
    it melts into the field with distance, so that the ripe corn does not end in a wall where the last squares round the
    eye are laid: past "MeltFrom" metres each clump sinks into the ground over "MeltOver" metres, sooner or later within
    "MeltSpread" by its own number (LandGrass::Stands, whose numbers LandBattle::LoadInks hands over). The wind bends it as
    M_LandBlades. Instanced. Without it the game keeps the clumps before it, said once."""
    m = new_material("M_LandGrass")
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", False)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    picture = land_texture("T_LandGrass", cut_out=True)
    colour = node(m, unreal.MaterialExpressionVertexColor, -900, 0)
    to_linear = node(m, unreal.MaterialExpressionPower, -700, 0, const_exponent=2.2)
    connect(colour, "", to_linear, "Base")
    blades = node(m, unreal.MaterialExpressionTextureSample, -900, 300, texture=picture, sampler_type=sampler_for(picture))
    # (the picture's numbers: 0.5 as painted)
    painted = times(m, times(m, to_linear, (blades, "RGB"), -500, 100), scalar(m, "BladeValue", 2.0, -500, 220), -350, 100)

    def over(a, b, x, y):
        n = node(m, unreal.MaterialExpressionDivide, x, y)
        _feed(m, n, "A", a)
        _feed(m, n, "B", b)
        return n

    def sat(v, x, y):
        return one_in(m, unreal.MaterialExpressionSaturate, v, x, y)

    # How far it has sunk, 0 to 1: by the vertex's distance from the eye along the ground, and the instance's own number.
    where = node(m, unreal.MaterialExpressionWorldPosition, -2700, 2600)
    where.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    here = node_from(m, unreal.MaterialExpressionComponentMask, where, -2500, 2600, r=True, g=True, b=False, a=False)
    eye = node_from(m, unreal.MaterialExpressionComponentMask, node(m, unreal.MaterialExpressionCameraPositionWS, -2700, 2750), -2500, 2750,
                    r=True, g=True, b=False, a=False)
    apart = node(m, unreal.MaterialExpressionDistance, -2300, 2650)
    connect(here, "", apart, "A")
    connect(eye, "", apart, "B")
    start = plus(m, scalar(m, "MeltFrom", 34.0, -2300, 2800),
                 times(m, node(m, unreal.MaterialExpressionPerInstanceRandom, -2300, 2900), scalar(m, "MeltSpread", 20.0, -2300, 3000), -2100, 2900), -1950, 2800)
    sunk = sat(over(plus(m, times(m, apart, 0.01, -2100, 2650), times(m, start, -1.0, -1800, 2800), -1650, 2700),
                    scalar(m, "MeltOver", 8.0, -1650, 2850), -1500, 2700), -1350, 2700)
    # (each point down by its own height over the clump's foot, and half as much again for a clump planted larger)
    own = node(m, unreal.MaterialExpressionTransformPosition, -2500, 3100,
               transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
               transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    connect(where, "", own, "")
    high = node(m, unreal.MaterialExpressionMax, -2100, 3100)
    _feed(m, high, "A", node_from(m, unreal.MaterialExpressionComponentMask, own, -2300, 3100, r=False, g=False, b=True, a=False))
    _feed(m, high, "B", 0.0)
    drop = times(m, times(m, high, sunk, -1200, 3000), scalar(m, "MeltDeep", -1.6, -1200, 3150), -1050, 3000)
    still = node(m, unreal.MaterialExpressionConstant2Vector, -1050, 2850, r=0.0, g=0.0)
    offset = pair(m, still, drop, -900, 2900)
    # The wind, as the solid blades and the corn's stalks beside it (M_LandBlades' numbers; nothing unless C++ says).
    sheen = windy("M_LandGrass", lambda: wind_sheen(m, -2400, 1000))
    sway = windy("M_LandGrass", lambda: wind_sway(m, -2400, 1500)) if sheen is not None else None
    if sheen is not None and sway is not None:
        painted = times(m, painted, sheen, -300, 0)
        offset = plus(m, offset, sway, -750, 2600)
    painted = windy("M_LandGrass's tone under a cloud", lambda: cloud_tone(m, painted, -3600, -2600)) or painted
    to_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    to_property(painted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    through = times(m, times(m, painted, vector(m, "Through", (0.9, 1.0, 0.45, 1.0), -350, 300), -200, 250),
                    scalar(m, "ThroughStrength", 0.45, -350, 400), -50, 300)
    to_property(through, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    # In by the depth from the lens (metres); its shadow keeps the whole of it.
    cut = node_from(m, unreal.MaterialExpressionComponentMask, (blades, "A"), -500, 500, r=True, g=False, b=False, a=False)
    depth = times(m, node(m, unreal.MaterialExpressionPixelDepth, -1600, 500), 0.01, -1450, 500)
    near_in = sat(over(plus(m, depth, times(m, scalar(m, "NearFrom", 0.7, -1450, 580), -1.0, -1300, 580), -1150, 500),
                       scalar(m, "NearSpan", 0.8, -1150, 600), -1000, 500), -850, 600)
    dither = node(m, unreal.MaterialExpressionMaterialFunctionCall, -700, 650)
    dither.set_material_function(unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA"))
    connect(near_in, "", dither, "Alpha Threshold")
    cast = node(m, unreal.MaterialExpressionShadowReplace, -250, 550)
    connect(times(m, cut, dither, -400, 550), "", cast, "Default")
    connect(cut, "", cast, "Shadow")
    to_property(cast, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    to_property(scalar(m, "Roughness", 0.85, -200, 700), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(scalar(m, "Specular", 0.2, -200, 800), "", unreal.MaterialProperty.MP_SPECULAR)
    finish(m)


def build_land_grass_or_tell():
    """M_LandGrass is the ground battle's alone, and the battle keeps the grass before it without it: whatever goes wrong in
    it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_land_grass()
    except Exception:
        unreal.log_error("Theater Command: M_LandGrass was not built (the ground battle keeps its grass and corn as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandGrass"):
                eal.delete_asset(f"{MATERIALS}/M_LandGrass")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandGrass could not be removed:\n" + traceback.format_exc())


FILM_SKIES = ("T_LandSkyFair", "T_LandSkyTowers", "T_LandSkyLow", "T_LandSkyDeck", "T_LandSkyDry")


def build_land_film_sky():
    """RELEASE 2: THE LAND BATTLE'S FILM SKY (the row "filmsky", Battle/LandDome): clouds worked out once off the Mac
    (Tools/film_sky) and hung round the eye on a dome, in place of the air battle's puffs. "Dome", the day's picture, holds
    no colours: R the root of a quarter of the sun's light a cloud gives back, G the root of the sky's light, B how clear
    the air is to it (e to the minus its distance over 15 km), A how much cloud there is. "SunInk" and "SkyInk" light it
    (LandDome::InksOf), the sun by "Depth", a power of its share; "HazeInk" is the day's haze, laid over the clouds by "Haze", a power of B (more: hazier); the
    engine's own low haze lies over that, dot by dot, as over the ground. The mesh's alpha melts the clouds into the
    horizon. Light of its own, see-through, seen from inside."""
    for name in FILM_SKIES:
        texture = land_texture(name)
        # (round the horizon it goes on from its other side; overhead does not go on into the horizon. All of it is always
        # there: the dome is not of a kind whose size on the screen the engine's streaming knows)
        texture.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP)
        texture.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
        texture.set_editor_property("never_stream", True)
        eal.save_asset(texture.get_path_name(), only_if_is_dirty=False)
    m = new_material("M_LandFilmSky")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    try:
        m.set_editor_property("compute_fog_per_pixel", True)
    except Exception:
        unreal.log_warning("Theater Command: M_LandFilmSky: no haze by the dot in this engine; it is laid by the dome's corners")
    towers = unreal.load_asset(f"{LAND_TEXTURES}/T_LandSkyTowers")
    sky = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -1500, 0, parameter_name="Dome", texture=towers, sampler_type=sampler_for(towers))
    connect(node(m, unreal.MaterialExpressionTextureCoordinate, -1750, 0, coordinate_index=0), "", sky, "UVs")

    def squared(channel, y):
        return times(m, (sky, channel), (sky, channel), -1150, y)

    # (the sun's share by "Depth", a power of it: a cloud's shaded sides fall away darker, as film takes them)
    deep = node(m, unreal.MaterialExpressionPower, -950, -300)
    connect(times(m, squared("R", -300), 4.0, -1050, -300), "", deep, "Base")
    connect(scalar(m, "Depth", 1.5, -1150, -200), "", deep, "Exp")
    sun = times(m, deep, vector(m, "SunInk", (0.38, 0.369, 0.35, 1.0), -1150, -450), -750, -300)
    shade = times(m, squared("G", -100), vector(m, "SkyInk", (0.166, 0.191, 0.23, 1.0), -1150, 50), -750, -100)
    clear = node(m, unreal.MaterialExpressionPower, -900, 250)
    connect(sky, "B", clear, "Base")
    connect(scalar(m, "Haze", 0.4, -1150, 300), "", clear, "Exp")
    lit = lerp(m, vector(m, "HazeInk", (0.62, 0.66, 0.70, 1.0), -750, 100), plus(m, sun, shade, -550, -200), clear, -350, 0)
    to_property(times(m, lit, scalar(m, "Brightness", 1.0, -350, 200), -150, 0), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    melt = node(m, unreal.MaterialExpressionVertexColor, -900, 500)
    shown = times(m, times(m, (sky, "A"), (melt, "A"), -650, 450), scalar(m, "Opacity", 1.0, -650, 600), -400, 450)
    to_property(one_in(m, unreal.MaterialExpressionSaturate, shown, -200, 450), "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def _land_river_text():
    """The text of M_LandRiver's Custom node: Battle/LandRiverInk.inl, its words for pictures turned into the shader's, and the
    glue that hands it one point of the water (Tools/land_field/river_chip_check.py compiles it in the cloud)."""
    import re
    ink = _battle_text("LandRiverInk.inl")
    ink = re.sub(r"LR_TEXTURE\((\w+)\)", r"Texture2D \1, SamplerState \1Sampler", ink)
    ink = re.sub(r"LR_PASS\((\w+)\)", r"\1, \1Sampler", ink)
    ink = re.sub(r"LR_READ_AT\((\w+), (\w+)\)", r"\1.SampleLevel(\1Sampler, \2, 0.0f)", ink)
    ink = re.sub(r"LR_READ_LOD\((\w+), ", r"\1.SampleLevel(\1Sampler, ", ink)
    ink = re.sub(r"LR_READ\((\w+), ", r"\1.SampleGrad(\1Sampler, ", ink)
    ink = re.sub(r"LR_BRANCH\s+if \(", "[branch] if (", ink)
    left = re.search(r"LR_\w+\(.{0,40}", re.sub(r"//[^\n]*", "", ink))
    if left:
        raise RuntimeError("Battle/LandRiverInk.inl holds a word that build_land_river does not know: " + left.group(0))
    return ink + """
// (the glue: one point of the water; the field's east and north are the world's Y and X)
LandRiverFns River;
float2 RvAt = float2(RvWhere.y, RvWhere.x);
float2 RvGx = ddx(RvAt);
float2 RvGy = ddy(RvAt);
float RvWide = sqrt(max(length(RvGx) * length(RvGy), 0.00000001f));
float3 RvRay = normalize(float3(-RvEye.y, -RvEye.x, -RvEye.z));
float2 RvUv = float2((RvAt.x - Place.x) * Place.z, (RvAt.y - Place.y) * Place.w);
float4 RvHere = Lies.SampleLevel(LiesSampler, RvUv, 0.0f);
// (the arms of the river that run on past the field's edge have only their mesh to say how deep they are)
float RvIn = RvUv.x > 0.0f && RvUv.y > 0.0f && RvUv.x < 1.0f && RvUv.y < 1.0f ? 1.0f : 0.0f;
// (the mesh's alpha: 1 on a river; under it a flooded rice field, the leaf that stands in it, its still water a hand deep)
float RvField = RvSheet.w < 0.99f ? 1.0f : 0.0f;
float RvEdge = lerp(lerp(8.0f, RvHere.x * 15.9375f - 8.0f, RvIn), 1.0f, RvField);
float RvDepth = lerp(lerp(RvSheet.z * 2.5f, RvHere.w * 2.55f, RvIn), 0.07f, RvField);
float2 RvRows = float2(RvSheet.x * 2.0f - 1.0039f, RvSheet.y * 2.0f - 1.0039f);
float2 RvRun = RvRows * (1.0f - RvField);
float RvShelf = River.Iced(RvAt, RvEdge, Mud.w, Ripples, RipplesSampler);
float RvIce = River.Ease(-0.12f, 0.12f, RvShelf);
float4 RvCrust = float4(0.0f, 0.0f, 0.0f, 0.0f);
[branch] if (RvIce > 0.0f)
{
	RvCrust = River.IceLooks(RvAt, RvShelf, Ripples, RipplesSampler);
}
float4 RvLean = River.Lean(RvAt, RvGx, RvGy, RvWide, RvRun, RvEdge, float4(Wind.x, Wind.y, Wind.z, Wind.w + RvTime), Ripples, RipplesSampler) * ((1.0f - RvIce) * (1.0f - 0.6f * RvField));
float RvRice = 0.0f;
float3 RvLeaf = float3(0.0f, 0.0f, 0.0f);
[branch] if (RvField > 0.5f && RvSheet.w > 0.002f)
{
	RvRice = River.Rice(RvAt, RvRows, RvSheet.w * 2.04f, RvRay, min(length(RvGx), length(RvGy)), RvFar, Ripples, RipplesSampler);
	RvLeaf = River.RiceLooks(RvAt, RvRay, RvSheet.z * 2.0f, Ripples, RipplesSampler);
}
float RvMirrors = River.Mirrors(RvRay, RvLean) * High.w * (1.0f - (0.35f + 0.6f * RvCrust.w) * RvIce);
float3 RvTurn = River.Turned(RvRay, RvLean);
float3 RvSky = River.Sky(RvTurn, Low, High);
[branch] if (Clouds.x > 0.0f && RvRice < 1.0f)
{
	RvSky = River.Clouded(RvTurn, RvSky, Sun, Low, Clouds, CloudSun, CloudSky, Dome, DomeSampler);
}
float4 RvStands = float4(0.0f, 0.0f, 0.0f, 0.0f);
[branch] if (RvIn > 0.5f && RvMirrors * (1.0f - RvRice) > 0.012f)
{
	RvStands = River.Stands(RvAt, RvTurn, River.Grain(RvAt), River.Clear(RvHere), Place, Sun, Key, Shade, Lies, LiesSampler, Looks, LooksSampler);
}
float3 RvBody = lerp(River.Body(RvDepth, Deep, Mud, RvLean) * lerp(1.0f, 2.4f * RvSheet.z, RvField), float3(RvCrust.x, RvCrust.y, RvCrust.z), RvIce);
float3 RvShown = float3(RvStands.x, RvStands.y, RvStands.z) + RvSky * (1.0f - RvStands.w);
RvLight = (RvShown * RvMirrors + RvBody * (1.0f - RvMirrors) * float3(Shade.x, Shade.y, Shade.z) * 0.75f) * (1.0f - RvRice) + RvLeaf * float3(Shade.x, Shade.y, Shade.z) * (0.75f * RvRice);
float3 RvFaces = normalize(float3(-RvLean.y, -RvLean.x, 1.0f));
RvNormal = RvFaces;
RvRest = float3(lerp(lerp(0.16f + 0.8f * RvLean.z, 0.28f + 0.4f * RvCrust.w, RvIce), 0.8f, RvRice), 0.255f * (1.0f - 0.7f * RvRice), 0.0f);
return lerp(RvBody * (1.0f - RvMirrors), RvLeaf, RvRice);
"""


def build_land_river():
    """RELEASE 2: A RIVER WITH WATER IN IT (the row "riverwater", Battle/LandRiver; Brian, 23 and 24 December 2026: "the tanks
    are driving in the water", "Make it look great"). From close by the Mac showed the land battle's river as dark blue
    painted ground. This is a sheet of water over a bed dug in the ground: level, its slow ripples carried down the river,
    what stands on its banks and the sky mirrored in it, silt and the bed seen through it where it is shallow.

    The battle has no mirror of its own, so the Custom node works one out and gives it as the water's own light: it follows
    the ray turned up off the ripples over two pictures of the river's banks ("Lies", "Looks": LandField's MapRiver), and
    where that meets nothing it shows the day's sky, with the film sky's own clouds when they hang there ("Dome"). The
    lamps light the water's silt (and throw the trees' shadows on it) and glint on it; the ambient occlusion pin keeps the
    table's sky light off it, which mirrors a room. The mesh's colours say which way the water runs and how deep it is.
    A flooded rice field (the row "rice", LandField's LayBasins) is the same water, still and a hand deep: its colours say
    which way its rows run, its own shade, and in the alpha how much leaf the young rice carries over it.
    LandBattle's LayRiver hands in the pictures and the numbers, by the names Battle/LandRiverInk.inl gives them."""
    O = unreal.CustomMaterialOutputType
    m = new_material("M_LandRiver")
    m.set_editor_property("tangent_space_normal", False)  # (its facing is given in the world)
    metres = times(m, node(m, unreal.MaterialExpressionWorldPosition, -3200, 0), 0.01, -3000, 0)
    # (the metres as plain numbers: the world's own hold more places than a Custom node takes; right for 32 km round)
    plain = times(m, plus(m, one_in(m, unreal.MaterialExpressionFrac, plus(m, times(m, metres, 1.0 / 65536.0, -2850, 0), 0.5, -2700, 0), -2550, 0), -0.5, -2400, 0), 65536.0, -2250, 0)
    nothing = stand_in(True)
    # (numbers that draw a quiet river in the editor's own preview; the game sets every one)
    defaults = {"Place": (0.0, 0.0, 0.001, 0.001), "Wind": (0.22, 0.10, 0.45, 0.0), "Sun": (0.5, 0.5, 0.7, 0.6), "Key": (1.3, 1.2, 1.0, 0.0), "Shade": (0.4, 0.45, 0.55, 0.0),
                "Low": (0.62, 0.66, 0.70, 5.0), "High": (0.16, 0.22, 0.34, 1.0), "Clouds": (0.0, 0.0, 0.0, 0.0), "CloudSun": (0.38, 0.369, 0.35, 1.5), "CloudSky": (0.166, 0.191, 0.23, 0.4),
                "Deep": (0.040, 0.045, 0.026, 1.9), "Mud": (0.078, 0.066, 0.040, 0.0)}
    # (the mesh's own fourth number too: a flooded rice field says there how much leaf stands in it)
    sheet = node(m, unreal.MaterialExpressionVertexColor, -2450, 350)
    whole = pair(m, sheet, (sheet, "A"), -2250, 350)
    pins = {"RvWhere": plain, "RvEye": node(m, unreal.MaterialExpressionCameraVectorWS, -2250, 200), "RvSheet": whole,
            "RvTime": node(m, unreal.MaterialExpressionTime, -2250, 430), "RvFar": times(m, node(m, unreal.MaterialExpressionPixelDepth, -2450, 460), 0.01, -2250, 460)}
    for k, (name, value) in enumerate(defaults.items()):
        # (a parameter's own first output is its three colours: all four are taken)
        pins[name] = (vector(m, name, value, -2250, 500 + 160 * k), "RGBA")
    for k, name in enumerate(("Ripples", "Lies", "Looks", "Dome")):
        pins[name] = node(m, unreal.MaterialExpressionTextureObjectParameter, -1800, 500 + 260 * k, parameter_name=name, texture=nothing, sampler_type=sampler_for(nothing))
    water = custom(m, -1200, 200, "LandRiverPicture", _land_river_text(), pins, (("RvLight", O.CMOT_FLOAT3), ("RvNormal", O.CMOT_FLOAT3), ("RvRest", O.CMOT_FLOAT3)))
    to_property(water, "", unreal.MaterialProperty.MP_BASE_COLOR)
    to_property(water, "RvLight", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(water, "RvNormal", unreal.MaterialProperty.MP_NORMAL)
    one = lambda y, **which: node_from(m, unreal.MaterialExpressionComponentMask, (water, "RvRest"), -800, y, **which)
    to_property(one(400, r=True, g=False, b=False, a=False), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(one(500, r=False, g=True, b=False, a=False), "", unreal.MaterialProperty.MP_SPECULAR)
    to_property(one(600, r=False, g=False, b=True, a=False), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    finish(m)


def build_land_river_or_tell():
    """M_LandRiver is the ground battle's alone, and a river is painted on the ground as before without it: whatever goes
    wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_land_river()
    except Exception:
        unreal.log_error("Theater Command: M_LandRiver was not built (the ground battle's rivers stay painted as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandRiver"):
                eal.delete_asset(f"{MATERIALS}/M_LandRiver")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandRiver could not be removed:\n" + traceback.format_exc())


def build_land_film_sky_or_tell():
    """M_LandFilmSky is the ground battle's alone, and the battle keeps the clouds before it without it: whatever goes wrong
    in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_land_film_sky()
    except Exception:
        unreal.log_error("Theater Command: M_LandFilmSky was not built (the ground battle keeps its clouds as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandFilmSky"):
                eal.delete_asset(f"{MATERIALS}/M_LandFilmSky")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandFilmSky could not be removed:\n" + traceback.format_exc())


def build_land_stalks_or_tell():
    """M_LandStalks is the ground battle's alone, and the corn keeps its bundles to the lens without it: whatever goes
    wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_land_stalks()
    except Exception:
        unreal.log_error("Theater Command: M_LandStalks was not built (the corn keeps its bundles to the lens):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandStalks"):
                eal.delete_asset(f"{MATERIALS}/M_LandStalks")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandStalks could not be removed:\n" + traceback.format_exc())


def build_land_shade():
    """THE SHADE ON THE GROUND UNDER A TANK, A GUN OR A MAN (release 2; the art director on cut 4, fix 3: "a soft
    footprint shade under every vehicle and wreck"). The light that the sky and the bounce would have given the ground
    under a hull, which the sun's shadow alone does not take away: a flat mesh laid just over the ground (LandShade.h),
    multiplying what is drawn behind it (modulate), never lighting anything. Its vertex colour's red is the share of the
    light left there as the eye would measure it (0.35 under a tank's belly, 1.0 where it ends), made linear here;
    "Strength" (C++, -TheaterLandFootShade) takes it from none (0) to all (1). Unlit, both faces, instanced (one mesh a
    kind of tank, gun or man). Without it the battle draws no footprint shade, said once."""
    m = new_material("M_LandShade")
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MODULATE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    colour = node(m, unreal.MaterialExpressionVertexColor, -900, 0)
    to_linear = node(m, unreal.MaterialExpressionPower, -650, 0, const_exponent=2.2)
    connect(colour, "R", to_linear, "Base")
    left = lerp(m, 1.0, to_linear, scalar(m, "Strength", 1.0, -650, 200), -400, 0)
    to_property(left, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


def build_land_shade_or_tell():
    """M_LandShade is the ground battle's alone, and the battle draws no footprint shade without it: whatever goes
    wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_land_shade()
    except Exception:
        unreal.log_error("Theater Command: M_LandShade was not built (the ground battle draws no footprint shade):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandShade"):
                eal.delete_asset(f"{MATERIALS}/M_LandShade")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandShade could not be removed:\n" + traceback.format_exc())


def build_land_steel_or_tell():
    """TK1: M_LandSteel (M_MapSurface with the wrecks' soot, for the far tanks, guns and lorries drawn as instances) is
    the ground battle's alone, and the battle falls back to the near meshes' ink without it (a far wreck then shows her
    paint unburnt): whatever goes wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_map_surface("M_LandSteel", soot=True, field=True, grained=False, wears=False)
    except Exception:
        unreal.log_error("Theater Command: M_LandSteel was not built (far wrecks show their paint unburnt):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandSteel"):
                eal.delete_asset(f"{MATERIALS}/M_LandSteel")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandSteel could not be removed:\n" + traceback.format_exc())


def build_field_paint_or_tell(name, **form):
    """M_FieldSurface and M_FieldSteel (M_MapSurface in the battles' own form, see build_map_surface's field): the first,
    with its unevenness and no wear, paints a land battle's houses, fences and gear; the second, with the wear and no
    unevenness, the ships' steel. The same picture for less work a pixel; without them the battles draw on M_MapSurface as
    before (Battle/FieldPaint.h). Whatever goes wrong in them is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_map_surface(name, field=True, **form)
    except Exception:
        unreal.log_error(f"Theater Command: {name} was not built (the battles draw on M_MapSurface in its place, the same to see):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/{name}"):
                eal.delete_asset(f"{MATERIALS}/{name}")
        except Exception:
            unreal.log_error(f"Theater Command: and the half-built {name} could not be removed:\n" + traceback.format_exc())


def build_air_paint_or_tell():
    """M_AirPaint (M_MapSurface with an aircraft's own finish and the sky's light on her: see build_map_surface's air) is
    the air battle's alone: without it the rows flyB17Sheen, flyMustangMetal and flySkyFill each say so once and every
    aircraft keeps its flat paint and today's light. Whatever goes wrong in it is told, and the rest of the content is
    built as before."""
    import traceback
    try:
        build_map_surface("M_AirPaint", air=True, field=True, grained=False)
    except Exception:
        unreal.log_error("Theater Command: M_AirPaint was not built (the aircraft keep their flat paint, no sheen, no silver Mustang, no sky's light):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_AirPaint"):
                eal.delete_asset(f"{MATERIALS}/M_AirPaint")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_AirPaint could not be removed:\n" + traceback.format_exc())


def build_map_shroud_or_tell():
    """M_MapShroud (M_MapSurface with the haze laid over what stands on ground out of sight: see build_map_surface's
    shroud) is drawn only under the soft fog of war (tc.Map.SoftFog): without it the towns and the trees there are
    lighter than they were, with no mist over them, and the game says so. Whatever goes wrong in it is told, and the
    rest of the content is built as before."""
    import traceback
    try:
        build_map_surface("M_MapShroud", shroud=True)
    except Exception:
        unreal.log_error("Theater Command: M_MapShroud was not built (no mist lies over towns and woods out of sight):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_MapShroud"):
                eal.delete_asset(f"{MATERIALS}/M_MapShroud")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_MapShroud could not be removed:\n" + traceback.format_exc())


def stand_on_the_map(m, painted):
    """What M_MapShroud does to whatever stands on the campaign map, laid over a colour already worked out, by the same names
    (M_MapWoods and M_MapTown): the cool of moonlight ("Grey", "Tint"), the fog of war's picture and its haze ("Drawn" and
    the rest), the weather. Finishes the material. A change here is made again on the Mac with TC_REBUILD=M_MapWoods,M_MapTown."""
    weights = node(m, unreal.MaterialExpressionConstant3Vector, 800, -300, constant=unreal.LinearColor(0.3, 0.59, 0.11, 0.0))
    brightness = node(m, unreal.MaterialExpressionDotProduct, 950, -300)
    connect(painted, "", brightness, "A")
    connect(weights, "", brightness, "B")
    tinted = times(m, lerp(m, painted, brightness, scalar(m, "Grey", 0.0, 950, -420), 1100, -200),
                   vector(m, "Tint", (1.0, 1.0, 1.0, 1.0), 950, -560), 1250, -100)
    where = node(m, unreal.MaterialExpressionWorldPosition, -200, -900)
    north = node_from(m, unreal.MaterialExpressionComponentMask, where, 0, -950, r=True, g=False, b=False, a=False)
    east = node_from(m, unreal.MaterialExpressionComponentMask, where, 0, -850, r=False, g=True, b=False, a=False)
    frame = vector(m, "FogFrame", (0.0, 0.0, 0.0, 0.0), 0, -1150)
    fog_u = plus(m, times(m, east, (frame, "R"), 200, -850), (frame, "G"), 350, -850)
    fog_v = plus(m, times(m, north, (frame, "B"), 200, -950), (frame, "A"), 350, -950)
    fog = picture(m, "Fog", pair(m, fog_u, fog_v, 500, -900), 650, -900, numbers=True)
    drawn = times(m, (fog, "R"), scalar(m, "Drawn", 0.0, 650, -700), 850, -800)
    light = node(m, unreal.MaterialExpressionDotProduct, 1000, -1000)
    connect(tinted, "", light, "A")
    connect(weights, "", light, "B")
    sketched = times(m, vector(m, "DrawnTone", (0.92, 1.0, 1.07, 1.0), 1000, -1150), lerp(m, tinted, light, 0.5, 1150, -1050), 1300, -1050)
    shaded = times(m, sketched, scalar(m, "DrawnDark", 0.67, 1300, -1150), 1450, -950)
    shaded = lerp(m, shaded, vector(m, "DrawnMistColour", (0.13, 0.165, 0.21, 1.0), 1300, -1400), scalar(m, "DrawnMist", 0.0, 1300, -1280), 1600, -1050)
    tinted = lerp(m, tinted, shaded, drawn, 1750, -500)
    tinted = sky_over(m, tinted, node_from(m, unreal.MaterialExpressionComponentMask, where, 0, -2400, r=True, g=True, b=False, a=False), 200, -5200, full=False)
    to_property(tinted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    to_property(scalar(m, "Roughness", 0.85, 1750, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(scalar(m, "Specular", 0.2, 1750, 300), "", unreal.MaterialProperty.MP_SPECULAR)
    finish(m)


def build_map_woods():
    """THE CAMPAIGN MAP'S TREES (release 2, tc.Map.TrueWoods; Brian, 24 December 2026, of all the game's graphics: "Make it
    look great"). Each tree is one small card that always faces the eye, with a tree painted leaf by leaf on it. Its four
    points all lie at the card's middle and are moved out here, to the right and up as the eye sees it, by the second
    texture coordinate (world units), and "Toward" units nearer the eye. The sheet of painted trees, "Leaves", is made by
    the game (Campaign/MapCrowns.h): red and green are the way each tuft of leaves faces, right and up as the eye sees it,
    blue how open it lies to the light, alpha where there are leaves at all. The mesh's own colour is the leaves' paint
    (kept to the power of 1/2.2) and the third coordinate's U how much snow lies on the tree, which stays on what faces the
    sky. Over that the same moonlight, fog of war, haze and weather as M_MapShroud lays on the towns, by the same names.
    Masked, one draw order, no noise and no paint job: far less to work out for a dot than M_MapSurface."""
    m = new_material("M_MapWoods")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("opacity_mask_clip_value", 0.45)
    m.set_editor_property("tangent_space_normal", False)  # (the leaves' facing is given in the world)

    def to_world(v, x, y):
        n = node(m, unreal.MaterialExpressionTransform, x, y,
                 transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_VIEW,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        connect(v, "", n, "")
        return n

    # where the card's corners go
    corner = node(m, unreal.MaterialExpressionTextureCoordinate, -1900, 1500, coordinate_index=1)
    offset = pair(m, corner, times(m, scalar(m, "Toward", 3.0, -1900, 1620), -1.0, -1700, 1620), -1500, 1540)
    to_property(to_world(offset, -1300, 1540), "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    sheet = picture(m, "Leaves", node(m, unreal.MaterialExpressionTextureCoordinate, -2200, 300, coordinate_index=0), -1950, 300, numbers=True)
    to_property(sheet, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    # which way the leaves face: right and up from the picture, and the rest of it toward the eye
    flat = plus(m, times(m, pair(m, (sheet, "R"), (sheet, "G"), -1700, 700), 2.0, -1550, 700), -1.0, -1400, 700)
    square = node(m, unreal.MaterialExpressionDotProduct, -1250, 800)
    connect(flat, "", square, "A")
    connect(flat, "", square, "B")
    near = node(m, unreal.MaterialExpressionSquareRoot, -950, 800)
    connect(one_in(m, unreal.MaterialExpressionSaturate, one_in(m, unreal.MaterialExpressionOneMinus, square, -1150, 800), -1050, 800), "", near, "")
    facing = node(m, unreal.MaterialExpressionNormalize, -500, 740)
    connect(to_world(pair(m, flat, times(m, near, -1.0, -850, 800), -750, 740), -650, 740), "", facing, "")
    to_property(facing, "", unreal.MaterialProperty.MP_NORMAL)

    colour = node(m, unreal.MaterialExpressionVertexColor, -1900, 0)
    to_linear = node(m, unreal.MaterialExpressionPower, -1700, 0, const_exponent=2.2)
    connect(colour, "", to_linear, "Base")
    leaves = times(m, to_linear, (sheet, "B"), -1500, 0)
    # snow on what faces the sky and lies open
    def eased(v, low, high, x, y):
        s = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, v, -low, x, y), 1.0 / (high - low), x + 120, y), x + 240, y)
        return times(m, times(m, s, s, x + 360, y), plus(m, 3.0, times(m, s, -2.0, x + 360, y + 80), x + 480, y + 80), x + 600, y)
    skyward = node_from(m, unreal.MaterialExpressionComponentMask, facing, -350, 900, r=False, g=False, b=True, a=False)
    amount = node_from(m, unreal.MaterialExpressionComponentMask, node(m, unreal.MaterialExpressionTextureCoordinate, -1900, 1100, coordinate_index=2), -1700, 1100, r=True, g=False, b=False, a=False)
    lies = times(m, times(m, amount, eased(skyward, 0.25, 0.7, -250, 1000), 500, 1050),
                 plus(m, times(m, eased((sheet, "B"), 0.2, 0.7, -1500, 1200), 0.65, -800, 1200), 0.35, -650, 1200), 650, 1100)
    painted = lerp(m, leaves, times(m, vector(m, "SnowColour", (0.52, 0.56, 0.61, 1.0), -1500, 180), (sheet, "B"), -1300, 180), lies, 800, 0)

    stand_on_the_map(m, painted)


def build_map_town():
    """THE CAMPAIGN MAP'S TOWNS (release 2, tc.Map.TrueTowns; Brian, 24 December 2026, of all the game's graphics: "Make it
    look great"). Every wall, roof and street of a town is cut from one long sheet, "Trim", which the game paints when the map
    opens (Campaign/MapTowns.h): its alpha is how much of the town's own paint shows at a dot, its colour what that paint is
    multiplied by (a quarter leaves it as it is) or, where no paint shows, the dot's own colour; both are kept to the power of
    1/2.2. The mesh's first texture coordinate says where on the sheet a point lies, and its colour is the town's paint, kept
    the same way. Over that the same moonlight, fog of war, haze and weather as M_MapShroud laid on the towns, by the same
    names. Solid, one picture to read and no noise and no paint job: less to work out for a dot than M_MapSurface, which the
    towns wore before."""
    m = new_material("M_MapTown")
    sheet = picture(m, "Trim", node(m, unreal.MaterialExpressionTextureCoordinate, -1900, 300, coordinate_index=0), -1650, 300, numbers=True)

    def light(v, x, y):
        n = node(m, unreal.MaterialExpressionPower, x, y, const_exponent=2.2)
        connect(v, "", n, "Base")
        return n
    dot = light(sheet, -1350, 300)
    paint = times(m, light(node(m, unreal.MaterialExpressionVertexColor, -1650, 0), -1350, 0), 4.0, -1150, 0)
    painted = times(m, dot, lerp(m, 1.0, paint, (sheet, "A"), -950, 100), -700, 200)
    stand_on_the_map(m, painted)


def build_map_shade():
    """THE DARK ON THE CAMPAIGN MAP'S GROUND (release 2, tc.Map.TrueWoods and tc.Map.TrueRivers): the floor of the woods, the
    shade beside a tree and the damp ground along a river, laid over the land as dark as the mesh's own alpha says, times
    "Opacity". On ground out of sight, which the haze of the fog of war lies over, only "DrawnShare" of it is left: the
    same picture of the fog, by the same names, as M_MapWoods reads."""
    m = new_material("M_MapShade")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    where = node(m, unreal.MaterialExpressionWorldPosition, -1500, 200)
    north = node_from(m, unreal.MaterialExpressionComponentMask, where, -1300, 150, r=True, g=False, b=False, a=False)
    east = node_from(m, unreal.MaterialExpressionComponentMask, where, -1300, 250, r=False, g=True, b=False, a=False)
    frame = vector(m, "FogFrame", (0.0, 0.0, 0.0, 0.0), -1300, 0)
    fog_u = plus(m, times(m, east, (frame, "R"), -1100, 250), (frame, "G"), -950, 250)
    fog_v = plus(m, times(m, north, (frame, "B"), -1100, 150), (frame, "A"), -950, 150)
    fog = picture(m, "Fog", pair(m, fog_u, fog_v, -800, 200), -650, 200, numbers=True)
    drawn = times(m, (fog, "R"), scalar(m, "Drawn", 0.0, -650, 420), -350, 300)
    left = lerp(m, 1.0, scalar(m, "DrawnShare", 0.3, -350, 420), drawn, -150, 300)
    colour = node(m, unreal.MaterialExpressionVertexColor, -650, -100)
    to_property(times(m, times(m, (colour, "A"), scalar(m, "Opacity", 1.0, -650, 60), -350, 0), left, 0, 100), "", unreal.MaterialProperty.MP_OPACITY)
    to_property(vector(m, "Tone", (0.0, 0.0, 0.0, 1.0), -350, -250), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


def build_map_shade_or_tell():
    """M_MapShade is drawn only with tc.Map.TrueWoods or tc.Map.TrueRivers on; without it their shade is laid in M_Highlight,
    as dark under the haze as anywhere, and the game says so."""
    import traceback
    try:
        build_map_shade()
    except Exception:
        unreal.log_error("Theater Command: M_MapShade was not built (the shade under the haze is drawn too dark):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_MapShade"):
                eal.delete_asset(f"{MATERIALS}/M_MapShade")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_MapShade could not be removed:\n" + traceback.format_exc())


def build_map_town_or_tell():
    """M_MapTown is drawn only with tc.Map.TrueTowns on: without it the campaign map's towns stand in their plain paint, and
    the game says so. Whatever goes wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_map_town()
    except Exception:
        unreal.log_error("Theater Command: M_MapTown was not built (the campaign map keeps its plain towns):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_MapTown"):
                eal.delete_asset(f"{MATERIALS}/M_MapTown")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_MapTown could not be removed:\n" + traceback.format_exc())


def build_map_woods_or_tell():
    """M_MapWoods is drawn only with tc.Map.TrueWoods on: without it the campaign map's trees are the balls and cones they
    were, and the game says so. Whatever goes wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_map_woods()
    except Exception:
        unreal.log_error("Theater Command: M_MapWoods was not built (the campaign map keeps its old trees):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_MapWoods"):
                eal.delete_asset(f"{MATERIALS}/M_MapWoods")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_MapWoods could not be removed:\n" + traceback.format_exc())


def build_air_glass():
    """AN AIRCRAFT'S GLASS SEEN THROUGH (release 2, the Battle rules card's row flyGlass, AIR-SCENE item 112; Brian's Mac of
    16 December 2026 shows the B-17's nose a solid blue cone with her whole crew modelled behind it). The panes of an
    aircraft near the eye are a mesh section of their own (Battle/AirGlass.h) in this: see-through, light that is not
    shaded (the cheapest kind there is), one face only. Three things in it: its own faint tint, the file's glass paint lit
    by the half of the world it faces; the sky above and the cloud, sea or ground below mirrored in it, a little looked at
    squarely and nearly all along its face; and the sun's glint. Its tint grows with its distance from the eye, from
    "GlassVeil" within "GlassVeilFromM" metres to "GlassVeilFar" 1 / "GlassVeilPerM" metres further out (Brian's Mac,
    23 December 2026: a Lancaster's greenhouse and turret from 45 m against a bright sky, cages of bare wire with nothing
    of the glass to be seen; an asset built before it has no "GlassVeilFar", which the game reads and says). The sums are
    AirGlass::Look's, node for node
    (Tools/air_show/air_glass_material.py runs these nodes on plain numbers against it). "GlassEdition" is the game's
    stale-asset sentinel, never set by it: change it here and in AirGlass.h with any change to these nodes."""
    m = new_material("M_AirGlass")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    facing = node(m, unreal.MaterialExpressionVertexNormalWS, -2000, 0)
    eye = node(m, unreal.MaterialExpressionCameraVectorWS, -2000, 200)
    sun = vector(m, "GlassSun", (0.0, 0.0, 0.0, 0.0), -2000, 400)
    sky = vector(m, "GlassSky", (0.15, 0.18, 0.22, 0.0), -2000, 600)
    below = vector(m, "GlassBelow", (0.10, 0.12, 0.14, 0.0), -2000, 800)
    # How much it mirrors.
    toward = node(m, unreal.MaterialExpressionDotProduct, -1800, 0)
    connect(facing, "", toward, "A")
    connect(eye, "", toward, "B")
    slant = one_in(m, unreal.MaterialExpressionOneMinus, one_in(m, unreal.MaterialExpressionSaturate, toward, -1650, 0), -1500, 0)
    slant2 = times(m, slant, slant, -1350, 0)
    slant5 = times(m, times(m, slant2, slant2, -1200, 0), slant, -1050, 0)
    mirrors = lerp(m, scalar(m, "GlassFace", 0.08, -1050, 120), scalar(m, "GlassRim", 0.85, -1050, 220), slant5, -900, 50)
    # What it mirrors: the eye's way turned about its facing, 2 (N.E) N - E, and which half of the world that meets.
    turned = node(m, unreal.MaterialExpressionSubtract, -1350, 300)
    connect(times(m, facing, times(m, toward, 2.0, -1650, 300), -1500, 300), "", turned, "A")
    connect(eye, "", turned, "B")
    turned_up = node_from(m, unreal.MaterialExpressionComponentMask, turned, -1200, 300, r=False, g=False, b=True, a=False)
    half = one_in(m, unreal.MaterialExpressionSaturate, plus(m, times(m, turned_up, 0.5, -1050, 330), 0.5, -900, 330), -750, 330)
    mirrored = times(m, lerp(m, below, sky, half, -600, 350), mirrors, -450, 350)
    # Its own tint, the points' paint (kept as a picture file keeps it: Power 2.2, as M_MapSurface).
    paint = node(m, unreal.MaterialExpressionPower, -1800, 1000, const_exponent=2.2)
    connect(node(m, unreal.MaterialExpressionVertexColor, -2000, 1000), "", paint, "Base")
    face_up = node_from(m, unreal.MaterialExpressionComponentMask, facing, -1650, 900, r=False, g=False, b=True, a=False)
    face_half = plus(m, times(m, face_up, 0.5, -1500, 900), 0.5, -1350, 900)
    # (from afar: the pixel's depth from the lens in metres, less "GlassVeilFromM", by "GlassVeilPerM", between 0 and 1)
    away = times(m, node(m, unreal.MaterialExpressionPixelDepth, -1650, 1150), 0.01, -1500, 1150)
    past = times(m, plus(m, away, times(m, scalar(m, "GlassVeilFromM", 12.0, -1500, 1230), -1.0, -1350, 1230), -1200, 1150),
                 scalar(m, "GlassVeilPerM", 1.0 / 48.0, -1200, 1250), -1050, 1150)
    veil = lerp(m, scalar(m, "GlassVeil", 0.16, -1050, 800), scalar(m, "GlassVeilFar", 0.80, -1050, 880),
                one_in(m, unreal.MaterialExpressionSaturate, past, -900, 1150), -900, 850)
    tint = times(m, one_in(m, unreal.MaterialExpressionOneMinus, mirrors, -900, 700), veil, -750, 750)
    own = times(m, times(m, paint, lerp(m, below, sky, face_half, -1200, 900), -1050, 950), tint, -600, 850)
    # The sun in it, a spot some eight degrees across (the 256th power, by eight squarings); "GlassSun" the way to the sun,
    # its alpha the glint's strength, both set by C++.
    spot = node(m, unreal.MaterialExpressionDotProduct, -1200, 500)
    connect(turned, "", spot, "A")
    connect(sun, "", spot, "B")
    spot = one_in(m, unreal.MaterialExpressionSaturate, spot, -1050, 500)
    for step in range(8):
        spot = times(m, spot, spot, -900 + 100 * step, 500)
    lit = times(m, spot, (sun, "A"), 0, 500)
    share = one_in(m, unreal.MaterialExpressionSaturate,
                   plus(m, plus(m, mirrors, tint, -300, 700), times(m, spot, one_in(m, unreal.MaterialExpressionSaturate, (sun, "A"), 0, 620), 100, 620), 200, 700), 300, 700)
    # (the engine lays the light times the share over what is behind it: so the light is divided by the share)
    at_least = node(m, unreal.MaterialExpressionMax, 400, 600)
    _feed(m, at_least, "A", share)
    _feed(m, at_least, "B", 0.01)
    light = node(m, unreal.MaterialExpressionDivide, 550, 400)
    connect(plus(m, plus(m, own, mirrored, 200, 350), lit, 350, 350), "", light, "A")
    connect(at_least, "", light, "B")
    # (times "GlassEdition", 1, the sentinel: wired, so that the asset keeps it)
    to_property(times(m, light, scalar(m, "GlassEdition", 1.0, 550, 550), 700, 400), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(share, "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def build_air_glass_or_tell():
    """M_AirGlass is the row flyGlass's alone: without it the row says so once and every aircraft keeps its painted glass.
    Whatever goes wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_air_glass()
    except Exception:
        unreal.log_error("Theater Command: M_AirGlass was not built (the aircraft keep their painted glass):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_AirGlass"):
                eal.delete_asset(f"{MATERIALS}/M_AirGlass")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_AirGlass could not be removed:\n" + traceback.format_exc())


AIR_TEXTURES = "/Game/Campaign/Textures/Air"
HULL_SHEETS = [("B17New", sheet, kind) for sheet in "AB" for kind in ("Colour", "Normal", "Finish")]
# (what the materials name in their place: 8 by 8, plain, "AirBlank_A_<kind>.png")
HULL_BLANKS = [("AirBlank", "A", kind) for kind in ("Colour", "Normal", "Finish")]


def hull_folder():
    """Content/Models/Hull, where every painted aircraft's pack and sheets lie."""
    import os
    return os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "Models", "Hull")


def painted_sheets(files, but=("B17New",)):
    """The sheets of every painted aircraft in a list of Content/Models/Hull's files but those named, a list a type (Battle/
    AirHullKinds.h names them; AIR-SCENE item 120, "Any other aircraft"): <Kind>.hull is its pack, <Kind>_<A or B>_<Colour,
    Normal or Finish>.png its sheets, <Kind>_<A or B>_Colour_<NATION>.png one nation's own colours. One without its pack
    is not flown, so not brought in."""
    import re
    kinds = {each[:-len(".hull")] for each in files if each.endswith(".hull")} - set(but)
    found = {}
    for each in sorted(files):
        named = re.fullmatch(r"(.+)_([AB])_(Colour_[A-Z]+|Colour|Normal|Finish)\.png", each)
        if named and named.group(1) in kinds:
            found.setdefault(named.group(1), []).append(named.groups())
    return found


def hull_texture(name, sheet, kind):
    """One of an aircraft's painted sheets (row flyB17New), written by tools/b17-next/game.py beside her model in
    Content/Models/Hull and brought in as /Game/Campaign/Textures/Air/T_<name>_<sheet>_<kind>. Colour as a picture file
    keeps it (and one nation's, "Colour_GER"); the normal map as one (its green runs down the sheet, as the engine counts
    it); the finish plain numbers (green her roughness, blue her metal). Every one kept whole in memory while a battle flies
    her: a mesh made as the game runs tells the streamer nothing of how close it is seen."""
    import os
    source = os.path.join(hull_folder(), f"{name}_{sheet}_{kind}.png")
    if not os.path.isfile(source):
        raise RuntimeError(f"{source} is missing")
    asset = f"T_{name}_{sheet}_{kind}"
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", AIR_TEXTURES)
    task.set_editor_property("destination_name", asset)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    asset_tools.import_asset_tasks([task])
    texture = unreal.load_asset(f"{AIR_TEXTURES}/{asset}")
    if texture is None:
        raise RuntimeError(f"{AIR_TEXTURES}/{asset} was not imported")
    settings = unreal.TextureCompressionSettings
    texture.set_editor_property("srgb", kind.startswith("Colour"))
    texture.set_editor_property("compression_settings", settings.TC_NORMALMAP if kind == "Normal" else settings.TC_BC7)
    texture.set_editor_property("flip_green_channel", False)
    texture.set_editor_property("never_stream", True)
    eal.save_asset(texture.get_path_name(), only_if_is_dirty=False)
    unreal.log(f"Theater Command: wrote {texture.get_path_name()}")
    return texture


def hull_sheet_or_keep(name, sheet, kind):
    """hull_texture, or nothing with TC_AIR_SHEETS=keep where that sheet is in the project already: M_AirHull alone is then
    made again in seconds (its graph, and the small stand-ins it names in its sheets' place), where bringing every
    aircraft's sheets in again takes minutes and working room on the disk. Only where no sheet's picture file has changed:
    one that has is not brought in by it. Without it, as before."""
    import os
    if os.environ.get("TC_AIR_SHEETS", "") == "keep" and eal.does_asset_exist(f"{AIR_TEXTURES}/T_{name}_{sheet}_{kind}"):
        return
    hull_texture(name, sheet, kind)


def other_hulls_or_tell():
    """The sheets of every other painted aircraft, brought in with M_AirHull, which wears them all. One type whose sheets
    cannot be is told, and flies in its plain paint; the others, and the new B-17, are made as before."""
    import os
    import traceback
    for kind, sheets in sorted(painted_sheets(os.listdir(hull_folder())).items()):
        try:
            for each in sheets:
                hull_sheet_or_keep(*each)
        except Exception:
            unreal.log_error(f"Theater Command: the painted sheets of {kind} were not brought in (it flies in its plain paint):\n" + traceback.format_exc())


def build_air_hull(name="M_AirHull", ink=False, far=False):
    """AN AIRCRAFT WEARING PAINTED SHEETS (release 2, the Battle rules card's row flyB17New, AIR-SCENE item 120; Brian, 22
    December 2026: "can you redo the b-17 bombers"). Her skin close to is a mesh of its own (Battle/AirHull) that reads
    three pictures by its first texture coordinate: her colour, times each point's own (as a picture file keeps it: Power
    2.2, as M_MapSurface's), her rivets, seams and dents, and her finish (red how worn she is painted there, green her
    roughness, blue her metal). C++ makes one instance a sheet for each way one of a raid is worn. Over that, M_AirPaint's
    two laws: the glare guard, where a low sun mirrors in her skin her finish goes back to flat paint's ("SheenSun", set by
    the game), and the light of the sky above and the cloud, sea or ground below on the side the sun does not reach
    ("FillSky", "FillBelow", "FillSun"), here by her rivets' own facing.
    ink (M_AirHullInk): the paint laid over her, a country's star, her number, a group's colours: each point's colour as
    it is given, darkened and lightened as the sheet under it is about its own middle, so seams, rivets and wear show
    through it ("InkThrough" how much), with the skin's own bumps and finish; or by the sheet's dirt alone ("InkPlain").
    far (M_AirHullFar, M_AirHullFarInk; the row flyFarPaint, Battle/AirFar.h): the same two for the aircraft past 300 m, drawn
    as copies of one mesh, so what is each one's own comes with her copy as six numbers (AirFar::OwnOf): how worn, the
    sway of it, where, her tone, and of what is laid over her how white and how much shows through, the last three times the
    ink's. Her rivets are finer than a pixel there, so they are not read. Her panes are painted on the paint's mesh, known by
    their alpha, 0: a plain colour, dull, with none of the dirt.
    The pictures named here are 8 by 8 stand-ins: the game puts her own in, and a sheet named here would be held in memory
    whichever aircraft wore the ink.
    "HullEdition" is the game's stale-asset sentinel, never set by it (Battle/AirHull.h, AirHull::Edition): change both
    with any change to these nodes. Tools/air_show/air_hull_material.py runs them on plain numbers."""
    sheets = {kind: unreal.load_asset(f"{AIR_TEXTURES}/T_AirBlank_A_{kind}") for kind in ("Colour", "Normal", "Finish")}
    if None in sheets.values():
        raise RuntimeError(f"{AIR_TEXTURES}'s stand-in sheets are not there")
    m = new_material(name)
    if far:
        m.set_editor_property("used_with_instanced_static_meshes", True)

    def sheet(kind, x, y, **more):
        return node(m, unreal.MaterialExpressionTextureSampleParameter2D, x, y, parameter_name=kind, texture=sheets[kind],
                    sampler_type=sampler_for(sheets[kind]), **more)

    def hers(index, x, y):
        return node(m, unreal.MaterialExpressionPerInstanceCustomData, x, y, data_index=index)
    own = sheet("Colour", -2400, 0)
    finish_of = sheet("Finish", -2400, 700)
    points = node(m, unreal.MaterialExpressionPower, -2200, -300, const_exponent=2.2)
    vertex = node(m, unreal.MaterialExpressionVertexColor, -2400, -300)
    connect(vertex, "", points, "Base")
    if ink:
        # (the sheet's light here over its light about here, from a far smaller picture of it: 1 on plain paint, under 1
        # in a seam, over 1 on a worn edge)
        light = node(m, unreal.MaterialExpressionConstant3Vector, -2400, 450, constant=unreal.LinearColor(0.3, 0.59, 0.11, 0.0))

        def lit(of, x, y):
            n = node(m, unreal.MaterialExpressionDotProduct, x, y)
            connect(of, "RGB", n, "A")
            connect(light, "", n, "B")
            return n
        round_it = sheet("Colour", -2400, 200, mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_BIAS, const_mip_value=5.0)
        least = node(m, unreal.MaterialExpressionMax, -2000, 250)
        _feed(m, least, "A", lit(round_it, -2200, 250))
        _feed(m, least, "B", 0.004)
        share = node(m, unreal.MaterialExpressionDivide, -1850, 100)
        connect(lit(own, -2200, 50), "", share, "A")
        connect(least, "", share, "B")
        # ("InkPlain" 1, any other aircraft's, Battle/AirBattleSkins.inl: by what the finish sheet says dirt did here and not
        # by the sheet's colours, or a star over the edge of two camouflage colours, or a squadron's yellow over a nose the
        # sheet has black, would wear that edge as a stain; and paint covers the bare metal under it)
        plain = scalar(m, "InkPlain", 0.0, -2000, 500)
        marked = plus(m, times(m, (finish_of, "R"), 255.0 / 32.0, -2200, 600), -128.0 / 32.0, -2050, 600)
        light_of = node(m, unreal.MaterialExpressionPower, -1850, 600, const_exponent=16.0)
        connect(plus(m, times(m, marked, 0.6931472 / 16.0, -1950, 650), 1.0, -1900, 650), "", light_of, "Base")
        share = lerp(m, share, light_of, plain, -1750, 400)
        kept = node(m, unreal.MaterialExpressionMin, -1550, 100)
        through = scalar(m, "InkThrough", 0.7, -1850, 250)
        if far:
            through = times(m, times(m, through, hers(5, -1850, 320), -1780, 280), (vertex, "A"), -1740, 250)
        _feed(m, kept, "A", lerp(m, 1.0, share, through, -1700, 100))
        _feed(m, kept, "B", 1.35)
        paint = times(m, points, kept, -1400, 0)
    else:
        # HOW WORN THIS ONE IS (Brian, 23 December 2026: "dont have all the planes the same levels of dirty"). Her finish
        # sheet's red keeps what her dirt, chips and soot do to her light at each point, in doublings (paint.py's worn:
        # 128 none, 32 steps a doubling), so her colour can be taken back to nearly new ("HullWorn" -1), left as painted
        # (0, the default) or worn further (over 0). "HullLean" sways that across her, a wave "HullRuns" turns long over
        # her place on the slant from tip to tip (each point's alpha, AirHull::MeshOf), so that one engine is filthy and
        # the next has been washed. "HullMost" is the most a chip may lighten, in doublings.
        across = plus(m, times(m, (vertex, "A"), scalar(m, "HullRuns", 5.3, -2400, -650), -2200, -650), hers(2, -2400, -550) if far else scalar(m, "HullPhase", 0.0, -2400, -550), -2050, -600)
        sway = node_from(m, unreal.MaterialExpressionSine, across, -1900, -600, period=1.0)
        worn = plus(m, times(m, sway, hers(1, -1900, -500) if far else scalar(m, "HullLean", 0.0, -1900, -500), -1750, -550),
                    hers(0, -1900, -400) if far else scalar(m, "HullWorn", 0.0, -1900, -400), -1600, -500)
        marked = plus(m, times(m, (finish_of, "R"), 255.0 / 32.0, -2200, -450), -128.0 / 32.0, -2050, -450)
        doubled = times(m, marked, worn, -1450, -450)
        if not far:  # (none of the looks the far ones are given is worn further than painted: air_far_test)
            most = node(m, unreal.MaterialExpressionMin, -1300, -450)
            _feed(m, most, "A", doubled)
            _feed(m, most, "B", scalar(m, "HullMost", 4.0, -1450, -350))
            doubled = most
        # (two to that power, as its sixteenth part's sixteenth power: 1 exactly at none, a twentieth short at two doublings)
        light_of = node(m, unreal.MaterialExpressionPower, -850, -450, const_exponent=16.0)
        connect(plus(m, times(m, doubled, 0.6931472 / 16.0, -1150, -450), 1.0, -1000, -450), "", light_of, "Base")
        paint = times(m, times(m, points, (own, "RGB"), -1400, 0), light_of, -700, -200)
        # (a small country's paint on a type it shares with others is a tint of the sheet's, NationKit::Tint: of the paint
        # alone, or the metal under a chip in it comes out lilac. No new edition for it: untinted, she is as she was)
        unpainted = one_in(m, unreal.MaterialExpressionSaturate, times(m, (finish_of, "B"), 2.0, -1100, -250), -950, -250)
        paint = times(m, paint, lerp(m, vector(m, "HullTint", (1.0, 1.0, 1.0, 1.0), -950, -350), 1.0, unpainted, -750, -300), -550, -200)
    tone = scalar(m, "HullTone", 1.0, -1400, 150)
    if far:
        tone = times(m, tone, hers(4 if ink else 3, -1400, 230), -1200, 180)
        tone = lerp(m, 1.0, tone, (vertex, "A"), -1050, 180) if ink else tone
    paint = times(m, paint, tone, -400, 0)
    to_property(paint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    if not far:
        relief = lerp(m, node(m, unreal.MaterialExpressionConstant3Vector, -2400, 1300, constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0)),
                      (sheet("Normal", -2400, 1100), "RGB"), scalar(m, "HullRelief", 1.0, -2200, 1300), -2000, 1150)
        to_property(relief, "", unreal.MaterialProperty.MP_NORMAL)

    # THE GLARE GUARD (M_AirPaint's): how much of a low sun she mirrors to the eye here, 0 to 1.
    sun = vector(m, "SheenSun", (0.0, 0.0, 0.0, 0.0), -1500, 2600)
    facing = node(m, unreal.MaterialExpressionVertexNormalWS, -1500, 2750)
    eye = node(m, unreal.MaterialExpressionCameraVectorWS, -1500, 2900)
    n_dot_s = node(m, unreal.MaterialExpressionDotProduct, -1300, 2650)
    connect(facing, "", n_dot_s, "A")
    connect(sun, "", n_dot_s, "B")
    mirror_way = plus(m, times(m, facing, times(m, n_dot_s, 2.0, -1150, 2650), -1000, 2700), times(m, sun, -1.0, -1150, 2600), -850, 2650)
    mirror = node(m, unreal.MaterialExpressionDotProduct, -700, 2700)
    connect(eye, "", mirror, "A")
    connect(mirror_way, "", mirror, "B")
    sun_up = node_from(m, unreal.MaterialExpressionComponentMask, sun, -1300, 3000, r=False, g=False, b=True, a=False)
    low = one_in(m, unreal.MaterialExpressionSaturate,
                 times(m, plus(m, times(m, sun_up, -1.0, -1150, 3000), scalar(m, "SheenLowSun", 0.5, -1150, 3100), -1000, 3000), 4.1667, -850, 3000), -700, 3000)
    glare = times(m, one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, mirror, -0.9, -550, 2700), 10.0, -400, 2700), -250, 2700),
                  scalar(m, "SheenGlare", 1.0, -400, 2620), -100, 2700)
    guard = one_in(m, unreal.MaterialExpressionSaturate, times(m, glare, low, -100, 2850), 50, 2900)

    # Her finish: the sheet's, no smoother than "SheenFloor", and flat paint's where the guard says.
    rough = node(m, unreal.MaterialExpressionMax, -1000, 700)
    _feed(m, rough, "A", times(m, (finish_of, "G"), (vertex, "A"), -1200, 700) if far and ink else (finish_of, "G"))
    _feed(m, rough, "B", scalar(m, "SheenFloor", 0.45, -1200, 800))
    to_property(lerp(m, rough, scalar(m, "Roughness", 0.9, -1000, 850), guard, 350, 700), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(lerp(m, scalar(m, "SheenSpec", 0.25, -1000, 950), scalar(m, "Specular", 0.15, -1000, 1050), guard, 350, 950), "", unreal.MaterialProperty.MP_SPECULAR)
    bare = (finish_of, "B")
    if ink:
        bare = times(m, bare, one_in(m, unreal.MaterialExpressionOneMinus, plain, -300, 1250), 0, 1100)
        bare = times(m, bare, (vertex, "A"), 100, 1150) if far else bare
    else:
        # (fewer chips down to the metal on one less worn: only where wear has lightened her, so that an airscrew's hub or
        # a gun, bare by nature, stays metal)
        chipped = one_in(m, unreal.MaterialExpressionSaturate, marked, -600, 1200)
        bare = times(m, bare, one_in(m, unreal.MaterialExpressionSaturate, plus(m, times(m, worn, chipped, -450, 1150), 1.0, -300, 1150), -150, 1150), 0, 1100)
    metal = lerp(m, bare, 0.0, guard, 350, 1100)
    to_property(metal, "", unreal.MaterialProperty.MP_METALLIC)

    # THE FILL (M_AirPaint's, row flySkyFill): nothing until the game sets it.
    bumped = facing if far else node(m, unreal.MaterialExpressionPixelNormalWS, 300, 3050)
    fill_sky = vector(m, "FillSky", (0.0, 0.0, 0.0, 0.0), 300, 3200)
    fill_below = vector(m, "FillBelow", (0.0, 0.0, 0.0, 0.0), 300, 3350)
    fill_sun = vector(m, "FillSun", (0.0, 0.0, 0.0, 0.0), 300, 3500)
    face_up = node_from(m, unreal.MaterialExpressionComponentMask, bumped, 450, 3200, r=False, g=False, b=True, a=False)
    lit_round = lerp(m, fill_below, fill_sky, plus(m, times(m, face_up, 0.5, 600, 3200), 0.5, 750, 3200), 900, 3250)
    n_dot_fill = node(m, unreal.MaterialExpressionDotProduct, 450, 3500)
    connect(bumped, "", n_dot_fill, "A")
    connect(fill_sun, "", n_dot_fill, "B")
    held = one_in(m, unreal.MaterialExpressionOneMinus,
                  times(m, one_in(m, unreal.MaterialExpressionSaturate, times(m, n_dot_fill, 2.0, 600, 3500), 750, 3500), (fill_sun, "A"), 900, 3500), 1050, 3500)
    diffuse_fill = times(m, times(m, times(m, paint, lit_round, 1100, 3250), held, 1250, 3300),
                         one_in(m, unreal.MaterialExpressionOneMinus, metal, 650, 2450), 1400, 3300)
    n_dot_v = node(m, unreal.MaterialExpressionDotProduct, 300, 3800)
    connect(bumped, "", n_dot_v, "A")
    connect(eye, "", n_dot_v, "B")
    mirrored = node(m, unreal.MaterialExpressionSubtract, 750, 3800)
    connect(times(m, bumped, times(m, n_dot_v, 2.0, 450, 3800), 600, 3800), "", mirrored, "A")
    connect(eye, "", mirrored, "B")
    mirror_up = node_from(m, unreal.MaterialExpressionComponentMask, mirrored, 900, 3800, r=False, g=False, b=True, a=False)
    mirror_half = one_in(m, unreal.MaterialExpressionSaturate, plus(m, times(m, mirror_up, 0.5, 1050, 3800), 0.5, 1200, 3800), 1350, 3800)
    mirror_fill = times(m, times(m, times(m, paint, lerp(m, fill_below, fill_sky, mirror_half, 1500, 3700), 1650, 3700), metal, 1800, 3750),
                        scalar(m, "FillMirror", 1.0, 1650, 3850), 1950, 3750)
    # (times a third of "HullEdition", 3, the sentinel: wired, so that the asset keeps it)
    to_property(times(m, plus(m, diffuse_fill, mirror_fill, 2100, 3300), times(m, scalar(m, "HullEdition", 3.0, 1950, 3450), 1.0 / 3.0, 2100, 3450), 2250, 3300), "",
                unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


def build_air_hull_or_tell(name, ink, far=False):
    """M_AirHull (with her six sheets, and every other painted aircraft's, brought in first) and M_AirHullInk: without either
    the row flyB17New says so once and today's B-17 flies, and every other aircraft in its plain paint. M_AirHullFar and
    M_AirHullFarInk: without either the row flyFarPaint says so once and aircraft past 300 m are drawn as before. Whatever goes
    wrong is told, and the rest of the content is built as before."""
    import traceback
    try:
        for each in HULL_BLANKS:
            if not eal.does_asset_exist(f"{AIR_TEXTURES}/T_{'_'.join(each)}"):
                hull_texture(*each)
        if not ink and not far:
            for each in HULL_SHEETS:
                hull_sheet_or_keep(*each)
            other_hulls_or_tell()
        build_air_hull(name, ink, far)
    except Exception:
        left = "aircraft past 300 m are drawn as before" if far else "today's finer B-17 flies in the new one's place"
        unreal.log_error(f"Theater Command: {name} was not built ({left}):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/{name}"):
                eal.delete_asset(f"{MATERIALS}/{name}")
        except Exception:
            unreal.log_error(f"Theater Command: and the half-built {name} could not be removed:\n" + traceback.format_exc())


def build_land_worn_or_tell():
    """M_LandWorn (M_MapSurface with the soot and the worn paint, see build_map_surface) is the ground battle's alone and
    only with tc.Look.Worn on; without it the switch leaves the vehicles their even coat, said once. Whatever goes wrong
    in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_map_surface("M_LandWorn", soot=True, worn=True)
    except Exception:
        unreal.log_error("Theater Command: M_LandWorn was not built (with worn on the vehicles keep their even coat):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandWorn"):
                eal.delete_asset(f"{MATERIALS}/M_LandWorn")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandWorn could not be removed:\n" + traceback.format_exc())


def build_land_men_worn_or_tell(name, crowd):
    """M_LandManWorn and M_LandCrowdWorn (M_MapSurface and M_LandCrowd reading each paint's roughness from the mesh's
    alpha, see build_map_surface) are the ground battle's alone and only with tc.Look.Worn on; without either the men keep
    one roughness and their looks write none, said once. Whatever goes wrong in them is told, and the rest of the content
    is built as before."""
    import traceback
    try:
        build_map_surface(name, crowd=crowd, alpha_rough=True)
    except Exception:
        unreal.log_error(f"Theater Command: {name} was not built (with worn on the men keep one roughness):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/{name}"):
                eal.delete_asset(f"{MATERIALS}/{name}")
        except Exception:
            unreal.log_error(f"Theater Command: and the half-built {name} could not be removed:\n" + traceback.format_exc())


def _battle_text(name):
    """A file of Source/TheaterCommand/Battle as it stands."""
    import os
    places = []
    try:
        places.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Source", "TheaterCommand", "Battle", name))
    except NameError:  # (run where the script's own path is not given)
        pass
    places.append(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Source", "TheaterCommand", "Battle", name))
    for path in places:
        if os.path.isfile(path):
            with open(path, encoding="utf-8") as f:
                return f.read()
    raise RuntimeError(f"Battle/{name} was not found at " + " or ".join(places))


def _cloth_chip_text():
    """Battle/LandClothChip.inl as it stands: what bends and colours the men dressed in cloth, which the cloud test also
    compiles as C++ (Tools/land_show/land_cloth_test.cpp)."""
    return _battle_text("LandClothChip.inl")


def _cloth_bones_wide():
    """The texels of a dressed man's one pose in his line of bones: three a bone (LandClothPack::BonesWide)."""
    import re
    return 3 * int(re.search(r"constexpr int MostBones = (\d+);", _battle_text("LandClothPack.h")).group(1))


MEN_TEXTURES = "/Game/Campaign/Textures/Men"


def men_textures():
    """The dressed men's pictures (Content/Models/Soldiers/Cloth/T_Cloth_*.png, made by Tools/battle_units/cloth_men; the
    ships' sailors' too, T_Cloth_<NAVY>_sailor_*, so new ones come in with TC_REBUILD=M_LandCloth):
    for each army and size its relief (T_Cloth_<ARMY>_<size>_N: the lean in red and green, how much weave shows in blue,
    how open the place is in alpha) and its wear (_M: the tone, where the sun fades it, where dirt gathers, how rough it
    is), and the weave that repeats over them all. Plain numbers, kept as BC7, always whole (never streamed: some 15 MB an
    army on the field). Returns the weave, one relief and one wear, as stand-ins in the ink."""
    import glob
    import os
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Content", "Models", "Soldiers", "Cloth")
    sources = sorted(glob.glob(os.path.join(folder, "T_Cloth_*.png")))
    tasks = []
    for source in sources:
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", source)
        task.set_editor_property("destination_path", MEN_TEXTURES)
        task.set_editor_property("destination_name", os.path.splitext(os.path.basename(source))[0])
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        tasks.append(task)
    asset_tools.import_asset_tasks(tasks)
    found = {}
    for source in sources:
        name = os.path.splitext(os.path.basename(source))[0]
        texture = unreal.load_asset(f"{MEN_TEXTURES}/{name}")
        if texture is None:
            raise RuntimeError(f"{MEN_TEXTURES}/{name} was not imported")
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        texture.set_editor_property("never_stream", True)
        eal.save_asset(texture.get_path_name(), only_if_is_dirty=False)
        found[name] = texture
        unreal.log(f"Theater Command: wrote {texture.get_path_name()}")
    relief = next((t for n, t in found.items() if n.endswith("_N")), None)
    wear = next((t for n, t in found.items() if n.endswith("_M")), None)
    if "T_Cloth_Weave" not in found or relief is None or wear is None:
        raise RuntimeError(f"no dressed men's pictures in {folder}")
    return found["T_Cloth_Weave"], relief, wear


def custom(m, x, y, title, code, inputs, outputs, kind=None):
    """A Custom node: its text, its inputs by name (each wired from a node or a (node, output) pair), and what it hands
    back besides its own value, each a (name, type)."""
    O = unreal.CustomMaterialOutputType
    n = node(m, unreal.MaterialExpressionCustom, x, y)
    n.set_editor_property("description", title)
    n.set_editor_property("output_type", kind or O.CMOT_FLOAT3)
    n.set_editor_property("code", code)
    pins = []
    for name in inputs:
        each = unreal.CustomInput()
        each.set_editor_property("input_name", name)
        pins.append(each)
    n.set_editor_property("inputs", pins)
    more = []
    for name, of in outputs:
        each = unreal.CustomOutput()
        each.set_editor_property("output_name", name)
        each.set_editor_property("output_type", of)
        more.append(each)
    n.set_editor_property("additional_outputs", more)
    for name, source in inputs.items():
        connect(*(source if isinstance(source, tuple) else (source, "")), n, name)
    return n


def build_land_cloth(name="M_LandCloth", far=False):
    """THE MEN DRESSED IN REAL CLOTH, EACH HIS OWN PERSON (release 2, the row "clothmen"; Brian, 22 December 2026: "the
    soldier graphics dont look good", "i want each person to feel like their own person"; Battle/LandCloth.h).

    Every man is an instance of his army's one mesh at rest. The mesh gives each point its two bones (the second texture
    coordinate), the second's share and its piece of kit (the third), its colour and, in the alpha, whether it is cloth or
    skin. The instance's eight numbers: 0 his line in "Bones" twice over and which half he goes to, 1 and 2 how far he has
    gone there, now and a frame before (for the anti-aliasing), 3 the kit he has on, 4 and 5 how faded and how soiled he
    is, 6 and 7 the tone of his cloth and of his face. The first Custom node runs Battle/LandClothChip.inl where the points
    are placed: it reads his bones, bends the point, drops the kit he has not got and works out the point's own colour.
    The second runs it for each pixel: the relief of the cloth and its weave on the facing, the fading, the dirt and the
    shine from his army's pictures ("ClothRelief", "ClothWear"), the field's "Soil", its "Rain" and "Snow".

    far (M_LandClothFar): no pictures; the wear is the mesh's own, a point at a time (its first and fourth texture
    coordinates), and one bone a point does."""
    O = unreal.CustomMaterialOutputType
    m = new_material(name)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("tangent_space_normal", False)  # (his facing is given in the world)
    chip, wide = _cloth_chip_text(), _cloth_bones_wide()
    colour = node(m, unreal.MaterialExpressionVertexColor, -3400, 0)
    own = [node(m, unreal.MaterialExpressionPerInstanceCustomData, -3400, 200 + 90 * k, data_index=k) for k in range(8)]
    bones = node(m, unreal.MaterialExpressionTextureObjectParameter, -3400, 1000, parameter_name="Bones", texture=stand_in(True), sampler_type=sampler_for(stand_in(True)))
    soil = vector(m, "Soil", (0.165, 0.125, 0.075, 1.0), -3400, 1500)
    rain, snow = scalar(m, "Rain", 0.0, -3400, 1650), scalar(m, "Snow", 0.0, -3400, 1750)
    units = scalar(m, "UnitsPerMetre", 100.0, -3400, 1850)

    pins = {"LcAt": node(m, unreal.MaterialExpressionPreSkinnedPosition, -3400, -400), "LcFacing": node(m, unreal.MaterialExpressionPreSkinnedNormal, -3400, -300),
            "LcMesh": colour, "LcKind": (colour, "A"), "LcRides": node(m, unreal.MaterialExpressionTextureCoordinate, -3400, 1100, coordinate_index=1),
            "LcShare": node(m, unreal.MaterialExpressionTextureCoordinate, -3400, 1200, coordinate_index=2), "LcBones": bones, "LcUnits": units}
    for k, pin in enumerate(("LcLine", "LcGone", "LcWas", "LcKit", "LcBleach", "LcDirt", "LcTone", "LcSkin")):
        pins[pin] = own[k]
    if far:
        pins["LcWearA"] = node(m, unreal.MaterialExpressionTextureCoordinate, -3400, 1300, coordinate_index=0)
        pins["LcWearB"] = node(m, unreal.MaterialExpressionTextureCoordinate, -3400, 1400, coordinate_index=3)
        pins["LcSoil"], pins["LcRain"], pins["LcSnow"] = soil, rain, snow

    def bone(half, which):
        return "float4 " + ", ".join(f"Lc{half}{which}{r} = LcBones.Load(int3(Lc{half} + Lc{which} + {r}, LcRow, 0))" for r in range(3)) + ";\n"

    second = "" if far else bone("From", "B") + bone("To", "B")
    b, share = ("A", "0.0f") if far else ("B", "LcShare.x")
    frames = lambda gone: ", ".join(f"Cloth.Row(LcFromA{r}, LcFrom{b}{r}, LcToA{r}, LcTo{b}{r}, {share}, {gone})" for r in range(3))
    text = chip + f"""
// (the glue: one point of one man)
FLandCloth Cloth;
Cloth.Pad = 0.0f;
int LcWhole = (int)(LcLine + 0.5f);
int LcRow = LcWhole / 2;
int LcTo = (LcWhole - LcRow * 2) * {wide};
int LcFrom = {wide} - LcTo;
int LcA = (int)(LcRides.x + 0.5f) * 3;
int LcB = (int)(LcRides.y + 0.5f) * 3;
float3 LcRest = LcAt / LcUnits;
{bone("From", "A")}{bone("To", "A")}{second}FLandClothBent LcNow = Cloth.Bend(LcRest, LcFacing, {frames("LcGone")});
FLandClothBent LcThen = Cloth.Bend(LcRest, LcFacing, {frames("LcWas")});
if (Cloth.Worn(LcShare.y, LcKit) < 0.5f)
{{
	LcNow.At = float3(0.0f, 0.0f, 1.0f);
	LcThen.At = LcNow.At;
}}
ClothThen = LcThen.At * LcUnits - LcAt;
ClothFacing = LcNow.Facing / max(length(LcNow.Facing), 0.0001f);
float3 LcPaint = Cloth.Paint(float4(LcMesh.x, LcMesh.y, LcMesh.z, LcKind), LcTone, LcSkin);
"""
    if far:
        text += "ClothColour = Cloth.Worked(LcPaint, float4(LcWearA.x, LcWearA.y, LcWearB.x, LcWearB.y), LcBleach, LcDirt, LcSoil, LcRain, LcSnow, 1.0f, ClothFacing.z);\n"
    else:
        text += "ClothColour = float4(LcPaint.x, LcPaint.y, LcPaint.z, LcBleach);\n"
    text += "return LcNow.At * LcUnits - LcAt;\n"
    points = custom(m, -2700, 400, "LandClothPoints", text, pins, (("ClothThen", O.CMOT_FLOAT3), ("ClothFacing", O.CMOT_FLOAT3), ("ClothColour", O.CMOT_FLOAT4)))

    def to_world(v, x, y):
        n = node(m, unreal.MaterialExpressionTransform, x, y,
                 transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        connect(*(v if isinstance(v, tuple) else (v, "")), n, "")
        return n

    # (his points where they are, and where they were a frame before for the anti-aliasing: crowd_poses' way)
    now, before = to_world(points, -2300, 400), to_world((points, "ClothThen"), -2300, 550)
    offset = now
    try:
        switch = node(m, unreal.MaterialExpressionPreviousFrameSwitch, -2050, 470)
        for current_pin, previous_pin in (("Current Frame", "Previous Frame"), ("CurrentFrame", "PreviousFrame")):
            if mel.connect_material_expressions(now, "", switch, current_pin) and mel.connect_material_expressions(before, "", switch, previous_pin):
                offset = switch
                break
        if offset is not switch:
            unreal.log_warning(f"Theater Command: {name}: the frame-before switch's pins were not found; the men's limbs give the anti-aliasing this frame's only")
    except Exception as e:
        unreal.log_warning(f"Theater Command: {name}: no frame-before switch ({e}); the men's limbs give the anti-aliasing this frame's only")
    to_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    painted = one_in(m, unreal.MaterialExpressionVertexInterpolator, (points, "ClothColour"), -2050, 900)
    facing = to_world((points, "ClothFacing"), -2300, 700)
    top = scalar(m, "TopLight", 0.08, -1700, 1400)
    if far:
        facing = one_in(m, unreal.MaterialExpressionNormalize, one_in(m, unreal.MaterialExpressionVertexInterpolator, facing, -2050, 700), -1850, 700)
        base = node_from(m, unreal.MaterialExpressionComponentMask, painted, -1850, 900, r=True, g=True, b=True, a=False)
        rough = node_from(m, unreal.MaterialExpressionComponentMask, painted, -1850, 1000, r=False, g=False, b=False, a=True)
        up = one_in(m, unreal.MaterialExpressionSaturate, node_from(m, unreal.MaterialExpressionComponentMask, facing, -1650, 700, r=False, g=False, b=True, a=False), -1500, 700)
        to_property(times(m, base, plus(m, 1.0, times(m, up, top, -1350, 750), -1200, 750), -1050, 850), "", unreal.MaterialProperty.MP_BASE_COLOR)
        to_property(facing, "", unreal.MaterialProperty.MP_NORMAL)
        to_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    else:
        weave, relief, wear = men_textures()
        turned = one_in(m, unreal.MaterialExpressionVertexInterpolator, pair(m, facing, one_in(m, unreal.MaterialExpressionSaturate, own[5], -2300, 800), -2150, 720), -2000, 700)
        uv = node(m, unreal.MaterialExpressionTextureCoordinate, -2300, 1200, coordinate_index=0)
        n = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -1900, 1100, parameter_name="ClothRelief", texture=relief, sampler_type=sampler_for(relief))
        w = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -1900, 1350, parameter_name="ClothWear", texture=wear, sampler_type=sampler_for(wear))
        t = node(m, unreal.MaterialExpressionTextureSample, -1900, 1600, texture=weave, sampler_type=sampler_for(weave))
        connect(uv, "", n, "UVs")
        connect(uv, "", w, "UVs")
        connect(times(m, uv, scalar(m, "WeaveTiling", 34.0, -2300, 1650), -2100, 1600), "", t, "UVs")
        where = node(m, unreal.MaterialExpressionWorldPosition, -1900, 1850)
        where.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
        text = chip + """
// (the glue: one pixel of one man)
FLandCloth Cloth;
Cloth.Pad = 0.0f;
float3 LcN = float3(LcTurned.x, LcTurned.y, LcTurned.z) / max(length(float3(LcTurned.x, LcTurned.y, LcTurned.z)), 0.0001f);
float2 LcLean = float2(LcRelief.x * 2.0f - 1.0f + (LcWeave.x * 2.0f - 1.0f) * LcRelief.z * LcWeaveDeep,
	LcRelief.y * 2.0f - 1.0f + (LcWeave.y * 2.0f - 1.0f) * LcRelief.z * LcWeaveDeep);
ClothNormal = Cloth.Relief(LcN, ddx(LcWhere), ddy(LcWhere), ddx(LcUv), ddy(LcUv), LcLean);
float4 LcOut = Cloth.Worked(float3(LcPainted.x, LcPainted.y, LcPainted.z), float4(LcWear.x, LcWear.y, LcWear.z, LcRough), LcPainted.w, LcTurned.w, LcSoil, LcRain, LcSnow, LcSky, ClothNormal.z);
ClothRough = LcOut.w;
return float3(LcOut.x, LcOut.y, LcOut.z) * (1.0f + saturate(ClothNormal.z) * LcTop);
"""
        pins = {"LcTurned": turned, "LcPainted": painted, "LcUv": uv, "LcWhere": where, "LcRelief": (n, "RGB"), "LcSky": (n, "A"), "LcWear": (w, "RGB"), "LcRough": (w, "A"),
                "LcWeave": (t, "RGB"), "LcWeaveDeep": scalar(m, "WeaveDeep", 0.55, -1700, 1700), "LcSoil": soil, "LcRain": rain, "LcSnow": snow, "LcTop": top}
        pixels = custom(m, -1300, 900, "LandClothPixels", text, pins, (("ClothNormal", O.CMOT_FLOAT3), ("ClothRough", O.CMOT_FLOAT1)))
        to_property(pixels, "", unreal.MaterialProperty.MP_BASE_COLOR)
        to_property(pixels, "ClothNormal", unreal.MaterialProperty.MP_NORMAL)
        to_property(pixels, "ClothRough", unreal.MaterialProperty.MP_ROUGHNESS)
        to_property(n, "A", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    to_property(scalar(m, "Specular", 0.25, -700, 1200), "", unreal.MaterialProperty.MP_SPECULAR)
    finish(m)


def build_land_cloth_or_tell(name, far):
    """M_LandCloth and M_LandClothFar are the ground battle's dressed men's alone (the row "clothmen"), and without either
    the men are drawn as before (Battle/LandBattle.cpp, MakeMen): whatever goes wrong in them is told, and the rest of the
    content is built as before."""
    import traceback
    try:
        build_land_cloth(name, far)
    except Exception:
        unreal.log_error(f"Theater Command: {name} was not built (the men are not dressed in cloth):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/{name}"):
                eal.delete_asset(f"{MATERIALS}/{name}")
        except Exception:
            unreal.log_error(f"Theater Command: and the half-built {name} could not be removed:\n" + traceback.format_exc())


def _sea_ink(file):
    """The text of one of the sea's inks (Battle/FleetSeaInk.inl, Battle/SeaFoamInk.inl), its words for textures and outputs
    turned into the shader's (Tools/fleet_sea/chip_check.py compiles what is made of them in the cloud)."""
    import re
    ink = _battle_text(file)
    four = lambda found: ", ".join(f"FS_TEXTURE({found.group(1)}{k})" for k in range(4))
    ink = re.sub(r"FS_TEXTURES4\((\w+)\)", four, ink)
    # (a picture handed on from one of its functions to another goes with its sampler)
    ink = re.sub(r"FS_GIVEN\((\w+)\)", r"\1, \1Sampler", ink)
    ink = re.sub(r"FS_TEXTURE\((\w+)\)", r"Texture2D \1, SamplerState \1Sampler", ink)
    ink = re.sub(r"FS_READ_AT\((\w+), ", r"\1.SampleLevel(\1Sampler, ", ink)
    ink = re.sub(r"FS_READ\((\w+), ", r"\1.SampleGrad(\1Sampler, ", ink)
    ink = re.sub(r"FS_OUT\((\w+)\)", r"out \1", ink)
    ink = re.sub(r"FS_BRANCH if \(", "[branch] if (", ink)
    left = re.search(r"FS_\w+\(.{0,40}", ink)
    if left:
        raise RuntimeError(f"Battle/{file} holds a word that _sea_ink does not know: " + left.group(0))
    return ink


def _fleet_sea_texts():
    """The two texts of M_FleetSea's Custom nodes, for the points of the sheet and for the picture (Battle/FleetSeaInk.inl)."""
    ink = _sea_ink("FleetSeaInk.inl")
    given = lambda *names: ", ".join(f"{n}, {n}Sampler" for n in names)
    points = ink + f"""
// (the glue: one point of the sheet; its texture coordinate is its column and row)
FleetSeaFns Sea;
float2 SeaUv = float2(SeaRaw.x / Fan1.z, SeaRaw.y / Fan1.y);
float2 SeaAt = Sea.Rest(SeaUv, Fan0, Fan1, Foot);
float SeaApart = Sea.Apart(SeaUv, Fan0, Fan1);
float3 SeaPush = Sea.Push(SeaAt, SeaApart, Turn0, Turn1, Per0, Per1, Cells, {given("Place0", "Place1", "Place2", "Place3")});
float2 SeaStands = float2(SeaAt.x + SeaPush.x, SeaAt.y + SeaPush.y);
SeaUp = SeaPush.z + Sea.Heaped(SeaStands, SeaApart, Win0, Win1, Lift, {given("Shape0", "Shape1")});
SeaPlaces = float4(SeaAt.x, SeaAt.y, SeaStands.x, SeaStands.y);
return float3(SeaStands.y, SeaStands.x, SeaUp) * Eye.w + float3(Eye.x, Eye.y, Eye.z);
"""
    pixels = ink + f"""
// (the glue: one point of the picture; the board's east and north are the world's Y and X)
FleetSeaFns Sea;
float2 SeaAt = float2(SeaPlaces.x, SeaPlaces.y);
float2 SeaStands = float2(SeaPlaces.z, SeaPlaces.w);
float3 SeaWay = float3(-SeaStands.x, -SeaStands.y, Fan1.w - SeaUp);
float SeaOff = max(length(SeaWay), 0.01f);
float3 SeaBase;
float3 SeaGlow;
float3 SeaFacing;
float3 SeaFinish;
float2 SeaSaid;
Sea.Water(SeaAt, SeaStands, SeaUp, ddx(SeaAt), ddy(SeaAt), SeaWay / SeaOff, SeaOff, Turn0, Turn1, Per0, Per1, Foam, Slope, Wind, Sky, High, Deep, Haze, Sun,
	Win0, Win1, Lift, Kept, Lain, Fire0, Fire1, Fire2, Fire3, Fires, Deeps, Ship0, Ship1, Ship2, Ship3, Beams, Tops, {given("Lean0", "Lean1", "Lean2", "Lean3", "Lace", "Mark0", "Mark1", "Shape0", "Shape1")},
	SeaBase, SeaGlow, SeaFacing, SeaFinish, SeaSaid);
SeaLight = SeaGlow;
SeaNormal = float3(SeaFacing.y, SeaFacing.x, SeaFacing.z);
SeaRest = SeaFinish;
return SeaBase;
"""
    return points, pixels


def build_fleet_sea():
    """THE FLEET'S SEA (Brian, 23 December 2026: "lets make the water more real"; the row "realsea", Battle/FleetSea.h).

    One sheet whose points hold only their column and row (the first texture coordinate, whole numbers). The first Custom
    node lays each out in a fan round the eye and lifts it with the waves ("Place0" to "Place3", four sizes of them, worked
    out afresh each frame) and with the ships' own ("Shape0", "Shape1"). The second runs for each point of the picture: the
    waves' slopes ("Lean0" to "Lean3"), the foam's lace ("Lace"), the wakes and the oil ("Mark0", "Mark1"), the sky mirrored
    in it, the four fires nearest ("Fire0" to "Fire3") and the four ships ("Ship0" to "Ship3"). What clear water mirrors it gives as its own light, since the
    room has no other mirror; foam is lit by the lamps as the ships are, and the ambient occlusion pin keeps the sky's soft
    light to the foam. All the numbers are Battle/FleetSeaCore.h's, by name, and FleetSea.cpp sets them; "Eye" is the point
    of the still sea under the eye from the sheet's middle (world units), and the units of a metre."""
    O = unreal.CustomMaterialOutputType
    m = new_material("M_FleetSea")
    m.set_editor_property("tangent_space_normal", False)  # (its facing is given in the world)
    m.set_editor_property("two_sided", True)
    points, pixels = _fleet_sea_texts()
    # (numbers that draw a quiet sea in the editor's own preview; the game sets every one)
    defaults = {"Fan0": (0.0, 1.0, 1.0, 1.0), "Fan1": (6.0, 800.0, 176.0, 20.0), "Per0": (0.001, 0.0, 0.004, 0.0), "Per1": (0.015, 0.0, 0.06, 0.0), "Cells": (8.0, 2.0, 0.5, 0.13),
                "Foam": (0.6, 0.2, 0.3, 0.05), "Slope": (0.005, 0.1, 6.0, 0.001), "Wind": (1.0, 0.0, 0.01, 0.001), "Sky": (0.57, 0.62, 0.71, 9.0), "High": (0.1, 0.12, 0.16, 1.0),
                "Deep": (0.004, 0.011, 0.016, 1.0), "Haze": (0.9, 0.0001, 1.5, 0.0), "Sun": (0.5, 0.5, 0.7, 1.0), "Lift": (0.5, 1.0, 4.0, 0.0), "Kept": (0.5, 0.2, -0.3, 0.45), "Fires": (1.0, 1.0, 1.0, 1.0), "Deeps": (1.0, 1.0, 1.0, 1.0), "Beams": (5.0, 5.0, 5.0, 5.0), "Eye": (0.0, 0.0, 0.0, 100.0)}
    kept = {}

    def number(name):
        if name not in kept:
            kept[name] = (vector(m, name, defaults.get(name, (0.0, 0.0, 0.0, 0.0)), -3200, 160 * len(kept)), "RGBA")
        return kept[name]

    def given(name):
        if name not in kept:
            kept[name] = node(m, unreal.MaterialExpressionTextureObjectParameter, -2800, 160 * len(kept), parameter_name=name, texture=stand_in(True), sampler_type=sampler_for(stand_in(True)))
        return kept[name]

    pins = {"SeaRaw": node(m, unreal.MaterialExpressionTextureCoordinate, -2800, -200, coordinate_index=0)}
    pins.update({n: number(n) for n in ("Fan0", "Fan1", "Foot", "Turn0", "Turn1", "Per0", "Per1", "Cells", "Win0", "Win1", "Lift", "Eye")})
    pins.update({n: given(n) for n in ("Place0", "Place1", "Place2", "Place3", "Shape0", "Shape1")})
    sheet = custom(m, -2200, 0, "FleetSeaPoints", points, pins, (("SeaPlaces", O.CMOT_FLOAT4), ("SeaUp", O.CMOT_FLOAT1)))
    to_property(sheet, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    pins = {"SeaPlaces": one_in(m, unreal.MaterialExpressionVertexInterpolator, (sheet, "SeaPlaces"), -1800, 200),
            "SeaUp": one_in(m, unreal.MaterialExpressionVertexInterpolator, (sheet, "SeaUp"), -1800, 350)}
    pins.update({n: number(n) for n in ("Fan1", "Turn0", "Turn1", "Per0", "Per1", "Foam", "Slope", "Wind", "Sky", "High", "Deep", "Haze", "Sun", "Win0", "Win1", "Lift", "Kept", "Lain", "Fire0", "Fire1", "Fire2", "Fire3", "Fires", "Deeps", "Ship0", "Ship1", "Ship2", "Ship3", "Beams", "Tops")})
    pins.update({n: given(n) for n in ("Lean0", "Lean1", "Lean2", "Lean3", "Lace", "Mark0", "Mark1", "Shape0", "Shape1")})
    water = custom(m, -1300, 200, "FleetSeaPicture", pixels, pins, (("SeaLight", O.CMOT_FLOAT3), ("SeaNormal", O.CMOT_FLOAT3), ("SeaRest", O.CMOT_FLOAT3)))
    to_property(water, "", unreal.MaterialProperty.MP_BASE_COLOR)
    to_property(water, "SeaLight", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(water, "SeaNormal", unreal.MaterialProperty.MP_NORMAL)
    one = lambda y, **which: node_from(m, unreal.MaterialExpressionComponentMask, (water, "SeaRest"), -900, y, **which)
    to_property(one(400, r=True, g=False, b=False, a=False), "", unreal.MaterialProperty.MP_ROUGHNESS)
    to_property(one(500, r=False, g=True, b=False, a=False), "", unreal.MaterialProperty.MP_SPECULAR)
    to_property(one(600, r=False, g=False, b=True, a=False), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    finish(m)


def build_fleet_sea_or_tell():
    """M_FleetSea is the sea battle's alone (the row "realsea"), and without it the battle keeps its old sea
    (Battle/FleetSea.cpp, Begin): whatever goes wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_fleet_sea()
    except Exception:
        unreal.log_error("Theater Command: M_FleetSea was not built (the sea battle keeps its old sea):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_FleetSea"):
                eal.delete_asset(f"{MATERIALS}/M_FleetSea")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_FleetSea could not be removed:\n" + traceback.format_exc())


def _sea_under_text():
    """The text of M_SeaUnder's Custom node (Battle/SeaUnderInk.inl)."""
    hulls = ", ".join(f"Hull{k}a, Hull{k}b" for k in range(4))
    return _sea_ink("SeaUnderInk.inl") + f"""
// (the glue: one point of the finished picture; the board's east and north are the world's Y and X. ToEye: from the point
// toward the eye. Ahead: the way the camera faces, and the units of a metre. Clock.x: which of the upscaler's eight frames)
SeaUnderFns Under;
float3 SeaRay = -normalize(ToEye);
float SeaFine = max(length(ddx(SeaRay)), length(ddy(SeaRay)));
float SeaFar = SeaDepth.x / max(dot(SeaRay, float3(Ahead.x, Ahead.y, Ahead.z)), 0.05f) / max(Ahead.w, 1e-3f);
float3 SeaFaces = float3(SeaFacing.y, SeaFacing.x, SeaFacing.z);
SeaFaces = dot(SeaFaces, SeaFaces) > 0.01f ? normalize(SeaFaces) : float3(0.0f, 0.0f, 1.0f);
float SeaGloss = clamp(0.95f - SeaRough.x, 0.1f, 1.0f);
float2 SeaDot = Parameters.SvPosition.xy + 5.588238f * Clock.x;
float SeaRoll = frac(52.9829189f * frac(dot(SeaDot, float2(0.06711056f, 0.00583715f))));
float3 SeaLight = Under.Seen(float3(SeaRay.y, SeaRay.x, SeaRay.z), SeaFar, saturate(SeaPaint.xyz), SeaFaces, SeaGloss, SeaFine, SeaRoll,
	Eye, Sun, Murk, Takes, Lain, {hulls}, Blow0, Blow1, Blow2, Nets, NetsSampler, Fuzz, FuzzSampler, Clouds, CloudsSampler);
return min(max(SeaLight, 0.0f), 60.0f);
"""


SEA_UNDER_NUMBERS = ("Ahead", "Clock", "Eye", "Sun", "Murk", "Takes", "Lain", "Hull0a", "Hull0b", "Hull1a", "Hull1b", "Hull2a", "Hull2b", "Hull3a", "Hull3b", "Blow0", "Blow1", "Blow2")
SEA_UNDER_PICTURES = ("Nets", "Fuzz", "Clouds")


def build_sea_under():
    """UNDER THE SEA AS A FILM SHOWS IT (the owner, 26 December 2026: "views of submarines underwater attacking as well as depth
    charges"; the row "seaunder", Battle/SeaUnderLook.h).

    Laid over the whole picture while the eye is under the water, before the upscaler, so that what it paints is smoothed as
    everything else is: it takes only the paint, the facing, the shine and the distance of what stands there, and lights
    it afresh as the sea does, with the sea's face seen from below, the sun's net and shafts, bursts and clouds of bubbles
    (Battle/SeaUnderInk.inl). The light it gives is in the film's own measure (a middle gray is 0.18), and the lens that
    goes with it holds the exposure at one (FSeaUnderLook::Dress), so nothing here has to know the exposure."""
    m = new_material("M_SeaUnder")
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    where = None
    for name in ("BL_SCENE_COLOR_BEFORE_DOF", "BL_BEFORE_TRANSLUCENCY", "BL_SCENE_COLOR_AFTER_DOF", "BL_BEFORE_TONEMAPPING"):
        where = getattr(unreal.BlendableLocation, name, None)
        if where is not None:
            break
    if where is None:
        raise RuntimeError("this Unreal has no place before the tonemapper for a post-process material")
    m.set_editor_property("blendable_location", where)
    pins = {"ToEye": node(m, unreal.MaterialExpressionCameraVectorWS, -1600, -400)}
    for y, (name, which) in enumerate((("SeaDepth", unreal.SceneTextureId.PPI_SCENE_DEPTH), ("SeaPaint", unreal.SceneTextureId.PPI_BASE_COLOR),
                                       ("SeaFacing", unreal.SceneTextureId.PPI_WORLD_NORMAL), ("SeaRough", unreal.SceneTextureId.PPI_ROUGHNESS))):
        pins[name] = (node(m, unreal.MaterialExpressionSceneTexture, -1600, 160 * y, scene_texture_id=which), "Color")
    for k, name in enumerate(SEA_UNDER_NUMBERS):
        pins[name] = (vector(m, name, {"Ahead": (1.0, 0.0, 0.0, 100.0), "Eye": (10.0, 0.0, 85.0, 1.0), "Sun": (0.4, 0.3, 0.86, 1.0), "Murk": (0.07, 0.168, 0.166, 1.15),
                                       "Takes": (0.06, 0.021, 0.024, 0.7)}.get(name, (0.0, 0.0, 0.0, 0.0)), -2200, 160 * k), "RGBA")
    for k, name in enumerate(SEA_UNDER_PICTURES):
        pins[name] = node(m, unreal.MaterialExpressionTextureObjectParameter, -2600, 200 * k, parameter_name=name, texture=stand_in(True), sampler_type=sampler_for(stand_in(True)))
    water = custom(m, -600, 0, "UnderTheSea", _sea_under_text(), pins, ())
    to_property(water, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


def build_sea_under_or_tell():
    """M_SeaUnder is the view under the water's alone (the row "seaunder"), and without it the view keeps November's green fog
    (Battle/SeaUnder.cpp): whatever goes wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_sea_under()
    except Exception:
        unreal.log_error("Theater Command: M_SeaUnder was not built (the view under the water keeps its green fog):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_SeaUnder"):
                eal.delete_asset(f"{MATERIALS}/M_SeaUnder")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_SeaUnder could not be removed:\n" + traceback.format_exc())


def _sea_foam_texts():
    """The text of M_SeaFoam's Custom node, and of the one that tears M_StageSea's whitecaps near the eye (Battle/SeaFoamInk.inl)."""
    ink = _sea_ink("SeaFoamInk.inl")
    foam = ink + """
// (the glue: one point of the ships' foam; the board's east and north are the world's Y and X)
SeaFoamFns Foams;
float2 FoamAt = float2(FoamPlace.y, FoamPlace.x) + FoamAside;
float FoamHides = 0.0f;
float3 FoamLight = Foams.Lay(FoamAt, ddx(FoamAt), ddy(FoamAt), float4(FoamMark.x, FoamMark.y, FoamMark.z, FoamMuch), FoamTold, FoamWhite, FoamSky, FoamDeep, Lace, LaceSampler, FoamHides);
FoamHid = FoamHides;
return FoamLight;
"""
    caps = ink + """
// (the glue: one point of the stage's sea; CapHow is 0 in every scene but the fleet's, and far off, and then nothing is read)
SeaFoamFns Foams;
float2 CapAt = float2(CapPlace.y, CapPlace.x);
return Foams.Capped(CapAt, ddx(CapAt), ddy(CapAt), CapHead, CapTail, CapHow, CapCrisp, Lace, LaceSampler);
"""
    return foam, caps


def lace_picture(m, x, y):
    """The sea foam's lace, which the game paints when it starts (FleetSwell::MakeLace), for a Custom node to read."""
    return node(m, unreal.MaterialExpressionTextureObjectParameter, x, y, parameter_name="Lace", texture=stand_in(True), sampler_type=sampler_for(stand_in(True)))


def sea_metres(m, position, units, x, y):
    """Where a point of the sea lies, metres north and east, as plain numbers for a Custom node: the world's own hold more
    places than it takes (as build_land_surface's rows); right for 65 km round, to a centimetre."""
    metres = over(m, node_from(m, unreal.MaterialExpressionComponentMask, position, x, y, r=True, g=True, b=False, a=False), units, x + 150, y)
    part = one_in(m, unreal.MaterialExpressionFrac, plus(m, times(m, metres, 1.0 / 131072.0, x + 300, y), 0.5, x + 450, y), x + 600, y)
    return times(m, plus(m, part, -0.5, x + 750, y), 131072.0, x + 900, y)


def build_sea_foam():
    """THE SHIPS' FOAM ON THE STAGE'S SEA (the row "seafoam"; the owner, 23 December 2026: "lets make the water more real";
    Battle/SeaFoam.h).

    The sheet's points say how much fresh foam lies there (red), how much old (green) and how much of a wave's own water shows
    (blue), all of it by the alpha; their texture coordinate, how much of the sky that water gives back to the eye and how the
    sun falls on the foam; the second one, how far aside of itself the foam that lies there belongs, metres east and north
    (SeaFoam::Point's Aside: on a wave's steep face the pattern would else be drawn out into bristles). One Custom node tears
    the foam into rafts of bubbles, holes and threads by the place on the sea ("Lace"), so that it lies still on the water while
    the ship goes on. "SkyLight" is the light the stage's sea mirrors, "Deep"
    the water's own dark; "Brightness" the unlit inks' share of the day's light, as M_Wake's."""
    O = unreal.CustomMaterialOutputType
    m = new_material("M_SeaFoam")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    white = times(m, vector(m, "Foam", (0.6, 0.66, 0.68, 1.0), -1500, 500), scalar(m, "Brightness", 1.0, -1500, 650), -1250, 550)
    colour = node(m, unreal.MaterialExpressionVertexColor, -1500, 200)
    pins = {"FoamPlace": sea_metres(m, node(m, unreal.MaterialExpressionWorldPosition, -2700, 0), scalar(m, "UnitsPerMetre", 100.0, -2700, 100), -2500, 0),
            "FoamMark": colour, "FoamMuch": (colour, "A"),
            "FoamAside": node(m, unreal.MaterialExpressionTextureCoordinate, -1500, 100, coordinate_index=1),
            "FoamTold": node(m, unreal.MaterialExpressionTextureCoordinate, -1500, 350, coordinate_index=0),
            "FoamWhite": white, "FoamSky": vector(m, "SkyLight", (0.57, 0.62, 0.71, 1.0), -1500, 750), "FoamDeep": vector(m, "Deep", (0.004, 0.011, 0.016, 1.0), -1500, 900),
            "Lace": lace_picture(m, -1500, 1050)}
    foam = custom(m, -900, 200, "SeaFoam", _sea_foam_texts()[0], pins, (("FoamHid", O.CMOT_FLOAT1),))
    to_property(foam, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(foam, "FoamHid", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def _hull_wash_text():
    """The text of M_HullWash's Custom node (Battle/HullWashInk.inl)."""
    return _sea_ink("HullWashInk.inl") + """
// (the glue: one point of the water on a ship's plating. WashFlow: metres aft along her and up the thrown water's own pattern;
// WashPlate.x: metres up her plates; WashRan: how far the pattern has run aft by now)
HullWashFns Washes;
float2 WashFlows = float2(WashFlow.x - WashRan, WashFlow.y);
float2 WashPlates = float2(WashFlow.x, WashPlate.x);
float WashHides = 0.0f;
float3 WashLight = Washes.Lay(WashFlows, ddx(WashFlow), ddy(WashFlow), WashPlates, ddx(WashPlates), ddy(WashPlates), float4(WashMark.x, WashMark.y, WashMark.z, WashMuch), WashTold, WashWhite, WashSky, WashDeep, Lace, LaceSampler, WashHides);
WashHid = WashHides;
return WashLight;
"""


def build_hull_wash():
    """THE WATER ON A SHIP'S PLATING (the row "hullsea"; the owner, 25 December 2026: "Make the waves dynamic hitting the
    hull"; Battle/HullWash.h).

    A thin sheet on each near ship's sides. Its points say how much water thrown up along her lies there (red), how much runs off
    her in streaks (green) and how much clear water stands on her paint (blue); their texture coordinates, where they lie on her
    (metres aft, up the thrown water's pattern, up her plates) and the light on them (the sky the water gives back, how the sun
    falls on the foam). One Custom node tears it by those places ("Lace", the sea foam's own picture). "Ran" is how far the thrown
    water's pattern has run aft along her, of the game's making each frame; "SkyLight", "Deep", "Foam" and "Brightness" are
    M_SeaFoam's."""
    O = unreal.CustomMaterialOutputType
    m = new_material("M_HullWash")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    white = times(m, vector(m, "Foam", (0.6, 0.66, 0.68, 1.0), -1500, 500), scalar(m, "Brightness", 1.0, -1500, 650), -1250, 550)
    colour = node(m, unreal.MaterialExpressionVertexColor, -1500, 200)
    pins = {"WashFlow": node(m, unreal.MaterialExpressionTextureCoordinate, -1500, 0, coordinate_index=0),
            "WashPlate": node(m, unreal.MaterialExpressionTextureCoordinate, -1500, 100, coordinate_index=2),
            "WashRan": scalar(m, "Ran", 0.0, -1500, 420),
            "WashMark": colour, "WashMuch": (colour, "A"),
            "WashTold": node(m, unreal.MaterialExpressionTextureCoordinate, -1500, 350, coordinate_index=1),
            "WashWhite": white, "WashSky": vector(m, "SkyLight", (0.57, 0.62, 0.71, 1.0), -1500, 750), "WashDeep": vector(m, "Deep", (0.004, 0.011, 0.016, 1.0), -1500, 900),
            "Lace": lace_picture(m, -1500, 1050)}
    wash = custom(m, -900, 200, "HullWash", _hull_wash_text(), pins, (("WashHid", O.CMOT_FLOAT1),))
    to_property(wash, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(wash, "WashHid", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def _sea_oil_text():
    """The text of M_SeaOil's Custom node (Battle/SeaOilInk.inl)."""
    return _sea_ink("SeaOilInk.inl") + """
// (the glue: one point of the ships' oil; the board's east and north are the world's Y and X)
SeaOilFns Oils;
float2 OilAt = float2(OilPlace.y, OilPlace.x);
// (the sea's six readings, each a way in the world over its length in the world's units: a metre of the board)
float4 OilWave0 = float4(OilSwellA.y * OilUnits, OilSwellA.x * OilUnits, OilSwellA.z, OilSwellA.w);
float4 OilWave1 = float4(OilSwellB.y * OilUnits, OilSwellB.x * OilUnits, OilSwellB.z, OilSwellB.w);
float4 OilWave2 = float4(OilChopA.y * OilUnits, OilChopA.x * OilUnits, OilChopA.z, OilChopA.w);
float4 OilWave3 = float4(OilChopB.y * OilUnits, OilChopB.x * OilUnits, OilChopB.z, OilChopB.w);
float4 OilWave4 = float4(OilRippleA.y * OilUnits, OilRippleA.x * OilUnits, OilRippleA.z, OilRippleA.w);
float4 OilWave5 = float4(OilRippleB.y * OilUnits, OilRippleB.x * OilUnits, OilRippleB.z, OilRippleB.w);
float4 OilTilts = float4(OilSkyTilt.x, OilSkyTilt.y, max(OilBend.x, 0.001f), lerp(1.0f, OilBend.y, saturate(OilFar.x / max(OilFar.y, 1.0f))));
float OilHides = 0.0f;
float3 OilLight = Oils.Lay(OilAt, ddx(OilAt), ddy(OilAt), float4(OilMark.x, OilMark.y, OilMark.z, OilMuch), float3(OilEye.y, OilEye.x, OilEye.z), OilSun, OilWind, OilNow, OilSky, OilHigh, OilGlare, OilTilts, OilWave0, OilWave1, OilWave2, OilWave3, OilWave4, OilWave5, Lace, LaceSampler, Ripples, RipplesSampler, OilHides);
OilHid = OilHides;
return OilLight;
"""


def build_sea_oil():
    """SHIPS' OIL ON THE STAGE'S SEA (the row "seaoil"; the owner, 25 December 2026, of ships going down: "Or oil slicks";
    Battle/SeaOil.h).

    The sheet's points say how much thick oil lies there (red), how much of the thin sheen round it (green) and how long it
    has lain (blue), all of it by the alpha. One Custom node tears it down the wind by the place on the sea ("Lace", the foam's
    own picture) and lets the sea's waves run on through it: "Ripples", the six vectors that read it, the sky they mirror
    ("SkyColour" at the horizon, "SkyHigh" above) and how they fold far off are M_StageSea's, by its names, and the game copies
    them over (AAirStage::SameWaves). The sun lies on it by "ToSun" (the board's east, north and up) and "Brightness" (the unlit
    inks' share of the day's light). "Wind" is the way it blows (east, north) and how hard (1: eight metres a second)."""
    O = unreal.CustomMaterialOutputType
    m = new_material("M_SeaOil")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    colour = node(m, unreal.MaterialExpressionVertexColor, -1500, 200)
    glare = times(m, vector(m, "Glare", (1.0, 0.93, 0.82, 1.0), -1500, 500), scalar(m, "Brightness", 1.0, -1500, 650), -1250, 550)
    units = scalar(m, "UnitsPerMetre", 100.0, -2700, 100)
    # (numbers that draw a quiet sheet in the editor's own preview; the game sets every one)
    wave = lambda name, y: (vector(m, name, (0.0001, 0.0, 0.0, 0.0), -2100, y), "RGBA")
    pins = {"OilPlace": sea_metres(m, node(m, unreal.MaterialExpressionWorldPosition, -2700, 0), units, -2500, 0), "OilUnits": units,
            "OilMark": colour, "OilMuch": (colour, "A"),
            "OilEye": node(m, unreal.MaterialExpressionCameraVectorWS, -1500, 350),
            "OilSun": vector(m, "ToSun", (0.5, 0.5, 0.7, 1.0), -1500, 750), "OilWind": vector(m, "Wind", (1.0, 0.0, 1.0, 1.0), -1500, 900),
            "OilNow": node(m, unreal.MaterialExpressionTime, -1500, 1050),
            "OilSky": vector(m, "SkyColour", (0.57, 0.62, 0.71, 1.0), -1500, 1150), "OilHigh": vector(m, "SkyHigh", (0.10, 0.12, 0.16, 1.0), -1500, 1250), "OilGlare": glare,
            "OilSkyTilt": pair(m, scalar(m, "SkyTilt", 0.1, -2300, 1500), scalar(m, "SkyTiltFall", 0.1, -2300, 1600), -2100, 1500),
            "OilBend": pair(m, scalar(m, "SkyBend", 0.105, -2300, 1700), scalar(m, "FarLean", 0.2, -2300, 1800), -2100, 1700),
            "OilFar": pair(m, node(m, unreal.MaterialExpressionPixelDepth, -2300, 1900), scalar(m, "FarDepth", 350000.0, -2300, 2000), -2100, 1900),
            "OilSwellA": wave("SwellA", 2100), "OilSwellB": wave("SwellB", 2250), "OilChopA": wave("ChopA", 2400), "OilChopB": wave("ChopB", 2550),
            "OilRippleA": wave("RippleA", 2700), "OilRippleB": wave("RippleB", 2850),
            "Lace": lace_picture(m, -1500, 1300),
            "Ripples": node(m, unreal.MaterialExpressionTextureObjectParameter, -1500, 1450, parameter_name="Ripples", texture=stand_in(True), sampler_type=sampler_for(stand_in(True)))}
    oil = custom(m, -900, 200, "SeaOil", _sea_oil_text(), pins, (("OilHid", O.CMOT_FLOAT1),))
    to_property(oil, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(oil, "OilHid", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


SHIP_SCARS = 12  # (ShipScarCore::Most: the marks of hits a ship can carry at once)


def _ship_steel_text():
    """The text of M_ShipSteel's Custom node: Battle/ShipGritInk.inl, ShipPlateInk.inl and ShipSeaInk.inl, their words for what they
    hand back turned into the shader's, and what gives them one point of one ship."""
    import re
    ink = re.sub(r"SG_OUT\((\w+)\)", r"out \1", _battle_text("ShipGritInk.inl") + _battle_text("ShipPlateInk.inl") + _battle_text("ShipSeaInk.inl"))
    left = re.search(r"SG_\w+.{0,40}", ink)
    if left:
        raise RuntimeError("Battle/ShipGritInk.inl, ShipPlateInk.inl or ShipSeaInk.inl holds a word that build_ship_steel does not know: " + left.group(0))
    return ink + """
// (the glue: one point of one ship. SgMark is ShipGritCore::MarkOf's: her piece's number over the point's kind, and how high
// the piece's own middle stands. The game's ships lie with their bows toward -X and their right hands at -Y.)
ShipGritFns Grit;
float SgPiece = floor((SgMark.x + 0.5f) / 16.0f);
float SgKind = SgMark.x - 16.0f * SgPiece;
float3 SgHere = float3(-SgPlace.x, -SgPlace.y, SgPlace.z) / SgUnits + float3(0.0f, 0.0f, SgMark.y);
float3 SgAt = SgHere + float3(SgPiece * 5.3f, 0.0f, 0.0f);
float3 SgFace = float3(-SgFacing.x, -SgFacing.y, SgFacing.z);
SgFace = SgFace / max(length(SgFace), 0.0001f);
float SgPixel = max(length(ddx(SgWhere)), length(ddy(SgWhere))) / SgUnits;
float3 SgEnd;
float3 SgBend;
float3 SgOut = Grit.Steel(SgAt, SgFace, pow(max(SgMesh.xyz, 0.0f), 2.2f), SgKind, SgPixel, SgHer, SgStrong, SgEnd, SgBend);
// (how she is plated, on clean paint: the row "shipplates", none by itself; asked how fine a point of the picture is along each
// of her own three ways, since her side is mostly seen aslant and a lap along it shows long after a joint across it has gone)
float3 SgRight = ddx(SgPlace) / SgUnits;
float3 SgDown = ddy(SgPlace) / SgUnits;
if (SgPlates.x > 0.0f && SgPixel < 12.0f)
{
ShipPlateFns SgPlating;
SgOut = SgPlating.Plated(SgAt, SgFace, max(sqrt(SgRight * SgRight + SgDown * SgDown), 0.1f * SgPixel), SgOut, SgKind, SgPiece, SgHer, SgPlates.x, SgPlates.y, SgPlates.z, SgPlates.w,
	SgStrakes.x, SgStrakes.y, SgStrakes.z, SgStrakes.w, SgEnd, SgBend);
}
float3 SgLeant = SgFace + SgBend;
SgLeant = SgLeant / max(length(SgLeant), 0.0001f);
SteelFacing = float3(-SgLeant.x, -SgLeant.y, SgLeant.z);
SteelFinish = SgEnd;
// (the sea's light on her side and the wet along her waterline: the row "shipsealight", none where half her length is nought)
float3 SgSent = float3(0.0f, 0.0f, 0.0f);
if (SgSeaLong > 0.0f && SgKind > 0.5f && SgPixel < 0.30f)
{
ShipSeaFns SgSea;
float SgBy = SgSea.Near(SgPixel);
float3 SgSun = float3(-SgSeaSun.x, -SgSeaSun.y, SgSeaSun.z);
SgSun = SgSun / max(length(SgSun), 0.0001f);
SgLeant = float3(-SteelFacing.x, -SteelFacing.y, SteelFacing.z);
SgOut = SgSea.Soaked(SgOut, SgBy * SgSea.Wet(SgHere, SgKind, SgSeaLong, SgNow, SgPixel), SteelFinish, SgEnd);
SteelFinish = SgEnd;
SgSent = SgSeaLight.xyz * (SgBy * SgSea.Thrown(SgHere, SgLeant, SgSun, SgKind, SgSeaGlow.w, SgSeaLight.w, SgNow, SgPixel))
	+ SgSeaGlow.xyz * (SgBy * SgSea.Glows(SgHere, SgLeant, SgKind, SgSeaGlow.w, SgSeaLight.w));
}
// (the marks of the hits she has taken, from the first pin on; a ship not hit yet has none and costs one question)
if (SgScar0.w >= 0.0f)
{
float3 SgMet = float3(0.0f, 0.0f, 1000.0f);
""" + "".join(f"SgMet = Grit.Struck(SgHere, SgFace, SgPiece, SgScar{k}.xyz, SgScar{k}.w, SgMet);\n" for k in range(SHIP_SCARS)) + """float3 SgLast;
SgOut = Grit.Scarred(SgHere, SgFace, SgOut, SgKind, SgPixel, SgMet, SgEnd, SgLast);
SteelFinish = SgLast;
}
SteelGlow = SgOut * SgSent;
return SgOut;
"""


def build_ship_steel():
    """THE SHIPS' STEEL WORN BY THE SEA (release 2, the row "shipgrit"; the owner, 23 December 2026: "remember i want it to be
    gritty and dark not pristine"; Battle/ShipGritInk.inl, Battle/ShipGritCore.h).

    A finer ship's points give her paint, as a picture file keeps it, and in the first texture coordinate what each is
    painted as (Battle/ShipFineMesh). One Custom node lays on it, for each pixel, what no point is near enough to another to
    hold: plates and seams, rust, grime, salt, wet and a deck's planks, by where the pixel lies on her at rest, so that it
    goes with her and with each turret as it turns. No picture is read. "Her" (0 to 8) is her own chance and "Strong" (0 to 1)
    how worn she is; C++ makes one instance a ship. "Scar_0" to "Scar_11" are the
    marks of the hits she has taken (the row "shipscars", Battle/ShipScarCore.h), none by themselves. "Plates" and "Strakes" are
    how she is plated (the row "shipplates", Battle/ShipPlateInk.inl, Battle/ShipPlateCore.h), nothing by themselves. "SeaLong"
    (half her length), "SeaSun", "SeaLight" and "SeaGlow" are the sea's light on her side and the wet along her waterline (the
    row "shipsealight", Battle/ShipSeaInk.inl, Battle/ShipSeaCore.h), none while SeaLong is nought. The
    cloud's painter (Tools/ship_grit/look.cpp) compiles the same text."""
    O = unreal.CustomMaterialOutputType
    m = new_material("M_ShipSteel")
    m.set_editor_property("tangent_space_normal", False)  # (her facing is given in the world)
    own = node(m, unreal.MaterialExpressionTransformPosition, -1900, 200,
               transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
               transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    connect(node(m, unreal.MaterialExpressionWorldPosition, -2200, 200), "", own, "")
    facing = node(m, unreal.MaterialExpressionTransform, -1900, 350,
                  transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                  transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    connect(node(m, unreal.MaterialExpressionVertexNormalWS, -2200, 350), "", facing, "")
    where = node(m, unreal.MaterialExpressionWorldPosition, -1900, 500)
    where.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    pins = {"SgMesh": node(m, unreal.MaterialExpressionVertexColor, -1900, 0), "SgPlace": own, "SgFacing": facing, "SgWhere": where,
            "SgMark": node(m, unreal.MaterialExpressionTextureCoordinate, -1900, 650, coordinate_index=0),
            "SgHer": scalar(m, "Her", 0.37, -1900, 800), "SgStrong": scalar(m, "Strong", 1.0, -1900, 900), "SgUnits": scalar(m, "UnitsPerMetre", 100.0, -1900, 1000)}
    # (all four of a vector's numbers from its RGBA pin: its first, RGB, holds three)
    pins.update({"SgPlates": (vector(m, "Plates", (0.0, 0.0, 100.0, 0.3), -2300, 800), "RGBA"), "SgStrakes": (vector(m, "Strakes", (1.8, 0.17, 1.62, 0.17), -2300, 950), "RGBA")})
    # (the way to the sun is given in the world and asked for in her own frame, as her facing is)
    sun = node(m, unreal.MaterialExpressionTransform, -2000, 1100,
               transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
               transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    connect(vector(m, "SeaSun", (0.5, 0.5, 0.7, 0.0), -2300, 1100), "", sun, "")
    pins.update({"SgSeaSun": sun, "SgSeaLong": scalar(m, "SeaLong", 0.0, -2300, 1250), "SgNow": node(m, unreal.MaterialExpressionTime, -2300, 1350),
                 "SgSeaLight": (vector(m, "SeaLight", (0.0, 0.0, 0.0, 6.0), -2300, 1450), "RGBA"), "SgSeaGlow": (vector(m, "SeaGlow", (0.0, 0.0, 0.0, 10.0), -2300, 1600), "RGBA")})
    pins.update({f"SgScar{k}": (vector(m, f"Scar_{k}", (0.0, 0.0, 0.0, -1.0), -1900, 1100 + 100 * k), "RGBA") for k in range(SHIP_SCARS)})
    steel = custom(m, -1200, 200, "ShipSteel", _ship_steel_text(), pins, (("SteelFacing", O.CMOT_FLOAT3), ("SteelFinish", O.CMOT_FLOAT3), ("SteelGlow", O.CMOT_FLOAT3)))
    to_property(steel, "", unreal.MaterialProperty.MP_BASE_COLOR)
    to_property(steel, "SteelGlow", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    leant = node(m, unreal.MaterialExpressionTransform, -700, 400,
                 transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    connect(steel, "SteelFacing", leant, "")
    to_property(leant, "", unreal.MaterialProperty.MP_NORMAL)
    for k, of in enumerate((unreal.MaterialProperty.MP_ROUGHNESS, unreal.MaterialProperty.MP_SPECULAR)):
        one = node(m, unreal.MaterialExpressionComponentMask, -700, 550 + 120 * k, r=k == 0, g=k == 1, b=False, a=False)
        connect(steel, "SteelFinish", one, "")
        to_property(one, "", of)
    finish(m)


def build_ship_steel_or_tell():
    """M_ShipSteel is the sea battle's finer ships' alone (the rows "shipgrit" and "shipscars"), and without it they keep their
    plain steel (AAirStage::SetFineShips): whatever goes wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_ship_steel()
    except Exception:
        unreal.log_error("Theater Command: M_ShipSteel was not built (the ships keep their plain steel):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_ShipSteel"):
                eal.delete_asset(f"{MATERIALS}/M_ShipSteel")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_ShipSteel could not be removed:\n" + traceback.format_exc())


ARMOUR_TEXTURES = "/Game/Campaign/Textures/Armour"


def armour_textures():
    """The ground battle's vehicles' own sheets (Content/Models/Battle/Skin/T_Armour_<model>.png, made from each model's
    shape by Tools/land_armour: red how near a proud edge, green how open to the light, blue what runs down onto it, alpha
    how well it holds dirt) and the two pictures that repeat over them all (Tools/land_armour/T_ArmourSteel.png and
    T_ArmourMud.png). Plain numbers, kept as BC7, always whole: a mesh made as the game runs tells the streamer nothing of
    how close it is seen, and a battle holds only its own vehicles' sheets (1.4 MB each, 5.6 for the largest). Returns one
    sheet, as a stand-in in the ink, the steel and the mud."""
    import glob
    import os
    project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
    sources = sorted(glob.glob(os.path.join(project, "Content", "Models", "Battle", "Skin", "T_Armour_*.png")))
    tiles = [os.path.join(project, "Tools", "land_armour", f"T_Armour{tile}.png") for tile in ("Steel", "Mud")]
    missing = [tile for tile in tiles if not os.path.isfile(tile)]
    if not sources or missing:
        raise RuntimeError(f"the vehicles' pictures are not there: {len(sources)} sheets, missing {missing}")
    tasks = []
    for source in sources + tiles:
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", source)
        task.set_editor_property("destination_path", ARMOUR_TEXTURES)
        task.set_editor_property("destination_name", os.path.splitext(os.path.basename(source))[0])
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        tasks.append(task)
    asset_tools.import_asset_tasks(tasks)
    found = []
    for source in sources + tiles:
        name = os.path.splitext(os.path.basename(source))[0]
        texture = unreal.load_asset(f"{ARMOUR_TEXTURES}/{name}")
        if texture is None:
            raise RuntimeError(f"{ARMOUR_TEXTURES}/{name} was not imported")
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        texture.set_editor_property("never_stream", True)
        eal.save_asset(texture.get_path_name(), only_if_is_dirty=False)
        found.append(texture)
    unreal.log(f"Theater Command: wrote {len(found)} pictures to {ARMOUR_TEXTURES}")
    return found[0], found[-2], found[-1]


# What M_LandFarArmour does otherwise than M_LandArmour in the glue of build_land_armour: who she is, what lies at the pixel,
# and what comes out. (Tools/land_armour/armour_picture.cpp has the same in C++, its "worn" cars.)
LAND_FAR_ARMOUR_WHO = """// (who she is: her line of the table)
int LaLine = int(LaNumber + 0.5f) % 512;
float4 LaMine = LaWho.Load(int3(0, LaLine, 0));
float4 LaAlso = LaWho.Load(int3(1, LaLine, 0));
float4 LaShift = LaWho.Load(int3(2, LaLine, 0));
"""
LAND_FAR_ARMOUR_OWN = """// (what her far shape has flattened, off her own three pictures, or, with no place on them, the point's own paint; the
// stuff is read whole, never blended, from the copy the engine would read)
float4 LaCoat = float4(LaMesh.xyz, LaSoot.x);
float4 LaOwn = float4(0.0f, min(LaKept * 2.0f, 1.0f), 0.0f, 0.0f);
float LaKind = floor(LaUp.y + 0.5f);
float3 LaStands = LaN;
float2 LaAt = LaSpot * 0.5f + 0.5f;
float2 LaAtX = ddx(LaAt);
float2 LaAtY = ddy(LaAt);
float3 LaWhereX = ddx(LaWhere);
float3 LaWhereY = ddy(LaWhere);
if (LaKept > 0.75f)
{
	float LaGrade = exp2(LaBias);
	LaCoat = LaPaint.SampleGrad(LaPaintSampler, LaAt, LaAtX * LaGrade, LaAtY * LaGrade);
	LaOwn = LaDirt.SampleGrad(LaDirtSampler, LaAt, LaAtX * LaGrade, LaAtY * LaGrade);
	float3 LaBent = (LaTurned.SampleGrad(LaTurnedSampler, LaAt, LaAtX * LaGrade, LaAtY * LaGrade).xyz - 0.5f) * 5.0f;
	float LaStep = max(length(LaAtX), length(LaAtY)) * LaWide * LaGrade;
	int LaCopy = int(clamp(log2(max(LaStep, 0.000001f)) + 0.5f, 0.0f, floor(log2(LaWide) + 0.001f)));
	int LaSpots = max(int(LaWide + 0.5f) >> LaCopy, 1);
	int2 LaCell = clamp(int2(floor(LaAt * float(LaSpots))), int2(0, 0), int2(LaSpots - 1, LaSpots - 1));
	LaKind = floor(LaTurned.Load(int3(LaCell, LaCopy)).w * 255.0f + 0.5f);
	LaStands = Armour.Facing(LaN, LaWhereX, LaWhereY, LaRestX * LaUnits, LaRestY * LaUnits, LaBent);
}
float LaBurn = saturate(LaBurns.x * LaBurnt);
float3 LaTo = lerp(LaBurntAll.xyz, float3(LaBurns.y, LaBurnsTo.x, LaBurnsTo.y), LaByPoint);
"""
LAND_FAR_ARMOUR_OUT = """FLandArmourSpot LaOut = Armour.Skin(pow(max(lerp(LaCoat.xyz, LaTo, LaBurn), 0.0f), 2.2f), LaKind, LaSoot.y, LaStands.z, LaOwn,
	LaSteelA * LaOne + LaSteelB * LaTwo, LaSteelLean, LaMudA * LaOne + LaMudB * LaTwo, LaMudLean, LaStreak, LaScrape, LaBroad,
	LaMine, LaAlso, LaSoil.xyz, saturate(LaCoat.w), LaRain * 0.8f, LaSnow, LaBurn, Armour.AwayOf(length(LaWhere) / LaUnits));
ArmourNormal = Armour.Facing(LaStands, LaWhereX, LaWhereY, LaRestX * LaUnits, LaRestY * LaUnits, LaOut.Slope);
ArmourFinish = float4(max(LaOut.Rough, LaRoughLeast), LaOut.Metal, min(LaOut.Shine, LaShineMost), LaOut.Shade);
return LaOut.Colour * LaTint.xyz * (1.0f + saturate(ArmourNormal.z) * LaTop);
"""


def build_land_armour(name="M_LandArmour", far=False):
    """THE TANKS, LORRIES AND GUNS AS THE WAR LEAVES THEM (release 2, the row "armourskin"; Brian, 23 December 2026: "can we
    make the tanks and vechicles upleveled in graphics now too?"; Battle/LandArmourSkin.h, Battle/LandArmourInk.h).

    A near body's points give her clean coat (as a picture file keeps it; in the alpha, how much of it the fire has left),
    and in four texture coordinates where each point lies on her model's sheet, where it lies on her at rest, what stuff it
    is and how sooty and how high it is (LandArmour::Points). One Custom node runs Battle/LandArmourSkin.inl for each
    pixel: worn paint, chips, rust, streaks, soot, dust and mud, by her sheet ("ArmourSheet") and two pictures that repeat
    ("ArmourSteel", "ArmourMud"), laid on her from the two sides a plate faces most, nine readings in all. "ArmourMine",
    "ArmourAlso" and "ArmourShift" are who she is, no two alike; "Soil", "Rain" and "Snow" the field's. C++ makes one
    instance a vehicle. The cloud's painter (Tools/land_armour/armour_picture.cpp, SkinAt) has this glue in C++: keep the
    two alike.

    With far, M_LandFarArmour (the row "farworn", 25 December 2026; Battle/LandCrowd, LandArmourInk::FarInkFor), the same
    paint on her plain far shape past the hand-over, one instance a model, drawn as instances. What is flattened on that
    shape comes off three pictures of her own, "FarWide" spots wide: "FarPaint", her clean paint in her camouflage and
    her soot; "FarDirt", what the near sheet says there; "FarLean", how her near shape leans there (five times what is over
    a half) and, in the last number, never blended, what stuff it is. A point whose alpha is not over three quarters has no
    place on them: its paint is its own and its alpha, doubled, how open it lies. Who she is stands in "ArmourWho", a line a
    vehicle, her line her instance's custom number 1; how far she has burnt is custom number 0, as in M_LandSteel, whose
    first two texture coordinates it has too. "Specular", "Roughness" and "Tint" are the general's view's: the most she may
    shine, the least she is rough, and a tint."""
    O = unreal.CustomMaterialOutputType
    if far:
        # (M_LandArmour's pictures as they lie in the game: not one of them brought in again for this)
        kept = [unreal.load_asset(f"{ARMOUR_TEXTURES}/{tile}") for tile in ("T_ArmourSteel", "T_ArmourMud")]
        sheet, steel, mud = (kept[0], *kept) if None not in kept else armour_textures()
    else:
        sheet, steel, mud = armour_textures()
    m = new_material(name)
    m.set_editor_property("tangent_space_normal", False)  # (her facing is given in the world)
    if far:
        m.set_editor_property("used_with_instanced_static_meshes", True)
    colour = node(m, unreal.MaterialExpressionVertexColor, -2400, 0)
    pins = {"LaMesh": colour, "LaKept": (colour, "A"), "LaFacing": node(m, unreal.MaterialExpressionVertexNormalWS, -2400, 200)}
    where = node(m, unreal.MaterialExpressionWorldPosition, -2400, 300)
    where.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    pins["LaWhere"] = where
    for k, pin in enumerate(("LaSpot", "LaAhead", "LaUp", "LaSoot")):
        pins[pin] = node(m, unreal.MaterialExpressionTextureCoordinate, -2400, 400 + 100 * k, coordinate_index=k + (2 if far else 0))
    hers = (("LaPaint", "FarPaint", sheet), ("LaDirt", "FarDirt", sheet), ("LaTurned", "FarLean", sheet), ("LaWho", "ArmourWho", sheet)) if far else (("LaSheet", "ArmourSheet", sheet),)
    for k, (pin, parameter, texture) in enumerate(hers + (("LaSteel", "ArmourSteel", steel), ("LaMud", "ArmourMud", mud))):
        pins[pin] = node(m, unreal.MaterialExpressionTextureObjectParameter, -2400, 850 + 250 * k, parameter_name=parameter, texture=texture, sampler_type=sampler_for(texture))
    who = (("LaMine", "ArmourMine", (0.8, 0.6, 0.4, 0.5)), ("LaAlso", "ArmourAlso", (0.4, 0.5, 0.4, 1.0)), ("LaShift", "ArmourShift", (0.0, 0.0, 0.0, 0.0)))
    if far:
        who = (("LaBurntAll", "BurntColour", (38.0 / 255.0, 33.0 / 255.0, 29.0 / 255.0, 1.0)), ("LaTint", "Tint", (1.0, 1.0, 1.0, 1.0)))
    for k, (pin, parameter, value) in enumerate(who + (("LaSoil", "Soil", (0.105, 0.080, 0.050, 1.0)),)):
        pins[pin] = vector(m, parameter, value, -2000, 400 + 150 * k)
    numbers = (("LaRain", "Rain", 0.0), ("LaSnow", "Snow", 0.0), ("LaTop", "TopLight", 0.08), ("LaUnits", "UnitsPerMetre", 100.0))
    if far:
        for k, pin in enumerate(("LaBurns", "LaBurnsTo")):
            pins[pin] = node(m, unreal.MaterialExpressionTextureCoordinate, -2400, 2400 + 100 * k, coordinate_index=k)
        for k, pin in enumerate(("LaBurnt", "LaNumber")):
            pins[pin] = node(m, unreal.MaterialExpressionPerInstanceCustomData, -2400, 2600 + 100 * k, data_index=k)
        numbers += (("LaWide", "FarWide", 8.0), ("LaByPoint", "BurntByPoint", 0.0), ("LaShineMost", "Specular", 1.0), ("LaRoughLeast", "Roughness", 0.0))
    else:
        # (a vector parameter's own pin gives three of its four numbers: the fourth by its alpha)
        pins["LaMine4"], pins["LaAlso4"] = (pins["LaMine"], "A"), (pins["LaAlso"], "A")
    for k, (pin, parameter, value) in enumerate(numbers):
        pins[pin] = scalar(m, parameter, value, -2000, 1050 + 100 * k)
    text = _battle_text("LandArmourSkin.inl") + """
// (the glue: one pixel of one vehicle)
FLandArmour Armour;
Armour.Pad = 0.0f;
float LaBias = View.MaterialTextureMipBias;
float3 LaRest = float3(LaAhead.x, LaAhead.y, LaUp.x);
float3 LaRestX = ddx(LaRest);
float3 LaRestY = ddy(LaRest);
float3 LaWay = cross(LaRestX, LaRestY);
LaWay = LaWay / max(length(LaWay), 1e-12f);
float3 LaSides = Armour.Sides(LaWay);
float3 LaN = LaFacing / max(length(LaFacing), 0.0001f);
// (the least of the three ways is put out, so two readings do: the first from her end or her side, the second from above
// or, on a plate that faces no way up, her side)
bool LaEnd = LaSides.x > 0.0f;
bool LaAbove = LaSides.z > 0.0f;
float LaOne = LaEnd ? LaSides.x : LaSides.y;
float LaTwo = 1.0f - LaOne;
float2 LaA = float2(LaEnd ? LaRest.y : LaRest.x, LaRest.z);
float2 LaB = float2(LaRest.x, LaAbove ? LaRest.y : LaRest.z);
float3 LaAcross = LaEnd ? float3(0.0f, 1.0f, 0.0f) : float3(1.0f, 0.0f, 0.0f);
float3 LaOver = LaAbove ? float3(0.0f, 1.0f, 0.0f) : float3(0.0f, 0.0f, 1.0f);
float LaTs = 1.0f / 0.62f;
float LaTm = 1.0f / 1.35f;
float LaTb = 1.0f / 5.3f;
""" + (LAND_FAR_ARMOUR_WHO if far else "") + """float4 LaSteelA = Texture2DSampleBias(LaSteel, LaSteelSampler, LaA * LaTs + LaShift.xy, LaBias);
float4 LaSteelB = Texture2DSampleBias(LaSteel, LaSteelSampler, LaB * LaTs + LaShift.xy, LaBias);
float4 LaMudA = Texture2DSampleBias(LaMud, LaMudSampler, LaA * LaTm + LaShift.yz, LaBias);
float4 LaMudB = Texture2DSampleBias(LaMud, LaMudSampler, LaB * LaTm + LaShift.yz, LaBias);
float LaBroad = Texture2DSampleBias(LaSteel, LaSteelSampler, LaA * LaTb + LaShift.zx, LaBias).w * LaOne
	+ Texture2DSampleBias(LaSteel, LaSteelSampler, LaB * LaTb + LaShift.zx, LaBias).w * LaTwo;
float LaAlong = LaSides.x > LaSides.y ? LaRest.y : LaRest.x;
float LaStreak = Texture2DSampleBias(LaMud, LaMudSampler, float2(LaAlong / 1.15f + LaShift.z, LaRest.z / 2.7f + LaShift.x), LaBias).w;
float LaScrape = Texture2DSampleBias(LaSteel, LaSteelSampler, float2(LaAlong * 0.42f + LaShift.x, LaRest.z * 5.1f + LaShift.y), LaBias).z;
""" + (LAND_FAR_ARMOUR_OWN if far else """float4 LaOwn = Texture2DSampleBias(LaSheet, LaSheetSampler, LaSpot * 0.5f + 0.5f, LaBias);
""") + """float3 LaSteelLean = Armour.Lean(LaSteelA, LaAcross, float3(0.0f, 0.0f, 1.0f)) * LaOne + Armour.Lean(LaSteelB, float3(1.0f, 0.0f, 0.0f), LaOver) * LaTwo;
float3 LaMudLean = Armour.Lean(LaMudA, LaAcross, float3(0.0f, 0.0f, 1.0f)) * LaOne + Armour.Lean(LaMudB, float3(1.0f, 0.0f, 0.0f), LaOver) * LaTwo;
""" + (LAND_FAR_ARMOUR_OUT if far else """FLandArmourSpot LaOut = Armour.Skin(pow(max(LaMesh.xyz, 0.0f), 2.2f), floor(LaUp.y + 0.5f), LaSoot.y, LaN.z, LaOwn,
	LaSteelA * LaOne + LaSteelB * LaTwo, LaSteelLean, LaMudA * LaOne + LaMudB * LaTwo, LaMudLean, LaStreak, LaScrape, LaBroad,
	float4(LaMine.xyz, LaMine4), float4(LaAlso.xyz, LaAlso4), LaSoil.xyz, saturate(LaSoot.x), LaRain * 0.8f, LaSnow, 1.0f - LaKept, Armour.AwayOf(length(LaWhere) / LaUnits));
ArmourNormal = Armour.Facing(LaN, ddx(LaWhere), ddy(LaWhere), LaRestX * LaUnits, LaRestY * LaUnits, LaOut.Slope);
ArmourFinish = float4(LaOut.Rough, LaOut.Metal, LaOut.Shine, LaOut.Shade);
return LaOut.Colour * (1.0f + saturate(ArmourNormal.z) * LaTop);
""")
    pixels = custom(m, -1300, 500, "LandArmourPixels", text, pins, (("ArmourNormal", O.CMOT_FLOAT3), ("ArmourFinish", O.CMOT_FLOAT4)))
    to_property(pixels, "", unreal.MaterialProperty.MP_BASE_COLOR)
    to_property(pixels, "ArmourNormal", unreal.MaterialProperty.MP_NORMAL)
    for k, of in enumerate((unreal.MaterialProperty.MP_ROUGHNESS, unreal.MaterialProperty.MP_METALLIC, unreal.MaterialProperty.MP_SPECULAR, unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)):
        one = node(m, unreal.MaterialExpressionComponentMask, -700, 500 + 120 * k, r=k == 0, g=k == 1, b=k == 2, a=k == 3)
        connect(pixels, "ArmourFinish", one, "")
        to_property(one, "", of)
    finish(m)


def build_land_armour_or_tell():
    """M_LandArmour is the ground battle's tanks', lorries' and guns' alone (the row "armourskin"), and without it they are
    drawn as before (Battle/LandArmourInk.h, Ready): whatever goes wrong in it is told, and the rest of the content is
    built as before."""
    import traceback
    try:
        build_land_armour()
    except Exception:
        unreal.log_error("Theater Command: M_LandArmour was not built (the tanks are drawn as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandArmour"):
                eal.delete_asset(f"{MATERIALS}/M_LandArmour")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandArmour could not be removed:\n" + traceback.format_exc())


def build_land_far_armour_or_tell():
    """M_LandFarArmour is the far tanks', lorries' and guns' alone (the row "farworn"), and without it they are drawn plain
    past the hand-over, as before (Battle/LandArmourInk.h, FarReady): whatever goes wrong in it is told, and the rest of the
    content is built as before."""
    import traceback
    try:
        build_land_armour("M_LandFarArmour", far=True)
    except Exception:
        unreal.log_error("Theater Command: M_LandFarArmour was not built (far tanks are drawn plain, as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandFarArmour"):
                eal.delete_asset(f"{MATERIALS}/M_LandFarArmour")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandFarArmour could not be removed:\n" + traceback.format_exc())


def build_land_leaves_or_tell():
    """M_LandLeaves is the ground battle's alone, and the battle falls back to its solid sprigs without it: whatever goes
    wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_land_leaves()
    except Exception:
        unreal.log_error("Theater Command: M_LandLeaves was not built (the ground battle draws its solid sprigs):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandLeaves"):
                eal.delete_asset(f"{MATERIALS}/M_LandLeaves")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandLeaves could not be removed:\n" + traceback.format_exc())


def build_land_boughs_or_tell():
    """M_LandBoughs is the ground battle's alone, and the battle keeps the trees before it without it (LandBattle's
    LoadInks): whatever goes wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_land_leaves("M_LandBoughs", "T_LandBoughs", edges=True)
    except Exception:
        unreal.log_error("Theater Command: M_LandBoughs was not built (the ground battle keeps its trees as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandBoughs"):
                eal.delete_asset(f"{MATERIALS}/M_LandBoughs")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandBoughs could not be removed:\n" + traceback.format_exc())


def build_land_film_trees_or_tell(name, build):
    """M_LandBoughsFilm and M_LandBark are the ground battle's alone (the row "filmtrees"), and without either of them the
    battle draws its trees on M_LandBoughs, as without the row: whatever goes wrong in one is told, and the rest of the
    content is built as before."""
    import traceback
    try:
        build()
    except Exception:
        unreal.log_error(f"Theater Command: {name} was not built (the ground battle draws its trees as without \"filmtrees\"):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/{name}"):
                eal.delete_asset(f"{MATERIALS}/{name}")
        except Exception:
            unreal.log_error(f"Theater Command: and the half-built {name} could not be removed:\n" + traceback.format_exc())


def clouds_over(m, before, x, y):
    """How far a point of the world lies in a cloud's shadow, 0 (in the sun) to 1, as build_land_cloud_shade says it, its
    numbers' names each with "before" in front: the sun's light function reads it by their own names, and a paint that
    answers the shade (cloud_tone) by "Clouds" and the name."""
    air = air_picture()

    def named(name, default, px, py):
        return (vector if isinstance(default, tuple) else scalar)(m, before + name, default, x + px, y + py)

    where = times(m, node(m, unreal.MaterialExpressionWorldPosition, x, y), 0.01, x + 150, y)
    sun = named("SunWay", (0.3, 0.5, 0.8, 0.0), 0, 200)
    sun_up = node(m, unreal.MaterialExpressionMax, x + 300, y + 300)
    _feed(m, sun_up, "A", (sun, "B"))
    _feed(m, sun_up, "B", 0.15)
    rise = plus(m, named("CloudBase", 900.0, 150, 400), times(m, node_from(m, unreal.MaterialExpressionComponentMask, where, x + 300, y + 450, r=False, g=False, b=True, a=False), -1.0, x + 450, y + 450), x + 600, y + 400)
    climb = over(m, rise, sun_up, x + 750, y + 350)
    sun_flat = node_from(m, unreal.MaterialExpressionComponentMask, sun, x + 300, y + 200, r=True, g=True, b=False, a=False)
    at = plus(m, plus(m, node_from(m, unreal.MaterialExpressionComponentMask, where, x + 300, y, r=True, g=True, b=False, a=False), times(m, sun_flat, climb, x + 900, y + 250), x + 1050, y + 100),
              times(m, node_from(m, unreal.MaterialExpressionComponentMask, named("Drift", (0.0, 0.0, 0.0, 0.0), 750, 550), x + 900, y + 550, r=True, g=True, b=False, a=False), -1.0, x + 1050, y + 550), x + 1200, y + 200)
    anchor = node_from(m, unreal.MaterialExpressionComponentMask, named("Anchor", (0.0, 0.0, 0.0, 0.0), 1200, 650), x + 1350, y + 650, r=True, g=True, b=False, a=False)
    shade = node(m, unreal.MaterialExpressionTextureSample, x + 1650, y + 200, texture=air, sampler_type=sampler_for(air))
    connect(plus(m, over(m, at, named("ShadeSize", 4000.0, 1200, 350), x + 1350, y + 250), anchor, x + 1500, y + 300), "", shade, "UVs")
    # (how far inside, in metres; the edge's blur; the clouds the day's cover keeps)
    inside = times(m, plus(m, (shade, "R"), -0.5, x + 1800, y + 200), times(m, named("Reach", 400.0, 1650, 450), 2.0, x + 1800, y + 450), x + 1950, y + 250)
    feather = named("Feather", 30.0, 1800, 550)
    ramp = one_in(m, unreal.MaterialExpressionSaturate, plus(m, over(m, inside, feather, x + 2100, y + 300), 0.5, x + 2250, y + 300), x + 2400, y + 300)
    smooth = times(m, times(m, ramp, ramp, x + 2550, y + 300), plus(m, 3.0, times(m, ramp, -2.0, x + 2550, y + 450), x + 2700, y + 450), x + 2850, y + 350)
    keep_to = over(m, named("Cover", 0.3, 1800, 700), named("FullCover", 0.41, 1800, 800), x + 1950, y + 750)
    kept = one_in(m, unreal.MaterialExpressionSaturate, times(m, plus(m, keep_to, times(m, (shade, "B"), -1.0, x + 1950, y + 850), x + 2100, y + 800), 255.0, x + 2250, y + 800), x + 2400, y + 800)
    return times(m, smooth, kept, x + 3000, y + 600)


def cloud_tone(m, colour, x, y):
    """A paint under a cloud: times "CloudsTone" where the cloud's shadow lies (clouds_over), nothing changed unless C++ says
    it. The sun's light function can only take light away, and what is left is the sky's, blue: a summer pasture under a
    cloud read as a lake at Vinnitsa (the Mac's stills of 24 December 2026). The light under a real cloud has come through
    and off white clouds, near the sun's own colour, so there the ground gives its green and brown back and less blue."""
    return times(m, colour, lerp(m, 1.0, vector(m, "CloudsTone", (1.0, 1.0, 1.0, 1.0), x + 2850, y + 1000), clouds_over(m, "Clouds", x, y), x + 3150, y + 700), x + 3300, y)


def build_land_cloud_shade():
    """THE CLOUDS' SHADOWS ON THE FIELD (release 2; Brian, 23 November: "can we make the grass, trees, and sky more
    visually realistic and epic?"; the art director's round 1 the same day). The light function on the battle's sun: on
    a fair day the cumulus' shadows lie on the field, on the hedges, the trees, the tanks and the men alike (it takes
    the sun's light away, not the paint), and slide over it as the wind carries the clouds. Its number is the share of
    the sun let through: 1 in the open, "Dark" under a cloud.

    Where a point's sun ray ("SunWay", the way to the sun in the world) meets the clouds' base ("CloudBase", metres of
    the world's height), carried back by the clouds' drift ("Drift", metres in the world's X and Y, the same carry as
    the clouds drawn), T_LandCloudWind is read, "ShadeSize" metres a repeat, moved by "Anchor" (repeats: the C++ lays
    the picture's clear disc over the field's middle at the start). Its red is how far inside a cloud's shadow the point
    is ("Reach" metres either side of 0.5; make_sky_textures.py), so the edge is blurred over "Feather" metres the
    same all round every cloud. Its blue is the cloud's place in the day's order: only clouds under "Cover" /
    "FullCover" (the share the picture's clouds shade in all, make_sky_textures.py's FULL_COVER) are drawn, so a day of
    less cover has fewer clouds, not smaller ones. "Strength" takes it from none (0, the default: the sun as before) to
    all (1)."""
    m = new_material("M_LandCloudShade")
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    cloudy = clouds_over(m, "", -2400, 0)
    lit = lerp(m, 1.0, scalar(m, "Dark", 0.2, 450, 500), cloudy, 750, 450)
    to_property(lerp(m, 1.0, lit, scalar(m, "Strength", 0.0, 750, 650), 900, 450), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


def build_land_blades_or_tell():
    """M_LandBlades (M_MapSurface with the wind's sway and sheen) is the ground battle's alone, and the battle draws its
    grass, corn and trees on M_MapSurface without it (still in the wind, said once): whatever goes wrong in it is told,
    and the rest of the content is built as before."""
    import traceback
    try:
        build_map_surface("M_LandBlades", sway=True, field=True, wears=False)
    except Exception:
        unreal.log_error("Theater Command: M_LandBlades was not built (the grass and trees stand still in the wind):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandBlades"):
                eal.delete_asset(f"{MATERIALS}/M_LandBlades")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandBlades could not be removed:\n" + traceback.format_exc())


def build_land_cloud_shade_or_tell():
    """M_LandCloudShade is the ground battle's alone, and the battle lays no cloud shadows without it: whatever goes
    wrong in it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_land_cloud_shade()
    except Exception:
        unreal.log_error("Theater Command: M_LandCloudShade was not built (no cloud shadows on the ground battle's field):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandCloudShade"):
                eal.delete_asset(f"{MATERIALS}/M_LandCloudShade")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandCloudShade could not be removed:\n" + traceback.format_exc())


def build_land_surface_or_tell(rows=False, tracks=False, wet=False):
    """M_LandSurface is the ground battle's alone, and the battle falls back to M_MapSurface without it (without
    M_LandFields, its rows, to M_LandSurface; without M_LandTracks or M_LandFieldTracks to painted marks): whatever goes
    wrong in it is told, and the rest of the content is built as before."""
    import traceback
    name, without = ("M_LandFields", "M_LandSurface") if rows else ("M_LandSurface", "M_MapSurface")
    if tracks:
        name, without = "M_LandFieldTracks" if rows else "M_LandTracks", "painted marks"
    if wet:  # (the ground under falling rain: without it the dry ground's own, darker)
        name, without = name + "Wet", name
    try:
        build_land_surface(rows, tracks, wet)
    except Exception:
        unreal.log_error(f"Theater Command: {name} was not built (the ground battle falls back to {without}):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/{name}"):
                eal.delete_asset(f"{MATERIALS}/{name}")
        except Exception:
            unreal.log_error(f"Theater Command: and the half-built {name} could not be removed:\n" + traceback.format_exc())


def build_land_wall_or_tell():
    """M_LandWall (M_MapSurface with what buildings are made of: see build_map_surface's walls) is the ground battle's alone,
    and the battle paints its buildings on M_MapSurface without it: whatever goes wrong in it is told, and the rest of the
    content is built as before."""
    import traceback
    try:
        build_map_surface("M_LandWall", walls=True, field=True, wears=False)
    except Exception:
        unreal.log_error("Theater Command: M_LandWall was not built (the ground battle's buildings keep their smooth paint):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandWall"):
                eal.delete_asset(f"{MATERIALS}/M_LandWall")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandWall could not be removed:\n" + traceback.format_exc())


def build_level():
    """An empty level. The game mode lays the table when play begins."""
    if eal.does_asset_exist(LEVEL):
        unreal.log(f"Theater Command: {LEVEL} already exists, left alone")
        return
    world = asset_tools.create_asset("CampaignMap", "/Game/Campaign/Maps", unreal.World, unreal.WorldFactory())
    if world is None:
        raise RuntimeError(f"could not create {LEVEL}")
    eal.save_asset(LEVEL, only_if_is_dirty=False)
    unreal.log(f"Theater Command: wrote {LEVEL}")


def build_flak_smoke():
    """A burst of flak as hanging smoke, from the art director's painted sheet: the picture's own colour and its own
    see-through edge, times the mesh's colour (the light of the hour) and its alpha (how much of the smoke is left:
    a half is the smoke as painted, more than a half is thicker). Light of its own, not shaded, seen from both sides."""
    m = new_material("M_FlakSmoke")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    picture = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0,
                   parameter_name="Sheet",
                   texture=unreal.load_asset("/Engine/EngineResources/DefaultTexture"),
                   sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    colour = node(m, unreal.MaterialExpressionVertexColor, -700, 320)
    lit = node(m, unreal.MaterialExpressionMultiply, -400, 0)
    connect(picture, "RGB", lit, "A")
    connect(colour, "", lit, "B")
    to_property(lit, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    left = node(m, unreal.MaterialExpressionMultiply, -400, 320)
    connect(picture, "A", left, "A")
    connect(colour, "A", left, "B")
    doubled = node(m, unreal.MaterialExpressionMultiply, -200, 320)
    connect(left, "", doubled, "A")
    connect(scalar(m, "Thick", 2.0, -400, 480), "", doubled, "B")
    kept = node(m, unreal.MaterialExpressionSaturate, 0, 320)
    connect(doubled, "", kept, "")
    to_property(kept, "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def build_beam():
    """A searchlight's beam, its lamp, and the bomber it holds: light added over the scene, never darkening anything.
    The mesh's own colour is the light's colour and its alpha how strong it is there."""
    m = new_material("M_Beam")
    # (drawn after the lens's blur: from close by the ground is out of focus, and a beam blurred with it was a smear)
    m.set_editor_property("translucency_pass", unreal.MaterialTranslucencyPass.MTP_AFTER_DOF)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    colour = node(m, unreal.MaterialExpressionVertexColor, -700, 0)
    lit = node(m, unreal.MaterialExpressionMultiply, -450, 0)
    connect(colour, "", lit, "A")
    connect(colour, "A", lit, "B")
    strong = node(m, unreal.MaterialExpressionMultiply, -250, 0)
    connect(lit, "", strong, "A")
    connect(scalar(m, "Strength", 1.0, -450, 200), "", strong, "B")
    to_property(strong, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


def build_glow():
    """Firelight on the table (the red glow of a burning town by night): light added over what is there, never
    darkening anything. The mesh's own colour is the light's colour and its alpha how strong it is there. It is drawn
    in the ordinary translucent pass, with the scene's own blur, so that smoke and signs can be drawn over it."""
    m = new_material("M_Glow")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    colour = node(m, unreal.MaterialExpressionVertexColor, -700, 0)
    lit = node(m, unreal.MaterialExpressionMultiply, -450, 0)
    connect(colour, "", lit, "A")
    connect(colour, "A", lit, "B")
    strong = node(m, unreal.MaterialExpressionMultiply, -250, 0)
    connect(lit, "", strong, "A")
    connect(scalar(m, "Strength", 1.0, -450, 200), "", strong, "B")
    to_property(strong, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


def build_under_sea():
    """The sea's face seen from under it (U1, the underwater war-film view, Battle/SeaUnder): one sheet laid just under
    the sea about the eye, its paint the light coming down through the face (Snell's window, the sun in it, the dark
    outside it) in vertex colour, sRGB as M_StageSea's is (raised to 2.2 here), times Brightness and Tint. Unlit and
    opaque, so it hides the sky that the stage's sea (one-sided, facing up) cannot from below, and takes the height fog
    like any solid thing, so it fades into the murk with distance. Two-sided: it is only ever seen from below, and the
    scene winds it to face down anyway."""
    m = new_material("M_UnderSea")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    colour = node(m, unreal.MaterialExpressionVertexColor, -900, 0)
    to_linear = node(m, unreal.MaterialExpressionPower, -700, 0, const_exponent=2.2)
    connect(colour, "", to_linear, "Base")
    bright = node(m, unreal.MaterialExpressionMultiply, -450, 0)
    connect(to_linear, "", bright, "A")
    connect(scalar(m, "Brightness", 1.0, -700, 200), "", bright, "B")
    tinted = node(m, unreal.MaterialExpressionMultiply, -250, 0)
    connect(bright, "", tinted, "A")
    connect(vector(m, "Tint", (1.0, 1.0, 1.0, 1.0), -450, 250), "", tinted, "B")
    to_property(tinted, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


def build_sky_dome():
    """THE FLEET'S CLOUD DOME (the release 2 ocean plan, step 13; Battle/SeaWeather lays it, Battle/SeaSky paints it).
    One dome of 48 by 12 quads at 150 km round the eye, showing the picture the game paints of the day's clouds as the
    shot's own eye sees them ("Picture", SeaSky::PaintDome: the cloud's light in red, green and blue, each halved, as the
    sheet of cloud shapes measures it, and how much cloud in alpha).

    The picture is read by the way the eye looks, not by the dome's own quads, so where its quads fall never shows: the
    way down the view ray is carried out to the clouds' own height ("LayerHeight", the day's middle, in the world's
    units), moved back by how far the wind has carried them since the picture was painted ("Drift", the world's x and y),
    and turned into a bearing and a height again. Across the picture is the bearing east of north over a turn; down it is
    one less the sine of the height over the horizon, as SeaSky::DomeUv works them out.

    Unlit and see-through, so the clouds lie over the stars and the sea's far edge and take the scene's own height fog;
    two-sided, since the dome is only ever seen from inside. "Brightness" is the clouds' own ink (1.3, the air battle's
    CloudBright) and "DayLight" the day's light share, which dims the whole of it with the day."""
    m = new_material("M_SkyDome")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    # The way the eye looks: the engine's camera vector points from the pixel back to the eye, so the way out is its
    # opposite, a metre long.
    toward = one_in(m, unreal.MaterialExpressionNormalize,
                    times(m, node(m, unreal.MaterialExpressionCameraVectorWS, -2200, 0), -1.0, -2000, 0), -1850, 0)
    flat = node_from(m, unreal.MaterialExpressionComponentMask, toward, -1700, -100, r=True, g=True, b=False, a=False)
    up = node_from(m, unreal.MaterialExpressionComponentMask, toward, -1700, 100, r=False, g=False, b=True, a=False)
    high = scalar(m, "LayerHeight", 155000.0, -1700, 300)
    # (out along the ray to the clouds' own height; a ray at or under the level is held just over it, so the lookup
    # stays in the sky)
    least = node(m, unreal.MaterialExpressionMax, -1500, 100)
    _feed(m, least, "A", up)
    _feed(m, least, "B", 0.001)
    along = node(m, unreal.MaterialExpressionDivide, -1300, 200)
    _feed(m, along, "A", high)
    _feed(m, along, "B", least)
    drift = vector(m, "Drift", (0.0, 0.0, 0.0, 0.0), -1700, 500)
    carried = node(m, unreal.MaterialExpressionSubtract, -1000, 0)
    _feed(m, carried, "A", times(m, flat, along, -1150, -100))
    _feed(m, carried, "B", node_from(m, unreal.MaterialExpressionComponentMask, drift, -1500, 500, r=True, g=True, b=False, a=False))
    north = node_from(m, unreal.MaterialExpressionComponentMask, carried, -850, -150, r=True, g=False, b=False, a=False)
    east = node_from(m, unreal.MaterialExpressionComponentMask, carried, -850, -50, r=False, g=True, b=False, a=False)
    # across: the bearing east of north over a turn (the engine's x is the board's north, its y the board's east)
    bearing = node(m, unreal.MaterialExpressionArctangent2, -650, -100)
    _feed(m, bearing, "Y", east)
    _feed(m, bearing, "X", north)
    u = one_in(m, unreal.MaterialExpressionFrac, times(m, bearing, 1.0 / (2.0 * 3.14159265358979), -500, -100), -350, -100)
    # down: one less the sine of the height over the horizon
    looked = one_in(m, unreal.MaterialExpressionNormalize, pair(m, carried, high, -850, 250), -650, 250)
    v = one_in(m, unreal.MaterialExpressionOneMinus,
               node_from(m, unreal.MaterialExpressionComponentMask, looked, -500, 250, r=False, g=False, b=True, a=False), -350, 250)
    picture_of = picture(m, "Picture", pair(m, u, v, -200, 0), 0, 0, numbers=True)
    # (the sheet's measure: the light painted is a half, so twice what is read; then the clouds' own ink and the day's)
    light = times(m, picture_of, 2.0, 200, -100)
    colour = node(m, unreal.MaterialExpressionVertexColor, 0, -400)
    lit = times(m, times(m, light, colour, 400, -250),
                times(m, scalar(m, "Brightness", 1.3, 200, -500), scalar(m, "DayLight", 1.0, 200, -400), 400, -450), 600, -300)
    to_property(lit, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    shown = times(m, (picture_of, "A"), (colour, "A"), 400, 300)
    to_property(one_in(m, unreal.MaterialExpressionSaturate, shown, 600, 300), "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def build_flak_lit():
    """Flak smoke inside a searchlight's beam: the painted shape again, as light added where the smoke is."""
    m = new_material("M_FlakLit")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    picture = node(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0,
                   parameter_name="Sheet",
                   texture=unreal.load_asset("/Engine/EngineResources/DefaultTexture"),
                   sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    colour = node(m, unreal.MaterialExpressionVertexColor, -700, 320)
    lit = node(m, unreal.MaterialExpressionMultiply, -450, 160)
    connect(colour, "", lit, "A")
    connect(colour, "A", lit, "B")
    shaped = node(m, unreal.MaterialExpressionMultiply, -250, 80)
    connect(lit, "", shaped, "A")
    connect(picture, "A", shaped, "B")
    to_property(shaped, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


def build_night_sky():
    """The night sky over the sea (the release 2 ocean plan, step 11(f); look bible S7): the real stars and the moon with
    her phase on one dome 400 km round the eye (Battle/SeaNightDome, from SeaNightSky). Unlit and masked, with "Is Sky"
    set, so neither the height fog nor the air's own haze greys it; two-sided. Its paint is the vertex colour, sRGB as
    M_UnderSea's is (raised to 2.2 here, so the faint stars keep their steps), times Strength; its alpha marks what is
    drawn (each star's square, the moon's lit face, her whole disc on a dark night). A fleet material: built in its own
    try, so a failure here never stops Pearl's sea, the view under water or the level."""
    try:
        m = new_material("M_NightSky")
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        m.set_editor_property("two_sided", True)
        m.set_editor_property("is_sky", True)
        m.set_editor_property("opacity_mask_clip_value", 0.5)
        colour = node(m, unreal.MaterialExpressionVertexColor, -900, 0)
        to_linear = node(m, unreal.MaterialExpressionPower, -700, 0, const_exponent=2.2)
        connect(colour, "", to_linear, "Base")
        strong = node(m, unreal.MaterialExpressionMultiply, -450, 0)
        connect(to_linear, "", strong, "A")
        connect(scalar(m, "Strength", 1.0, -700, 200), "", strong, "B")
        to_property(strong, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        to_property(colour, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
        finish(m)
    except Exception as failed:  # (a fleet builder logs and carries on: the plan, step 7(f))
        unreal.log_warning(f"Theater Command: M_NightSky was not built ({failed}): the sea's night sky stays empty")


# Each asset is left alone if it is already there, so adding one does not rewrite the others.
# Set TC_REBUILD=all to remake everything, or to a material's name (or several, with commas between) to remake those.
import os
REBUILD = os.environ.get("TC_REBUILD", "")
# (M_LandSurface, the ground battle's ground, comes after M_MapSurface and can never stop the rest: see
# build_land_surface_or_tell. After the pictures are painted again, TC_REBUILD=M_LandSurface brings them in again.
# M_LandLeaves, its hedges' and trees' leaves, the same: TC_REBUILD=M_LandLeaves after make_leaf_textures.py.
# M_LandBoughs, the boughs of its trees grown leaf by leaf, the same: TC_REBUILD=M_LandBoughs after make_bough_textures.py.
# (M_LandBoughsFilm and M_LandBark, the same trees with each leaf lit by its own lean and with bark on their wood (the row
# "filmtrees"), the same: built once when missing; TC_REBUILD=M_LandBoughsFilm,M_LandBark after a change to the wind's part,
# to make_bough_textures.py or to make_bark_textures.py.)
# M_LandShade, the footprint shade under tanks, guns and men, the same; M_LandStalks, the corn's stalks near the lens,
# the same. M_LandSteel, the far vehicles' instanced pieces with their soot (TK1), the same: TC_REBUILD=M_LandSteel
# after a change to M_MapSurface. M_LandCrowd, the mid and far men as posed instances (SO1), the same:
# TC_REBUILD=M_LandCrowd after a change to M_MapSurface. M_LandWorn, the vehicles' worn paint (release 2, tc.Look.Worn),
# the same: built when missing, TC_REBUILD=M_LandWorn after a change to M_MapSurface; and the men's, M_LandManWorn and
# M_LandCrowdWorn, the same: TC_REBUILD=M_LandManWorn,M_LandCrowdWorn after a change to M_MapSurface or crowd_poses.)
# (Release 2, 23 December: M_LandArmour, the tanks, lorries and guns in worn paint and mud, the same: built once when
# missing; TC_REBUILD=M_LandArmour after a change to Battle/LandArmourSkin.inl, whose text its Custom node holds, or to
# the pictures in Content/Models/Battle/Skin and Tools/land_armour, which its build brings in again.)
# (Release 2, 25 December: M_LandFarArmour, the same paint on their plain far shapes (the row "farworn"), the same: built once
# when missing; TC_REBUILD=M_LandFarArmour with every change to LandArmourSkin.inl or to build_land_armour. It brings no
# picture in; the .far files in Content/Models/Battle/Skin are read by the game itself.)
# (Release 2, 22 December: M_LandCloth and M_LandClothFar, the men dressed in cloth, the same; TC_REBUILD=M_LandCloth,
# M_LandClothFar after a change to Battle/LandClothChip.inl, whose text their Custom nodes hold, and M_LandCloth also
# after Tools/battle_units/cloth_men has made a new army's pictures, which it brings in.)
# (GS6: M_CloudTurned, the clouds turned on the graphics chip, the same: TC_REBUILD=M_CloudTurned after a change to
# Battle/AirSkyChip.inl, whose text its Custom node holds, or to M_Cloud's pixels, which it repeats.)
# (Release 2, G10: M_LandFall, the rain and snow seen falling, the same: TC_REBUILD=M_LandFall after a change to
# Effects/WeatherFallChip.inl, whose text its two Custom nodes hold.)
# (M_ScrewHaze, the air battle's far airscrews' haze on its copies (row flyPropSpin), the same: built once when missing.)
# (M_AirPaint, the air battle's aircraft ink for the rows flyB17Sheen, flyMustangMetal and flySkyFill, the same: built
# once when missing; TC_REBUILD=M_AirPaint after a change to M_MapSurface or to its "if air:" block.)
# (M_AirGlass, an aircraft's panes seen through (row flyGlass), the same: built once when missing; TC_REBUILD=M_AirGlass
# after a change to build_air_glass.)
# (M_AirHull and M_AirHullInk, an aircraft's painted skin close to and the paint laid over it (row flyB17New), the same:
# built once when missing; TC_REBUILD=M_AirHull,M_AirHullInk after a change to build_air_hull or to her sheets in
# Content/Models/Hull, which M_AirHull's build brings in again. With TC_AIR_SHEETS=keep beside it the sheets that are in the
# project already are left alone and only the two materials are made again: for a change to build_air_hull alone, as the
# small stand-ins the materials name since 25 December in her sheets' place, without which her first sheets stay in the
# chip's memory with any painted aircraft.)
# (The wind and the clouds' shadows, release 2, 23 November: M_LandBlades, the grass, corn and trees the wind bends, and
# M_LandCloudShade, the clouds' shadows on the field, the same; they and M_LandSurface, M_LandLeaves and M_LandStalks read
# Tools/land_look/T_LandCloudWind.png: TC_REBUILD=M_LandBlades,M_LandCloudShade,M_LandSurface,M_LandLeaves,M_LandStalks
# once, and again after make_sky_textures.py.)
# (M_MapShroud, the campaign map's towns and trees under the soft fog of war (row softfog), the same: built once when
# missing; TC_REBUILD=M_MapShroud after a change to M_MapSurface.)
# (M_MapWoods, the campaign map's trees painted leaf by leaf (row truewoods), the same: built once when missing;
# TC_REBUILD=M_MapWoods after a change to build_map_woods or to sky_over. The row truefields needs M_Land made again once,
# TC_REBUILD=M_Land, for its numbers FieldBond and FieldsCrisp; without them the game keeps the old quilt and says so.)
# (M_MapShade, the dark that lies under those trees and along the rivers (rows truewoods and truerivers), the same: built
# once when missing; TC_REBUILD=M_MapShade after a change to build_map_shade.)
# (M_MapTown, the sooty fronts and roofs of the campaign map's towns (row truetowns), the same: built once when missing;
# TC_REBUILD=M_MapTown after a change to build_map_town, to stand_on_the_map or to sky_over.)
# (M_FleetSea, the sea battle's real water (the row "realsea"), the same: built once when missing; TC_REBUILD=M_FleetSea
# after a change to Battle/FleetSeaInk.inl or to build_fleet_sea.)
# (M_SeaFoam, the ships' foam on the stage's sea (the row "seafoam"), the same: built once when missing;
# TC_REBUILD=M_SeaFoam,M_StageSea after a change to Battle/SeaFoamInk.inl, whose text both hold, or to build_sea_foam. The
# row needs M_StageSea made again once for its whitecaps; without that they stay as they were, and the game says so.)
# (M_SeaOil, the ships' oil on that sea (the row "seaoil"), the same: built once when missing; TC_REBUILD=M_SeaOil after a
# change to Battle/SeaOilInk.inl or to build_sea_oil.)
# (M_HullWash, the water on the ships' plating (the row "hullsea"), the same: built once when missing; TC_REBUILD=M_HullWash
# after a change to Battle/HullWashInk.inl or to build_hull_wash.)
# (Release 2, 24 December: M_LandFields, M_LandSurface with the fields' rows and the lanes' tracks (the row "fieldrows"), the
# same: built once when missing; TC_REBUILD=M_LandFields,M_LandFieldTracks after a change to Battle/LandRowsChip.inl,
# whose text their Custom nodes hold, to build_land_surface, or to Tools/land_look's pictures (make_field_textures.py's three,
# make_cover_textures.py's four: T_LandDrift, T_LandSand, T_LandScrub, T_LandTall). It reads T_LandCloudWind too.)
# (Release 2, 24 December: M_LandGrass, the grass and the corn as slabs of the field (the row "thickgrass"), the same: built
# once when missing; TC_REBUILD=M_LandGrass after a change to build_land_grass, to make_grass_textures.py's T_LandGrass, or
# to the wind's part, which it shares with M_LandBlades.)
# (Release 2, 24 December: M_LandFilmSky, the land battle's clouds as a painted dome (the row "filmsky"), the same: built once
# when missing; TC_REBUILD=M_LandFilmSky after a change to build_land_film_sky or to Tools/film_sky's four pictures.)
# (Release 2, 24 December: M_LandTracks and M_LandFieldTracks, M_LandSurface and M_LandFields under a vehicle's marks (the row
# "trackprints"), the same: built once when missing; TC_REBUILD=M_LandTracks,M_LandFieldTracks after a change to
# Battle/LandTrackInk.inl, whose text both hold, to make_track_textures.py's two pictures, or to build_land_surface.)
# (Release 2, 25 December: M_LandFieldsWet and M_LandFieldTracksWet, M_LandFields and M_LandFieldTracks while rain falls (the row
# "falling"), the same: built once when missing; TC_REBUILD=M_LandFieldsWet,M_LandFieldTracksWet with every rebuild of those two.)
# (Release 2, 24 December: M_LandWall, a land battle's buildings, garden walls and bridges in stone, limewash, slate and wood (the
# row "wallwork"), the same: built once when missing; TC_REBUILD=M_LandWall after a change to Battle/LandWallInk.inl, whose
# text its Custom node holds, to make_wall_textures.py's two pictures, to wall_work, or to M_MapSurface.)
# (M_ShipSteel, the finer ships' steel worn by the sea (the row "shipgrit"), the same: built once when missing;
# TC_REBUILD=M_ShipSteel after a change to Battle/ShipGritInk.inl, to Battle/ShipPlateInk.inl or to build_ship_steel.)
# (Release 2, 25 December: M_FieldSurface and M_FieldSteel, M_MapSurface without what only the campaign map sets, for the land
# battle's houses and gear and for the ships' steel, the same: built once when missing. TC_REBUILD=M_FieldSurface,M_FieldSteel
# after a change to M_MapSurface; M_LandBlades, M_LandSteel, M_LandCrowd, M_LandWall and M_AirPaint are in that form too.)
# (Release 2, 25 December: M_AirHullFar and M_AirHullFarInk, the painted aircraft past 300 m (the row "flyFarPaint"), the same:
# built once when missing; TC_REBUILD=M_AirHullFar,M_AirHullFarInk after a change to build_air_hull, whose far form they are.)
# (Release 2, 24 December: M_AirTown, a raid's target seen close, its burning houses lit (the row "flySharpTown"), the same: built
# once when missing; TC_REBUILD=M_AirTown after a change to build_air_town.)
# (Release 2, 25 December: M_AirVapour, the high bombers' trails (the row "flyGrandTrails"), the same: TC_REBUILD=M_AirVapour after a
# change to build_air_vapour or to Battle/AirVapourChip.inl.)
# (Release 2, 26 December: M_PlainSeaAir, M_PlainSeaAirFar, M_PlainSeaAirOpen, M_PlainSeaAirOpenFar and M_PlainSeaFleet, M_StageSea
# without the parts that come to nothing where each is laid (tc.Speed.PlainSea, Battle/PlainSea.h), the same: built once when missing.
# They are the same sea, so TC_REBUILD=M_StageSea, after a change to build_stage_sea or to Battle/SeaFoamInk.inl, makes them again
# too (MADE_FROM). Tools/plain_sea/run.sh holds them to it.)
# (Release 2, 26 December: M_PlainLandHome, M_PlainLandPlots and M_PlainLandWide, M_Land without the parts that come to nothing on the
# ground each is laid on (tc.Speed.PlainLand, Campaign/PlainLand.h), the same: built once when missing, and again with M_Land,
# TC_REBUILD=M_Land, after any change to build_land. Tools/plain_land/run.sh holds them to it.)
# What is made out of another material's builder, and is old when that one is made again.
MADE_FROM = {**{form: "M_StageSea" for form in ("M_PlainSeaAir", "M_PlainSeaAirFar", "M_PlainSeaAirOpen", "M_PlainSeaAirOpenFar", "M_PlainSeaFleet")},
             **{form: "M_Land" for form in PLAIN_LANDS}}
for name, build in (("M_MapSurface", build_map_surface), ("M_MapShroud", build_map_shroud_or_tell), ("M_MapWoods", build_map_woods_or_tell), ("M_MapShade", build_map_shade_or_tell), ("M_MapTown", build_map_town_or_tell), ("M_LandSteel", build_land_steel_or_tell), ("M_FieldSurface", lambda: build_field_paint_or_tell("M_FieldSurface", wears=False)), ("M_FieldSteel", lambda: build_field_paint_or_tell("M_FieldSteel", grained=False)), ("M_AirPaint", build_air_paint_or_tell), ("M_AirGlass", build_air_glass_or_tell), ("M_AirTown", build_air_town_or_tell), ("M_AirVapour", build_air_vapour_or_tell), ("M_AirHull", lambda: build_air_hull_or_tell("M_AirHull", False)), ("M_AirHullInk", lambda: build_air_hull_or_tell("M_AirHullInk", True)), ("M_AirHullFar", lambda: build_air_hull_or_tell("M_AirHullFar", False, True)), ("M_AirHullFarInk", lambda: build_air_hull_or_tell("M_AirHullFarInk", True, True)), ("M_LandWorn", build_land_worn_or_tell), ("M_LandCrowd", build_land_crowd_or_tell), ("M_LandManWorn", lambda: build_land_men_worn_or_tell("M_LandManWorn", False)), ("M_LandCrowdWorn", lambda: build_land_men_worn_or_tell("M_LandCrowdWorn", True)), ("M_LandArmour", build_land_armour_or_tell), ("M_LandFarArmour", build_land_far_armour_or_tell), ("M_LandCloth", lambda: build_land_cloth_or_tell("M_LandCloth", False)), ("M_LandClothFar", lambda: build_land_cloth_or_tell("M_LandClothFar", True)), ("M_LandSurface", build_land_surface_or_tell), ("M_LandFields", lambda: build_land_surface_or_tell(rows=True)), ("M_LandTracks", lambda: build_land_surface_or_tell(tracks=True)), ("M_LandFieldTracks", lambda: build_land_surface_or_tell(rows=True, tracks=True)), ("M_LandFieldsWet", lambda: build_land_surface_or_tell(rows=True, wet=True)), ("M_LandFieldTracksWet", lambda: build_land_surface_or_tell(rows=True, tracks=True, wet=True)), ("M_LandWall", build_land_wall_or_tell), ("M_LandLeaves", build_land_leaves_or_tell), ("M_LandBoughs", build_land_boughs_or_tell), ("M_LandBoughsFilm", lambda: build_land_film_trees_or_tell("M_LandBoughsFilm", lambda: build_land_leaves("M_LandBoughsFilm", "T_LandBoughsFilm", edges=True, film=True))), ("M_LandBark", lambda: build_land_film_trees_or_tell("M_LandBark", build_land_bark)), ("M_LandShade", build_land_shade_or_tell), ("M_LandStalks", build_land_stalks_or_tell), ("M_LandFilmSky", build_land_film_sky_or_tell), ("M_LandRiver", build_land_river_or_tell), ("M_LandGrass", build_land_grass_or_tell), ("M_LandBlades", build_land_blades_or_tell), ("M_LandCloudShade", build_land_cloud_shade_or_tell), ("M_Solid", build_solid), ("M_Highlight", build_highlight), ("M_ScrewHaze", build_screw_haze_or_tell), ("M_CloudTurned", build_cloud_turned_or_tell), ("M_LandFall", build_land_fall_or_tell), ("M_Flag", build_flag), ("M_Land", build_land), ("M_PlainLandHome", lambda: build_plain_land_or_tell("M_PlainLandHome")), ("M_PlainLandPlots", lambda: build_plain_land_or_tell("M_PlainLandPlots")), ("M_PlainLandWide", lambda: build_plain_land_or_tell("M_PlainLandWide")), ("M_Sea", build_sea), ("M_Wake", build_wake), ("M_FlakSmoke", build_flak_smoke), ("M_Beam", build_beam), ("M_FlakLit", build_flak_lit), ("M_Glow", build_glow), ("M_Cloud", build_cloud), ("M_DeckShade", build_deck_shade), ("M_StageSea", build_stage_sea), ("M_PlainSeaAir", lambda: build_stage_sea("M_PlainSeaAir", sky=False)), ("M_PlainSeaAirFar", lambda: build_stage_sea("M_PlainSeaAirFar", sky=False, caps=False)), ("M_PlainSeaAirOpen", lambda: build_stage_sea("M_PlainSeaAirOpen", sky=False, shored=False)), ("M_PlainSeaAirOpenFar", lambda: build_stage_sea("M_PlainSeaAirOpenFar", sky=False, shored=False, caps=False)), ("M_PlainSeaFleet", lambda: build_stage_sea("M_PlainSeaFleet", shored=False)), ("M_FleetSea", build_fleet_sea_or_tell), ("M_SeaFoam", build_sea_foam), ("M_SeaOil", build_sea_oil), ("M_HullWash", build_hull_wash), ("M_ShipSteel", build_ship_steel_or_tell), ("M_HitMark", build_hit_mark), ("M_UnderSea", build_under_sea), ("M_SkyDome", build_sky_dome), ("M_NightSky", build_night_sky)):
    if REBUILD == "all" or name in REBUILD.split(",") or MADE_FROM.get(name) in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/{name}"):
        # (a material after the 15 pinned ones is built in a try of its own: a fault in a new one never stops the
        # pinned materials, which the run before it has already written. The release 2 ocean plan, step 13)
        if name in ("M_MapSurface", "M_Solid", "M_Highlight", "M_Flag", "M_Land", "M_Sea", "M_Wake", "M_FlakSmoke",
                    "M_Beam", "M_FlakLit", "M_Glow", "M_Cloud", "M_DeckShade", "M_StageSea", "M_UnderSea"):
            build()
        else:
            try:
                build()
            except Exception as why:
                unreal.log_error(f"Theater Command: {MATERIALS}/{name} was not built: {why}")
    else:
        unreal.log(f"Theater Command: {MATERIALS}/{name} already exists, left alone")
def build_battle_puffs(name="M_BattlePuffs", soft=False):
    """The battle effects kit's smoke, dust, fire and flashes (Effects/BattleEffects): M_Highlight's light that is not
    shaded, see-through by the mesh's own alpha, "Brightness" times its colour (picture.lit_gain, so the hottest flames
    burn past white) and "Tint", but the colour is stored as a picture file stores it (sRGB) and made linear here, as
    M_MapSurface's. In plain bytes, a charcoal smoke written four times darker was one to four steps a channel, so its
    red, green and blue rounded apart: specks of red and blue in dark smoke at dusk, and a big far piece of dark earth
    read olive over grass (the art director, 22 November). The kit writes its bytes to suit when it finds this
    material (TheaterFx::Battle::SetSrgbBytes); without it, M_Highlight and plain bytes, as before.
    soft (M_BattlePuffsSoft, the land battle's soft contact): every piece also fades where it comes within FadeCm
    (world units) in front of the ground or a hull, by the scene's depth there less its own, so a burning wreck's flame
    meets the hull softly and is never cut along a straight line (the art director's cut 5, still 07). The scene puts
    it on the kit's mesh with FBattleEffects::SetSoftContact; the kit lays its lying pieces nearer the eye to match.
    Its own material, so the scenes without it pay nothing for the depth read."""
    m = new_material(name)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    colour = node(m, unreal.MaterialExpressionVertexColor, -900, 0)
    to_linear = node(m, unreal.MaterialExpressionPower, -700, 0, const_exponent=2.2)
    connect(colour, "", to_linear, "Base")
    glow = node(m, unreal.MaterialExpressionMultiply, -450, 0)
    connect(to_linear, "", glow, "A")
    connect(scalar(m, "Brightness", 1.0, -700, 200), "", glow, "B")
    tinted = node(m, unreal.MaterialExpressionMultiply, -250, 0)
    connect(glow, "", tinted, "A")
    connect(vector(m, "Tint", (1.0, 1.0, 1.0, 1.0), -450, -160), "", tinted, "B")
    to_property(tinted, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    faded = node(m, unreal.MaterialExpressionMultiply, -450, 200)
    connect(colour, "A", faded, "A")
    connect(scalar(m, "Opacity", 1.0, -700, 320), "", faded, "B")
    if soft:
        # (how far in front of the opaque world this pixel of the piece is, as a share of FadeCm, held 0 to 1)
        gap = node(m, unreal.MaterialExpressionSubtract, -700, 480)
        connect(node(m, unreal.MaterialExpressionSceneDepth, -900, 440), "", gap, "A")
        connect(node(m, unreal.MaterialExpressionPixelDepth, -900, 540), "", gap, "B")
        share = node(m, unreal.MaterialExpressionDivide, -550, 480)
        connect(gap, "", share, "A")
        connect(scalar(m, "FadeCm", 10.0, -700, 600), "", share, "B")
        touch = one_in(m, unreal.MaterialExpressionSaturate, share, -400, 480)
        faded = times(m, faded, touch, -250, 300)
    to_property(faded, "", unreal.MaterialProperty.MP_OPACITY)
    # (the pieces mark where they are on the screen, in the custom depth, wherever they are a tenth seen or more, so
    # M_FireSpread knows the kit's own pixels from the field's. Nothing is marked unless the scene asks for the fire's
    # spread: FBattleEffects::SetFireSpread turns the mesh's custom depth on)
    m.set_editor_property("allow_translucent_custom_depth_writes", True)
    m.set_editor_property("opacity_mask_clip_value", 0.1)
    finish(m)


# Which two of the sheet's pictures a point of a filmed piece shows (build_sea_fire): the one it is at and the next. The
# sheet's upper half is 64 pictures of flames, sixteen to a row, twice as high as wide, a loop; its lower half two films of 64
# pictures of smoke, square, sixteen to a row.
SEA_FIRE_WHERE_HLSL = """
float2 Own = clamp(Spot, 0.004, 0.996);
bool bSmoke = Shows.x > 1.5;
float Count = bSmoke ? 128.0 : 64.0;
float High = bSmoke ? 0.0625 : 0.125;
float From = bSmoke ? 0.5 : 0.0;
float One = fmod(floor(Shows.y + 0.01), Count);
float Two = fmod(One + 1.0, Count);
Next = float2((fmod(Two, 16.0) + Own.x) / 16.0, (floor(Two / 16.0) + Own.y) * High + From);
return float2((fmod(One, 16.0) + Own.x) / 16.0, (floor(One / 16.0) + Own.y) * High + From);
"""

# What a filmed piece looks like there. Flames: the picture's own colour, FlameGain times as bright; the smoke in it is the
# grey share of that (hardly any of a flame's light is blue), as bright as the day that lies on it, Light.x. Smoke: the
# picture holds how much light reaches each spot from the right (red), from above (green) and from below (blue), and from
# the left comes what the last two have over the first; Light says how much of the piece's light comes from the side (under
# 0 the left) and from above, the rest reaching all of it alike (to the power 1.4: burning oil's smoke is black in its
# folds). Its alpha is what a third of the smoke hides (Thin is what a third lets through), so its thick middle too has more
# and less of it: Wear.x eats it away from its thin edges in, and softly, till rags are left. Wear.y is how brightly the fire
# lights it from below. Any other piece: plain.
SEA_FIRE_LOOK_HLSL = """
float Part = frac(Shows.y + 0.01);
float4 Sheet = lerp(float4(OneInk, OneSeen), float4(TwoInk, TwoSeen), Part);
float3 Ink = pow(max(Paint, 0.0), 2.2) * Brightness;
float3 Lit = Ink;
float There = PaintSeen * Opacity;
if (Shows.x > 1.5)
{
	float Aside = Light.x >= 0.0 ? Sheet.r : saturate(Sheet.g + Sheet.b - Sheet.r);
	float Thin = 1.0 - saturate((Sheet.a - Wear.x) / (1.0 - 0.4 * Wear.x));
	float Lights = 1.0 - abs(Light.x) * (1.0 - Aside) - Light.y * (1.0 - Sheet.g);
	Lit = Ink * pow(max(Lights, 0.0), 1.4) + UnderGlow * (Sheet.b * sqrt(Sheet.b) * Wear.y);
	There *= 1.0 - Thin * Thin * Thin;
}
else if (Shows.x > 0.5)
{
	float3 Fire = pow(max(Sheet.rgb, 0.0), 2.2);
	float Smoke = saturate((Fire.b - 0.17 * Fire.r) * 1.35);
	Lit = Ink * max(Fire - Smoke * (1.0 - Light.x) * float3(1.0, 0.94, 0.89), 0.0) * FlameGain;
	There *= Sheet.a;
}
Seen = saturate(There);
return max(Lit, 0.0) * Tint;
"""


def sea_film_sheet(name, tool, maker):
    """A sheet of moving pictures for the sea battle, painted by a tool of ours and kept beside it: brought in under
    /Game/Campaign/Textures/Sea as plain numbers, BC7, always whole in memory (streamed in, a battle's first pieces would be a
    blur)."""
    import os
    folder = "/Game/Campaign/Textures/Sea"
    source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", tool, name + ".png")
    if not os.path.isfile(source):
        raise RuntimeError(f"{source} is missing: run Tools/{tool}/{maker}")
    task = unreal.AssetImportTask()
    for key, value in (("filename", source), ("destination_path", folder), ("destination_name", name), ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    asset_tools.import_asset_tasks([task])
    texture = unreal.load_asset(f"{folder}/{name}")
    if texture is None:
        raise RuntimeError(f"{folder}/{name} was not imported")
    texture.set_editor_property("srgb", False)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    texture.set_editor_property("never_stream", True)
    eal.save_asset(texture.get_path_name(), only_if_is_dirty=False)
    unreal.log(f"Theater Command: wrote {texture.get_path_name()}")
    return texture


# How much of a filmed piece is seen where it comes near something solid (sea_touch): a cloud or a column stands as one flat
# picture turned to the eye, so where it ran into a hull it was cut along a straight line, and so was a column's foot on the
# sea. Here it fades over the last stretch before the solid thing: Share of the piece's own width (World is where the point
# lies, from the eye; Spot where that is on the picture: the one's step over the other's), between Least and Most, in world
# units. A picture that lies on the water (the white sea under a broadside) is nearer to it than that all over, and stays.
# Water (Shows.x 5 and 9) fades over a far longer stretch, WaterShare up to WaterMost: spray is as deep as it is wide, and from
# a deck under a near miss it was cut by the ship's own side along an upright line, where men at the rail should stand gray in
# it. The more the eye looks down on it, the less: then the sea is what lies behind, and a column would lose its foot.
SEA_TOUCH_HLSL = """
float3 Right = ddx(World);
float3 Faces = cross(Right, ddy(World));
float Lies = smoothstep(0.9, 0.97, abs(Faces.z) / max(length(Faces), 0.000001));
float Wide = length(Right) / max(length(ddx(Spot)), 0.000001);
bool bWater = (Shows.x > 4.5 && Shows.x < 5.5) || Shows.x > 8.5;
float Level = bWater ? saturate(1.0 + 2.0 * World.z / max(length(World), 0.000001)) : 0.0;
float Seen = saturate((Scene - Own) / clamp(lerp(Share, WaterShare, Level) * Wide, Least, lerp(Most, WaterMost, Level)));
return Shows.x < 0.5 ? 1.0 : lerp(Seen, 1.0, Lies);
"""


def sea_touch(m, seen, output, spot, shows):
    """The opacity of the sea battle's filmed pieces, softened where they meet a ship or the sea (SEA_TOUCH_HLSL). TouchMost 1:
    cut hard, as they were."""
    where = node(m, unreal.MaterialExpressionWorldPosition, -900, 1450)
    where.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    touch = custom(m, -600, 1300, "SeaTouch", SEA_TOUCH_HLSL,
                   {"World": where, "Spot": spot, "Shows": shows, "Scene": node(m, unreal.MaterialExpressionSceneDepth, -900, 1300), "Own": node(m, unreal.MaterialExpressionPixelDepth, -900, 1380),
                    "Share": scalar(m, "TouchShare", 0.14, -900, 1550), "Least": scalar(m, "TouchLeast", 10.0, -900, 1630), "Most": scalar(m, "TouchMost", 600.0, -900, 1710),
                    "WaterShare": scalar(m, "TouchWaterShare", 0.42, -900, 1790), "WaterMost": scalar(m, "TouchWaterMost", 2200.0, -900, 1870)}, (),
                   unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    faded = node(m, unreal.MaterialExpressionMultiply, -250, 300)
    connect(seen, output, faded, "A")
    connect(touch, "", faded, "B")
    return faded


@functools.lru_cache(maxsize=None)  # (brought in once a run: M_SeaFire, M_SeaFilm, M_LandFire and M_AirFire all read it)
def sea_fire_sheet():
    """T_SeaFire, the sheet of flames and smoke (Tools/sea_fire/make_sheet.sh paints it)."""
    return sea_film_sheet("T_SeaFire", "sea_fire", "make_sheet.sh")


def build_sea_fire():
    """M_SeaFire, the sea battle's fires as moving pictures (release 2, the row "seafire"; the owner, 23 December 2026: "the
    fire in the water doesnt look real"). M_BattlePuffs, whose every piece it draws the same, and besides it a piece may
    show a picture: a flame or a billow of smoke out of T_SeaFire. What each piece shows comes with its points
    (FBattleEffects::SetFilm; TheaterFx::Battle::Films): the first texture coordinate is where the picture lies on it, the
    second which kind and which picture, the third its light, the fourth its wear."""
    m = new_material("M_SeaFire")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    F2, F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT2, unreal.CustomMaterialOutputType.CMOT_FLOAT1
    sheet = sea_fire_sheet()
    spot, shows, light, wear = (node(m, unreal.MaterialExpressionTextureCoordinate, -1800, 150 * k, coordinate_index=k) for k in range(4))
    where = custom(m, -1500, 0, "SeaFireWhere", SEA_FIRE_WHERE_HLSL, {"Spot": spot, "Shows": shows}, (("Next", F2),), F2)
    one = node(m, unreal.MaterialExpressionTextureSample, -1150, -100, texture=sheet, sampler_type=sampler_for(sheet))
    two = node(m, unreal.MaterialExpressionTextureSample, -1150, 200, texture=sheet, sampler_type=sampler_for(sheet))
    connect(where, "", one, "UVs")
    connect(where, "Next", two, "UVs")
    paint = node(m, unreal.MaterialExpressionVertexColor, -1150, 500)
    rgb = lambda name, value, y: node_from(m, unreal.MaterialExpressionComponentMask, vector(m, name, value, -1350, y), -1150, y, r=True, g=True, b=True, a=False)
    look = custom(m, -600, 0, "SeaFireLook", SEA_FIRE_LOOK_HLSL,
                  {"OneInk": one, "OneSeen": (one, "A"), "TwoInk": two, "TwoSeen": (two, "A"), "Shows": shows, "Light": light, "Wear": wear,
                   "Paint": paint, "PaintSeen": (paint, "A"), "Brightness": scalar(m, "Brightness", 1.0, -1150, 650), "Opacity": scalar(m, "Opacity", 1.0, -1150, 750),
                   "FlameGain": scalar(m, "FlameGain", 3.0, -1150, 850), "UnderGlow": rgb("UnderGlow", (0.55, 0.15, 0.022, 1.0), 950),
                   "Tint": rgb("Tint", (1.0, 1.0, 1.0, 1.0), 1100)}, (("Seen", F1),))
    to_property(look, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(sea_touch(m, look, "Seen", spot, shows), "", unreal.MaterialProperty.MP_OPACITY)
    # (marks where its pieces are, as M_BattlePuffs does)
    m.set_editor_property("allow_translucent_custom_depth_writes", True)
    m.set_editor_property("opacity_mask_clip_value", 0.1)
    finish(m)


def build_sea_fire_or_tell():
    """M_SeaFire is the sea battle's alone, and its fires burn as before without it: whatever goes wrong in it is told, and
    the rest of the content is built as before."""
    import traceback
    try:
        build_sea_fire()
    except Exception:
        unreal.log_error("Theater Command: M_SeaFire was not built (the sea battle's fires burn as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_SeaFire"):
                eal.delete_asset(f"{MATERIALS}/M_SeaFire")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_SeaFire could not be removed:\n" + traceback.format_exc())


# What a piece of the sea battle's kit looks like with its columns of water filmed as well (build_sea_film): as M_SeaFire
# draws it (SEA_FIRE_LOOK_HLSL, the same sums out of the same sheet), or, where Shows.x is 5, a column of water that a shell or
# a bomb threw up, out of a sheet of its own: two films of 64 pictures, twice as high as wide, sixteen to a row
# (TheaterFx::Battle::SetFilmWater; Tools/sea_splash). Water is white by the light it scatters: a picture holds how much light
# reaches each spot from the right (red), from above (green) and from the left (blue), and what none reaches is not black but
# the grey-blue of the sky's own light in it, WaterShade; its alpha is what it hides, eaten from its thin edges in by Wear.x, and
# Wear.y is how far its foot is lost in the white water round it, from high up. Its foot is ragged (Stands): it thins out over
# its last metres, higher in some places than in others and most at its two corners, and that line moves as the film runs, for
# cut by a flat sea it ended in a ruled edge (the owner's MacBook Air, 25 December).
# Where Shows.x is 7 it is what a blast throws off a ship, and where it is 8 one great piece of it turning over, both out of a
# third sheet (TheaterFx::Battle::SetFilmWreck; Tools/ship_debris): the blast's 56 pictures eight to a row, and under them the
# four pieces' 32 each, a row to a piece. (And where it is 9, what a hit in the sea flings out on every side, out of a fourth,
# T_SeaFling: SetFilmFling; two films of 32 pictures, half as high as wide, eight to a row, read and lit as the columns are.)
# A picture holds how pale each spot is under the light from the right, from above and
# from the left, sky and all, so the light is only weighed and laid on the piece's colour.
# Every point of a piece says the same, so plain smoke, foam and flashes skip the reads. (the slopes are taken before the
# branch, where every pixel has them)
SEA_FILM_LOOK_HLSL = """
float3 Lit = pow(max(Paint, 0.0), 2.2) * Brightness;
float There = PaintSeen * Opacity;
float2 SlopeX = ddx(Spot);
float2 SlopeY = ddy(Spot);
[branch]
if (Shows.x > 0.5)
{
	float2 Own = clamp(Spot, 0.004, 0.996);
	float Frame = Shows.y + 0.01;
	float Part = frac(Frame);
	[branch]
	if (Shows.x > 6.5 && Shows.x < 8.5)
	{
		bool bPiece = Shows.x > 7.5;
		float Across = bPiece ? 32.0 : 8.0;
		float Down = bPiece ? 28.0 : 0.0;
		float One = floor(Frame);
		float Row = bPiece ? floor(One / 32.0) * 32.0 : 0.0;
		float Two = bPiece ? Row + fmod(One - Row + 1.0, 32.0) : min(One + 1.0, 55.0);
		float4 Is = Texture2DSampleGrad(Wreck, WreckSampler, (float2(fmod(One, Across), floor(One / Across) + Down) + Own) / Across, SlopeX / Across, SlopeY / Across);
		float4 Next = Texture2DSampleGrad(Wreck, WreckSampler, (float2(fmod(Two, Across), floor(Two / Across) + Down) + Own) / Across, SlopeX / Across, SlopeY / Across);
		float4 Film = lerp(Is, Next, Part);
		float Side = abs(Light.x);
		Lit *= WreckGain * (Side * (Light.x >= 0.0 ? Film.r : Film.b) + Light.y * Film.g + (1.0 - Side - Light.y) * 0.5 * (Film.r + Film.b));
		There *= Film.a;
	}
	else if (Shows.x > 4.5)
	{
		bool bFling = Shows.x > 8.5;
		float2 Grid = float2(bFling ? 8.0 : 16.0, 8.0);
		float Count = Grid.x * Grid.y;
		float One = fmod(floor(Frame), Count);
		float Two = fmod(One + 1.0, Count);
		float2 AtIs = (float2(fmod(One, Grid.x), floor(One / Grid.x)) + Own) / Grid;
		float2 AtNext = (float2(fmod(Two, Grid.x), floor(Two / Grid.x)) + Own) / Grid;
		float4 Film = float4(0.0, 0.0, 0.0, 0.0);
		[branch]
		if (bFling)
		{
			Film = lerp(Texture2DSampleGrad(Fling, FlingSampler, AtIs, SlopeX / Grid, SlopeY / Grid), Texture2DSampleGrad(Fling, FlingSampler, AtNext, SlopeX / Grid, SlopeY / Grid), Part);
		}
		else
		{
			Film = lerp(Texture2DSampleGrad(Water, WaterSampler, AtIs, SlopeX / Grid, SlopeY / Grid), Texture2DSampleGrad(Water, WaterSampler, AtNext, SlopeX / Grid, SlopeY / Grid), Part);
		}
		float Side = abs(Light.x);
		float Lights = Side * (Light.x >= 0.0 ? Film.r : Film.b) + Light.y * Film.g + (1.0 - Side - Light.y) * 0.5 * (Film.r + Film.b);
		Lights = saturate(1.12 * pow(max(Lights, 0.0), 1.9));
		Lit *= WaterShade + (1.0 - WaterShade) * Lights;
		float Thin = 1.0 - saturate((Film.a - Wear.x) / max(1.0 - Wear.x, 0.02));
		float Low = bFling ? 1.5 : 1.0;
		float Gone = 1.0 - saturate((1.0 - Own.y) * 6.0 / Low);
		float Edge = 2.0 * Own.x - 1.0;
		float Broad = bFling ? 2.667 : 1.0;
		float Rag = 0.5 + 0.3 * sin(17.0 * Broad * Own.x + 0.21 * Frame) + 0.2 * sin(41.0 * Broad * Own.x - 0.33 * Frame);
		float Stands = smoothstep(0.0, 1.0, (1.0 - 0.015 * Low - Own.y) / (Low * (0.012 + (0.06 + 0.08 * Edge * Edge) * Rag)));
		There *= (1.0 - Thin * sqrt(Thin)) * (1.0 - Wear.y * Gone * Gone) * Stands;
	}
	else
	{
		bool bSmoke = Shows.x > 1.5;
		float Count = bSmoke ? 128.0 : 64.0;
		float2 Grid = float2(16.0, bSmoke ? 16.0 : 8.0);
		float From = bSmoke ? 8.0 : 0.0;
		float One = fmod(floor(Frame), Count);
		float Two = fmod(One + 1.0, Count);
		float4 Is = Texture2DSampleGrad(Fire, FireSampler, (float2(fmod(One, 16.0), floor(One / 16.0) + From) + Own) / Grid, SlopeX / Grid, SlopeY / Grid);
		float4 Next = Texture2DSampleGrad(Fire, FireSampler, (float2(fmod(Two, 16.0), floor(Two / 16.0) + From) + Own) / Grid, SlopeX / Grid, SlopeY / Grid);
		float4 Film = lerp(Is, Next, Part);
		if (bSmoke)
		{
			float Aside = Light.x >= 0.0 ? Film.r : saturate(Film.g + Film.b - Film.r);
			float Thin = 1.0 - saturate((Film.a - Wear.x) / (1.0 - 0.4 * Wear.x));
			float Lights = 1.0 - abs(Light.x) * (1.0 - Aside) - Light.y * (1.0 - Film.g);
			Lit = Lit * pow(max(Lights, 0.0), 1.4) + UnderGlow * (Film.b * sqrt(Film.b) * Wear.y);
			There *= 1.0 - Thin * Thin * Thin;
		}
		else
		{
			float3 Glow = pow(max(Film.rgb, 0.0), 2.2);
			float Smoke = saturate((Glow.b - 0.17 * Glow.r) * 1.35);
			Lit *= max(Glow - Smoke * (1.0 - Light.x) * float3(1.0, 0.94, 0.89), 0.0) * FlameGain;
			There *= Film.a;
		}
	}
}
Seen = saturate(There);
return max(Lit, 0.0) * Tint;
"""


def build_sea_film():
    """M_SeaFilm, the sea battle's fires and its columns of water as moving pictures (release 2, the row "splashfilm"; the
    owner, 24 December 2026, on all graphics: "Make it look great", "Make this the new go forward standard"). M_SeaFire, and
    besides it a shell's or a bomb's column of water out of T_SeaSplash and what a blast throws off a ship out of T_ShipDebris
    ("The debris doesn't look good", 25 December). What each piece shows comes with its points, as M_SeaFire's. The game takes
    the debris for filmed where this has a texture named Wreck (FBattleEffects::SetFilm), so one built before it still serves;
    and so what a hit in the sea flings out on every side, out of T_SeaFling, where it has one named Fling ("Make the water
    missed shots dramatic", 25 December)."""
    m = new_material("M_SeaFilm")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fires, columns = sea_fire_sheet(), sea_film_sheet("T_SeaSplash", "sea_splash", "make_sheet.sh")
    debris = sea_film_sheet("T_ShipDebris", "ship_debris", "make_sheet.sh")
    flung = sea_film_sheet("T_SeaFling", "sea_splash", "make_sheet.sh")
    fire = node(m, unreal.MaterialExpressionTextureObjectParameter, -1150, -500, parameter_name="Fire", texture=fires, sampler_type=sampler_for(fires))
    water = node(m, unreal.MaterialExpressionTextureObjectParameter, -1150, -250, parameter_name="Water", texture=columns, sampler_type=sampler_for(columns))
    wreck = node(m, unreal.MaterialExpressionTextureObjectParameter, -1150, -750, parameter_name="Wreck", texture=debris, sampler_type=sampler_for(debris))
    fling = node(m, unreal.MaterialExpressionTextureObjectParameter, -1150, -1000, parameter_name="Fling", texture=flung, sampler_type=sampler_for(flung))
    spot, shows, light, wear = (node(m, unreal.MaterialExpressionTextureCoordinate, -1450, 150 * k, coordinate_index=k) for k in range(4))
    paint = node(m, unreal.MaterialExpressionVertexColor, -1150, 350)
    rgb = lambda name, value, y: node_from(m, unreal.MaterialExpressionComponentMask, vector(m, name, value, -1350, y), -1150, y, r=True, g=True, b=True, a=False)
    look = custom(m, -600, 0, "SeaFilmLook", SEA_FILM_LOOK_HLSL,
                  {"Fire": fire, "Water": water, "Wreck": wreck, "Fling": fling, "Spot": spot, "Shows": shows, "Light": light, "Wear": wear, "Paint": paint, "PaintSeen": (paint, "A"),
                   "Brightness": scalar(m, "Brightness", 1.0, -1150, 550), "Opacity": scalar(m, "Opacity", 1.0, -1150, 650),
                   "FlameGain": scalar(m, "FlameGain", 3.0, -1150, 750), "UnderGlow": rgb("UnderGlow", (0.55, 0.15, 0.022, 1.0), 900),
                   "WaterShade": rgb("WaterShade", (0.15, 0.20, 0.25, 1.0), 1050), "Tint": rgb("Tint", (1.0, 1.0, 1.0, 1.0), 1200),
                   "WreckGain": scalar(m, "WreckGain", 1.6, -1150, 1350)},
                  (("Seen", unreal.CustomMaterialOutputType.CMOT_FLOAT1),))
    to_property(look, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_property(sea_touch(m, look, "Seen", spot, shows), "", unreal.MaterialProperty.MP_OPACITY)
    # (marks where its pieces are, as M_BattlePuffs does)
    m.set_editor_property("allow_translucent_custom_depth_writes", True)
    m.set_editor_property("opacity_mask_clip_value", 0.1)
    finish(m)


def build_sea_film_or_tell():
    """Without M_SeaFilm the sea battle draws with M_SeaFire and its columns of water as before: whatever goes wrong in it is
    told, and the rest of the content is built as before."""
    import traceback
    try:
        build_sea_film()
    except Exception:
        unreal.log_error("Theater Command: M_SeaFilm was not built (the sea battle's columns of water stand as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_SeaFilm"):
                eal.delete_asset(f"{MATERIALS}/M_SeaFilm")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_SeaFilm could not be removed:\n" + traceback.format_exc())


# What a piece of the land or air battle's kit looks like (build_battle_fire): as M_BattlePuffs draws it, or, where it says
# that it shows a picture (Shows.x over 0: TheaterFx::Battle::Films), a flame's own colour and edge out of the battle's own
# sheet, or a billow of the sea fire's smoke out of the lower half of T_SeaFire (Shows.x 2), lit and worn as M_SeaFire's is
# (SEA_FIRE_LOOK_HLSL, the same sums), each at the picture it is at blended into the next. Every point of a piece says the
# same, so plain smoke, dust and flashes skip the reads. (the slopes are taken before the branch, where every pixel has them)
# CloseBy 1 (FBattleEffects, tc.Battle.CloseSmoke; land battles alone): where smoke or a burst is so near the lens that a dot
# of its picture (256 across) is wider than a pixel, the place it is read at is shaken by four waves of eddies smaller than a
# dot, each wave's lattice turned against the last one's (else its squares are seen), and they thicken and thin it a little
# where it is half thick; a solid part stays solid. Off, or from farther away, it is the same to the last bit.
BATTLE_FIRE_LOOK_HLSL = """
float3 Lit = pow(max(Paint, 0.0), 2.2) * Brightness;
float There = PaintSeen * Opacity;
float2 SlopeX = ddx(Spot);
float2 SlopeY = ddy(Spot);
float2 Place = Spot;
float Fine = 0.0;
float Size = 256.0 * sqrt(abs(SlopeX.x * SlopeY.y - SlopeX.y * SlopeY.x));
float Nearness = Shows.x > 0.5 && abs(Shows.x - 3.0) > 0.5 ? CloseBy * saturate(1.5 - 2.5 * Size) : 0.0;
[branch]
if (Nearness > 0.0)
{
	float2 Dot = Spot * 256.0;
	float2 Shake = float2(0.0, 0.0);
	float2 Turn = 1.2 * float2(cos(Shows.y * 0.0490874), sin(Shows.y * 0.0490874));
	float Long = 3.5;
	for (int Wave = 0; Wave < 4; ++Wave)
	{
		float Holds = saturate(Long / max(Size, 0.0001) / 3.0 - 1.0);
		Dot = float2(0.8 * Dot.x - 0.6 * Dot.y, 0.6 * Dot.x + 0.8 * Dot.y);
		float2 At = Dot / Long + float2(17.3, 9.1) * Wave + Turn * (Wave + 1) + float2(Fine, 0.0);
		float2 Cell = floor(At);
		float2 In = At - Cell;
		In = In * In * (3.0 - 2.0 * In);
		float4 Cx = Cell.x + float4(0.0, 1.0, 0.0, 1.0);
		float4 Cy = Cell.y + float4(0.0, 0.0, 1.0, 1.0);
		float4 Da = frac(Cx * 0.1031);
		float4 Db = frac(Cy * 0.1030);
		float4 Dc = frac(Cx * 0.0973);
		float4 Dd = Da * (Db + 33.33) + Db * (Dc + 33.33) + Dc * (Da + 33.33);
		Da += Dd;
		Db += Dd;
		Dc += Dd;
		float4 Share = float4((1.0 - In.x) * (1.0 - In.y), In.x * (1.0 - In.y), (1.0 - In.x) * In.y, In.x * In.y);
		float2 Dice = 2.0 * float2(dot(frac((Da + Db) * Dc), Share), dot(frac((Da + Dc) * Db), Share)) - 1.0;
		Shake += Dice * (0.26 * Long * Holds);
		Fine += (Dice.x - Dice.y) * 0.5 * Holds;
		Long *= 0.47;
	}
	Place += Shake * (Nearness / 256.0);
	Fine *= Nearness;
}
[branch]
if (Shows.x > 0.5)
{
	float2 Own = clamp(Place, 0.004, 0.996);
	float Frame = Shows.y + 0.01;
	float Part = frac(Frame);
	[branch]
	if (Shows.x > 2.5)
	{
		float2 Grid = float2(Across, 64.0 / Across);
		float One = fmod(floor(Frame), 64.0);
		float Two = fmod(One + 1.0, 64.0);
		float4 Is = Texture2DSampleGrad(Sheet, SheetSampler, (float2(fmod(One, Across), floor(One / Across)) + Own) / Grid, SlopeX / Grid, SlopeY / Grid);
		float4 Next = Texture2DSampleGrad(Sheet, SheetSampler, (float2(fmod(Two, Across), floor(Two / Across)) + Own) / Grid, SlopeX / Grid, SlopeY / Grid);
		float4 Film = lerp(Is, Next, Part);
		float3 Fire = pow(max(Film.rgb, 0.0), 2.2);
		float Soot = saturate((Fire.b - 0.17 * Fire.r) * 1.35);
		Lit *= max(Fire - Soot * (1.0 - Light.x) * float3(1.0, 0.94, 0.89), 0.0) * FlameGain;
		There *= Film.a;
	}
	else
	{
		float One = fmod(floor(Frame), 128.0);
		float Two = fmod(One + 1.0, 128.0);
		float4 Is = Texture2DSampleGrad(Smoke, SmokeSampler, (float2(fmod(One, 16.0), floor(One / 16.0) + 8.0) + Own) / 16.0, SlopeX / 16.0, SlopeY / 16.0);
		float4 Next = Texture2DSampleGrad(Smoke, SmokeSampler, (float2(fmod(Two, 16.0), floor(Two / 16.0) + 8.0) + Own) / 16.0, SlopeX / 16.0, SlopeY / 16.0);
		float4 Film = lerp(Is, Next, Part);
		float Aside = Light.x >= 0.0 ? Film.r : saturate(Film.g + Film.b - Film.r);
		float Thin = 1.0 - saturate((Film.a - Wear.x) / (1.0 - 0.4 * Wear.x));
		float Lights = 1.0 - abs(Light.x) * (1.0 - Aside) - Light.y * (1.0 - Film.g);
		Lit = Lit * pow(max(Lights, 0.0), 1.4) * (1.0 + 0.11 * Fine) + UnderGlow * (Film.b * sqrt(Film.b) * Wear.y);
		float Thick = 1.0 - Thin * Thin * Thin;
		There *= saturate(Thick + Fine * Thick * (1.0 - Thick));
	}
}
Seen = saturate(There);
return max(Lit, 0.0) * Tint;
"""


# What M_LandFilm does before that (build_battle_fire): where Shows.x is 6 the piece is a shell burst in the ground, out of a
# sheet of its own: two films of 64 pictures, sixteen to a row (TheaterFx::Battle::SetFilmBursts; Tools/land_burst). A picture
# holds how much light comes back from each spot from the right (red), from above (green) and from the left (blue), less from
# black smoke than from dust; what gives none back is not black but has the sky's own light in it, BurstShade. Its alpha is
# what it hides, eaten from its thin edges in by Wear.x as the smoke goes. Where Shows.x is 9 it is a big gun's smoke, held the
# same way in the sheet of its own: 64 pictures twice as wide as high, eight to a row (SetFilmShots; Tools/land_muzzle).
LAND_FILM_BURST_HLSL = """
[branch]
if (Shows.x > 5.5)
{
	float2 Own = clamp(Place, 0.004, 0.996);
	float Frame = Shows.y + 0.01;
	float4 Is;
	float4 Next;
	[branch]
	if (Shows.x > 8.5)
	{
		float One = fmod(floor(Frame), 64.0);
		float Two = fmod(One + 1.0, 64.0);
		Is = Texture2DSampleGrad(Shot, ShotSampler, (float2(fmod(One, 8.0), floor(One / 8.0)) + Own) / 8.0, SlopeX / 8.0, SlopeY / 8.0);
		Next = Texture2DSampleGrad(Shot, ShotSampler, (float2(fmod(Two, 8.0), floor(Two / 8.0)) + Own) / 8.0, SlopeX / 8.0, SlopeY / 8.0);
	}
	else
	{
		float2 Grid = float2(16.0, 8.0);
		float One = fmod(floor(Frame), 128.0);
		float Two = fmod(One + 1.0, 128.0);
		Is = Texture2DSampleGrad(Burst, BurstSampler, (float2(fmod(One, 16.0), floor(One / 16.0)) + Own) / Grid, SlopeX / Grid, SlopeY / Grid);
		Next = Texture2DSampleGrad(Burst, BurstSampler, (float2(fmod(Two, 16.0), floor(Two / 16.0)) + Own) / Grid, SlopeX / Grid, SlopeY / Grid);
	}
	float4 Film = lerp(Is, Next, frac(Frame));
	float Side = abs(Light.x);
	float Lights = Side * (Light.x >= 0.0 ? Film.r : Film.b) + Light.y * Film.g + (1.0 - Side - Light.y) * 0.5 * (Film.r + Film.b);
	Lights = saturate(1.5 * pow(max(Lights, 0.0), 1.2));
	Lit *= (BurstShade + (1.0 - BurstShade) * Lights) * (1.0 + 0.11 * Fine);
	float Worn = Shows.x < 8.5 ? max(Wear.x, saturate((Wear.y - (1.0 - Own.y)) / 0.2)) : Wear.x;
	float Thin = 1.0 - saturate((Film.a - Worn) / max(1.0 - Worn, 0.02));
	float Thick = 1.0 - Thin * sqrt(Thin);
	There *= saturate(Thick + Fine * Thick * (1.0 - Thick));
}
else
"""
LAND_FILM_LOOK_HLSL = BATTLE_FIRE_LOOK_HLSL.replace("[branch]\nif (Shows.x > 0.5)\n", LAND_FILM_BURST_HLSL.lstrip("\n") + "[branch]\nif (Shows.x > 0.5)\n", 1)
# (a gun's smoke is twice as wide as high: the close smoke's own dots are as square on it as on the others)
for _was, _is in (("float Size = 256.0 * ", "float2 Dots = Shows.x > 8.5 ? float2(512.0, 256.0) : float2(256.0, 256.0);\nfloat Size = sqrt(Dots.x * Dots.y) * "),
                  ("float2 Dot = Spot * 256.0;", "float2 Dot = Spot * Dots;"), ("Place += Shake * (Nearness / 256.0);", "Place += Shake * Nearness / Dots;")):
    assert LAND_FILM_LOOK_HLSL.count(_was) == 1, _was
    LAND_FILM_LOOK_HLSL = LAND_FILM_LOOK_HLSL.replace(_was, _is)


def battle_fire_sheet(name, maker="battle_fire", script="make_sheets.sh"):
    """One of the sheets that Tools/battle_fire/make_sheets.sh paints (kept beside its makers; or another maker's): brought in
    under /Game/Campaign/Textures/Battle as plain numbers, BC7, always whole in memory, as the sea fire's is."""
    import os
    folder = "/Game/Campaign/Textures/Battle"
    source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", maker, name + ".png")
    if not os.path.isfile(source):
        raise RuntimeError(f"{source} is missing: run Tools/{maker}/{script}")
    task = unreal.AssetImportTask()
    for key, value in (("filename", source), ("destination_path", folder), ("destination_name", name), ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    asset_tools.import_asset_tasks([task])
    texture = unreal.load_asset(f"{folder}/{name}")
    if texture is None:
        raise RuntimeError(f"{folder}/{name} was not imported")
    texture.set_editor_property("srgb", False)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    texture.set_editor_property("never_stream", True)
    eal.save_asset(texture.get_path_name(), only_if_is_dirty=False)
    unreal.log(f"Theater Command: wrote {texture.get_path_name()}")
    return texture


def build_battle_fire(name, sheet_name, across, soft, bursts=False):
    """M_LandFire and M_AirFire, the land and air battles' fires as moving pictures (release 2, the rows "landfire" and
    "airfire"; the owner, 24 December 2026, of the sea's filmed fire: "Can we have that same fire in air and land
    battles?"). Every piece as M_BattlePuffs draws it (soft: as M_BattlePuffsSoft does, thinning out within FadeCm of the
    ground or a hull), and a piece may show a picture of a flame out of its sheet, pictures standing Across to a row, or of
    the smoke those flames turn into, out of T_SeaFire (FBattleEffects::OfferFilmFires; TheaterFx::Battle::SetFilmFires).
    bursts: M_LandFilm, which is M_LandFire and besides it shows a shell burst out of T_LandBurst and a big gun's smoke out of
    T_LandShot (release 2, the rows "shellfilm" and "gunfilm"; the owner, 24 December 2026, on all graphics: "Make it look
    great")."""
    m = new_material(name)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    texture = battle_fire_sheet(sheet_name)
    sheet = node(m, unreal.MaterialExpressionTextureObjectParameter, -1150, -250, parameter_name="Sheet", texture=texture, sampler_type=sampler_for(texture))
    billows = sea_fire_sheet()
    smoke = node(m, unreal.MaterialExpressionTextureObjectParameter, -1150, -500, parameter_name="Smoke", texture=billows, sampler_type=sampler_for(billows))
    spot, shows, light, wear = (node(m, unreal.MaterialExpressionTextureCoordinate, -1450, 150 * k, coordinate_index=k) for k in range(4))
    paint = node(m, unreal.MaterialExpressionVertexColor, -1150, 350)
    rgb = lambda name, value, y: node_from(m, unreal.MaterialExpressionComponentMask, vector(m, name, value, -1350, y), -1150, y, r=True, g=True, b=True, a=False)
    own = {}
    if bursts:
        thrown = battle_fire_sheet("T_LandBurst", "land_burst", "make_sheet.sh")
        fired = battle_fire_sheet("T_LandShot", "land_muzzle", "make_sheet.sh")
        own = {"Burst": node(m, unreal.MaterialExpressionTextureObjectParameter, -1150, -750, parameter_name="Burst", texture=thrown, sampler_type=sampler_for(thrown)),
               "Shot": node(m, unreal.MaterialExpressionTextureObjectParameter, -1150, -1000, parameter_name="Shot", texture=fired, sampler_type=sampler_for(fired)),
               "BurstShade": rgb("BurstShade", (0.14, 0.15, 0.17, 1.0), 1200)}
    look = custom(m, -600, 0, name[2:] + "Look", LAND_FILM_LOOK_HLSL if bursts else BATTLE_FIRE_LOOK_HLSL,
                  own | {"Sheet": sheet, "Smoke": smoke, "Spot": spot, "Shows": shows, "Light": light, "Wear": wear, "Paint": paint, "PaintSeen": (paint, "A"),
                   "Across": node(m, unreal.MaterialExpressionConstant, -1150, 450, r=float(across)),
                   "Brightness": scalar(m, "Brightness", 1.0, -1150, 550), "Opacity": scalar(m, "Opacity", 1.0, -1150, 650),
                   "CloseBy": scalar(m, "CloseBy", 0.0, -1150, 700),
                   "FlameGain": scalar(m, "FlameGain", 3.0, -1150, 750), "UnderGlow": rgb("UnderGlow", (0.55, 0.15, 0.022, 1.0), 900),
                   "Tint": rgb("Tint", (1.0, 1.0, 1.0, 1.0), 1050)}, (("Seen", unreal.CustomMaterialOutputType.CMOT_FLOAT1),))
    to_property(look, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if soft:
        # (as M_BattlePuffsSoft: how far in front of the opaque world this pixel is, as a share of FadeCm)
        gap = node(m, unreal.MaterialExpressionSubtract, -700, 480)
        connect(node(m, unreal.MaterialExpressionSceneDepth, -900, 440), "", gap, "A")
        connect(node(m, unreal.MaterialExpressionPixelDepth, -900, 540), "", gap, "B")
        share = node(m, unreal.MaterialExpressionDivide, -550, 480)
        connect(gap, "", share, "A")
        connect(scalar(m, "FadeCm", 10.0, -700, 600), "", share, "B")
        touch = one_in(m, unreal.MaterialExpressionSaturate, share, -400, 480)
        faded = node(m, unreal.MaterialExpressionMultiply, -250, 300)
        connect(look, "Seen", faded, "A")
        connect(touch, "", faded, "B")
        to_property(faded, "", unreal.MaterialProperty.MP_OPACITY)
    else:
        to_property(look, "Seen", unreal.MaterialProperty.MP_OPACITY)
    # (marks where its pieces are, as M_BattlePuffs does)
    m.set_editor_property("allow_translucent_custom_depth_writes", True)
    m.set_editor_property("opacity_mask_clip_value", 0.1)
    finish(m)


def build_battle_fire_or_tell(name, *how):
    """The land and air battles' fires burn as before without these: whatever goes wrong in one is told, and the rest of the
    content is built as before."""
    import traceback
    try:
        build_battle_fire(name, *how)
    except Exception:
        unreal.log_error(f"Theater Command: {name} was not built (its battles' fires burn as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/{name}"):
                eal.delete_asset(f"{MATERIALS}/{name}")
        except Exception:
            unreal.log_error(f"Theater Command: and the half-built {name} could not be removed:\n" + traceback.format_exc())


# What a card of the war round a land battle looks like (build_land_veil): Battle/LandVeil lays them, Tools/land_film draws
# the same sums, and Tools/land_front/run.sh holds the numbers here to LandVeil's (Lamp 0.9, Open 0.6, OpenLeast 0.35,
# BurstFoot 0.34). Shows.x is 0 a soft round light, 2 a billow of the smoke in the lower half of T_SeaFire, 6 a shell burst
# out of T_LandBurst, 12 a stretch of a standing column out of T_LandPlume, whose film of 64 comes round to its beginning and
# rolls on from one picture to the next (each of the two read as far down or up as the smoke climbs between them: ClimbFoot
# 0.008, ClimbTop 0.003); Shows.y the picture, which stays within its own film of 64. The pictures are read a little inside
# their edges, the farther off the more: a card eight pixels wide would have its neighbours' rims in it. The colours are
# shares of the haze's own light, so a card stands in any day's air without the engine's haze over it.
LAND_VEIL_LOOK_HLSL = """
float2 SlopeX = ddx(Spot);
float2 SlopeY = ddy(Spot);
float Rim = clamp(max(length(SlopeX), length(SlopeY)), 0.004, 0.45);
float2 Own = clamp(Spot, Rim, 1.0 - Rim);
float Shown = 0.0;
float3 Lit = float3(1.0, 1.0, 1.0);
float3 Air = Haze;
Quick = 1.0;
[branch]
if (Shows.x > 0.5)
{
	float Frame = Shows.y + 0.01;
	float One = fmod(floor(Frame), 128.0);
	float Two = min(One + 1.0, One < 63.5 ? 63.0 : 127.0);
	float Part = frac(Frame);
	float2 First = float2(fmod(One, 16.0), floor(One / 16.0)) + Own;
	float2 Then = float2(fmod(Two, 16.0), floor(Two / 16.0)) + Own;
	[branch]
	if (Shows.x > 13.5)
	{
		float2 Grid = float2(16.0, 8.0);
		float Now = fmod(floor(Shows.y), 64.0);
		float After = fmod(Now + 1.0, 64.0);
		float2 Edge = clamp(max(abs(SlopeX), abs(SlopeY)), float2(0.004, 0.002), 0.2);
		float2 In = clamp(Spot, Edge, 1.0 - Edge);
		float4 Is = Texture2DSampleGrad(Smoke, SmokeSampler, (float2(fmod(Now, 16.0), floor(Now / 16.0)) + In) / Grid, SlopeX / Grid, SlopeY / Grid);
		float4 Next = Texture2DSampleGrad(Smoke, SmokeSampler, (float2(fmod(After, 16.0), floor(After / 16.0)) + In) / Grid, SlopeX / Grid, SlopeY / Grid);
		float4 Film = lerp(Is, Next, frac(Shows.y));
		Lit = pow(max(Film.rgb, 0.0), 2.2) * FlameGain;
		float Tip = saturate((Spot.y - 0.7) / (0.285 * 0.55));
		float Rims = saturate(min(Spot.x, 1.0 - Spot.x) / 0.14);
		float Burns = saturate((Film.r - 0.20) / 0.22);
		Shown = Film.a * Tip * Tip * (3.0 - 2.0 * Tip) * Rims * Rims * (3.0 - 2.0 * Rims) * (0.12 + 0.88 * Burns);
		Air = float3(1.0, 1.0, 1.0);
		Quick = 30.0;
	}
	else if (Shows.x > 11.5)
	{
		float2 Grid = float2(16.0, 4.0);
		float Whole = floor(Shows.y);
		float Goes = Shows.y - Whole;
		float Now = fmod(Whole, 64.0);
		float After = fmod(Whole + 1.0, 64.0);
		float Climbs = lerp(0.003, 0.008, saturate(Spot.y) * saturate(Spot.y));
		float2 Edge = clamp(max(abs(SlopeX), abs(SlopeY)), float2(0.004, 0.002), 0.45);
		float2 Low = clamp(Spot + float2(0.0, Goes * Climbs), Edge, 1.0 - Edge);
		float2 High = clamp(Spot - float2(0.0, (1.0 - Goes) * Climbs), Edge, 1.0 - Edge);
		float4 Is = Texture2DSampleGrad(Plume, PlumeSampler, (float2(fmod(Now, 16.0), floor(Now / 16.0)) + Low) / Grid, SlopeX / Grid, SlopeY / Grid);
		float4 Next = Texture2DSampleGrad(Plume, PlumeSampler, (float2(fmod(After, 16.0), floor(After / 16.0)) + High) / Grid, SlopeX / Grid, SlopeY / Grid);
		float4 Film = lerp(Is, Next, Goes);
		float Side = abs(Light.x);
		float Lights = Side * (Light.x >= 0.0 ? Film.r : Film.b) + Light.y * Film.g + (1.0 - Side - Light.y) * 0.5 * (Film.r + Film.b);
		float Give = saturate(1.5 * pow(max(Lights, 0.0), 1.2));
		Lit = float3(Give, Give, Give);
		float Thin = 1.0 - saturate((Film.a - Wear.x) / max(1.0 - Wear.x, 0.02));
		Shown = 1.0 - Thin * sqrt(Thin);
	}
	else if (Shows.x > 5.5)
	{
		float2 Grid = float2(16.0, 8.0);
		float4 Is = Texture2DSampleGrad(Burst, BurstSampler, First / Grid, SlopeX / Grid, SlopeY / Grid);
		float4 Next = Texture2DSampleGrad(Burst, BurstSampler, Then / Grid, SlopeX / Grid, SlopeY / Grid);
		float4 Film = lerp(Is, Next, Part);
		float Side = abs(Light.x);
		float Lights = Side * (Light.x >= 0.0 ? Film.r : Film.b) + Light.y * Film.g + (1.0 - Side - Light.y) * 0.5 * (Film.r + Film.b);
		Lit = BurstShade + (1.0 - BurstShade) * saturate(1.5 * pow(max(Lights, 0.0), 1.2));
		float Thin = 1.0 - saturate((Film.a - Wear.x) / max(1.0 - Wear.x, 0.02));
		Shown = 1.0 - Thin * sqrt(Thin);
		float Low = saturate((1.0 - Spot.y) / 0.34);
		Shown *= Low * Low * (3.0 - 2.0 * Low);
	}
	else
	{
		float2 Below = float2(0.0, 8.0);
		float4 Is = Texture2DSampleGrad(Smoke, SmokeSampler, (First + Below) / 16.0, SlopeX / 16.0, SlopeY / 16.0);
		float4 Next = Texture2DSampleGrad(Smoke, SmokeSampler, (Then + Below) / 16.0, SlopeX / 16.0, SlopeY / 16.0);
		float4 Film = lerp(Is, Next, Part);
		float Aside = Light.x >= 0.0 ? Film.r : saturate(Film.g + Film.b - Film.r);
		float Lights = 1.0 - abs(Light.x) * (1.0 - Aside) - Light.y * (1.0 - Film.g);
		float Give = pow(max(Lights, 0.0), 1.4);
		Lit = float3(Give, Give, Give);
		float Thin = 1.0 - saturate((Film.a - Wear.x) / (1.0 - 0.4 * Wear.x));
		Shown = 1.0 - Thin * Thin * Thin;
	}
	if (Shows.x < 13.5) Lit = 0.9 * Lit + 0.6 * (0.35 + 0.65 * Lit);
}
else
{
	float2 Off = 2.0 * Spot - 1.0;
	float Near = saturate(1.0 - length(Off));
	Shown = Near * (2.0 - Near);
	Shown *= Shown;
}
Seen = saturate(Shown * PaintSeen * Opacity);
return max(Paint, 0.0) * Wear.y * Air * Lit * Brightness;
"""


def build_land_veil():
    """M_LandVeil (release 2, the rows "farfront" and "battlesmoke"; Brian, 25 December 2026: "i want the air battles to be
    grand and epic feeling", "do the same for land battles and sea battles"): the smoke columns, gun flashes and far shell
    bursts on a land battle's skyline and the smoke that gathers over a long fight, one mesh and one draw each
    (Battle/LandBattleWar.cpp). Light of its own, see-through, one coat; the engine's haze is not laid over it, as its
    colours have the day's haze in them ("Haze"); a burning field's flames (the row "fieldfires", LandGrassFire: Shows.x 14, the
    upper half of T_SeaFire) are a light of their own and take none. It thins out within "FadeCm" of the ground or a hull behind it."""
    m = new_material("M_LandVeil")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    try:
        m.set_editor_property("use_translucency_vertex_fog", False)
    except Exception:
        unreal.log_warning("Theater Command: M_LandVeil: the engine's haze cannot be kept off it; it stands a little paler")
    billows = sea_fire_sheet()
    smoke = node(m, unreal.MaterialExpressionTextureObjectParameter, -1150, -500, parameter_name="Smoke", texture=billows, sampler_type=sampler_for(billows))
    thrown = battle_fire_sheet("T_LandBurst", "land_burst", "make_sheet.sh")
    burst = node(m, unreal.MaterialExpressionTextureObjectParameter, -1150, -750, parameter_name="Burst", texture=thrown, sampler_type=sampler_for(thrown))
    spot, shows, light, wear = (node(m, unreal.MaterialExpressionTextureCoordinate, -1450, 150 * k, coordinate_index=k) for k in range(4))
    standing = battle_fire_sheet("T_LandPlume", "land_plume", "make_sheet.sh")
    plume = node(m, unreal.MaterialExpressionTextureObjectParameter, -1150, -1000, parameter_name="Plume", texture=standing, sampler_type=sampler_for(standing))
    paint = node(m, unreal.MaterialExpressionVertexColor, -1150, 350)
    rgb = lambda name, value, y: node_from(m, unreal.MaterialExpressionComponentMask, vector(m, name, value, -1350, y), -1150, y, r=True, g=True, b=True, a=False)
    look = custom(m, -600, 0, "LandVeilLook", LAND_VEIL_LOOK_HLSL,
                  {"Smoke": smoke, "Burst": burst, "Plume": plume, "Spot": spot, "Shows": shows, "Light": light, "Wear": wear, "Paint": paint, "PaintSeen": (paint, "A"),
                   "Brightness": scalar(m, "Brightness", 1.0, -1150, 550), "Opacity": scalar(m, "Opacity", 1.0, -1150, 650),
                   "FlameGain": scalar(m, "FlameGain", 5.0, -1150, 1050), "Haze": rgb("Haze", (0.62, 0.66, 0.70, 1.0), 750), "BurstShade": rgb("BurstShade", (0.14, 0.15, 0.17, 1.0), 900)},
                  (("Seen", unreal.CustomMaterialOutputType.CMOT_FLOAT1), ("Quick", unreal.CustomMaterialOutputType.CMOT_FLOAT1)))
    to_property(look, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # (how far in front of the opaque world this pixel is, as a share of FadeCm: LandVeil's Contact)
    gap = node(m, unreal.MaterialExpressionSubtract, -700, 480)
    connect(node(m, unreal.MaterialExpressionSceneDepth, -900, 440), "", gap, "A")
    connect(node(m, unreal.MaterialExpressionPixelDepth, -900, 540), "", gap, "B")
    share = node(m, unreal.MaterialExpressionDivide, -550, 480)
    connect(gap, "", share, "A")
    connect(scalar(m, "FadeCm", 1200.0, -700, 600), "", share, "B")
    # (a flame is no bank of smoke: it ends within LandVeil's FlameContact, so many times sooner)
    sooner = node(m, unreal.MaterialExpressionMultiply, -480, 560)
    connect(share, "", sooner, "A")
    connect(look, "Quick", sooner, "B")
    touch = one_in(m, unreal.MaterialExpressionSaturate, sooner, -400, 480)
    faded = node(m, unreal.MaterialExpressionMultiply, -250, 300)
    connect(look, "Seen", faded, "A")
    connect(touch, "", faded, "B")
    to_property(faded, "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)


def build_land_veil_or_tell():
    """Without M_LandVeil a land battle has no war on its skyline and no smoke lying over it, as before: whatever goes wrong in
    it is told, and the rest of the content is built as before."""
    import traceback
    try:
        build_land_veil()
    except Exception:
        unreal.log_error("Theater Command: M_LandVeil was not built (the land battle's skyline stays empty, as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_LandVeil"):
                eal.delete_asset(f"{MATERIALS}/M_LandVeil")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_LandVeil could not be removed:\n" + traceback.format_exc())


# The fire's spread, after the scene's grade: in the post-process input (the picture as the screen shows it), a pixel
# the kit marked and the opaque world does not hide has its colour spread from its own grey by Spread when it is fire's
# (orange to yellow, deep in colour, or bright and a little coloured) or a bluish-green light (bright and coloured: a
# Soviet tracer, which the grade leaves grey-green; red is fire's hue already, a field's greens are yellow-green, and
# blue and violet are the sky's, all left alone). The whitest are left as they are (a white-hot core stays as ruled). Warm raises green on fire's orange only
# (on yellow it went lime, on the sky cyan: the pre-check). All else is left as it was. "heat" feathers it, so there
# is no seam at a flame's edge. tools/battle-fx/land_grade.py is the same sums.
FIRE_SPREAD_HLSL = """
float3 c = saturate(C.rgb);
if (!(Marked.r < MarkFar && Marked.r <= Solid.r * 1.001 + 1.0) || Spread <= 1.0) return C.rgb;
float mx = max(c.r, max(c.g, c.b));
float mn = min(c.r, min(c.g, c.b));
float s = (mx - mn) / max(mx, 1e-4);
float hx = 2.0 * c.r - c.g - c.b;
float hy = 1.7320508 * (c.g - c.b);
float h = (abs(hx) + abs(hy) > 1e-5) ? degrees(atan2(hy, hx)) : 0.0;
float hue = smoothstep(-25.0, -12.0, h) * (1.0 - smoothstep(55.0, 65.0, h));
float y = dot(c, float3(0.2126, 0.7152, 0.0722));
float top = 1.0 - smoothstep(0.85, 0.95, y);
float fire = hue * max(smoothstep(0.30, 0.45, s), smoothstep(0.70, 0.85, y) * smoothstep(0.08, 0.18, s) * top);
float green = smoothstep(95.0, 108.0, h) * (1.0 - smoothstep(160.0, 175.0, h));
float lit = green * smoothstep(0.66, 0.78, y) * smoothstep(0.12, 0.20, s) * top;
float dim = smoothstep(0.01, 0.04, y);
float heat = max(fire, lit) * dim;
float3 o = y + (c - y) * (1.0 + (Spread - 1.0) * heat);
o.g *= 1.0 + (Warm - 1.0) * fire * dim * (1.0 - smoothstep(32.0, 42.0, h));
return saturate(o);
"""


def build_fire_spread():
    """Fire keeps its orange under a scene's grade (the art director, 22 November: the land battle's grade, made for
    its fields, drained a burning wreck's flame to salmon and peach). A post-process drawn after the tonemapper, so it
    works on the picture as the screen shows it: the kit's pixels are known by the custom depth its mesh writes
    (M_BattlePuffs), and of those only the fire-coloured are spread (FIRE_SPREAD_HLSL). Smoke, dust, earth and the
    field behind a thin flame stay as the grade left them. Added to a scene's lens by FBattleEffects::SetFireSpread."""
    m = new_material("M_FireSpread")
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    after = getattr(unreal.BlendableLocation, "BL_SCENE_COLOR_AFTER_TONEMAPPING", None)
    if after is None:
        after = unreal.BlendableLocation.BL_AFTER_TONEMAPPING  # (its name before 5.4; hidden, and not in python, since)
    m.set_editor_property("blendable_location", after)
    spread = node(m, unreal.MaterialExpressionCustom, -200, 0,
                  code=FIRE_SPREAD_HLSL,
                  description="FireSpread",
                  output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    names = ("C", "Marked", "Solid", "Spread", "Warm", "MarkFar")
    pins = []
    for name in names:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    spread.set_editor_property("inputs", pins)
    for name, which, y in (("C", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0, 0),
                           ("Marked", unreal.SceneTextureId.PPI_CUSTOM_DEPTH, 160),
                           ("Solid", unreal.SceneTextureId.PPI_SCENE_DEPTH, 320)):
        texture = node(m, unreal.MaterialExpressionSceneTexture, -600, y, scene_texture_id=which)
        connect(texture, "Color", spread, name)
    # (MarkFar: a custom depth this far or more is a pixel no piece marked; the cleared value is far beyond any battle)
    for name, default, y in (("Spread", 2.0, 480), ("Warm", 1.2, 600), ("MarkFar", 1.0e8, 720)):
        connect(scalar(m, name, default, -600, y), "", spread, name)
    to_property(spread, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)


# (M_BattlePuffs, the battle effects kit's: built when missing, or with TC_REBUILD=M_BattlePuffs or all. Without it the
# kit draws with M_Highlight in plain bytes, as before)
if REBUILD == "all" or "M_BattlePuffs" in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/M_BattlePuffs"):
    build_battle_puffs()
else:
    unreal.log(f"Theater Command: {MATERIALS}/M_BattlePuffs already exists, left alone")
# (M_SeaFire, the sea battle's fires as moving pictures (FBattleEffects::SetFilm): built when missing, or with
# TC_REBUILD=M_SeaFire or all, which also brings its sheet in again)
if REBUILD == "all" or "M_SeaFire" in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/M_SeaFire"):
    build_sea_fire_or_tell()
else:
    unreal.log(f"Theater Command: {MATERIALS}/M_SeaFire already exists, left alone")
# (M_SeaFilm, M_SeaFire with the shells' columns of water as moving pictures too (FBattleEffects::SetFilm): built when missing,
# or with TC_REBUILD=M_SeaFilm or all, which also brings its three sheets in again)
if REBUILD == "all" or "M_SeaFilm" in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/M_SeaFilm"):
    build_sea_film_or_tell()
else:
    unreal.log(f"Theater Command: {MATERIALS}/M_SeaFilm already exists, left alone")
# (M_LandFire and M_AirFire, the land and air battles' fires as moving pictures (FBattleEffects::OfferFilmFires): built when
# missing, or with TC_REBUILD=M_LandFire,M_AirFire or all, which also brings their sheets in again)
# (and M_LandFilm, which the land battle takes in M_LandFire's place where its shell bursts are filmed too: the same way)
for name, *how in (("M_LandFire", "T_LandFire", 8, True), ("M_LandFilm", "T_LandFire", 8, True, True), ("M_AirFire", "T_AirFire", 4, False)):
    if REBUILD == "all" or name in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/{name}"):
        build_battle_fire_or_tell(name, *how)
    else:
        unreal.log(f"Theater Command: {MATERIALS}/{name} already exists, left alone")
# (M_LandVeil, the war round a land battle (the rows "farfront" and "battlesmoke"): built when missing, or with
# TC_REBUILD=M_LandVeil or all, which also brings both its sheets in again)
if REBUILD == "all" or "M_LandVeil" in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/M_LandVeil"):
    build_land_veil_or_tell()
else:
    unreal.log(f"Theater Command: {MATERIALS}/M_LandVeil already exists, left alone")
# (M_TallyMark, the air battle's aces' marks: built when missing, or with TC_REBUILD=M_TallyMark or all. Without it no
# ace's victories are painted)
if REBUILD == "all" or "M_TallyMark" in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/M_TallyMark"):
    build_tally_mark()
else:
    unreal.log(f"Theater Command: {MATERIALS}/M_TallyMark already exists, left alone")
# (M_BattlePuffsSoft, the land battle's soft contact (FBattleEffects::SetSoftContact): M_BattlePuffs, fading where it
# meets the ground or a hull. The same: built when missing, or with TC_REBUILD=M_BattlePuffsSoft or all)
if REBUILD == "all" or "M_BattlePuffsSoft" in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/M_BattlePuffsSoft"):
    build_battle_puffs("M_BattlePuffsSoft", soft=True)
else:
    unreal.log(f"Theater Command: {MATERIALS}/M_BattlePuffsSoft already exists, left alone")

# (M_SeaSurf, release 2, the campaign map's surf (tc.Map.Surf): M_Sea with breakers rolling in on an open coast
# (build_sea, SEA_BREAKERS). Its own material, so that the sea without them pays nothing. The same: built when missing,
# or with TC_REBUILD=M_SeaSurf or all; after a change to build_sea, TC_REBUILD=M_Sea,M_SeaSurf remakes both. The map
# draws its sea with M_Sea when this one is not there, so whatever goes wrong in it is told, and the rest of the
# content is built as before.)
if REBUILD == "all" or "M_SeaSurf" in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/M_SeaSurf"):
    try:
        build_sea("M_SeaSurf", SEA_BREAKERS)
    except Exception:
        import traceback
        unreal.log_error("Theater Command: M_SeaSurf was not built (the map's sea is drawn without breakers, as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_SeaSurf"):
                eal.delete_asset(f"{MATERIALS}/M_SeaSurf")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_SeaSurf could not be removed:\n" + traceback.format_exc())
else:
    unreal.log(f"Theater Command: {MATERIALS}/M_SeaSurf already exists, left alone")
# (M_SeaTrue, release 2, the campaign map's true sea (tc.Map.TrueSea; build_sea_true, SEA_TRUE) and its two pictures. The same:
# built when missing, or with TC_REBUILD=M_SeaTrue or all, which also brings the pictures in again. The map draws its sea with
# M_Sea when this one is not there.)
if REBUILD == "all" or "M_SeaTrue" in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/M_SeaTrue"):
    try:
        build_sea_true()
    except Exception:
        import traceback
        unreal.log_error("Theater Command: M_SeaTrue was not built (the map's sea is drawn as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_SeaTrue"):
                eal.delete_asset(f"{MATERIALS}/M_SeaTrue")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_SeaTrue could not be removed:\n" + traceback.format_exc())
else:
    unreal.log(f"Theater Command: {MATERIALS}/M_SeaTrue already exists, left alone")
# (M_WakeTrue, release 2, the torn foam of the fleets' wakes on that sea (tc.Map.TrueShips; build_wake_true). The same: built when
# missing, or with TC_REBUILD=M_WakeTrue or all. The map lays M_Wake's foam when this one is not there.)
if REBUILD == "all" or "M_WakeTrue" in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/M_WakeTrue"):
    try:
        build_wake_true()
    except Exception:
        import traceback
        unreal.log_error("Theater Command: M_WakeTrue was not built (the fleets' wakes are drawn as before):\n" + traceback.format_exc())
        try:
            if eal.does_asset_exist(f"{MATERIALS}/M_WakeTrue"):
                eal.delete_asset(f"{MATERIALS}/M_WakeTrue")
        except Exception:
            unreal.log_error("Theater Command: and the half-built M_WakeTrue could not be removed:\n" + traceback.format_exc())
else:
    unreal.log(f"Theater Command: {MATERIALS}/M_WakeTrue already exists, left alone")
# (M_SeaUnder, release 2, the water as a film shows it from below (the row "seaunder"; build_sea_under): built when missing, or
# with TC_REBUILD=M_SeaUnder or all; after a change of Battle/SeaUnderInk.inl it has to be made again)
if REBUILD == "all" or "M_SeaUnder" in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/M_SeaUnder"):
    build_sea_under_or_tell()
else:
    unreal.log(f"Theater Command: {MATERIALS}/M_SeaUnder already exists, left alone")
# (M_FireSpread, the same: built when missing, or with TC_REBUILD=M_FireSpread or all. An M_BattlePuffs made before it
# came does not mark its pixels: TC_REBUILD=M_BattlePuffs,M_FireSpread once)
if REBUILD == "all" or "M_FireSpread" in REBUILD.split(",") or not eal.does_asset_exist(f"{MATERIALS}/M_FireSpread"):
    build_fire_spread()
else:
    unreal.log(f"Theater Command: {MATERIALS}/M_FireSpread already exists, left alone")
build_level()
unreal.log("Theater Command: content built")
