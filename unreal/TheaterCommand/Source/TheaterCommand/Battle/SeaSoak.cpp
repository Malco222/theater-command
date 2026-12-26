#include "Battle/SeaSoak.h"

#include <algorithm>
#include <cmath>

namespace SeaSoak
{
	namespace
	{
		constexpr double Rad = 3.14159265358979 / 180.0;
		/** A picture is 1.7 times as wide as it is tall, or a little less. */
		constexpr double Aspect = 1.7;
		constexpr double Half = 0.5 * Lens;
		/** The column's white foot, across, for each metre of its height (battle-fx-sea-splashes.json). */
		constexpr double Broad = 0.14;
		/** What a picture straight into the sun loses of its worth. */
		constexpr double Shade = 0.50;

		double FarAt(const SeaRush::Stand& From, double Round, double Up)
		{
			const int C = static_cast<int>(std::floor(Round / SeaRush::Cell + 0.5 * SeaRush::Wide)), R = static_cast<int>(std::floor((Up - SeaRush::Low) / SeaRush::Cell));
			if (C < 0 || C >= SeaRush::Wide || R < 0 || R >= SeaRush::Tall) return -1.0;
			return SeaRush::Metres(From.Far[static_cast<size_t>(R) * static_cast<size_t>(SeaRush::Wide) + static_cast<size_t>(C)]);
		}
		/** 1 well inside Wide, 0 past its edge. */
		double Inside(double Off, double Wide) { return std::clamp((1.02 * Wide - std::fabs(Off)) / (0.28 * Wide), 0.0, 1.0); }
		double Mix(double A, double B, double U) { return A + (B - A) * U; }

		/** Something in the picture at one moment: round from the stand's middle, up, and what it is worth there. */
		struct Seen
		{
			double T = 0.0, Round = 0.0, Up = 0.0, Worth = 0.0;
		};
	}

	double Turned(double Seconds)
	{
		const double U = std::clamp((Seconds - Holds) / Turns, 0.0, 1.0);
		return U * U * (3.0 - 2.0 * U);
	}

