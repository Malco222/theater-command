#pragma once

#include <cstdint>
#include <cstring>
#include <vector>

/**
 * THE FLEET SEA'S SWELL (Brian, 23 December 2026: "lets make the water more real"): the waves of a sea battle, rising and
 * falling, in plain C++20 with no engine, so that the cloud test (Tools/fleet_sea) holds them and the cloud's own picture
 * maker (Tools/fleet_sea/look.cpp) draws them before a Mac does.
 *
 * Why: until now the sea was one flat sheet on which a picture of ripples moved. From the fleet camera's low eye and
 * long lens a flat sheet squeezes into level stripes. A real sea has height: near waves hide the troughs behind them, and
 * the light changes from the face of a wave to its back.
 *
 * What it does: from the battle's wind it works out how high every length of wave stands and which way it runs (the
 * JONSWAP spectrum with a k^-3 tail, a swell from another quarter under it), and sums some 65,000 of them by fast
 * Fourier transforms, in four bands that share out the wave lengths between them: two broad ones of different sizes over
 * the same long waves (half the energy each, so that seen from high up no pattern repeats), a chop and the ripples. Each
 * band is a square that repeats; a frame of it is two pictures of N x N points with their smaller copies: Place (how far
 * the water is pushed east, north and up) and Lean (its slope east and north, how squeezed it is, how squeezed it was a
 * little while ago). Where the crests are squeezed together the water breaks, white and thick for a moment; the other squeeze
 * is let go far more slowly, and is the thin foam that a crest leaves lying where it broke, which fades over some seconds.
 *
 * A band's frame is worked out on its own, on any thread (Make reads nothing another band writes). Places are the board's:
 * metres, X east, Y north, Z up. Time is the sea's own clock, in seconds; the sea comes round again every Period.
 *
 * Numbers: [P] published (Hasselmann's JONSWAP; Mitsuyasu's spread; Monahan's whitecap cover 3.84e-6 U^3.41; Cox and
 * Munk's slopes); [EST] chosen by eye on the cloud's pictures.
 */
namespace FleetSwell
{
	inline constexpr double Pi = 3.14159265358979323846, Gravity = 9.81;
	/** Points a side of a band's square, and its smaller copies (128, 64 ... 4: each is an errand of its own to the chip every
	 * frame, and under four points a side nothing is left to tell apart). */
	inline constexpr int N = 128, Levels = 6;
	inline constexpr int Bands = 4;
	/** All a level chain's points: 128^2 + 64^2 + ... + 4^2. */
	inline constexpr int Chain = 21840;
	/** The sea's clock comes round (seconds): every wave's own period is a whole share of it. */
	inline constexpr double Period = 360.0;

	/** What the sea is told. */
	struct Weather
	{
		double Wind = 8.0;    // metres a second
		double Toward = 0.0;  // the way the waves run, radians from east toward north
		uint64_t Seed = 1;
		double Choppy = 1.05; // how sharp the crests are drawn (1: as water is) [EST]
		double Foam = 2.4;    // times Monahan's cover [EST]
		double Swell = 0.0;   // the least height of its swell, for ships to ride (metres; 0: as the wind has it)
		double SwellLong = 0.0; // and the least length of that swell
	};

	/** One band's frame. */
	struct Sheet
	{
		/** RGBA halves, level after level: (east, north, up, 1) in metres; (slope east, slope north, squeeze, the squeeze kept). */
		std::vector<uint16_t> Place, Lean;
		/** The push and the height again as floats (N x N each), for HeightAt; and the squeezes from frame to frame: the one a
		 * crest breaks by, and the one kept, by which its foam lies on after it. */
		std::vector<float> East, North, Up, Squeeze, Kept;
		double T = 0.0;
		bool bMade = false;
	};
	/** Where level L of a chain begins (in points) and how many points a side it has. */
	int LevelFrom(int L);
	inline int LevelSide(int L) { return N >> L; }

	class Field
	{
	public:
		/** Works the sea out from its weather (some milliseconds; once a battle), and measures its foam. */
		void Begin(const Weather& From);

		/** Band B's frame at time T. Before (may be null or unmade): its last frame, whose foam it keeps. Safe on any
		 * thread as long as Out is that thread's own. */
		void Make(int B, double T, const Sheet* Before, Sheet& Out) const;

		/** How long a band's square is (metres). */
		double Length(int B) const { return Long[B]; }
		/** Which way a band's square lies (radians): each turned from the next, so that no line of sight runs along the sides of
		 * more than one. A place X, Y of the board lies in it at (X cos + Y sin, Y cos - X sin) / Length. */
		static double Lies(int B);
		/** How much a band's squeeze counts toward the foam: the smaller waves' less, so that the crests of the great ones break, in
		 * long torn lines, and not a speck on every ripple. The shader's sums (FleetSeaInk.inl, Squeeze and Was) have the same. */
		static double FoamShare(int B) { return B < 2 ? 1.0 : B == 2 ? 0.6 : 0.15; }
		/** The same for the squeeze kept: the ripples leave nothing. */
		static double KeptShare(int B) { return B < 2 ? 1.0 : B == 2 ? 0.6 : 0.0; }
		/** The wave lengths a band holds (metres). */
		double Shortest(int B) const { return From[B]; }
		double Longest(int B) const { return To[B]; }

