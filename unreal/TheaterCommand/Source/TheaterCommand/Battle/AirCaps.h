// The breaking waves under an air battle (release 2, 24 December 2026; AIR-SCENE.md item 159): how many there are, how big and
// how long they last, against the open sea's as AAirStage::MovingSea sets it. That sea was made to be seen from high over Pearl
// Harbor; from a few hundred metres over Midway every breaking wave stood as the same flat white chip, "torn paper" on the Mac's
// films, and past a kilometre and a half there were none at all. Plain numbers, for AAirStage::AirWaves and the cloud test alike.
#pragma once

namespace AirCaps
{
	/** The whitecaps' picture is read twice (160 m and 190 m long): once smaller and once larger than made, by these times, so
	 * that a few great breakers lie among many small ones and not all are of one size. */
	constexpr double Small = 0.6, Large = 1.7;
	/** How many of the waves that could break do ("CapShare"): torn as they are, under a hundredth of the sea is foam, most of it
	 * faint, which is a fresh breeze's (Tools/air_show/air_caps_test.cpp; two hundredths as made). */
	constexpr double Share = 1.1;
	/** They turn from crests with foam in them into specks from this far from the eye over this much more (metres; 400 and 1,100
	 * as made, which showed as an edge on the sea from the height the player looks down from). */
	constexpr double Near = 500.0, Span = 2800.0;
	/** This many of them are left as specks ("FarCount"; 0.12 as made, an empty sea), and each this bright ("FarShare"; 0.75 as
	 * made, stars on the water). */
	constexpr double Left = 0.4, Speck = 0.35;
	/** A crest takes this long to go dull (seconds; 1.2 as made), and the grey foam it leaves lasts this many times its 3 to 6 s. */
	constexpr double Dulls = 1.8, Foam = 2.0;
	/** Where the material cannot tear them (made before it knew how): fewer, and their foam fainter. */
	constexpr double ShareWhole = 0.45, FoamWhole = 0.5;
	/** With the breaking waves' own picture (Battle/AirBreakers.h, item 178): its points a side, the metres it covers as painted,
	 * and the waves in it (150 thousandths of a second to paint, once, as the stage is raised). */
	constexpr int BreakersSide = 1024, Breakers = 420;
	constexpr double BreakersMetres = 160.0;
	/** Its two readings by these times, how many of its waves break, and how much the foam's lace tears them ("CapLace"; wholly
	 * as in item 159, which cut the new waves back into chips: they are ragged as painted). */
	constexpr double BreakersSmall = 0.5, BreakersLarge = 1.1, BreakersShare = 1.5, BreakersLace = 0.25;
	/** The crest a shade darker than the light it stands in, and the foam behind it the water's own colour, paler (red, green and
	 * blue; 0.79, 0.81, 0.82 and 0.50, 0.62, 0.62 as made, white paper beside a sea this dark). */
	constexpr float Crest[3] = { 0.74f, 0.77f, 0.78f }, Stain[3] = { 0.34f, 0.48f, 0.50f };
}
