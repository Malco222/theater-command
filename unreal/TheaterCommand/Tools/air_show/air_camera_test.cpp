// The camera's cloud test (11 December 2026, Brian's items 13, 14, 15 and 25 after his play of a 3D air battle; the
// camera helper, branch air/camera). The plain parts of the five rows, played without the engine:
//  - flyPaceEase (item 14, "The planes were skipping around as well too"): AirDesk::PaceEase on the game's own clock
//    (AirDesk::Clock) as the formations meet and as the fight winds down, at 60 frames a second and at a Mac's uneven
//    ones: as it was, the pace steps twentyfold in one frame; eased, no frame changes it by more than its rate allows,
//    a hold holds at once, and the run costs only the battle seconds it says;
//  - flyFollowKeep (item 13, "when I was trying to watch one squadron, it would jump to another one randomly"): the
//    chase view's next aircraft as AAirBattle::AimEye chose it (mirrored here, the rest of its frame Unreal's) against
//    AirDesk::KeepRide on the cases that jumped: a fuel ball's flash by the next of the squadron, the squadron's last
//    aircraft cut from, the squadron gone; NearestSquadron and its words; and, on every recording, how many squadrons
//    go wholly down while the view could be riding them (each a switch the old view made without a word);
//  - flyNoStall (item 14 too): a fighter on his firing run whose target has gone breaks off; as it was that step flew
//    nothing and he stood still in the air for a frame. On every recording, the frames that happened, row off and on;
//  - flyClimbShot (item 15, "no fighters are ever shown"): the flyover's climb (AirDesk::Flyover::BeginClimb), none on
//    the three set pieces (Bremen's and Pearl Harbor's defence waits on the ground; Midway's guard is up and shown as
//    before), and on the campaign raid (data/raid-steps.json's board, the raider's groups only, as his view holds them
//    before the defence is seen) a squadron of Spitfires in fours climbing toward the raid: every aircraft in the
//    picture between the film's bars at the shot's moments, its nearest some 60 to 200 px across, the eye never within
//    40 m of one nor under 60 m, never jumping, and the slots apart;
//  - flyLockOn (item 25, "if you click on a plane it locks on to it ... a 360 view"): AirDesk::PlaneAt, the label's
//    words (ModelName, LockLabel) and the lock's lens (LockFov).
//  - with --source, the scene's wiring (Unreal-only) read as text: each row on the card, shipped ON, read once, gated.
// Usage: air_camera_test [--source <Source/TheaterCommand>] <raid-steps.json> <recording.json ...>. Prints "pass:" or "FAIL:" a line; exits 1 on a FAIL.

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Faults = 0, Passes = 0;

	void Judge(bool bOk, const char* Format, ...)
	{
		char Line[1024];
		va_list Args;
		va_start(Args, Format);
		std::vsnprintf(Line, sizeof Line, Format, Args);
		va_end(Args);
		std::printf("%s %s\n", bOk ? "pass:" : "FAIL:", Line);
		(bOk ? Passes : Faults) += 1;
	}

	bool Read(const std::string& Path, AirFeed::Recording& Rec)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Buffer;
		Buffer << In.rdbuf();
		std::string Error;
		if (!AirFeed::ReadRecording(Buffer.str(), Rec, Error))
		{
			std::fprintf(stderr, "%s: %s\n", Path.c_str(), Error.c_str());
			return false;
		}
		return true;
	}

	std::string Base(const std::string& Path)
	{
		const size_t Slash = Path.find_last_of('/');
		return Slash == std::string::npos ? Path : Path.substr(Slash + 1);
	}

	// ---- The clock (flyPaceEase) ----

	struct PaceRun
	{
		double WorstStep = 1.0;   // the largest change of pace from one frame to the next, as a ratio
		double Battle = 0.0;      // battle seconds run
		double AfterMeet = 0.0;   // of them, in the first real second after the meeting
		int Steps = 0;            // frames whose pace changed by more than 25% from the frame before
	};

	// The game's clock through a raid's meeting and its winding down: x10 until Contact (real seconds in), the player's
	// x1 until Wind, x10 after; Frames gives each frame's real seconds. bEase: through PaceEase, as AAirBattle::Tick does
	// with the row on.
	PaceRun RunClock(const std::vector<double>& Frames, double Contact, double Wind, bool bEase, double HoldFrom = -1.0, double HoldTo = -1.0)
	{
		AirDesk::Clock Clock;
		AirDesk::PaceEase Ease;
		AirFeed::Top Head;
		PaceRun Out;
		double Wall = 0.0, Last = -1.0;
		for (const double Real : Frames)
		{
			Head.Contact = Wall >= Contact ? 100.0 : -1.0;
			Head.bWinding = Wall >= Wind;
			Clock.Speed = Wall >= HoldFrom && Wall < HoldTo ? 0.0 : 1.0;
			std::string Tag;
			double Run = Clock.Step(Real, Head, 2.0, Tag);
			if (bEase) Run = Ease.Step(Run, Real);
			const double Pace = Real > 0.0 ? Run / Real : 0.0;
			if (Last > 0.0 && Pace > 0.0)
			{
				const double Ratio = std::max(Pace / Last, Last / Pace);
				Out.WorstStep = std::max(Out.WorstStep, Ratio);
				Out.Steps += Ratio > 1.25 ? 1 : 0;
			}
			Last = Pace;
			Out.Battle += Run;
			if (Wall >= Contact && Wall < Contact + 1.0) Out.AfterMeet += Run;
			Wall += Real;
		}
		return Out;
	}

	std::vector<double> Frames60(double Seconds)
	{
		return std::vector<double>(static_cast<size_t>(Seconds * 60.0), 1.0 / 60.0);
	}

	// A Mac's frames (as air_smooth_probe's "mac" pacer: 16.7, 22, 33 and 45 ms, a hitch of 80 to 120 ms one frame in 75,
	// the scene's clamp at 0.1 s).
	std::vector<double> FramesMac(double Seconds, unsigned Seed)
	{
		std::mt19937 Dice(Seed);
		std::uniform_real_distribution<double> U(0.0, 1.0);
		const double Paces[4] = { 1.0 / 60.0, 0.022, 0.033, 0.045 };
		std::vector<double> Out;
		double Wall = 0.0;
		while (Wall < Seconds)
		{
			double Real = Paces[static_cast<size_t>(U(Dice) * 4.0) % 4];
			if (U(Dice) < 1.0 / 75.0) Real = 0.08 + 0.04 * U(Dice);
			Real = std::min(Real, 0.1);
			Out.push_back(Real);
			Wall += Real;
		}
		return Out;
	}

	void TestPace()
	{
		std::printf("== the clock's pace (flyPaceEase): x10 to the meeting at 8 s, x1, x10 again as the fight winds down at 20 s\n");
		for (int Mac = 0; Mac < 2; ++Mac)
		{
			const std::vector<double> Frames = Mac ? FramesMac(30.0, 7) : Frames60(30.0);
			const PaceRun Was = RunClock(Frames, 8.0, 20.0, false), Now = RunClock(Frames, 8.0, 20.0, true);
			const char* Name = Mac ? "a Mac's frames" : "60 frames a second";
			std::printf("  %s: as it was, the pace stepped %.1fx in one frame (%d frames over 25%%), %.2f battle s in the second after the meeting;"
				" eased, %.3fx at most (%d frames over 25%%), %.2f battle s\n", Name, Was.WorstStep, Was.Steps, Was.AfterMeet, Now.WorstStep, Now.Steps, Now.AfterMeet);
			Judge(Was.WorstStep >= 19.0, "%s: as it was the clock steps twentyfold in one frame at the meeting (%.1fx): the skip found", Name, Was.WorstStep);
			// (no frame more than twentyfold in TwentyfoldS: at most 20^(0.1 / 1) = 1.35 on the longest frame, 1.051 at 60)
			const double Most = std::exp(std::log(20.0) * (Mac ? 0.1 : 1.0 / 60.0) / AirDesk::PaceEase::TwentyfoldS) * 1.0001;
			Judge(Now.WorstStep <= Most && Now.Steps <= (Mac ? 6 : 0), "%s: eased, no frame changes the pace by more than %.3fx (%.3fx; %d frames over 25%%)", Name, Most, Now.WorstStep, Now.Steps);
			Judge(Now.AfterMeet <= 3.5 && Now.AfterMeet >= Was.AfterMeet, "%s: the ease's cost, %.2f battle s in the real second after the meeting (at most 3.5; x1 alone %.2f)", Name, Now.AfterMeet, Was.AfterMeet);
		}
		// A hold (Space, a question) stops the clock at once, and coming off it takes the asked pace at once.
		const std::vector<double> Frames = Frames60(30.0);
		AirDesk::Clock Clock;
		AirDesk::PaceEase Ease;
		AirFeed::Top Head;
		Head.Contact = 1.0;
		std::string Tag;
		double First = -1.0, Held = -1.0, After = -1.0;
		for (int F = 0; F < 120; ++F)
		{
			Clock.Speed = F >= 40 && F < 80 ? 0.0 : 1.0;
			const double Run = Ease.Step(Clock.Step(1.0 / 60.0, Head, 2.0, Tag), 1.0 / 60.0);
			if (F == 10) First = Run;
			if (F == 40) Held = Run;
			if (F == 80) After = Run;
		}
		Judge(Held == 0.0 && std::fabs(After - First) < 1e-12, "a hold stops the eased clock on its frame (%.4f) and it runs at once after (%.6f, as before it %.6f)", Held, After, First);
		// The row off: PaceEase is not called, Clock::Step is what it was (no state of its own changed).
		const PaceRun A = RunClock(Frames, 8.0, 20.0, false), B = RunClock(Frames, 8.0, 20.0, false);
		Judge(A.Battle == B.Battle && A.WorstStep == B.WorstStep, "the row off runs the clock as it was (%.6f battle s both ways)", A.Battle);
	}

	// ---- The chase view (flyFollowKeep) ----

	AirShow::PlaneOut Plane(int Key, int Group, int Side, bool bFighter, double X, double Y = 0.0)
	{
		AirShow::PlaneOut P;
		P.Key = Key;
		P.Group = Group;
		P.Side = Side;
		P.bFighter = bFighter;
		P.At = AirShow::Vec(X, Y, 5000.0);
		P.Span = 11.0;
		P.Model = bFighter ? "Spitfire" : "He111";
		return P;
	}

	// The close view's next aircraft as AimEye chose it before the row (AirBattle.cpp, the close view's bLost || bStale ||
	// bBall block): the next of the squadron along its line if it stands clear, else, unless the squadron has none left,
	// any aircraft of his side the fight offers (ChooseRide over those clear), the squadron's plate unchanged.
	struct OldRide
	{
		int Plane = -1, RideGroup = -1;
	};
	OldRide OldNext(const std::vector<AirShow::PlaneOut>& Out, int RideGroup, int Current, bool bLost, const std::vector<int>& Unclear, int MySide)
	{
		OldRide R;
		R.RideGroup = RideGroup;
		auto Clear = [&Unclear](const AirShow::PlaneOut& P) { return std::find(Unclear.begin(), Unclear.end(), P.Key) == Unclear.end(); };
		const int Key = AirDesk::RideStep(Out, RideGroup, Current, 1);
		const AirShow::PlaneOut* Then = nullptr;
		for (const AirShow::PlaneOut& P : Out) if (P.Key == Key) Then = &P;
		if (Key >= 0 && Key != Current && (!Then || Clear(*Then)))
		{
			R.Plane = Key;
			return R;
		}
		if (Key < 0) R.RideGroup = -1;
		std::vector<AirShow::PlaneOut> Ours;
		for (const AirShow::PlaneOut& P : Out) if (P.Side == MySide && Clear(P)) Ours.push_back(P);
		R.Plane = AirDesk::ChooseRide(Ours, Out, AirShow::Vec(0.0, 0.0, 5000.0), bLost ? -1 : Current).Plane;
		return R;
	}

	int GroupOf(const std::vector<AirShow::PlaneOut>& Out, int Key)
	{
		for (const AirShow::PlaneOut& P : Out) if (P.Key == Key) return P.Group;
		return -1;
	}

	void TestRide()
	{
		std::printf("== the chase view keeps to the squadron chosen (flyFollowKeep)\n");
		// His squadron 7 (keys 1 to 4), his squadron 8 (keys 11 to 14) 2 km off, firing on a bomber.
		std::vector<AirShow::PlaneOut> Out;
		for (int K = 1; K <= 4; ++K) Out.push_back(Plane(K, 7, 0, true, K * 30.0));
		for (int K = 11; K <= 14; ++K)
		{
			AirShow::PlaneOut P = Plane(K, 8, 0, true, 2000.0 + K * 30.0);
			P.Task = "attacking";
			P.Target = 21;
			P.bFiring = true;
			Out.push_back(P);
		}
		Out.push_back(Plane(21, 30, 1, false, 2600.0));
		// 1. Riding 2, a ball flashes by it and by 3, the next: as it was, the view left for squadron 8.
		{
			const OldRide Was = OldNext(Out, 7, 2, false, { 2, 3 }, 0);
			const AirDesk::RideKept Now = AirDesk::KeepRide(Out, 7, 2, false, { 2, 3 });
			Judge(GroupOf(Out, Was.Plane) == 8 && Was.RideGroup == 7, "as it was, a ball by the next of the squadron sent the view to another squadron (aircraft %d of squadron %d, the plate still squadron %d): the jump found",
				Was.Plane, GroupOf(Out, Was.Plane), Was.RideGroup);
			Judge(Now.Plane == 4 && !Now.bStay, "kept: the next clear one of the squadron, aircraft %d (4)", Now.Plane);
		}
		// 2. Riding 2, the whole squadron inside the ball's reach: kept on 2, the eye off the ball.
		{
			const OldRide Was = OldNext(Out, 7, 2, false, { 1, 2, 3, 4 }, 0);
			const AirDesk::RideKept Now = AirDesk::KeepRide(Out, 7, 2, false, { 1, 2, 3, 4 });
			Judge(GroupOf(Out, Was.Plane) == 8, "as it was, a ball over the whole squadron sent the view to squadron %d", GroupOf(Out, Was.Plane));
			Judge(Now.Plane == 2 && Now.bStay, "kept: the one ridden stays (%d), the eye stood off the ball", Now.Plane);
		}
		// 3. The squadron's last aircraft cut from (a ball by it, the rest down).
		{
			std::vector<AirShow::PlaneOut> Last = Out;
			for (AirShow::PlaneOut& P : Last) if (P.Group == 7 && P.Key != 3) P.bFalling = true;
			const OldRide Was = OldNext(Last, 7, 3, false, { 3 }, 0);
			const AirDesk::RideKept Now = AirDesk::KeepRide(Last, 7, 3, false, { 3 });
			Judge(GroupOf(Last, Was.Plane) == 8, "as it was, the squadron's last aircraft cut from left it for squadron %d", GroupOf(Last, Was.Plane));
			Judge(Now.Plane == 3 && Now.bStay, "kept: on its last aircraft (%d)", Now.Plane);
		}
		// 4. Riding 2 as it goes down, the rest inside a ball: the next all the same, never another squadron.
		{
			std::vector<AirShow::PlaneOut> Down = Out;
			for (AirShow::PlaneOut& P : Down) if (P.Key == 2) P.bFalling = true;
			const AirDesk::RideKept Now = AirDesk::KeepRide(Down, 7, 2, true, { 1, 3, 4 });
			Judge(Now.Plane == 3 && !Now.bStay, "kept: the one ridden down and the rest by a ball, the next of the squadron all the same (%d)", Now.Plane);
		}
		// 5. Wiped out: KeepRide says so; the nearest of the same side and kind is named.
		{
			std::vector<AirShow::PlaneOut> Gone = Out;
			for (AirShow::PlaneOut& P : Gone) if (P.Group == 7) P.bFalling = true;
			const AirDesk::RideKept Now = AirDesk::KeepRide(Gone, 7, 2, true, {});
			const AirDesk::Nearest Next = AirDesk::NearestSquadron(Gone, 0, true, 7, AirShow::Vec(60.0, 0.0, 5000.0));
			Judge(Now.Plane < 0 && Next.Group == 8 && Next.Plane == 11, "the squadron wiped out: none to keep (%d), the nearest of his fighters' squadrons next (%d, aircraft %d)", Now.Plane, Next.Group, Next.Plane);
			const AirDesk::Nearest Bomber = AirDesk::NearestSquadron(Gone, 1, true, -1, AirShow::Vec());
			Judge(Bomber.Group == 30, "with none of the kind, the nearest of the side (%d)", Bomber.Group);
			const std::string Words = AirDesk::GoneWords("No. 92 Squadron", "No. 222 Squadron");
			Judge(Words == "No. 92 Squadron has no aircraft left in the air. Now following No. 222 Squadron.", "its words: \"%s\"", Words.c_str());
			Judge(AirDesk::GoneWords("", "") == "That squadron has no aircraft left in the air. The view follows the fight.", "and with none: \"%s\"", AirDesk::GoneWords("", "").c_str());
		}
		// 6. Nothing lost, all clear: the same aircraft as RideStep's next (the row on changes nothing a step would not).
		{
			const AirDesk::RideKept Now = AirDesk::KeepRide(Out, 7, 4, true, {});
			Judge(Now.Plane == AirDesk::RideStep(Out, 7, 4, 1) && Now.Plane == 1, "with none by a ball, the next along the line going round, as RideStep's (%d)", Now.Plane);
		}
	}

	// On every recording, played as the scene plays it at 30 frames a second: each squadron that goes wholly down while
	// it is up, a silent switch of the old chase view (it took the fight again without a word) and a line the new one
	// says; and how many of its aircraft go down one after another (each a cut to the next along its line).
	void TestRecordingsRide(const std::vector<std::string>& Paths)
	{
		std::printf("== squadrons wiped out under a rider, by recording\n");
		for (const std::string& Path : Paths)
		{
			AirFeed::Recording Rec;
			if (!Read(Path, Rec)) { Judge(false, "%s read", Path.c_str()); continue; }
			AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
			AirFeed::Apply(Rec.Board, Show);
			Show.SetSmooth(true);
			size_t Taken = 0;
			std::map<int, int> MostUp, Falls;
			std::set<int> Wiped;
			std::map<int, int> UpBefore;
			const double End = Rec.Views.back().Head.T;
			for (double T = Rec.Views.front().Head.T; T <= End; T += 1.0 / 30.0 / std::max(0.1, Rec.Board.Scale))
			{
				while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9)
				{
					const AirFeed::Frame& F = Rec.Views[Taken++];
					Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
				}
				Show.Advance(T);
				std::map<int, int> Up;
				for (const AirShow::PlaneOut& P : Show.Planes()) if (P.bShown && !P.bFalling && !P.bOnGround) Up[P.Group] += 1;
				for (const auto& Pair : UpBefore)
				{
					const int Now = Up.count(Pair.first) ? Up[Pair.first] : 0;
					if (Now < Pair.second) Falls[Pair.first] += Pair.second - Now;
					if (Now == 0 && Pair.second > 0) Wiped.insert(Pair.first);
				}
				for (const auto& Pair : Up) MostUp[Pair.first] = std::max(MostUp[Pair.first], Pair.second);
				UpBefore = Up;
			}
			int AllFalls = 0;
			for (const auto& Pair : Falls) AllFalls += Pair.second;
			std::printf("  %s: %zu squadrons up, %zu of them gone wholly from the air before the end (each a silent switch as it was, a line now); %d aircraft lost or landed one after another\n",
				Base(Path).c_str(), MostUp.size(), Wiped.size(), AllFalls);
		}
	}

	// ---- A fighter stood still in the air (flyNoStall) ----

	// Each recording played as the scene plays it at 60 frames a second, the views a battle second ahead: the frames on
	// which an aircraft drawn flying (shown, not falling, not on the ground) did not move at all while the air clock ran,
	// with the row off (AirShow::Show as it was) and on (SetNoStall).
	int Stalls(const AirFeed::Recording& Rec, bool bOn, double From, double To, std::string& First)
	{
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetNoStall(bOn);
		size_t Taken = 0;
		std::map<int, AirShow::Vec> Was;
		double AirWas = -1.0;
		int Count = 0;
		const double End = std::min(To, Rec.Views.back().Head.T);
		for (double T = std::max(From, Rec.Views.front().Head.T); T <= End; T += 1.0 / 60.0 / std::max(0.1, Rec.Board.Scale))
		{
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9)
			{
				const AirFeed::Frame& F = Rec.Views[Taken++];
				Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			}
			Show.Advance(T);
			const double AirNow = Show.AirNow();
			std::map<int, AirShow::Vec> Now;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (!P.bShown || P.bFalling || P.bOnGround) continue;
				Now[P.Key] = P.At;
				const auto Before = Was.find(P.Key);
				if (AirWas >= 0.0 && AirNow > AirWas + 1e-9 && Before != Was.end() && Before->second.X == P.At.X && Before->second.Y == P.At.Y && Before->second.Z == P.At.Z)
				{
					if (Count++ == 0)
					{
						char Line[160];
						std::snprintf(Line, sizeof Line, "%s %d at %.1f battle s, %s", P.Model.c_str(), P.Key, T, P.Task.empty() ? "between tasks" : P.Task.c_str());
						First = Line;
					}
				}
			}
			Was.swap(Now);
			AirWas = AirNow;
		}
		return Count;
	}

	void TestStalls(const std::string& RaidPath, const std::vector<std::string>& Paths)
	{
		std::printf("== no fighter stops in the air (flyNoStall): frames an aircraft drawn flying stood still while the air clock ran, 60 frames a second\n");
		std::vector<std::string> All = Paths;
		All.push_back(RaidPath);
		int Off = 0, On = 0;
		for (const std::string& Path : All)
		{
			AirFeed::Recording Rec;
			if (!Read(Path, Rec)) { Judge(false, "%s read", Path.c_str()); continue; }
			std::string FirstOff, FirstOn;
			const int A = Stalls(Rec, false, -1e9, 1e9, FirstOff), B = Stalls(Rec, true, -1e9, 1e9, FirstOn);
			std::printf("  %s: %d as it was%s%s; %d with the row on%s%s\n", Base(Path).c_str(), A, A ? ", the first " : "", FirstOff.c_str(), B, B ? ", the first " : "", FirstOn.c_str());
			Off += A;
			On += B;
		}
		Judge(Off > 0, "as it was, %d frames on which a fighter stood still in the air (his target gone on his firing run, the break set and nothing flown): the skip found", Off);
		Judge(On == 0, "with the row on, none (%d)", On);
	}

	// ---- The flyover's climb (flyClimbShot) ----

	struct Picture
	{
		AirShow::Vec Eye, Fw, Rt, Upv;
		double Focal = 1.0;
		bool Of(const AirShow::Vec& At, double& X, double& Y, double& Depth) const
		{
			const AirShow::Vec D = At - Eye;
			Depth = D.Dot(Fw);
			if (Depth <= 1.0) return false;
			X = 1440.5 + Focal * D.Dot(Rt) / Depth;
			Y = 893.0 - Focal * D.Dot(Upv) / Depth;
			return true;
		}
	};
	Picture PictureOf(const AirDesk::Flyover::Shot& Shot)
	{
		Picture P;
		P.Eye = Shot.Eye;
		P.Fw = (Shot.Look - Shot.Eye).Unit();
		P.Rt = AirShow::Vec(P.Fw.Y, -P.Fw.X, 0.0).Unit();
		P.Upv = AirShow::Vec(P.Rt.Y * P.Fw.Z - P.Rt.Z * P.Fw.Y, P.Rt.Z * P.Fw.X - P.Rt.X * P.Fw.Z, P.Rt.X * P.Fw.Y - P.Rt.Y * P.Fw.X);
		P.Focal = 1440.5 / std::tan(AirDesk::Flyover::Lens * 0.5 * 3.14159265358979 / 180.0);
		return P;
	}

	/** How far the eye stands off an aircraft's wing plane, degrees (0: its wings edge on, a line). */
	double WingSeen(const AirShow::PlaneOut& P, const AirShow::Vec& Eye)
	{
		const double H = P.Heading * 3.14159265358979 / 180.0, Climb = P.Pitch * 3.14159265358979 / 180.0;
		const AirShow::Vec Fw(std::sin(H) * std::cos(Climb), std::cos(H) * std::cos(Climb), std::sin(Climb));
		const AirShow::Vec Rt(std::cos(H), -std::sin(H), 0.0);
		const AirShow::Vec Normal(Rt.Y * Fw.Z - Rt.Z * Fw.Y, Rt.Z * Fw.X - Rt.X * Fw.Z, Rt.X * Fw.Y - Rt.Y * Fw.X);
		return std::asin(std::min(1.0, std::fabs((Eye - P.At).Unit().Dot(Normal.Unit())))) * 180.0 / 3.14159265358979;
	}

	/** (AIR_CAMERA_PICTURES=<folder>) The climb's shot at one moment as a line drawing, the film's 2881 px frame with its
	 * bars: each aircraft its wings, fuselage and tailplane projected through the shot's lens; the sky over the horizon,
	 * the cloud's tops under it. For the notes and the art director: the framing, not the look. */
	void ClimbPicture(const std::string& File, const AirDesk::Flyover::Shot& Shot, const std::vector<AirShow::PlaneOut>& Now, const std::string& Caption)
	{
		const Picture Pic = PictureOf(Shot);
		std::FILE* Out = std::fopen(File.c_str(), "w");
		if (!Out) return;
		std::fprintf(Out, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"2881\" height=\"1786\" viewBox=\"0 0 2881 1786\">\n");
		// (the horizon: a level point far ahead at the eye's height)
		AirShow::Vec Flat(Pic.Fw.X, Pic.Fw.Y, 0.0);
		Flat = Flat.Unit();
		double HX = 0.0, HY = 893.0, HD = 0.0;
		Pic.Of(Shot.Eye + Flat * 1.0e6, HX, HY, HD);
		HY = std::clamp(HY, 0.0, 1786.0);
		std::fprintf(Out, "<rect x=\"0\" y=\"0\" width=\"2881\" height=\"%.1f\" fill=\"#9cc3e6\"/>\n", HY);
		std::fprintf(Out, "<rect x=\"0\" y=\"%.1f\" width=\"2881\" height=\"%.1f\" fill=\"#e4e6ea\"/>\n", HY, 1786.0 - HY);
		for (const AirShow::PlaneOut& P : Now)
		{
			const double H = P.Heading * 3.14159265358979 / 180.0, Climb = P.Pitch * 3.14159265358979 / 180.0;
			const AirShow::Vec Fw(std::sin(H) * std::cos(Climb), std::cos(H) * std::cos(Climb), std::sin(Climb));
			const AirShow::Vec Rt(std::cos(H), -std::sin(H), 0.0);
			const double Half = P.Span * 0.5, Long = P.Span * 0.41;
			const AirShow::Vec Lines[3][2] = { { P.At - Rt * Half, P.At + Rt * Half }, { P.At + Fw * Long, P.At - Fw * Long },
				{ P.At - Fw * Long - Rt * (Half * 0.3), P.At - Fw * Long + Rt * (Half * 0.3) } };
			for (const auto& L : Lines)
			{
				double X0 = 0.0, Y0 = 0.0, X1 = 0.0, Y1 = 0.0, D0 = 0.0, D1 = 0.0;
				if (!Pic.Of(L[0], X0, Y0, D0) || !Pic.Of(L[1], X1, Y1, D1)) continue;
				std::fprintf(Out, "<line x1=\"%.1f\" y1=\"%.1f\" x2=\"%.1f\" y2=\"%.1f\" stroke=\"#2b2f33\" stroke-width=\"%.1f\" stroke-linecap=\"round\"/>\n",
					X0, Y0, X1, Y1, std::clamp(0.12 * P.Span * Pic.Focal / std::max(D0, 1.0), 2.0, 14.0));
			}
		}
		std::fprintf(Out, "<rect x=\"0\" y=\"0\" width=\"2881\" height=\"195\" fill=\"#000\"/>\n<rect x=\"0\" y=\"1591\" width=\"2881\" height=\"195\" fill=\"#000\"/>\n");
		std::fprintf(Out, "<text x=\"1440\" y=\"1700\" fill=\"#ddd\" font-family=\"sans-serif\" font-size=\"44\" text-anchor=\"middle\">%s</text>\n</svg>\n", Caption.c_str());
		std::fclose(Out);
	}

	void TestClimb(const std::string& RaidPath, const std::vector<std::string>& Paths)
	{
		std::printf("== the flyover's climb (flyClimbShot)\n");
		// The set pieces. A guard seen in the air (Midway's): the opening as it was, row on or off. The defence standing
		// on its fields (Bremen's, Pearl Harbor's): no climb, and since 23 December the scramble's shot in its place
		// (TestScramble flies it).
		for (const std::string& Path : Paths)
		{
			AirFeed::Recording Rec;
			if (!Read(Path, Rec)) { Judge(false, "%s read", Path.c_str()); continue; }
			AirShow::Show Fly(Rec.Seed ? Rec.Seed : 238);
			AirFeed::Apply(Rec.Board, Fly);
			Fly.Take(Rec.Views[0].Head.T, Rec.Views[0].Groups, Rec.Views[0].Events, Rec.Views[0].Ships);
			if (Rec.Views.size() > 1) Fly.Take(Rec.Views[1].Head.T, Rec.Views[1].Groups, Rec.Views[1].Events, Rec.Views[1].Ships);
			Fly.Advance(Rec.Views[0].Head.T);
			AirDesk::Flyover Off, On;
			const bool bOff = Off.Begin(Fly.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, Rec.Board.PlaceKind == "harbour");
			On.Begin(Fly.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, Rec.Board.PlaceKind == "harbour");
			const bool bClimb = On.BeginClimb(Rec.Board, Fly.Groups(), Fly.Ground);
			int Waiting = 0, Up = 0, OnField = 0;
			for (const AirFeed::Sky::Start& S : Rec.Board.Starts) (S.bWait ? Waiting : Up) += 1;
			for (const auto& Pair : Fly.Groups()) OnField += Pair.second.Side == 1 && Pair.second.bFighter && Pair.second.Job == "wait" ? 1 : 0;
			if (On.GuardGroup() >= 0 || OnField == 0)
			{
				Judge(bOff && !bClimb && !On.Scrambling() && On.Length() == Off.Length(), "%s: no climb, the opening as it was (%.1f s both ways; guard %d; starts %d waiting, %d up)",
					Base(Path).c_str(), On.Length(), On.GuardGroup(), Waiting, Up);
			}
			else
			{
				Judge(bOff && bClimb && On.Scrambling() && On.Length() == Off.Length() + AirDesk::Flyover::ClimbLong && On.Length() <= 14.0,
					"%s: its defence on the ground (%d fighter groups on their fields; starts %d waiting, %d up): no climb, the scramble's shot (%.1f s of shots, %.1f as it was)",
					Base(Path).c_str(), OnField, Waiting, Up, On.Length(), Off.Length());
			}
		}
		// The campaign raid: Hampshire's board, the raider's groups as his view holds them before the defence is seen.
		AirFeed::Recording Rec;
		if (!Read(RaidPath, Rec)) { Judge(false, "%s read", RaidPath.c_str()); return; }
		std::vector<AirShow::Group> Raiders;
		for (const AirShow::Group& G : Rec.Views[0].Groups) if (G.Side == 0) Raiders.push_back(G);
		AirShow::Show Fly(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Fly);
		const double T0 = Rec.Views[0].Head.T;
		Fly.Take(T0, Raiders, {}, {});
		Fly.Take(T0 + 1.0, Raiders, {}, {});
		Fly.Advance(T0);
		AirDesk::Flyover Off, On;
		Off.Begin(Fly.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, false);
		On.Begin(Fly.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, false);
		const bool bClimb = On.BeginClimb(Rec.Board, Fly.Groups());
		Judge(Off.GuardGroup() < 0 && Off.Length() == AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong,
			"the campaign raid as it was: no guard seen, the raid and the target only (%.1f s): the missing fighters found", Off.Length());
		Judge(bClimb && On.Length() == Off.Length() + AirDesk::Flyover::ClimbLong && On.Length() <= 14.0, "the row on: the climb's shot after the target (%.1f s of shots, at most 14)", On.Length());
		const std::vector<AirShow::PlaneOut> AtStart = On.Climbers(AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong);
		Judge(AtStart.size() == 12 && !AtStart.empty() && AtStart[0].Model == "Spitfire" && AtStart[0].Nation == "UK", "its squadron: %zu %s of %s (the board's defender's fighter; in fours, April 1942)",
			AtStart.size(), AtStart.empty() ? "" : AtStart[0].Model.c_str(), AtStart.empty() ? "" : AtStart[0].Nation.c_str());
		Judge(On.Climbers(AirDesk::Flyover::RaidLong).empty() && On.Climbers(On.Length()).empty(), "drawn in its own shot only");
		// Its slots apart: no two nearer than 1.2 spans.
		double Closest = 1e9;
		for (size_t A = 0; A < AtStart.size(); ++A)
			for (size_t B = A + 1; B < AtStart.size(); ++B) Closest = std::min(Closest, (AtStart[A].At - AtStart[B].At).Length());
		const double Span = AtStart.empty() ? 11.0 : AtStart[0].Span;
		Judge(Closest >= 1.2 * Span, "its aircraft %.1f m apart at the closest (%.1f spans; at least 1.2)", Closest, Closest / Span);
		// Through the shot at 30 frames a second: every aircraft in the picture between the bars (a second in and on),
		// none within 40 m of the eye, the eye over 60 m, never jumping, the squadron climbing.
		const double From = AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong;
		int Outside = 0, Frames = 0, Near = 0, Jumps = 0, Low = 0;
		double Widest = 0.0, Narrowest = 1e9, ClimbedM = 0.0, Flattest = 90.0;
		AirShow::Vec LastEye;
		bool bLast = false;
		for (double RT = From; RT < On.Length(); RT += 1.0 / 30.0)
		{
			const AirDesk::Flyover::Shot Shot = On.At(RT, Fly.Groups(), Fly.Planes());
			if (Shot.Index != 3) { Judge(false, "the climb's shot at %.2f s (index %d)", RT, Shot.Index); break; }
			if (bLast && (Shot.Eye - LastEye).Length() > 250.0 / 30.0) ++Jumps;
			LastEye = Shot.Eye;
			bLast = true;
			Low += Shot.Eye.Z < 60.0 ? 1 : 0;
			const Picture Pic = PictureOf(Shot);
			const std::vector<AirShow::PlaneOut> Now = On.Climbers(RT);
			if (const char* Folder = std::getenv("AIR_CAMERA_PICTURES"))
			{
				for (const double At : { 1.0, 3.0 })
				{
					if (std::fabs(RT - From - At) < 0.5 / 30.0)
					{
						char Name[64], Words[200];
						std::snprintf(Name, sizeof Name, "/climb-shot-%.0fs.svg", At);
						std::snprintf(Words, sizeof Words, "flyClimbShot: %zu %s of %s climbing toward the raid, %.0f s into the shot (eye %.0f m up)",
							Now.size(), Now.empty() ? "" : Now[0].Model.c_str(), Now.empty() ? "" : Now[0].Nation.c_str(), At, Shot.Eye.Z);
						ClimbPicture(std::string(Folder) + Name, Shot, Now, Words);
					}
				}
			}
			if (!Now.empty() && !AtStart.empty()) ClimbedM = Now[0].At.Z - AtStart[0].At.Z;
			++Frames;
			double Big = 0.0;
			for (const AirShow::PlaneOut& P : Now)
			{
				double X = 0.0, Y = 0.0, Depth = 0.0;
				Near += (P.At - Shot.Eye).Length() < 40.0 ? 1 : 0;
				Flattest = std::min(Flattest, WingSeen(P, Shot.Eye));
				const bool bIn = Pic.Of(P.At, X, Y, Depth) && X >= 0.0 && X <= 2881.0 && Y >= 195.0 && Y <= 1591.0;
				if (RT - From >= 1.0) Outside += bIn ? 0 : 1;
				if (Depth > 1.0) Big = std::max(Big, P.Span * Pic.Focal / Depth);
			}
			if (RT - From >= 1.0)
			{
				Widest = std::max(Widest, Big);
				Narrowest = std::min(Narrowest, Big);
			}
		}
		Judge(Outside == 0, "every aircraft in the picture between the film's bars from a second in (%d out over %d frames)", Outside, Frames);
		Judge(Near == 0 && Low == 0 && Jumps == 0, "the eye never within 40 m of one (%d), never under 60 m (%d), never jumping (%d)", Near, Low, Jumps);
		Judge(Narrowest >= 60.0 && Widest <= 200.0, "the nearest aircraft %.0f to %.0f px across in the 2881 px picture (60 to 200)", Narrowest, Widest);
		Judge(Flattest >= 10.0, "their wings seen, not their edges: the eye at least %.1f degrees off each wing's plane (10; from astern and under, 1 to 2)", Flattest);
		Judge(ClimbedM > 40.0, "the squadron climbs %.0f m in its %.1f s (%.0f m/s, the Spitfire V's 13.5 to 20)", ClimbedM, AirDesk::Flyover::ClimbLong, ClimbedM / AirDesk::Flyover::ClimbLong);
		std::printf("  the climb: from %.0f m (the cloud %0.f to %.0f m, %s), heading %.0f deg toward the raid\n", AtStart.empty() ? 0.0 : AtStart[0].At.Z, Rec.Board.Cloud.Base, Rec.Board.Cloud.Top,
			Rec.Board.Cloud.Word.c_str(), AtStart.empty() ? 0.0 : AtStart[0].Heading);
		// A defender's view (one of his groups seen): never.
		std::vector<AirShow::Group> Both = Raiders;
		AirShow::Group Own = Raiders.front();
		Own.Id = 999;
		Own.Side = 1;
		Own.bFighter = true;
		Own.Doing = AirShow::Act::Idle;
		Both.push_back(Own);
		AirShow::Show Def(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Def);
		Def.Take(T0, Both, {}, {});
		Def.Advance(T0);
		AirDesk::Flyover Defending;
		Defending.Begin(Def.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, false);
		const bool bDefending = Defending.BeginClimb(Rec.Board, Def.Groups());
		Judge(bDefending && Defending.Scrambling(), "a view that holds one of the defence's groups on its field (the defender's own): not the climb, the scramble from that field");
		// (and one of the defence's fighters seen in the air, too low to be the guard's shot: neither)
		Both.back().Doing = AirShow::Act::March;
		Both.back().Job = "patrol";
		Both.back().Alt = 120.0;
		AirShow::Show Skim(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Skim);
		Skim.Take(T0, Both, {}, {});
		Skim.Advance(T0);
		AirDesk::Flyover Seen;
		Seen.Begin(Skim.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, false);
		Judge(Seen.GuardGroup() < 0 && !Seen.BeginClimb(Rec.Board, Skim.Groups()), "a view that holds one of the defence's fighters in the air: neither the climb nor the scramble");
		// A cloud's base just over their band (4700 to 5600 m over Spitfires at 4500): they climb from 45 m under it,
		// and the eye stands under them the whole shot, never in the cloud, their wings still seen.
		AirFeed::Sky Clouded = Rec.Board;
		Clouded.Cloud.Base = 4700.0;
		Clouded.Cloud.Top = 5600.0;
		Clouded.Cloud.Cover = 0.6;
		AirDesk::Flyover Under;
		Under.Begin(Fly.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, false);
		const bool bUnderClimb = Under.BeginClimb(Clouded, Fly.Groups());
		const std::vector<AirShow::PlaneOut> UnderStart = Under.Climbers(From);
		double Highest = -1e9, UnderFlattest = 90.0;
		int UnderOut = 0, UnderJumps = 0;
		bool bUnderLast = false;
		AirShow::Vec UnderLastEye;
		for (double RT = From; bUnderClimb && RT < Under.Length(); RT += 1.0 / 30.0)
		{
			const AirDesk::Flyover::Shot Shot = Under.At(RT, Fly.Groups(), Fly.Planes());
			if (bUnderLast && (Shot.Eye - UnderLastEye).Length() > 250.0 / 30.0) ++UnderJumps;
			UnderLastEye = Shot.Eye;
			bUnderLast = true;
			Highest = std::max(Highest, Shot.Eye.Z);
			const Picture Pic = PictureOf(Shot);
			const std::vector<AirShow::PlaneOut> Now = Under.Climbers(RT);
			if (const char* Folder = std::getenv("AIR_CAMERA_PICTURES"); Folder && std::fabs(RT - From - 2.0) < 0.5 / 30.0)
			{
				char Words[200];
				std::snprintf(Words, sizeof Words, "flyClimbShot under a cloud's base at 4700 m: 2 s into the shot (eye %.0f m up, the lead at %.0f m)", Shot.Eye.Z, Now.empty() ? 0.0 : Now[0].At.Z);
				ClimbPicture(std::string(Folder) + "/climb-shot-under-cloud-2s.svg", Shot, Now, Words);
			}
			for (const AirShow::PlaneOut& P : Now)
			{
				double X = 0.0, Y = 0.0, Depth = 0.0;
				UnderFlattest = std::min(UnderFlattest, WingSeen(P, Shot.Eye));
				const bool bIn = Pic.Of(P.At, X, Y, Depth) && X >= 0.0 && X <= 2881.0 && Y >= 195.0 && Y <= 1591.0;
				if (RT - From >= 1.0) UnderOut += bIn ? 0 : 1;
			}
		}
		Judge(bUnderClimb && !UnderStart.empty() && std::fabs(UnderStart[0].At.Z - (4700.0 - AirDesk::Flyover::ClimbBelowCloud)) < 1.0,
			"under a cloud's base at 4700 m: the climb from just under it (%.0f m)", UnderStart.empty() ? 0.0 : UnderStart[0].At.Z);
		Judge(bUnderClimb && Highest <= 4700.0 - AirDesk::Flyover::ClimbUnderBase && UnderOut == 0 && UnderJumps == 0 && UnderFlattest >= 10.0,
			"and its eye under them, never in the cloud (at most %.0f m), every aircraft in the picture (%d out), never jumping (%d), their wings seen (%.1f degrees)",
			Highest, UnderOut, UnderJumps, UnderFlattest);
		// The formations by nation and year.
		const auto Count = [](const char* Nat, int Year, int Month) { return AirDesk::Flyover::FormationOf(Nat, Year, Month, 11.0).size(); };
		Judge(Count("UK", 1940, 7) == 12 && Count("UK", 1942, 3) == 12 && Count("GER", 1940, 7) == 12 && Count("JAP", 1942, 5) == 9 && Count("USA", 1943, 0) == 12,
			"the squadrons: Fighter Command 1940 four vics (12), 1942 three fours (12), a Staffel three Schwärme (12), a chutai three shotai (9), an American squadron three fours (12)");
		const std::vector<AirShow::Vec> Vics = AirDesk::Flyover::FormationOf("UK", 1940, 7, 11.0), Fours = AirDesk::Flyover::FormationOf("UK", 1942, 3, 11.0);
		Judge(Vics.size() == 12 && Fours.size() == 12 && Vics[1].X < 0.0 && Vics[2].X > 0.0 && Fours[3].X > Fours[2].X,
			"a vic's wingmen either side of their leader, a four's second pair out on its right");
	}

	// ---- The flyover's scramble (flyClimbShot where the defence waits on its fields; 23 December 2026) ----

	/** One scramble flown through its shot at 30 frames a second and judged. Ground: the flight core's (none: the sea). */
	void FlyScramble(const std::string& What, AirDesk::Flyover& On, const std::map<int, AirShow::Group>& Groups, const std::vector<AirShow::PlaneOut>& Planes,
		const std::function<double(double, double)>& Ground, size_t Wanted, const std::string& Model, const std::string& Nation, double CloudBase, const char* PictureName)
	{
		const double From = On.RaidEnds() + AirDesk::Flyover::TargetLong;
		const std::vector<AirShow::PlaneOut> AtStart = On.Climbers(From);
		Judge(On.Scrambling() && AtStart.size() == Wanted && !AtStart.empty() && AtStart[0].Model == Model && AtStart[0].Nation == Nation,
			"%s: the first squadron off its field, %zu %s of %s (%zu wanted)", What.c_str(), AtStart.size(), AtStart.empty() ? "" : AtStart[0].Model.c_str(),
			AtStart.empty() ? "" : AtStart[0].Nation.c_str(), Wanted);
		if (AtStart.empty()) return;
		Judge(On.Climbers(On.RaidEnds()).empty() && On.Climbers(From - 0.01).empty() && On.Climbers(On.Length()).empty(), "  drawn in its own shot only");
		const double Span = AtStart[0].Span;
		const auto Floor = [&Ground](const AirShow::Vec& At) { return Ground ? std::max(0.0, Ground(At.X, At.Y)) : 0.0; };
		int Frames = 0, Outside = 0, NearEye = 0, LowEye = 0, Jumps = 0, Sinking = 0, InCloud = 0;
		double Margin = 1e9;
		double Closest = 1e9, Lowest = 1e9, Biggest = 0.0, Smallest = 1e9, LeastOfAll = 1e9, RearFlattest = 90.0, Flattest = 90.0, LowestAtStart = 1e9, HighestAtStart = -1e9, Climbed = 0.0;
		for (const AirShow::PlaneOut& P : AtStart)
		{
			LowestAtStart = std::min(LowestAtStart, P.At.Z - Floor(P.At));
			HighestAtStart = std::max(HighestAtStart, P.At.Z - Floor(P.At));
		}
		std::vector<AirShow::PlaneOut> Before;
		AirShow::Vec LastEye;
		bool bLast = false;
		for (double RT = From; RT < On.Length(); RT += 1.0 / 30.0)
		{
			const AirDesk::Flyover::Shot Shot = On.At(RT, Groups, Planes);
			if (Shot.Index != 3) { Judge(false, "  the scramble's shot at %.2f s (index %d)", RT, Shot.Index); break; }
			if (bLast && (Shot.Eye - LastEye).Length() > 250.0 / 30.0) ++Jumps;
			LastEye = Shot.Eye;
			bLast = true;
			LowEye += Shot.Eye.Z < Floor(Shot.Eye) + 60.0 ? 1 : 0;
			InCloud += Shot.Eye.Z > CloudBase - AirDesk::Flyover::ClimbUnderBase + 1e-6 ? 1 : 0;
			const Picture Pic = PictureOf(Shot);
			const std::vector<AirShow::PlaneOut> Now = On.Climbers(RT);
			if (const char* Folder = std::getenv("AIR_CAMERA_PICTURES"); Folder && PictureName)
			{
				for (const double At : { 0.5, 3.0 })
				{
					if (std::fabs(RT - From - At) < 0.5 / 30.0)
					{
						char Name[96], Words[220];
						std::snprintf(Name, sizeof Name, "/scramble-shot-%s-%.1fs.svg", PictureName, At);
						std::snprintf(Words, sizeof Words, "flyClimbShot, the scramble: %zu %s of %s off their field, %.1f s into the shot (eye %.0f m over the ground)",
							Now.size(), Now.empty() ? "" : Now[0].Model.c_str(), Now.empty() ? "" : Now[0].Nation.c_str(), At, Shot.Eye.Z - Floor(Shot.Eye));
						ClimbPicture(std::string(Folder) + Name, Shot, Now, Words);
					}
				}
			}
			++Frames;
			double Big = 0.0, Small = 1e9;
			for (size_t A = 0; A < Now.size(); ++A)
			{
				const AirShow::PlaneOut& P = Now[A];
				for (size_t B = A + 1; B < Now.size(); ++B) Closest = std::min(Closest, (P.At - Now[B].At).Length());
				Lowest = std::min(Lowest, P.At.Z - Floor(P.At));
				if (A < Before.size() && P.At.Z < Before[A].At.Z - 1e-9) ++Sinking;
				NearEye += (P.At - Shot.Eye).Length() < 40.0 ? 1 : 0;
				double X = 0.0, Y = 0.0, Depth = 0.0;
				const bool bIn = Pic.Of(P.At, X, Y, Depth) && X >= 0.0 && X <= 2881.0 && Y >= 195.0 && Y <= 1591.0;
				Outside += bIn ? 0 : 1;
				if (bIn) Margin = std::min({ Margin, X, 2881.0 - X, Y - 195.0, 1591.0 - Y });
				if (Depth > 1.0)
				{
					Big = std::max(Big, P.Span * Pic.Focal / Depth);
					Small = std::min(Small, P.Span * Pic.Focal / Depth);
				}
				Flattest = std::min(Flattest, WingSeen(P, Shot.Eye));
				// (the last section, the nearest: the last aircraft made)
				if (A + 1 == Now.size() || A + 2 == Now.size()) RearFlattest = std::min(RearFlattest, WingSeen(P, Shot.Eye));
			}
			Biggest = std::max(Biggest, Big);
			Smallest = std::min(Smallest, Big);
			LeastOfAll = std::min(LeastOfAll, Small);
			if (!Now.empty()) Climbed = Now[0].At.Z - AtStart[0].At.Z;
			Before = Now;
		}
		Judge(Closest >= 1.2 * Span, "  its aircraft %.1f m apart at the closest (%.1f spans; at least 1.2)", Closest, Closest / Span);
		Judge(Lowest >= AirDesk::Flyover::ScrambleClear - 1e-6 && LowestAtStart <= 25.0 && Sinking == 0,
			"  off the ground, never on it: the lowest %.1f m over it as the shot begins and never under %.1f (%.0f; 25 or less to begin), none ever sinking (%d)",
			LowestAtStart, AirDesk::Flyover::ScrambleClear, Lowest, Sinking);
		Judge(AtStart.size() < 6 || HighestAtStart - LowestAtStart >= 50.0, "  a stream up from the field: its lead %.0f m over the last as the shot begins (50 or more with two sections or more)", HighestAtStart - LowestAtStart);
		Judge(Climbed >= 40.0, "  the lead climbs %.0f m in the shot's %.1f s (%.1f m/s; the climb's own %.0f)", Climbed, AirDesk::Flyover::ClimbLong, Climbed / AirDesk::Flyover::ClimbLong, AirDesk::Flyover::ClimbRate);
		Judge(Outside == 0 && Margin >= 60.0, "  every aircraft in the picture between the film's bars through the whole shot (%d out over %d frames), none nearer its edge or a bar than %.0f px (60)", Outside, Frames, Margin);
		Judge(NearEye == 0 && LowEye == 0 && Jumps == 0 && InCloud == 0, "  the eye never within 40 m of one (%d), never under 60 m over its ground (%d), never jumping (%d), never in the cloud (%d)", NearEye, LowEye, Jumps, InCloud);
		Judge(Smallest >= 150.0 && Biggest <= 280.0 && LeastOfAll >= 30.0, "  the nearest aircraft %.0f to %.0f px across in the 2881 px picture (150 to 280), the farthest never under %.0f (30)", Smallest, Biggest, LeastOfAll);
		Judge(RearFlattest >= 10.0 && Flattest >= 4.0, "  the nearest section's wings seen (the eye %.1f degrees off their plane; 10), none edge on (%.1f; 4)", RearFlattest, Flattest);
	}

	void TestScramble(const std::vector<std::string>& Paths)
	{
		std::printf("== the flyover's scramble (flyClimbShot where the defence waits on its fields)\n");
		// The climb-out every section flies: off the grass slow and flat, then the climb's own speed and rate.
		{
			double Along = 0.0, High = 0.0, Over = 0.0, Rise = 0.0, Was = -1.0, WasHigh = -1.0;
			bool bSmooth = true;
			for (double Tau = 0.0; Tau <= 20.0; Tau += 0.05)
			{
				AirDesk::Flyover::ScramblePath(Tau, Along, High, Over, Rise);
				bSmooth = bSmooth && Along > Was && High > WasHigh && (Was < 0.0 || (Along - Was <= 80.0 * 0.05 + 1e-6 && High - WasHigh <= 15.0 * 0.05 + 1e-6));
				Was = Along;
				WasHigh = High;
			}
			AirDesk::Flyover::ScramblePath(0.0, Along, High, Over, Rise);
			const double Off = Over, Flat = Rise;
			AirDesk::Flyover::ScramblePath(20.0, Along, High, Over, Rise);
			Judge(bSmooth && std::fabs(Off - AirDesk::Flyover::ScrambleOff) < 1e-9 && std::fabs(Flat - AirDesk::Flyover::ScrambleRise) < 1e-9
				&& std::fabs(std::hypot(Over, Rise) - AirDesk::Flyover::ClimbSpeed) < 1e-6 && std::fabs(Rise - AirDesk::Flyover::ClimbRate) < 1e-9,
				"the climb-out: off the grass at %.0f m/s and %.1f m/s up, ever on and up with no step, into the climb's own %.0f m/s and %.0f m/s up",
				Off, Flat, std::hypot(Over, Rise), Rise);
		}
		for (const std::string& Path : Paths)
		{
			AirFeed::Recording Rec;
			if (!Read(Path, Rec)) { Judge(false, "%s read", Path.c_str()); continue; }
			AirShow::Show Fly(Rec.Seed ? Rec.Seed : 238);
			AirFeed::Apply(Rec.Board, Fly);
			Fly.Take(Rec.Views[0].Head.T, Rec.Views[0].Groups, Rec.Views[0].Events, Rec.Views[0].Ships);
			if (Rec.Views.size() > 1) Fly.Take(Rec.Views[1].Head.T, Rec.Views[1].Groups, Rec.Views[1].Events, Rec.Views[1].Ships);
			Fly.Advance(Rec.Views[0].Head.T);
			const bool bHarbour = Rec.Board.PlaceKind == "harbour";
			const AirShow::Group* Biggest = nullptr;
			int Aircraft = 0;
			for (const auto& Pair : Fly.Groups())
			{
				const AirShow::Group& G = Pair.second;
				if (G.Side != 1 || !G.bFighter || G.Job != "wait") continue;
				Aircraft += std::max(G.N, G.Figures);
				if (!Biggest || std::max(G.N, G.Figures) > std::max(Biggest->N, Biggest->Figures)) Biggest = &G;
			}
			AirDesk::Flyover On;
			On.Begin(Fly.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, bHarbour);
			if (!Biggest || On.GuardGroup() >= 0)
			{
				Judge(!On.BeginClimb(Rec.Board, Fly.Groups(), Fly.Ground) || !On.Scrambling(), "%s: none of the defence on its fields, or its guard seen: no scramble", Base(Path).c_str());
				continue;
			}
			// The view as recorded (both sides seen, the set pieces' way): from the field of the biggest group standing
			// there, the way it faces, its own model.
			const bool bOn = On.BeginClimb(Rec.Board, Fly.Groups(), Fly.Ground);
			const bool bFours = AirDesk::Flyover::InFours(Biggest->Nation, Rec.Board.Year, Rec.Board.Month);
			const size_t Whole = AirDesk::Flyover::FormationOf(Biggest->Nation, Rec.Board.Year, Rec.Board.Month, 11.0).size();
			const size_t Per = bFours ? 4 : 3;
			const size_t Wanted = static_cast<size_t>(Aircraft) >= Whole ? Whole : static_cast<size_t>(Aircraft) >= Per ? static_cast<size_t>(Aircraft) / Per * Per : static_cast<size_t>(Aircraft);
			const std::string Tag = Base(Path).substr(0, Base(Path).find('.'));
			Judge(bOn, "%s: the scramble begun (the defence's %d fighters on their fields)", Base(Path).c_str(), Aircraft);
			FlyScramble(Base(Path) + ", the view as recorded", On, Fly.Groups(), Fly.Planes(), Fly.Ground, Wanted, Biggest->Model, Biggest->Nation, Rec.Board.Cloud.Cover != 0.0 ? Rec.Board.Cloud.Base : 1e9, Tag.c_str());
			{
				const std::vector<AirShow::PlaneOut> AtStart = On.Climbers(AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong);
				double Heading = Biggest->Face * 180.0 / 3.14159265358979;
				if (Heading < 0.0) Heading += 360.0;
				const double Field = AtStart.empty() ? -1.0 : std::hypot(AtStart[0].At.X - Biggest->X, AtStart[0].At.Y - Biggest->Y);
				Judge(!AtStart.empty() && std::fabs(AtStart[0].Heading - Heading) < 1e-6 && Field > AirDesk::Flyover::ScrambleRoll && Field < 1500.0,
					"  from its own field the way it will take off (heading %.0f, its facing; the lead %.0f m out from where the group stands)", AtStart.empty() ? 0.0 : AtStart[0].Heading, Field);
			}
			// The raider's view (a campaign raid: none of the defence in it): from the board's waiting start nearest the
			// target, toward the target, a whole squadron of the place's fighter.
			std::vector<AirShow::Group> Raiders;
			for (const AirShow::Group& G : Rec.Views[0].Groups) if (G.Side == 0) Raiders.push_back(G);
			bool bStart = false;
			for (const AirFeed::Sky::Start& S : Rec.Board.Starts) bStart = bStart || S.bWait;
			const auto Named = Rec.Board.Models.find(Rec.Board.DefNat + ":ftr");
			if (bStart && Named != Rec.Board.Models.end() && !Raiders.empty())
			{
				AirShow::Show Raid(Rec.Seed ? Rec.Seed : 238);
				AirFeed::Apply(Rec.Board, Raid);
				Raid.Take(Rec.Views[0].Head.T, Raiders, {}, {});
				Raid.Take(Rec.Views[0].Head.T + 1.0, Raiders, {}, {});
				Raid.Advance(Rec.Views[0].Head.T);
				AirDesk::Flyover Blind;
				Blind.Begin(Raid.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, bHarbour);
				const bool bBlind = Blind.BeginClimb(Rec.Board, Raid.Groups(), Raid.Ground);
				Judge(bBlind, "%s: the raider's view (none of the defence in it): the scramble from the board's waiting start", Base(Path).c_str());
				const size_t All = AirDesk::Flyover::FormationOf(Rec.Board.DefNat, Rec.Board.Year, Rec.Board.Month, 11.0).size();
				FlyScramble(Base(Path) + ", the raider's view", Blind, Raid.Groups(), Raid.Planes(), Raid.Ground, All, Named->second, Rec.Board.DefNat, Rec.Board.Cloud.Cover != 0.0 ? Rec.Board.Cloud.Base : 1e9, nullptr);
				const std::vector<AirShow::PlaneOut> AtStart = Blind.Climbers(AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong);
				const AirFeed::Sky::Start* Nearest = nullptr;
				for (const AirFeed::Sky::Start& S : Rec.Board.Starts)
				{
					if (S.bWait && (!Nearest || std::hypot(S.X - Rec.Board.TargetX, S.Y - Rec.Board.TargetY) < std::hypot(Nearest->X - Rec.Board.TargetX, Nearest->Y - Rec.Board.TargetY))) Nearest = &S;
				}
				double ToTarget = Nearest ? std::atan2(Rec.Board.TargetX - Nearest->X, Rec.Board.TargetY - Nearest->Y) * 180.0 / 3.14159265358979 : 0.0;
				if (ToTarget < 0.0) ToTarget += 360.0;
				Judge(!AtStart.empty() && Nearest && std::fabs(AtStart[0].Heading - ToTarget) < 1e-6, "  toward the target it defends (heading %.0f; the target bears %.0f from the field)", AtStart.empty() ? 0.0 : AtStart[0].Heading, ToTarget);
				// (never from the raid's own start: the board's starts are both sides', by corps; until 23 December a
				// corps' number was held against the view's groups' own numbers, and Bremen's defence was shown climbing
				// from amid the bombers, the raid's start being the only one that does not wait)
				double FromRaid = 1e18, FromField = 1e18;
				for (const AirShow::Group& G : Raiders) if (!AtStart.empty()) FromRaid = std::min(FromRaid, std::hypot(AtStart[0].At.X - G.X, AtStart[0].At.Y - G.Y));
				if (Nearest && !AtStart.empty()) FromField = std::hypot(AtStart[0].At.X - Nearest->X, AtStart[0].At.Y - Nearest->Y);
				Judge(!Blind.Climbers(AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong).empty() && FromRaid > 15000.0 && FromField < 1500.0 && AtStart[0].At.Z < 400.0,
					"  from the defence's field (%.0f m from it), never from the raid's own start (%.1f km from the nearest of the raid; the lead %.0f m up)", FromField, FromRaid / 1000.0, AtStart.empty() ? 0.0 : AtStart[0].At.Z);
				// (and with the raid's groups named by their corps, as the rules may one day send them: the same)
				{
					std::vector<AirShow::Group> Named2 = Raiders;
					int Next = 0;
					for (AirShow::Group& G : Named2)
					{
						// (the board's starts that do not wait and lie where the raid came on: its corps)
						for (const AirFeed::Sky::Start& S : Rec.Board.Starts)
						{
							if (!S.bWait && !S.bOver && std::hypot(S.X - G.X, S.Y - G.Y) < 6000.0 && Next-- <= 0) { G.Corps = S.Unit; break; }
						}
						Next = 1;
					}
					AirShow::Show ByCorps(Rec.Seed ? Rec.Seed : 238);
					AirFeed::Apply(Rec.Board, ByCorps);
					ByCorps.Take(Rec.Views[0].Head.T, Named2, {}, {});
					ByCorps.Advance(Rec.Views[0].Head.T);
					AirDesk::Flyover Corps;
					Corps.Begin(ByCorps.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, bHarbour);
					const bool bCorps = Corps.BeginClimb(Rec.Board, ByCorps.Groups(), ByCorps.Ground);
					const std::vector<AirShow::PlaneOut> Same = Corps.Climbers(AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong);
					Judge(bCorps && Corps.Scrambling() && !Same.empty() && !AtStart.empty() && (Same[0].At - AtStart[0].At).Length() < 1e-6, "  the raid's groups named by their corps: the same field, the same shot");
				}
			}
			// The defender's view, the raid not in sight yet (an enemy raid he defends against, row flyDefend: its first view
			// holds his own squadrons and no raider): what he defends, then the same squadron off the same field, and no
			// raid's shot. With his fighters up already: they in place of the scramble.
			{
				std::vector<AirShow::Group> Home;
				for (const AirShow::Group& G : Rec.Views[0].Groups) if (G.Side == 1) Home.push_back(G);
				AirShow::Show Own(Rec.Seed ? Rec.Seed : 238);
				AirFeed::Apply(Rec.Board, Own);
				Own.Take(Rec.Views[0].Head.T, Home, {}, {});
				Own.Take(Rec.Views[0].Head.T + 1.0, Home, {}, {});
				Own.Advance(Rec.Views[0].Head.T);
				AirDesk::Flyover Dark;
				const bool bNone = !Dark.Begin(Own.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, bHarbour) && Dark.Length() == AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong;
				const bool bHome = Dark.BeginHome(Own.Groups());
				Judge(bNone && bHome && Dark.RaidUnseen() && Dark.RaidGroup() < 0 && Dark.RaidEnds() == 0.0, "%s: his own view, the raid not in sight: no raid's film, the one of what he defends", Base(Path).c_str());
				Judge(Dark.BeginClimb(Rec.Board, Own.Groups(), Own.Ground) && Dark.Scrambling() && Dark.Length() == AirDesk::Flyover::TargetLong + AirDesk::Flyover::ClimbLong, "  the target's %.1f s and the scramble's %.1f s", AirDesk::Flyover::TargetLong, AirDesk::Flyover::ClimbLong);
				bool bTarget = true;
				double Least = 1e9, Aside = 0.0, Sprung = 0.0;
				AirShow::Vec Was;
				for (double RT = 0.0; RT < AirDesk::Flyover::TargetLong; RT += 1.0 / 30.0)
				{
					const AirDesk::Flyover::Shot Shot = Dark.At(RT, Own.Groups(), Own.Planes());
					bTarget = bTarget && Shot.Index == 1;
					Least = std::min(Least, Shot.Eye.Z - (Own.Ground ? std::max(0.0, Own.Ground(Shot.Eye.X, Shot.Eye.Y)) : 0.0));
					// (the target stays in the picture: how far it is from the look, in degrees)
					const AirShow::Vec Way = (Shot.Look - Shot.Eye).Unit(), To = (AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY, 0.0) - Shot.Eye).Unit();
					Aside = std::max(Aside, std::acos(std::clamp(Way.Dot(To), -1.0, 1.0)) * 180.0 / 3.14159265358979);
					if (RT > 0.0) Sprung = std::max(Sprung, (Shot.Eye - Was).Length());
					Was = Shot.Eye;
				}
				Judge(bTarget && Least > 100.0 && Aside < AirDesk::Flyover::Lens * 0.5 && Sprung < 20.0, "  from its first picture on what he defends, in the picture throughout (%.0f degrees off the middle at most), the eye %.0f m over the ground at the least", Aside, Least);
				FlyScramble(Base(Path) + ", his own view with the raid not in sight", Dark, Own.Groups(), Own.Planes(), Own.Ground, Wanted, Biggest->Model, Biggest->Nation, Rec.Board.Cloud.Cover != 0.0 ? Rec.Board.Cloud.Base : 1e9, nullptr);
				const double DarkFrom = AirDesk::Flyover::TargetLong, SeenFrom = AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong;
				const std::vector<AirShow::PlaneOut> A = Dark.Climbers(DarkFrom), B = On.Climbers(SeenFrom);
				Judge(!A.empty() && A.size() == B.size() && (A[0].At - B[0].At).Length() < 1e-6, "  the same aircraft off the same field as with the raid seen");
				AirDesk::Flyover Seen;
				Judge(Seen.Begin(Fly.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, bHarbour) && !Seen.BeginHome(Fly.Groups()) && !Seen.RaidUnseen(), "  the raid in sight: never this film");
				std::map<int, AirShow::Group> Up = Own.Groups();
				AirShow::Group& Aloft = Up.at(Biggest->Id);
				Aloft.Doing = AirShow::Act::March;
				Aloft.Alt = 5000.0;
				Aloft.Job = "patrol";
				AirDesk::Flyover Guarded;
				Guarded.Begin(Up, Rec.Board.TargetX, Rec.Board.TargetY, bHarbour);
				Judge(Guarded.BeginHome(Up) && Guarded.GuardGroup() == Biggest->Id && !Guarded.BeginClimb(Rec.Board, Up, Own.Ground) && Guarded.Length() == AirDesk::Flyover::TargetLong + AirDesk::Flyover::GuardLong,
					"  his fighters up already: they are the second shot, and no scramble");
				std::map<int, AirShow::Group> None;
				Judge(!Guarded.BeginHome(None), "  none of his fighters there: no film");
			}
			// A few fighters only: no more aircraft than the defence has, whole sections (two aircraft: those two).
			for (const int Few : { 2, 7 })
			{
				std::vector<AirShow::Group> Thin;
				bool bOne = false;
				for (const AirShow::Group& G : Rec.Views[0].Groups)
				{
					if (G.Side == 1 && G.bFighter)
					{
						if (bOne) continue;
						bOne = true;
						AirShow::Group One = G;
						One.N = Few;
						One.Figures = std::min(One.Figures, Few);
						Thin.push_back(One);
					}
					else
					{
						Thin.push_back(G);
					}
				}
				AirShow::Show Small(Rec.Seed ? Rec.Seed : 238);
				AirFeed::Apply(Rec.Board, Small);
				Small.Take(Rec.Views[0].Head.T, Thin, {}, {});
				Small.Advance(Rec.Views[0].Head.T);
				AirDesk::Flyover Fewer;
				Fewer.Begin(Small.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, bHarbour);
				const bool bFewer = Fewer.BeginClimb(Rec.Board, Small.Groups(), Small.Ground);
				const size_t Shown = Fewer.Climbers(AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong).size();
				const size_t Should = static_cast<size_t>(Few) >= Per ? static_cast<size_t>(Few) / Per * Per : static_cast<size_t>(Few);
				Judge(bFewer && Shown == Should, "  a defence of %d fighters: %zu of them shown (%zu: whole sections of %zu, never more than it has)", Few, Shown, Should, Per);
			}
			// Rising ground ahead of the field and a cloud's base low over it: no aircraft nearer the ground than
			// ScrambleClear, the eye over its own ground and under the cloud.
			{
				const double FX = Biggest->X, FY = Biggest->Y, Face = Biggest->Face;
				const std::function<double(double, double)> Hill = [FX, FY, Face](double X, double Y)
				{
					const double Along = (X - FX) * std::sin(Face) + (Y - FY) * std::cos(Face);
					return 30.0 + std::clamp((Along - 300.0) * 0.12, 0.0, 140.0);
				};
				AirFeed::Sky Low = Rec.Board;
				Low.Cloud.Base = 260.0;
				Low.Cloud.Top = 900.0;
				Low.Cloud.Cover = 0.8;
				AirDesk::Flyover Hilly;
				Hilly.Begin(Fly.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, bHarbour);
				const bool bHilly = Hilly.BeginClimb(Low, Fly.Groups(), Hill);
				Judge(bHilly, "%s: over rising ground (a 140 m rise ahead of the field) and under a cloud's base at 260 m", Base(Path).c_str());
				const double From = AirDesk::Flyover::RaidLong + AirDesk::Flyover::TargetLong;
				int Buried = 0, EyeLow = 0, EyeCloud = 0, Jumps = 0;
				AirShow::Vec LastEye;
				bool bLast = false;
				for (double RT = From; bHilly && RT < Hilly.Length(); RT += 1.0 / 30.0)
				{
					const AirDesk::Flyover::Shot Shot = Hilly.At(RT, Fly.Groups(), Fly.Planes());
					if (bLast && (Shot.Eye - LastEye).Length() > 250.0 / 30.0) ++Jumps;
					LastEye = Shot.Eye;
					bLast = true;
					EyeLow += Shot.Eye.Z < Hill(Shot.Eye.X, Shot.Eye.Y) + 60.0 ? 1 : 0;
					EyeCloud += Shot.Eye.Z > 260.0 ? 1 : 0;
					for (const AirShow::PlaneOut& P : Hilly.Climbers(RT)) Buried += P.At.Z < Hill(P.At.X, P.At.Y) + AirDesk::Flyover::ScrambleClear - 1e-6 ? 1 : 0;
				}
				Judge(Buried == 0 && EyeLow == 0 && EyeCloud == 0 && Jumps == 0, "  no aircraft within %.0f m of the ground under it (%d), the eye over 60 m of its own (%d), under the cloud (%d), never jumping (%d)",
					AirDesk::Flyover::ScrambleClear, Buried, EyeLow, EyeCloud, Jumps);
			}
		}
		// The squadrons that fly in threes: a Japanese chutai of 1942 (nine), Fighter Command in 1940 (twelve).
		Judge(!AirDesk::Flyover::InFours("JAP", 1942, 5) && !AirDesk::Flyover::InFours("UK", 1940, 7) && AirDesk::Flyover::InFours("UK", 1942, 3) && AirDesk::Flyover::InFours("GER", 1939, 8),
			"the sections by nation and month, as the climb's: vics for Fighter Command in 1940 and the Japanese in 1942, fours for the RAF of 1942 and the Luftwaffe");
	}

	// ---- The lock (flyLockOn) ----

	void TestLock()
	{
		std::printf("== the lock (flyLockOn): the aircraft under a click, its label, its lens\n");
		std::vector<AirDesk::Spot> Spots = { { 5, 100.0, 100.0, 30.0, 400.0 }, { 6, 120.0, 100.0, 30.0, 300.0 }, { 7, 600.0, 400.0, 2.0, 5000.0 } };
		Judge(AirDesk::PlaneAt(Spots, 100.0, 100.0) == 5, "a click on an aircraft's middle takes it (%d), the one behind its neighbour's edge", AirDesk::PlaneAt(Spots, 100.0, 100.0));
		Judge(AirDesk::PlaneAt(Spots, 110.0, 100.0) == 6, "between two, the nearer the eye on a tie (%d)", AirDesk::PlaneAt(Spots, 110.0, 100.0));
		Judge(AirDesk::PlaneAt(Spots, 610.0, 405.0) == 7, "a far speck is hit within %.0f px of its middle (%d)", AirDesk::PickLeast, AirDesk::PlaneAt(Spots, 610.0, 405.0));
		Judge(AirDesk::PlaneAt(Spots, 300.0, 300.0) == -1, "a click on empty sky takes none (the lock lets go)");
		struct Name { const char* Model; const char* Shown; };
		const Name Names[] = { { "Bf109", "Bf 109" }, { "He111", "He 111" }, { "Fw190", "Fw 190" }, { "B17", "B-17 Flying Fortress" }, { "P51", "P-51" }, { "B25", "B-25" },
			{ "A6M", "A6M Zero" }, { "Spitfire", "Spitfire" }, { "Hurricane", "Hurricane" }, { "Stuka", "Ju 87 Stuka" }, { "Me 262", "Me 262" }, { "F4F", "F4F Wildcat" } };
		bool bNames = true;
		for (const Name& N : Names)
		{
			if (AirDesk::ModelName(N.Model) != N.Shown) { bNames = false; std::printf("  %s read \"%s\", not \"%s\"\n", N.Model, AirDesk::ModelName(N.Model).c_str(), N.Shown); }
		}
		Judge(bNames, "the types as a reader knows them (Bf 109, He 111, B-17 Flying Fortress, P-51, A6M Zero, Spitfire ...)");
		const std::string Label = AirDesk::LockLabel(AirDesk::ModelName("Bf109"), "II./JG 26", "Hptm. Josef Priller, 19 victories");
		Judge(Label == "Bf 109 \xC2\xB7 II./JG 26 \xC2\xB7 Hptm. Josef Priller, 19 victories" && AirDesk::LockLabel("Spitfire", "", "") == "Spitfire", "the label: \"%s\"", Label.c_str());
		const double Fov = AirDesk::LockFov(55.0, 16.0 / 9.0);
		Judge(std::fabs(Fov - 32.64) < 0.05, "the lock's lens: the strategy camera's 55 degrees across is %.2f up and down at 16:9 (FreeEye's lens is the vertical one)", Fov);
	}
}