	Shot Judge(const SeaRush::Stand& From, const SeaRush::Crew& Then, const Water& W, const std::vector<Barrel>& Guns, const Vec& Sun)
	{
		Shot Best;
		Best.Eye = From.Eye;
		for (const Barrel& G : Guns)
		{
			// (along it, and as far again before its muzzle)
			const Vec Off = From.Eye - G.Muzzle;
			const double Along = std::clamp(Off.X * G.Way.X + Off.Y * G.Way.Y + Off.Z * G.Way.Z, -G.Long, G.Long);
			if ((Off - G.Way * Along).Length() < 1.6 + (Along > 0.0 ? 0.35 * Along : 0.0)) return Best;
		}
		if (SeaRush::Passes(From.Eye, Then) < SeaRush::Clear) return Best;
		const double HalfUp = std::atan(std::tan(Half * Rad) / Aspect) / Rad;
		const auto Round = [&From](const Vec& Off) { return std::remainder(std::atan2(Off.Y, Off.X) / Rad - From.Yaw, 360.0); };
		const auto Up = [](const Vec& Off) { return std::atan2(Off.Z, std::hypot(Off.X, Off.Y)) / Rad; };

		// The column, while it goes up and hangs: she steams on, and leaves it astern.
		constexpr double Moments[] = { 0.3, 0.8, 1.4, 2.0, 2.7, 3.4 };
		std::vector<Seen> Column;
		double Stood = 0.0;
		for (const double T : Moments)
		{
			const Vec Off = Vec{ W.Column.X - W.Astern * T, W.Column.Y, 0.0 } - From.Eye;
			const double Away = std::hypot(Off.X, Off.Y), At = Round(Off);
			if (Away < 8.0) return Best; // (it would go up through the glass)
			// (as much of it as stands clear of her steel, from the sea to the top of what is known of that)
			double Clear = 0.0, Asked = 0.0;
			const double Wide = std::atan(0.5 * Broad * W.High / Away) / Rad;
			for (double R = -0.8 * Wide; R <= 0.81 * Wide; R += 0.4 * Wide)
				for (double E = 1.0; E < 19.0; E += SeaRush::Cell)
				{
					Asked += 1.0;
					Clear += FarAt(From, At + R, E) > std::min(Away - 0.5 * Broad * W.High, 45.0) ? 1.0 : 0.0;
				}
			// (at a hundred metres off it is a column among others)
			Stood = Clear / Asked * std::clamp(1.5 - Away / 90.0, 0.2, 1.0);
			Column.push_back({ T, At, 9.0, Stood });
		}
		// Its water, where it breaks on her.
		std::vector<Seen> Falls;
		for (const Water::Fall& F : W.Falls)
		{
			const Vec Off = Vec{ F.At.X, F.At.Y, F.At.Z + 0.35 * F.High } - From.Eye;
			const double Away = Off.Length();
			if (std::hypot(Off.X, Off.Y) < Dry && Off.Z > -4.0) return Best;
			const double At = Round(Off), E = Up(Off);
			if (FarAt(From, At, E) < Away - 1.6) continue;
			// (it is to come down on somebody, and near enough to be felt)
			const size_t When = std::min(static_cast<size_t>(std::lround(F.After / Every)), std::max<size_t>(Then.size(), 1) - 1);
			double Under = 0.0;
			if (When < Then.size())
				for (const ShipCrew::Foreseen& Man : Then[When]) Under += std::hypot(Man.Feet.X - F.At.X, Man.Feet.Y - F.At.Y) < 9.0 ? 1.0 : 0.0;
			Falls.push_back({ F.After + 0.35, At, E, std::clamp(F.High / 6.0, 0.4, 1.3) * std::pow(std::min(1.0, 15.0 / Away), 1.4) * std::min(0.6 + 0.15 * Under, 1.2) });
		}
		// Her men, all the while.
		std::vector<Seen> Men;
		int Looked = 0;
		for (size_t K = 1; K < Then.size(); K += 3, ++Looked)
			for (const ShipCrew::Foreseen& Man : Then[K])
			{
				const Vec Off = Vec{ Man.Feet.X, Man.Feet.Y, Man.Feet.Z + 0.68 * static_cast<double>(Man.High) } - From.Eye;
				const double Away = Off.Length();
				if (Away < 1.4 || Away > 24.0) continue;
				const double At = Round(Off);
				if (FarAt(From, At, Up(Off + Vec{ 0.0, 0.0, 0.32 * static_cast<double>(Man.High) })) < Away - 0.45) continue;
				Men.push_back({ static_cast<double>(K) * Every, At, Up(Off), std::pow(std::min(1.0, 4.6 / Away), 1.1) * (Away < 2.4 ? 0.4 : 1.0) });
			}

		const auto Close = [&From, HalfUp](double Yaw, double Tilt)
		{
			double Near = 0.0;
			int Asked = 0;
			for (double R = -Half + 0.5 * SeaRush::Cell; R < Half; R += SeaRush::Cell)
				for (double U = -HalfUp + 0.5 * SeaRush::Cell; U < HalfUp; U += SeaRush::Cell)
				{
					const double Far = FarAt(From, Yaw + R, Tilt + U);
					++Asked;
					Near += Far < 0.0 ? 0.0 : Far < 1.9 ? 1.0 : Far < 3.4 ? 0.4 : 0.0;
				}
			return Near / Asked;
		};
		// (above the level of the glass: a house or a turret's drum a few metres off is a blank wall, and hides the sky she fights under)
		const auto Walled = [&From, HalfUp](double Yaw, double Tilt)
		{
			double Shut = 0.0;
			int Asked = 0;
			for (double R = -Half + 0.5 * SeaRush::Cell; R < Half; R += SeaRush::Cell)
				for (double U = 0.5 * SeaRush::Cell; U < Tilt + HalfUp; U += SeaRush::Cell)
				{
					const double Far = FarAt(From, Yaw + R, U);
					if (Far < 0.0) continue;
					++Asked;
					Shut += Far < 11.0 ? 1.0 : Far < 20.0 ? 0.4 : 0.0;
				}
			return Asked > 0 ? Shut / Asked : 0.0;
		};
		constexpr double Step = 9.0, Swing = 54.0;
		// (it looks a little up at the column, and in the end along her deck)
		constexpr double Up0 = 7.0, Up1 = -1.0;
		const double Edge = 0.5 * SeaRush::Wide * SeaRush::Cell - 0.7 * Half;
		const int Ways = static_cast<int>(2.0 * Edge / Step + 0.01) + 1;
		std::vector<double> Close0, Close1; // (steel close before the glass, by the way it looks at first and in the end)
		for (int K = 0; K < Ways; ++K)
		{
			const double Way = -Edge + K * Step;
			Close0.push_back(std::max(0.0, Close(Way, Up0) - 0.10) + 1.1 * std::max(0.0, Walled(Way, Up0) - 0.30));
			Close1.push_back(std::max(0.0, Close(Way, Up1) - 0.10) + 1.1 * std::max(0.0, Walled(Way, Up1) - 0.36));
		}
		for (int I = 0; I < Ways; ++I)
			for (int J = 0; J < Ways; ++J)
			{
				const double A = -Edge + I * Step, B = -Edge + J * Step;
				if (std::fabs(B - A) > Swing + 0.01) continue;
				const auto Sum = [A, B, HalfUp](const std::vector<Seen>& All, bool bTall)
				{
					double Is = 0.0;
					for (const Seen& One : All)
					{
						const double K = Turned(One.T);
						Is += One.Worth * Inside(One.Round - Mix(A, B, K), Half) * (bTall ? 1.0 : Inside(One.Up - Mix(Up0, Up1, K), HalfUp));
					}
					return Is;
				};
				const double C = Sum(Column, true) / static_cast<double>(Column.size()), F = C < 0.3 ? 0.0 : Sum(Falls, false);
				if (F < 0.25) continue;
				const double M = Sum(Men, false) / std::max(Looked, 1);
				double Worth = 0.42 * C + 0.28 * F / (F + 0.8) * 1.4 + 0.30 * M / (M + 0.7) * 1.2;
				Worth -= 0.45 * (Close0[static_cast<size_t>(I)] + Close1[static_cast<size_t>(J)]);
				// (somebody from the first moment, not water alone)
				double First = 0.0;
				for (const Seen& One : Men)
					if (One.T < 0.75) First += One.Worth * Inside(One.Round - Mix(A, B, Turned(One.T)), Half) * Inside(One.Up - Up0, HalfUp);
				Worth -= 0.10 * std::max(0.0, 1.0 - First / 0.35);
				// (a slow hand)
				Worth -= 0.0006 * std::fabs(B - A);
				if (Sun.Length() > 0.5)
				{
					const Vec Way = SeaRush::WayOf(From.Yaw + 0.5 * (A + B), 0.0);
					// (against a low sun her men and her steel are black before white water: a picture for once in a while)
					Worth -= Shade * std::max(0.0, (Way.X * Sun.X + Way.Y * Sun.Y) / std::max(std::hypot(Sun.X, Sun.Y), 0.05));
				}
				if (Worth <= Best.Worth) continue;
				Best.Worth = Worth;
				Best.Yaw0 = From.Yaw + A;
				Best.Yaw1 = From.Yaw + B;
				Best.Up0 = Up0;
				Best.Up1 = Up1;
				Best.Column = C;
				Best.Falls = F;
				Best.Men = M;
			}
		return Best;
	}
}
