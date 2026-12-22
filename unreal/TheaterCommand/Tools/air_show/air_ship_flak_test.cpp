// "Ships throw up a wall of anti-aircraft fire" (the Battle rules card's flyShipFlak; Brian, 15 December 2026: "when
// the torpedo or dive bombers are going after a ship have tons of anti aircraft gun flak like real like"): the ships'
// gunnery itself (Battle/ShipGuns, Gunnery::bWall), no recording and no engine. Three fleets under the same attack (a
// 1944 American carrier group, a 1942 Japanese one, and a lone 1941 American destroyer), dive bombers coming down on
// the carrier and torpedo planes low over the sea at her, played a minute at 60 frames a second with the wall off and
// on, the same dice. It holds:
//
//   - the bounds the wall promises, counted from what the guns hand the scene: heavy rounds shown in any second of the
//     guns' clock (WallRoundsMost x (1 + WallBankS)), bursts hanging at once (WallBurstsMost, a burst hanging WallHangS),
//     light streams at once (WallStreamsMost), splashes of the splash wall standing (WallSplashMost over WallSplashS),
//     spent rounds landing in any second (WallPockMost x (1 + WallBankS)) and none past WallPockEyeM from the eye;
//   - the wall raises the heavy fire shown to twice the old trickle (RoundsMost, 4 a second) while the runs are on, or
//     where the batteries fire little more than that (1942's Japanese fleet), to three quarters of what they fire;
//   - every ship whose batteries fire shows her share (thinned evenly, never cut off), the carrier under attack first;
//   - the fire shown comes from the batteries: the 1944 group fires far more than the 1942 Japanese one, and both far
//     more than a lone destroyer, which shows nearly all she fires;
//   - with the wall off, a plane's run (Plane::RunAt) is read by nothing: the shots are the same to the byte as with no
//     run marked, so every scene and test with the row off is as it was;
//   - no burst under or skimming the sea (a shell laid on a diving plane goes into the water as a splash);
//   - Hurt lays the nearest ship's light guns on a plane the battle hits, inside their reach, and not past it;
//   - barrage fire (22 December: on Brian's Mac the bursts were few and left astern): with the wall up the bursts, taken
//     by the aircraft nearest each as it goes off, fall ahead of her on the whole and a good share well ahead, where the
//     old aim (WallLeadLo 0.65, WallLeadHi 0.95, WallAheadShare 0) left them astern; and of two planes on their
//     runs as near a ship, her batteries are laid on the one the eye is beside (WallEyePickLeast).
//
// Usage: air_ship_flak_test   (exit 0 when every check passes)
#include "Battle/ShipGuns.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace
{
	using ShipGuns::Gunnery;
	using ShipGuns::Hull;
	using ShipGuns::Plane;
	using ShipGuns::Shot;
	using ShipGuns::ShotKind;
	using ShipGuns::Vec;

	int Failed = 0, Passed = 0;

	void Check(bool bOk, const char* What, const std::string& Detail)
	{
		std::printf("  %s %-70s %s\n", bOk ? "ok  " : "FAIL", What, Detail.c_str());
		(bOk ? Passed : Failed)++;
	}

	std::string Fmt(const char* F, double A = 0.0, double B = 0.0, double C = 0.0, double D = 0.0, double E = 0.0)
	{
		char Buf[512];
		std::snprintf(Buf, sizeof(Buf), F, A, B, C, D, E);
		return Buf;
	}

	struct Fleet
	{
		const char* Name = "";
		std::vector<Hull> Ships;
		int Year = 1944, Month = 10;
		int Carrier = 0;   // the ship the runs are at (her id)
		int Attackers = 0; // the attackers' side
	};

	Hull Ship(int Id, const char* Nation, const char* Class, double X, double Y, int Side, const char* Name = "")
	{
		Hull H;
		H.Id = Id;
		H.At = Vec(X, Y, 0.0);
		H.Face = 0.0;
		H.Vel = Vec(0.0, 8.0, 0.0);
		H.Nation = Nation;
		H.Class = Class;
		H.Name = Name;
		H.Side = Side;
		H.Long = std::string(Class) == "dd" ? 110.0 : 250.0;
		H.Beam = std::string(Class) == "dd" ? 11.0 : 30.0;
		return H;
	}

	Fleet Us1944()
	{
		Fleet F;
		F.Name = "a 1944 American carrier group";
		F.Year = 1944;
		F.Month = 10;
		F.Carrier = 1;
		F.Attackers = 0;
		F.Ships = { Ship(1, "USA", "cv", 0.0, 0.0, 1), Ship(2, "USA", "cv", 2200.0, 300.0, 1), Ship(3, "USA", "bb", 1100.0, 1500.0, 1),
			Ship(4, "USA", "ca", -1300.0, 900.0, 1), Ship(5, "USA", "dd", 0.0, -2000.0, 1), Ship(6, "USA", "dd", 2400.0, -1800.0, 1),
			Ship(7, "USA", "dd", -2300.0, -900.0, 1), Ship(8, "USA", "dd", 4200.0, 2600.0, 1) };
		return F;
	}

	Fleet Jp1942()
	{
		Fleet F;
		F.Name = "a 1942 Japanese carrier group";
		F.Year = 1942;
		F.Month = 6;
		F.Carrier = 1;
		F.Attackers = 1;
		F.Ships = { Ship(1, "JAP", "cv", 0.0, 0.0, 0, "Kaga"), Ship(2, "JAP", "cv", 2600.0, 600.0, 0, "Akagi"), Ship(3, "JAP", "bb", 1200.0, 2000.0, 0),
			Ship(4, "JAP", "ca", -1500.0, 1200.0, 0), Ship(5, "JAP", "dd", 0.0, -2200.0, 0), Ship(6, "JAP", "dd", 2600.0, -2000.0, 0),
			Ship(7, "JAP", "dd", -2500.0, -1000.0, 0), Ship(8, "JAP", "dd", 4300.0, 2800.0, 0) };
		return F;
	}

	Fleet LoneDd()
	{
		Fleet F;
		F.Name = "a lone 1941 American destroyer";
		F.Year = 1941;
		F.Month = 12;
		F.Carrier = 1;
		F.Attackers = 0;
		F.Ships = { Ship(1, "USA", "dd", 0.0, 0.0, 1) };
		return F;
	}

	/** The attack: eight dive bombers coming down on her from 3,500 m, one every 4 s from the start, in a 70 degree dive
	 * from 2,500 m (released at 500 m and pulling out away), and six torpedo planes at 40 m from 6 km out, two every 8 s
	 * from 10 s, at 75 m a second, dropping at 900 m and passing over her. What is in the air at T. */
	std::vector<Plane> Attack(const Fleet& F, double T, bool bMark)
	{
		std::vector<Plane> Out;
		const Vec Her = F.Ships[0].At + F.Ships[0].Vel * T;
		const double Pi = 3.14159265358979323846;
		for (int I = 0; I < 8; ++I)
		{
			const double S = T - 4.0 * I;
			if (S < 0.0) continue;
			const double Bearing = 0.6 + 0.35 * I;
			const Vec Dir(std::sin(Bearing), std::cos(Bearing), 0.0);
			// (level at 3,500 m at 90 m/s for 25 s, then the dive along 70 degrees at 120 m/s to 500 m, then away low)
			const double Level = 25.0, DiveS = (3500.0 - 500.0) / (120.0 * std::sin(70.0 * Pi / 180.0));
			Plane P;
			P.Key = 100 + I;
			P.Side = F.Attackers;
			P.Span = 14.0;
			P.Long = 10.0;
			const double Over = (3500.0 - 500.0) / std::tan(70.0 * Pi / 180.0); // ground run of the dive
			if (S < Level)
			{
				P.P = Her + Dir * (Over + 90.0 * (Level - S)) + Vec(0.0, 0.0, 3500.0);
				P.V = Dir * -90.0;
			}
			else if (S < Level + DiveS)
			{
				const double D = S - Level;
				const double Went = 120.0 * D;
				P.P = Her + Dir * (Over - Went * std::cos(70.0 * Pi / 180.0)) + Vec(0.0, 0.0, 3500.0 - Went * std::sin(70.0 * Pi / 180.0));
				P.V = Dir * (-120.0 * std::cos(70.0 * Pi / 180.0)) + Vec(0.0, 0.0, -120.0 * std::sin(70.0 * Pi / 180.0));
				P.Gam = -70.0 * Pi / 180.0;
			}
			else if (S < Level + DiveS + 20.0)
			{
				const double D = S - Level - DiveS;
				P.P = Her + Dir * (-110.0 * D) + Vec(0.0, 0.0, 500.0 - std::min(400.0, 30.0 * D));
				P.V = Dir * -110.0;
			}
			else continue;
			P.Hdg = std::atan2(P.V.X, P.V.Y);
			P.RunAt = bMark && S >= Level - 8.0 && S < Level + DiveS + 3.0 ? F.Carrier : -1;
			Out.push_back(P);
		}
		for (int I = 0; I < 6; ++I)
		{
			const double S = T - 10.0 - 8.0 * (I / 2);
			if (S < 0.0) continue;
			const double Bearing = -1.2 + 0.45 * I;
			const Vec Dir(std::sin(Bearing), std::cos(Bearing), 0.0);
			const double Left = 6000.0 - 75.0 * S;
			if (Left < -1500.0) continue;
			Plane P;
			P.Key = 200 + I;
			P.Side = F.Attackers;
			P.Span = 16.0;
			P.Long = 10.0;
			P.P = Her + Dir * Left + Vec(0.0, 0.0, Left > 0.0 ? 40.0 : 40.0 + 0.1 * -Left);
			P.V = Dir * -75.0;
			P.Hdg = std::atan2(P.V.X, P.V.Y);
			P.RunAt = bMark && Left > 600.0 && Left < 5000.0 ? F.Carrier : -1;
			Out.push_back(P);
		}
		return Out;
	}

	struct Run
	{
		long Rounds = 0, RoundsRunning = 0, Bursts = 0, WallSplashes = 0, Pocks = 0, Streams = 0;
		int MostRoundsSecond = 0, MostBurstsAlive = 0, MostStreams = 0, MostWallSplashes = 0, MostPocksSecond = 0;
		double FarthestPock = 0.0, LowestBurst = 1e9;
		// (the bursts by the aircraft nearest each as it goes off: ahead of her along her way, more than 150 m ahead or
		// astern, the sum of the distances along)
		long Ahead = 0, WellAhead = 0, WellAstern = 0;
		double AlongSum = 0.0;
		ShipGuns::Tally T;
		uint64_t Hash = 1469598103934665603ull;
		double RunSeconds = 0.0;
	};

	void Fold(uint64_t& H, double V)
	{
		const long long Q = std::llround(V * 1000.0);
		H = (H ^ static_cast<uint64_t>(Q)) * 1099511628211ull;
	}

	Run Play(const Fleet& F, bool bWall, bool bMark, const Vec& Eye, const std::function<void(Gunnery&)>& Tune = {})
	{
		Gunnery G(239);
		G.Year = F.Year;
		G.Month = F.Month;
		G.bWall = bWall;
		G.Eye = Eye;
		if (Tune) Tune(G);
		Run R;
		std::deque<double> RoundAt, BurstAt, WallSplashAt, PockAt;
		const double Dt = 1.0 / 60.0;
		std::vector<Shot> Out;
		for (int K = 0; K <= 60 * 60; ++K)
		{
			const double T = K * Dt;
			std::vector<Hull> Ships = F.Ships;
			for (Hull& H : Ships) H.At = H.At + H.Vel * T;
			const std::vector<Plane> Planes = Attack(F, T, bMark);
			bool bRunning = false;
			for (const Plane& P : Attack(F, T, true)) bRunning = bRunning || P.RunAt >= 0;
			if (bRunning) R.RunSeconds += Dt;
			Out.clear();
			G.Fire(T, Dt, Ships, Planes, Out);
			int StreamsNow = 0;
			for (const Shot& S : Out)
			{
				Fold(R.Hash, static_cast<double>(static_cast<int>(S.Kind)));
				Fold(R.Hash, S.Key);
				Fold(R.Hash, S.At.X);
				Fold(R.Hash, S.At.Y);
				Fold(R.Hash, S.At.Z);
				Fold(R.Hash, S.Aim.X);
				Fold(R.Hash, S.Aim.Y);
				Fold(R.Hash, S.Aim.Z);
				for (char C : S.What) Fold(R.Hash, C);
				switch (S.Kind)
				{
				case ShotKind::Stream:
					++StreamsNow;
					++R.Streams;
					break;
				case ShotKind::Round:
					++R.Rounds;
					if (bRunning) ++R.RoundsRunning;
					RoundAt.push_back(T);
					break;
				case ShotKind::Burst:
					++R.Bursts;
					R.LowestBurst = std::min(R.LowestBurst, S.At.Z);
					BurstAt.push_back(T);
					{
						const Plane* Nearest = nullptr;
						double Least = 1e18;
						for (const Plane& P : Planes)
						{
							const double D = (S.At - P.P).Length();
							if (D < Least) { Least = D; Nearest = &P; }
						}
						if (Nearest && Nearest->V.Length() > 1.0)
						{
							const double Along = (S.At - Nearest->P).Dot(Nearest->V) / Nearest->V.Length();
							R.AlongSum += Along;
							if (Along > 0.0) ++R.Ahead;
							if (Along > 150.0) ++R.WellAhead;
							if (Along < -150.0) ++R.WellAstern;
						}
					}
					break;
				case ShotKind::Splash:
					if (S.What == "wall")
					{
						++R.WallSplashes;
						WallSplashAt.push_back(T);
					}
					else if (S.What == "pock")
					{
						++R.Pocks;
						PockAt.push_back(T);
						R.FarthestPock = std::max(R.FarthestPock, (S.At - Eye).Length());
					}
					break;
				default:
					break;
				}
			}
			while (!RoundAt.empty() && RoundAt.front() <= T - 1.0) RoundAt.pop_front();
			while (!BurstAt.empty() && BurstAt.front() <= T - G.WallHangS) BurstAt.pop_front();
			while (!WallSplashAt.empty() && WallSplashAt.front() <= T - G.WallSplashS) WallSplashAt.pop_front();
			while (!PockAt.empty() && PockAt.front() <= T - 1.0) PockAt.pop_front();
			R.MostRoundsSecond = std::max(R.MostRoundsSecond, static_cast<int>(RoundAt.size()));
			R.MostBurstsAlive = std::max(R.MostBurstsAlive, static_cast<int>(BurstAt.size()));
			R.MostWallSplashes = std::max(R.MostWallSplashes, static_cast<int>(WallSplashAt.size()));
			R.MostPocksSecond = std::max(R.MostPocksSecond, static_cast<int>(PockAt.size()));
			R.MostStreams = std::max(R.MostStreams, StreamsNow);
		}
		R.T = G.Tallied();
		return R;
	}

	std::string Hex(uint64_t V)
	{
		char Buf[32];
		std::snprintf(Buf, sizeof(Buf), "%016llx", static_cast<unsigned long long>(V));
		return Buf;
	}
}

