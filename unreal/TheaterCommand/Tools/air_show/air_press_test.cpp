// Fighters that stay in their fight (release 2 pass 4, 22 December 2026; the Battle rules card's "Fighters press their
// attacks", row flyPressOn, AirShow::Show::SetPressOn; AIR-SCENE.md item 113). Brian, 11 December: "the fighters fly
// around aimlessly".
//
// The battle turns a raid for home on the spot as it bombs; the bombers drawn fly a real turn on their lead, up to 13 km
// from the battle's place for them. The fighters in a fight flew their passes, their perches, their guard and their duels
// about that empty place. This flies made-up raids whose fights go on through the turn, every row as shipped, and holds,
// with the row on:
//
// - while a fighter group's guns are on a bomber box, a fighter of it is within 1.5 km of one of the bombers most of the
//   time, and never long with none within 2.5 km: read from the aircraft as drawn (Show::Planes);
// - no fighter is a magnet's: none stays within 150 m of a bomber for more than twelve seconds, and none flies through one
//   more often than before (it happens on lancaster-day with the row off too: an older fault, not mended here);
// - each fighter's passes are most of a minute apart, and the group's own are staggered;
// - fighters lost to the bombers' gunners are seen struck by one, 2 in 3 or more over several dice;
// - a group fighting dive bombers and torpedo planes at once, 5 km and more above one another, is parted between them: a
//   fighter goes over from the one to the other at most once, and none sinks faster than a fighter dives (fleet-ita-1941,
//   midway-fleet: 39 in 100 of the fight near before the parting, and up to 141 s with none within 2.5 km);
// - a sweep far ahead of its bombers opens fire within 40 air seconds of its fight (fleet-us-1944);
// - with the row off, the fighters are where they were (the faults above are there to be seen), and two shows of the same
//   dice, one never told of the row and one told it is off, are the same in every aircraft and effect.
//
//   air_press_test <lancaster-day.json> <fleet-us-1944.json> [<recording.json> ...]    the checks (further recordings: the
//                                                                                     same, with wider limits: strikes on ships)
//   air_press_test --table <recording.json> ...     each flown with the row off and on: the figures, no checks
//   air_press_test --plays <n> <recording.json> ... the same summed over so many throws of the dice each way

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Detail.c_str());
		if (!bOk) ++Bad;
	}

	std::string Say(const char* Form, double A, double B = 0.0, double C = 0.0)
	{
		char Line[256];
		std::snprintf(Line, sizeof Line, Form, A, B, C);
		return Line;
	}

	bool Read(const std::string& Path, AirFeed::Recording& Rec)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		const std::string Text((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		std::string Error;
		return AirFeed::ReadRecording(Text, Rec, Error);
	}

	std::string NameOf(const std::string& Path)
	{
		const size_t Cut = Path.rfind('/');
		std::string Name = Cut == std::string::npos ? Path : Path.substr(Cut + 1);
		if (Name.size() > 5) Name.resize(Name.size() - 5);
		return Name;
	}

	enum class RowAs { Untold, Off, On };

	struct Flown
	{
		double Time = 0.0, Near = 0.0, Longest = 0.0; // air seconds groups had guns on a box; of those, with one within 1.5 km; the longest with none within 2.5
		double Fire = 0.0, FireNear = 0.0;            // the same, each second counted by the battle's rate of fire on that box
		int Passes = 0;                               // the leaders' passes at those boxes
		std::vector<double> Between;                  // air seconds from one leader's pass's start to his next's
		double Sat = 0.0;                             // the longest a fighter stayed within 150 m of a bomber (level flight's company, not a pass)
		int Through = 0;                              // a fighter's middle within a third of the two spans of a bomber's
		int Shuttles = 0;                             // the most times one fighter went over from a box to another more than 2.5 km above or below it
		double Sink = 0.0;                            // the fastest a fighter in a fight sank, over a second of it, m/s
		double FirstGuns = -1.0;                      // air seconds from the opening of a fight to a group's first guns, the soonest
		AirShow::Checks Is;
		uint64_t Digest = 14695981039346656037ull;
	};

	void Mix(uint64_t& Into, double V)
	{
		unsigned char Bytes[sizeof V];
		std::memcpy(Bytes, &V, sizeof V);
		for (const unsigned char B : Bytes) Into = (Into ^ B) * 1099511628211ull;
	}

	/** The raid flown as the game ships it, but for the row. */
	Flown Fly(const AirFeed::Recording& Rec, RowAs Row, int Throw = 0, double Fps = 60.0)
	{
		Flown Out;
		AirShow::Show Show((Rec.Seed ? Rec.Seed : 238) + static_cast<uint64_t>(Throw) * 7919ull);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetGunTrue(true);
		Show.SetHitRun(true);
		Show.SetGoHome(true);
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetStragFall(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		Show.SetBoxApart(true);
		Show.SetFlakHits(true);
		Show.SetFallLooks(true);
		Show.SetShipFlak(true);
		if (Row != RowAs::Untold) Show.SetPressOn(Row == RowAs::On);
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		size_t Taken = 0;
		auto Next = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
		};
		Next();
		if (Taken < Rec.Views.size()) Next();
		double T = Rec.Views.front().Head.T, Was = Show.AirNow();
		const double End = Rec.Views.back().Head.T;
		std::map<std::pair<int, int>, double> Gap;       // a group and a box: air seconds now with none near
		std::map<int, bool> OnPass;
		std::map<int, double> PassAt, Began, FirstSeen, Beside;
		std::map<std::pair<int, int>, double> ThroughAt;
		std::map<int, int> BoxOf, Went;                  // the box a leader last came at, and his goings over to another far above or below
		std::map<int, std::pair<double, double>> HeightAt; // (air time, height) a second ago
		while (T < End - 1e-9)
		{
			T = std::min(End, T + 1.0 / Fps);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) Next();
			Show.Advance(T);
			const double Air = Show.AirNow(), Dt = Air - Was;
			Was = Air;
			const std::vector<AirShow::PlaneOut>& Planes = Show.Planes();
			for (const AirShow::PlaneOut& P : Planes)
			{
				for (const double V : { static_cast<double>(P.Key), P.At.X, P.At.Y, P.At.Z, P.Heading, P.Pitch, P.Bank, P.bFiring ? 1.0 : 0.0, static_cast<double>(P.Target) }) Mix(Out.Digest, V);
				if (P.bShown) FirstSeen.emplace(P.Key, Air);
			}
			for (const AirShow::Fx& E : Show.Effects)
				for (const double V : { static_cast<double>(E.Kind), static_cast<double>(E.Key), E.At.X, E.At.Y, E.At.Z, E.Aim.X, E.Aim.Y, E.Aim.Z, E.Tof, static_cast<double>(E.Id) }) Mix(Out.Digest, V);
			Show.Effects.clear();
			std::map<int, std::vector<const AirShow::PlaneOut*>> Of;
			std::map<int, const AirShow::PlaneOut*> ByKey;
			for (const AirShow::PlaneOut& P : Planes)
			{
				ByKey[P.Key] = &P;
				if (P.bShown && !P.bFalling && !P.bOnGround) Of[P.Group].push_back(&P);
			}
			for (const auto& [Id, G] : Show.Groups())
			{
				if (!G.bFighter || G.Doing != AirShow::Act::Fight) continue;
				Began.emplace(Id, Air);
				for (const AirShow::PlaneOut* P : Of[Id])
				{
					const auto High = HeightAt.find(P->Key);
					if (High == HeightAt.end() || Air - High->second.first > 3.0) HeightAt[P->Key] = { Air, P->At.Z };
					else if (Air - High->second.first >= 1.0)
					{
						Out.Sink = std::max(Out.Sink, (High->second.second - P->At.Z) / (Air - High->second.first));
						High->second = { Air, P->At.Z };
					}
					if (P->bFiring && (Out.FirstGuns < 0.0 || Air - Began[Id] < Out.FirstGuns)) Out.FirstGuns = Air - Began[Id];
					// (a leader's pass at a bomber: from its first frame)
					const auto Tg = ByKey.find(P->Target);
					const bool bPass = P->Task == "attacking" && Tg != ByKey.end() && !Tg->second->bFighter && Tg->second->Side != P->Side;
					if (bPass && !OnPass[P->Key] && P->Leader < 0)
					{
						Out.Passes++;
						const auto Last = PassAt.find(P->Key);
						if (Last != PassAt.end()) Out.Between.push_back(Air - Last->second);
						PassAt[P->Key] = Air;
						const auto Before = BoxOf.find(P->Key);
						if (Before != BoxOf.end() && Before->second != Tg->second->Group && !Of[Before->second].empty() && std::abs(Of[Before->second].front()->At.Z - Tg->second->At.Z) > 2500.0)
							Out.Shuttles = std::max(Out.Shuttles, ++Went[P->Key]);
						BoxOf[P->Key] = Tg->second->Group;
					}
					OnPass[P->Key] = bPass;
				}
				for (const AirShow::Fire& F : G.Firing)
				{
					const auto E = Show.Groups().find(F.On);
					if (E == Show.Groups().end() || E->second.bFighter || E->second.Side == G.Side) continue;
					double Least = 1e9;
					for (const AirShow::PlaneOut* P : Of[Id])
					{
						if (P->Task == "going home") continue;
						double Mine = 1e9;
						const AirShow::PlaneOut* By = nullptr;
						for (const AirShow::PlaneOut* B : Of[F.On])
						{
							const double D = (B->At - P->At).Length();
							if (D < Mine) { Mine = D; By = B; }
						}
						Least = std::min(Least, Mine);
						double& Sits = Beside[P->Key];
						Sits = Mine < 150.0 ? Sits + Dt : 0.0;
						Out.Sat = std::max(Out.Sat, Sits);
						// (through her: their airframes meet. Not one just made, nor the same two twice in 3 s)
						if (By && Mine < (P->Span + By->Span) / 3.0 && Air - FirstSeen[P->Key] > 8.0 && Air - FirstSeen[By->Key] > 8.0)
						{
							double& At = ThroughAt.emplace(std::make_pair(P->Key, By->Key), -1e9).first->second;
							if (Air - At > 3.0) Out.Through++;
							At = Air;
						}
					}
					Out.Time += Dt;
					if (Least < 1500.0) Out.Near += Dt;
					Out.Fire += Dt * F.Rate;
					if (Least < 1500.0) Out.FireNear += Dt * F.Rate;
					double& Away = Gap[{ Id, F.On }];
					Away = Least > 2500.0 ? Away + Dt : 0.0;
					Out.Longest = std::max(Out.Longest, Away);
				}
			}
		}
		Out.Is = Show.Checked();
		std::sort(Out.Between.begin(), Out.Between.end());
		return Out;
	}

	double ShareOf(const Flown& F) { return F.Time > 0.0 ? 100.0 * F.Near / F.Time : 0.0; }
	double FireOf(const Flown& F) { return F.Fire > 0.0 ? 100.0 * F.FireNear / F.Fire : 0.0; }
	double AMinute(const Flown& F) { return F.Time > 0.0 ? 60.0 * F.Passes / F.Time : 0.0; }
	double Middle(const Flown& F) { return F.Between.empty() ? 0.0 : F.Between[F.Between.size() / 2]; }

	void Row(const std::string& Name, const char* As, const Flown& F)
	{
		std::printf("%-16s %-3s %5.0f s of fight, %5.1f%% with one within 1.5 km, longest %4.0f s with none within 2.5; %4.1f passes a minute, one leader's %3.0f s apart (middle); gunners' kills seen struck %d of %d; losses to guns seen struck %d of %d; first guns %.0f s; beside a bomber %.1f s at most, through one %d\n",
			Name.c_str(), As, F.Time, ShareOf(F), F.Longest, AMinute(F), Middle(F), F.Is.GunnerKillsSeen, F.Is.GunnerKills, F.Is.ToGunsStruck, F.Is.ToGuns, F.FirstGuns, F.Sat, F.Through);
	}
}

