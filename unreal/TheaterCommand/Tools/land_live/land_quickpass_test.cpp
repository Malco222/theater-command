// The quick way past a quiet stretch (Battle/LandMoments, release 2, row quickpass), held in the cloud against the real
// rules: this program is the game's two threads, frame by frame on a clock of its own (the rules' thread as FLandLive's
// Run has it, the scene as ALandBattle's PumpLive, MomentClock, ScoutTheQuiet and LiveClock have it), and asks the game's
// own bundle through quickpass-rules.mjs. Each call takes as long as the Mac would (Price, real seconds for a battle
// second with the men drawn; a fortieth of it without). The key N is pressed whenever the plate offers it, and it holds:
// that no moment and no fight of the player's goes by unseen, that he is back just before each, how long it takes, that
// the clock never runs back nor past the rules, that nothing in between is played, that the men stand with their blocks and
// walk as men do as the picture comes back, that a key stops it while it can be stopped, and that rules which are slow, or
// do not answer at all, never hold him under the map.
// Usage: land_quickpass_test <name> <price> <stop after, real seconds; 0 never> <until, battle seconds> [deaf]

#include "Battle/LandJson.h"
#include "Battle/LandLivePace.h"
#include "Battle/LandMoments.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iostream>
#include <string>
#include <vector>

namespace
{
	int Failed = 0, Held = 0;

	void Check(bool bOk, const std::string& What)
	{
		++Held;
		if (!bOk)
		{
			++Failed;
			std::fprintf(stderr, "FAIL: %s\n", What.c_str());
		}
	}

	std::string Ask(const char* What, double T)
	{
		std::printf("%s %.3f\n", What, T);
		std::fflush(stdout);
		std::string Line;
		std::getline(std::cin, Line);
		return Line;
	}

	/** The rules' thread: FLandLive's Run, its queues and what the scene tells it. */
	struct Rules
	{
		struct Piece { double Ready; bool bHalt; std::string Text; };
		double Price = 0.2;
		bool bDeaf = false;
		double Free = 0.0;
		double FoughtT = 0.0, WantT = 0.0, AheadT = 2.5, PassT = -1.0, ScoutAt = -1.0;
		bool bOver = false, bAsked = false, bNeedPiece = true;
		bool bScoutOn = false, bScouting = false, bScoutDone = false;
		double Seen = 0.0, ScoutedMs = 0.0, PassedMs = 0.0;
		std::deque<Piece> Deltas, Scouted;

		static double TimeOf(const std::string& Delta, bool& bLast, bool& bAsk, bool& bHalt)
		{
			char* Past = nullptr;
			const double T = std::strtod(Delta.c_str() + 5, &Past);
			bLast = std::strncmp(Past, ",\"end\":", 7) == 0;
			bAsk = std::strncmp(Past, ",\"ask\":true", 11) == 0;
			bHalt = std::strncmp(Past, ",\"halt\":true", 12) == 0;
			return T;
		}

		/** What it does until the clock stands at Now. */
		void Run(double Now)
		{
			while (Free <= Now)
			{
				bool bLast = false, bAsk = false, bHalt = false;
				const bool bMayFight = !bOver && !bAsked;
				if (bMayFight && bScoutOn && !bNeedPiece)
				{
					if (!bScouting)
					{
						bScouting = true;
						bScoutDone = false;
						ScoutAt = Seen = FoughtT;
						Free += 0.05; // (the copy)
					}
					if (!bScoutDone)
					{
						const std::string Word = bDeaf ? std::string() : Ask("scout", Seen + 5.0);
						if (bDeaf) { Free = 1e9; return; }
						const double T = TimeOf(Word, bLast, bAsk, bHalt);
						Free += (T - Seen) * Price / 40.0;
						ScoutedMs += (T - Seen) * Price * 25.0;
						bScoutDone = T <= Seen || bHalt;
						Seen = std::max(Seen, T);
						Scouted.push_back({ Free, bHalt, Word });
						continue;
					}
				}
				if (!bScoutOn) bScouting = false;
				const bool bUnseen = bMayFight && PassT > FoughtT + 0.05;
				const bool bBehind = bUnseen || (bMayFight && !bScoutOn && LandLivePace::Due(FoughtT, WantT + AheadT));
				if (!bNeedPiece && !bBehind)
				{
					Free = Now + 1e-3;
					return;
				}
				if (bUnseen && bDeaf) { Free = 1e9; return; }
				const double To = bUnseen ? std::min(PassT, FoughtT + 20.0) : bBehind ? LandLivePace::To(FoughtT, WantT + AheadT) : FoughtT;
				const std::string Delta = Ask(bUnseen ? "pass" : "to", To);
				const double T = TimeOf(Delta, bLast, bAsk, bHalt);
				Free += std::max(0.001, (T - FoughtT) * Price / (bUnseen ? 40.0 : 1.0));
				Deltas.push_back({ Free, false, Delta });
				if (bUnseen && (T >= PassT - 0.05 || T <= FoughtT || bLast || bAsk)) PassT = -1.0;
				FoughtT = T;
				bOver = bOver || bLast;
				bAsked = bAsk;
				bNeedPiece = false;
			}
		}
	};

