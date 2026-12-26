// An attack on the campaign map by itself (Campaign/MapFight.h): every moment of so many battles, won, lost and yielded, by
// armies of every kind. Everybody has a place; nobody jumps; those who are attacked stand until they have lost; what is hit
// stays where it was hit; a shot is fired by one who lives; and those who go back are where they set out from.
// Usage: plan_test [battles=400] [seed=1]
#include "Campaign/MapFight.h"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

using namespace TheaterMapFight;
using TheaterMapArmies::ECorps;

static long long Checks = 0, Faults = 0;
static std::map<std::string, int> Said;
static void Check(bool bHolds, const char* Fault, double Value = 0.0)
{
	++Checks;
	if (!bHolds)
	{
		++Faults;
		if (Said[Fault]++ < 4) { std::printf("  FAULT: %s (%.2f)\n", Fault, Value); }
	}
}

int main(int Words, char** Word)
{
	const int Battles = Words > 1 ? std::atoi(Word[1]) : 400;
	const uint32_t Seed = static_cast<uint32_t>(Words > 2 ? std::atoi(Word[2]) : 1);
	static const std::vector<std::vector<ECorps>> Kinds = { { ECorps::Armour, ECorps::Motor, ECorps::Foot }, { ECorps::Foot, ECorps::Foot }, { ECorps::Heavy, ECorps::Armour, ECorps::Armour, ECorps::Foot }, { ECorps::Mountain, ECorps::Foot },
		{ ECorps::Horse, ECorps::Foot }, { ECorps::Motor }, { ECorps::Foot }, { ECorps::Fort }, { ECorps::Sappers, ECorps::Guns, ECorps::Foot } };
	double Fastest = 0.0, SumFigures = 0.0, SumShells = 0.0, SumShots = 0.0, SumHit = 0.0, SumRounds = 0.0, Nearest = 1e9, SumTanksHit = 0.0;
	int Seen = 0, WithTanksHit = 0;
	for (int B = 0; B < Battles; ++B)
	{
		const uint32_t Own = Seed * 7001u + static_cast<uint32_t>(B) * 13u;
		FAsk Ask;
		Ask.Seed = Own;
		Ask.bWon = Throw(Own, 1u) < 0.6;
		Ask.bYielded = Ask.bWon && Throw(Own, 2u) < 0.12;
		Ask.Loss = 0.3 * Throw(Own, 3u);
		Ask.TheirLoss = 0.4 * Throw(Own, 4u);
		Ask.Toward = 360.0 * Throw(Own, 5u) - 180.0;
		Ask.Guns = static_cast<int>(3.0 * Throw(Own, 6u));
		Ask.TheirGuns = static_cast<int>(3.0 * Throw(Own, 7u));
		const auto Theirs = TheaterMapArmies::Muster(Kinds[static_cast<size_t>(Throw(Own, 8u) * Kinds.size()) % Kinds.size()], Own);
		Ask.Theirs = Theirs.Things;
		Ask.TheirReach = Theirs.Reach;
		const int Columns = B % 9 == 8 ? 0 : 1 + static_cast<int>(3.0 * Throw(Own, 9u)) % 3;
		for (int C = 0; C < Columns; ++C)
		{
			const auto Ours = TheaterMapArmies::Muster(Kinds[static_cast<size_t>(Throw(Own, 10u + static_cast<uint32_t>(C)) * Kinds.size()) % Kinds.size()], Own + 3u);
			FAsk::FColumnAsk Army;
			Army.Things = Ours.Things;
			Army.Reach = Ours.Reach;
			Army.Gap = 22.0 + 110.0 * Throw(Own, 20u + static_cast<uint32_t>(C));
			Army.Against = Theirs.Reach;
			Army.bWhole = Throw(Own, 30u + static_cast<uint32_t>(C)) < 0.7;
			Army.bReturns = Throw(Own, 40u + static_cast<uint32_t>(C)) < 0.2;
			Ask.Columns.push_back(Army);
		}
		const FPlan P = Plan(Ask);
		const int All = static_cast<int>(P.Figures.size());
		Check(All <= MostFigures, "too many figures", All);
		Check(static_cast<int>(P.Shells.size()) <= MostShells, "too many shells", P.Shells.size());
		Check(P.Columns.size() == Ask.Columns.size(), "a column is missing");
		SumShells += P.Shells.size();
		SumShots += P.Shots.size();
		if (!P.HasTroops()) { Check(!P.Shells.empty(), "a barrage without shells"); continue; }
		++Seen;
		SumFigures += All;
		int HitOurs = 0, HitTheirs = 0, Tanks = 0;
		for (int K = 0; K < All; ++K)
		{
			const FFigure& F = P.Figures[static_cast<size_t>(K)];
			Check((F.Column >= 0) == (K < P.Attackers), "the attackers do not come first");
			if (F.HitAt >= 0.0)
			{
				Check(!P.bYielded, "somebody is hit where nobody fought");
				Check(F.HitAt > 0.5 && F.HitAt < Decides + 1.0, "hit outside of the battle", F.HitAt);
				(K < P.Attackers ? HitOurs : HitTheirs) += 1;
				Tanks += IsVehicle(F.What) ? 1 : 0;
			}
			const FFigure& Same = F;
			FPose Last = Pose(P, K, 0.0);
			if (F.Column >= 0)
			{
				Check(std::hypot(Last.X - P.Columns[static_cast<size_t>(F.Column)].From - Same.X, Last.Y - Same.Y) < 1.2, "an attacker does not set out from where he stands", std::hypot(Last.X - P.Columns[static_cast<size_t>(F.Column)].From - Same.X, Last.Y - Same.Y));
			}
			else
			{
				Check(std::hypot(Last.X - F.X, Last.Y - F.Y) < 0.01, "a defender does not begin where he stands");
			}
			for (double T = 1.0 / 30.0; T < 40.0; T += T < 10.0 ? 1.0 / 30.0 : 0.5)
			{
				const FPose Now = Pose(P, K, T);
				Check(std::isfinite(Now.X) && std::isfinite(Now.Y) && std::isfinite(Now.Turn) && Now.Fallen >= 0.0 && Now.Fallen <= 1.0, "a place that is none");
				if (T < 10.0)
				{
					const double Speed = std::hypot(Now.X - Last.X, Now.Y - Last.Y) * 30.0;
					if (Now.bShown) { Fastest = std::max(Fastest, Speed); Check(Speed < 95.0, "somebody jumps", Speed); }
				}
				if (Now.bHit && T > F.HitAt + 2.5) { Check(std::hypot(Now.X - Last.X, Now.Y - Last.Y) < 0.05, "what is hit moves on"); }
				if (F.Column < 0 && !Now.bHit && T < (P.bYielded ? 0.6 : Decides - 1.1)) { Check(std::hypot(Now.X - F.X, Now.Y - F.Y) < 0.01, "a defender leaves before it is lost"); }
				Check(!Now.bShown || T <= (Now.bHit ? F.HitAt + WreckLasts : Home) + 0.01, "somebody is still there after it");
				Last = Now;
			}
			if (F.Column >= 0 && !P.Columns[static_cast<size_t>(F.Column)].bOnward && F.HitAt < 0.0)
			{
				const FPose Back = Pose(P, K, Home - 0.02);
				Check(std::hypot(Back.X - P.Columns[static_cast<size_t>(F.Column)].From - F.X, Back.Y - F.Y) < 1.2, "one who goes back is not back", std::hypot(Back.X - P.Columns[static_cast<size_t>(F.Column)].From - F.X, Back.Y - F.Y));
			}
			if (F.Column >= 0 && P.Columns[static_cast<size_t>(F.Column)].bOnward && F.HitAt < 0.0)
			{
				const FPose In = Pose(P, K, Hands);
				const FColumn& C = P.Columns[static_cast<size_t>(F.Column)];
				Check(std::hypot(In.X - C.To - F.X, In.Y - F.Y) < 9.0, "one who marches on is far from his place in the column", std::hypot(In.X - C.To - F.X, In.Y - F.Y));
			}
		}
		Check(P.bYielded || HitOurs < P.Attackers || P.Attackers == 1, "nobody comes through");
		SumHit += HitOurs + HitTheirs;
		SumTanksHit += Tanks;
		WithTanksHit += Tanks > 0 ? 1 : 0;
		for (size_t C = 0; C < P.Columns.size(); ++C)
		{
			Check(P.Columns[C].To >= P.Columns[C].From, "a column goes backwards");
			Nearest = std::min(Nearest, Ask.Columns[C].Gap - P.Columns[C].To - Ask.Columns[C].Reach - Ask.Columns[C].Against);
		}
		double Before = 0.0;
		for (const FShot& S : P.Shots)
		{
			const FFigure& By = P.Figures[static_cast<size_t>(S.By)];
			Check(S.At >= Before, "the shots are out of their order");
			Before = S.At;
			Check(HasGun(By.What), "a shot from one who has no gun");
			Check(By.HitAt < 0.0 || S.At < By.HitAt, "a wreck fires");
			Check(S.On < All && (S.On < 0 || (S.On < P.Attackers) != (S.By < P.Attackers)), "a shot at one of their own");
		}
		int Rounds = 0;
		for (long long K = 0; K < 200; ++K)
		{
			FRound Round;
			if (RoundAt(P, K, Round))
			{
				++Rounds;
				Check(Round.By >= 0 && Round.By < All && Round.On >= 0 && Round.On < All && (Round.By < P.Attackers) != (Round.On < P.Attackers), "a round fired at nobody");
				Check(P.Figures[static_cast<size_t>(Round.By)].HitAt < 0.0 || P.Figures[static_cast<size_t>(Round.By)].HitAt > Round.Fired, "one who is down fires");
			}
		}
		SumRounds += Rounds;
	}
	std::printf("%d battles, %d of them seen: %.1f figures, %.1f of them hit (%.1f tanks and lorries; in %.0f%% of battles at least one), %.1f shells, %.1f shots, %.1f tracer rounds each\n", Battles, Seen, SumFigures / Seen, SumHit / Seen, SumTanksHit / Seen,
		100.0 * WithTanksHit / Seen, SumShells / Battles, SumShots / Seen, SumRounds / Seen);
	std::printf("the fastest %.1f m a second; the foremost come within %.1f m of each other\n", Fastest, Nearest);
	std::printf("%lld checks, %lld faults\n", Checks, Faults);
	return Faults ? 1 : 0;
}
