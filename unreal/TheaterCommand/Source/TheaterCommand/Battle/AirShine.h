// The sun on the sea under an air battle (release 2, 24 December 2026; AIR-SCENE.md item 167): how much the drawn waves lean and
// how rough the water is between them, against the open sea's as AAirStage::MovingSea sets it. That sea leaned a sixth as much as a
// fresh breeze's and was smooth as glass between its waves, so from a dive bomber the sun stood on it as a patch of hard white
// lumps. A real sea's slopes, all sizes of wave together, spread by its wind (Cox and Munk, 1954, from pictures of the sun's
// glitter taken out of a B-17: their mean square 0.003 + 0.00512 U, 0.041 at 7.5 metres a second). Here the drawn waves carry what
// can be seen of that and the roughness the rest, more of it the farther off. Plain numbers, for AAirStage::AirShine and the
// cloud test alike.
#pragma once

namespace AirShine
{
	/** The drawn chop leans this many times as much as made, and the ripples, whose points the sparkle is made of. */
	constexpr double Chop = 1.6, Ripples = 3.0;
	/** How rough the water is between the drawn waves: under the eye, and from Far on (metres; 0.07, 0.22 and 6,000 as made), where
	 * they keep this share of their lean (0.35 as made). */
	constexpr double Rough = 0.16, RoughFar = 0.33, Far = 2500.0, FarLean = 0.6;
	/** So many times that in a slick, and in a gust (0.3 and 1.35 as made: from high up a slick lay in the sun as a white sheet). */
	constexpr double Slick = 0.75, Gust = 1.15;
	/** How much of the light the water gives back when looked straight down on, in a slick and in a gust: a fiftieth, which is
	 * 0.25 of the engine's 0.08, a little less where the foam takes it (0.7 and 0.4 as made, three times water's own). */
	constexpr double SlickGives = 0.22, GustGives = 0.20;
}