int main(int Argc, char** Argv)
{
	const bool bTable = Argc >= 3 && std::string(Argv[1]) == "--table";
	if (Argc >= 4 && std::string(Argv[1]) == "--plays")
	{
		// (so many throws of the dice each way, summed: what is chance and what is the row's)
		const int Plays = std::max(1, std::atoi(Argv[2]));
		for (int K = 3; K < Argc; ++K)
		{
			AirFeed::Recording Rec;
			if (!Read(Argv[K], Rec)) { Check(false, NameOf(Argv[K]) + " read", Argv[K]); continue; }
			for (const RowAs As : { RowAs::Off, RowAs::On })
			{
				Flown Sum;
				double Shares = 0.0, Least = 1e9, Fires = 0.0, Longs = 0.0;
				for (int Throw = 0; Throw < Plays; ++Throw)
				{
					const Flown F = Fly(Rec, As, Throw);
					Shares += ShareOf(F);
					Least = std::min(Least, ShareOf(F));
					Fires += FireOf(F);
					Longs += F.Longest;
					Sum.Longest = std::max(Sum.Longest, F.Longest);
					Sum.Passes += F.Passes;
					Sum.Time += F.Time;
					Sum.Through += F.Through;
					Sum.Is.GunnerKillsSeen += F.Is.GunnerKillsSeen;
					Sum.Is.GunnerKills += F.Is.GunnerKills;
					Sum.Is.ToGunsStruck += F.Is.ToGunsStruck;
					Sum.Is.ToGuns += F.Is.ToGuns;
				}
				std::printf("%-16s %-3s %d plays: within 1.5 km %.0f%% (worst %.0f), of the fire %.0f%%; longest none within 2.5 km %.0f s (mean %.0f); %.1f passes a minute; gunners' kills seen %d of %d; losses to guns seen struck %d of %d; through %d\n",
					NameOf(Argv[K]).c_str(), As == RowAs::On ? "on" : "off", Plays, Shares / Plays, Least, Fires / Plays, Sum.Longest, Longs / Plays, AMinute(Sum),
					Sum.Is.GunnerKillsSeen, Sum.Is.GunnerKills, Sum.Is.ToGunsStruck, Sum.Is.ToGuns, Sum.Through);
				std::fflush(stdout);
			}
		}
		return 0;
	}
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: air_press_test <lancaster-day.json> <fleet-us-1944.json> [<recording.json> ...]\n       air_press_test --table <recording.json> ...\n");
		return 2;
	}
	for (int K = bTable ? 2 : 1; K < Argc; ++K)
	{
		AirFeed::Recording Rec;
		const std::string Name = NameOf(Argv[K]);
		if (!Read(Argv[K], Rec))
		{
			Check(false, Name + " read", Argv[K]);
			continue;
		}
		if (bTable)
		{
			Row(Name, "off", Fly(Rec, RowAs::Off));
			Row(Name, "on", Fly(Rec, RowAs::On));
			std::fflush(stdout);
			continue;
		}
		std::printf("%s\n", Name.c_str());
		if (K == 2)
		{
			// (a strike on ships: a sweep 8 km ahead of its bombers)
			const Flown Off = Fly(Rec, RowAs::Off), On = Fly(Rec, RowAs::On);
			Check(On.FirstGuns >= 0.0 && On.FirstGuns <= 40.0, "the first guns soon after the fighters meet", Say("%.1f air s (at most 40; %.1f with the row off)", On.FirstGuns, Off.FirstGuns));
			Check(On.Through <= Off.Through, "no more fighters flown through a bomber than with the row off", Say("%.0f, and %.0f off", On.Through, Off.Through));
			continue;
		}
		// Three throws of the scene's dice each way: which nose comes on when is chance.
		std::vector<Flown> Offs, Ons;
		for (int Throw = 0; Throw < 3; ++Throw)
		{
			Offs.push_back(Fly(Rec, RowAs::Off, Throw));
			Ons.push_back(Fly(Rec, RowAs::On, Throw));
		}
		auto Least = [](const std::vector<Flown>& F, double (*Of)(const Flown&)) { double V = 1e9; for (const Flown& Each : F) V = std::min(V, Of(Each)); return V; };
		auto Most = [](const std::vector<Flown>& F, double (*Of)(const Flown&)) { double V = -1e9; for (const Flown& Each : F) V = std::max(V, Of(Each)); return V; };
		auto Longest = [](const Flown& F) { return F.Longest; };
		// (the first recording's limits, and a further one's: a fighter caught 7 km out on the far side as the bombers turn
		// takes most of a minute to climb back to them, however it flies)
		// (Midway's 26 s of fire on its torpedo planes has its own: half the time, and never 30 s with none near)
		const bool bMidway = Name == "midway-fleet", bStrike = bMidway || Name.compare(0, 6, "fleet-") == 0;
		const double Share = K == 1 ? 75.0 : bMidway ? 50.0 : 60.0, Long = K == 1 ? 25.0 : bMidway ? 30.0 : 75.0;
		Check(Least(Ons, ShareOf) >= Share, "a fighter of each group within 1.5 km of the box it is fighting, most of the fight",
			Say("%.0f in 100 of the time in the worst of three throws (at least %.0f; %.0f in the best with the row off)", Least(Ons, ShareOf), Share, Most(Offs, ShareOf)));
		Check(Most(Ons, Longest) <= Long, "never long with none within 2.5 km", Say("%.0f s at most (%.0f; %.0f at least with the row off)", Most(Ons, Longest), Long, Least(Offs, Longest)));
		int Seen = 0, Lost = 0, SeenOff = 0, LostOff = 0, Through = 0, ThroughOff = 0, Passes = 0, PassesOff = 0;
		double Sat = 0.0;
		for (const Flown& F : Ons) { Seen += F.Is.GunnerKillsSeen; Lost += F.Is.GunnerKills; Through += F.Through; Passes += F.Passes; Sat = std::max(Sat, F.Sat); }
		for (const Flown& F : Offs) { SeenOff += F.Is.GunnerKillsSeen; LostOff += F.Is.GunnerKills; ThroughOff += F.Through; PassesOff += F.Passes; }
		// (a fault older than the row, on this raid: held where it stands, a pass, not mended here)
		Check(Through * 100 <= Passes * 12, "fighters flown through a bomber, no commoner for it", std::to_string(Through) + " in " + std::to_string(Passes) + " passes (at most 12 in 100; " + std::to_string(ThroughOff) + " in " + std::to_string(PassesOff) + " with the row off)");
		Check(Sat <= 12.0, "none sits by a bomber", Say("%.1f s at most within 150 m of one (12)", Sat));
		// (a strike's dive bombers and torpedo planes are not fought in the long passes of flyHitRun: 20 to 30 s apart with the row
		// off too)
		const double Apart = bStrike ? 15.0 : 30.0;
		Check(Least(Ons, Middle) >= Apart, bStrike ? "one leader's passes not on top of one another" : "one leader's passes most of a minute apart",
			Say("%.0f s in the middle, in the worst throw (at least %.0f; %.0f with the row off)", Least(Ons, Middle), Apart, Least(Offs, Middle)));
		if (Lost > 0 || K == 1) Check(Lost > 0 && Seen * 3 >= Lost * 2, "fighters lost to the gunners are seen struck by one", std::to_string(Seen) + " of " + std::to_string(Lost) + " (2 in 3; " + std::to_string(SeenOff) + " of " + std::to_string(LostOff) + " with the row off)");
		// (a strike on ships: dive bombers at 5,600 m and torpedo planes over the water. A group fighting both is parted between
		// them, in one going over, and nobody is hauled down or up)
		int Shuttles = 0;
		double Sink = 0.0, SinkOff = 0.0;
		for (const Flown& F : Ons) { Shuttles = std::max(Shuttles, F.Shuttles); Sink = std::max(Sink, F.Sink); }
		for (const Flown& F : Offs) SinkOff = std::max(SinkOff, F.Sink);
		Check(Shuttles <= 1, "no fighter goes to and fro between boxes far above one another", std::to_string(Shuttles) + " goings over by one at most (1)");
		// (200 m/s is the fastest the show lets a fighter dive, Craft::VTop)
		Check(Sink <= 200.0, "none sinks faster than its kind dives", Say("%.0f m/s at most over a second (200; %.0f with the row off)", Sink, SinkOff));
		if (K > 2) continue;
		const Flown Untold = Fly(Rec, RowAs::Untold);
		Check(Untold.Digest == Offs[0].Digest && Untold.Digest != Ons[0].Digest, "with the row off, every aircraft and effect as if there were none", Untold.Digest == Offs[0].Digest ? "the same, frame for frame" : "not the same");
	}
	if (!bTable) std::printf("%s\n", Bad == 0 ? "all pass" : "FAILED");
	return Bad == 0 ? 0 : 1;
}
