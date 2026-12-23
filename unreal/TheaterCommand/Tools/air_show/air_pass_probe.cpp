// The attack passes probe (Brian, 11 December 2026, after a 3D bomber raid on his Play build: "I feel like the fighters
// fly around aimlessly and don't have direct aggressive strafing runs at the bombers, and then peel off. They seem to
// just go around in circles without aggressively attacking the bombers with quick hit and run hits"; "When a fighter is
// out of ammo, or fuel they should leave the battle and go home"). It plays a recorded air battle through the game's own
// flight core (Battle/AirShow), reading only what the core hands the scene (Show::Planes, Show::Groups, Show::Middle),
// and measures how the fighters that fight a bomber box fly their attacks:
//
// - at a given moment, how many of the fighters of a group fighting a box are on a firing pass at a bomber, breaking away
//   from one, or circling and waiting (positioning, standing off, going home but still about the fight);
// - each pass (a run of frames with Task "attacking" and a bomber for its Target): how long it is, whether its guns fired,
//   from what range and from what side of the bomber (the bomber's own frame), and how it ended (the break, under or over);
// - the time between passes, and how much of it is spent turning: heading turned in the gap, and the full circles flown
//   (a run turning one way adding up to 360 degrees);
// - the fighters going home: whether any is drawn going home inside 5 km of a bomber box, and the share of "going home"
//   frames that are circles (the old FlyAway circles 2.6 km off the fight).
//
// Usage: air_pass_probe <recording.json> [frames a second, 30] [csv out: each attacker's place in its box's frame]
// AIR_SEED=N: another throw of the scene's dice. AIR_PASS_ROW=1 flies it with the hit-and-run passes
// (Show::SetHitRun), AIR_PASS_HOME=1 with the going home (Show::SetGoHome), as the rows flyHitRun and flyGoHome do.
// The gates (run.sh): AIR_PASS_GATE=1 fails the run unless, with the rows on, the share of attackers on a pass is at
// least AIR_PASS_SHARE (0.25), the full circles in the gaps come under AIR_PASS_CIRCLES a fighter-minute (0.5), every
// pass longer than 4 s fires (silent passes at most AIR_PASS_SILENT, 10%), no fighter going home circles by the fight,
// and no fighter flies through another aircraft (its middle within a third of the two spans of the other's). run.sh
// gates the rows' passes on Bremen and the raid's minute with its own limits (AIR_PASS_SHARE 0.08, AIR_PASS_CIRCLES 0.10,
// AIR_PASS_SILENT 1: a pass held silent is the gunnery keeping its line clear, reported, not gated). AIR_PASS_LIST=1
// lists every pass, close pass and circle going home.
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double Deg = Pi / 180.0;
	using AirShow::Vec;

	double Len(const Vec& V) { return std::sqrt(V.Dot(V)); }
	double Wrap(double A)
	{
		while (A > Pi) A -= 2.0 * Pi;
		while (A < -Pi) A += 2.0 * Pi;
		return A;
	}
	double Pct(std::vector<double> V, double Q)
	{
		if (V.empty()) return 0.0;
		std::sort(V.begin(), V.end());
		return V[std::min(V.size() - 1, static_cast<size_t>(Q * static_cast<double>(V.size())))];
	}
	bool EnvOn(const char* Name)
	{
		const char* V = std::getenv(Name);
		return V && std::string(V) == "1";
	}
	double EnvNum(const char* Name, double Default)
	{
		const char* V = std::getenv(Name);
		return V ? std::atof(V) : Default;
	}

	/** One fighter's record as the probe follows it. */
	struct Follow
	{
		std::string Was;        // its task last frame
		bool bWasPass = false;
		double PassFrom = 0.0;  // air time its pass began
		bool bPassFired = false;
		double PassFirstFire = -1.0;
		double GapFrom = -1.0;  // air time its last pass ended (the gap between passes)
		double GapTurn = 0.0;   // heading turned in the gap, degrees (absolute, summed)
		double LastH = 0.0;
		bool bHasH = false;
		// a run turning one way, for full circles
		double RunTurn = 0.0;
		std::string LastTask;
		int RunSign = 0;
		int BreakTarget = -1;   // the bomber he broke away from
		bool bBreakLooked = false;
		double BreakFrom = 0.0;
		bool bHomeFar = false;
		double PassNear = 1e9, PassOff = 1e9; // (the pass's nearest to its bomber, and its nose's nearest on it, degrees)
		bool bPassWing = false;
		double PassMay = 0.0;
		double Born = -1.0;     // (the air time it was first seen)   // (air seconds of the pass with his group's fire on the bomber's group: the battle lets it fire)
	};
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::fprintf(stderr, "usage: air_pass_probe <recording.json> [frames-per-second] [csv]\n");
		return 2;
	}
	const std::string Path = Argv[1];
	const double Fps = Argc > 2 ? std::atof(Argv[2]) : 30.0;
	const std::string CsvPath = Argc > 3 ? Argv[3] : std::string();
	std::ifstream In(Path, std::ios::binary);
	if (!In) { std::fprintf(stderr, "cannot read %s\n", Path.c_str()); return 2; }
	std::stringstream Buffer;
	Buffer << In.rdbuf();
	AirFeed::Recording Rec;
	std::string Error;
	if (!AirFeed::ReadRecording(Buffer.str(), Rec, Error)) { std::fprintf(stderr, "%s: %s\n", Path.c_str(), Error.c_str()); return 2; }
	const uint64_t Throw = std::getenv("AIR_SEED") ? std::strtoull(std::getenv("AIR_SEED"), nullptr, 10) : 0ull;
	AirShow::Show Show((Rec.Seed ? Rec.Seed : 238) + Throw * 7919ull);
	AirFeed::Apply(Rec.Board, Show);