namespace
{
	// ---- The scene's wiring (Unreal-only, never compiled here): read as text. These checks count lines; they show each
	// row's gate is in place and each row is read once, not how the scene behaves (that is the Mac's). ----

	bool ReadText(const std::string& Path, std::string& Text)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Buffer;
		Buffer << In.rdbuf();
		Text = Buffer.str();
		return true;
	}

	int Count(const std::string& Text, const std::string& Words)
	{
		int N = 0;
		for (size_t At = Text.find(Words); At != std::string::npos; At = Text.find(Words, At + Words.size())) ++N;
		return N;
	}

	void TestWiring(const std::string& Src)
	{
		std::string Battle, Camera, Screen, State, Rules, Ship, ShowH;
		const bool bRead = ReadText(Src + "/Battle/AirBattle.cpp", Battle) && ReadText(Src + "/Battle/AirBattleCamera.cpp", Camera)
			&& ReadText(Src + "/Battle/AirBattleScreen.cpp", Screen) && ReadText(Src + "/Battle/AirBattleState.h", State)
			&& ReadText(Src + "/Battle/LandLive.cpp", Rules) && ReadText(Src + "/Release2Ship.cpp", Ship) && ReadText(Src + "/Battle/AirShow.h", ShowH);
		Judge(bRead, "the scene's files read from %s", Src.c_str());
		if (!bRead) return;
		// (each row: on the card once, off until he switches it (bOnAtFirst false), shipped ON, read once as a battle opens)
		const char* Rows[][2] = { { "flyPaceEase", "PaceEase" }, { "flyNoStall", "StallMend" }, { "flyFollowKeep", "FollowKeep" }, { "flyClimbShot", "ClimbShot" }, { "flyLockOn", "LockOn" } };
		for (const auto& Row : Rows)
		{
			const std::string Key = Row[0], Flag = Row[1];
			Judge(Count(Rules, "{ TEXT(\"" + Key + "\"), ") == 1 && Count(Rules, "TEXT(\"TheaterAirNo" + Flag + "\"), false, TEXT(\"TheaterAir" + Flag + "\") }") == 1,
				"the row %s is on the Battle rules card once, -TheaterAir%s / -TheaterAirNo%s, off until switched", Key.c_str(), Flag.c_str(), Flag.c_str());
			Judge(Count(Ship, "{ TEXT(\"" + Key + "\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"" + Key + "\"), true, ") == 1, "the row %s ships ON (Release2Ship.cpp)", Key.c_str());
			Judge(Count(Camera, "FLandLive::RuleNow(TEXT(\"" + Key + "\"))") == 1 && Count(Battle, "RuleNow(TEXT(\"" + Key + "\"))") == 0, "the row %s is read once, in CameraRowsRead", Key.c_str());
		}
		Judge(Count(Battle, "	CameraRowsRead(); //") == 2 && Count(Battle, "	LogRows(S);\n	CameraRowsRead();") == 2, "the rows read as each battle opens, replayed and live (after LogRows)");
		// (the state: every row off until read; the flight core's switch off unless the row sets it)
		Judge(Count(State, "bool bPaceEase = false;") == 1 && Count(State, "bool bFollowKeep = false;") == 1 && Count(State, "int Watch = -1;") == 1
			&& Count(State, "bool bClimbShot = false;") == 1 && Count(State, "bool bLockOn = false;") == 1 && Count(State, "int LockKey = -1;") == 1
			&& Count(ShowH, "bool bNoStall = false;") == 1 && Count(Camera, "S.Show.SetNoStall(bNoStall);") == 1,
			"each row's state starts off (FAirBattleState; AirShow::Show::bNoStall), set only as the rows are read");
		// (the gates in the scene, each one line: off, the code beside it runs as it did)
		const char* Gates[] = {
			"const double Run = S.bPaceEase ? S.Pace.Step(Asked, Real) : Asked;",
			"if (S.bClimbShot && S.Fly.BeginClimb(S.Board, S.Show.Groups(), S.Show.Ground))",
			"|| S.Fly.BeginHome(S.Show.Groups())))",
			"if (S.bClimbShot && S.bFlying && S.GlideT < 0.0 && S.Fly.Climbing())",
			"const std::vector<AirShow::PlaneOut>& Drawn = WithClimb.empty() ? S.Show.Planes() : WithClimb;",
			"if (S.LockKey >= 0 && !S.bFlying && !S.bClose && AimLock(Real))",
			"if (S.bFollowKeep && S.RideGroup < 0)",
			"if (Squadron >= 0 && S.bFollowKeep)",
			"else if (Squadron >= 0)\n",
			"if (Next.Plane < 0 && !bKept)",
			"if (S.Watch >= 0 ? bWatched : !S.Hand.empty() ? bInHand : G.Doing == AirShow::Act::Fight)",
			"if ((G.Doing == AirShow::Act::Down || G.Doing == AirShow::Act::Idle) && !bWatched)",
			"if ((S.bLockOn || S.bFollowKeep) && PickCamera(Pixel, bAdd))",
			"if ((S.bLockOn || S.bFollowKeep) && RideCamera(Pixel))",
			"if (S.bFollowKeep && S.bClose && S.RiddenGroup() >= 0)",
		};
		for (const char* Gate : Gates)
		{
			std::string Shown = Gate;
			Shown.erase(std::remove(Shown.begin(), Shown.end(), '\n'), Shown.end());
			Judge(Count(Battle, Gate) == 1, "AirBattle.cpp gates: %.90s", Shown.c_str());
		}
		Judge(Count(Battle, "if (State.IsValid() && State->LockKey >= 0)") == 2 && Count(Battle, "	if (S.bLockOn)\n	{\n		LockDrop();") == 1
			&& Count(Battle, "		if (S.bLockOn)\n		{\n			LockDrop();") == 1 && Count(Battle, "	if (S.LockGlideT >= 0.0)\n	{\n		LockGlide(Real, From, LookAt);") == 1,
			"the drag and the wheel go to the lock only while locked; a ride drops it; the glide only after a let go");
		// (Watch is set only where the follow's row is on: PickCamera and RideCamera past their row checks, LockLetGo's
		// and Press's with S.bFollowKeep, FollowWatch's from a Watch already set)
		// (the lock is set in LockOn alone: once on an aircraft, once on a ship, item 158)
		const size_t Locks = Camera.find("void AAirBattle::LockOn(int32 Key)");
		const std::string Lock = Locks == std::string::npos ? std::string() : Camera.substr(Locks, Camera.find("\n}\n", Locks) - Locks);
		Judge(Count(Battle, "S.Watch = ") == 1 && Count(Camera, "S.Watch = ") == 6 && Count(Lock, "S.LockKey = Key;") == 2 && Count(Camera, "S.LockKey = Key;") == 2,
			"the squadron followed set only under the follow's row; the lock only in LockOn");
		Judge(Count(Screen, "else if (S && S->LockKey >= 0 && !S->bCard)") == 1 && Count(Screen, "else if (S && S->Watch >= 0 && !S->bCard)") == 1
			&& Count(Screen, "if (!S.bCard && !S.bClose && S.LockKey >= 0)") == 1 && Count(Screen, "else if (!S.bCard && !S.bClose && S.Watch >= 0)") == 1,
			"the screen: Esc and the two plates only while locked or following");
	}
}

int main(int Argc, char** Argv)
{
	// (--source <Source/TheaterCommand>: the scene's wiring read as text too)
	std::string Source;
	if (Argc >= 3 && std::string(Argv[1]) == "--source")
	{
		Source = Argv[2];
		Argv += 2;
		Argc -= 2;
	}
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: air_camera_test [--source <Source/TheaterCommand>] <raid-steps.json> <recording.json ...>\n");
		return 2;
	}
	std::vector<std::string> Paths;
	for (int A = 2; A < Argc; ++A) Paths.push_back(Argv[A]);
	if (!Source.empty()) TestWiring(Source);
	TestPace();
	TestRide();
	TestRecordingsRide(Paths);
	TestStalls(Argv[1], Paths);
	TestClimb(Argv[1], Paths);
	TestScramble(Paths);
	TestLock();
	std::printf("%d passed, %d faults\n", Passes, Faults);
	return Faults ? 1 : 0;
}
