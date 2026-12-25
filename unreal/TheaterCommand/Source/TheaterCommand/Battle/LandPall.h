#pragma once

#include <cstdint>
#include <vector>

/**
 * The smoke that gathers over a long fight (release 2, the row "battlesmoke"; Brian, 25 December 2026: "i want the air
 * battles to be grand and epic feeling", "do the same for land battles and sea battles"; and of the ships' smoke the same
 * night: "The smoke shouldn't just disappear").
 *
 * A shell's cloud is gone after half a minute, so a field that has been shelled for ten minutes looked as clean as one that
 * nobody had fired on. Here every real shell, every firing gun and every burning vehicle leaves something behind: a low bank
 * of thin smoke and dust where it stood, that goes off slowly with the battle's wind, spreads as it thins, and runs into the
 * next one's. Where nothing fires there is none; where most does, the fight lies in smoke.
 *
 * Never more than Most banks, three cards each (LandVeil), so the whole of it is one small mesh the game lays again each frame ("LandBanks").
 * They thin out round the lens. Plain C++, no engine; the film maker (Tools/land_film) draws the same.
 */
namespace LandPall
{
	struct Bank
	{
		double X = 0.0, Y = 0.0;             // its foot, field metres
		double HalfWide = 0.0, HalfHigh = 0.0;
		double Alpha = 0.0;                  // what it hides at its thickest, seen from outside
		double Black = 0.0;                  // 0 dust and powder smoke, 1 a burning vehicle's
		double LieX = 1.0, LieY = 0.0;       // the way it lies long
		double Turn = 0.0;                   // radians: where its slow rolling is
		bool bFlip = false;
	};

	class Pall
	{
	public:
		static constexpr int Most = 24;
		/** The lens stands clear: nothing of a bank within NearGone metres, all of it from NearWhole on. */
		static constexpr double NearGone = 22.0, NearWhole = 75.0;

		void Begin(double WindX, double WindY, uint32_t Seed);
		/** Smoke at a place: Much 1 is a 105 mm shell's (MuchOf), Black how much of it is a fire's. */
		void Add(double X, double Y, double Much, double Black);
		/** Seconds of life go by. */
		void Step(double Seconds);
		/** What lies over the field now. The same bank keeps its number while it lasts. */
		const std::vector<Bank>& Banks() const { return Shown; }
		/** How much thicker the day's haze is for it all: 1 none. */
		double Haze() const;
		double Total() const { return Sum; }

		static double MuchOf(double CalibreMm);

	private:
		struct Cloud
		{
			double X = 0.0, Y = 0.0, Much = 0.0, Black = 0.0, Age = 0.0, Lived = 0.0, Seen = 0.0, Turn = 0.0, Wide = 1.0;
			bool bOn = false, bFlip = false;
		};
		std::vector<Cloud> Clouds;
		std::vector<Bank> Shown;
		double Wx = 0.0, Wy = 0.0, Sum = 0.0;
		uint32_t Turn = 1;
		double Dice();
		static double Reach(const Cloud& C);
	};
}
