#pragma once

#include "CoreMinimal.h"

class UTexture2D;

/**
 * (Release 2, the campaign map's fourth round of the film look; Brian, 24 December 2026, of all the game's graphics: "Make
 * it look great", "Make this the new go forward standard on all graphics".) THE LAND AS IT LIES. Five looks, each its own
 * switch, each taken once a run:
 *   tc.Map.TrueWoods   the trees are painted leaf by leaf on cards that face the eye (MapCrowns.h), stand in stands with
 *                      glades between them, in copses among the fields and along the rivers, and lie on their own shade
 *                      (MapWoods.h). Needs M_MapWoods (Tools/build_content.sh makes it); without it the old trees stand.
 *   tc.Map.TrueFields  Europe's farmland in villages' lands, strips, hedges and tracks (MapFields.h) in place of a quilt
 *                      of one-toned blocks. Needs M_Land made again (its numbers FieldBond and FieldsCrisp); without them
 *                      the old quilt lies.
 *   tc.Map.TrueRivers  Europe's rivers swell and narrow, their banks are ragged and damp, sand lies inside their bends.
 *   tc.Map.TrueSmoke   smoke is billows that spread, tear and thin away, and a fire is flames under them (MapSmoke.h).
 *                      Drawn in the flak's own material, M_FlakSmoke; without it the old puffs are drawn.
 *   tc.Map.TrueTowns   the towns' walls, roofs and streets are cut from one painted sheet of worn tiles, rows of windows,
 *                      soot and setts (MapTowns.h), their houses have chimneys, and with the woods' switch on as well
 *                      their trees are the woods' own and they stand on ground trodden dark. Needs M_MapTown
 *                      (Tools/build_content.sh makes it); without it the towns stand in their plain paint.
 * "-TheaterTrueWoods" puts one on for a run, "-TheaterTrueWoods=0" takes it off (and so for the other four), and
 * "-TheaterTrueLandLook=Close:0.8,WaterBlue:0.08" tries other numbers without a build (the members below).
 */
namespace TrueLand
{
	struct FNumbers
	{
		// The woods
		float Close = 0.93f;     // how much of a stand's places have their tree
		float Leaf = 1.0f;       // how light the leaves are against the paint of MapWoods.h
		float Shade = 0.62f, Long = 0.8f; // a tree's own shade: how dark at its foot, and how long against what the lamp throws
		float Floor = 0.7f;      // how dark the ground lies inside a wood
		float Toward = 3.0f;     // how far a tree is moved to the eye, that its foot is not lost in the slope behind it
		float Snow = 1.0f;       // how much snow lies on a tree where the ground is white, against what MapWoods.h gives it
		float NearFirst = 1.0f;  // 0: a wood is drawn from its far side, as until 25 December 2026 (the same picture, for pricing)
		float SnowEven = 0.0f;   // 1: every tree white over, the leafless ones too, as in the night of 25 December 2026
		// The fields
		float FieldsNear = 1.1f, Fields = 1.0f; // their strength against the quilt's: close to, and from working height
		float FieldsFogged = 0.5f; // how far they sink into the haze on ground nobody of the player's can see
		// The rivers: the paint of midstream, as light, before the lamp
		float WaterRed = 0.032f, WaterGreen = 0.068f, WaterBlue = 0.092f;
		float Sides = 0.62f;     // how light the water is beside its banks, against midstream
		float Damp = 0.55f, DampWide = 0.85f; // the damp ground along the banks: how dark, and how wide (map units)
		float Sand = 1.0f;       // how much sand lies inside the bends
		// The smoke
		float Smoke = 1.0f, Flames = 1.0f; // how thick, and how strong
		// The towns
		float Towns = 1.0f;      // how light they are against their own paint
		float TownGround = 0.8f; // how dark the ground lies between their houses and round them
		float TownTrees = 1.15f; // how tall their trees are against those they had
	};

	/** Whether the map wears each: the switch, or the launch word. Asked once, the same from then on. */
	bool Woods();
	bool Fields();
	bool Rivers();
	bool Smoke();
	bool Towns();
	const FNumbers& Numbers();

	/** Starts the painting of the sheets of those looks that are on, on the pool's threads: early in a map's opening, so that they are done when they are asked for. */
	void Begin();
	/** Each look's sheet, painted once a run and a new picture made of it for the map that asks (the game thread's; it waits where the painting is not done). */
	UTexture2D* LeafSheet();
	UTexture2D* SmokeSheet();
	UTexture2D* TownSheet();
	/** The fields' sheet, and the mean of it as M_Land reads it (what the fields fade toward from high up). */
	UTexture2D* FieldsSheet(FLinearColor& OutMean);
	/** How many of the old fields wide the fields' sheet is. */
	constexpr double FieldsSpan = 64.0;
}
