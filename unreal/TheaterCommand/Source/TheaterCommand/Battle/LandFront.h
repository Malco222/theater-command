#pragma once

#include <cstdint>
#include <functional>
#include <vector>

/**
 * The war beyond the battlefield (release 2, the row "farfront"; Brian, 25 December 2026: "i want the air battles to be
 * grand and epic feeling", "do the same for land battles and sea battles", "make it realistic and cinimatic feeling").
 *
 * A division fights on a field of 3 km, and until now nothing moved past its edge: a war film never shows that. This is
 * what stands on the skyline there: smoke columns over burning dumps and villages, leaning with the battle's own wind; the
 * enemy's and one's own gun lines far behind, their flashes running along the horizon; a barrage that walks along a distant
 * ridge; and the low dust all that raises. Nothing of it is a unit, a gun or a man, nothing of it can be fought or is
 * counted anywhere, and it all lies well outside the field.
 *
 * Plain C++, no engine. Make lays the pieces once, as the field is laid; At says where a piece is and how it looks at a
 * moment, from its own numbers and the clock alone, so the game can hand the pieces to the graphics chip once and let the
 * material work At out for every corner (M_LandFront, Tools/build_content.py: the same sums), and the film maker
 * (Tools/land_film) draws the same sky.
 */
namespace LandFront
{
	struct Settings
	{
		double Wide = 3000.0, Deep = 2000.0; // the field, metres (x east 0 to Wide, y north 0 to Deep)
		double FaceX = 0.0, FaceY = 1.0;     // the way from the one side's rear to the other's, over the ground
		double WindX = 2.0, WindY = 0.0;     // metres a second of life
		double SunX = 0.5, SunY = -0.5, SunZ = 0.7; // toward the sun
		double Size = 1.0;                   // how big the battle is: 0 a skirmish, 1 two corps
		double Dark = 0.0;                   // 0 broad day, 1 night: how far fires and flashes light the haze
		double Wet = 0.0;                    // 0 dry, 1 pouring or snowing: dust lies, smoke is beaten down
		double Dust = 0.3;                   // how readily the ground gives dust: 1 the desert
		uint32_t Seed = 1;
		std::function<double(double, double)> Ground; // the land's height out there; without it, 0
	};

	enum class Kind : uint8_t
	{
		Smoke, // a billow of a standing column: born at the foot, climbs, leans, swells, thins, and is born again
		Burst, // a shell burst on a far ridge (the film of one, Tools/land_burst): thrown up, hangs, gone until its next turn
		Flash, // a gun's flash on the horizon: a tenth of a second, then nothing until its next turn
		Glow,  // the fire's light at a column's foot (only as it gets dark)
		Bank,  // low dust or smoke lying along the ground, always there
	};

	struct Piece
	{
		Kind Of = Kind::Smoke;
		double X = 0.0, Y = 0.0, Z = 0.0;    // its foot, field metres
		double DriftX = 0.0, DriftY = 0.0;   // how far the wind takes it over its life, metres
		double Rise = 0.0;                   // how high it climbs over its life, metres
		double R0 = 1.0, R1 = 1.0;           // half its width as it is born and as it ends, metres
		double High = 1.0;                   // its height, times its width
		double Life = 60.0, Period = 60.0;   // seconds it is seen, and until it comes again
		double Phase = 0.0;                  // seconds into its turn as the battle opens
		double Side = 0.0, Above = 0.5;      // the light on it: from the right (1) or the left (-1), from above
		double Picture = 0.0, Roll = 0.0;    // which picture of the smoke's film it is born with; radians
		double Ink[3] = { 0.2, 0.2, 0.2 };   // its colour as a share of the haze's own (a flash's and a glow's: times it)
		double Alpha = 0.5;                  // what it hides at its thickest, seen from close by
		double Away = 0.0;                   // metres from the field's middle (they come farthest first)
	};

	struct Seen
	{
		bool bShown = false;
		double X = 0.0, Y = 0.0, Z = 0.0;    // its middle
		double HalfWide = 0.0, HalfHigh = 0.0;
		double Alpha = 0.0, Picture = 0.0, Worn = 0.0; // (Worn: how far its picture is eaten from its thin edges in)
	};

	/** The war round this field, farthest first. The same Settings give the same pieces. */
	std::vector<Piece> Make(const Settings& S);

	/** A piece at this many seconds of life after the battle opened, for an eye at EyeX, EyeY in a day whose haze lets one see
	 * Sight metres over the ground. */
	Seen At(const Piece& P, double Seconds, double EyeX, double EyeY, double Sight);
	/** What the haze leaves of a thing Far metres off that stands Over metres over the ground: at the ground little more than
	 * of the land there, or it would hang in the sky over a horizon nobody sees; smoke that stands over the thick of the haze
	 * carries much farther. */
	double Clear(double Far, double Over, double Sight);

	// (the numbers of At that the material shares: Tools/land_front/front_test.cpp reads them in build_content.py too)
	constexpr double SmokeClimb = 0.85, SmokeSwell = 0.72, SmokeLean = 1.3;
	constexpr double HazeDeep = 110.0;  // metres over the ground by which the haze's thick lies below
	constexpr double HazeLow = 1.35, HazeHigh = 0.55; // how thick it lies at the ground and up there: 1 over Sight times it
	constexpr double SmokeFilm = 1.6;   // pictures of the smoke's film a second
	constexpr double BurstFoot = 0.34;  // the share of a burst's height over which it is lost in its own dust at the ground
	constexpr double BurstFilm = 0.075; // how soon a burst's film runs out: this share of what is left of it a second
}
