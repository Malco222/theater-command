#include "Battle/LandGrassFire.h"

#include "Battle/LandScape.h"

#include <algorithm>
#include <cmath>

namespace LandGrassFire
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		double Mix(double A, double B, double T) { return A + (B - A) * T; }

		double Smooth(double From, double To, double V)
		{
			const double T = std::clamp((V - From) / (To - From), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}

		uint64_t Stir(uint64_t K)
		{
			K ^= K >> 33;
			K *= 0xFF51AFD7ED558CCDull;
			K ^= K >> 33;
			K *= 0xC4CEB9FE1A85EC53ull;
			return K ^ (K >> 33);
		}

		double Unit(uint64_t K) { return static_cast<double>(Stir(K) >> 11) * (1.0 / 9007199254740992.0); }

		/** Soft hills and dales from 0 to 1, a metre one across. */
		double Lies(double X, double Y, uint64_t Seed)
		{
			const double Fx = std::floor(X), Fy = std::floor(Y);
			const double Tx = Smooth(0.0, 1.0, X - Fx), Ty = Smooth(0.0, 1.0, Y - Fy);
			auto At = [&](double I, double J) {
				return Unit(Seed ^ (static_cast<uint64_t>(static_cast<int64_t>(Fx + I)) * 0x9E3779B97F4A7C15ull) ^ (static_cast<uint64_t>(static_cast<int64_t>(Fy + J)) * 0xC2B2AE3D27D4EB4Full));
			};
			return Mix(Mix(At(0.0, 0.0), At(1.0, 0.0), Tx), Mix(At(0.0, 1.0), At(1.0, 1.0), Tx), Ty);
		}

		// ---- how it goes on
		/** How fast it runs with the wind, metres a second of life: in still air, and for each metre a second of it. */
		constexpr double CornRuns = 0.15, GrassRuns = 0.12, WindRuns = 0.085;
		/** How long a square stands in flames, seconds. */
		constexpr double CornLasts = 17.0, GrassLasts = 11.0;
		/** It asks again for a square a man stood near: so many seconds later, so many times. */
		constexpr double AsksAgain = 3.0;
		constexpr uint8_t AsksMost = 8;

		// ---- the flames
		using LandVeil::FlameFoot;
		using LandVeil::FlameTop;
		constexpr double FlameHalf = 2.1;       // half a flame's width in corn, metres
		constexpr double GrassFlame = 0.62;     // in grass, times it
		constexpr double FlameEvery = 1.0 / 18.0; // seconds from one of its pictures to the next
		constexpr double FlameNear = 170.0;     // metres to which every flame is drawn; past it ever fewer, and wider

		// ---- the smoke
		constexpr double FootSmokes = 7.0;     // so many burning squares make a foot smoke its most
		constexpr double SmokeTurns = 62.0;     // seconds its film takes to come round
		constexpr double PuffLasts = 9.0;       // seconds a billow is seen from where it leaves the flames
		constexpr int BillowsEach = 2;          // that a burning square gives off, so many seconds apart
		constexpr double PuffAgain = 5.5;
		constexpr double BillowCoats = 1.15;    // pictures that all of them may cover
		constexpr double PuffNear = 70.0;       // metres to which all of them are drawn; farther off fewer and wider
		constexpr double PuffFirst = 20.0, PuffLast = 61.0; // the pictures of a shell's film (T_LandBurst) it runs through: its smoke, once the earth is down
		constexpr double BandGone = 0.42, BandWhole = 0.80; // its long smoke is gone where the look goes along it so far (the sine of what is between them)
		constexpr int BandPuffs = 7;           // the billows that stand for it there, each foot's
		constexpr double BandCoats = 0.34;     // pictures that all of those may cover from PuffNear in; farther off less, as it falls
		constexpr double PuffWhole = 0.08, PuffGone = 0.26; // it thins out as it comes to cover these shares of the picture

		// ---- the burnt ground
		constexpr int Fine = static_cast<int>(Fires::PatchSide); // a point a metre
		constexpr LandField::Rgb8 Coal{ 62, 56, 50 }, Ash{ 136, 129, 119 }, Singed{ 82, 62, 40 };
	}

	std::function<Growth(double X, double Y)> GrowsOn(const LandField::Ground& G, bool bWet)
	{
		const LandField::Ground* Gp = &G;
		if (bWet || G.SnowLying() > 0.02) return [](double, double) { return Growth::None; };
		// (on the dry steppe a field of the rules is a hay meadow, of the same straw as the grass round it: a fire goes on across it)
		const bool bSteppe = G.OverAll() == LandField::LiesOver::Grass;
		return [Gp, bSteppe](double X, double Y) {
			const LandField::Surface Su = Gp->At(X, Y);
			const bool bCorn = Su.What == LandField::Drawn::Crop && Gp->CornAt(X, Y);
			const bool bGrass = Su.What == LandField::Drawn::Rough || Su.What == LandField::Drawn::Beyond || Su.What == LandField::Drawn::Pasture || (bSteppe && Su.What == LandField::Drawn::Crop);
			if (!bCorn && !bGrass) return Growth::None;
			const std::string Fx = Su.Fx;
			// ("mud": the thaw's and the autumn rains' wet ground, also on a day when nothing falls)
			if (Fx == "water" || Fx == "town" || Fx == "sand" || Fx == "rock" || Fx == "mud") return Growth::None;
			// (soil is as brown as straw, and does not burn: never ploughed land, beet, beans or a garden's beds. The land battle
			// tester's round three: flames crept over the furrows of a March field)
			const LandField::Lies Lie = Gp->LiesAt(X, Y);
			if (Lie == LandField::Lies::Ploughed || Lie == LandField::Lies::Planted || Lie == LandField::Lies::Beet || Lie == LandField::Lies::Paved) return Growth::None;
			// (ripe or gone to straw: LandField's own reckoning, Toned)
			const LandField::Rgb8 C = Gp->ShownAt(X, Y);
			const double R = std::max(1.0, static_cast<double>(C.R));
			const double Straw = Smooth(0.20, 0.34, (R - C.B) / R) * Smooth(1.06, 0.94, C.G / R);
			if (Straw < (bCorn ? 0.35 : 0.5)) return Growth::None;
			return bCorn ? Growth::Corn : Growth::Grass;
		};
	}

	void Fires::Begin(const Settings& S)
	{
		*this = Fires();
		Set = S;
		WindOf = std::hypot(S.WindX, S.WindY);
		if (WindOf > 0.05)
		{
			Wx = S.WindX / WindOf;
			Wy = S.WindY / WindOf;
		}
		WindOf = std::min(WindOf, 7.0);
	}

	void Fires::Ready()
	{
		if (NX > 0) return;
		NX = std::max(1, static_cast<int>(std::ceil(Set.Wide / Side)));
		NY = std::max(1, static_cast<int>(std::ceil(Set.Deep / Side)));
		const size_t Many = static_cast<size_t>(NX) * static_cast<size_t>(NY);
		At.assign(Many, -1.0f);
		Grown.assign(Many, 255);
		Gone.assign(Many, 0);
		Kept.assign(Many, 0);
		SkinAt.assign(static_cast<size_t>(NX / PatchCells + 1) * static_cast<size_t>(NY / PatchCells + 1), -1);
	}

	int Fires::CellOf(double X, double Y) const
	{
		if (NX <= 0 || !(X >= 0.0) || !(Y >= 0.0)) return -1;
		const int I = static_cast<int>(X / Side), J = static_cast<int>(Y / Side);
		return I < NX && J < NY ? J * NX + I : -1;
	}

	double Fires::Dice(int Cell, uint32_t Of) const { return Unit((static_cast<uint64_t>(Set.Seed) << 40) ^ (static_cast<uint64_t>(Of) << 32) ^ static_cast<uint64_t>(static_cast<uint32_t>(Cell))); }

	Growth Fires::GrowsIn(int Cell)
	{
		uint8_t& Is = Grown[static_cast<size_t>(Cell)];
		if (Is == 255)
		{
			const double X = (Cell % NX + 0.5) * Side, Y = (Cell / NX + 0.5) * Side;
			Is = static_cast<uint8_t>(!Set.Grows || (Set.Dug && Set.Dug(X, Y)) ? Growth::None : Set.Grows(X, Y));
		}
		return static_cast<Growth>(Is);
	}

	double Fires::LastsOf(int Cell) const
	{
		return (Grown[static_cast<size_t>(Cell)] == static_cast<uint8_t>(Growth::Corn) ? CornLasts : GrassLasts) * (0.75 + 0.5 * Dice(Cell, 3));
	}

	double Fires::HeatOf(const Flame& F) const
	{
		const double Age = Now - At[static_cast<size_t>(F.Cell)], Lasts = LastsOf(F.Cell);
		return Smooth(0.0, 2.2, Age) * Smooth(Lasts, 0.4 * Lasts, Age) * F.Stands;
	}

	bool Fires::Light(double X, double Y, bool bByShell)
	{
		if (!Set.Grows || All.size() >= static_cast<size_t>(MostFires) || (bByShell && ByShells >= FromShells)) return false;
		for (const Fire& F : All)
			if (X > F.X0 - Apart && X < F.X1 + Apart && Y > F.Y0 - Apart && Y < F.Y1 + Apart) return false;
		Ready();
		const int Cell = CellOf(X, Y);
		if (Cell < 0 || At[static_cast<size_t>(Cell)] >= 0.0f || GrowsIn(Cell) == Growth::None || (Set.Dug && Set.Dug(X, Y))) return false;
		for (const Spot& M : Folk)
			if (std::hypot(M.X - X, M.Y - Y) < KeepMen + Side) return false;
		Fire F;
		F.X = F.X0 = F.X1 = X;
		F.Y = F.Y0 = F.Y1 = Y;
		F.Born = Now;
		All.push_back(F);
		ByShells += bByShell ? 1 : 0;
		Catch(Cell, static_cast<uint8_t>(All.size() - 1));
		return true;
	}

	bool Fires::FromWreck(double X, double Y, double Long)
	{
		// (down the wind of her first, then round her: what stands at her side is pressed flat, a little farther off it stands)
		const double Down = std::atan2(Wy, Wx);
		for (int K = 0; K < 9; ++K)
		{
			const double A = Down + (K % 2 ? -1.0 : 1.0) * ((K + 1) / 2) * 0.35 * Pi * 0.63;
			for (const double Off : { 0.5 * Long + 1.2, 0.5 * Long + 3.5 })
				if (Light(X + Off * std::cos(A), Y + Off * std::sin(A))) return true;
		}
		return false;
	}

	double Fires::WreckAfter(int Vehicle) { return 5.0 + 11.0 * Unit(static_cast<uint64_t>(Vehicle) + 977u); }

	bool Fires::FromShell(double X, double Y, double CalibreMm, bool bPhosphorus)
	{
		if (!bPhosphorus && CalibreMm < 74.0) return false;
		const uint64_t Of = static_cast<uint64_t>(static_cast<int64_t>(std::floor(10.0 * X))) * 0x9E3779B97F4A7C15ull ^ static_cast<uint64_t>(static_cast<int64_t>(std::floor(10.0 * Y))) * 0xC2B2AE3D27D4EB4Full;
		if (Unit(Of ^ Set.Seed) > (bPhosphorus ? 0.20 : 0.014)) return false;
		return Light(X, Y, true) || Light(X + 3.0 * Wx, Y + 3.0 * Wy, true);
	}

	void Fires::Keep(const std::vector<Spot>& Men)
	{
		Folk = Men;
		if (NX <= 0 || !Alive()) return;
		++KeepTurn;
		const int Reach = static_cast<int>(std::ceil(KeepMen / Side));
		for (const Spot& M : Men)
		{
			const bool bNear = std::any_of(All.begin(), All.end(), [&M](const Fire& F) { return M.X > F.X0 - 12.0 && M.X < F.X1 + 12.0 && M.Y > F.Y0 - 12.0 && M.Y < F.Y1 + 12.0; });
			if (!bNear) continue;
			const int Mi = static_cast<int>(M.X / Side), Mj = static_cast<int>(M.Y / Side);
			for (int J = std::max(0, Mj - Reach); J <= std::min(NY - 1, Mj + Reach); ++J)
				for (int I = std::max(0, Mi - Reach); I <= std::min(NX - 1, Mi + Reach); ++I)
					if (std::hypot((I + 0.5) * Side - M.X, (J + 0.5) * Side - M.Y) < KeepMen + 0.5 * Side) Kept[static_cast<size_t>(J) * static_cast<size_t>(NX) + static_cast<size_t>(I)] = KeepTurn;
		}
	}

	/** Where the flame of a square stands. */
	Spot Fires::FootOf(int Cell) const
	{
		return { (Cell % NX + 0.5 + 0.7 * (Dice(Cell, 7) - 0.5)) * Side, (Cell / NX + 0.5 + 0.7 * (Dice(Cell, 8) - 0.5)) * Side };
	}

	void Fires::Catch(int Cell, uint8_t Of)
	{
		Fire& F = All[Of];
		At[static_cast<size_t>(Cell)] = static_cast<float>(Now);
		++F.Cells;
		++F.Live;
		++BurntCells;
		const int I = Cell % NX, J = Cell / NX;
		const double X = (I + 0.5) * Side, Y = (J + 0.5) * Side;
		F.X0 = std::min(F.X0, X);
		F.X1 = std::max(F.X1, X);
		F.Y0 = std::min(F.Y0, Y);
		F.Y1 = std::max(F.Y1, Y);
		Flame Lit;
		Lit.Cell = Cell;
		Lit.Of = Of;
		const Spot Foots = FootOf(Cell);
		Lit.Z = static_cast<float>(Set.Ground ? Set.Ground(Foots.X, Foots.Y) : 0.0);
		Hot.push_back(Lit);
		Billow Gives;
		Gives.X = Foots.X;
		Gives.Y = Foots.Y;
		Gives.Z = Lit.Z;
		Gives.Strong = static_cast<float>((0.55 + 0.45 * std::min(1.0, F.Live / FootSmokes)) * (GrowsIn(Cell) == Growth::Corn ? 1.0 : 0.7));
		for (int K = 0; K < BillowsEach; ++K)
		{
			Gives.Born = Now + 0.8 + 2.4 * Dice(Cell, 37u + static_cast<uint32_t>(K)) + PuffAgain * K;
			Gives.Own = Cell * BillowsEach + K;
			Rolls.push_back(Gives);
		}
		// To the sixteen round it: the eight beside it, and the eight a knight's move off, without which the line would run out
		// in eight corners.
		static constexpr int Way[16][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 }, { 2, 1 }, { 1, 2 }, { -1, 2 }, { -2, 1 }, { -2, -1 }, { -1, -2 }, { 1, -2 }, { 2, -1 } };
		// (an ellipse with the wind: the longer the harder it blows)
		const double Drawn = std::clamp(0.30 + 0.13 * WindOf, 0.30, 0.86);
		// (it frays and dies out as it comes to its size)
		const double Left = std::clamp(1.0 - static_cast<double>(F.Cells) / CellsEach, 0.0, 1.0);
		for (const int(&W)[2] : Way)
		{
			const int Ni = I + W[0], Nj = J + W[1];
			if (Ni < 0 || Nj < 0 || Ni >= NX || Nj >= NY) continue;
			const int To = Nj * NX + Ni;
			if (At[static_cast<size_t>(To)] >= 0.0f) continue;
			const Growth Is = GrowsIn(To);
			if (Is == Growth::None) continue;
			if (std::abs(W[0]) + std::abs(W[1]) == 3)
			{
				// (no leap over a lane or a ditch)
				const int Ai = I + W[0] / 2, Aj = J + W[1] / 2, Bi = Ni - W[0] / 2, Bj = Nj - W[1] / 2;
				if (GrowsIn(Aj * NX + Ai) == Growth::None || GrowsIn(Bj * NX + Bi) == Growth::None) continue;
			}
			if (Left < 0.35 && Dice(To, 5) > Left / 0.35) continue;
			const double Off = std::hypot(static_cast<double>(W[0]), static_cast<double>(W[1])), Along = (W[0] * Wx + W[1] * Wy) / Off;
			const double Runs = (Is == Growth::Corn ? CornRuns : GrassRuns) + WindRuns * WindOf;
			const double Px = (Ni + 0.5) * Side, Py = (Nj + 0.5) * Side;
			// (here thick and dry, there trodden or damp: tongues some fifteen metres wide, and each square its own)
			const double Dry = (0.45 + 1.15 * Lies(Px / 15.0, Py / 15.0, Set.Seed + 11u)) * (0.7 + 0.6 * Dice(To, 1));
			const double Speed = std::max(0.02, Runs * (1.0 - Drawn) / (1.0 - Drawn * Along) * Dry);
			Due.push({ Now + Off * Side / Speed, To, Of, 0 });
		}
	}

	/** Its corn is gone and its ground black. */
	void Fires::Bareness(int Cell)
	{
		Gone[static_cast<size_t>(Cell)] = 1;
		const int I = Cell % NX, J = Cell / NX;
		const int Many = static_cast<int>(BaredSide / Side), Across = NX / Many + 1;
		if (BaredNow.empty()) BaredNow.assign(static_cast<size_t>(Across) * static_cast<size_t>(NY / Many + 1), 0);
		if (uint8_t& Told = BaredNow[static_cast<size_t>(J / Many) * static_cast<size_t>(Across) + static_cast<size_t>(I / Many)]; !Told)
		{
			Told = 1;
			Bared.push_back({ (I / Many + 0.5) * BaredSide, (J / Many + 0.5) * BaredSide });
		}
		// (its own patch, and the ones beside it that its edge reaches into)
		for (int Dj = -1; Dj <= 1; ++Dj)
			for (int Di = -1; Di <= 1; ++Di)
			{
				const int Ni = I + Di, Nj = J + Dj;
				if (Ni < 0 || Nj < 0 || Ni >= NX || Nj >= NY) continue;
				Skins[static_cast<size_t>(SkinFor(Ni / PatchCells, Nj / PatchCells))].bChanged = true;
			}
	}

	std::vector<Spot> Fires::TakeBared()
	{
		std::vector<Spot> Out;
		Out.swap(Bared);
		const int Many = static_cast<int>(BaredSide / Side), Across = NX / Many + 1;
		for (const Spot& S : Out) BaredNow[static_cast<size_t>(S.Y / BaredSide) * static_cast<size_t>(Across) + static_cast<size_t>(S.X / BaredSide)] = 0;
		return Out;
	}

	void Fires::Step(double Seconds)
	{
		if (Seconds <= 0.0) return;
		const double To = Now + Seconds;
		while (!Due.empty() && Due.top().At <= To)
		{
			Next N = Due.top();
			Due.pop();
			if (At[static_cast<size_t>(N.Cell)] >= 0.0f || All[N.Of].Cells >= CellsEach) continue;
			Now = std::max(Now, N.At);
			if (KeepTurn > 1 && Kept[static_cast<size_t>(N.Cell)] == KeepTurn)
			{
				if (N.Tries < AsksMost)
				{
					N.At = Now + AsksAgain;
					++N.Tries;
					Due.push(N);
				}
				continue;
			}
			if (Set.Dug && Set.Dug((N.Cell % NX + 0.5) * Side, (N.Cell / NX + 0.5) * Side)) continue;
			Catch(N.Cell, N.Of);
		}
		Now = To;
		size_t Stay = 0;
		for (Flame F : Hot)
		{
			const double Age = Now - At[static_cast<size_t>(F.Cell)];
			if (!F.bBared && Age >= Bares)
			{
				F.bBared = true;
				Bareness(F.Cell);
			}
			if (Age >= LastsOf(F.Cell) && F.bBared)
			{
				--All[F.Of].Live;
				continue;
			}
			const bool bKept = KeepTurn > 1 && Kept[static_cast<size_t>(F.Cell)] == KeepTurn;
			F.Stands = static_cast<float>(std::clamp(F.Stands + (bKept ? -1.2 : 0.5) * Seconds, 0.12, 1.0));
			Hot[Stay++] = F;
		}
		Hot.resize(Stay);
		std::erase_if(Rolls, [this](const Billow& B) { return Now - B.Born >= PuffLasts; });
		Feed(Seconds);
	}

	/** Where its smoke stands: three feet along each fire's line, going with it. */
	void Fires::Feed(double Seconds)
	{
		struct Sum
		{
			double Low = 1e9, High = -1e9;
			double X[Feet] = {}, Y[Feet] = {}, W[Feet] = {}, S0[Feet] = {}, S1[Feet] = {};
		};
		std::vector<Sum> Of(All.size());
		auto Across = [this](int Cell) { return -(Cell % NX + 0.5) * Side * Wy + (Cell / NX + 0.5) * Side * Wx; };
		for (const Flame& F : Hot)
		{
			Sum& S = Of[F.Of];
			const double A = Across(F.Cell);
			S.Low = std::min(S.Low, A);
			S.High = std::max(S.High, A);
		}
		for (const Flame& F : Hot)
		{
			Sum& S = Of[F.Of];
			const double A = Across(F.Cell), W = 0.05 + HeatOf(F);
			const int K = std::clamp(static_cast<int>(Feet * (A - S.Low) / std::max(1.0, S.High - S.Low)), 0, Feet - 1);
			if (S.W[K] <= 0.0) S.S0[K] = S.S1[K] = A;
			S.S0[K] = std::min(S.S0[K], A);
			S.S1[K] = std::max(S.S1[K], A);
			S.X[K] += W * (F.Cell % NX + 0.5) * Side;
			S.Y[K] += W * (F.Cell / NX + 0.5) * Side;
			S.W[K] += W;
		}
		for (size_t N = 0; N < All.size(); ++N)
			for (int K = 0; K < Feet; ++K)
			{
				Foot& F = All[N].At[K];
				const Sum& S = Of[N];
				const bool bAny = S.W[K] > 0.0;
				if (bAny)
				{
					const double X = S.X[K] / S.W[K], Y = S.Y[K] / S.W[K], Goes = F.bSet ? 1.0 - std::exp(-Seconds / 5.0) : 1.0;
					F.X = Mix(F.X, X, Goes);
					F.Y = Mix(F.Y, Y, Goes);
					F.Wide = Mix(F.Wide, 4.0 + 0.5 * (S.S1[K] - S.S0[K]), Goes);
					F.bSet = true;
				}
				const double Aim = std::min(1.0, S.W[K] / FootSmokes);
				F.Flames = Aim;
				F.Strong = Mix(F.Strong, Aim, 1.0 - std::exp(-Seconds / (Aim > F.Strong ? 7.0 : 16.0)));
				if (!bAny && F.Strong < 0.01) F.Strong = 0.0;
			}
	}

	bool Fires::Alive() const
	{
		return !Hot.empty() || !Due.empty() || !Rolls.empty() || std::any_of(All.begin(), All.end(), [](const Fire& F) { return std::any_of(F.At, F.At + Feet, [](const Foot& A) { return A.Strong > 0.0; }); });
	}

	bool Fires::Bare(double X, double Y) const
	{
		const int Cell = All.empty() ? -1 : CellOf(X, Y);
		if (Cell < 0) return false;
		// (not in squares: what stands within half a square of the edge stands or is gone by its own place)
		const double Shake = 0.9 * Side;
		const int By = CellOf(X + Shake * (Lies(X / 1.7, Y / 1.7, 21) - 0.5), Y + Shake * (Lies(X / 1.7, Y / 1.7, 22) - 0.5));
		return Gone[static_cast<size_t>(By < 0 ? Cell : By)] != 0;
	}

	double Fires::CaughtAt(double X, double Y) const
	{
		const int Cell = CellOf(X, Y);
		return Cell < 0 ? -1.0 : static_cast<double>(At[static_cast<size_t>(Cell)]);
	}

	double Fires::HeatAt(double X, double Y) const
	{
		const int Cell = CellOf(X, Y);
		for (const Flame& F : Hot)
			if (F.Cell == Cell) return HeatOf(F);
		return 0.0;
	}

	void Fires::Smokes(std::vector<Foot>& Out) const
	{
		Out.clear();
		for (const Fire& F : All)
			for (const Foot& A : F.At)
				if (A.Strong > 0.0) Out.push_back(A);
	}

	// ---- the burnt ground

	int Fires::SkinFor(int I, int J)
	{
		int& Is = SkinAt[static_cast<size_t>(J) * static_cast<size_t>(NX / PatchCells + 1) + static_cast<size_t>(I)];
		if (Is < 0)
		{
			Is = static_cast<int>(Skins.size());
			Skins.emplace_back();
			Skins.back().I = I;
			Skins.back().J = J;
		}
		return Is;
	}

	std::vector<int> Fires::TakeChanged(int Most, int Rows)
	{
		std::vector<int> Out;
		const int Wide = Fine + 3;
		for (size_t K = 0; K < Skins.size() && Rows > 0; ++K)
		{
			SkinOf& S = Skins[K];
			if (S.Rows >= Wide) continue;
			if (S.High.empty())
			{
				S.High.resize(static_cast<size_t>(Wide) * static_cast<size_t>(Wide));
				S.Own.resize(S.High.size());
				S.Ragged.resize(static_cast<size_t>(Fine + 1) * static_cast<size_t>(Fine + 1));
				S.Black.assign(S.Ragged.size(), 0.0f);
				S.Point.assign(S.Ragged.size(), -1);
			}
			for (; S.Rows < Wide && Rows > 0; ++S.Rows, --Rows)
				for (int A = 0; A < Wide; ++A)
				{
					const double X = S.I * PatchSide + (A - 1), Y = S.J * PatchSide + (S.Rows - 1);
					const size_t P = static_cast<size_t>(S.Rows) * static_cast<size_t>(Wide) + static_cast<size_t>(A);
					S.High[P] = static_cast<float>(Set.Top ? Set.Top(X, Y) : Set.Ground ? Set.Ground(X, Y) : 0.0);
					S.Own[P] = Set.Shown ? Set.Shown(X, Y) : LandField::Rgb8{ 150, 125, 80 };
					if (S.Rows >= 1 && S.Rows <= Fine + 1 && A >= 1 && A <= Fine + 1) S.Ragged[static_cast<size_t>(S.Rows - 1) * static_cast<size_t>(Fine + 1) + static_cast<size_t>(A - 1)] = static_cast<float>(RaggedAt(X, Y));
				}
		}
		const size_t Many = Skins.size(), First = Many > 0 ? SkinNext % Many : 0;
		for (size_t N = 0; N < Many && static_cast<int>(Out.size()) < Most; ++N)
		{
			const size_t K = (First + N) % Many;
			SkinOf& S = Skins[K];
			if (!S.bChanged || S.Rows < Wide) continue;
			S.bChanged = false;
			LaySkin(S);
			Out.push_back(static_cast<int>(K));
			SkinNext = K + 1;
		}
		return Out;
	}

	/** A burnt edge's own dice there. */
	double Fires::RaggedAt(double X, double Y) { return Lies(X / 1.9, Y / 1.9, 31); }

	/** How far the ground is burnt at a place: 0 not, 1 black, ragged between. */
	double Fires::BlackAt(double X, double Y, double Ragged) const
	{
		if (NX <= 0) return 0.0;
		auto GoneAt = [this](int I, int J) { return I >= 0 && J >= 0 && I < NX && J < NY ? static_cast<double>(Gone[static_cast<size_t>(J) * static_cast<size_t>(NX) + static_cast<size_t>(I)]) : 0.0; };
		const double U = X / Side - 0.5, V = Y / Side - 0.5;
		const int I = static_cast<int>(std::floor(U)), J = static_cast<int>(std::floor(V));
		const double Fu = U - I, Fv = V - J;
		const double Is = Mix(Mix(GoneAt(I, J), GoneAt(I + 1, J), Fu), Mix(GoneAt(I, J + 1), GoneAt(I + 1, J + 1), Fu), Fv);
		return Is <= 0.0 ? 0.0 : Smooth(0.34, 0.66, Is + 0.46 * (Ragged - 0.5));
	}

	/** Singed straw at the edge, then coal, with ash lying on it where it burnt hottest. */
	LandField::Rgb8 Fires::InkOf(double X, double Y, double Is, const LandField::Rgb8& Own)
	{
		const double Edge = Smooth(0.0, 0.45, Is), In = Smooth(0.35, 0.85, Is);
		const double Pale = In * Smooth(0.56, 0.86, 0.65 * Lies(X / 4.3, Y / 4.3, 41) + 0.35 * Lies(X / 1.3, Y / 1.3, 42)) * 0.62, Tone = 0.82 + 0.36 * Lies(X / 2.2, Y / 2.2, 43);
		auto Of = [&](uint8_t G, uint8_t Si, uint8_t Co, uint8_t As) {
			return static_cast<uint8_t>(std::lround(std::clamp(Mix(Mix(Mix(G, Si * Tone, Edge), Co * Tone, In), As * Tone, Pale), 0.0, 255.0)));
		};
		return { Of(Own.R, Singed.R, Coal.R, Ash.R), Of(Own.G, Singed.G, Coal.G, Ash.G), Of(Own.B, Singed.B, Coal.B, Ash.B) };
	}

	LandField::Rgb8 Fires::Inked(double X, double Y, const LandField::Rgb8& Own) const
	{
		if (NX <= 0 || All.empty()) return Own;
		const double Is = BlackAt(X, Y, RaggedAt(X, Y));
		return Is > 0.0 ? InkOf(X, Y, Is, Own) : Own;
	}

	/** The skin's height: over the tracks that were pressed into the corn before it burnt, and down to the ground at its edge. */
	static float OverGround(float Ground, float Black) { return Ground + 0.012f + 0.045f * Black; }

	void Fires::LaySkin(SkinOf& S) const
	{
		LandField::Mesh& M = S.Laid;
		const int Wide = Fine + 3, Many = Fine + 1;
		std::vector<uint8_t> Cut(S.Black.size(), 0);
		for (int B = 0; B < Many; ++B)
			for (int A = 0; A < Many; ++A)
			{
				const double X = S.I * PatchSide + A, Y = S.J * PatchSide + B;
				const size_t P = static_cast<size_t>(B) * static_cast<size_t>(Many) + static_cast<size_t>(A), H = static_cast<size_t>(B + 1) * static_cast<size_t>(Wide) + static_cast<size_t>(A + 1);
				const float Is = static_cast<float>(BlackAt(X, Y, S.Ragged[P]));
				Cut[P] = Is > 0.0f && Set.Dug && Set.Dug(X, Y) ? 1 : 0;
				if (Is == S.Black[P]) continue;
				S.Black[P] = Is;
				if (S.Point[P] < 0) continue;
				const size_t K = static_cast<size_t>(S.Point[P]);
				M.Positions[3 * K + 2] = OverGround(S.High[H], Is);
				M.Colours[K] = InkOf(X, Y, Is, S.Own[H]);
			}
		auto PointOf = [&](int A, int B) {
			const size_t P = static_cast<size_t>(B) * static_cast<size_t>(Many) + static_cast<size_t>(A);
			if (S.Point[P] >= 0) return static_cast<uint32_t>(S.Point[P]);
			S.Point[P] = static_cast<int>(M.Colours.size());
			const double X = S.I * PatchSide + A, Y = S.J * PatchSide + B;
			const size_t H = static_cast<size_t>(B + 1) * static_cast<size_t>(Wide) + static_cast<size_t>(A + 1);
			M.Positions.push_back(static_cast<float>(X));
			M.Positions.push_back(static_cast<float>(Y));
			M.Positions.push_back(OverGround(S.High[H], S.Black[P]));
			const double Dx = 0.5 * (S.High[H + 1] - S.High[H - 1]), Dy = 0.5 * (S.High[H + static_cast<size_t>(Wide)] - S.High[H - static_cast<size_t>(Wide)]), Long = std::sqrt(Dx * Dx + Dy * Dy + 1.0);
			M.Normals.push_back(static_cast<float>(-Dx / Long));
			M.Normals.push_back(static_cast<float>(-Dy / Long));
			M.Normals.push_back(static_cast<float>(1.0 / Long));
			M.Colours.push_back(InkOf(X, Y, S.Black[P], S.Own[H]));
			return static_cast<uint32_t>(S.Point[P]);
		};
		M.Triangles.clear();
		for (int B = 0; B < Fine; ++B)
			for (int A = 0; A < Fine; ++A)
			{
				bool bSome = false, bCut = false;
				for (int K = 0; K < 4; ++K)
				{
					const size_t P = static_cast<size_t>(B + K / 2) * static_cast<size_t>(Many) + static_cast<size_t>(A + K % 2);
					bSome |= S.Black[P] > 0.0f;
					bCut |= Cut[P] != 0;
				}
				if (!bSome || bCut) continue;
				const uint32_t P0 = PointOf(A, B), P1 = PointOf(A + 1, B), P2 = PointOf(A + 1, B + 1), P3 = PointOf(A, B + 1);
				for (const uint32_t P : { P0, P1, P2, P0, P2, P3 }) M.Triangles.push_back(P);
			}
	}

	void Fires::Struck(double X, double Y, double Out)
	{
		for (SkinOf& S : Skins)
			if (X > S.I * PatchSide - Out && X < (S.I + 1) * PatchSide + Out && Y > S.J * PatchSide - Out && Y < (S.J + 1) * PatchSide + Out) S.bChanged = true;
	}

	// ---- the flames and the smoke

	namespace
	{
		/** How well a band of long smoke shows its side to a look that goes by Dx, Dy, Dz: 0 along it, 1 across it. */
		double SideOn(const LandFront::Piece& P, double Dx, double Dy, double Dz)
		{
			const double Look = std::max(1e-6, std::sqrt(Dx * Dx + Dy * Dy + Dz * Dz)), Way = std::max(1e-6, std::sqrt(P.DriftX * P.DriftX + P.DriftY * P.DriftY + P.Rise * P.Rise));
			const double Along = (Dx * P.DriftX + Dy * P.DriftY + Dz * P.Rise) / (Look * Way);
			return Smooth(BandGone, BandWhole, std::sqrt(std::max(0.0, 1.0 - Along * Along)));
		}
	}

	void Fires::Cards(const LandVeil::View& V, std::vector<LandVeil::Card>& Out) const
	{
		Out.clear();
		struct One
		{
			double Far = 0.0;
			LandVeil::Card Is;
		};
		std::vector<One> Laid;
		Laid.reserve(static_cast<size_t>(MostCards));
		// (more of them than the mesh holds: the far ones stand down first, for wider ones; shared evenly over five fires, every
		// one of them was a string of beads from the air)
		auto Weighs = [&](double Far) { return std::clamp(std::pow(FlameNear / std::max(1.0, Far), 1.5), 0.05, 1.0); };
		double Asked = 0.0;
		for (const Flame& F : Hot)
		{
			const auto [X, Y] = FootOf(F.Cell);
			Asked += Weighs(std::hypot(X - V.X, Y - V.Y));
		}
		const double Share = static_cast<double>(MostFlames) * 0.92 / std::max(1.0, Asked);
		int Many = 0;
		for (const Flame& F : Hot)
		{
			if (Many >= MostFlames) break;
			const double Rank = Dice(F.Cell, 9);
			double Heat = HeatOf(F);
			if (Heat < 0.03) continue;
			const auto [X, Y] = FootOf(F.Cell);
			const double Far = std::hypot(X - V.X, Y - V.Y);
			const double Counts = std::min(1.0, Weighs(Far) * std::min(1.0, Share));
			if (Rank >= Counts) continue;
			Heat *= Counts >= 1.0 ? 1.0 : std::min(1.0, (Counts - Rank) / 0.08);
			const double Of = Grown[static_cast<size_t>(F.Cell)] == static_cast<uint8_t>(Growth::Corn) ? 1.0 : GrassFlame;
			// (the line is no hedge: it stands high where the corn is thick and dry, and creeps knee-high between)
			const double High = 0.42 + 1.05 * Smooth(0.30, 0.72, Lies(X / 10.0, Y / 10.0, 51));
			const double Tall = (0.35 + 0.65 * Heat) * (0.75 + 0.6 * Dice(F.Cell, 10)) * Of * High;
			const double Half = FlameHalf * Of * std::min(1.8, 1.0 / std::sqrt(Counts)) * (0.85 + 0.3 * Dice(F.Cell, 11)) * (0.55 + 0.45 * High);
			One L;
			LandVeil::Card& C = L.Is;
			C.Of = LandVeil::Show::Flame;
			C.bUpright = true;
			C.bFlip = Dice(F.Cell, 12) < 0.5;
			C.From = FlameTop;
			C.To = FlameFoot;
			C.HalfWide = Half;
			C.HalfHigh = FlameHalf * 2.0 * (FlameFoot - FlameTop) * 1.25 * Tall;
			C.X = X;
			C.Y = Y;
			C.Z = F.Z + 0.96 * C.HalfHigh;
			C.Picture = std::fmod(64.0 * Dice(F.Cell, 13) + Now / FlameEvery, 64.0);
			C.Ink[0] = C.Ink[1] = C.Ink[2] = 1.0;
			// (a light carries farther than what it falls on, and none of it stands before the very lens)
			C.Alpha = std::min(1.0, 1.35 * Heat) * std::sqrt(LandFront::Clear(Far, 1.0, V.Sight)) * Smooth(1.5, 6.0, std::hypot(Far, C.Z - V.Z));
			if (C.Alpha < 0.004) continue;
			L.Far = Far;
			Laid.push_back(L);
			++Many;
		}
		const double Upright = 2.0 * std::tan(0.5 * std::clamp(V.Lens, 4.0, 100.0) * Pi / 180.0), Picture = Upright * Upright * 16.0 / 9.0;
		// The billows that roll off the flames, low, with the wind; above them the long smoke they feed. The chip pays for smoke
		// by the coat: what they all cover, each its share of the picture, is held to BillowCoats, so close by fewer of them are
		// laid, and thicker.
		struct Goes
		{
			const Billow* Of = nullptr;
			double X = 0.0, Y = 0.0, Z = 0.0, Half = 0.0, Alpha = 0.0, Counts = 0.0;
		};
		std::vector<Goes> Go;
		Go.reserve(Rolls.size());
		double Wanted = 0.0, Covered = 0.0;
		for (const Billow& B : Rolls)
		{
			const double Age = Now - B.Born, Of = Age / PuffLasts;
			if (Age <= 0.0 || Of >= 1.0) continue;
			Goes G;
			G.Of = &B;
			G.X = B.X + 0.7 * WindOf * Age * Wx;
			G.Y = B.Y + 0.7 * WindOf * Age * Wy;
			const double Off = std::hypot(G.X - V.X, G.Y - V.Y);
			// (far off fewer of them, and those wider: the fire smokes no less)
			G.Counts = std::clamp(std::pow(PuffNear / std::max(1.0, Off), 1.5), 0.04, 1.0);
			G.Half = 1.5 * (1.5 + 0.52 * Age) * (0.55 + 0.45 * B.Strong) * (0.8 + 0.45 * Dice(B.Own, 34)) * std::min(1.7, 1.0 / std::sqrt(G.Counts));
			G.Z = B.Z + 0.9 + (1.0 + 0.6 * Dice(B.Own, 35)) * Age * (0.6 + 0.4 * B.Strong) + 0.25 * G.Half;
			const double Away = std::hypot(Off, G.Z - V.Z), Covers = 4.0 * G.Half * G.Half / (Away * Away * Picture);
			G.Alpha = (0.45 + 0.55 * B.Strong) * Smooth(0.0, 0.9, Age) * Smooth(1.0, 0.40, Of) * Smooth(6.0, 20.0, Away) * Smooth(PuffGone, PuffWhole, Covers);
			if (G.Alpha < 0.05) continue;
			Wanted += G.Counts;
			Covered += G.Counts * Covers;
			Go.push_back(G);
		}
		// (where they would cover more than that, smaller ones first, and only then fewer: three great balls are no smoke)
		const double Less = std::clamp(std::pow(BillowCoats / std::max(0.01, Covered), 0.25), 0.62, 1.0);
		Covered *= Less * Less;
		const double Room = std::min({ 1.0, static_cast<double>(MostBillows) * 0.9 / std::max(1.0, Wanted), BillowCoats / std::max(0.01, Covered) });
		int Billows = 0;
		for (const Goes& G : Go)
		{
			if (Billows >= MostBillows) break;
			const Billow& B = *G.Of;
			const double Counts = Room * G.Counts, Rank = Dice(B.Own, 41);
			if (Rank >= Counts) continue;
			const double Age = Now - B.Born, Of = Age / PuffLasts;
			One L;
			LandVeil::Card& C = L.Is;
			C.Of = LandVeil::Show::Burst;
			C.bUpright = true;
			C.bFlip = Dice(B.Own, 32) < 0.5;
			C.X = G.X;
			C.Y = G.Y;
			C.Z = G.Z;
			C.HalfWide = G.Half * Less * (1.0 + 0.3 * Dice(B.Own, 37));
			C.HalfHigh = G.Half * Less * (1.0 - 0.2 * Dice(B.Own, 37));
			C.Picture = (Dice(B.Own, 36) < 0.5 ? 0.0 : 64.0) + Mix(PuffFirst + 14.0 * Dice(B.Own, 38), PuffLast, Of);
			C.Worn = 0.20 + 0.40 * Of;
			C.Alpha = Mix(0.60, 0.42, Room) * (G.Alpha - 0.05) / 0.95 * std::min(1.0, (Counts - Rank) / (0.25 * Counts));
			if (C.Alpha < 0.01) continue;
			const double Dx = C.X - V.X, Dy = C.Y - V.Y, Off = std::max(1.0, std::hypot(Dx, Dy));
			const double Far = std::exp(-Off / std::max(1.0, V.Sight)), Aside = std::clamp((V.SunX * Dy - V.SunY * Dx) / Off, -1.0, 1.0), Above = std::clamp(V.SunZ, 0.0, 1.0), Most = std::max(1.0, std::fabs(Aside) + Above);
			const double Glows = 0.8 * B.Strong * std::exp(-Age / 1.3); // (the flames' light on the youngest of them)
			C.Side = 0.75 * Far * Aside / Most;
			C.Above = 0.75 * Far * Above / Most;
			C.Ink[0] = Mix(LandVeil::AsHaze, 0.78 + 0.55 * Glows, Far);
			C.Ink[1] = Mix(LandVeil::AsHaze, 0.725 + 0.04 * Glows, Far);
			C.Ink[2] = Mix(LandVeil::AsHaze, 0.65 - 0.26 * Glows, Far);
			L.Far = Off;
			Laid.push_back(L);
			++Billows;
		}
		struct Stood
		{
			One L;
			double Covers = 0.0, Rank = 0.0;
		};
		std::vector<Stood> Along;
		double AlongCovers = 0.0, AlongNear = 1e9;
		for (size_t N = 0; N < All.size(); ++N)
			for (int K = 0; K < Feet; ++K)
			{
				const Foot& F = All[N].At[K];
				if (F.Strong < 0.015) continue;
				const int Own = static_cast<int>(N) * Feet + K;
				const double Grows = 0.45 + 0.55 * F.Strong, Under = Set.Ground ? Set.Ground(F.X, F.Y) : 0.0;
				LandFront::Piece P;
				P.Of = LandFront::Kind::Plume;
				P.X = F.X;
				P.Y = F.Y;
				P.Z = Under - 0.4;
				const double Goes = (95.0 + 70.0 * Dice(Own, 21)) * Grows * std::clamp(0.35 + 0.28 * WindOf, 0.35, 1.5);
				P.DriftX = Goes * Wx;
				P.DriftY = Goes * Wy;
				P.Rise = (34.0 + 26.0 * Dice(Own, 22)) * Grows;
				P.R1 = (24.0 + 12.0 * Dice(Own, 23)) * Grows + 1.6 * std::min(F.Wide, 18.0);
				P.Life = P.Period = SmokeTurns * (0.85 + 0.3 * Dice(Own, 24));
				P.Phase = SmokeTurns * Dice(Own, 25);
				P.Run = LandFront::PlumePictures;
				P.Sway = 5.0;
				P.SwayAt = 2.0 * Pi * Dice(Own, 26);
				P.bFlip = Dice(Own, 27) < 0.5;
				P.Alpha = 0.55 * std::pow(F.Strong, 0.6);
				for (P.Stretch = 0; P.Stretch < LandFront::Stretches; ++P.Stretch)
				{
					// (straw smoke: pale and a little brown, and the fire's own light in the lowest of it)
					const double Up = LandFront::StretchFrom(P.Stretch), Glows = 0.5 * F.Strong * std::exp(-Up / 0.05);
					P.Ink[0] = 0.86 + 0.55 * Glows;
					P.Ink[1] = 0.80 + 0.08 * Glows;
					P.Ink[2] = 0.72 - 0.24 * Glows;
					One L;
					if (!LandVeil::OfPiece(P, Now, V, L.Is)) continue;
					// (the lens stands clear of it, and low down the billows have its place; each corner by its own place alone,
					// or a seam shows where one stretch ends and the next begins)
					// (and nothing of it where the eye looks along it, as from over the field with the smoke coming on: a band seen
					// so narrows to a pale beam, and its film is drawn out to streaks. Billows stand for it there, below)
					for (int C = 0; C < 4; ++C)
					{
						const double* Is = L.Is.At[C];
						const double* Other = L.Is.At[C ^ 1];
						L.Is.Alphas[C] *= SideOn(P, 0.5 * (Is[0] + Other[0]) - V.X, 0.5 * (Is[1] + Other[1]) - V.Y, 0.5 * (Is[2] + Other[2]) - V.Z);
						L.Is.Alphas[C] *= Smooth(12.0, 60.0, std::hypot(Is[0] - V.X, Is[1] - V.Y, Is[2] - V.Z)) * Smooth(0.03, 0.30, 1.0 - L.Is.Spot[C] / LandVeil::PlumeSeat);
					}
					L.Is.Alpha = std::max({ L.Is.Alphas[0], L.Is.Alphas[1], L.Is.Alphas[2], L.Is.Alphas[3] });
					if (L.Is.Alpha < 0.003) continue;
					L.Far = std::hypot(L.Is.X - V.X, L.Is.Y - V.Y);
					Laid.push_back(L);
				}
				// (looked along, the same smoke is billows that climb the same way, one before another)
				for (int Q = 0; Q < BandPuffs; ++Q)
				{
					const double Up = std::fmod(Now / P.Period * 1.6 + (Q + 0.7 * Dice(Own * BandPuffs + Q, 28)) / BandPuffs, 1.0);
					const LandFront::Across Is = LandFront::Band(P, Up, Now, V.X, V.Y, V.Sight);
					const double Dx = Is.X - V.X, Dy = Is.Y - V.Y, Dz = Is.Z - V.Z, Off = std::max(1.0, std::hypot(Dx, Dy)), Away = std::hypot(Off, Dz), Half = 0.95 * Is.Half;
					const double Stands = 1.0 - SideOn(P, Dx, Dy, Dz);
					if (Stands < 0.02) continue;
					Stood T;
					T.L.Is.HalfWide = Half * 1.35;
					T.L.Is.HalfHigh = Half * 0.95;
					T.Covers = 4.0 * T.L.Is.HalfWide * T.L.Is.HalfHigh / (Away * Away * Picture);
					LandVeil::Card& C = T.L.Is;
					C.Of = LandVeil::Show::Burst;
					C.bFlip = Dice(Own * BandPuffs + Q, 29) < 0.5;
					C.X = Is.X;
					C.Y = Is.Y;
					C.Z = Is.Z + 0.3 * Half;
					C.Picture = (Dice(Own * BandPuffs + Q, 30) < 0.5 ? 0.0 : 64.0) + Mix(PuffFirst + 6.0, PuffLast - 6.0, Up);
					C.Worn = 0.35 + 0.25 * Up;
					C.Alpha = 0.9 * P.Alpha * Stands * Smooth(0.0, 0.14, Up) * Smooth(1.0, 0.68, Up) * Smooth(12.0, 60.0, Away) * Smooth(PuffGone, PuffWhole, 4.0 * Half * Half / (Away * Away * Picture));
					if (C.Alpha < 0.03) continue;
					const double Far = std::exp(-Off / std::max(1.0, V.Sight)), Aside = std::clamp((V.SunX * Dy - V.SunY * Dx) / Off, -1.0, 1.0), Above = std::clamp(V.SunZ, 0.0, 1.0), Most = std::max(1.0, std::fabs(Aside) + Above);
					C.Side = 0.75 * Far * Aside / Most;
					C.Above = 0.75 * Far * Above / Most;
					C.Ink[0] = Mix(LandVeil::AsHaze, 0.80, Far);
					C.Ink[1] = Mix(LandVeil::AsHaze, 0.75, Far);
					C.Ink[2] = Mix(LandVeil::AsHaze, 0.68, Far);
					T.L.Far = Off;
					// (those of one foot stand down so that the others stay evenly along it; of several feet not all at once)
					constexpr int Down[BandPuffs] = { 0, 4, 2, 6, 1, 5, 3 };
					T.Rank = (Down[Q] + 0.98 * Dice(Own, 31)) / BandPuffs;
					Along.push_back(T);
					AlongCovers += T.Covers;
					AlongNear = std::min(AlongNear, Off);
				}
			}
		// (held to its coats too: they stand one before another, so fewer hide as much, each a little thicker)
		const double AlongRoom = Along.empty() ? 1.0 : std::min(1.0, BandCoats * std::clamp(std::pow(PuffNear / AlongNear, 1.6), 0.08, 1.0) / std::max(0.01, AlongCovers));
		for (const Stood& T : Along)
		{
			if (T.Rank >= AlongRoom || Laid.size() >= static_cast<size_t>(MostCards)) continue;
			One L = T.L;
			L.Is.Alpha *= std::min(1.0, (AlongRoom - T.Rank) / 0.12);
			L.Is.Alpha = std::min(0.75, L.Is.Alpha * Mix(1.6, 1.0, AlongRoom));
			if (L.Is.Alpha >= 0.01) Laid.push_back(L);
		}
		std::vector<std::pair<double, int>> Order(Laid.size());
		for (size_t K = 0; K < Laid.size(); ++K) Order[K] = { -Laid[K].Far, static_cast<int>(K) };
		std::sort(Order.begin(), Order.end());
		Out.reserve(Laid.size());
		for (const std::pair<double, int>& K : Order) Out.push_back(Laid[static_cast<size_t>(K.second)].Is);
	}
}