	/** How fast the men go (those aboard a lorry as fast as she) from From to To, battle time: the most, metres a battle second; and how many over Fast. */
	double Fastest(const LandFeed::Recording& Rec, double From, double To, double Fast, int& OutOver, int& OutMen)
	{
		double Most = 0.0;
		for (const LandFeed::Track& T : Rec.Tracks)
		{
			if (T.IsVehicle() || T.bTwin || T.FallCount() > 0 || (T.Out >= 0.0 && T.Out < To)) continue;
			++OutMen;
			double Pace = 0.0;
			for (double A = From; A < To - 1e-6; A += 0.5)
			{
				const LandFeed::Spot P = LandFeed::SpotAt(T, A), Q = LandFeed::SpotAt(T, A + 0.5);
				Pace = std::max(Pace, std::hypot(Q.X - P.X, Q.Y - P.Y) / 0.5);
			}
			Most = std::max(Most, Pace);
			OutOver += Pace > Fast ? 1 : 0;
		}
		return Most;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 5) return 2;
	const std::string Name = Argv[1];
	Rules Live;
	Live.Price = std::atof(Argv[2]);
	const double StopAfter = std::atof(Argv[3]), Until = std::atof(Argv[4]);
	Live.bDeaf = Argc > 5 && std::strcmp(Argv[5], "deaf") == 0;

	LandFeed::Recording Rec;
	std::string Header, Error;
	std::getline(std::cin, Header);
	if (!LandFeed::ReadRecording(Header, Rec, Error))
	{
		std::fprintf(stderr, "FAIL: %s\n", Error.c_str());
		return 1;
	}
	constexpr double Real = 1.0 / 30.0;
	LandMoments::Book Book;
	LandMoments::Skip Pass;
	LandMoments::Scout PassScout;
	bool bScoutOut = false;
	double Clock = 0.0, Battle = 0.0, Longest = 0.0, SkipClock = 0.0, SkipFrom = 0.0, MostLead = 0.0, Jumps = 0.0, MapWas = -1.0;
	int Skips = 0, Quick = 0, Stops = 0, Pressed = 0, MapBack = 0;
	bool bCouldStop = false;
	double WatchTo = -1.0, WatchFrom = 0.0;
	int Over = 0, Men = 0;
	double FastestSeen = 0.0;

