// A convoy's night, live (Tools/sea_night/run.sh): Battle/SeaNightClock, SeaLive and SeaShow::Leap, the game's own code,
// against the game's own rules (Content/Rules/campaign-rules.js in a pipe).
//
//   night_test small
//   night_test play <serve.mjs> <rules.js> <att|def> <first-pack|radar|winter|trained|hunted> <seed> [speed 1|2|4] [frames a second]
//       a whole night, the staff planning for his side, held for a while at two places

#include "../sea_live/stage.h"

#include "Battle/SeaUnderLive.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <set>

namespace
{
	int Checks = 0, Failed = 0;
	std::map<std::string, int> Said;

	void Is(bool bOk, const std::string& Kind, const std::string& What = {})
	{
		++Checks;
		if (bOk) return;
		++Failed;
		if (++Said[Kind] <= 5) std::printf("  FAILED %s: %s\n", Kind.c_str(), What.c_str());
	}

	std::string Words(const char* Form, double A = 0.0, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char S[300];
		std::snprintf(S, sizeof(S), Form, A, B, C, D);
		return S;
	}

	SeaNight::Word At(double T, SeaNight::Tempo Goes)
	{
		SeaNight::Word W;
		W.bIs = true;
		W.Goes = Goes;
		W.Y = 3.6 * T;
		return W;
	}

	/** A made-up night: rules that answer by a table of what happens when. */
	struct Table
	{
		struct Row { double From, Until; SeaNight::Tempo Goes; const char* What; };
		std::vector<Row> Rows;
		double T = 0.0;
		SeaNight::Clock Clock;

		SeaNight::Tempo Now(double When) const
		{
			SeaNight::Tempo Is = SeaNight::Tempo::Quiet;
			for (const Row& R : Rows)
				if (When >= R.From && When < R.Until) Is = std::max(Is, R.Goes);
			return Is;
		}
		void Answer(const SeaNight::Clock::Question& Q)
		{
			static const double Rate[] = { 600.0, 90.0, 8.0, 4.0 };
			double Owed = Q.bInStep ? Q.Seconds : Q.Seconds * Rate[static_cast<size_t>(Now(T))];
			const double Was = T;
			std::vector<SeaShow::Event> Told;
			// (a slower pace met on the way takes hold there, as in the rules)
			while (Owed > 1e-9)
			{
				const double By = std::min(Owed, 0.1);
				const SeaNight::Tempo Had = Now(T);
				T += By;
				Owed -= By;
				if (!Q.bInStep && Now(T) != Had) Owed *= Rate[static_cast<size_t>(Now(T))] / Rate[static_cast<size_t>(Had)];
			}
			for (const Row& R : Rows)
				if (R.From > Was && R.From <= T && *R.What)
				{
					SeaShow::Event E;
					E.What = R.What;
					E.T = R.From;
					Told.push_back(E);
				}
			Clock.Told(T, At(T, Now(T)), Told);
		}
	};

