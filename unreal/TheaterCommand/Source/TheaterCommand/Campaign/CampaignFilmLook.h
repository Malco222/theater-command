#pragma once

#include "CoreMinimal.h"

/**
 * (Release 2, tc.Map.Film; Brian, 23 December 2026, of the campaign map: "remember i want it to be gritty and dark not
 * pristine" and "i love the realistic view and i want this to look like a 3d movie production".) THE FILM LOOK of the
 * campaign map. The map read as a clean painted board: every country a flat bright coat, a turquoise sea, an even light
 * and a clear lens. With this on:
 *   the ground is worn earth, darker and browner, trodden and burnt in patches, its valleys damp (CampaignGround);
 *   a country's colour is a thin dark glaze which the earth shows through, deep along its frontier (CampaignGround,
 *   CampaignMapActor): whose ground it is still reads from any height, and stripes, sieges and spreading ink are as before;
 *   the sea is cold steel, the rivers dark, the woods ragged (CampaignMapActor);
 *   the lamp lies lower and warmer, its shade colder (CampaignEnvironment); and the lens takes the colour down and
 *   closes in at its edges (CampaignCameraPawn).
 * No new material and no new picture: only what is painted and what the materials are told. One look, taken once: the
 * paint, the lamp and the lens belong together, so a change counts from the next start.
 * "-TheaterFilmMap" puts it on for one run, "-TheaterFilmMap=0" takes it off, and "-TheaterFilm=Wash:0.8,Earth:1.2" tries
 * other numbers without a build (the names are the members below).
 */
namespace FilmLook
{
	struct FNumbers
	{
		// The ground's paint
		float Dark = 0.94f;     // how light the ground is against the old paint
		float Drain = 0.38f;     // how much of its colour goes to grey
		float Earth = 1.0f;    // how far worn ground goes to bare brown earth
		float Loam = 0.42f;     // how dark the burnt and boggy patches are
		float Damp = 0.25f;     // how dark a valley's floor is against the hills round it
		float Carve = 1.22f;    // the hills' light and shade against the old
		// A country's colour
		float Glaze = 0.72f, GlazeNear = 0.6f, GlazeFar = 0.62f; // its strength over the ground against the old wash: from working height, close to, and from high up
		float Edge = 0.62f;     // the band along a frontier (0.4 before)
		float Stain = 0.7f;     // how much of the country's colour is left in the paint
		float Deepen = 0.95f;    // how light that paint is
		float Through = 0.5f;   // how much of the earth's own light and dark it carries
		float Cool = 0.4f;      // how much thicker a blue or a violet is laid
		float Blue = 1.12f;     // how much of its colour a blue or a violet keeps
		float Steel = 1.7f;     // the same for a slate, a grey with a little blue in it (Germany)
		// (Beyond Europe a blue or a violet lies on the squares' warm gold and on red earth, and came out pink. There it is
		// laid with much less red and a little less blue: a slate, as France is in Europe.)
		float SlateRed = 0.5f, SlateGreen = 1.02f, SlateBlue = 0.94f;
		float Beside = 0.0f;    // 1: the bright map's rule for such a country beyond Europe, its wheat left in gold beside its blue
		float Stripes = 1.15f;  // how much further a stripe on occupied ground is carried toward its lawful owner's colour
		float Unseen = 0.48f;    // how light the ground is that the player cannot see, against what he can (0.33 before, on brighter ground)
		// The woods, the fields, the snow
		// (The Mac's first pictures, the same day: Sweden came out all but black. Most of it is wood, the trees that stand on
		// the cloth are nearly black themselves, and the film's own darks went on top. A wood is dark and dead under this look,
		// but never darker than it was in the bright map's mist: about 40 of 255 with its trees on, 50 where it is seen.)
		float Woods = 0.88f, WoodsLight = 1.75f, WoodsSharp = 3.0f, WoodsRag = 1.1f, WoodsRagBroad = 1.4f;
		float Trees = 1.05f;    // the single trees that stand on the cloth
		float Fields = 0.7f, FieldsNear = 1.1f;
		float Snow = 0.8f;
		// The towns
		float Town = 0.78f, TownGrey = 0.2f;
		// The sea and the rivers
		float SeaGrey = 0.42f, SeaRed = 0.52f, SeaGreen = 0.6f, SeaBlue = 0.66f;
		float River = 0.55f;
		// The lamp
		float LampPitch = -34.0f, LampKelvin = -550.0f, Lamp = 1.2f, Fill = 0.95f, Sky = 0.95f; // (its height; how much warmer; and against the old strengths)
		float Air = 0.72f;      // the far haze: smoke, not white mist
		// The lens
		float Colour = 0.84f, Contrast = 1.07f, Vignette = 0.52f, Grain = 0.28f;
	};

	/** Whether the map wears it. Asked for the first time when a war's map is made, and the same from then on. */
	bool On();

	const FNumbers& Numbers();
}