	while (Clock < 1200.0 && Battle < Until && !(Live.bDeaf && Skips == 2 && !Pass.IsOn()) && !(Rec.bOver && Battle >= Rec.End - 1e-6) && !Live.bAsked)
	{
		Clock += Real;
		Live.Run(Clock);
		// PumpLive: one piece a frame, more where the picture waits on them.
		const bool bWaitedOn = !Rec.bOver && Battle >= Rec.Fought - 1.0 - 1e-6;
		for (int Taken = 0; (Taken == 0 || (bWaitedOn && Taken < 6)) && !Live.Deltas.empty() && Live.Deltas.front().Ready <= Clock; ++Taken)
		{
			LandFeed::Grown Grown;
			if (!LandFeed::AppendDelta(Live.Deltas.front().Text, Rec, Grown, Error))
			{
				Check(false, Name + ": " + Error);
				return 1;
			}
			Live.Deltas.pop_front();
		}
		const double Was = Battle;
		// The key, as the player presses it: whenever all is quiet, and again to stop it.
		Book.Read(Rec);
		if (!Pass.IsOn())
		{
			const int Here = Book.Here(Rec, Battle);
			if (Here >= 0) Book.See(Here, Battle);
			else if (Battle > 1.0 && Book.IsQuiet(Rec, Battle) && Clock > SkipClock + 0.5 && Battle > WatchTo)
			{
				Pass.Start(Battle, true);
				++Skips;
				SkipClock = Clock;
				SkipFrom = Battle;
				Pressed = 0;
				MapWas = Battle;
			}
		}
		else if (StopAfter > 0.0 && Pressed == 0 && Clock - SkipClock >= StopAfter)
		{
			bCouldStop = Pass.CanStop();
			Pressed = 1;
			Pass.Stop();
		}
		double To = Battle;
		if (Pass.IsOn())
		{
			// ScoutTheQuiet
			if (Pass.WantsScout() && !bScoutOut)
			{
				bScoutOut = true;
				PassScout.Clear();
				Live.Scouted.clear();
				Live.ScoutAt = -1.0;
				Live.bScoutOn = true;
			}
			if (bScoutOut && Pass.WantsScout())
			{
				if (!PassScout.IsOut() && Live.ScoutAt >= 0.0 && Rec.Fought >= Live.ScoutAt - 1e-6) PassScout.Begin(Rec, Book);
				while (PassScout.IsOut() && !Live.Scouted.empty() && Live.Scouted.front().Ready <= Clock)
				{
					Check(PassScout.Take(Live.Scouted.front().Text, Error), Name + ": a scout's piece read");
					const bool bHalt = Live.Scouted.front().bHalt;
					Live.Scouted.pop_front();
					const double At = PassScout.Goal(Battle) >= 0.0 || !bHalt ? PassScout.Goal(Battle) : PassScout.Seen();
					if (At >= 0.0) { Pass.Goal(At); break; }
				}
			}
			const LandMoments::Skip::Frame F = Pass.Step(Real, Battle, Rec, Book);
			if (F.PassTo >= 0.0)
			{
				Live.PassT = F.PassTo;
				Live.bScoutOn = false;
				++Quick;
			}
			if (bScoutOut && !Pass.WantsScout()) { bScoutOut = false; Live.bScoutOn = false; }
			To = F.Battle;
			const double Map = Pass.MapAt(To);
			MapBack += Map < MapWas - 1e-6 && !F.bArrived ? 1 : 0;
			Check(Map <= std::max(Rec.Fought, Battle) + 1e-6, Name + ": the map shows nothing the rules have not decided");
			MapWas = Map;
			if (F.bJumped)
			{
				Jumps += To - Battle;
				Check(Pass.Cover() >= 1.0, Name + ": the clock goes over it only under the map");
				Check(Pressed == 0 || !bCouldStop, Name + ": a skip stopped in time goes nowhere");
			}
			if (F.bArrived)
			{
				MostLead = std::max(MostLead, Rec.Fought - To);
				const bool bStopped = Pressed != 0 && bCouldStop;
				Stops += bStopped ? 1 : 0;
				std::string Came = "stopped";
				if (F.Which >= 0)
				{
					const LandMoments::Moment& M = Book.All()[static_cast<size_t>(F.Which)];
					Came = LandMoments::Plate(M);
					Check(M.T >= To + LandMoments::Skip::Before - 0.3 - 1e-6, Name + ": the picture is back before the moment");
				}
				else if (!bStopped) Came = "nowhere";
				if (!Live.bDeaf) Check(bStopped || F.Which >= 0 || Rec.bOver, Name + ": it comes to a moment");
				std::fprintf(stderr, "    %5.1f to %5.1f in %4.1f s%s: %s\n", SkipFrom, To, Clock - SkipClock + (F.Which >= 0 ? LandMoments::Skip::ArriveS : 0.0) + LandMoments::Skip::UpS, F.bJumped ? "" : " (run)", Came.c_str());
				if (!bStopped) Longest = std::max(Longest, Clock - SkipClock + (F.Which >= 0 ? LandMoments::Skip::ArriveS : 0.0) + LandMoments::Skip::UpS);
				if (F.bJumped) { WatchFrom = To; WatchTo = To + 6.0; }
			}
			// Nothing goes by under the cover that he was not brought to, and none of his fights there unseen.
			if (To > Battle + 1e-9 && Pass.Cover() >= 1.0)
			{
				for (const LandMoments::Moment& M : Book.All()) Check(!(M.T > Battle && M.T <= To && !M.bSeen), Name + ": no moment goes by under the cover (" + M.Words + ")");
				for (const LandFeed::View& V : Rec.Views)
				{
					if (V.T <= Battle || V.T > To) continue;
					for (const LandFeed::Unit& U : V.Units)
					{
						const LandFeed::Block* B = Rec.BlockOf(U.Id);
						Check(!(U.Side == Rec.Me && U.Engaged >= 0 && B && B->Kind != "art" && B->Team != "mor"), Name + ": none of his units but his guns fights under the cover");
					}
				}
			}
			if (!Pass.IsOn()) SkipClock = Clock;
		}
		else
		{
			To = std::min(Battle + Real * LandMoments::Skip::Plain, Rec.bOver ? Rec.End : std::max(Battle, Rec.Fought - 1.0));
		}
		// LiveClock
		if (!Rec.bOver) To = std::min(To, std::max(Battle, Rec.Fought - 1.0));
		Battle = To;
		Live.WantT = Battle;
		Live.AheadT = std::max(0.5, Pass.IsOn() ? Pass.AheadOf(Battle) : 2.5);
		Check(Battle >= Was, Name + ": the clock never runs back");
		// The men as the picture comes back, and in the six battle seconds after it.
		if (WatchTo > 0.0 && Battle >= WatchTo)
		{
			FastestSeen = std::max(FastestSeen, Fastest(Rec, WatchFrom, WatchTo - 1.0, 12.0, Over, Men));
			std::vector<double> Off;
			const LandFeed::View* V = Rec.ViewAt(WatchFrom);
			for (const LandFeed::Track& T : Rec.Tracks)
			{
				if (!V || T.FallCount() > 0 || (T.Out >= 0.0 && T.Out < WatchFrom)) continue;
				for (const LandFeed::Unit& U : V->Units)
				{
					if (U.Id != T.Block) continue;
					const LandFeed::Spot P = LandFeed::SpotAt(T, WatchFrom);
					Off.push_back(std::hypot(P.X - U.X, P.Y - U.Y));
				}
			}
			std::sort(Off.begin(), Off.end());
			if (!Off.empty()) std::fprintf(stderr, "      %zu men and vehicles back: half within %.0f m of the middle of their unit, 99 in 100 within %.0f m, the furthest %.0f m\n", Off.size(), Off[Off.size() / 2], Off[Off.size() * 99 / 100], Off.back());
			Check(Off.empty() || Off[Off.size() * 99 / 100] < 420.0, Name + ": the men stand with their units as the picture comes back");
			WatchTo = -1.0;
		}
	}
	std::fprintf(stderr, "%s at %.2f real seconds a battle second: %.0f battle seconds in %.0f real ones; %d skips, %d unseen over %.0f battle seconds, %d stopped, the longest %.1f s; the rules %.1f ahead at the most as he comes back; %d men looked at, %d faster than 12 m a battle second (the fastest %.1f)\n",
		Name.c_str(), Live.Price, Battle, Clock, Skips, Quick, Jumps, Stops, Longest, MostLead, Men, Over, FastestSeen);
	Check(Skips > 0, Name + ": quiet stretches passed over");
	Check(MapBack == 0, Name + ": the map's own clock never runs back");
	Check(Clock < 1199.0, Name + ": nothing holds him");
	if (StopAfter <= 0.0 && !Live.bDeaf && Live.Price < 1.0)
	{
		Check(Quick > 0 || Longest < 7.0, Name + ": passed over unseen (a short quiet is run fast)");
		Check(Longest <= 3.6 + 12.0 * Live.Price, Name + ": in a few seconds, however long the quiet");
		Check(Over <= Men / 100, Name + ": nobody races to his place as the picture comes back");
	}
	Check(Live.bDeaf || MostLead <= LandMoments::Skip::Before + 2.6, Name + ": the rules are not far ahead as he comes back, so his orders land as soon as ever");
	std::fprintf(stderr, "%s: %d checks, %d failed\n", Failed == 0 ? "OK" : "FAILED", Held, Failed);
	return Failed == 0 ? 0 : 1;
}