	void Small()
	{
		using SeaNight::Tempo;
		// An hour of open sea, a torpedo nobody saw leave that hits at 4000, a hunt at 4600, the sea again.
		Table N;
		N.Rows = { { 3920.0, 3920.05, Tempo::Quiet, "sea:torpedo" }, { 4000.0, 4020.0, Tempo::Scene, "sea:torpedoHit" }, { 4020.0, 4600.0, Tempo::Tense, "" }, { 4600.0, 4618.0, Tempo::Scene, "sea:depthCharge" }, { 4618.0, 4900.0, Tempo::Tense, "" } };
		N.Clock.Begin(0.0, At(0.0, Tempo::Quiet));
		double Real = 0.0, Was = 0.0, LongestShot = 0.0, ShotAt = 0.0;
		int Cuts = 0;
		double FiredSeen = -1.0, HitSeen = -1.0, HuntSeen = -1.0, HitPace = 9.0;
		std::vector<double> CutsTo;
		for (int K = 0; K < 60 * 240 && N.T < 20000.0; ++K)
		{
			const double Dt = 1.0 / 60.0;
			N.Clock.Frame(Dt, 1.0);
			for (int Q = 0; Q < 12; ++Q)
			{
				const auto Ask = N.Clock.Next();
				if (Ask.Seconds <= 0.0) break;
				N.Answer(Ask);
			}
			const double T = N.Clock.Show(0.0, false);
			Real += Dt;
			Is(T >= Was && T <= N.Clock.Fed() + 1e-9, "the picture's time goes on, never past the rules'", Words("%.2f after %.2f", T, Was));
			if (N.Clock.Leapt())
			{
				++Cuts;
				CutsTo.push_back(T);
				LongestShot = std::max(LongestShot, Real - ShotAt);
				ShotAt = Real;
			}
			else Is(T - Was <= 8.0 * Dt + 1e-9, "no faster than its pace between cuts", Words("%.3f in a frame", T - Was));
			if (Was < 3920.0 && T >= 3920.0) FiredSeen = N.Clock.Leapt() ? -2.0 : Real;
			if (Was < 4000.0 && T >= 4000.0) { HitSeen = N.Clock.Leapt() ? -2.0 : Real; HitPace = (T - Was) / Dt; }
			if (Was < 4600.0 && T >= 4600.0) HuntSeen = N.Clock.Leapt() ? -2.0 : Real;
			Was = T;
		}
		Is(FiredSeen > 0.0 && HitSeen > FiredSeen && HuntSeen > HitSeen, "the salvo, its hit and the hunt are seen", Words("%.1f %.1f %.1f", FiredSeen, HitSeen, HuntSeen));
		Is(HitPace < 1.01, "a hit in real time", Words("pace %.2f", HitPace));
		Is(Cuts >= 4 && LongestShot < 60.0, "cuts through the empty hours", Words("%.0f cuts, the longest shot %.1f s", Cuts, LongestShot));
		std::printf("  small: %d cuts, salvo at %.1f s, hit at %.1f, hunt at %.1f, %.0f battle s in %.0f s\n", Cuts, FiredSeen, HitSeen, HuntSeen, N.T, Real);

		// Held: nothing moves, and it goes on from there.
		SeaNight::Clock Held;
		Held.Begin(100.0, At(100.0, Tempo::Quiet));
		for (int K = 0; K < 100; ++K)
		{
			Held.Frame(1.0 / 60.0, 0.0);
			const auto Ask = Held.Next();
			Is(Ask.Seconds < 1e-6, "held, no time is asked for");
			Is(Held.Show(0.0, false) == 100.0 && !Held.Leapt(), "held, the picture stands");
		}
	}

	struct Deck
	{
		double X, Y, H, Long, Beam;
		int Key, Piece;
	};
	/** Two hulls lie in one another: their middle lines come nearer than their half breadths. */
	bool Struck(const Deck& A, const Deck& B)
	{
		if (std::hypot(A.X - B.X, A.Y - B.Y) > 0.5 * (A.Long + B.Long)) return false;
		for (int I = -4; I <= 4; ++I)
			for (int J = -4; J <= 4; ++J)
			{
				const double Ax = A.X + std::sin(A.H) * A.Long * 0.11 * I, Ay = A.Y + std::cos(A.H) * A.Long * 0.11 * I;
				const double Bx = B.X + std::sin(B.H) * B.Long * 0.11 * J, By = B.Y + std::cos(B.H) * B.Long * 0.11 * J;
				if (std::hypot(Ax - Bx, Ay - By) < 0.4 * (A.Beam + B.Beam)) return true;
			}
		return false;
	}

	double Ms(std::chrono::steady_clock::time_point From)
	{
		return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
	}

