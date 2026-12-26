// The guns along a ship's sides that turn and fire (Battle/ShipSideGuns, Battle/ShipGunMounts; rows seasideguns and
// flyShipSideGuns; the owner, 26 December 2026: "make sure all cannons can move around and shoot in a realistic range of motion"),
// and any small gun that is hit (rows seagunsout and flyShipGunsOut: "if a gun is hit it is then out of commission and cant keep
// shooting"), on the game's own code and every measured ship, no engine. Run by run.sh.
//
//   1. The "second" lists of Content/Models/Ships/Mounts: how many ships and guns, their calibres, how far each turns; no point of
//      her is two guns' own, or a light gun's besides.
//   2. Enemies going right round her: a gun fires only when its barrels are on the ship it fires at, within its arc, never lower
//      than its own ship's upper works let it; no faster than such a gun is loaded, and turns no faster than it is trained.
//   3. An enemy on one side: the guns of the other keep still.
//   4. A destroyer is taken before a big ship as far off, and a gun does not change its mind from one breath to the next.
//   5. At aircraft: only guns that can look up, laid on them; one that has an aircraft leaves the ships be, and goes back after.
//   6. A gun that is hit comes to rest and never fires or moves again, side guns and light guns alike.

#include "Battle/ShipGunReach.h"
#include "Battle/ShipSideGuns.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
	int Checks = 0, Failed = 0;
	constexpr double Pi = 3.14159265358979323846, Degrees = 180.0 / Pi, Step = 1.0 / 30.0;

	void Check(bool bOk, const char* What, const std::string& Got)
	{
		++Checks;
		Failed += bOk ? 0 : 1;
		std::printf("  %s %-100s %s\n", bOk ? "ok  " : "FAIL", What, Got.c_str());
	}

	std::string Fmt(const char* F, double A = 0.0, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Buf[256];
		std::snprintf(Buf, sizeof(Buf), F, A, B, C, D);
		return Buf;
	}

	struct Ship
	{
		std::string Name;
		ShipGunMounts::File File;
	};

	std::vector<Ship> Ships(const std::string& Folder, int& OutUnread)
	{
		std::map<std::string, std::filesystem::path> Files;
		for (const auto& Entry : std::filesystem::directory_iterator(Folder))
		{
			if (Entry.path().extension() == ".json")
			{
				Files[Entry.path().stem().string()] = Entry.path();
			}
		}
		std::vector<Ship> Out;
		for (const auto& One : Files)
		{
			std::ifstream In(One.second, std::ios::binary);
			Ship Has;
			Has.Name = One.first;
			OutUnread += ShipGunMounts::Read(std::string(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>()), Has.File) ? 0 : 1;
			if (!Has.File.Second.empty())
			{
				Out.push_back(std::move(Has));
			}
		}
		return Out;
	}

	double Short(double Angle) { return std::remainder(Angle, 360.0); }

	ShipSideGuns::Seen At(int Key, double Bearing, double Range, bool bSmall = false)
	{
		return ShipSideGuns::Seen{ Key, std::cos(Bearing / Degrees) * Range, std::sin(Bearing / Degrees) * Range, bSmall };
	}

	/** (1.) */
	void Files(const std::vector<Ship>& All, int Unread)
	{
		std::printf("the guns along their sides, as measured:\n");
		int Guns = 0, OddMm = 0, Narrow = 0, Wrong = 0, Twice = 0, NoneOf = 0;
		double Least = 360.0, Widest = 0.0;
		std::string Worst;
		for (const Ship& S : All)
		{
			std::vector<uint8_t> Whose(S.File.Near, 0);
			for (size_t K = 0; K < S.File.Many(); ++K)
			{
				for (const ShipGunMounts::Runs* Part : { &S.File.At(K).Turns, &S.File.At(K).Lifts })
				{
					for (const auto& Run : *Part)
					{
						for (uint32_t P = Run.first; P < Run.first + Run.second; ++P)
						{
							Twice += Whose[P]++ ? 1 : 0;
						}
					}
				}
			}
			for (const ShipGunMounts::Mount& M : S.File.Second)
			{
				++Guns;
				const double Arc = M.bRound ? 360.0 : M.Port + M.Starboard;
				OddMm += M.Mm >= 88.0 && M.Mm <= 205.0 ? 0 : 1;
				if (Arc < Least)
				{
					Least = Arc;
					Worst = S.Name + " " + M.Gun;
				}
				Narrow += Arc < 60.0 ? 1 : 0;
				Widest = std::max(Widest, Arc);
				// (a gun on one side of her can point straight out from it)
				if (std::fabs(M.Right) > 3.0 && (M.Gun[0] == 'P' || M.Gun[0] == 'S'))
				{
					Wrong += (M.Gun[0] == 'P') == (M.Right < 0.0) && ShipGunMounts::Beyond(M, M.Right < 0.0 ? -90.0 : 90.0, 6.0) <= 0.5 ? 0 : 1;
				}
				NoneOf += M.Lifts.empty() ? 1 : 0;
			}
		}
		Check(Unread == 0, "every file reads", Fmt("%.0f do not", Unread));
		Check(All.size() == 23 && Guns == 194, "ships and guns", Fmt("%.0f and %.0f", static_cast<double>(All.size()), Guns));
		Check(OddMm == 0 && NoneOf == 0, "all of 88 to 205 mm, each with barrels of its own", Fmt("%.0f", OddMm + NoneOf));
		Check(Narrow == 0, "each turns 60 degrees at least", Fmt("%.0f to %.0f, ", Least, Widest) + Worst);
		Check(Wrong == 0, "each can point straight out from its own side", Fmt("%.0f cannot", Wrong));
		Check(Twice == 0, "no point of her is two guns' own", Fmt("%.0f", Twice));
	}

	/** (2., 3.) */
	void Ships(const std::vector<Ship>& All)
	{
		std::printf("at ships:\n");
		int Rounds = 0, OffIt = 0, Under = 0, Past = 0, Silent = 0, Guns = 0, TooSoon = 0, Backs = 0;
		double Quickest = 0.0, Soonest = 1.0e9;
		std::string Who;
		for (const Ship& S : All)
		{
			std::vector<ShipGunMounts::Lay> Lays(S.File.Second.size());
			std::vector<ShipSideGuns::Gun> Is(S.File.Second.size());
			std::vector<double> Last(S.File.Second.size(), -1.0e9);
			int Tick = 0;
			for (double Now = 0.0; Now < 420.0; Now += Step, ++Tick)
			{
				// (two ships going round her the opposite way, 5 and 7 km off)
				const std::vector<ShipSideGuns::Seen> About{ At(1, Now * 1.3, 5000.0), At(2, 140.0 - Now * 0.9, 7000.0, true) };
				for (size_t K = 0; K < S.File.Second.size(); ++K)
				{
					const ShipGunMounts::Mount& M = S.File.Second[K];
					const double Was = Lays[K].Turn;
					const bool bFires = ShipSideGuns::Step(M, Lays[K], Is[K], About, Now, ShipGunReach::Chance(3, static_cast<int>(K), Tick));
					if (bFires)
					{
						++Rounds;
						const ShipSideGuns::Seen& On = About[static_cast<size_t>(Is[K].On - 1)];
						double Bearing = 0.0, Range = 0.0, Fore = 0.0, Right = 0.0, Up = 0.0;
						ShipSideGuns::WayTo(M, On, Bearing, Range);
						ShipGunMounts::Way(Lays[K], M, Fore, Right, Up);
						OffIt += std::fabs(Short(std::atan2(Right, Fore) * Degrees - Bearing)) > 5.0 ? 1 : 0;
						Under += std::asin(std::clamp(Up, -1.0, 1.0)) * Degrees < ShipGunMounts::LeastLift(M, Lays[K].Turn) - 1.5 ? 1 : 0;
						Past += !M.bRound && (Lays[K].Turn < -M.Port - 0.5 || Lays[K].Turn > M.Starboard + 0.5) ? 1 : 0;
						Soonest = std::min(Soonest, (Now - Last[K]) / ShipSideGuns::Every(M.Mm));
						TooSoon += Now - Last[K] < 0.8 * ShipSideGuns::Every(M.Mm) ? 1 : 0;
						Last[K] = Now;
					}
					ShipGunMounts::Move(Lays[K], M, Step, Now);
					const double Pace = std::fabs(Short(Lays[K].Turn - Was)) / Step, Of = M.Mm >= 180.0 ? 4.0 : M.Mm >= 140.0 ? 9.0 : M.Mm >= 125.0 ? 18.0 : 20.0;
					Quickest = std::max(Quickest, Pace / Of);
				}
			}
			for (size_t K = 0; K < Is.size(); ++K)
			{
				++Guns;
				if (Is[K].Rounds < 3)
				{
					++Silent;
					Who += " " + S.Name + "." + S.File.Second[K].Gun;
				}
			}
			// (an enemy abeam to starboard: her port guns)
			for (const double Side : { 1.0, -1.0 })
			{
				for (const ShipGunMounts::Mount& M : S.File.Second)
				{
					if (M.Right * Side < -4.0)
					{
						Backs += ShipSideGuns::Bears(M, At(1, 90.0 * Side, 5000.0)) ? 1 : 0;
					}
				}
			}
		}
		Check(Rounds > 2000 && OffIt == 0, "every round leaves barrels that are on the ship it is fired at", Fmt("%.0f rounds, %.0f off it", Rounds, OffIt));
		Check(Under == 0 && Past == 0, "none through her own upper works, none past where the mounting stops", Fmt("%.0f, %.0f", Under, Past));
		Check(Silent == 0, "and every one of them has its turn, with ships going right round her", Fmt("%.0f of %.0f guns fired less than three times", Silent, Guns) + Who.substr(0, 60));
		Check(TooSoon == 0, "none fires faster than such a gun is loaded", Fmt("%.2f of its time at the least", Soonest));
		Check(Quickest <= 1.02, "none turns faster than such a gun is trained", Fmt("%.2f of its pace at the most", Quickest));
		Check(Backs == 0, "an enemy abeam: no gun on her other side bears", Fmt("%.0f do", Backs));
	}

	/** (4.) */
	void Choice(const std::vector<Ship>& All)
	{
		std::printf("which ship:\n");
		int Big = 0, Changes = 0, Asked = 0;
		for (const Ship& S : All)
		{
			for (const ShipGunMounts::Mount& M : S.File.Second)
			{
				const double Out = M.Right < -3.0 ? -90.0 : M.Right > 3.0 ? 90.0 : M.Bearing;
				const std::vector<ShipSideGuns::Seen> Both{ At(1, Out, 5000.0), At(2, Out + 4.0, 5400.0, true) };
				if (ShipSideGuns::Bears(M, Both[0]) && ShipSideGuns::Bears(M, Both[1]))
				{
					++Asked;
					Big += ShipSideGuns::Pick(M, ShipSideGuns::Gun(), Both) == 2 ? 0 : 1;
				}
				// (two alike, now the one a little nearer and now the other)
				ShipGunMounts::Lay Lay;
				ShipSideGuns::Gun Is;
				int Had = -1;
				for (double Now = 0.0; Now < 60.0; Now += Step * 3.0)
				{
					const double By = 200.0 * std::sin(Now);
					ShipSideGuns::Step(M, Lay, Is, { At(1, Out, 5000.0 + By), At(2, Out + 4.0, 5000.0 - By) }, Now, 0.5);
					ShipGunMounts::Move(Lay, M, Step * 3.0, Now);
					Changes += Had > 0 && Is.On != Had ? 1 : 0;
					Had = Is.On;
				}
			}
		}
		Check(Asked > 100 && Big == 0, "a destroyer before a big ship as far off", Fmt("%.0f of %.0f took the big one", Big, Asked));
		Check(Changes == 0, "and does not swing between two alike", Fmt("%.0f changes", Changes));
	}

	/** (5.) */
	void Aircraft(const std::vector<Ship>& All)
	{
		std::printf("at aircraft:\n");
		int Rounds = 0, On = 0, Low = 0, With = 0, Leaves = 0, Back = 0, None = 0, HadShip = 0;
		for (const Ship& S : All)
		{
			std::vector<ShipGunMounts::Lay> Lays(S.File.Second.size());
			std::vector<ShipSideGuns::Gun> Is(S.File.Second.size());
			std::vector<const ShipGunMounts::Mount*> Of;
			std::vector<ShipGunMounts::Lay*> Lay;
			std::vector<ShipSideGuns::Gun*> Gun;
			bool bHigh = false;
			for (size_t K = 0; K < Lays.size(); ++K)
			{
				Of.push_back(&S.File.Second[K]);
				Lay.push_back(&Lays[K]);
				Gun.push_back(&Is[K]);
				bHigh |= S.File.Second[K].Most >= ShipSideGuns::HighAngle;
			}
			With += bHigh ? 1 : 0;
			const std::vector<ShipSideGuns::Seen> About{ At(1, 90.0, 5000.0), At(2, -90.0, 5000.0) };
			std::set<int> Took;
			int Tick = 0;
			double NextRound = 6.0;
			for (double Now = 0.0; Now < 60.0; Now += Step, ++Tick)
			{
				for (size_t K = 0; K < Lays.size(); ++K)
				{
					const bool bFires = ShipSideGuns::Step(*Of[K], Lays[K], Is[K], About, Now, ShipGunReach::Chance(5, static_cast<int>(K), Tick));
					Leaves += bFires && Now - Is[K].RoundAt < ShipSideGuns::HoldsS ? 1 : 0;
					Back += bFires && Now > 45.0 && Took.count(static_cast<int>(K)) ? 1 : 0;
					if (Now - Is[K].RoundAt < ShipSideGuns::HoldsS)
					{
						Lays[K].ToldAt = Now;
					}
				}
				if (Now >= NextRound && Now < 30.0)
				{
					NextRound += 0.8;
					// (a plane coming in on her starboard bow, 2,500 m off and 1,200 m up)
					const double F = 1500.0, R = 2000.0 - 20.0 * Now, U = 1200.0;
					const int Pick = ShipSideGuns::Round(Of, Lay, Gun, F, R, U, Now);
					if (Pick < 0)
					{
						None += bHigh ? 1 : 0;
					}
					else
					{
						const size_t K = static_cast<size_t>(Pick);
						++Rounds;
						Low += Of[K]->Most < ShipSideGuns::HighAngle ? 1 : 0;
						HadShip += Is[K].On > 0 ? 1 : 0;
						Took.insert(Pick);
						ShipGunMounts::Follow(Lays[K], *Of[K], F - Of[K]->Fore, R - Of[K]->Right, U - Of[K]->Up, Now);
						Is[K].RoundAt = Now;
						Is[K].On = -1;
						On += ShipGunMounts::Fires(Lays[K], *Of[K]) ? 1 : 0;
					}
				}
				for (size_t K = 0; K < Lays.size(); ++K)
				{
					ShipGunMounts::Move(Lays[K], *Of[K], Step, Now);
				}
			}
		}
		Check(With >= 12 && Rounds > 200 && Low == 0, "a round at a plane is fired by a gun that can look up", Fmt("%.0f ships have such, %.0f rounds, %.0f by others", With, Rounds, Low));
		Check(None == 0, "and one of hers can reach a plane on her bow", Fmt("%.0f times none could", None));
		Check(On >= Rounds * 7 / 10, "most of them with the barrels on it", Fmt("%.0f of %.0f", On, Rounds));
		Check(HadShip > 0 && Leaves == 0 && Back > 0, "while it has a plane it fires at no ship, and goes back to them after", Fmt("%.0f, %.0f, then %.0f rounds", HadShip, Leaves, Back));
	}

	/** (6.) */
	void Struck(const std::vector<Ship>& All)
	{
		std::printf("a gun that is hit:\n");
		int Guns = 0, Fired = 0, Moved = 0, Under = 0, Past = 0, Up = 0, Claimed = 0;
		for (const Ship& S : All)
		{
			for (size_t K = 0; K < S.File.Many(); ++K)
			{
				const ShipGunMounts::Mount& M = S.File.At(K);
				ShipGunMounts::Lay Lay;
				ShipSideGuns::Gun Is;
				const std::vector<ShipSideGuns::Seen> About{ At(1, M.Bearing, 4000.0) };
				double Now = 0.0;
				for (; Now < 8.0; Now += Step)
				{
					ShipSideGuns::Step(M, Lay, Is, About, Now, 0.4);
					ShipGunMounts::Move(Lay, M, Step, Now);
				}
				ShipGunMounts::PutOut(Lay, M, ShipGunReach::Chance(7, static_cast<int>(K), 3));
				++Guns;
				ShipGunMounts::Lay Rest;
				for (; Now < 60.0; Now += Step)
				{
					Fired += ShipSideGuns::Step(M, Lay, Is, About, Now, 0.4) ? 1 : 0;
					ShipGunMounts::Follow(Lay, M, -1.0, 0.3, 0.5, Now);
					Fired += ShipGunMounts::Fires(Lay, M) ? 1 : 0;
					ShipGunMounts::Move(Lay, M, Step, Now);
					if (Now < 14.0)
					{
						Rest = Lay;
					}
				}
				Claimed += ShipGunMounts::Claims(Lay, 5, true, Now) ? 1 : 0;
				Moved += std::fabs(Rest.Turn - Lay.Turn) + std::fabs(Rest.Raise - Lay.Raise) > 1.0e-6 ? 1 : 0;
				Past += !M.bRound && (Lay.Turn < -M.Port - 1.0e-6 || Lay.Turn > M.Starboard + 1.0e-6) ? 1 : 0;
				const double Lift = M.Lift + Lay.Raise, Least = ShipGunMounts::LeastLift(M, Lay.Turn);
				Under += Least < 89.0 && Lift < std::min(Least, M.Most) - 0.5 ? 1 : 0;
				Up += Lift > Least + 20.0 ? 1 : 0;
			}
		}
		Check(Fired == 0, "never fires again", Fmt("%.0f guns, %.0f rounds", Guns, Fired));
		Check(Moved == 0, "and lies still where it was knocked to", Fmt("%.0f moved on", Moved));
		Check(Past == 0 && Under == 0, "within its mounting's stops, its barrels not through her deck", Fmt("%.0f, %.0f", Past, Under));
		Check(Up > Guns / 7 && Up < Guns / 2, "some of them stuck in the air", Fmt("%.0f of %.0f", Up, Guns));
		Check(Claimed == 0, "and is no crew's any more", Fmt("%.0f", Claimed));
		// how near a burst has to be
		using namespace ShipGunReach;
		Check(Of("bomb500") > Of("how150") && Of("how150") > Of("how105") && Of("how105") > 0.0 && Of("mg") <= 0.0, "a big burst reaches farther, a machine gun's bullets put none out", Fmt("%.1f, %.1f, %.1f m", Of("bomb500"), Of("how150"), Of("how105")));
		Check(OfSide(Of("how150")) < Of("how150") && OfSide(0.0) <= 0.0, "and has to come nearer to one behind a shield", Fmt("%.1f m", OfSide(Of("how150"))));
	}
}

int main(int Count, char** Said)
{
	if (Count != 2)
	{
		std::fprintf(stderr, "side_guns_test <Content/Models/Ships/Mounts/>\n");
		return 2;
	}
	int Unread = 0;
	const std::vector<Ship> All = Ships(Said[1], Unread);
	Files(All, Unread);
	if (!All.empty())
	{
		Ships(All);
		Choice(All);
		Aircraft(All);
		Struck(All);
	}
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