int main()
{
	std::printf("Ships throw up a wall of anti-aircraft fire (flyShipFlak): the ships' gunnery, a minute of dive and torpedo runs\n");
	const Gunnery Defaults;
	const double RoundsSecond = Defaults.WallRoundsMost * (1.0 + Defaults.WallBankS);
	const Vec Eye(-1500.0, -3500.0, 400.0);
	std::map<std::string, Run> On;
	for (const Fleet& F : { Us1944(), Jp1942(), LoneDd() })
	{
		std::printf("%s (%d ships)\n", F.Name, static_cast<int>(F.Ships.size()));
		const Run Off = Play(F, false, true, Eye);
		const Run Unmarked = Play(F, false, false, Eye);
		const Run Wall = Play(F, true, true, Eye);
		On[F.Name] = Wall;
		Check(Off.Hash == Unmarked.Hash && Off.T.WallFrames == 0 && Off.T.WallDue == 0, "the wall off: the runs read by nothing, the shots as with none marked",
			Hex(Off.Hash));
		Check(Wall.T.WallFrames > 0, "the wall up while the runs are on", Fmt("%.0f frames of %.0f s with a run on", static_cast<double>(Wall.T.WallFrames), Wall.RunSeconds));
		Check(Wall.MostRoundsSecond <= static_cast<int>(RoundsSecond + 1e-9), "heavy rounds shown in any second: within WallRoundsMost x (1 + WallBankS)",
			Fmt("at most %.0f (bound %.0f; off %.0f)", Wall.MostRoundsSecond, RoundsSecond, Off.MostRoundsSecond));
		Check(Wall.MostBurstsAlive <= Defaults.WallBurstsMost, "bursts hanging at once: within WallBurstsMost", Fmt("at most %.0f (bound %.0f)", Wall.MostBurstsAlive, Defaults.WallBurstsMost));
		Check(Wall.MostStreams <= Defaults.WallStreamsMost && Off.MostStreams <= Defaults.MostStreams, "light streams at once: within WallStreamsMost (off: MostStreams)",
			Fmt("at most %.0f (bound %.0f; off %.0f, bound %.0f)", Wall.MostStreams, Defaults.WallStreamsMost, Off.MostStreams, Defaults.MostStreams));
		Check(Wall.MostWallSplashes <= Defaults.WallSplashMost, "splashes of the splash wall standing: within WallSplashMost", Fmt("at most %.0f (bound %.0f), %.0f in all", Wall.MostWallSplashes, Defaults.WallSplashMost, static_cast<double>(Wall.WallSplashes)));
		Check(Wall.MostPocksSecond <= static_cast<int>(Defaults.WallPockMost * (1.0 + Defaults.WallBankS) + 1e-9) && Wall.FarthestPock <= Defaults.WallPockEyeM,
			"spent rounds into the sea: within WallPockMost x (1 + WallBankS) a second and WallPockEyeM of the eye",
			Fmt("%.0f in all, at most %.0f in a second, the farthest %.0f m off", static_cast<double>(Wall.Pocks), Wall.MostPocksSecond, Wall.FarthestPock));
		Check(Wall.LowestBurst >= 30.0, "no burst under the sea or skimming it: a shell laid low goes into the water as a splash",
			Fmt("the lowest burst %.0f m (off %.0f m)", Wall.LowestBurst, Off.LowestBurst));
		Check(Wall.T.WallShown <= Wall.T.WallDue && Wall.T.WallShown + Wall.T.WallCut <= Wall.T.WallDue, "never more shown than the batteries fired",
			Fmt("%.0f fired, %.0f shown, %.0f without room", static_cast<double>(Wall.T.WallDue), static_cast<double>(Wall.T.WallShown), static_cast<double>(Wall.T.WallCut)));
		// (every ship whose batteries fire shows some of it: the thinning is even, never a cut-off)
		int Firing = 0, Showing = 0;
		double Least = 1.0;
		for (const auto& [Id, Due] : Wall.T.WallDueBy)
		{
			if (Due < 8) continue; // (a ship that fired a handful may round to none)
			++Firing;
			const auto Sh = Wall.T.WallShownBy.find(Id);
			const long Shown = Sh == Wall.T.WallShownBy.end() ? 0 : Sh->second;
			if (Shown > 0) ++Showing;
			Least = std::min(Least, static_cast<double>(Shown) / static_cast<double>(Due));
		}
		Check(Firing > 0 && Showing == Firing, "every ship whose batteries fire shows her share", Fmt("%.0f of %.0f ships; the least share %.2f", Showing, Firing, Least));
		const long CarrierDue = Wall.T.WallDueBy.count(F.Carrier) ? Wall.T.WallDueBy.at(F.Carrier) : 0;
		const long CarrierShown = Wall.T.WallShownBy.count(F.Carrier) ? Wall.T.WallShownBy.at(F.Carrier) : 0;
		const double CarrierShare = CarrierDue > 0 ? static_cast<double>(CarrierShown) / static_cast<double>(CarrierDue) : 0.0;
		Check(CarrierDue > 0 && CarrierShare >= Least - 1e-9, "the ship under attack shows at least the least share", Fmt("she fired %.0f, shown %.0f (%.2f)", static_cast<double>(CarrierDue), static_cast<double>(CarrierShown), CarrierShare));
		if (F.Ships.size() > 1)
		{
			// (twice the old trickle, or, where her batteries fire little more than it (1942's Japanese fleet), three
			// quarters of what they fire)
			Check(static_cast<double>(Wall.RoundsRunning) >= std::min(2.0 * static_cast<double>(Off.RoundsRunning), 0.75 * static_cast<double>(Wall.T.WallDue)),
				"heavy rounds shown while the runs are on: twice the old trickle, or 3/4 of the fire",
				Fmt("%.0f against %.0f (%.1f a second against %.1f; fired %.0f)", static_cast<double>(Wall.RoundsRunning), static_cast<double>(Off.RoundsRunning), static_cast<double>(Wall.RoundsRunning) / std::max(1.0, Wall.RunSeconds), static_cast<double>(Off.RoundsRunning) / std::max(1.0, Wall.RunSeconds), static_cast<double>(Wall.T.WallDue)));
		}
		else
		{
			const double Share = Wall.T.WallDue > 0 ? static_cast<double>(Wall.T.WallShown) / static_cast<double>(Wall.T.WallDue) : 0.0;
			Check(Wall.T.WallDue > 0 && Share >= 0.9, "alone, she shows nearly every round she fires", Fmt("%.0f of %.0f", static_cast<double>(Wall.T.WallShown), static_cast<double>(Wall.T.WallDue)));
		}
		if (F.Ships.size() > 1)
		{
			// (barrage fire: the old aim is the wall's as it shipped on 16 December, the director's lead 0.65 to 0.95 of
			// the shell's flight and nothing laid farther along the run)
			const Run OldAim = Play(F, true, true, Eye, [](Gunnery& G) { G.WallLeadLo = 0.65; G.WallLeadHi = 0.95; G.WallAheadShare = 0.0; });
			const double Mean = Wall.Bursts > 0 ? Wall.AlongSum / static_cast<double>(Wall.Bursts) : 0.0;
			const double OldMean = OldAim.Bursts > 0 ? OldAim.AlongSum / static_cast<double>(OldAim.Bursts) : 0.0;
			Check(Wall.Bursts > 50 && Mean > 0.0 && Wall.WellAhead > Wall.WellAstern && Wall.WellAhead * 6 >= Wall.Bursts && OldMean < 0.0 && OldAim.WellAhead * 10 < OldAim.Bursts,
				"barrage fire: the bursts ahead of the attackers, where the old aim left them astern",
				Fmt("on average %.0f m ahead, %.0f of %.0f well ahead, %.0f well astern; ", Mean, static_cast<double>(Wall.WellAhead), static_cast<double>(Wall.Bursts), static_cast<double>(Wall.WellAstern))
					+ Fmt("the old aim %.0f m, %.0f of %.0f well ahead", OldMean, static_cast<double>(OldAim.WellAhead), static_cast<double>(OldAim.Bursts)));
		}
		std::printf("  info %-70s %s\n", "off and on", Fmt("rounds %.0f / %.0f, bursts %.0f / %.0f, most streams %.0f / ", static_cast<double>(Off.Rounds), static_cast<double>(Wall.Rounds), static_cast<double>(Off.Bursts), static_cast<double>(Wall.Bursts), Off.MostStreams).append(Fmt("%.0f, hits %.0f / %.0f", Wall.MostStreams, Off.T.Hits, Wall.T.Hits)).c_str());
	}
	std::printf("the fleets against each other\n");
	const Run& Big = On[Us1944().Name];
	const Run& Jp = On[Jp1942().Name];
	const Run& Dd = On[LoneDd().Name];
	Check(Big.T.WallDue > Jp.T.WallDue && Jp.T.WallDue > 3 * Dd.T.WallDue, "the fire comes from the batteries: 1944 group, then 1942 Japanese, then a lone destroyer",
		Fmt("%.0f, %.0f and %.0f heavy rounds fired while the runs were on", static_cast<double>(Big.T.WallDue), static_cast<double>(Jp.T.WallDue), static_cast<double>(Dd.T.WallDue)));
	Check(Big.T.StreamFrames > Dd.T.StreamFrames * 4, "and the light guns' streams likewise", Fmt("%.0f against %.0f stream frames", static_cast<double>(Big.T.StreamFrames), static_cast<double>(Dd.T.StreamFrames)));
	// (whom the batteries are laid on: a battleship alone, two planes on their runs at her, one either side of her and as
	// far from her at every moment, a minute at 60 frames a second; the eye beside the second. The bursts by which of
	// the two each is nearer)
	{
		auto Laid = [](double PickLeast)
		{
			Gunnery G(239);
			G.Year = 1944;
			G.Month = 10;
			G.bWall = true;
			G.Eye = Vec(-3200.0, 0.0, 2400.0);
			G.WallEyePickLeast = PickLeast;
			std::vector<Hull> Ships = { Ship(1, "USA", "bb", 0.0, 0.0, 1) };
			Ships[0].Vel = Vec(0.0, 0.0, 0.0);
			long First = 0, Second = 0;
			std::vector<Shot> Out;
			const double Dt = 1.0 / 60.0;
			for (int K = 0; K <= 60 * 60; ++K)
			{
				const double T = K * Dt;
				std::vector<Plane> Planes(2);
				for (int I = 0; I < 2; ++I)
				{
					Plane& P = Planes[static_cast<size_t>(I)];
					P.Key = 300 + I;
					P.Side = 0;
					P.Span = 14.0;
					P.Long = 10.0;
					P.P = Vec(I == 0 ? 3000.0 : -3000.0, -2250.0 + 75.0 * T, 2500.0);
					P.V = Vec(0.0, 75.0, 0.0);
					P.Hdg = 0.0;
					P.RunAt = 1;
				}
				Out.clear();
				G.Fire(T, Dt, Ships, Planes, Out);
				for (const Shot& S : Out)
				{
					if (S.Kind != ShotKind::Burst) continue;
					((S.At - Planes[0].P).Length() < (S.At - Planes[1].P).Length() ? First : Second)++;
				}
			}
			return std::make_pair(First, Second);
		};
		const std::pair<long, long> Watched = Laid(Defaults.WallEyePickLeast), Unwatched = Laid(1.0);
		Check(Watched.second > 3 * Watched.first && Watched.second > Unwatched.second,
			"of two planes as near her, her batteries are laid on the one the eye is beside (WallEyePickLeast)",
			Fmt("%.0f bursts about the watched plane and %.0f about the other; without the eye's say %.0f and %.0f", static_cast<double>(Watched.second), static_cast<double>(Watched.first), static_cast<double>(Unwatched.second), static_cast<double>(Unwatched.first)));
	}
	// (Hurt: a plane the battle hits, 700 m off a ship's beam at 300 m, and one 6 km off)
	{
		const Fleet F = Us1944();
		Gunnery G(239);
		G.Year = F.Year;
		G.Month = F.Month;
		G.bWall = true;
		G.Eye = Eye;
		Plane Near;
		Near.Key = 300;
		Near.Side = 0;
		Near.P = Vec(700.0, 0.0, 300.0);
		Near.V = Vec(0.0, 100.0, 0.0);
		Plane Far = Near;
		Far.Key = 301;
		Far.P = Vec(-9000.0, -9000.0, 300.0);
		std::vector<Shot> Out;
		G.Fire(0.0, 1.0 / 60.0, F.Ships, { Near, Far }, Out);
		const bool bNear = G.Hurt(0.0, Near, F.Ships);
		const bool bFar = G.Hurt(0.0, Far, F.Ships);
		Check(bNear && !bFar, "Hurt: the nearest ship's light guns on a plane hit inside their reach, none past it", Fmt("near %.0f, far %.0f", bNear ? 1.0 : 0.0, bFar ? 1.0 : 0.0));
	}
	std::printf("%d checks, %d failed\n", Passed + Failed, Failed);
	return Failed == 0 ? 0 : 1;
}