	int Play(int Argc, char** Argv)
	{
		LiveBench::Pipe Rules(Argv[2], Argv[3]);
		std::set<std::string> Refused;
		LiveBench::Stage S([&](const std::string& Function, const std::string& Arguments, std::string& Reply, std::string& Why) { return Rules.Ask(Function, Arguments, Reply, Why); });
		const std::string Role = Argv[4], Night = Argv[5], Seed = Argv[6];
		const int Speed = Argc > 7 ? std::atoi(Argv[7]) : 1;
		const double Rate = Argc > 8 ? std::atof(Argv[8]) : 30.0;
		if (!S.Open("convoyNightStart", "[{\"role\":\"" + Role + "\",\"night\":\"" + Night + "\",\"seed\":" + Seed + "}]")) throw std::runtime_error("it did not open: " + S.Why);
		Is(S.Live.IsNight(), "it is a night");
		SeaAdmiral::Desk& D = S.Live.Desk();
		ConvoyDesk::Desk& Pack = *S.Live.NightDesk();
		Is(Pack.Waiting() && Pack.Press("begin"), "the opening card stands and is answered");
		// (the film as the game sets it, and what it goes under the water for: ASeaBattle::LiveAim, FSeaUnder::LiveNow)
		// (and one night where he takes the camera off it: a hand on it, then the film's own key)
		const bool bHands = std::getenv("SEA_NIGHT_HAND") != nullptr;
		double TookAt = -1.0, BackAt = -1.0;
		S.Reel.bGrand = S.Reel.bEpic = true;
		SeaUnderFilm::Living Below;
		Below.Begin(200.0);
		std::vector<SeaUnder::Window> Plan;
		size_t Viewed = 0;
		int ShotOn = -1, ShotOf = -1;
		std::string ShotWas;
		double ShotSince = 0.0;
		std::map<std::string, double> Shown;
		// (what happens, and whether the picture has it within a few seconds)
		struct Caught { double At; int Key; SeaShow::Vec Where; const char* What; bool bSeen; };
		std::vector<Caught> News;
		bool bBelow = false;
		S.Rolling = [] { return true; };
		S.Holds = [&bBelow] { return bBelow ? 1.0 : 0.0; }; // (ASeaBattle::StepLive: what is seen under the water takes as long as it takes)
		if (Speed > 1) Pack.Press("speed:" + std::to_string(Speed));

		double Real = 0.0, InStep = 0.0, LeapMs = 0.0, LeapWorst = 0.0, FrameWorst = 0.0, FrameMs = 0.0, OverAt = -1.0, DoneAt = -1.0, HeldAt = -1.0;
		int Frames = 0, Cuts = 0, Seen = 0, Skipped = 0, Overlaps = 0;
		int Trails = 0, Bent = 0, Scopes = 0;
		double Sharpest = 0.0, Longest = 0.0;
		std::vector<SeaShow::Show::Trod> Trod;
		double Was = S.T, WasReal = 0.0, ShotFrom = 0.0;
		std::vector<double> Shots;
		SeaLiveEye::Vec EyeWas;
		double EyeFar = 0.0;
		std::map<int, SeaShow::Vec> Lay;
		std::set<int> Hid; // (not shown to him the frame before)
		std::map<std::string, int> Effects, Told;
		size_t Watched = 0;
		struct Moment { double T; std::string What; bool bScene; };
		std::vector<Moment> Moments;
		const bool bWords = std::getenv("SEA_NIGHT_WORDS") != nullptr;
		S.OnEffects = [&](const std::vector<SeaShow::Fx>& All)
		{
			for (const SeaShow::Fx& E : All)
			{
				Effects[std::to_string(static_cast<int>(E.Kind))] += 1;
				Below.Effect(S.T, E, *S.Show);
				const char* What = E.Kind == SeaShow::FxKind::TorpedoHit ? "hit" : E.Kind == SeaShow::FxKind::ChargeDrop ? "pattern" : E.Kind == SeaShow::FxKind::Sink ? "sinking" : nullptr;
				if (What) News.push_back({ S.T, E.Key, E.At, What, false });
				if (bWords && E.Kind == SeaShow::FxKind::TorpedoHit) std::printf("    %7.1f s  battle %.1f  a torpedo hits ship %d%s\n", Real, S.T, E.Key, bBelow ? ", from under the water" : "");
				if (E.Kind == SeaShow::FxKind::ChargeDrop && bWords) std::printf("    %7.1f s  battle %.1f  charges of ship %d go in: %.0f of them, %.0f s to sink%s\n", Real, S.T, E.Key, E.Size, E.Sinking, bBelow ? ", from under the water" : "");
				Is(std::isfinite(E.At.X + E.At.Y + E.At.Z), "an effect stands somewhere");
			}
		};
		while (!S.Live.Closed() && Real < 5400.0)
		{
			const double Dt = 1.0 / Rate;
			// (held for three seconds, twice)
			if (HeldAt < 0.0 && ((Frames == static_cast<int>(20.0 * Rate)) || Frames == static_cast<int>(200.0 * Rate)) && !S.Live.Over())
			{
				Pack.Press("pause");
				HeldAt = Real;
			}
			const bool bHeld = HeldAt >= 0.0;
			const bool bTakes = bHands && TookAt < 0.0 && Real >= 40.0;
			if (bTakes)
			{
				S.Hands.SlideRight = 40.0;
				TookAt = Real;
			}
			if (bHands && (Frames == static_cast<int>(230.0 * Rate) || Frames == static_cast<int>(290.0 * Rate))) D.Press("film");
			// (and he gives an order on the night's desk: the next of his boats, the view goes to her, and she dives)
			if (bHands && Frames == static_cast<int>(130.0 * Rate))
			{
				Is(Pack.Press("next") && !Pack.InHand().empty(), "a boat in hand");
				Is(Pack.Press("order:dive"), "told to dive");
			}
			S.bUnder = bBelow;
			const auto Began = std::chrono::steady_clock::now();
			const double AskedMs = Rules.TickMs;
			S.Frame(Dt);
			const double Took = Ms(Began) - (Rules.TickMs - AskedMs);
			++Frames;
			Real += Dt;
			FrameMs += Took;
			const bool bLeapt = S.Live.Leapt();
			// The film has a night's picture from the first, gives it to his hand, and takes it back at a cut once he has let go.
			const bool bRolls = D.Looking() == SeaAdmiral::View::Film;
			if (!S.Live.Over() && !bHands) Is(bRolls, "the film rolls by itself", Words("%.1f s", Real));
			if (bHands && !S.Live.Over())
			{
				if (bTakes) Is(!bRolls, "his hand takes the camera");
				if (TookAt >= 0.0 && BackAt < 0.0 && bRolls)
				{
					BackAt = Real;
					Is(bLeapt && Real - TookAt >= SeaLiveEye::NightFilm::HandsOff, "the film comes back at a cut, once he has let go", Words("%.1f s after", Real - TookAt));
				}
				if (Real > TookAt + 90.0 && TookAt >= 0.0) Is(BackAt > 0.0, "the film comes back");
				if (Frames == static_cast<int>(130.0 * Rate) + 1)
				{
					Is(S.Live.OrdersSent == 1 && S.Live.OrdersRefused == 0, "the rules took his order", Words("%.0f sent, %.0f refused", S.Live.OrdersSent, S.Live.OrdersRefused) + " " + S.Live.LastError);
					Is(!bRolls, "the view goes to the boat he took in hand");
				}
				if (std::fabs(Real - 229.0) < 0.5 / Rate) Is(bRolls, "and the film is back once he lets the desk alone");
				if (Real > 230.5 && Real < 289.5) Is(!bRolls, "left by its key the film waits to be asked", Words("%.1f s", Real));
				if (Real > 290.5) Is(bRolls, "asked for, it rolls again", Words("%.1f s", Real));
			}
			if (bLeapt)
			{
				++Cuts;
				LeapMs += Took;
				LeapWorst = std::max(LeapWorst, Took);
				Shots.push_back(Real - ShotFrom);
				ShotFrom = Real;
			}
			else FrameWorst = std::max(FrameWorst, Took);
			if (bHeld) Is(S.T == Was, "held, the picture stands", Words("%.2f to %.2f", Was, S.T));
			if (bHeld && Real > HeldAt + 3.0)
			{
				Pack.Press("pause");
				HeldAt = -1.0;
			}
			Is(S.T >= Was - 1e-9, "time goes on", Words("%.2f after %.2f", S.T, Was));
			if (S.Live.Hours().InStep()) InStep += Dt;
			// (the desk's names stand where the ships are seen: what it reads is a moment ahead of the picture at the most)
			double AheadX = 0.0, AheadY = 0.0;
			S.Live.NightAhead(AheadX, AheadY);
			Is(std::hypot(AheadX, AheadY) < (bHands ? 4000.0 : 60.0), "the desk's names stand by the ships", Words("%.0f s: %.0f m", Real, std::hypot(AheadX, AheadY)));

			// His view goes with the convoy, and jumps nowhere but at a cut.
			const double EyeOff = std::hypot(S.Seen.Eye.X - S.MidX, S.Seen.Eye.Y - S.MidY), EyeMoved = std::hypot(S.Seen.Eye.X - EyeWas.X, S.Seen.Eye.Y - EyeWas.Y, S.Seen.Eye.Z - EyeWas.Z);
			EyeFar = std::max(EyeFar, EyeOff);
			// (the film goes farther where something happens: a ship struck, one that goes down)
			const SeaDirector::Kind Now = S.Reel.Showing();
			const bool bQuiet = !bRolls || Now == SeaDirector::Kind::Alongside || Now == SeaDirector::Kind::Column || Now == SeaDirector::Kind::Passing || Now == SeaDirector::Kind::Bow || Now == SeaDirector::Kind::Rise;
			Is(!bQuiet || EyeOff < 33000.0, "the view goes with the convoy", Words("%.0f s: %.0f m from its middle", Real, EyeOff));
			if (const SeaShow::ShipOut* On = bRolls && Now == SeaDirector::Kind::Scope ? S.Show->Ship(S.Reel.On()) : nullptr)
			{
				// (the shot past her periscope: its head, 1.8 m over the sea a metre before her middle, and the ship she stalks are both in it)
				const SeaShow::ShipOut* Prey = S.Show->Ship(S.Reel.With());
				const double Hers = On->Heading * 0.0174533;
				const SeaLiveEye::Vec Way = S.Seen.Look - S.Seen.Eye;
				const auto In = [&](double X, double Y, double Z, double Wide, double Tall)
				{
					const double Dx = X - S.Seen.Eye.X, Dy = Y - S.Seen.Eye.Y, Off = std::hypot(Dx, Dy);
					const double Aside = std::remainder(std::atan2(Dx, Dy) - std::atan2(Way.X, Way.Y), 6.283185307), Over = std::atan2(Z - S.Seen.Eye.Z, Off) - std::atan2(Way.Z, std::hypot(Way.X, Way.Y));
					return std::fabs(Aside) < Wide * 0.5 * S.Seen.Lens * 0.0174533 && std::fabs(Over) < Tall * 0.5 * S.Seen.Lens * 0.0174533 / 1.78;
				};
				++Scopes;
				Is(On->Class == "ss" && On->Keel < 20.0 && In(On->At.X + 1.2 * std::sin(Hers), On->At.Y + 1.2 * std::cos(Hers), 1.5, 0.8, 0.9), "her periscope stands in the picture", Words("%.0f s: keel %.1f, eye %.1f up, lens %.0f", Real, On->Keel, S.Seen.Eye.Z, S.Seen.Lens));
				Is(!Prey || !Prey->bShown || In(Prey->At.X, Prey->At.Y, 8.0, 1.0, 1.0), "and the ship she stalks beyond it", Words("%.0f s: %.0f m off, %.1f degrees aside", Real, Prey ? std::hypot(Prey->At.X - S.Seen.Eye.X, Prey->At.Y - S.Seen.Eye.Y) : -1.0,
					Prey ? 57.29578 * std::remainder(std::atan2(Prey->At.X - S.Seen.Eye.X, Prey->At.Y - S.Seen.Eye.Y) - std::atan2(Way.X, Way.Y), 6.283185307) : 0.0) + (Prey ? " " + Prey->Class + Words(", lens %.0f, the periscope %.1f degrees aside at %.1f m", S.Seen.Lens, 57.29578 * std::remainder(std::atan2(On->At.X - S.Seen.Eye.X, On->At.Y - S.Seen.Eye.Y) - std::atan2(Way.X, Way.Y), 6.283185307), std::hypot(On->At.X - S.Seen.Eye.X, On->At.Y - S.Seen.Eye.Y)) : std::string()));
			}
			else if (On = bRolls ? S.Show->Ship(S.Reel.On()) : nullptr; On) Is(On->Class != "ss" || On->Keel < 12.0, "no picture of the empty sea over a boat gone deep", Words("%.0f s: her keel at %.0f m", Real, On->Keel));
			if (bLeapt) Is(S.Seen.bCut, "a leap is a cut in the picture");
			else if (Frames > 1 && !S.Seen.bCut) Is(EyeMoved < 2000.0 * Dt + 40.0 * (S.T - Was), "the view jumps nowhere but at a cut", Words("%.0f s: by %.1f m in %.2f battle s", Real, EyeMoved, S.T - Was));
			EyeWas = S.Seen.Eye;
			if (bLeapt) Below.Leapt();
			for (; Viewed < S.Taken; ++Viewed) Below.View(S.Rec.Views[Viewed].Head.T);
			Below.Step(S.T, *S.Show, -1, Plan);
			{
				bBelow = !Plan.empty() && S.T >= Plan.back().From && S.T <= Plan.back().Until;
				for (Caught& N : News)
				{
					// (a pattern is gone under for before it bursts; a ship takes minutes to go down)
					if (N.bSeen || S.T > N.At + (!std::strcmp(N.What, "hit") ? 4.0 : 45.0)) continue;
					if (bBelow)
					{
						const SeaUnder::Window& W = Plan.back();
						N.bSeen = W.Target == N.Key || W.Escort == N.Key || (W.Boat >= 0 && W.Boat == N.Key);
						continue;
					}
					const SeaLiveEye::Vec Way = S.Seen.Look - S.Seen.Eye, To{ N.Where.X - S.Seen.Eye.X, N.Where.Y - S.Seen.Eye.Y, 0.0 };
					const double Off = std::hypot(To.X, To.Y);
					N.bSeen = Off < 2500.0 && std::fabs(std::remainder(std::atan2(To.X, To.Y) - std::atan2(Way.X, Way.Y), 6.283185307)) < 0.5 * S.Seen.Lens * 0.0174533;
				}
				const SeaShow::ShipOut* On = S.Show->Ship(bBelow ? Plan.back().Boat : S.Reel.On());
				const std::string Is = bBelow ? "UNDER " + Plan.back().Name : S.Camera.Films(D, 0.0) ? std::string(SeaDirector::NameOf(S.Reel.Showing())) : std::string("his own");
				Shown[Is] += Dt;
				if (Is != ShotWas || (On ? On->Key : -1) != ShotOn || static_cast<int>(Plan.size()) != ShotOf || bLeapt || (!bBelow && S.Seen.bCut))
				{
					if (bWords && !ShotWas.empty()) std::printf("      shot %-22s %5.1f s\n", ShotWas.c_str(), Real - ShotSince);
					ShotWas = Is;
					ShotSince = Real;
					ShotOn = On ? On->Key : -1;
					ShotOf = static_cast<int>(Plan.size());
					if (bWords) std::printf("    %7.1f s  battle %.1f  %s of %s %d side %d, keel %.0f, %.0f m off, eye %.0f up, lens %.0f\n", Real, S.T, Is.c_str(), On ? On->Class.c_str() : "nothing", ShotOn, On ? On->Side : -1, On ? On->Keel : 0.0,
						On ? std::hypot(On->At.X - S.Seen.Eye.X, On->At.Y - S.Seen.Eye.Y) : -1.0, S.Seen.Eye.Z, S.Seen.Lens);
				}
			}

			// What happened, and whether it was seen.
			for (; Watched < S.Rec.Views.size(); ++Watched)
				for (const SeaShow::Event& E : S.Rec.Views[Watched].Events)
				{
					Told[E.What] += 1;
					if (E.What == "sea:torpedoHit" || E.What == "sea:sunk" || E.What == "sea:depthChargeHit") Moments.push_back({ E.T, E.What, true });
				}
			for (const Moment& M : Moments)
				if (M.T > Was && M.T <= S.T)
				{
					if (bLeapt) ++Skipped;
					else ++Seen;
					if (bLeapt && bWords) std::printf("    %.0f s: %s at %.1f was skipped (%.1f to %.1f)\n", Real, M.What.c_str(), M.T, Was, S.T);
				}

			// The wakes laid anew at a cut lie along the way each ship has come: unbroken from her on, bent where she turned.
			if (bLeapt)
				for (const SeaShow::ShipOut& Ship : S.Show->Ships())
				{
					if (!Ship.bShown || Ship.Doing != SeaShow::Fate::Line || Ship.Speed < 0.5) continue;
					S.Show->Trail(Ship, 240.0, 15.0, Trod);
					Is(Trod.size() > 2 && std::hypot(Trod[0].P.X - Ship.At.X, Trod[0].P.Y - Ship.At.Y) < 0.1, "a wake begins at its ship");
					double Turned = 0.0, Most = 0.0, Sharp = 0.0;
					for (size_t K = 1; K < Trod.size(); ++K)
					{
						const double X = Trod[K].P.X - Trod[K - 1].P.X, Y = Trod[K].P.Y - Trod[K - 1].P.Y;
						Most = std::max(Most, std::hypot(X, Y));
						if (K < 2) continue;
						const double Bend = std::remainder(std::atan2(X, Y) - std::atan2(Trod[K - 1].P.X - Trod[K - 2].P.X, Trod[K - 1].P.Y - Trod[K - 2].P.Y), 6.283185307);
						Turned += std::fabs(Bend) * 57.29578;
						Sharp = std::max(Sharp, std::fabs(Bend) * 57.29578);
					}
					++Trails;
					if (Turned > 15.0) ++Bent;
					Sharpest = std::max(Sharpest, Sharp);
					Longest = std::max(Longest, Most);
					Is(Most < 25.0 && Sharp < 10.0, "a wake has no gap and no corner", Words("%.0f s: ship %.0f, %.1f m, %.0f degrees", Real, Ship.Key, Most, Sharp) + " " + Ship.Class);
				}

			// The ships: none jumps but at a cut, and they lie where the battle has them.
			std::vector<Deck> Decks;
			for (const SeaShow::ShipOut& Ship : S.Show->Ships())
			{
				Is(std::isfinite(Ship.At.X + Ship.At.Y + Ship.Heading), "a ship lies somewhere");
				const auto Had = Lay.find(Ship.Key);
				if (!bLeapt && Had != Lay.end() && Hid.count(Ship.Key)) Is(true, "a boat found again");
				else if (!bLeapt && Had != Lay.end())
				{
					const double Off = std::hypot(Ship.At.X - Had->second.X, Ship.At.Y - Had->second.Y), Most = std::max(0.5, 30.0 * (S.T - Was) + 0.5);
					Is(Off <= Most, "no ship jumps but at a cut", Words("%.0f s: ship %.0f by %.1f m in %.2f battle s", Real, Ship.Key, Off, S.T - Was));
				}
				Lay[Ship.Key] = Ship.At;
				if (Ship.bShown) Hid.erase(Ship.Key);
				else Hid.insert(Ship.Key);
				if (Ship.Doing == SeaShow::Fate::Gone || Ship.Doing == SeaShow::Fate::Sinking) continue;
				if (Ship.Class == "ss" && Ship.Keel > 12.0) continue;
				Decks.push_back({ Ship.At.X, Ship.At.Y, Ship.Heading * 3.14159265358979 / 180.0, Ship.Long, Ship.Beam, Ship.Key, Ship.Piece });
			}
			if (bLeapt || Frames % 30 == 0)
				for (size_t I = 0; I < Decks.size(); ++I)
					for (size_t J = I + 1; J < Decks.size(); ++J)
						if (Struck(Decks[I], Decks[J]))
						{
							++Overlaps;
							if (bWords) std::printf("    %.0f s, battle %.1f%s: ships %d and %d lie in one another\n", Real, S.T, bLeapt ? " (a cut)" : "", Decks[I].Key, Decks[J].Key);
						}
			if (bLeapt || Frames % 30 == 0)
			{
				// (a merchant within 700 m of the battle's own place for her piece, by the view before and the view after)
				const auto& Views = S.Rec.Views;
				size_t K = std::max<size_t>(S.Taken, 2) - 1;
				while (K > 1 && Views[K - 1].Head.T > S.T) --K;
				const SeaFeed::Frame &A = Views[K - 1], &B = Views[K];
				const double F = B.Head.T > A.Head.T ? std::clamp((S.T - A.Head.T) / (B.Head.T - A.Head.T), 0.0, 1.0) : 1.0;
				for (const SeaShow::Piece& P : B.Pieces)
				{
					if (P.State == "gone" || P.State == "withdrawn") continue;
					const auto Q = std::find_if(A.Pieces.begin(), A.Pieces.end(), [&P](const SeaShow::Piece& O) { return O.Id == P.Id; });
					const SeaShow::ShipOut* Lead = S.Show->Ship(S.Show->LeaderOf(P.Id));
					if (Q == A.Pieces.end() || !Lead || Lead->Doing != SeaShow::Fate::Line) continue;
					const double X = Q->X + (P.X - Q->X) * F, Y = Q->Y + (P.Y - Q->Y) * F, Off = std::hypot(Lead->At.X - X, Lead->At.Y - Y);
					Is(Off < 900.0, "a ship lies where the battle has her", Words("%.0f s: piece %.0f is %.0f m off%.0f", Real, P.Id, Off, bLeapt ? 1.0 : 0.0) + " " + Lead->Class + Words(", told from %.0f,%.0f to %.0f,%.0f", Q->X, Q->Y, P.X, P.Y) + Words(" in %.1f s, side %.0f", B.Head.T - A.Head.T, P.Side) + (Lead->bShown ? " shown" : " hidden"));
				}
			}
			if (bWords && (bLeapt || Real - WasReal >= 5.0))
			{
				std::printf("  %6.1f s  battle %8.1f (rules %8.1f) %s%s  %s\n", Real, S.T, S.Live.Hours().Fed(), S.Live.Hours().InStep() ? "in step " : "hours ", bLeapt ? "CUT" : "", S.Live.Hours().Latest().Dark.c_str());
				WasReal = Real;
			}
			if (S.Live.Hours().Latest().bDone && DoneAt < 0.0) DoneAt = Real;
			if (S.Live.Over() && OverAt < 0.0) OverAt = Real;
			if (S.Live.Over() && Real > OverAt + 8.0) Pack.Press("continue");
			Was = S.T;
		}
		Is(S.Live.Closed(), "the night plays to its end and hands back", Words("%.0f s, battle %.0f, over %.0f", Real, S.T, OverAt));
		Is(!S.Live.Answer().empty(), "it has an after card", S.Live.LastError);
		Is(S.Live.Failures == 0, "no call fails", S.Live.LastError);
		Is(Skipped == 0, "nothing worth seeing is cut over", Words("%.0f of %.0f", Skipped, Skipped + Seen));
		std::sort(Shots.begin(), Shots.end());
		if (Trails) std::printf("    wakes laid at the cuts: %d, %d of them bent; the longest step %.0f m, the sharpest corner %.0f degrees\n", Trails, Bent, Longest, Sharpest);
		std::printf("  %s %s %s x%d: %.0f min, %.1f h of the night, %d cuts (shots %.1f to %.0f s, half under %.1f), in step %.0f of 100, seen %d, cut over %d, overlaps %d; dawn to card %.0f s\n", Role.c_str(), Night.c_str(), Seed.c_str(), Speed, Real / 60.0, S.T / 3600.0, Cuts,
			Shots.empty() ? 0.0 : Shots.front(), Shots.empty() ? 0.0 : Shots.back(), Shots.empty() ? 0.0 : Shots[Shots.size() / 2], 100.0 * InStep / Real, Seen, Skipped, Overlaps, OverAt - DoneAt);
		std::printf("    a frame %.2f ms (worst %.1f), a cut %.1f ms (worst %.1f), %d ticks of %.2f ms (worst %.1f), %d views; told:", FrameMs / Frames, FrameWorst, Cuts ? LeapMs / Cuts : 0.0, LeapWorst, Rules.Ticks, Rules.TickMs / std::max(1, Rules.Ticks), Rules.WorstMs, S.Live.Views);
		for (const auto& [What, N] : Told) std::printf(" %s %d", What.c_str(), N);
		{
			std::printf("\n    the film, seconds of each:");
			for (const auto& [What, Secs] : Shown) std::printf(" %s %.0f,", What.c_str(), Secs);
			std::map<std::string, std::pair<int, int>> Has;
			for (const Caught& N : News) { Has[N.What].first += N.bSeen ? 1 : 0; Has[N.What].second += 1; }
			if (bWords) for (const Caught& N : News) if (!N.bSeen && !std::strcmp(N.What, "hit")) std::printf("\n    unseen: the hit on ship %d at battle %.1f", N.Key, N.At);
			std::printf("\n    seen as it happens:");
			for (const auto& [What, N] : Has) std::printf(" %s %d of %d,", What.c_str(), N.first, N.second);
			// (a torpedo's hit is what the night is about: hardly one goes unseen)
			if (Rate < 100.0 && !bHands && S.Live.Desk().Pace() <= 1.0) Is(Has["hit"].first >= 0.75 * Has["hit"].second - 1.0, "the torpedoes' hits are seen", Words("%.0f of %.0f", Has["hit"].first, Has["hit"].second));
		}
		std::printf("; the view at most %.1f km from the convoy's middle", EyeFar / 1000.0);
		std::printf("\n");
		return Failed ? 1 : 0;
	}
}

int main(int Argc, char** Argv)
{
	try
	{
		if (Argc > 1 && !std::strcmp(Argv[1], "small")) Small();
		else if (Argc > 6 && !std::strcmp(Argv[1], "play")) Play(Argc, Argv);
		else return 2;
	}
	catch (const std::exception& E)
	{
		std::printf("  FAILED: %s\n", E.what());
		++Failed;
	}
	for (const auto& [Kind, N] : Said) std::printf("  %d x %s\n", N, Kind.c_str());
	std::printf("  %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
