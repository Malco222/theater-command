#pragma once

#include "Battle/FleetSwell.h"

/**
 * THE FLEET SEA'S NUMBERS (Brian, 23 December 2026: "lets make the water more real"): what the water's material is told
 * each frame, worked out in plain C++ with no engine, so that Battle/FleetSea.cpp (the Mac) and Tools/fleet_sea/look.cpp
 * (the cloud's pictures) tell it the same. Battle/FleetSeaInk.inl says what each is; the order here is the material's own
 * parameters' (Tools/build_content.py, build_fleet_sea).
 */
namespace FleetSea
{
	enum class Number : int
	{
		Fan0, Fan1, Turn0, Turn1, Per0, Per1, Cells, Foam, Slope, Wind, Sky, High, Deep, Haze, Sun, Win0, Win1, Lift, Kept, Fire0, Fire1, Fire2, Fire3, Fires, Deeps, Foot, Lain, Ship0, Ship1, Ship2, Ship3, Beams, Tops, Count
	};
	inline constexpr int NumberCount = static_cast<int>(Number::Count);
	/** The parameter's name in the material. */
	const char* NameOf(Number Which);

	/** The battle's light, as the scene has it (linear, before the camera's grade). */
	struct Light
	{
		double SkyLow[3] = { 0.57, 0.62, 0.71 };  // the sky over the horizon
		double SkyHigh[3] = { 0.17, 0.20, 0.23 }; // the sky higher up, as shares of it
		double SkyFalls = 0.105;                  // how fast it falls off to that (radians up)
		double Reflect = 1.0;                     // how strongly it is mirrored
		double SunFrom = 0.0, SunUp = 0.6;        // where the sun stands: radians from east toward north, and up
		double SunShare = 1.0;                    // the key's strength against a clear day's
	};

	/** A wake window's place on the board (metres), and whether it is drawn. */
	struct Window
	{
		double X = 0.0, Y = 0.0, Size = 1.0;
		int Side = 512; // points a side
		bool bOn = false;
	};

	/** Where the two wake windows lie for an eye and a lens: a fine one round what the picture shows at the ship it looks at
	 * (Subject metres off along the sea; 0: where its middle meets the water), a broad one some twelve times as wide. */
	void WindowsFor(double EyeX, double EyeY, double EyeUp, double Facing, double Pitch, double HalfWide, double Subject, Window (&Out)[2]);

	/** A fire on or over the water: its foot on the board, how high its flames stand (metres), the two half axes of the oval
	 * they stand on (metres, on the board), how bright (0 to 1; 0: none). The waves mirror the nearest and brightest four. */
	struct Fire
	{
		double X = 0.0, Y = 0.0, High = 0.0, Ax = 5.0, Ay = 0.0, Bx = 0.0, By = 5.0, Bright = 0.0;
	};
	inline constexpr int MostFires = 4;

	/** A ship beside whom the water is dark with her: her middle on the board, the way she heads (one long), her length and
	 * beam at the water, and how high the top of her bridge and funnels stands over it (metres; 0: none). The waves mirror the
	 * four that look the largest from the eye. */
	struct Hull
	{
		double X = 0.0, Y = 0.0, AheadX = 1.0, AheadY = 0.0, Long = 100.0, Beam = 11.0, High = 0.0;
	};
	inline constexpr int MostHulls = 4;
	/** How high a ship of a length stands, where no more is known of her. */
	double StandsOf(double Long);

	struct Numbers
	{
		float V[NumberCount][4] = {};
		float* operator[](Number Which) { return V[static_cast<int>(Which)]; }
		const float* operator[](Number Which) const { return V[static_cast<int>(Which)]; }
	};

	/** The sea's own numbers, which hold for a battle. Rows, Columns: the fan's (the sheet's points, less one each way). */
	void NumbersOf(const FleetSwell::Field& Sea, const Light& By, int Rows, int Columns, Numbers& Out);
	/** A frame's: the eye's place on the board (metres) and height, the fan laid for it, the wake windows. */
	void NumbersNow(const FleetSwell::Field& Sea, const FleetSwell::Fan& Laid, double EyeX, double EyeY, double EyeUp, const Window (&Wins)[2], Numbers& Out);
	/** Where the patterns lie that rest on the water: the eye's place (metres east and north of a point of the sea that stays the
	 * same for the battle, near its middle, so that the chip's numbers hold a millimetre), and how far oil has drifted down the
	 * wind since the battle began (metres). */
	void NumbersLain(double East, double North, double Drift, Numbers& Out);
	/** The Kth fire's (0 to MostFires - 1), from the eye's place on the board. */
	void NumbersFire(int K, const Fire& One, double EyeX, double EyeY, Numbers& Out);
	/** The ships', from the eye's place on the board: the four largest to the eye, in that order. A ship is let go before
	 * another takes her place, her mirrored shape sinking to nothing, so that none comes or goes at a blow. */
	void NumbersHulls(const Hull* Given, int Many, double EyeX, double EyeY, Numbers& Out);
}
