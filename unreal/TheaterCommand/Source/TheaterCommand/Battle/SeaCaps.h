// The breaking waves of a sea battle (release 2, 25 December 2026): their picture, torn from the first, and how they are laid. The
// picture they had (SeaFace::MakeFoam) paints each as a smooth white oval with a tail, made to be seen from high over Pearl
// Harbor. On the MacBook Air those ovals stood round the ships like scraps of cut paper, close by and from a few hundred metres
// up, however their insides were torn: it is their outline the eye reads. Plain numbers and bytes, for AAirStage::RoughCaps, the
// cloud's drawing (Tools/fleet_sea/look, "caps=3") and its test (Tools/fleet_sea/caps_test.cpp) alike.
#pragma once

#include <cstdint>
#include <vector>

namespace SeaCaps
{
	/** The picture's side in points and how many waves it holds: 16 cm to the point at the 160 m it is laid by. */
	constexpr int Side = 1024, Many = 600;
	/** How much the ships' foam still tears them near the eye ("CapLace"; 1 for the smooth ovals): the picture is torn already,
	 * and torn twice over hardly any are left. */
	constexpr double Lace = 0.5;
	/** And close by, where the picture's points are far wider than the screen's, this much of them is made anew out of that foam
	 * ("CapCrisp"; 0 as made): enlarged, and half torn, they were smooth gray smears with lace on them. */
	constexpr double Crisp = 1.0;
	/** They turn from crests with foam behind them into specks from this far from the eye over this much more (metres; 400 and
	 * 1,100 as made, by which every one was a chip of one size half a kilometre up). */
	constexpr double Near = 500.0, Span = 2800.0;
	/** This many of them are left as specks ("FarCount"; 0.12 as made), each this bright ("FarShare"; 0.75 as made). */
	constexpr double Left = 0.2, Speck = 0.6;

	/** The picture, Size points a side, repeating, laid as MakeFoam's is (u down the wind, v across it, TileMetres to it) and read by
	 * the same sums, so its four numbers mean the same: red how much foam, green when in its turn that wave breaks, blue how far
	 * along it the crest has run, alpha a mottle. What differs is each wave's shape: a bent, broken crest, thick at its middle and
	 * frayed at its ends, most of two to four metres and a few of twelve; behind it foam in threads along the wind that thins out;
	 * no two as white as each other. No two touch. The same bytes every time. */
	std::vector<uint8_t> Make(int Size, double TileMetres, int Count = Many);
}
