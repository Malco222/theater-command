// A landing by itself (Campaign/MapLanding.h, and the boats of Campaign/MapFight.h): every moment of so many of them, won, lost
// and yielded, on beaches wide and narrow, straight and winding. The boats lie beside each other and touch where the water
// ends; everybody is aboard until his ramp is down, nobody jumps, what is hit stays; those who win are in their places as the
// result is told, and those who are thrown back are aboard again before their boat is out of sight.
// Usage: land_plan_test [landings=400] [seed=1]
#include "Campaign/MapLanding.h"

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
	const int Landings = Words > 1 ? std::atoi(Word[1]) : 400;
	const uint32_t Seed = static_cast<uint32_t>(Words > 2 ? std::atoi(Word[2]) : 1);
	static const std::vector<std::vector<ECorps>> Kinds = { { ECorps::Armour, ECorps::Motor, ECorps::Foot }, { ECorps::Foot, ECorps::Foot }, { ECorps::Heavy, ECorps::Armour, ECorps::Armour, ECorps::Foot }, { ECorps::Mountain, ECorps::Foot },
		{ ECorps::Horse, ECorps::Foot }, { ECorps::Motor }, { ECorps::Foot }, { ECorps::Sappers, ECorps::Guns, ECorps::Foot } };
	int NoBeach = 0, Seen = 0, Won = 0, SumBoats = 0, SumBig = 0, SumHit = 0, SumFigures = 0;
	double Fastest = 0.0;
	for (int B = 0; B < Landings; ++B)
	{
		const uint32_t Own = Seed * 7001u + static_cast<uint32_t>(B) * 13u;
		auto Dice = [Own](uint32_t K) { return Throw(Own, K); };
		// ---- A coast that winds as it will, with a cliff or a bay to one side now and then. ----
		const double Winds = 2.6 * Dice(1), Long = 14.0 + 30.0 * Dice(2), Skew = 0.35 * (Dice(3) - 0.5), Wall = 5.3 + 18.0 * Dice(4), Left = 5.3 + 18.0 * Dice(17), Shift = 6.0 * Dice(5) - 3.0;
		auto IsLand = [&](double X, double Y) { return X > Shift + Winds * std::sin(6.2832 * Y / Long) + Skew * Y && Y < Wall && Y > -Left; };
		FLandingAsk Ask;
		if (!FeelBeach(IsLand, 1, Ask.Beach)) { ++NoBeach; continue; }
		FBeach Rough;
		if (FeelBeach(IsLand, 3, Rough)) { Check(std::fabs(Rough.Mean() - Ask.Beach.Mean()) < 1.6, "the first look at a beach is far from the second", Rough.Mean() - Ask.Beach.Mean()); }
		Check(Ask.Beach.Wide() >= BeachLeast - LaneStep, "a beach too narrow is taken", Ask.Beach.Wide());
		for (size_t K = 0; K < Ask.Beach.Ends.size(); ++K)
		{
			const double Y = Ask.Beach.First + LaneStep * static_cast<double>(K), X = Ask.Beach.Ends[K];
			Check(IsLand(X + 0.1, Y) && !IsLand(X - 0.6, Y), "the water does not end where it is said to", X);
		}
		++Seen;
		Ask.Water = 16.0 + 40.0 * Dice(6);
		for (double& End : Ask.Beach.Ends) { End += Ask.Water; }
		Ask.Gap = Ask.Beach.Mean() + StandLeast + (StandMost - StandLeast) * Dice(7);
		const auto Ours = TheaterMapArmies::Muster(Kinds[static_cast<size_t>(Dice(8) * Kinds.size()) % Kinds.size()], Own);
		const auto Theirs = TheaterMapArmies::Muster(Kinds[static_cast<size_t>(Dice(9) * Kinds.size()) % Kinds.size()], Own + 3u);
		Ask.Things = Ours.Things;
		Ask.Reach = Ours.Reach;
		const bool bAlone = Dice(10) < 0.12;
		if (!bAlone) { Ask.Theirs = Theirs.Things; Ask.TheirReach = Theirs.Reach; Ask.Against = Theirs.Reach; }
		Ask.bWon = bAlone || Dice(11) < 0.6;
		Ask.bYielded = Ask.bWon && Dice(12) < 0.15;
		Ask.Loss = 0.3 * Dice(13);
		Ask.TheirLoss = 0.4 * Dice(14);
		Ask.TheirGuns = static_cast<int>(3.0 * Dice(15));
		Ask.Toward = 360.0 * Dice(16) - 180.0;
		Ask.Seed = Own;
		const FPlan P = PlanLanding(Ask);
		const int All = static_cast<int>(P.Figures.size());
		Won += P.bWon ? 1 : 0;
		SumFigures += All;
		Check(All <= MostFigures, "too many figures", All);
		Check(static_cast<int>(P.Shells.size()) <= MostShells, "too many shells", static_cast<double>(P.Shells.size()));
		Check(P.Columns.size() == 1 && P.Columns[0].To > P.Columns[0].From, "a landing that does not go forward");
		Check(P.HandsAt > LandLead + 3.0 && P.HandsAt <= LandLead + Hands + 1e-9, "the result is told at another time", P.HandsAt);
		// ---- The boats.
		Check(P.Boats.size() >= 3, "fewer than three boats", static_cast<double>(P.Boats.size()));
		int Sunk = 0;
		for (int K = 0; K < static_cast<int>(P.Boats.size()); ++K)
		{
			const FBoat& Boat = P.Boats[static_cast<size_t>(K)];
			++SumBoats;
			SumBig += Boat.bBig ? 1 : 0;
			Sunk += Boat.HitAt >= 0.0 ? 1 : 0;
			Check(std::fabs(Boat.Y - Ask.Beach.Middle()) + 0.5 * Boat.Beam() <= 0.5 * Ask.Beach.Wide() + 0.1, "a boat beside the beach", Boat.Y);
			if (K > 0) { const FBoat& Next = P.Boats[static_cast<size_t>(K - 1)]; Check(Boat.Y - Next.Y >= 0.5 * (Boat.Beam() + Next.Beam()) + 1.0, "two boats lie on each other", Boat.Y - Next.Y); }
			for (double Side = -0.5; Side <= 0.51; Side += 0.25)
			{
				// (its bow in the water, all of it)
				Check(!IsLand(Boat.Ground - Ask.Water - 0.6, Boat.Y + Side * Boat.Beam()), "a boat runs up on the sand", Boat.Ground);
			}
			FBoatPose Last = BoatAt(P, K, 0.0);
			for (double T = 1.0 / 30.0; T < 16.0; T += 1.0 / 30.0)
			{
				const FBoatPose Now = BoatAt(P, K, T);
				Check(std::isfinite(Now.X) && Now.Drop >= 0.0 && Now.Drop <= 1.0, "a boat that is nowhere");
				// (it is there from the moment the mist has gathered until that which takes it in has, and comes and goes at its full size)
				Check(Now.bShown == (T >= VeilGathers && T < (Boat.HitAt >= 0.0 ? Boat.HitAt + BoatSinks : Boat.Leaves + BoatGoes)), "a boat is seen before the mist has gathered, or after", T);
				Check(!Now.bShown || std::fabs(Now.X - Last.X) * 30.0 < 25.0, "a boat jumps", (Now.X - Last.X) * 30.0);
				Check(Now.X <= Boat.Ground + 1e-6 && Now.X - Boat.Long() > -2.0 - Boat.Far + std::min(Boat.Far, 0.0), "a boat goes where there is no water", Now.X);
				Check(Now.Drop < 0.02 || std::fabs(Now.X - Boat.Ground) < 0.6, "a ramp goes down at sea", Boat.Ground - Now.X);
				Last = Now;
			}
		}
		Check(Sunk == 0 || (!P.bWon && Sunk == 1), "boats are sunk where they are not to be", Sunk);
		// ---- Those they bring, and those who hold the beach.
		int Hit = 0;
		for (int K = 0; K < All; ++K)
		{
			const FFigure& F = P.Figures[static_cast<size_t>(K)];
			Check((F.Boat >= 0) == (K < P.Attackers), "one who lands without a boat, or a defender in one");
			Hit += F.HitAt >= 0.0 ? 1 : 0;
			Check(F.HitAt < 0.0 || !P.bYielded, "somebody is hit where nobody fought");
			FPose Last = Pose(P, K, 0.0);
			for (double T = 1.0 / 30.0; T < 45.0; T += T < 15.0 ? 1.0 / 30.0 : 0.5)
			{
				const FPose Now = Pose(P, K, T);
				Check(std::isfinite(Now.X) && std::isfinite(Now.Y) && std::isfinite(Now.Turn) && std::isfinite(Now.Deck), "a place that is none");
				if (T < 15.0 && Now.bShown)
				{
					const double Speed = std::hypot(Now.X - Last.X, Now.Y - Last.Y) * 30.0;
					Fastest = std::max(Fastest, Speed);
					Check(Speed < 28.0, "somebody jumps", Speed);
				}
				if (F.Boat >= 0)
				{
					const FBoat& Boat = P.Boats[static_cast<size_t>(F.Boat)];
					const FBoatPose There = BoatAt(P, F.Boat, T);
					const double Behind = There.X - Now.X;
					Check(!Now.bAboard || (Behind > 0.0 && Behind < Boat.Long() && std::fabs(Now.Y - Boat.Y) < 0.5 * Boat.Beam()), "one who is aboard is beside his boat", Behind);
					Check(Now.bAboard || T > Boat.Late - 0.1, "one goes over the side before the ramp is down", T);
					Check(!Now.bAboard || !Now.bShown || There.bShown, "one is carried by a boat that is gone");
				}
				else if (!Now.bHit && T < P.Lead + (P.bYielded ? -1.6 : Decides - 1.1)) { Check(std::hypot(Now.X - F.X, Now.Y - F.Y) < 0.01, "a defender leaves before it is lost"); }
				if (Now.bHit && !Now.bAboard && T > F.HitAt + 2.5) { Check(std::hypot(Now.X - Last.X, Now.Y - Last.Y) < 0.05, "what is hit moves on"); }
				Last = Now;
			}
			if (F.Boat >= 0 && F.HitAt < 0.0)
			{
				const FPose In = Pose(P, K, P.bWon ? P.HandsAt : P.Boats[static_cast<size_t>(F.Boat)].Leaves + 1.0);
				if (P.bWon) { Check(std::hypot(In.X - P.Columns[0].To - F.X, In.Y - F.Y) < 1.5, "one who has landed is not in his place", std::hypot(In.X - P.Columns[0].To - F.X, In.Y - F.Y)); }
				else { Check(In.bAboard, "one who was thrown back is left on the beach"); }
			}
		}
		SumHit += Hit;
		double Before = 0.0;
		for (const FShot& S : P.Shots)
		{
			const FFigure& By = P.Figures[static_cast<size_t>(S.By)];
			Check(S.At >= Before && HasGun(By.What) && (By.HitAt < 0.0 || S.At < By.HitAt), "a shot by one who cannot fire");
			Check(By.Boat < 0 || S.At > By.Off + 0.5, "a tank fires in its boat", S.At - By.Off);
			Check(S.On < All && (S.On < 0 || (S.On < P.Attackers) != (S.By < P.Attackers)), "a shot at one of their own");
			Before = S.At;
		}
	}
	std::printf("%d landings on beaches, %d coasts without one: %.1f boats (%.1f of them with a tank), %.1f men and tanks, %.1f of them hit; %d of them won; the fastest %.1f m a second\n", Seen, NoBeach, double(SumBoats) / Seen, double(SumBig) / Seen,
		double(SumFigures) / Seen, double(SumHit) / Seen, Won, Fastest);
	std::printf("%lld checks, %lld faults\n", Checks, Faults);
	return Faults || Seen < Landings / 4 ? 1 : 0;
}
