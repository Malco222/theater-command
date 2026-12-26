#include "Battle/AirCityHouses.h"

#include "Battle/AirCitySpread.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace AirCityFire
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;
		constexpr int Cell = 2;          // (the fire goes from cell to cell, this many texels each way: a texel at a time cost a frame)
		constexpr uint16_t NoLot = 0xFFFFu;

		uint8_t Byte(double V) { return static_cast<uint8_t>(std::clamp(V + 0.5, 0.0, 255.0)); }
		double Clamp01(double V) { return std::clamp(V, 0.0, 1.0); }

		/** (WindX, WindY) one long, or nothing. */
		void Unit(double X, double Y, double& OutX, double& OutY)
		{
			const double Long = std::hypot(X, Y);
			OutX = Long > 1e-6 && Long < 1e6 ? X / Long : 0.0;
			OutY = Long > 1e-6 && Long < 1e6 ? Y / Long : 0.0;
		}
	}

	void Houses::Begin(double WindX, double WindY, double SunX, double SunY, uint32_t Seed, const HouseTune& Tune)
	{
		Fires.clear();
		Taken.clear();
		How = Tune;
		Own = Seed;
		Unit(WindX, WindY, WayX, WayY);
		Unit(SunX, SunY, SunX_, SunY_);
	}

	bool Houses::Holds(const Picture& Town, double X, double Y, double Across) const
	{
		const double Reach = 0.85 * std::min(Across, 600.0) + 2.0 * How.Long;
		return Town.Pixels && Town.High && std::isfinite(X) && std::isfinite(Y) && Across > 1.0 && Town.Frame.Step > 0.0
			&& Town.Frame.Holds(X - Reach, Y - Reach) && Town.Frame.Holds(X + Reach, Y + Reach);
	}

	std::vector<Blaze::Seat> Houses::Catch(const Picture& Town, double Air, double X, double Y, double Across)
	{
		std::vector<Blaze::Seat> Lit;
		if (!std::isfinite(Air) || !Holds(Town, X, Y, Across))
		{
			return Lit;
		}
		const AirLand::Frame& F = Town.Frame;
		const double Wide = std::min(Across, 600.0), Step = F.Step, Reach = 0.85 * Wide + 2.0 * How.Long;
		// (the cells it could reach, on the picture's own grid of them)
		const int Cells = F.W / Cell, CellRows = F.H / Cell;
		const int C0 = std::max(0, static_cast<int>((X - Reach - F.X0) / (Cell * Step))), C1 = std::min(Cells - 1, static_cast<int>((X + Reach - F.X0) / (Cell * Step)));
		const int R0 = std::max(0, static_cast<int>((F.Y1() - Y - Reach) / (Cell * Step))), R1 = std::min(CellRows - 1, static_cast<int>((F.Y1() - Y + Reach) / (Cell * Step)));
		const int W = C1 - C0 + 1, H = R1 - R0 + 1;
		const int MidK = static_cast<int>((X - F.X0) / (Cell * Step)) - C0, MidJ = static_cast<int>((F.Y1() - Y) / (Cell * Step)) - R0;
		if (W < 3 || H < 3 || MidK < 0 || MidJ < 0 || MidK >= W || MidJ >= H)
		{
			return Lit;
		}
		const size_t Row = static_cast<size_t>(W), Many = Row * static_cast<size_t>(H);
		const double Roof = How.Way.Roof;
		const int Red = Town.bBgra ? 2 : 0, Blue = Town.bBgra ? 0 : 2;
		auto TexelAt = [&F](int K, int J) { return static_cast<size_t>(J) * static_cast<size_t>(F.W) + static_cast<size_t>(K); };
		std::vector<Stands> Ways(Many, Stands::Open);
		for (int J = 0; J < H; ++J)
		{
			for (int K = 0; K < W; ++K)
			{
				int Tallest = 0, Bluer = 0;
				for (int B = 0; B < Cell; ++B)
				{
					for (int A = 0; A < Cell; ++A)
					{
						const size_t I = TexelAt((C0 + K) * Cell + A, (R0 + J) * Cell + B);
						Tallest = std::max(Tallest, static_cast<int>(Town.High[I]));
						Bluer += static_cast<int>(Town.Pixels[I * 4 + static_cast<size_t>(Blue)]) - static_cast<int>(Town.Pixels[I * 4 + static_cast<size_t>(Red)]);
					}
				}
				Ways[static_cast<size_t>(J) * Row + static_cast<size_t>(K)] = Tallest >= Roof ? Stands::Burns : Tallest < 1 && Bluer > 8 * Cell * Cell ? Stands::Water : Stands::Open;
			}
		}
		auto Place = [&](size_t I) { return static_cast<uint32_t>((R0 + static_cast<int>(I / Row)) * Cells + C0 + static_cast<int>(I % Row)); };
		const double CellStep = Cell * Step;
		const SpreadOver Went = SpreadFrom(Ways, W, H, static_cast<size_t>(MidJ) * Row + static_cast<size_t>(MidK),
			std::max<size_t>(4, static_cast<size_t>(0.25 * Pi * Wide * Wide / (CellStep * CellStep))), How.Way, WayX, WayY,
			[&](int K, int J) { return Even(Own, C0 + K, R0 + J, 28.0 / CellStep); }, [&](size_t I) { return Taken.find(Place(I)) != Taken.end(); });
		if (Went.Order.empty())
		{
			return Lit;
		}
		std::vector<float> After(Many, -1.0f);
		const double First = Went.Cost[Went.Order.front()], Last = std::max(Went.Cost[Went.Order.back()] - First, 1e-6);
		for (size_t I : Went.Order)
		{
			After[I] = static_cast<float>(ReachedAfter(std::max(0.0, Went.Cost[I] - First) / Last, How.Way));
		}

		// (the town's houses: plots in rows, the rows bent this way and that as an old town's are. Which plot a texel is on;
		// a house the fire has half of or more is its own whole, less is left standing)
		const int TW = W * Cell, TH = H * Cell, K0 = C0 * Cell, J0 = R0 * Cell;
		std::vector<int64_t> Plot(static_cast<size_t>(TW) * static_cast<size_t>(TH), -1);
		struct Tallied { int Has = 0, Lost = 0; float Soonest = 1e9f; double X = 0.0, Y = 0.0; uint16_t As = NoLot; };
		std::unordered_map<int64_t, Tallied> Plots;
		std::vector<double> BendX(Many), BendY(Many);
		for (int J = 0; J < H; ++J)
		{
			for (int K = 0; K < W; ++K)
			{
				const size_t C = static_cast<size_t>(J) * Row + static_cast<size_t>(K);
				BendX[C] = 26.0 * (Even(Own + 11u, C0 + K, R0 + J, 70.0 / CellStep) - 0.5);
				BendY[C] = 26.0 * (Even(Own + 12u, C0 + K, R0 + J, 70.0 / CellStep) - 0.5);
			}
		}
		for (int J = 0; J < TH; ++J)
		{
			for (int K = 0; K < TW; ++K)
			{
				if (Town.High[TexelAt(K0 + K, J0 + J)] < Roof)
				{
					continue;
				}
				const size_t C = static_cast<size_t>(J / Cell) * Row + static_cast<size_t>(K / Cell);
				const double PX = (K0 + K) * Step + BendX[C], PY = (J0 + J) * Step + BendY[C];
				const double Deep = std::floor(PY / How.Deep);
				const double Along = std::floor(PX / How.Long + 0.37 * Deep);
				const int64_t Its = (static_cast<int64_t>(Deep) + 100000) * 1000003 + static_cast<int64_t>(Along) + 100000;
				Plot[static_cast<size_t>(J) * static_cast<size_t>(TW) + static_cast<size_t>(K)] = Its;
				Tallied& T = Plots[Its];
				++T.Has;
				T.X += K0 + K;
				T.Y += J0 + J;
				if (After[C] >= 0.0f)
				{
					++T.Lost;
					T.Soonest = std::min(T.Soonest, After[C]);
				}
			}
		}
		Fire New;
		New.Start = Air;
		auto HouseOf = [&](int K, int J) -> uint16_t
		{
			if (K < 0 || J < 0 || K >= TW || J >= TH)
			{
				return NoLot;
			}
			const int64_t Its = Plot[static_cast<size_t>(J) * static_cast<size_t>(TW) + static_cast<size_t>(K)];
			if (Its < 0)
			{
				return NoLot;
			}
			Tallied& T = Plots[Its];
			if (T.As == NoLot && 2 * T.Lost >= T.Has && T.Has > 3 && New.Lots.size() + 1 < NoLot)
			{
				const uint32_t Id = static_cast<uint32_t>(Its % 4294967291LL);
				const int MK = static_cast<int>(T.X / T.Has), MJ = static_cast<int>(T.Y / T.Has);
				Lot L;
				L.After = T.Soonest;
				L.Odd = static_cast<float>(Share(Own, Id, 2u));
				// (the great blocks: where a slow noise stands high; the houses in them burn as one, the rest each by itself)
				const double Hot = 0.8 * Even(Own + 77u, MK, MJ, How.GreatEvery / Step) + 0.2 * Share(Own, Id, 3u);
				const double Great = Clamp01((Hot - (0.72 - 0.55 * How.Great)) / 0.13);
				L.Heat = static_cast<float>(std::max(Great * (0.45 + 0.55 * L.Odd), 0.12 + 0.4 * L.Odd * L.Odd));
				const double Few = How.FewLeast + (How.FewMost - How.FewLeast) * L.Odd, Long = How.GreatLeast + (How.GreatMost - How.GreatLeast) * L.Odd;
				L.Burns = Great < 0.35 && Share(Own, Id, 4u) < How.Spared ? 0.0f : static_cast<float>(Few + (Long - Few) * Great);
				T.As = static_cast<uint16_t>(New.Lots.size());
				New.Lots.push_back(L);
			}
			return T.As;
		};

		// (every texel of it: a street's as the fire passes, a house's with its house)
		const int SunK = SunX_ > 0.38 ? 1 : SunX_ < -0.38 ? -1 : 0, SunJ = SunY_ > 0.38 ? -1 : SunY_ < -0.38 ? 1 : 0;
		uint16_t Beside = NoLot;
		New.Burnt.reserve(Went.Order.size() * Cell * Cell);
		for (int J = 0; J < TH; ++J)
		{
			for (int K = 0; K < TW; ++K)
			{
				const size_t C = static_cast<size_t>(J / Cell) * Row + static_cast<size_t>(K / Cell);
				const bool bRoof = Plot[static_cast<size_t>(J) * static_cast<size_t>(TW) + static_cast<size_t>(K)] >= 0;
				if (!bRoof && After[C] < 0.0f)
				{
					continue;
				}
				Texel T;
				T.At = static_cast<uint32_t>(TexelAt(K0 + K, J0 + J));
				T.Odd = Byte(255.0 * Share(Own, T.At, 5u));
				if (!bRoof)
				{
					T.bStreet = true;
					T.After = After[C];
					T.Of = Beside;
					New.Burnt.push_back(T);
					continue;
				}
				const uint16_t Its = HouseOf(K, J);
				if (Its == NoLot || New.Lots[Its].Burns <= 0.0f)
				{
					continue;
				}
				Beside = Its;
				T.Of = Its;
				// (patches of it burn fiercer than others, whatever walls stand between, or a burning block reads as a wall of bricks)
				T.Heap = Byte(255.0 * Clamp01((Even(Own + 55u, K0 + K, J0 + J, 9.0 / Step) - 0.25) / 0.5));
				const uint16_t East = HouseOf(K + 1, J), South = HouseOf(K, J + 1), West = HouseOf(K - 1, J), North = HouseOf(K, J - 1);
				const bool bOuter = East == NoLot || South == NoLot || West == NoLot || North == NoLot;
				const double Odd = T.Odd / 255.0;
				T.bOuter = bOuter;
				if (bOuter || East != Its || South != Its)
				{
					T.Wall = Odd < (bOuter ? 0.12 : 0.3) ? 0 : Byte(255.0 * ((bOuter ? 0.7 : 0.45) + 0.3 * Odd)); // (here and there fallen in)
				}
				// (once the roof is gone the sun is on the walls that look to it, and the rooms behind them lie in shadow)
				const uint16_t Toward = HouseOf(K + SunK, J + SunJ), Away = HouseOf(K - SunK, J - SunJ);
				T.Lit = Byte(T.Wall ? (Toward != Its ? 235.0 : Away != Its ? 105.0 : 160.0) : (Toward != Its ? 60.0 : 130.0));
				const Tallied& Home = Plots[Plot[static_cast<size_t>(J) * static_cast<size_t>(TW) + static_cast<size_t>(K)]];
				const double Out = std::hypot(K0 + K - Home.X / Home.Has, J0 + J - Home.Y / Home.Has) * Step / How.Long;
				T.After = New.Lots[Its].After + static_cast<float>(1.6 * Out + 1.2 * Odd); // (out from the middle of its roof)
				New.Burnt.push_back(T);
			}
		}
		std::vector<size_t> Burning;
		for (size_t L = 0; L < New.Lots.size(); ++L)
		{
			if (New.Lots[L].Burns > 0.0f)
			{
				Burning.push_back(L);
			}
		}
		if (Burning.empty())
		{
			return Lit;
		}
		for (size_t I : Went.Order)
		{
			Taken.emplace(Place(I), true);
		}
		std::stable_sort(New.Burnt.begin(), New.Burnt.end(), [](const Texel& L, const Texel& R) { return L.After < R.After; });

		// (the flames that stand over the roofs: a great one on each of the hottest blocks, small ones scattered between. One
		// by the water is no wider than its way to it, so none stands over the river)
		std::vector<double> MidX(New.Lots.size(), 0.0), MidY(New.Lots.size(), 0.0);
		for (const auto& Each : Plots)
		{
			if (Each.second.As != NoLot)
			{
				MidX[Each.second.As] = F.X0 + (Each.second.X / Each.second.Has + 0.5) * Step;
				MidY[Each.second.As] = F.Y1() - (Each.second.Y / Each.second.Has + 0.5) * Step;
			}
		}
		auto ToWater = [&](double PX, double PY, double Within)
		{
			const int K = static_cast<int>((PX - F.X0) / CellStep) - C0, J = static_cast<int>((F.Y1() - PY) / CellStep) - R0, Far = static_cast<int>(Within / CellStep) + 1;
			double Least = Within;
			for (int B = std::max(0, J - Far); B <= std::min(H - 1, J + Far); ++B)
			{
				for (int A = std::max(0, K - Far); A <= std::min(W - 1, K + Far); ++A)
				{
					if (Ways[static_cast<size_t>(B) * Row + static_cast<size_t>(A)] == Stands::Water)
					{
						Least = std::min(Least, std::hypot(static_cast<double>(A - K), static_cast<double>(B - J)) * CellStep);
					}
				}
			}
			return Least;
		};
		const uint32_t Salt = Own + static_cast<uint32_t>(Fires.size()) * 7919u;
		const double Whole = std::clamp(static_cast<double>(Went.Order.size()) * CellStep * CellStep / 40000.0, 0.15, 2.0);
		const int Greats = std::clamp(static_cast<int>(std::lround(How.GreatSeats * Whole)), 1, 10), Smalls = std::clamp(static_cast<int>(std::lround(How.SmallSeats * Whole)), 2, 24);
		std::vector<double> Off(New.Lots.size(), 200.0);
		for (int S = 0; S < Greats + Smalls; ++S)
		{
			const bool bGreat = S < Greats;
			size_t Pick = Burning.front();
			double Most = -1.0;
			for (size_t L : Burning)
			{
				const double Heat = New.Lots[L].Heat, Worth = Off[L] * (bGreat ? Heat * Heat : 0.4 + 0.6 * New.Lots[L].Odd);
				if (Worth > Most)
				{
					Most = Worth;
					Pick = L;
				}
			}
			if (Most < (bGreat ? 14.0 : 5.0))
			{
				if (bGreat)
				{
					S = Greats - 1; // (no other block burns that fiercely)
					continue;
				}
				break;
			}
			const double Any = Share(Salt, static_cast<uint32_t>(S), 6u);
			Blaze::Seat One;
			One.X = MidX[Pick];
			One.Y = MidY[Pick];
			One.After = New.Lots[Pick].After;
			One.Size = bGreat ? (0.9 + 1.3 * Any) * (0.35 + 0.65 * New.Lots[Pick].Heat) : How.SmallLeast + How.SmallMore * Any * Any;
			One.Size = std::min(One.Size, 0.2 + ToWater(One.X, One.Y, 120.0) / 45.0);
			Lit.push_back(One);
			for (size_t L : Burning)
			{
				Off[L] = std::min(Off[L], std::hypot(MidX[L] - One.X, MidY[L] - One.Y));
			}
		}
		std::stable_sort(Lit.begin(), Lit.end(), [](const Blaze::Seat& L, const Blaze::Seat& R) { return L.After < R.After; });
		Fires.push_back(std::move(New));
		return Lit;
	}

	bool Houses::Paint(const Picture& Town, size_t Which, double Air, int Box[4])
	{
		if (!Town.Pixels || Which >= Fires.size())
		{
			return false;
		}
		Fire& F = Fires[Which];
		const double Since = Air - F.Start;
		// (twice a second, as Blaze's; each fire at its own moment, so that no two are painted in one frame for long)
		const uint32_t Now = Since > 0.0 && Since < 1e6 ? static_cast<uint32_t>(2.0 * Since) : 0u;
		if (!(Since >= 0.0) || Now == F.Beat)
		{
			return false;
		}
		F.Beat = Now;
		Box[0] = Box[1] = std::numeric_limits<int>::max();
		Box[2] = Box[3] = -1;
		const size_t Red = Town.bBgra ? 2 : 0, Blue = Town.bBgra ? 0 : 2;
		for (; F.Caught < F.Burnt.size() && static_cast<double>(F.Burnt[F.Caught].After) <= Since; ++F.Caught)
		{
			Texel& T = F.Burnt[F.Caught];
			const uint8_t* Px = Town.Pixels + static_cast<size_t>(T.At) * 4;
			T.Was[0] = Px[Red];
			T.Was[1] = Px[1];
			T.Was[2] = Px[Blue];
		}
		for (size_t I = 0; I < F.Caught; ++I)
		{
			Texel& T = F.Burnt[I];
			if (T.bOut)
			{
				continue;
			}
			const double Old = Since - static_cast<double>(T.After), Odd = T.Odd / 255.0;
			const Lot* L = T.Of < F.Lots.size() ? &F.Lots[T.Of] : nullptr;
			const double Heat = L ? L->Heat : 0.0, Burns = L ? L->Burns : 0.0, HouseOld = L ? Since - static_cast<double>(L->After) : 0.0;
			const double Left = Burns > 0.0 ? Clamp01(1.0 - HouseOld / Burns) : 0.0;
			const double Flick = 0.8 + 0.2 * Share(T.At, Now, 7u);
			double To[3], Dark = 0.0, Glows = 0.0;
			if (T.bStreet)
			{
				// (soot, and brick thrown across it; the light of a great block beside it)
				const double Rubble = Odd < 0.2 ? 1.0 : 0.0;
				To[0] = 27.0 + 62.0 * Rubble;
				To[1] = 24.0 + 54.0 * Rubble;
				To[2] = 23.0 + 45.0 * Rubble;
				Dark = 0.62 * Clamp01(Old / 14.0);
				Glows = 0.10 * Heat * Heat * std::sqrt(Left) * Clamp01(HouseOld / 4.0) * Flick;
			}
			else
			{
				const double Wall = T.Wall / 255.0, Lit = T.Lit / 160.0, Tint = L ? L->Odd : 0.5;
				// (a room: black, or grey with ash in one house of six; a wall: brick or plaster, smoked)
				const double Floor = Tint > 0.84 ? 58.0 : 21.0 + 14.0 * Odd;
				const double Room[3] = { Floor * Lit, 0.94 * Floor * Lit, 0.9 * Floor * Lit };
				const double Brick[3] = { (96.0 + 40.0 * Tint) * Lit, (84.0 + 40.0 * Tint) * Lit, (72.0 + 36.0 * Tint) * Lit };
				for (int C = 0; C < 3; ++C)
				{
					To[C] = Room[C] + (Brick[C] - Room[C]) * Wall;
				}
				Dark = 0.94 * Clamp01(Old / 5.0);
				// (the fire seen down through the roof: bright where it has a heap to feed on, a dull red round that, black
				// between; its walls dark against it, the outer ones most. Then red heaps, then single embers)
				const double Heap = T.Heap / 255.0;
				double Rooms = (0.6 + 0.4 * Odd) * (0.05 + 0.95 * Heap * Heap) * (1.0 - (T.bOuter ? 0.7 : 0.15) * Wall);
				if (How.bBeams)
				{
					const bool bBeam = Left > 0.45 && (T.At + (T.At >> 9)) % 3u == 0u;
					Rooms = (0.65 + 0.35 * Odd) * (0.2 + 0.8 * Heap) * (bBeam ? 0.55 : 1.0) * (1.0 - (T.bOuter ? 0.85 : 0.4) * Wall);
				}
				Glows = 1.25 * Clamp01(Old / 1.8) * (0.2 + 0.8 * Heat) * std::pow(Left, 0.45) * Rooms * Flick;
				if (Left <= 0.0 && Odd > 0.9 && T.Wall == 0)
				{
					Glows = 0.16 * Clamp01(1.0 - (HouseOld - Burns) / 60.0) * Flick;
				}
			}
			// (hotter: from a dull red through orange to yellow)
			const double Hot = Clamp01(Glows);
			const double Glow[3] = { 190.0 + 65.0 * Clamp01(3.0 * Hot), 46.0 + 150.0 * Hot, 8.0 + 86.0 * Hot * Hot };
			uint8_t* Px = Town.Pixels + static_cast<size_t>(T.At) * 4;
			const double Shows = Clamp01((How.bBeams ? 2.2 : 1.8) * Hot);
			double Is[3];
			for (int C = 0; C < 3; ++C)
			{
				const double Rest = T.Was[C] + (To[C] - T.Was[C]) * Dark;
				Is[C] = Rest + (Glow[C] - Rest) * Shows;
			}
			Px[Red] = Byte(Is[0]);
			Px[1] = Byte(Is[1]);
			Px[Blue] = Byte(Is[2]);
			Px[3] = Byte(255.0 * (1.0 - Hot));
			const int K = static_cast<int>(T.At % static_cast<uint32_t>(Town.Frame.W)), J = static_cast<int>(T.At / static_cast<uint32_t>(Town.Frame.W));
			Box[0] = std::min(Box[0], K);
			Box[1] = std::min(Box[1], J);
			Box[2] = std::max(Box[2], K);
			Box[3] = std::max(Box[3], J);
			T.bOut = Old > 15.0 && (T.bStreet ? Left <= 0.0 : HouseOld > Burns + (Odd > 0.9 ? 61.0 : 0.5));
		}
		return Box[2] >= Box[0];
	}
}
