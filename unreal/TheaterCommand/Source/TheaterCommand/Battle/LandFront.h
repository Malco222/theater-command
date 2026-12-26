#pragma once

#include <array>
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
 * ridge. Nothing of it is a unit, a gun or a man, nothing of it can be fought or is
 * counted anywhere, and it all lies well outside the field.
 *
 * Plain C++, no engine. Make lays the pieces once, as the field is laid; At says where a piece is and how it looks at a
 * moment, from its own numbers and the clock alone. LandVeil makes cards of them, for the game and for the film maker
 * (Tools/land_film) alike.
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
		Plume, // a stretch of a standing column of smoke: a band that bends over with the wind, with the film of one on it
		Burst, // a shell burst on a far ridge (the film of one, Tools/land_burst): thrown up, hangs, gone until its next turn
		Flash, // a gun's flash on the horizon: a tenth of a second, then nothing until its next turn
		Glow,  // the fire's light at a column's foot (only as it gets dark)
		Lies,  // the low smoke that lies about a column's foot: without it the foot ends in a clean cut on the horizon; and the
		       // dust over ground that is shelled
	};

	struct Piece
	{
		Kind Of = Kind::Burst;
		double X = 0.0, Y = 0.0, Z = 0.0;    // its foot, field metres
		double DriftX = 0.0, DriftY = 0.0;   // how far the wind takes it over its life, metres
		double Rise = 0.0;                   // how high it climbs over its life, metres
		double R0 = 1.0, R1 = 1.0;           // half its width as it is born and as it ends, metres
		double High = 1.0;                   // its height, times its width
		double Life = 60.0, Period = 60.0;   // seconds it is seen, and until it comes again
		double Phase = 0.0;                  // seconds into its turn as the battle opens
		double Side = 0.0, Above = 0.5;      // the light on it: from the right (1) or the left (-1), from above
		double Picture = 0.0, Run = 0.0;     // which picture of its film it is born with, and how many it goes through in its life
		double Roll = 0.0;                   // radians
		double Ink[3] = { 0.2, 0.2, 0.2 };   // its colour as a share of the haze's own (a flash's and a glow's: times it)
		double Alpha = 0.5;                  // what it hides at its thickest, seen from close by
		double Away = 0.0;                   // metres from the field's middle (they come farthest first)
		int Stretch = 0;                     // a plume's: which of its Stretches, 0 at the foot
		double Sway = 0.0, SwayAt = 0.0;     // a plume's: how far it winds to either side at its top, metres, and where in it
		bool bFlip = false;                  // its picture left for right
		// a burst's: no two shells fall in one place. The places its turns fall to (field metres, with the land's height
		// there), and its own dice for which of them, how big, how late, and whether at all
		std::array<std::array<double, 3>, 6> Falls{};
		uint32_t Throw = 0;
	};

	struct Seen
	{
		bool bShown = false;
		double X = 0.0, Y = 0.0, Z = 0.0;    // its middle
		double HalfWide = 0.0, HalfHigh = 0.0;
		double Alpha = 0.0, Picture = 0.0, Worn = 0.0; // (Worn: how far its picture is eaten from its thin edges in)
		bool bFlip = false;                  // its picture left for right
	};

	/** The war round this field, farthest first. The same Settings give the same pieces. */
	std::vector<Piece> Make(const Settings& S);

	/** A piece at this many seconds of life after the battle opened, for an eye at EyeX, EyeY in a day whose haze lets one see
	 * Sight metres over the ground. */
	Seen At(const Piece& P, double Seconds, double EyeX, double EyeY, double Sight);
	/** One column across, Up of the way from its foot (0) to where nothing is left of it (1): its middle, the way it goes there
	 * (of length 1), half its width, and how it looks. The same column's stretches meet in the same places. */
	struct Across
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
		double WayX = 0.0, WayY = 0.0, WayZ = 1.0;
		double Half = 0.0, Alpha = 0.0, Picture = 0.0, Worn = 0.0;
	};
	Across Band(const Piece& P, double Up, double Seconds, double EyeX, double EyeY, double Sight);
	/** Where its stretch K begins (K from 0 to Stretches): shorter ones at the foot, where it widens the most. */
	double StretchFrom(int K);
	/** What the haze leaves of a thing Far metres off that stands Over metres over the ground: at the ground little more than
	 * of the land there, or it would hang in the sky over a horizon nobody sees; smoke that stands over the thick of the haze
	 * carries much farther. */
	double Clear(double Far, double Over, double Sight);

	constexpr int Stretches = 14;
	constexpr double PlumeLean = 1.35;  // how a column bends over: the wind has taken it so far as this power of its height
	constexpr double PlumeStill = 0.5;  // how much of its bends to either side is gone at its top
	constexpr double PlumeRoot = 0.9, PlumeRooted = 0.07; // what burns is wider than one flame: so much wider at the foot, gone by so much of its height
	constexpr double PlumeSoft = 0.045; // so much of its height its foot takes to come out of the smoke on the ground
	/** The film on a column (Tools/land_plume/plume_shape.h has the same): its pictures, seconds from one to the next, how much
	 * of a column they show, metres, and half of what they show across at the foot and at the top. */
	constexpr int PlumePictures = 64;
	constexpr double PlumeEvery = 1.6, PlumeHigh = 480.0, PlumeFoot = 18.0, PlumeTop = 146.0;
	constexpr double HazeDeep = 110.0;  // metres over the ground by which the haze's thick lies below
	constexpr double HazeLow = 1.35, HazeHigh = 0.55; // how thick it lies at the ground and up there: 1 over Sight times it
	constexpr double BurstEmpty = 0.28; // how many of a burst's turns nothing falls
	constexpr double BurstLeast = 0.5, BurstMost = 1.5; // a turn's shell, times the piece's own size: most of them small
	constexpr double BurstLow = 0.3;    // a burst goes under in the haze as what stands so much of its height over the ground: darker than the land round it, it hangs there like a bush on a string
	constexpr double BurstBeyond = 170.0; // so much farther out than its line a shell may fall, metres
	constexpr double BurstFilm = 0.075; // how soon a burst's film runs out: this share of what is left of it a second
}
