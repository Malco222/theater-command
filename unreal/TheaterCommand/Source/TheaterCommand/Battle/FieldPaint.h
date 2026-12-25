#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;

/**
 * The battles' own form of the campaign's painted surface (25 December 2026; Brian: "removing waste", "i dont want to
 * compromise the graphics but finding ways to make it run smoother"). M_MapSurface was made for the map and carries the
 * map's own parts: the fog of war, the weather's sky over a town, the greying by moonlight, a figure's rim, the paper's
 * tooth. A battle tells each to do nothing, but the chip still worked them out for every pixel of a house or a ship, seven
 * pictures read and some two hundred sums. Two forms leave them out and give the same picture to the last figure
 * (Tools/build_content.py, build_map_surface's "field"; Tools/sea_waves/field_paint_test.py):
 *   M_FieldSurface  what is coloured by its points and never worn: a land battle's houses, fences and gear, a stage's
 *                   ground, shallows and still sea.
 *   M_FieldSteel    what may be worn, with no unevenness of its own: the ships' steel.
 * They have none of the numbers "Drawn", "SkyOn", "Grey", "WakeTone", "FigureFill", "FigureSun" and "Tooth": what needs one
 * is made on M_MapSurface (the pilot's silk under his parachute, LandBattleAir.cpp).
 * "tc.Speed.FieldPaint" 1 uses them, 0 M_MapSurface as before; read as a battle opens. 0 as it comes: the sums are proven alike,
 * but the Mac has not timed it yet nor two stills of one moment been laid side by side there.
 */
namespace FieldPaint
{
	/** M_FieldSurface, or Map (M_MapSurface, already loaded) with the switch off or without it, said once. */
	UMaterialInterface* Surface(UMaterialInterface* Map);
	/** M_FieldSteel, the same. */
	UMaterialInterface* Steel(UMaterialInterface* Map);
}
