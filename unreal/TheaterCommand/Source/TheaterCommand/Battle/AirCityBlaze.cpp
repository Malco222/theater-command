#include "Battle/AirCityBlaze.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

namespace AirCityFire
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		/** 0 to 1, the same on every machine for the same numbers. */
		double Share(uint32_t A, uint32_t B, uint32_t C)
		{
			uint32_t H = (A * 2654435761u) ^ ((B + 0x9E3779B9u) * 0x85EBCA6Bu) ^ ((C + 0x7F4A7C15u) * 0xC2B2AE35u);
			H ^= H >> 16;
			H *= 0x85EBCA6Bu;
			H ^= H >> 13;
			H *= 0xC2B2AE35u;
			H ^= H >> 16;
			return static_cast<double>(H) / 4294967296.0;
		}

		/** The same, even from one texel to the next and changing over Wide of them. */
		double Even(uint32_t Seed, int K, int J, double Wide)
		{
			const double X = K / Wide, Y = J / Wide, KX = std::floor(X), KY = std::floor(Y);
			auto Ease = [](double U) { return U * U * (3.0 - 2.0 * U); };
			const double FX = Ease(X - KX), FY = Ease(Y - KY);
			auto At = [&](int DX, int DY) { return Share(Seed, static_cast<uint32_t>(static_cast<int>(KX) + DX), static_cast<uint32_t>(static_cast<int>(KY) + DY)); };
			const double Low = At(0, 0) + (At(1, 0) - At(0, 0)) * FX, High = At(0, 1) + (At(1, 1) - At(0, 1)) * FX;
			return Low + (High - Low) * FY;
		}

		uint8_t Byte(double V) { return static_cast<uint8_t>(std::clamp(V + 0.5, 0.0, 255.0)); }
	}

	void Blaze::Begin(const AirLand::Frame& Near, double WindX, double WindY, uint32_t Seed, const BlazeTune& Tune)
	{
		Fires.clear();
		Taken.clear();
		Ground = Near;
		How = Tune;
		Own = Seed;
		const double Blow = std::hypot(WindX, WindY);
		WayX = Blow > 1e-6 && Blow < 1e6 ? WindX / Blow : 0.0;
		WayY = Blow > 1e-6 && Blow < 1e6 ? WindY / Blow : 0.0;
	}

	std::vector<Blaze::Seat> Blaze::Catch(const AirLand::Country& Land, double Air, double X, double Y, double Across)
	{
		std::vector<Seat> Lit;
		if (!std::isfinite(Air) || !std::isfinite(X) || !std::isfinite(Y) || !(Across > 1.0) || Ground.W < 1 || Ground.H < 1 || !(Ground.Step > 0.0) || !Ground.Holds(X, Y))
		{
			return Lit;
		}
		const double Wide = std::min(Across, 600.0), Step = Ground.Step;
		const int Reach = static_cast<int>(std::ceil(0.85 * Wide / Step)) + 1; // (a round one is half its width from its middle; the country costs about a microsecond a texel)
		const int MidK = std::clamp(static_cast<int>((X - Ground.X0) / Step), 0, Ground.W - 1), MidJ = std::clamp(static_cast<int>((Ground.Y1() - Y) / Step), 0, Ground.H - 1);
		const int K0 = std::max(0, MidK - Reach), K1 = std::min(Ground.W - 1, MidK + Reach), J0 = std::max(0, MidJ - Reach), J1 = std::min(Ground.H - 1, MidJ + Reach);
		// (the country round it once more, on the picture's own texels, for how high it stands there: the scene keeps the
		// picture's colours and not its heights)
		AirLand::Frame Here;
		Here.Step = Step;
		Here.W = K1 - K0 + 1;
		Here.H = J1 - J0 + 1;
		Here.X0 = Ground.X0 + K0 * Step;
		Here.Y0 = Ground.Y1() - (J1 + 1) * Step;
		const size_t Row = static_cast<size_t>(Here.W), Many = Row * static_cast<size_t>(Here.H);
		std::vector<uint8_t> Ink(Many * 4);
		std::vector<float> High(Many, 0.0f);
		for (int J = 0; J < Here.H; ++J)
		{
			Land.PaintSpan(Here, J, 0, Here.W, Ink.data(), High.data());
		}
		auto Water = [&](size_t I) { return High[I] < 0.5f && Ink[I * 4 + 2] > Ink[I * 4] + 8; }; // (flat, and bluer than it is red)
		auto Place = [&](size_t I) { return static_cast<uint32_t>((J0 + static_cast<int>(I / Row)) * Ground.W + K0 + static_cast<int>(I % Row)); };

		// (out from the bomb's place, always on from whatever it has reached soonest: Dijkstra's way, a texel at a time. What
		// another fire has it goes past and leaves alone, so two that meet are one wider fire)
		std::vector<double> Cost(Many, std::numeric_limits<double>::infinity());
		std::vector<uint8_t> Done(Many, 0);
		std::vector<size_t> Order;
		using Reached = std::pair<double, size_t>;
		std::priority_queue<Reached, std::vector<Reached>, std::greater<Reached>> Next;
		const size_t From = static_cast<size_t>(MidJ - J0) * Row + static_cast<size_t>(MidK - K0);
		const size_t Most = std::max<size_t>(4, static_cast<size_t>(0.25 * Pi * Wide * Wide / (Step * Step)));
		Cost[From] = 0.0;
		Next.push({ 0.0, From });
		while (!Next.empty() && Order.size() < Most)
		{
			const Reached At = Next.top();
			Next.pop();
			const size_t I = At.second;
			if (Done[I])
			{
				continue;
			}
			Done[I] = 1;
			if (Taken.find(Place(I)) == Taken.end())
			{
				Order.push_back(I);
			}
			const int K = static_cast<int>(I % Row), J = static_cast<int>(I / Row);
			for (int DJ = -1; DJ <= 1; ++DJ)
			{
				for (int DK = -1; DK <= 1; ++DK)
				{
					const int NK = K + DK, NJ = J + DJ;
					if ((DK == 0 && DJ == 0) || NK < 0 || NJ < 0 || NK >= Here.W || NJ >= Here.H)
					{
						continue;
					}
					const size_t N = static_cast<size_t>(NJ) * Row + static_cast<size_t>(NK);
					if (Done[N] || Water(N))
					{
						continue;
					}
					const double Long = std::hypot(static_cast<double>(DK), static_cast<double>(DJ));
					const double With = (DK * WayX - DJ * WayY) / Long; // (rows run south; 1 straight down the wind)
					const double Odd = 0.35 + 1.5 * Even(Own, K0 + NK, J0 + NJ, 3.5);
					const double Whole = At.first + Long * (High[N] >= How.Roof ? 1.0 : How.Street) * Odd / (1.0 + How.Downwind * With);
					if (Whole < Cost[N])
					{
						Cost[N] = Whole;
						Next.push({ Whole, N });
					}
				}
			}
		}
		Fire New;
		New.Start = Air;
		std::vector<size_t> Roofs;
		if (!Order.empty())
		{
			const double First = Cost[Order.front()], Last = std::max(Cost[Order.back()] - First, 1e-6);
			New.Burnt.reserve(Order.size());
			for (size_t I : Order)
			{
				Texel T;
				T.K = K0 + static_cast<int>(I % Row);
				T.J = J0 + static_cast<int>(I / Row);
				const uint32_t Its = Place(I);
				const double Way = std::max(0.0, Cost[I] - First) / Last, Past = (Way - How.Lit) / std::max(1.0 - How.Lit, 1e-6);
				T.After = static_cast<float>(Past <= 0.0 ? How.Catch * Way / std::max(How.Lit, 1e-6) : How.Catch + (How.Spread - How.Catch) * std::pow(Past, 1.35)); // (ever slower as its edge grows)
				T.Odd = static_cast<float>(Share(Own, Its, 2u));
				const double Hot = Even(Own + 77u, T.K, T.J, 4.0) * 0.65 + Even(Own + 99u, T.K, T.J, 1.7) * 0.35;
				T.Heat = static_cast<float>(std::clamp((Hot - 0.3) / 0.42, 0.0, 1.0));
				if (High[I] >= How.Roof)
				{
					T.Burns = static_cast<float>(How.BurnLeast + (How.BurnMost - How.BurnLeast) * T.Heat * (0.4 + 0.6 * T.Odd));
					Roofs.push_back(New.Burnt.size());
				}
				New.Burnt.push_back(T);
			}
		}
		if (Roofs.empty())
		{
			return Lit;
		}
		for (size_t I : Order)
		{
			Taken.emplace(Place(I), true);
		}

		// (the houses whose flames stand over the roofs: the first the bomb's own, each next the one farthest from all so far,
		// the fiercest counting as farther, so they lie over whatever shape the fire has and thickest where it is hottest)
		const double Built = static_cast<double>(Order.size()) * Step * Step;
		const int Seats = std::clamp(static_cast<int>(std::lround(Built / (How.SeatEvery * How.SeatEvery))), 3, std::max(3, How.SeatsMost));
		std::vector<double> Off(Roofs.size(), std::numeric_limits<double>::infinity());
		const uint32_t Salt = Own + static_cast<uint32_t>(Fires.size()) * 7919u;
		size_t Pick = 0;
		for (int S = 0; S < Seats; ++S)
		{
			const Texel& T = New.Burnt[Roofs[Pick]];
			const uint32_t Its = static_cast<uint32_t>(S);
			Seat One;
			One.X = Ground.X0 + (T.K + 0.2 + 0.6 * Share(Salt, Its, 4u)) * Step;
			One.Y = Ground.Y1() - (T.J + 0.2 + 0.6 * Share(Salt, Its, 5u)) * Step;
			One.After = T.After;
			const double Big = Share(Salt, Its, 6u); // (many low ones and a few great ones)
			One.Size = 0.5 + 0.8 * Big * Big + 0.55 * static_cast<double>(T.Heat);
			Lit.push_back(One);
			double Farthest = 0.0;
			for (size_t R = 0; R < Roofs.size(); ++R)
			{
				const Texel& O = New.Burnt[Roofs[R]];
				Off[R] = std::min(Off[R], std::hypot(static_cast<double>(O.K - T.K), static_cast<double>(O.J - T.J)) * (0.4 + 0.3 * O.Odd + 0.6 * O.Heat));
				if (Off[R] > Farthest)
				{
					Farthest = Off[R];
					Pick = R;
				}
			}
			if (Farthest * Step < 0.4 * How.SeatEvery)
			{
				break;
			}
		}
		std::stable_sort(Lit.begin(), Lit.end(), [](const Seat& L, const Seat& R) { return L.After < R.After; });
		Fires.push_back(std::move(New));
		return Lit;
	}

	bool Blaze::Paint(size_t Which, double Air, uint8_t* Pixels, bool bBgra, int Box[4])
	{
		if (!Pixels || Which >= Fires.size())
		{
			return false;
		}
		Fire& F = Fires[Which];
		const double Since = Air - F.Start;
		// (twice a second is enough for embers seen from kilometres up, and a picture sent anew costs a little each time)
		const uint32_t Now = Since > 0.0 && Since < 1e6 ? static_cast<uint32_t>(2.0 * Since) : 0u;
		if (!(Since >= 0.0) || Now == F.Beat)
		{
			return false;
		}
		F.Beat = Now;
		Box[0] = Box[1] = std::numeric_limits<int>::max();
		Box[2] = Box[3] = -1;
		auto At = [&](const Texel& T) { return Pixels + (static_cast<size_t>(T.J) * static_cast<size_t>(Ground.W) + static_cast<size_t>(T.K)) * 4; };
		for (; F.Caught < F.Burnt.size() && static_cast<double>(F.Burnt[F.Caught].After) <= Since; ++F.Caught)
		{
			Texel& T = F.Burnt[F.Caught];
			std::copy(At(T), At(T) + 3, T.Was);
		}
		for (size_t I = 0; I < F.Caught; ++I)
		{
			Texel& T = F.Burnt[I];
			if (T.bOut)
			{
				continue;
			}
			const bool bHouse = T.Burns > 0.0f;
			const double Old = Since - static_cast<double>(T.After), Burns = static_cast<double>(T.Burns), Odd = static_cast<double>(T.Odd), Heat = static_cast<double>(T.Heat);
			// (what is left of it: a gutted house a black hollow, now and then a wall still pale; a street under soot)
			const double Black = std::clamp(Old / (bHouse ? 6.0 : 20.0), 0.0, 1.0) * (bHouse ? (Odd > 0.9 ? 0.4 : 0.88) : 0.6);
			// (and while it burns, the fire seen down through where its roof was: bright at first, then red, then embers)
			double Glows = 0.0;
			if (bHouse && Old < Burns)
			{
				const double Left = 1.0 - Old / Burns, Flick = Share(static_cast<uint32_t>(T.K * 4099 + T.J), Now, 7u);
				Glows = std::clamp(Old / 2.0, 0.0, 1.0) * std::pow(Left, 0.6) * (0.3 + 0.7 * Heat) * (0.6 + 0.4 * Odd) * (0.75 + 0.25 * Flick);
			}
			const double Soot[3] = { 20.0, 18.0, 17.0 };
			const double Glow[3] = { 255.0, 70.0 + 105.0 * Glows, 12.0 + 60.0 * Glows * Glows };
			uint8_t* Px = At(T);
			for (int C = 0; C < 3; ++C)
			{
				const int Its = bBgra ? 2 - C : C;
				const double Rest = T.Was[C] + (Soot[Its] - T.Was[C]) * Black;
				Px[C] = Byte(Rest + (Glow[Its] - Rest) * Glows);
			}
			Box[0] = std::min(Box[0], T.K);
			Box[1] = std::min(Box[1], T.J);
			Box[2] = std::max(Box[2], T.K);
			Box[3] = std::max(Box[3], T.J);
			T.bOut = Old > (bHouse ? std::max(Burns, 6.0) : 20.0);
		}
		return Box[2] >= Box[0];
	}
}