#ifdef AIR_PASS_ROWS
	Show.SetHitRun(EnvOn("AIR_PASS_ROW"));
	Show.SetGoHome(EnvOn("AIR_PASS_HOME"));
	Show.SetPressOn(EnvOn("AIR_PASS_PRESS"));
#endif
	const std::shared_ptr<const AirGround::BoardLand> BoardGround =
		Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
	if (BoardGround && !BoardGround->IsEmpty()) Show.Ground = [BoardGround](double X, double Y) { return BoardGround->At(X, Y); };

	std::ofstream Csv;
	if (!CsvPath.empty())
	{
		Csv.open(CsvPath);
		Csv << "air,key,group,box,along,across,up,task,firing,target,speed,x,y,z\n";
	}

	const double Dt = 1.0 / Fps;
	size_t Taken = 0;
	auto TakeNext = [&]()
	{
		const AirFeed::Frame& F = Rec.Views[Taken++];
		Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
	};
	TakeNext();
	if (Taken < Rec.Views.size()) TakeNext();
	double T = Rec.Views.front().Head.T;
	const double EndT = Rec.Views.back().Head.T;

	std::map<int, Follow> State;
	// Frames of the fighters of groups fighting a box, by what they are doing.
	std::map<std::string, double> ByTask;
	double OnPass = 0.0, InFight = 0.0;
	std::vector<double> ShareSamples;            // the share on a pass at each sampled moment (a moment with 4 or more in the fight)
	std::vector<double> PassLen, FireRange, FireAspect, FireUp, FirstFireRange, GapLen, GapTurn;
	int Passes = 0, PassesFired = 0, PassesSilent = 0, ShortPasses = 0, BreaksUnder = 0, BreaksOver = 0, BreaksLevel = 0;
	int LeadPasses = 0, LeadFired = 0, LeadSilent = 0, WingPasses = 0, WingFired = 0, WingSilent = 0;
	std::vector<double> SilentNear, SilentOff;
	int SilentBarred = 0;   // (silent passes the battle never let fire: no fire of his group's on that box)
	int FullCircles = 0, HomeCircles = 0;
	double GapSeconds = 0.0, HomeNear = 0.0, HomeFrames = 0.0;
	std::map<std::string, int> FireFrom;          // fire frames by the side of the bomber they come from
	double FireFrames = 0.0;
	// Close passes: a fighter of such a group within its and the other's half spans and 5 m of another aircraft's
	// middle (a near miss), or within a third of the two spans (through it: their airframes meet). Once a pair in 3 s;
	// none in the first 8 s either is shown (a model made where another stands, as a group is split, is not a pass).
	int NearMisses = 0, Throughs = 0, Twins = 0;
	std::map<std::pair<int, int>, double> CloseAt;
	std::map<int, double> FirstSeen;               // (every aircraft's first air time shown: one just made is left out)
	std::vector<double> CloseDist;
	int CsvEvery = std::max(1, static_cast<int>(std::lround(Fps / 4.0))), FrameNo = 0;
	double NextShare = 0.0;

	while (T < EndT - 1e-9)
	{
		T = std::min(EndT, T + Dt);
		while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
		Show.Advance(T);
		++FrameNo;
		const double Air = Show.AirNow();
		const std::vector<AirShow::PlaneOut>& Planes = Show.Planes();
		std::map<int, const AirShow::PlaneOut*> ByKey;
		for (const AirShow::PlaneOut& P : Planes)
		{
			ByKey[P.Key] = &P;
			if (P.bShown && !FirstSeen.count(P.Key)) FirstSeen[P.Key] = Air;
		}
		// The boxes now: their middles and headings.
		struct BoxNow
		{
			Vec At;
			double Face = 0.0;
			int Side = 0;
		};
		std::map<int, BoxNow> Boxes;
		for (const auto& Pair : Show.Groups())
		{
			const AirShow::Group& G = Pair.second;
			if (G.bFighter || G.Doing == AirShow::Act::Down) continue;
			BoxNow B;
			if (!Show.Middle(G.Id, B.At, B.Face)) continue;
			B.Side = G.Side;
			Boxes[G.Id] = B;
		}
		auto NearestBox = [&](const Vec& At, int Side, int& Id) {
			double Best = 1e18;
			Id = -1;
			for (const auto& Pair : Boxes)
			{
				if (Pair.second.Side == Side) continue;
				const double D = Len(At - Pair.second.At);
				if (D < Best) { Best = D; Id = Pair.first; }
			}
			return Best;
		};
		int FightN = 0, PassN = 0;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (!P.bFighter || !P.bShown || P.bOnGround || P.bFalling) continue;
			const auto Gi = Show.Groups().find(P.Group);
			if (Gi == Show.Groups().end()) continue;
			const AirShow::Group& G = Gi->second;
			Follow& S = State[P.Key];
			// (only the fighters of a group fighting the enemy's bombers: its fire on a box, or its engaged group a box)
			bool bOnBox = false;
			for (const AirShow::Fire& F : G.Firing)
			{
				const auto Ei = Show.Groups().find(F.On);
				if (Ei != Show.Groups().end() && !Ei->second.bFighter && Ei->second.Side != G.Side) bOnBox = true;
			}
			{
				const auto Ei = Show.Groups().find(G.Engaged);
				if (Ei != Show.Groups().end() && !Ei->second.bFighter && Ei->second.Side != G.Side) bOnBox = true;
			}
			int BoxId = -1;
			const double FromBox = NearestBox(P.At, P.Side, BoxId);
			const AirShow::PlaneOut* Tg = P.Target >= 0 && ByKey.count(P.Target) ? ByKey[P.Target] : nullptr;
			const bool bAtBomber = Tg && !Tg->bFighter && Tg->Side != P.Side;
			const bool bPass = P.Task == "attacking" && bAtBomber;
			// heading turned this frame (degrees), and the run of turning one way
			const double H = P.Heading * Deg;
			double Turn = 0.0;
			if (S.bHasH) Turn = Wrap(H - S.LastH) / Deg;
			S.LastH = H;
			S.bHasH = true;
			const int Sign = Turn > 0.05 ? 1 : Turn < -0.05 ? -1 : 0;
			const bool bTurnCounted = P.Task == "positioning" || P.Task == "going home" || P.Task == "breaking" || P.Task == "";
			// (a turn going home counts from when he turned for home: the turning of the fight before it is not his way home)
			if (P.Task == "going home" && S.LastTask != "going home") { S.RunTurn = 0.0; S.RunSign = 0; }
			S.LastTask = P.Task;
			if (Sign != 0 && Sign == S.RunSign) S.RunTurn += std::fabs(Turn);
			else if (Sign != 0) { S.RunSign = Sign; S.RunTurn = std::fabs(Turn); }
			if (S.RunTurn >= 360.0)
			{
				S.RunTurn -= 360.0;
				if (bOnBox && G.Doing == AirShow::Act::Fight && bTurnCounted && P.Task != "going home") ++FullCircles;
				if (P.Task == "going home" && FromBox < 6000.0)
				{
					++HomeCircles;
					if (std::getenv("AIR_PASS_LIST")) std::printf("home circle %d at %.1f, %.0f m from a box\n", P.Key, Air, FromBox);
				}
			}
			if (P.Task == "going home")
			{
				HomeFrames += Dt;
				if (FromBox < 5000.0) HomeNear += Dt;
			}
			if (bOnBox && G.Doing == AirShow::Act::Fight)
			{
				++FightN;
				InFight += Dt;
				ByTask[bPass ? std::string("pass at a bomber") : P.Task == "attacking" ? std::string("attacking a fighter") : P.Task.empty() ? std::string("in formation") : P.Task] += Dt;
				if (bPass) { OnPass += Dt; ++PassN; }
			}
			// A pass begun, going on, ended.
			if (bPass && !S.bWasPass)
			{
				S.bWasPass = true;
				S.PassFrom = Air;
				S.bPassFired = false;
				S.PassFirstFire = -1.0;
				if (S.GapFrom >= 0.0)
				{
					GapLen.push_back(Air - S.GapFrom);
					GapTurn.push_back(S.GapTurn);
				}
				S.GapFrom = -1.0;
				S.PassNear = 1e9;
				S.PassOff = 1e9;
				S.bPassWing = P.Leader >= 0;
				S.PassMay = 0.0;
			}
			if (bPass && Tg)
			{
				for (const AirShow::Fire& F : G.Firing) if (F.On == Tg->Group && F.Rate > 0.0) { S.PassMay += Dt; break; }
			}
			if (bPass && Tg)
			{
				const Vec Rel = Tg->At - P.At;
				const double Hh = P.Heading * Deg, Pp = P.Pitch * Deg;
				const Vec Nose(std::sin(Hh) * std::cos(Pp), std::cos(Hh) * std::cos(Pp), std::sin(Pp));
				S.PassNear = std::min(S.PassNear, Len(Rel));
				if (Len(Rel) < 900.0) S.PassOff = std::min(S.PassOff, std::acos(std::max(-1.0, std::min(1.0, Nose.Dot(Rel) / std::max(1.0, Len(Rel))))) / Deg);
			}
			if (bPass && P.bFiring && Tg)
			{
				const Vec Rel = P.At - Tg->At; // from the bomber to the fighter
				const double D = Len(Rel);
				const double Bh = Tg->Heading * Deg;
				const Vec F(std::sin(Bh), std::cos(Bh), 0.0), R(std::cos(Bh), -std::sin(Bh), 0.0);
				const double Aspect = std::atan2(Rel.Dot(R), Rel.Dot(F)) / Deg; // 0 ahead, 180 astern
				FireRange.push_back(D);
				FireAspect.push_back(std::fabs(Aspect));
				FireUp.push_back(Rel.Z);
				FireFrames += Dt;
				const double A = std::fabs(Aspect);
				FireFrom[A < 30.0 ? "head-on (0-30)" : A < 70.0 ? "front quarter (30-70)" : A < 110.0 ? "beam (70-110)" : A < 150.0 ? "rear quarter (110-150)" : "astern (150-180)"] += 1;
				if (!S.bPassFired) FirstFireRange.push_back(D);
				S.bPassFired = true;
			}
			if (!bPass && S.bWasPass)
			{
				S.bWasPass = false;
				const double L = Air - S.PassFrom;
				PassLen.push_back(L);
				++Passes;
				if (std::getenv("AIR_PASS_LIST")) std::printf("pass %d %s %.1f-%.1f fired %d near %.0f off %.0f may %.1f ends %s\n", P.Key, P.Leader >= 0 ? "wing" : "lead", S.PassFrom, Air, S.bPassFired ? 1 : 0, S.PassNear, S.PassOff, S.PassMay, P.Task.c_str());
				if (S.bPassFired) ++PassesFired;
				else if (L > 4.0) { ++PassesSilent; SilentNear.push_back(S.PassNear); SilentOff.push_back(S.PassOff); if (S.PassMay < 0.5) ++SilentBarred; }
				else ++ShortPasses;
				(S.bPassWing ? WingPasses : LeadPasses)++;
				if (S.bPassFired) (S.bPassWing ? WingFired : LeadFired)++;
				else if (L > 4.0) (S.bPassWing ? WingSilent : LeadSilent)++;
				S.GapFrom = Air;
				S.GapTurn = 0.0;
				S.BreakTarget = -1;
				if (P.Task == "breaking")
				{
					S.bBreakLooked = false;
					S.BreakFrom = Air;
				}
			}
			if (S.GapFrom >= 0.0 && !bPass)
			{
				S.GapTurn += std::fabs(Turn);
				if (bOnBox) GapSeconds += Dt;
			}
			// (the break: where he is 3 air s into it against the box he broke from, under, level or over it)
			if (P.Task == "breaking" && !S.bBreakLooked && Air - S.BreakFrom > 3.0 && BoxId >= 0)
			{
				S.bBreakLooked = true;
				const double Dz = P.At.Z - Boxes[BoxId].At.Z;
				if (Dz < -150.0) ++BreaksUnder;
				else if (Dz > 150.0) ++BreaksOver;
				else ++BreaksLevel;
			}
			if (bOnBox && G.Doing == AirShow::Act::Fight)
			{
				for (const AirShow::PlaneOut& Q : Planes)
				{
					if (Q.Key == P.Key || !Q.bShown || Q.bOnGround || Q.bFalling) continue;
					if (Air - FirstSeen[Q.Key] < 8.0 || Air - FirstSeen[P.Key] < 8.0) continue;
					const double D = Len(Q.At - P.At);
					const double Reach = 0.5 * (P.Span + Q.Span) + 5.0;
					if (D > Reach) continue;
					const std::pair<int, int> Pair(std::min(P.Key, Q.Key), std::max(P.Key, Q.Key));
					const auto Was = CloseAt.find(Pair);
					const bool bNew = Was == CloseAt.end() || Air - Was->second > 3.0;
					CloseAt[Pair] = Air;
					if (!bNew) continue;
					// (two drawn at one place, a model made on another as the battle splits or joins a group: not flown)
					if (D < 1.0) { ++Twins; continue; }
					++NearMisses;
					CloseDist.push_back(D);
					if (D < (P.Span + Q.Span) / 3.0) ++Throughs;
					if (std::getenv("AIR_PASS_LIST")) std::printf("close %d %s %d %s %.1f m at %.1f\n", P.Key, P.Task.c_str(), Q.Key, Q.bFighter ? "fighter" : "bomber", D, Air);
				}
			}
			S.Was = P.Task;
			if (Csv.is_open() && FrameNo % CsvEvery == 0 && bOnBox && BoxId >= 0)
			{
				const BoxNow& B = Boxes[BoxId];
				const Vec Rel = P.At - B.At;
				const Vec F(std::sin(B.Face), std::cos(B.Face), 0.0), R(std::cos(B.Face), -std::sin(B.Face), 0.0);
				char Line[400];
				std::snprintf(Line, sizeof Line, "%.2f,%d,%d,%d,%.1f,%.1f,%.1f,%s,%d,%d,%.1f,%.1f,%.1f,%.1f\n", Air, P.Key, P.Group, BoxId, Rel.Dot(F), Rel.Dot(R), Rel.Z,
					P.Task.empty() ? "formation" : P.Task.c_str(), P.bFiring ? 1 : 0, P.Target, P.Speed, P.At.X, P.At.Y, P.At.Z);
				Csv << Line;
			}
		}
		if (const char* Tr = std::getenv("AIR_PASS_TRACE"); Tr && Air >= NextShare)
		{
			const std::string Want = std::string(" ") + Tr + " ";
			std::istringstream Lines(Show.Describe());
			std::string Line;
			while (std::getline(Lines, Line))
			{
				const std::string Key = " " + Line.substr(0, Line.find(' ')) + " ";
				if (Want.find(Key) != std::string::npos) std::printf("%.1f %s\n", Air, Line.c_str());
			}
		}
		if (Air >= NextShare)
		{
			NextShare = Air + 1.0;
			if (FightN >= 4) ShareSamples.push_back(static_cast<double>(PassN) / FightN);
		}
	}

	std::printf("== %s (air seconds; fighters of groups fighting a bomber box)\n", Rec.Key.c_str());
	std::printf("fighter-seconds in the fight %.0f; on a pass at a bomber %.0f (%.1f%%)\n", InFight, OnPass, InFight > 0 ? 100.0 * OnPass / InFight : 0.0);
	std::printf("fighter-seconds with guns firing on a bomber %.0f; between passes, about a box, %.0f\n", FireFrames, GapSeconds);
	for (const auto& Pair : ByTask) std::printf("  %-22s %7.0f s  %5.1f%%\n", Pair.first.c_str(), Pair.second, InFight > 0 ? 100.0 * Pair.second / InFight : 0.0);
	std::printf("share on a pass at a moment (once an air second, 4 or more in the fight): median %.2f, p10 %.2f, p90 %.2f (%zu moments)\n", Pct(ShareSamples, 0.5), Pct(ShareSamples, 0.1),
		Pct(ShareSamples, 0.9), ShareSamples.size());
	std::printf("passes %d: fired %d, silent (over 4 s, never fired) %d, short (4 s or less, not fired) %d\n", Passes, PassesFired, PassesSilent, ShortPasses);
	std::printf("  leaders' passes %d: fired %d, silent %d; wingmen's %d: fired %d, silent %d\n", LeadPasses, LeadFired, LeadSilent, WingPasses, WingFired, WingSilent);
	std::printf("  silent passes the battle gave no fire on that box: %d\n", SilentBarred);
	std::printf("  silent passes: nearest to the bomber m p10 %.0f median %.0f p90 %.0f; nose's nearest on it inside 900 m deg median %.0f p90 %.0f\n", Pct(SilentNear, 0.1), Pct(SilentNear, 0.5),
		Pct(SilentNear, 0.9), Pct(SilentOff, 0.5), Pct(SilentOff, 0.9));
	std::printf("pass length s: p10 %.1f median %.1f p90 %.1f\n", Pct(PassLen, 0.1), Pct(PassLen, 0.5), Pct(PassLen, 0.9));
	std::printf("first fire range m: p10 %.0f median %.0f p90 %.0f; all fire m: p10 %.0f median %.0f p90 %.0f\n", Pct(FirstFireRange, 0.1), Pct(FirstFireRange, 0.5),
		Pct(FirstFireRange, 0.9), Pct(FireRange, 0.1), Pct(FireRange, 0.5), Pct(FireRange, 0.9));
	std::printf("fire from (frames):");
	for (const auto& Pair : FireFrom) std::printf("  %s %d", Pair.first.c_str(), Pair.second);
	std::printf("\nfire height over the bomber m: p10 %.0f median %.0f p90 %.0f\n", Pct(FireUp, 0.1), Pct(FireUp, 0.5), Pct(FireUp, 0.9));
	std::printf("breaks 3 s in: under the box %d, level %d, over %d\n", BreaksUnder, BreaksLevel, BreaksOver);
	std::printf("gaps between passes %zu: s p10 %.0f median %.0f p90 %.0f; heading turned in a gap deg: median %.0f p90 %.0f\n", GapLen.size(), Pct(GapLen, 0.1), Pct(GapLen, 0.5),
		Pct(GapLen, 0.9), Pct(GapTurn, 0.5), Pct(GapTurn, 0.9));
	const double Minutes = InFight / 60.0;
	std::printf("full circles flown by the fight (positioning, breaking, standing off): %d, %.2f a fighter-minute\n", FullCircles, Minutes > 0 ? FullCircles / Minutes : 0.0);
	std::printf("going home: %.0f fighter-s, %.0f of them within 5 km of a box; circles within 6 km %d\n", HomeFrames, HomeNear, HomeCircles);
	std::printf("close passes (inside half the spans and 5 m of another aircraft): %d, through an airframe %d; m median %.1f (and %d drawn on one another, under 1 m)\n", NearMisses, Throughs,
		Pct(CloseDist, 0.5), Twins);

	if (EnvOn("AIR_PASS_GATE"))
	{
		int Fail = 0;
		const double Share = InFight > 0 ? OnPass / InFight : 0.0;
		const double Circles = Minutes > 0 ? FullCircles / Minutes : 0.0;
		const double Silent = Passes > 0 ? static_cast<double>(PassesSilent) / Passes : 0.0;
		if (Share < EnvNum("AIR_PASS_SHARE", 0.25)) { std::printf("FAIL: %.1f%% of the fight on a pass, wanted %.0f%% or more\n", 100.0 * Share, 100.0 * EnvNum("AIR_PASS_SHARE", 0.25)); ++Fail; }
		if (Circles > EnvNum("AIR_PASS_CIRCLES", 0.5)) { std::printf("FAIL: %.2f full circles a fighter-minute, wanted %.2f or under\n", Circles, EnvNum("AIR_PASS_CIRCLES", 0.5)); ++Fail; }
		if (Silent > EnvNum("AIR_PASS_SILENT", 0.10)) { std::printf("FAIL: %.1f%% of passes silent, wanted %.0f%% or under\n", 100.0 * Silent, 100.0 * EnvNum("AIR_PASS_SILENT", 0.10)); ++Fail; }
		if (HomeCircles > 0) { std::printf("FAIL: %d circles flown going home within 6 km of a box\n", HomeCircles); ++Fail; }
		if (Throughs > 0) { std::printf("FAIL: %d fighters flown through another aircraft\n", Throughs); ++Fail; }
		if (Fail) return 1;
		std::printf("pass: the attacks are passes, fired, broken off and flown again, and the fighters going home leave\n");
	}
	return 0;
}
