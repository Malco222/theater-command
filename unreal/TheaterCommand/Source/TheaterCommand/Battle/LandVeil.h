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
		Burst = 6, // T_LandBurst
		Plume = 12, // T_LandPlume, a standing column of smoke (this paint's own; the kit has none)
		Flame = 14  // the upper half of T_SeaFire, a low line of flames: a light of its own, not the haze's (this paint's own number)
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
		double From = 0.0, To = 1.0;      // how much of its picture it shows: from so far down to so far down (a flame's)
		// (a stretch of a standing column is no card but a piece of a band: its corners round from the upper left, the light, the
		// wear and what it hides at each)
		bool bBand = false;
		double At[4][3] = {};
		double Spot[4] = {};              // how far down the picture each corner lies
		double Sides[4] = {}, Aboves[4] = {}, Worns[4] = {}, Alphas[4] = {}, Dims[4] = { 1.0, 1.0, 1.0, 1.0 };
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
	/** A flame's light, times its picture's; and the share of what it shows over which it goes out at its top, where its own
	 * picture has the smoke the sea's oil makes. */
	constexpr double FlameGain = 5.0, FlameTips = 0.55;
	/** The share of its width over which it goes out at either side; and the red of its picture that is still soot (oil's, thick and
	 * dark round its flames: on straw it showed each card's own square corners) and that is all flame, and what is left of soot. */
	constexpr double FlameSides = 0.14, FlameSoot = 0.20, FlameWhole = 0.42, SootLeft = 0.12;
	/** The share of T_SeaFire's tall pictures its flames stand in: from so far down to their foot. */
	constexpr double FlameTop = 0.70, FlameFoot = 0.985;
	/** Metres over which a flame thins out before what is behind it. */
	constexpr double FlameContact = 0.4;
	constexpr double PlumeSeat = 0.972; // how far down its picture a column's foot lies: under that is the burning floor itself
	/** How far a column's smoke climbs from one of its film's pictures to the next, as a share of the picture's height, at the
	 * foot and at the top (as Tools/land_plume/sheet.py measures it, by the square of the way down): each of the two pictures
	 * that are mixed is read as much farther down or up, so the smoke rolls on between them and does not fade from the one to
	 * the other. */
	constexpr double ClimbFoot = 0.008, ClimbTop = 0.003;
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
	/** Any cards, in the order they come: always Most of them, those there are none for folded up at the eye's own foot. */
	void LayCards(const std::vector<Card>& Cards, size_t Most, const View& V, std::vector<Point>& Out);
	/** Four points for each piece, always as many: what is not seen now is folded up in one place. Triangles 0 1 2, 0 2 3. */
	void LayFront(const std::vector<LandFront::Piece>& Front, double Seconds, const View& V, std::vector<Point>& Out);
	/** Four for each part of LandPall's Most banks, the farthest bank first. Ground: the ground's height at a place. */
	void LayPall(const LandPall::Pall& P, double (*Ground)(const void* Of, double X, double Y), const void* Of, const View& V, std::vector<Point>& Out);
}
