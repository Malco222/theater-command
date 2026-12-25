#pragma once

#include "Battle/LandFront.h"
#include "Battle/LandPall.h"

#include <cstdint>
#include <vector>

/**
 * How the war beyond the field (LandFront, the row "farfront") and the smoke over a long fight (LandPall, the row
 * "battlesmoke") are drawn: each piece a card that faces the eye, all of a kind in one mesh and one draw, in the paint
 * M_LandVeil (Tools/build_content.py). The colours are shares of the haze's own light, so they sit in any day's air. The
 * game lays the points (Battle/LandBattleWar.cpp), and the film maker in the cloud draws the very same cards
 * (Tools/land_film/film_war.cpp). Plain C++, no engine.
 */
namespace LandVeil
{
	/** What a card shows (the paint's own numbers; the pictures' as the effects kit has them, TheaterFx::Battle::Films). */
	enum class Show : int
	{
		Soft = 0,  // a round soft light
		Smoke = 2, // the lower half of T_SeaFire
		Burst = 6  // T_LandBurst
	};

	struct Card
	{
		double X = 0.0, Y = 0.0, Z = 0.0; // its middle, field metres
		double HalfWide = 0.0, HalfHigh = 0.0, Roll = 0.0;
		bool bUpright = false;            // stands on end; else it leans with the eye
		bool bFlip = false;
		Show Of = Show::Smoke;
		double Picture = 0.0, Worn = 0.0;
		double Side = 0.0, Above = 0.5;   // the light on its picture, from the right (1) or the left (-1), and from above
		double Ink[3] = { 0.0, 0.0, 0.0 }; // shares of the haze's light
		double Alpha = 0.0;
	};

	/** An eye in a day: how far one sees over the ground, and the way to the sun. */
	struct View
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
		double Sight = 3500.0;
		double SunX = 0.4, SunY = -0.6, SunZ = 0.7;
		double Lens = 40.0; // how much it sees upright, degrees
	};

	// ---- the paint's own numbers (M_LandVeil has the same: Tools/land_front/veil_test.cpp reads them there)
	constexpr double Lamp = 0.9, Open = 0.6;     // how much of an ink's light comes by its picture's lit side, and all round
	constexpr double OpenLeast = 0.35;           // what is left of the second in its deepest shade
	constexpr double Contact = 12.0;             // metres over which it thins out before the ground or a hull behind it
	constexpr double BurstFoot = 0.34;           // the share of a burst's height over which it is lost in its own dust below
	/** An ink that comes out as the haze itself, where Side and Above are 0. */
	constexpr double AsHaze = 1.0 / (Lamp + Open);

	/** False: nothing of it to be seen now. */
	bool OfPiece(const LandFront::Piece& P, double Seconds, const View& V, Card& Out);
	/** A bank's cards, Part 0 to Parts - 1, one beside another along it (a single one as wide as it showed the picture's
	 * billows drawn out like a disc). Ground: the ground's height under it. */
	constexpr int Parts = 3;
	bool OfBank(const LandPall::Bank& B, int Part, double Ground, const View& V, Card& Out);
	/** The smoke's cards as they are drawn, the farthest bank first (Ground: the ground's height at a place). See-through
	 * smoke is paid by the coat and the pixel, and a bank that comes near the lens covers the picture ten times over: all of
	 * them together may cover Coats of a picture, and where they would cover more, those that cover most for the little they
	 * show thin out first, a little at a time, so none comes or goes at a stroke. It is reckoned for each bank as if
	 * he looked straight at it, so nothing changes as the eye turns. */
	constexpr double Coats = 0.30;
	constexpr double WholeTo = 0.10, WholeGone = 0.27; // a bank thins out as each of its cards comes to cover these shares of it
	void PallCards(const LandPall::Pall& P, double (*Ground)(const void* Of, double X, double Y), const void* Of, const View& V, std::vector<Card>& Out);

	/** Its four corners round from the picture's upper left: field metres, and where the picture lies on them. */
	void Corners(const Card& C, const View& V, double (&Out)[4][3], double (&OutU)[4], double (&OutV)[4]);

	/** One corner as the mesh carries it. Its colour's bytes are plain numbers: the ink over Gain. */
	struct Point
	{
		float X = 0.0f, Y = 0.0f, Z = 0.0f;
		float U = 0.0f, V = 0.0f;
		float Of = 0.0f, Picture = 0.0f;
		float Side = 0.0f, Above = 0.0f;
		float Worn = 0.0f, Gain = 1.0f;
		uint8_t R = 0, G = 0, B = 0, A = 0;
	};
	/** Four points for each piece, always as many: what is not seen now is folded up in one place. Triangles 0 1 2, 0 2 3. */
	void LayFront(const std::vector<LandFront::Piece>& Front, double Seconds, const View& V, std::vector<Point>& Out);
	/** Four for each part of LandPall's Most banks, the farthest bank first. Ground: the ground's height at a place. */
	void LayPall(const LandPall::Pall& P, double (*Ground)(const void* Of, double X, double Y), const void* Of, const View& V, std::vector<Point>& Out);
}
