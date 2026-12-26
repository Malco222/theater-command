// A battle at sea by itself (Campaign/MapSeaFight.h, tc.Map.TrueFightSea), plain numbers: fleets of every make, thrown by dice.
// Who is lost is shown, the largest first, and nobody else sinks; every blow is somebody's shell, fired by a ship that was still
// fighting and whose guns were on her; no gun goes round faster than SwingsBy allows or fires on its way; no two ships touch;
// what misses falls into the water and not on a deck; and it can be told in time.
// Usage: sea_plan [battles=400] [seed=1]
#include "Campaign/MapSeaFight.h"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

using namespace TheaterMapSeaFight;

namespace
{
	long Checks = 0, Faults = 0;
	std::map<std::string, int> Said;
	void Check(bool bHolds, const char* Fault, const std::string& Where)
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			if (Said[Fault]++ < 4) { std::printf("  FAULT: %s: %s\n", Fault, Where.c_str()); }
		}
	}
	struct FCorners { double X[4], Y[4]; };
	FCorners Corners(const FShip& She, const FPose& Pose, double More)
	{
		FCorners Out{};
		const double A = Pose.Turn / 57.29578, C = std::cos(A), S = std::sin(A), L = 0.5 * She.Long + More, B = 0.5 * She.Beam + More;
		const double Ax[4] = { L, L, -L, -L }, By[4] = { B, -B, -B, B };
		for (int K = 0; K < 4; ++K) { Out.X[K] = Pose.X + C * Ax[K] - S * By[K]; Out.Y[K] = Pose.Y + S * Ax[K] + C * By[K]; }
		return Out;
	}
	bool Touch(const FCorners& A, const FCorners& B)
	{
		for (const FCorners* Of : { &A, &B })
		{
			for (int K = 0; K < 2; ++K)
			{
				const double Nx = Of->X[K + 1] - Of->X[K], Ny = Of->Y[K + 1] - Of->Y[K];
				double Al = 1e18, Ah = -1e18, Bl = 1e18, Bh = -1e18;
				for (int J = 0; J < 4; ++J)
				{
					const double P = A.X[J] * Nx + A.Y[J] * Ny, Q = B.X[J] * Nx + B.Y[J] * Ny;
					Al = std::min(Al, P); Ah = std::max(Ah, P); Bl = std::min(Bl, Q); Bh = std::max(Bh, Q);
				}
				if (Ah < Bl || Bh < Al) { return false; }
			}
		}
		return true;
	}
}

