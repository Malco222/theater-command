#include "Battle/LandPall.h"

#include <algorithm>
#include <cmath>

namespace LandPall
{
	namespace
	{
		constexpr double Lasts = 170.0;   // seconds until two thirds of a bank's smoke is gone
		constexpr double Spreads = 11.0;  // square metres a second
		constexpr double Born = 17.0;     // half its width as it settles out of a burst, metres
	}

	double Pall::Dice()
	{
		Turn = Turn * 1664525u + 1013904223u;
		return static_cast<double>(Turn >> 8) * (1.0 / 16777216.0);
	}

	double Pall::MuchOf(double CalibreMm)
	{
		return std::pow(std::clamp(CalibreMm, 20.0, 240.0) / 105.0, 1.5);
	}

	void Pall::Begin(double WindX, double WindY, uint32_t Seed)
	{
		Clouds.assign(static_cast<size_t>(Most), Cloud());
		Shown.assign(static_cast<size_t>(Most), Bank());
		// (down among the hedges and the corn the air goes at half the wind)
		Wx = 0.5 * WindX;
		Wy = 0.5 * WindY;
		Sum = 0.0;
		Turn = Seed * 2654435761u + 1u;
	}

	double Pall::Reach(const Cloud& C) { return std::sqrt(Born * Born + 2.0 * Spreads * C.Age); }

	void Pall::Add(double X, double Y, double Much, double Black)
	{
		if (Clouds.empty() || !(Much > 0.0) || !std::isfinite(X + Y + Much)) return;
		Cloud* Best = nullptr;
		Cloud* Free = nullptr;
		double Nearest = 1e18, Least = 0.012;
		for (Cloud& C : Clouds)
		{
			if (!C.bOn)
			{
				if (!Free || Free->bOn) Free = &C;
				continue;
			}
			// (one that is all but gone gives its place up, where none is free)
			if ((!Free || Free->bOn) && C.Age > 60.0 && C.Seen < Least)
			{
				Least = C.Seen;
				Free = &C;
			}
			const double Off = std::hypot(C.X - X, C.Y - Y);
			if (Off < Nearest)
			{
				Nearest = Off;
				Best = &C;
			}
		}
		if (Best && (!Free || Nearest < 30.0 + 0.7 * Reach(*Best)))
		{
			// (into the bank that lies there: it is drawn a little toward the newcomer and grows younger by as much. Where there is
			// no room for a new one the nearest takes what is not too far, and the rest is lost)
			if (Nearest > 260.0) return;
			const double Share = Much / (Best->Much + Much);
			Best->X += (X - Best->X) * 0.5 * Share;
			Best->Y += (Y - Best->Y) * 0.5 * Share;
			Best->Black += (Black - Best->Black) * Share;
			Best->Age *= 1.0 - 0.6 * Share;
			Best->Much += Much;
			return;
		}
		if (!Free) return;
		*Free = Cloud();
		Free->bOn = true;
		Free->X = X;
		Free->Y = Y;
		Free->Much = Much;
		Free->Black = Black;
		Free->Turn = 6.28318530717958648 * Dice();
		Free->bFlip = Dice() < 0.5;
		Free->Wide = 1.25 + 0.45 * Dice();
	}

	void Pall::Step(double Seconds)
	{
		const double Dt = std::clamp(Seconds, 0.0, 5.0);
		Sum = 0.0;
		for (size_t K = 0; K < Clouds.size(); ++K)
		{
			Cloud& C = Clouds[K];
			Bank& B = Shown[K];
			if (!C.bOn)
			{
				B.Alpha = 0.0;
				continue;
			}
			C.X += Wx * Dt;
			C.Y += Wy * Dt;
			C.Age += Dt;
			C.Lived += Dt;
			C.Much *= std::exp(-Dt / Lasts);
			const double R = Reach(C), Thick = 1.0 - std::exp(-0.34 * C.Much * (Born * Born) / (R * R) * 2.6), Want = 0.50 * Thick;
			// (it comes out of the bursts' own smoke as that thins, over some ten seconds, and never jumps)
			C.Seen += (Want - C.Seen) * (1.0 - std::exp(-Dt / 7.0));
			Sum += C.Much;
			if (C.Much < 0.12 && C.Seen < 0.004)
			{
				C.bOn = false;
				B.Alpha = 0.0;
				continue;
			}
			B.X = C.X;
			B.Y = C.Y;
			B.HalfWide = R * C.Wide;
			B.HalfHigh = std::min(34.0, 7.0 + 0.36 * R);
			B.Alpha = C.Seen;
			B.Black = C.Black;
			// (long down the wind and a little aslant of it, each its own way)
			const double Lies = std::atan2(Wy, Wx) + 0.5 * std::sin(C.Turn);
			B.LieX = std::cos(Lies);
			B.LieY = std::sin(Lies);
			B.Turn = C.Turn + 0.045 * C.Lived;
			B.bFlip = C.bFlip;
		}
	}

	double Pall::Haze() const { return 1.0 + 0.35 * (1.0 - std::exp(-Sum / 90.0)); }
}
