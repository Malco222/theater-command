#include "Battle/SeaSoak.h"

#include "Battle/SeaVeils.h"

#include <algorithm>
#include <cmath>
#include <utility>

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
		/** How far to each side of its foot the water it flings out goes, for each metre of its height, and how much of a picture
		 * that white may fill, over the seconds it hangs there: beyond that it is a blank wall and no column any more. The water of
		 * the greatest shells (some 90 m high) may fill Greater more of it: beside a battleship it can hardly fill less. (Until
		 * 26 December 2026 half of it, and nothing asked for the sea: the water filled over 0.56 of every other picture.) */
		constexpr double Flung = 0.45, Fair = 0.40, Greater = 0.10, Wall = 1.3;
		/** The sea beside it, out to where the enemy is: how much of the picture's width asks for no more, and what none costs. */
		constexpr double Open = 0.22, NoSea = 0.20;
		/** Farther from the glass than this, metres, water that comes down on her wets nobody one sees. */
		constexpr double Felt = 34.0;
		/** What a picture straight into the sun loses of its worth. */
		constexpr double Shade = 0.50;
		/** What a picture of her with nothing of her in the sun loses. */
		constexpr double Dark = 0.60;
		/** What a picture loses whose middle is a lifeboat, a mast or a seaplane on its catapult, and how much of that sort does no
		 * harm: every deck has something standing on it. */
		constexpr double Bars = 3.2, Few = 0.20;
		/** What a picture loses for the flames of her own fires in it, beyond a few that burn some way off, and for their smoke. (Until
		 * 26 December 2026 nobody asked where she burned: a deck in the splash was eight seconds of flames.) */
		constexpr double Fiery = 3.0, Ember = 0.06, Smoky = 0.9, Haze = 0.20;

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

	double SunAt(const Vec& At, const Vec& Sun, const Floor& Her)
	{
		const double Level = std::hypot(Sun.X, Sun.Y);
		if (!Her || Level < 1.0e-3) return 1.0;
		// (step by step toward it, over whatever stands there: no ship is wider than forty metres, and few things on one higher than fifty)
		const double Dx = Sun.X / Level, Dy = Sun.Y / Level, Rise = Sun.Z / Level;
		for (double S = 0.8; S < 260.0; S += S < 12.0 ? 0.6 : 1.2)
		{
			const double X = At.X + Dx * S, Y = At.Y + Dy * S, Z = At.Z + Rise * S;
			if (std::fabs(Y) > 20.0 || Z > 50.0) break;
			if (Her(X, Y) > Z) return 0.0;
		}
		return 1.0;
	}

	Blaze Burns(const Vec& Eye, double Yaw, double Up, double Wide, const std::vector<Fire>& Fires, const Vec& Air)
	{
		Blaze Is;
		if (Fires.empty()) return Is;
		const double Half_ = 0.5 * Wide, HalfUp = std::atan(std::tan(Half_ * Rad) / Aspect) / Rad;
		const auto Within = [](double A, double B, double Half0) { return std::max(0.0, std::min(B, Half0) - std::max(A, -Half0)) / (2.0 * Half0); };
		std::vector<SeaVeils::Puff> Puffs;
		for (const Fire& F : Fires)
		{
			const Vec Off = F.At - Eye;
			const double Away = std::hypot(Off.X, Off.Y), Side = 0.5 * F.Across, Tall = 1.5 * F.Across;
			if (Away < Side + 6.0 && std::fabs(Off.Z) < Tall + 3.0)
			{
				Is.bBurnt = true;
				return Is;
			}
			const double Round = std::remainder(std::atan2(Off.Y, Off.X) / Rad - Yaw, 360.0), Reach = std::atan(Side / Away) / Rad;
			Is.Flames += Within(Round - Reach, Round + Reach, Half_) * Within(std::atan2(Off.Z, Away) / Rad - Up, std::atan2(Off.Z + Tall, Away) / Rad - Up, HalfUp);
			// (its smoke, as SeaVeils has any fire's: she leaves it astern and the wind takes it, and it rises and spreads)
			for (const double Age : { 0.35, 0.8, 1.4, 2.2, 3.4, 5.0, 7.5, 11.0 })
			{
				const double Rises = std::pow(Age, 0.9);
				Puffs.push_back({ F.At + Air * Age + Vec{ 0.0, 0.0, 0.8 * F.Across + 4.0 * Rises }, 0.6 * F.Across + 3.0 * Rises, 0.85 * std::clamp((30.0 - Age) / 24.0, 0.0, 1.0) });
			}
		}
		Is.Flames = std::min(Is.Flames, 1.0);
		for (const double Aside : { -0.6, 0.0, 0.6 }) Is.Smoke += SeaVeils::Air::Hides(Puffs, Eye, Eye + SeaRush::WayOf(Yaw + Aside * Half_, Up) * 60.0) / 3.0;
		return Is;
	}

	double Turned(double Seconds)
	{
		const double U = std::clamp((Seconds - Holds) / Turns, 0.0, 1.0);
		return U * U * (3.0 - 2.0 * U);
	}

	Shot Judge(const SeaRush::Stand& From, const SeaRush::Crew& Then, const Water& W, const std::vector<Barrel>& Guns, const Vec& Sun, const Floor& Her, const std::vector<Fire>& Fires, const Vec& Air)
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
		std::vector<std::pair<double, double>> Whites; // (where its white begins and ends, round from the stand's middle, by the moment)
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
			const double White = std::atan(Flung * W.High * std::clamp(T / 1.8, 0.2, 1.0) / Away) / Rad;
			Whites.emplace_back(At - White, At + White);
		}
		// Its water, where it breaks on her.
		std::vector<Seen> Falls;
		for (const Water::Fall& F : W.Falls)
		{
			const Vec Off = Vec{ F.At.X, F.At.Y, F.At.Z + 0.35 * F.High } - From.Eye;
			const double Away = Off.Length();
			if (std::hypot(Off.X, Off.Y) < Dry && Off.Z > -4.0) return Best;
			const double At = Round(Off), E = Up(Off);
			if (Away > Felt || FarAt(From, At, E) < Away - 1.6) continue;
			// (it is to come down on somebody, and near enough to be felt)
			const size_t When = std::min(static_cast<size_t>(std::lround(F.After / Every)), std::max<size_t>(Then.size(), 1) - 1);
			double Under = 0.0;
			if (When < Then.size())
				for (const ShipCrew::Foreseen& Man : Then[When]) Under += std::hypot(Man.Feet.X - F.At.X, Man.Feet.Y - F.At.Y) < 9.0 ? 1.0 : 0.0;
			Falls.push_back({ F.After + 0.35, At, E, std::clamp(F.High / 6.0, 0.4, 1.3) * std::pow(std::min(1.0, 15.0 / Away), 1.4) * std::min(0.6 + 0.15 * Under, 1.2) });
		}
		// (it looks a little up at the column, and in the end along her deck)
		constexpr double Up0 = 7.0, Up1 = -1.0;
		// Her men, all the while.
		const bool bShade = Her && Sun.Length() > 0.5;
		std::vector<Seen> Men, Black;
		int Looked = 0;
		for (size_t K = 1; K < Then.size(); K += 3, ++Looked)
			for (const ShipCrew::Foreseen& Man : Then[K])
			{
				const Vec Off = Vec{ Man.Feet.X, Man.Feet.Y, Man.Feet.Z + 0.68 * static_cast<double>(Man.High) } - From.Eye;
				const double Away = Off.Length();
				if (Away < 1.4 || Away > 24.0) continue;
				const double At = Round(Off);
				if (FarAt(From, At, Up(Off + Vec{ 0.0, 0.0, 0.32 * static_cast<double>(Man.High) })) < Away - 0.45) continue;
				// (a man in her shade is a black shape, and right before the glass that is all there is to see)
				const bool bLit = !bShade || SunAt(From.Eye + Off, Sun, Her) > 0.5;
				// (nor one so near before a low eye that the picture's upper edge takes his head off)
				const double T = static_cast<double>(K) * Every;
				const bool bHeadless = Away < 4.5 && Up(Off + Vec{ 0.0, 0.0, 0.25 * static_cast<double>(Man.High) }) > Mix(Up0, Up1, Turned(T)) + HalfUp;
				if ((!bLit && Away < 3.8) || bHeadless) Black.push_back({ T, At, Up(Off), 1.0 });
				else Men.push_back({ T, At, Up(Off), std::pow(std::min(1.0, 4.6 / Away), 1.1) * (Away < 2.4 ? 0.4 : 1.0) * (bLit ? 1.0 : 0.45) });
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
		// How much of a picture is her, no farther off than one looks at her by herself, and how much of that the sun is on: on the side
		// of her that is in her own shade her steel and her men are black before white water. Every other cell each way is enough.
		constexpr int Apart = 2, Across = SeaRush::Wide / Apart, Down = SeaRush::Tall / Apart;
		std::vector<float> Shone; // (less than 0: nothing of hers near there; else 0 to 1)
		const auto Shine = [&]()
		{
			Shone.assign(static_cast<size_t>(Across * Down), -1.0f);
			for (int R = 0; R < Down; ++R)
				for (int C = 0; C < Across; ++C)
				{
					const double Yaw = (C * Apart + 1.0 - 0.5 * SeaRush::Wide) * SeaRush::Cell, Tilt = SeaRush::Low + (R * Apart + 1.0) * SeaRush::Cell;
					const double Far = FarAt(From, Yaw - 0.5 * SeaRush::Cell, Tilt - 0.5 * SeaRush::Cell);
					if (Far < 0.0 || Far > 34.0) continue;
					const Vec Way = SeaRush::WayOf(From.Yaw + Yaw - 0.5 * SeaRush::Cell, Tilt - 0.5 * SeaRush::Cell), P = From.Eye + Way * (Far - 0.25);
					// (a deck lies almost edge on to a low sun)
					const bool bFlat = Way.Z < -0.1 && P.Z - Her(P.X, P.Y) < 0.7;
					Shone[static_cast<size_t>(R * Across + C)] = static_cast<float>(SunAt(P, Sun, Her) * (bFlat ? std::clamp(0.2 + 1.2 * Sun.Z, 0.0, 1.0) : 1.0));
				}
		};
		const auto Hers = [&Shone, HalfUp](double Yaw, double Tilt) -> std::pair<double, double>
		{
			double Is = 0.0, On = 0.0;
			int Asked = 0;
			for (int R = 0; R < Down; ++R)
				for (int C = 0; C < Across; ++C)
				{
					if (std::fabs((C * Apart + 0.5 - 0.5 * SeaRush::Wide) * SeaRush::Cell - Yaw) > Half || std::fabs(SeaRush::Low + (R * Apart + 0.5) * SeaRush::Cell - Tilt) > HalfUp) continue;
					++Asked;
					const double One = static_cast<double>(Shone[static_cast<size_t>(R * Across + C)]);
					if (One < 0.0) continue;
					Is += 1.0;
					On += One;
				}
			return { Asked > 0 ? Is / Asked : 0.0, Asked > 0 ? On / Asked : 0.0 };
		};
		// What stands up off her deck, or hangs over it, between a few steps and a boat's length before the glass: a lifeboat in its
		// chocks or its davits, a mast, a crane's foot, a seaplane on its catapult. Close asks nearer than that, Walled above the
		// level of the glass only, and in the middle of the picture any of them is what the picture is of. A deck itself is not.
		std::vector<double> Posts;
		const auto StandsUp = [&]()
		{
			Posts.assign(SeaRush::Cells, 0.0);
			for (int R = 0; R < SeaRush::Tall; ++R)
				for (int C = 0; C < SeaRush::Wide; ++C)
				{
					const double Yaw = (C + 0.5 - 0.5 * SeaRush::Wide) * SeaRush::Cell, Tilt = SeaRush::Low + (R + 0.5) * SeaRush::Cell, Far = FarAt(From, Yaw, Tilt);
					if (Far < 0.0 || Far > 26.0) continue;
					const Vec Way = SeaRush::WayOf(From.Yaw + Yaw, Tilt), P = From.Eye + Way * Far, Before = From.Eye + Way * (Far - 0.6), Behind = From.Eye + Way * (Far + 0.5);
					if (std::max(std::fabs(Her(Before.X, Before.Y) - P.Z), std::fabs(Her(Behind.X, Behind.Y) - P.Z)) < 0.7) continue;
					// (a black one from farther off than one the sun is on: a funnel in the light is no worse a picture for being there)
					const double Gone = Far > 14.0 && bShade && SunAt(From.Eye + Way * (Far - 0.25), Sun, Her) <= 0.5 ? 26.0 : 19.0;
					Posts[static_cast<size_t>(R * SeaRush::Wide + C)] = std::clamp((Gone - Far) / 5.0, 0.0, 1.0);
				}
		};
		const auto Bar = [&Posts, HalfUp](double Yaw, double Tilt)
		{
			double Is = 0.0, Asked = 0.0;
			for (int R = 0; R < SeaRush::Tall; ++R)
				for (int C = 0; C < SeaRush::Wide; ++C)
				{
					const double Aside = std::fabs((C + 0.5 - 0.5 * SeaRush::Wide) * SeaRush::Cell - Yaw) / Half;
					if (Aside > 1.0 || std::fabs(SeaRush::Low + (R + 0.5) * SeaRush::Cell - Tilt) > HalfUp) continue;
					// (at its edge it is a frame, and does no harm)
					const double Counts = 1.0 - 0.8 * Aside * Aside;
					Asked += Counts;
					Is += Counts * Posts[static_cast<size_t>(R * SeaRush::Wide + C)];
				}
			return Asked > 0.0 ? Is / Asked : 0.0;
		};
		constexpr double Step = 9.0, Swing = 54.0;
		const double Edge = 0.5 * SeaRush::Wide * SeaRush::Cell - 0.7 * Half;
		const int Ways = static_cast<int>(2.0 * Edge / Step + 0.01) + 1;
		std::vector<double> Close0, Close1; // (steel close before the glass, by the way it looks at first and in the end)
		for (int K = 0; K < Ways; ++K)
		{
			const double Way = -Edge + K * Step;
			Close0.push_back(std::max(0.0, Close(Way, Up0) - 0.10) + 1.1 * std::max(0.0, Walled(Way, Up0) - 0.30));
			Close1.push_back(std::max(0.0, Close(Way, Up1) - 0.10) + 1.1 * std::max(0.0, Walled(Way, Up1) - 0.36));
		}
		std::vector<Blaze> Burns0, Burns1; // (her own fires, by the way it looks at first and in the end)
		for (int K = 0; !Fires.empty() && K < Ways; ++K)
		{
			Burns0.push_back(Burns(From.Eye, From.Yaw - Edge + K * Step, Up0, Lens, Fires, Air));
			Burns1.push_back(Burns(From.Eye, From.Yaw - Edge + K * Step, Up1, Lens, Fires, Air));
			if (Burns0.back().bBurnt) return Best;
		}
		std::vector<double> Bar0, Bar1;
		std::vector<std::pair<double, double>> Hers0, Hers1; // (how much of the picture she fills, and how much of it is she with the sun on her)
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
				Worth -= 0.45 * (Close0[static_cast<size_t>(I)] + Close1[static_cast<size_t>(J)]) + 0.45 * std::min(1.0, Sum(Black, false) / std::max(Looked, 1));
				// (somebody from the first moment, not water alone)
				double First = 0.0;
				for (const Seen& One : Men)
					if (One.T < 0.75) First += One.Worth * Inside(One.Round - Mix(A, B, Turned(One.T)), Half) * Inside(One.Up - Up0, HalfUp);
				Worth -= 0.10 * std::max(0.0, 1.0 - First / 0.35);
				// (the white water beside something, not a white picture: her men, and the sea she fights on)
				double Fills = 0.0, Sea = 0.0;
				for (size_t K = 2; K < Whites.size(); ++K)
				{
					const double Way = Mix(A, B, Turned(Column[K].T)), Share = 1.0 / static_cast<double>(Whites.size() - 2);
					Fills += Share * std::max(0.0, std::min(Whites[K].second, Way + Half) - std::max(Whites[K].first, Way - Half)) / (2.0 * Half);
					for (double R = 0.5 * SeaRush::Cell - Half; R < Half; R += SeaRush::Cell)
						Sea += (Way + R < Whites[K].first || Way + R > Whites[K].second) && FarAt(From, Way + R, 0.5) >= 45.0 ? Share * SeaRush::Cell / (2.0 * Half) : 0.0;
				}
				Worth -= Wall * std::max(0.0, Fills - Fair - Greater * std::clamp((W.High - 50.0) / 40.0, 0.0, 1.0)) + NoSea * std::max(0.0, 1.0 - Sea / Open);
				// (a slow hand)
				Worth -= 0.0006 * std::fabs(B - A);
				if (Sun.Length() > 0.5)
				{
					const Vec Way = SeaRush::WayOf(From.Yaw + 0.5 * (A + B), 0.0);
					// (against a low sun her men and her steel are black before white water: a picture for once in a while)
					Worth -= Shade * std::max(0.0, (Way.X * Sun.X + Way.Y * Sun.Y) / std::max(std::hypot(Sun.X, Sun.Y), 0.05));
				}
				// (somebody to feel it with)
				Worth -= 0.25 * std::max(0.0, 1.0 - M / 0.6);
				double Burning = 0.0;
				if (!Burns0.empty())
				{
					const Blaze &B0 = Burns0[static_cast<size_t>(I)], &B1 = Burns1[static_cast<size_t>(J)];
					Burning = std::max(B0.Flames, B1.Flames) + 0.5 * (B0.Smoke + B1.Smoke);
					Worth -= Fiery * std::max(0.0, std::max(B0.Flames, B1.Flames) - Ember) + Smoky * std::max(0.0, 0.5 * (B0.Smoke + B1.Smoke) - Haze);
				}
				if (Worth <= std::max(Best.Worth, Least)) continue;
				double Barred = 0.0;
				if (Her)
				{
					if (Posts.empty())
					{
						StandsUp();
						for (int K = 0; K < Ways; ++K)
						{
							Bar0.push_back(Bar(-Edge + K * Step, Up0));
							Bar1.push_back(Bar(-Edge + K * Step, Up1));
						}
					}
					Barred = 0.5 * (Bar0[static_cast<size_t>(I)] + Bar1[static_cast<size_t>(J)]);
					Worth -= Bars * std::max(0.0, Barred - Few);
					if (Worth <= std::max(Best.Worth, Least)) continue;
				}
				double Steel = 0.0, Lit = 1.0;
				if (bShade)
				{
					if (Shone.empty())
					{
						Shine();
						for (int K = 0; K < Ways; ++K)
						{
							Hers0.push_back(Hers(-Edge + K * Step, Up0));
							Hers1.push_back(Hers(-Edge + K * Step, Up1));
						}
					}
					const auto &H0 = Hers0[static_cast<size_t>(I)], &H1 = Hers1[static_cast<size_t>(J)];
					Steel = 0.5 * (H0.first + H1.first);
					Lit = Steel > 0.0 ? 0.5 * (H0.second + H1.second) / Steel : 0.0;
					Worth -= Dark * std::max(0.0, 1.0 - Lit / 0.40) + 0.25 * std::max(0.0, 1.0 - Steel / 0.22);
					if (Worth <= Best.Worth) continue;
				}
				Best.Worth = Worth;
				Best.Yaw0 = From.Yaw + A;
				Best.Yaw1 = From.Yaw + B;
				Best.Up0 = Up0;
				Best.Up1 = Up1;
				Best.Column = C;
				Best.Falls = F;
				Best.White = Fills;
				Best.Barred = Barred;
				Best.Burning = Burning;
				Best.Men = M;
				Best.Steel = Steel;
				Best.Lit = Lit;
			}
		return Best;
	}
}
