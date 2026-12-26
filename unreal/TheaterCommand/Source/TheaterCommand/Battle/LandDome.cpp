#include "Battle/LandDome.h"

#include <algorithm>
#include <cmath>

namespace LandDome
{
	namespace
	{
		constexpr double DomeDegree = 3.14159265358979323846 / 180.0;
		/** Under it the low sun's picture (its sun stands at 15 degrees, the others' at 40). */
		constexpr double LowSun = 26.0;
		/** The clouds are gone at the horizon and whole this many degrees over it. */
		constexpr double MeltFrom = 0.35, MeltTo = 2.0;

		double Soft(double From, double To, double At)
		{
			const double T = std::clamp((At - From) / (To - From), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}
	}

	const char* NameOf(Kind K)
	{
		switch (K)
		{
		case Kind::Fair: return "Fair";
		case Kind::Towers: return "Towers";
		case Kind::Low: return "Low";
		case Kind::Dry: return "Dry";
		default: return "Deck";
		}
	}

	Kind KindOf(bool bDeck, double Cover, double SunUp, bool bDry)
	{
		if (bDeck) return Kind::Deck;
		if (bDry && Cover < 0.3) return Kind::Dry;
		if (SunUp < LowSun) return Kind::Low;
		return Cover < 0.3 ? Kind::Fair : Kind::Towers;
	}

	double HeightAt(double Up)
	{
		return 45.0 * Up + 45.0 * Up * Up;
	}

	double UpAt(double Height)
	{
		return 0.5 * (std::sqrt(1.0 + 4.0 * std::max(0.0, Height) / 45.0) - 1.0);
	}

	Shape Make(bool bTurned, int Round, int Rings)
	{
		Shape Out;
		Out.Points.reserve(static_cast<size_t>(Round + 1) * static_cast<size_t>(Rings + 1));
		Out.Triangles.reserve(static_cast<size_t>(Round) * static_cast<size_t>(Rings) * 6);
		for (int Ring = 0; Ring <= Rings; ++Ring)
		{
			const double Up = static_cast<double>(Ring) / Rings, Height = HeightAt(Up);
			const double Flat = std::cos(Height * DomeDegree), High = std::sin(Height * DomeDegree);
			for (int K = 0; K <= Round; ++K)
			{
				const double Share = static_cast<double>(K) / Round, Way = Share * 360.0 * DomeDegree;
				Out.Points.push_back({ std::sin(Way) * Flat, std::cos(Way) * Flat, High, static_cast<float>(bTurned ? 1.0 - Share : Share), static_cast<float>(1.0 - Up),
					static_cast<float>(Soft(MeltFrom, MeltTo, Height)) });
			}
		}
		for (int Ring = 0; Ring < Rings; ++Ring)
		{
			for (int K = 0; K < Round; ++K)
			{
				const int A = Ring * (Round + 1) + K, B = A + 1, C = A + Round + 1, D = C + 1;
				for (const int P : { A, C, B, B, C, D })
				{
					Out.Triangles.push_back(P);
				}
			}
		}
		return Out;
	}

	Ink InksOf(Kind K, double SunUp, double Overcast)
	{
		// The sun reddens as it sinks; the sky's light on the clouds' shaded sides is blue-grey, a deck's plain grey.
		const double Noon = Soft(6.0, 40.0, SunUp), Dull = std::clamp(Overcast, 0.0, 1.0);
		const double Strong = K == Kind::Deck ? 0.40 : 0.38 * (1.0 - 0.3 * Dull);
		const double Grey = K == Kind::Deck ? 1.0 : 0.6 * Dull;
		const double Low[3] = { 1.15, 0.72, 0.38 }, High[3] = { 1.0, 0.97, 0.92 }, Blue[3] = { 0.46, 0.53, 0.64 }, Plain[3] = { 0.52, 0.545, 0.575 };
		Ink Out{};
		for (int C = 0; C < 3; ++C)
		{
			Out.Sun[C] = Strong * (Low[C] + (High[C] - Low[C]) * Noon);
			Out.Sky[C] = 0.36 * (Blue[C] + (Plain[C] - Blue[C]) * Grey);
		}
		return Out;
	}

	double TurnAt(double Seconds, bool bTurned)
	{
		const double Turn = std::min(MostTurn, std::max(0.0, Seconds) * 0.5 / 60.0);
		return bTurned ? -Turn : Turn;
	}
}