int main(int Words, char** Word)
{
	const int Battles = Words > 1 ? std::atoi(Word[1]) : 400;
	const uint32_t First = Words > 2 ? static_cast<uint32_t>(std::atoi(Word[2])) : 1u;
	double LongestUntil = 0.0, LatestTold = 0.0, FastestSwing = 0.0, Widest = 0.0, Closest = 1e9;
	int MostSalvos = 0, MostHits = 0;
	long Early = 0, Salvos = 0, Hits = 0, Unhit = 0, Lost = 0;
	for (int F = 0; F < Battles; ++F)
	{
		const uint32_t Seed = First * 1000003u + static_cast<uint32_t>(F);
		uint32_t Cast = 0;
		auto Dice = [&](int Many) { return static_cast<int>(Throw(Seed, 9000u + ++Cast) * Many) % std::max(Many, 1); };
		FForce Force[2];
		for (FForce& Each : Force)
		{
			const int Kind = Dice(5);
			Each.Has = { Kind == 0 ? 1 + Dice(6) : Kind == 1 ? Dice(2) : 0, Dice(4) == 0 ? 1 + Dice(3) : 0, Kind < 3 ? Dice(7) : 0, Kind == 4 ? 1 + Dice(4) : Dice(20) };
			if (Each.All() == 0) { Each.Has[Destroyer] = 1; }
			if (Dice(12) == 0) { Each.Has = { 0, 1 + Dice(2), 0, 0 }; }
			const int Fate = Dice(4);
			for (size_t K = 0; K < Classes; ++K) { Each.Lost[K] = Fate == 0 ? 0 : Fate == 3 ? Each.Has[K] : Dice(Each.Has[K] + 1) / 2; }
		}
		if (Dice(5) == 0) { Force[1].Lost = Force[1].Has; }
		const int Most = 2 + Dice(4);
		std::vector<FHull> Hulls;
		std::string Name = "battle " + std::to_string(F) + ", most " + std::to_string(Most);
		for (int Side = 0; Side < 2; ++Side)
		{
			const std::vector<FHull> Hers = Pick(Force[Side], Side, Most);
			int Shown[Classes] = {}, Sunk[Classes] = {}, AllLost = 0, SunkShown = 0;
			for (const FHull& One : Hers) { ++Shown[One.Class]; Sunk[One.Class] += One.bLost ? 1 : 0; SunkShown += One.bLost ? 1 : 0; }
			for (size_t K = 0; K < Classes; ++K)
			{
				AllLost += Force[Side].Lost[K];
				Check(Shown[K] <= Force[Side].Has[K], "a ship that was not there", Name);
				Check(Sunk[K] <= Force[Side].Lost[K], "a ship sinks that was not lost", Name);
				Check(Shown[K] - Sunk[K] <= Force[Side].Has[K] - Force[Side].Lost[K], "a ship that was lost stays afloat", Name);
				if (K > 0) { Check(Sunk[K] == 0 || Sunk[K - 1] == Force[Side].Lost[K - 1], "a small ship is seen sinking and a larger one is not", Name); }
			}
			Check(!Hers.empty() && static_cast<int>(Hers.size()) <= Most, "nobody there, or too many", Name);
			Check(SunkShown == std::min(std::min(LostMost, Most), AllLost), "not as many seen sinking as could be", Name);
			Name += Side == 0 ? ": " : " against ";
			for (const FHull& One : Hers) { Name += std::string(1, "BVCD"[One.Class]) + (One.bLost ? "x" : ""); }
			Hulls.insert(Hulls.end(), Hers.begin(), Hers.end());
		}
		const bool bLie = F % 7 == 3;
		const FPlan Plan = PlanBattle(Hulls, Seed, bLie);
		Check(Plan.Ships.size() == Hulls.size(), "ships came or went", Name);
		LongestUntil = std::max(LongestUntil, Plan.Until);
		LatestTold = std::max(LatestTold, ToldAt(Plan));
		Widest = std::max(Widest, Plan.High - Plan.Low);
		MostSalvos = std::max(MostSalvos, static_cast<int>(Plan.Salvos.size()));
		MostHits = std::max(MostHits, static_cast<int>(Plan.Hits.size()));
		Salvos += static_cast<long>(Plan.Salvos.size());
		Hits += static_cast<long>(Plan.Hits.size());
		// ---- The blows, and whose they are. ----
		std::vector<int> By(Plan.Hits.size(), 0);
		for (const FSalvo& Salvo : Plan.Salvos)
		{
			const FShip& She = Plan.Ships[static_cast<size_t>(Salvo.Ship)];
			const std::string Where = Name + ", ship " + std::to_string(Salvo.Ship) + " at " + std::to_string(Salvo.At);
			Check(She.HasGuns() && She.Side != Plan.Ships[static_cast<size_t>(Salvo.Target)].Side, "a salvo from a carrier, or at a friend", Where);
			Check(Salvo.At < She.LostAt && Salvo.At >= Opens - 1e-9 && Salvo.At <= Ceases + 1.2, "a salvo from a ship that is lost, or too early or late", Where);
			Check(std::fabs(GunsAt(Plan, Salvo.Ship, Salvo.At) - BearingOf(Plan, Salvo.Ship, Salvo.Target, Salvo.At)) < 1.5, "guns fire while they are not on her", Where + ": " + std::to_string(GunsAt(Plan, Salvo.Ship, Salvo.At)) + " for " + std::to_string(BearingOf(Plan, Salvo.Ship, Salvo.Target, Salvo.At)));
			Check(std::fabs(BearingOf(Plan, Salvo.Ship, Salvo.Target, Salvo.At)) > BearsLeast - 1.0 && std::fabs(BearingOf(Plan, Salvo.Ship, Salvo.Target, Salvo.At)) < BearsMost + 1.0, "she fires at what lies ahead or astern of her", Where);
			Check(Salvo.Columns > 0 || Salvo.Hit >= 0, "a salvo of which nothing is seen", Where);
			if (Salvo.Hit >= 0)
			{
				const FHit& Hit = Plan.Hits[static_cast<size_t>(Salvo.Hit)];
				++By[static_cast<size_t>(Salvo.Hit)];
				Check(Hit.Ship == Salvo.Target && std::fabs(Hit.At - Salvo.Lands()) < 1e-6, "a blow that is not its salvo's", Where);
			}
			for (int C = 0; C < Salvo.Columns; ++C)
			{
				for (size_t K = 0; K < Plan.Ships.size(); ++K)
				{
					for (const double Later : { 0.0, 0.8 })
					{
						const FPose Pose = ShipAt(Plan, static_cast<int>(K), Salvo.Lands() + Later);
						if (Pose.bGone) { continue; }
						const double A = Pose.Turn / 57.29578, Dx = Salvo.X[static_cast<size_t>(C)] - Pose.X, Dy = Salvo.Y[static_cast<size_t>(C)] - Pose.Y;
						const double Along = std::fabs(std::cos(A) * Dx + std::sin(A) * Dy), Aside = std::fabs(-std::sin(A) * Dx + std::cos(A) * Dy);
						Check(Along > 0.5 * Plan.Ships[K].Long || Aside > 0.5 * Plan.Ships[K].Beam + 0.8 * Of(She.Class).Column, "a column of water on a deck", Where);
					}
				}
			}
		}
		for (size_t H = 0; H < Plan.Hits.size(); ++H) { Check(By[H] == (Plan.Hits[H].At < 0.0 ? 0 : 1), "a blow from nowhere, or from two", Name); }
		for (size_t K = 0; K < Plan.Ships.size(); ++K)
		{
			const FShip& She = Plan.Ships[K];
			const std::string Where = Name + ", ship " + std::to_string(K);
			int Mortal = 0, Any = 0;
			for (const FHit& Hit : Plan.Hits)
			{
				if (Hit.Ship != static_cast<int>(K)) { continue; }
				++Any;
				Mortal += Hit.bMortal ? 1 : 0;
				Check(!Hit.bMortal || std::fabs(Hit.At - She.LostAt) < 1e-6, "she sinks at another time than her blow", Where);
				Check(Hit.At <= She.LostAt + 1e-6, "she is struck as she goes down", Where);
			}
			Check(Mortal == (She.bLost ? 1 : 0), "she is lost without a blow, or struck down and not lost", Where + " " + std::to_string(Mortal));
			Early += She.LostAt < 0.0 ? 1 : 0;
			Unhit += Any == 0 ? 1 : 0;
			Lost += She.bLost ? 1 : 0;
			Check(She.bLost ? She.UnderAt > She.LostAt + 2.5 && She.UnderAt < Plan.HomeAt - Gathers + 1e-6 : She.LostAt > 1e8, "she goes down too fast, or is not down by the end", Where);
			if (She.bLost)
			{
				const FPose Last = ShipAt(Plan, static_cast<int>(K), She.UnderAt - 0.02);
				const double High = Of(She.Class).High * std::max(std::cos(Last.List / 57.29578), 0.3) + 0.5 * She.Long * std::sin(std::fabs(Last.Trim) / 57.29578);
				Check(Last.Under > 0.95 * High, "something of her stands out as she is taken away", Where + ": " + std::to_string(Last.Under) + " of " + std::to_string(High));
			}
			// ---- No gun goes round too fast, and nobody jumps. ----
			double Was = GunsAt(Plan, static_cast<int>(K), -0.6);
			FPose Before = ShipAt(Plan, static_cast<int>(K), -0.6);
			for (double Time = -0.6 + 0.05; Time < Plan.HomeAt; Time += 0.05)
			{
				const double Guns = GunsAt(Plan, static_cast<int>(K), Time);
				const FPose Pose = ShipAt(Plan, static_cast<int>(K), Time);
				if (She.HasGuns())
				{
					const double Swing = std::fabs(Guns - Was) / 0.05;
					FastestSwing = std::max(FastestSwing, Swing);
					Check(Swing < 125.0, "a gun goes round too fast", Where + " at " + std::to_string(Time) + ": " + std::to_string(Swing));
				}
				Check(std::hypot(Pose.X - Before.X, Pose.Y - Before.Y) < 0.05 * (Speed + 9.0), "she jumps", Where + " at " + std::to_string(Time));
				Check(std::fabs(Pose.List - Before.List) < 3.0 && std::fabs(Pose.Trim - Before.Trim) < 1.0 && Pose.Under >= Before.Under - 1e-9 && Pose.Under - Before.Under < 2.6, "she falls over too fast", Where + " at " + std::to_string(Time));
				Check(She.bLost || (Pose.List == 0.0 && Pose.Under == 0.0), "a ship that is not lost heels over", Where);
				Check(Pose.X - 0.5 * She.Long > Plan.Low && Pose.X + 0.5 * She.Long < Plan.High && std::fabs(Pose.Y) + 0.5 * She.Beam < 0.5 * Plan.Wide(), "she leaves the water that was looked at", Where + " at " + std::to_string(Time) + ": " + std::to_string(Pose.X) + ", " + std::to_string(Pose.Y));
				Was = Guns;
				Before = Pose;
			}
		}
		// ---- No two ships touch. ----
		for (double Time = 0.0; Time < Plan.Until; Time += 0.25)
		{
			for (size_t A = 0; A < Plan.Ships.size(); ++A)
			{
				const FPose Pa = ShipAt(Plan, static_cast<int>(A), Time);
				if (Pa.bGone) { continue; }
				for (size_t B = A + 1; B < Plan.Ships.size(); ++B)
				{
					const FPose Pb = ShipAt(Plan, static_cast<int>(B), Time);
					if (Pb.bGone) { continue; }
					const double Between = std::fabs(Pa.X - Pb.X) - 0.5 * (Plan.Ships[A].Long + Plan.Ships[B].Long);
					if (Plan.Ships[A].Side == Plan.Ships[B].Side) { Closest = std::min(Closest, Between); }
					Check(!Touch(Corners(Plan.Ships[A], Pa, 2.0), Corners(Plan.Ships[B], Pb, 2.0)), "two ships touch", Name + " at " + std::to_string(Time) + ": " + std::to_string(A) + " and " + std::to_string(B));
				}
			}
		}
		Check(ToldAt(Plan) < 7.0 && Plan.Until < 17.5, "it takes too long", Name + ": " + std::to_string(ToldAt(Plan)) + ", " + std::to_string(Plan.Until));
	}
	std::printf("%d battles: %.1f salvos and %.1f blows each (at most %d and %d), %ld ships lost (%ld before it is seen), %ld never struck; told after %.1f s at the latest, over after %.1f; the longest line %.0f m, the nearest two of a line %.0f m; guns go round at %.0f degrees a second at most\n",
		Battles, static_cast<double>(Salvos) / Battles, static_cast<double>(Hits) / Battles, MostSalvos, MostHits, Lost, Early, Unhit, LatestTold, LongestUntil, Widest, Closest, FastestSwing);
	std::printf("%ld checks, %ld faults\n", Checks, Faults);
	return Faults == 0 ? 0 : 1;
}