		/** The sea's face at a place of the board from four bands' frames: how high the water stands there now (metres over the
		 * still sea), the push of the waves undone. Frames: Bands of them. Least: waves shorter than this are left out (a
		 * long hull does not feel a ripple). Tries: how often the push is looked for (two do for a ship's ride). */
		double HeightAt(const Sheet* const* Frames, double X, double Y, double Least = 0.0, int Tries = 4) const;

		/** The height from trough to crest of the highest third of the waves (metres). */
		double Significant() const { return Hs; }
		/** The slopes' mean square: of every wave held, and per e-fold of wave length (it is shared evenly between them). */
		double SlopeSquare() const { return Mss; }
		double SlopeRate() const { return MssRate; }
		/** The squeeze (1 at rest, less where the water is pressed together) at which foam first shows and where it lies
		 * whole: summed over the bands as 1 + the sum of FoamShare x (squeeze - 1). */
		double FoamFrom() const { return FoamStart; }
		double FoamWhole() const { return FoamFull; }
		/** That sum in the mean, over the whole sea. */
		double FoamMean() const { return FoamMid; }
		/** The same three for the squeeze kept: the thin foam a crest leaves. */
		double KeptFrom() const { return KeptStart; }
		double KeptWhole() const { return KeptFull; }
		double KeptMean() const { return KeptMid; }
		/** The share of the sea to be white, as measured (Monahan's times Weather::Foam). */
		double Cover() const { return Covered; }
		const Weather& Told() const { return Sky; }

	private:
		struct Wave
		{
			std::vector<float> Re, Im;         // the wave's start (h0)
			std::vector<int32_t> Turns;        // how many times it comes round in a Period
			std::vector<float> Kx, Ky, Over;   // its number east and north (radians a metre), 1 / |k|
		};
		Weather Sky;
		Wave Waves[Bands];
		double Long[Bands] = {}, From[Bands] = {}, To[Bands] = {};
		double Hs = 0.0, Mss = 0.0, MssRate = 0.0, FoamStart = 0.0, FoamFull = -1.0, FoamMid = 1.0, KeptStart = 0.0, KeptFull = -1.0, KeptMid = 1.0, Covered = 0.0;
		std::vector<float> Sines; // one turn in 4096 steps, and a quarter more

		void Lay(int B, double Share);
		void MeasureFoam();
	};

	/** A float as a half (no denormals; past the range, the range's end). */
	inline uint16_t Half(float V)
	{
		// (whole numbers only, no branches, and here in sight of its callers, so that the compiler takes them several at a time)
		uint32_t Bits;
		std::memcpy(&Bits, &V, 4);
		const uint32_t Sign = (Bits >> 16) & 0x8000u;
		const uint32_t Size = Bits & 0x7FFFFFFFu;
		const uint32_t Rounded = Size + 0x1000u;
		const uint32_t Kept = (Rounded >> 13) - ((127u - 15u) << 10);
		const uint32_t Small = Size < 0x38800000u ? 0u : Kept;
		const uint32_t Most = Rounded >= 0x477FF000u ? 0x7BFFu : Small;
		return static_cast<uint16_t>(Sign | Most);
	}
	/** A half as a float (the cloud's pictures read the halves the chip would). */
	float Whole(uint16_t V);

	/**
	 * THE FAN: where the points of the sea's sheet lie for an eye and a lens. The sheet is a fan round the point under the
	 * eye: its columns share out the width of the view, its rows lie close together near the eye and further apart the
	 * further out, all the way to the horizon, so a long lens has as fine a sea a mile off as a wide one has at its feet.
	 * Its foot stands behind the eye's by what the waves push the water to and fro, or its edges come into the picture's lower
	 * corners when the eye is low over a rough sea.
	 * A row's distance is Near + Scale (e^(Grow g) - 1), g = 0.6 v + 0.4 v^8, v from 0 to 1: most rows lie where waves can be
	 * told apart, few in the last haze.
	 */
	struct Fan
	{
		double Left = 0.0, Span = 2.0 * Pi; // the first column's way (radians from east toward north) and all the columns'
		double Near = 0.0, Scale = 1.0, Grow = 1.0;
		double Farthest = 0.0;
		double Back = 0.0; // how far behind the eye's foot the fan has its own (metres, against the eye's way)
	};
	/** Height: the eye over the still sea. Facing and Pitch: where it looks (radians from east toward north; up positive).
	 * HalfWide, HalfHigh: half the lens's angles (radians). Roll is taken as part of the margin. Tallest: how high the
	 * waves stand (metres). */
	Fan FanFor(double Height, double Facing, double Pitch, double HalfWide, double HalfHigh, double Tallest);

	/** The foam's lace: a square picture, Size a side, that repeats: red the big lace (how much foam it takes for a point to
	 * be white, 0 first to 1 last), green the fine bubbles, blue the wind's long streaks, alpha slow patches. */
	void MakeLace(int Size, std::vector<uint8_t>& OutRgba);
}
