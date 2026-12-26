// An engine dies where you can see it (release 2, 23 December 2026; the Battle rules card's "An engine dies where you can
// see it", row flyEngineOut, AirShow::Show::SetEngineOut; AIR-SCENE.md item 122). Brian, 23 December: "i want it to feel
// like a movie and realistic with engines being show out an bombers being slowed"; 11 December: "if an engine goes out,
// they start slowing down and losing their spot in the formation".
//
// Measured at his pace (the clock's x1, half the old one) over 21 recordings with every row as shipped: a bomber out of her
// box with an engine dead was 14 to 20 real seconds losing one length on it and 19 to 33 losing 60 m, no wing moved, and
// her airscrew stood between one frame and the next. True to life in its speeds, and nothing to see. This flies raids at
// that pace with the row off and on and holds:
//
// T1 the airscrew's run down (Show::ScrewTurned): nothing told while it still turns too fast for its blades to be seen,
//    then degrees that only grow, at the turns a second asked as the blades first show, slower from then on, and the
//    same from its stop on;
// T2 with the row on, of each raid as drawn (Show::Planes):
//    - a wing goes down toward the engine that dies, 3 degrees and more within 2.5 air seconds, for most engines lost
//      away from a bomb run; with the row off hardly one does;
//    - a bomber with her doors open and her stick aboard is still within 3 degrees of level;
//    - a bomber out of her box is a length (25 m) behind it, and 60 m, in less of the time she took before;
//    - each dead engine has its run down told, hidden then turning then still, never back, never a jump between frames;
//    - as many bombers fall from each formation as with the row off: who is lost is the battle's;
//    - the picture run's "10b-engine-dies" (Battle/AirDiesShot.h) finds a bomber whose first engine dies, and as her
//      picture is taken her wing is down toward it and its airscrew's blades are seen, still turning; the raid has
//      three such moments or more;
// T3 with the row off nothing is told and nothing counted, no such picture is taken, and a show never told of the row
//    and one told it is off are the same in every aircraft and effect;
// T4 the Unreal side's lines, read from their source, the picture run's among them.
//
//   air_engine_out_test <Source/TheaterCommand> <recording.json> ...    the checks
//   air_engine_out_test --table <recording.json> ...                    each flown with the row off and on: the figures, no checks

#include "Battle/AirDiesShot.h"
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
	const double Pi = 3.14159265358979323846;
	/** The player's own pace: the clock's x1 is half the old one (the row airRealPace), drawn at 30 frames a second. */
	const double Pace = 0.5, Fps = 30.0;

	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Detail.c_str());
		if (!bOk) ++Bad;
	}

	std::string Say(const char* Form, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Line[320];
		std::snprintf(Line, sizeof Line, Form, A, B, C, D);
		return Line;
	}

	bool ReadText(const std::string& Path, std::string& Text)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		Text.assign((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		return true;
	}

	bool Read(const std::string& Path, AirFeed::Recording& Rec)
	{
		std::string Text, Error;
		return ReadText(Path, Text) && AirFeed::ReadRecording(Text, Rec, Error);
	}

	std::string NameOf(const std::string& Path)
	{
		const size_t Cut = Path.rfind('/');
		return Cut == std::string::npos ? Path : Path.substr(Cut + 1);
	}

	double Median(std::vector<double> V)
	{
		if (V.empty()) return -1.0;
		std::sort(V.begin(), V.end());
		return V[V.size() / 2];
	}

	void Mix(std::uint64_t& Into, double V)
	{
		unsigned char Bytes[sizeof V];
		std::memcpy(Bytes, &V, sizeof V);
		for (const unsigned char B : Bytes) Into = (Into ^ B) * 1099511628211ull;
	}

	/** One engine's death as it was drawn. */
	struct Death
	{
		int Key = 0;
		double Side = 0.0;     // +1 a starboard engine, -1 a port one
		double Bank0 = 0.0;    // her bank the frame before, degrees (right wing down)
		double Began = 0.0;    // air seconds
		double Toward = -1e9;  // the most her bank went toward the dead engine within the window
		bool bRun = false;     // her doors open in the window, or she fell in it: not judged
	};

	/** One bomber with an engine dead, against the bombers of her formation that have all of theirs. */
	struct Lag
	{
		std::string Model;
		double T0 = 0.0, Back0 = 0.0, At25 = -1.0, At60 = -1.0, Most = 0.0;
		int Frames = 0;
		bool bFell = false;
	};

	/** One dead engine's airscrew as it was told from frame to frame. */
	struct Screw
	{
		double Last = -2.0;    // -2: not yet seen
		bool bFeathered = false;
		bool bHid = false, bTurned = false;
		int Still = 0;         // frames in a row at the same angle, its blades shown
	};

	struct Flown
	{
		std::vector<Death> Deaths;
		std::map<int, Lag> Lags;
		std::map<int, int> Fell;                // bombers seen falling, by formation
		int WingDrops = 0, Staggers = 0;
		int Told = 0;                           // frames an aircraft carried a run down
		int WrongSize = 0, WrongValue = 0, WentBack = 0, MovedAgain = 0;
		int Hid = 0, Turned = 0, Stood = 0;      // airscrews seen hidden, then turning with their blades shown, then still
		double StepMost = 0.0;                  // the most an airscrew's blades turned between two frames, degrees
		double BayBank = 0.0;                   // the most bank of a bomber with an engine dead, her doors open and her stick aboard
		int BayFrames = 0;
		// (the picture of an engine dying, Battle/AirDiesShot.h: the bomber found and how she stands as it is taken)
		struct Picture
		{
			AirDiesShot::Found Of;
			bool bFound = false, bTaken = false, bNext = false;
			int Lost = 0;             // found before her and let go: fallen, out of sight, or not the picture it is for
			double Toward = 0.0;      // her wing down toward the dead engine as the picture is taken, degrees
			double Turned = -2.0;     // her dead airscrew then (PlaneOut::DeadTurned), and a frame on
			double TurnedNext = -2.0;
			double MetAfter = 0.0;    // air seconds from the end of the run up to her engine's death
			int Moments = 0;          // such pictures the raid has in all, were each taken as it came
		} Dies;
		std::uint64_t Digest = 1469598103934665603ull;
	};

	enum class RowAs { Untold, Off, On };

	/** The raid flown at the player's pace as the game ships it, but for the row. */
	Flown Fly(const AirFeed::Recording& Rec, RowAs Row)
	{
		Flown Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBoxKeep(true);
		Show.SetNoStall(true);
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
		Show.SetPressOn(true);
		Show.SetPassFire(true);
		if (Row != RowAs::Untold) Show.SetEngineOut(Row == RowAs::On);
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
		const double Scale = std::max(0.1, Rec.Board.Scale), Real = 1.0 / Fps, Step = Real * Pace / Scale;
		double T = Rec.Views.front().Head.T, RealT = 0.0;
		const double End = Rec.Views.back().Head.T;
		// (the run up flown fast, as the game's clock runs it until the formations meet: to 5 battle seconds before the
		// first aircraft is struck)
		double FirstHit = 1e18;
		for (const AirFeed::Frame& F : Rec.Views)
			for (const auto& Ev : F.Events)
				if (Ev.What == "air:straggle" || Ev.What == "air:hit") FirstHit = std::min(FirstHit, F.Head.T);
		std::map<int, std::vector<int>> DeadWas;         // each aircraft's dead engines the frame before
		std::map<int, double> BankWas;
		std::map<std::pair<int, int>, Screw> Screws;
		std::map<int, AirShow::Shape> Shapes;
		std::map<int, bool> FellSeen;
		AirDiesShot::Watch DiesWatch, MomentsWatch;
		AirDiesShot::Found MomentOf;
		bool bMoment = false;
		double MetAir = -1.0;
		while (T < End - 1e-9)
		{
			const bool bFast = T < FirstHit - 5.0;
			T = std::min(End, T + (bFast ? 10.0 * Real / Scale : Step));
			RealT += Real;
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) Next();
			Show.Advance(T);
			const double Air = Show.AirNow();
			const std::vector<AirShow::PlaneOut>& Planes = Show.Planes();
			for (const AirShow::PlaneOut& P : Planes)
				for (const double V : { static_cast<double>(P.Key), P.At.X, P.At.Y, P.At.Z, P.Heading, P.Pitch, P.Bank, static_cast<double>(P.DeadEngines.size()), static_cast<double>(P.DeadTurned.size()) }) Mix(Out.Digest, V);
			for (const AirShow::Fx& E : Show.Effects)
				for (const double V : { static_cast<double>(E.Kind), static_cast<double>(E.Key), E.At.X, E.At.Y, E.At.Z, E.Tof }) Mix(Out.Digest, V);
			Show.Effects.clear();
			if (bFast) continue;
			// (the picture run's "10b-engine-dies" as AAirBattle asks for it: the first bomber seen to lose an engine
			// once the run up is over, and her picture AirDiesShot::After air seconds on; one that falls or goes out
			// of sight first is let go and the next looked for)
			if (MetAir < 0.0) MetAir = Air;
			{
				AirDiesShot::Found Got;
				if (DiesWatch.See(Planes, Air, true, Got) && !Out.Dies.bTaken)
				{
					Out.Dies.Of = Got;
					Out.Dies.bFound = true;
					Out.Dies.MetAfter = Air - MetAir;
				}
				if (Out.Dies.bFound && !Out.Dies.bTaken)
				{
					const AirDiesShot::Step Do = AirDiesShot::Due(Planes, Out.Dies.Of, Air, AirDiesShot::After(Show), Out.Dies.Toward, Out.Dies.Turned);
					if (Do == AirDiesShot::Step::Take) Out.Dies.bTaken = true;
					else if (Do == AirDiesShot::Step::LetGo)
					{
						Out.Dies.bFound = false;
						++Out.Dies.Lost;
						DiesWatch.Again();
					}
				}
				else if (Out.Dies.bTaken && !Out.Dies.bNext)
				{
					Out.Dies.bNext = true;
					const AirShow::PlaneOut* Her = nullptr;
					int Nth = -1;
					if (AirDiesShot::Flies(Planes, Out.Dies.Of, Her, Nth) && Nth >= 0 && Nth < static_cast<int>(Her->DeadTurned.size()))
						Out.Dies.TurnedNext = Her->DeadTurned[static_cast<size_t>(Nth)];
				}
				// (and every such moment of the raid, one after another: the run's eye may be another picture's as
				// the first comes)
				if (MomentsWatch.See(Planes, Air, true, Got))
				{
					MomentOf = Got;
					bMoment = true;
				}
				if (bMoment)
				{
					double Toward = 0.0, Turned = 0.0;
					const AirDiesShot::Step Do = AirDiesShot::Due(Planes, MomentOf, Air, AirDiesShot::After(Show), Toward, Turned);
					if (Do == AirDiesShot::Step::Take) ++Out.Dies.Moments;
					if (Do != AirDiesShot::Step::Wait)
					{
						bMoment = false;
						MomentsWatch.Again();
					}
				}
			}
			// (each formation's bombers with every engine: their middle and their way)
			struct Box
			{
				AirShow::Vec Sum;
				double Sin = 0.0, Cos = 0.0;
				int N = 0;
			};
			std::map<int, Box> Boxes;
			for (const AirShow::PlaneOut& P : Planes)
			{
				if (P.bFighter || !P.bShown || P.bFalling || P.bOnGround || !P.DeadEngines.empty()) continue;
				Box& Bx = Boxes[P.Group];
				Bx.Sum = Bx.Sum + P.At;
				Bx.Sin += std::sin(P.Heading * Pi / 180.0);
				Bx.Cos += std::cos(P.Heading * Pi / 180.0);
				++Bx.N;
			}
			for (Death& D : Out.Deaths)
			{
				if (Air - D.Began > 2.5) continue;
				for (const AirShow::PlaneOut& P : Planes)
				{
					if (P.Key != D.Key) continue;
					if (P.bFalling || !P.bShown || P.Bay > 0.0) D.bRun = true;
					else D.Toward = std::max(D.Toward, D.Side * (P.Bank - D.Bank0));
				}
			}
			for (const AirShow::PlaneOut& P : Planes)
			{
				if (!P.DeadTurned.empty()) ++Out.Told;
				if (P.bFighter || !P.bShown || P.bOnGround) continue;
				if (P.bFalling)
				{
					if (!FellSeen[P.Key])
					{
						FellSeen[P.Key] = true;
						++Out.Fell[P.Group];
					}
					const auto Was = Out.Lags.find(P.Key);
					if (Was != Out.Lags.end()) Was->second.bFell = true;
					continue;
				}
				// (an engine newly dead: the wing that should go down)
				const std::vector<int>& Before = DeadWas[P.Key];
				if (P.DeadEngines.size() > Before.size())
				{
					if (!Shapes.count(P.Key)) Shapes[P.Key] = AirShow::ShapeOf(P.Model, false);
					const AirShow::Shape& S = Shapes[P.Key];
					for (const int Engine : P.DeadEngines)
					{
						if (std::find(Before.begin(), Before.end(), Engine) != Before.end()) continue;
						if (S.Engines.size() < 2 || Engine < 1 || Engine > static_cast<int>(S.Engines.size())) continue;
						const double Y = S.Engines[static_cast<size_t>(Engine - 1)].Y;
						if (std::fabs(Y) <= 0.5) continue;
						Death D;
						D.Key = P.Key;
						D.Side = Y > 0.0 ? 1.0 : -1.0;
						D.Bank0 = BankWas.count(P.Key) ? BankWas[P.Key] : P.Bank;
						D.Began = Air;
						D.bRun = P.Bay > 0.0;
						Out.Deaths.push_back(D);
					}
				}
				DeadWas[P.Key] = P.DeadEngines;
				BankWas[P.Key] = P.Bank;
				if (P.DeadEngines.empty()) continue;
				// (her airscrews' run down as told)
				if (Row == RowAs::On)
				{
					if (P.DeadTurned.size() != P.DeadEngines.size()) ++Out.WrongSize;
					for (size_t N = 0; N < P.DeadEngines.size() && N < P.DeadTurned.size(); ++N)
					{
						Screw& W = Screws[{ P.Key, P.DeadEngines[N] }];
						const double Now = P.DeadTurned[N];
						if (Now < 0.0 && Now != -1.0) ++Out.WrongValue;
						if (W.Last > -2.0 && W.bFeathered && P.bFeathered)
						{
							if (Now < W.Last - 1e-9) ++Out.WentBack;
							if (W.Last >= 0.0 && Now >= 0.0) Out.StepMost = std::max(Out.StepMost, Now - W.Last);
							if (W.Last < 0.0 && Now >= 0.0) Out.StepMost = std::max(Out.StepMost, Now);
							if (W.Last >= 0.0 && Now > W.Last + 1e-9)
							{
								if (W.Still > 30) ++Out.MovedAgain;
								if (!W.bTurned) ++Out.Turned;
								W.bTurned = true;
								W.Still = 0;
							}
							else if (W.Last >= 0.0 && ++W.Still == 31) ++Out.Stood;
						}
						if (P.bFeathered && Now < 0.0 && !W.bHid)
						{
							W.bHid = true;
							++Out.Hid;
						}
						W.Last = Now;
						W.bFeathered = P.bFeathered;
					}
				}
				if (P.Bay > 0.0 && !P.bBombsGone)
				{
					Out.BayBank = std::max(Out.BayBank, std::fabs(P.Bank));
					++Out.BayFrames;
				}
				// (how far she is behind the bombers of her formation that have all their engines)
				const auto It = Boxes.find(P.Group);
				if (It == Boxes.end() || It->second.N == 0) continue;
				const Box& Bx = It->second;
				const double H = std::atan2(Bx.Sin, Bx.Cos);
				const AirShow::Vec Mid = Bx.Sum * (1.0 / Bx.N);
				const double Back = (Mid.X - P.At.X) * std::sin(H) + (Mid.Y - P.At.Y) * std::cos(H);
				Lag& L = Out.Lags[P.Key];
				if (L.bFell) continue;
				if (L.Frames == 0)
				{
					L.Model = P.Model;
					L.T0 = RealT;
					L.Back0 = Back;
				}
				++L.Frames;
				const double Lost = Back - L.Back0;
				L.Most = std::max(L.Most, Lost);
				if (L.At25 < 0.0 && Lost >= 25.0) L.At25 = RealT - L.T0;
				if (L.At60 < 0.0 && Lost >= 60.0) L.At60 = RealT - L.T0;
			}
		}
		Out.WingDrops = Show.Checked().WingDrops;
		Out.Staggers = Show.Checked().Staggers;
		return Out;
	}

	struct Sum
	{
		int Deaths = 0, Judged = 0, Dropped = 0;
		double DropMid = -1.0, At25 = -1.0, At60 = -1.0;
		int N25 = 0, N60 = 0, Bombers = 0;
	};

	Sum SumOf(const Flown& F)
	{
		Sum S;
		std::vector<double> Drops, T25, T60;
		for (const Death& D : F.Deaths)
		{
			++S.Deaths;
			if (D.bRun || D.Toward < -1e8) continue;
			++S.Judged;
			if (D.Toward >= 3.0) ++S.Dropped;
			Drops.push_back(D.Toward);
		}
		for (const auto& Pair : F.Lags)
		{
			if (Pair.second.Frames < 2) continue;
			++S.Bombers;
			if (Pair.second.At25 >= 0.0) T25.push_back(Pair.second.At25);
			if (Pair.second.At60 >= 0.0) T60.push_back(Pair.second.At60);
		}
		S.DropMid = Median(Drops);
		S.At25 = Median(T25);
		S.At60 = Median(T60);
		S.N25 = static_cast<int>(T25.size());
		S.N60 = static_cast<int>(T60.size());
		return S;
	}

	std::string Models(const Flown& F)
	{
		std::map<std::string, int> Of;
		for (const auto& Pair : F.Lags) ++Of[Pair.second.Model];
		std::string Line;
		for (const auto& Pair : Of) Line += (Line.empty() ? "" : ", ") + std::to_string(Pair.second) + " " + Pair.first;
		return Line.empty() ? "none" : Line;
	}

	// ---- T1: the airscrew's run down ----
	void RunDown()
	{
		std::printf("T1 the airscrew's run down (Show::ScrewTurned)\n");
		const AirShow::Show Fresh(238);
		const double D = Fresh.ScrewRunDown, Turns = Fresh.ScrewSeenTurns, Under = Fresh.ScrewSeenUnder;
		auto At = [&](double Since) { return AirShow::Show::ScrewTurned(Since, D, Turns, Under); };
		Check(At(-1.0) == -1.0 && At(0.0) == -1.0, "nothing told before the engine is dead, nor as it dies", Say("%.1f and %.1f", At(-1.0), At(0.0)));
		double Shown = -1.0, Last = -1.0, Fastest = 0.0, End = 0.0;
		bool bGrows = true, bSlows = true, bHidAfter = false;
		double RateWas = 1e18;
		const double Dt = 1.0 / 240.0;
		for (double Since = 0.0; Since <= D + 2.0; Since += Dt)
		{
			const double V = At(Since);
			if (V < 0.0)
			{
				if (Shown >= 0.0) bHidAfter = true;
				continue;
			}
			if (Shown < 0.0)
			{
				Shown = Since;
				Last = V;
				continue;
			}
			if (V < Last - 1e-9) bGrows = false;
			const double Rate = (V - Last) / Dt;
			Fastest = std::max(Fastest, Rate);
			if (Rate > RateWas + 1e-6) bSlows = false;
			RateWas = Rate;
			Last = V;
			End = V;
		}
		Check(Shown > 0.2 * D && Shown < 0.8 * D, "its blades show part of the way down", Say("at %.2f of %.1f air s", Shown, D));
		Check(At(Shown) < 30.0, "they show where the disc stood, not turned on", Say("%.1f deg at their first frame", At(Shown)));
		Check(bGrows && !bHidAfter, "they only turn on, and are never hidden again", bGrows ? "never back" : "turned back");
		Check(bSlows && Fastest <= 360.0 * Turns * 1.02 && Fastest >= 360.0 * Turns * 0.9, "at the turns a second asked as they show, slower from then on",
		      Say("%.2f turns an air second at first (%.1f asked)", Fastest / 360.0, Turns));
		Check(At(D) == At(D + 5.0) && At(D + 5.0) == End && End > 360.0, "the same from their stop on, a turn and more after they showed", Say("%.0f deg at %.1f air s and for good", End, D));
		// (at the player's pace a frame is a 60th of an air second: the blades are never thrown round between two frames)
		Check(Fastest / 60.0 <= 30.0, "no more than 30 deg between two frames at the player's pace", Say("%.1f deg a frame at most", Fastest / 60.0));
	}

	// ---- T2 and T3: raids flown ----
	void Raid(const std::string& Path, bool bFirst)
	{
		AirFeed::Recording Rec;
		if (!Read(Path, Rec))
		{
			Check(false, "the recording reads", Path);
			return;
		}
		const std::string Name = NameOf(Path);
		const Flown Off = Fly(Rec, RowAs::Off), On = Fly(Rec, RowAs::On);
		const Sum A = SumOf(Off), B = SumOf(On);
		std::printf("T2 %s at the player's pace, the row off then on (bombers out with an engine dead: %s)\n", Name.c_str(), Models(On).c_str());
		Check(B.Judged >= 3, "engines die away from a bomb run to be judged", Say("%.0f of %.0f lost with the row on", B.Judged, B.Deaths));
		Check(B.Judged > 0 && B.Dropped * 3 >= B.Judged * 2 && B.DropMid >= 4.0, "a wing goes down toward the engine that dies",
		      Say("%.0f of %.0f by 3 deg and more within 2.5 air s, %.1f deg in the middle", B.Dropped, B.Judged, B.DropMid));
		Check(A.Judged > 0 && A.Dropped * 4 <= A.Judged, "with the row off hardly one does", Say("%.0f of %.0f, %.1f deg in the middle", A.Dropped, A.Judged, A.DropMid));
		Check(On.WingDrops > 0 && On.Staggers > 0, "the show counts them", Say("%.0f wings dropped, %.0f bombers lost way at once", On.WingDrops, On.Staggers));
		Check(On.BayFrames == 0 || On.BayBank <= 3.0, "a bomber with an engine dead drops her bombs wings level",
		      Say("%.1f deg at most with her doors open and her stick aboard, over %.0f frames (%.1f with the row off)", On.BayBank, On.BayFrames, Off.BayBank));
		Check(A.N25 >= 3 && B.N25 >= 3 && B.At25 <= 0.7 * A.At25, "a length behind her box in less of the time",
		      Say("25 m in %.1f real s where it was %.1f (%.0f and %.0f bombers)", B.At25, A.At25, B.N25, A.N25));
		Check(A.N60 >= 3 && B.N60 >= 3 && B.At60 <= 0.8 * A.At60, "and 60 m behind it sooner",
		      Say("60 m in %.1f real s where it was %.1f (%.0f and %.0f bombers)", B.At60, A.At60, B.N60, A.N60));
		Check(On.WrongSize == 0 && On.WrongValue == 0, "each dead engine has its run down told", Say("%.0f frames with one missing, %.0f with a number that says nothing", On.WrongSize, On.WrongValue));
		Check(On.Hid > 0 && On.Turned > 0 && On.Stood > 0, "airscrews seen hidden in their disc, then turning, then still", Say("%.0f, %.0f and %.0f", On.Hid, On.Turned, On.Stood));
		Check(On.WentBack == 0 && On.MovedAgain == 0 && On.StepMost <= 30.0, "none turns back, starts again, or jumps between two frames",
		      Say("%.0f back, %.0f again, %.1f deg the most in a frame", On.WentBack, On.MovedAgain, On.StepMost));
		// (the picture run's "10b-engine-dies", Battle/AirDiesShot.h)
		Check(On.Dies.bTaken, "the picture of an engine dying finds its bomber",
		      Say("engine %.0f of %.0f, %.0f air s after the run up, %.0f let go before her", On.Dies.Of.Engine, On.Dies.Of.Engines, On.Dies.MetAfter, On.Dies.Lost));
		Check(On.Dies.bTaken && On.Dies.Toward >= AirDiesShot::WingLeast && On.Dies.Turned >= 0.0 && On.Dies.TurnedNext > On.Dies.Turned + 1.0 && On.Dies.TurnedNext < On.Dies.Turned + 30.0,
		      "as it is taken her wing is down toward the dead engine and its airscrew's blades are seen, still turning",
		      Say("%.1f deg down; its blades %.0f deg round since they showed, %.1f more a frame on", On.Dies.Toward, On.Dies.Turned, On.Dies.TurnedNext - On.Dies.Turned));
		Check(On.Dies.Moments >= 3, "and the raid has more such moments than one, should the eye be another picture's at the first", Say("%.0f", On.Dies.Moments));
		bool bSame = Off.Fell.size() == On.Fell.size();
		int FellOff = 0, FellOn = 0;
		for (const auto& Pair : Off.Fell)
		{
			FellOff += Pair.second;
			const auto It = On.Fell.find(Pair.first);
			if (It == On.Fell.end() || It->second != Pair.second) bSame = false;
		}
		for (const auto& Pair : On.Fell) FellOn += Pair.second;
		Check(bSame, "as many bombers fall from each formation as before", Say("%.0f with the row off, %.0f on, over %.0f formations", FellOff, FellOn, static_cast<double>(Off.Fell.size())));
		std::printf("T3 %s, the row off\n", Name.c_str());
		Check(!Off.Dies.bTaken, "no picture of an engine dying, for there is no run down to see", Say("%.0f found and let go", Off.Dies.Lost));
		Check(Off.Told == 0 && Off.WingDrops == 0 && Off.Staggers == 0, "nothing told and nothing counted", Say("%.0f frames with a run down, %.0f wings, %.0f staggers", Off.Told, Off.WingDrops, Off.Staggers));
		if (bFirst)
		{
			const Flown Untold = Fly(Rec, RowAs::Untold);
			Check(Untold.Digest == Off.Digest, "never told of the row, and told it is off: the same in every aircraft and effect", Untold.Digest == Off.Digest ? "the same" : "they differ");
			Check(On.Digest != Off.Digest, "and the row on is another flight", On.Digest != Off.Digest ? "it differs" : "the same: the row does nothing");
		}
	}

	void Table(const std::string& Path)
	{
		AirFeed::Recording Rec;
		if (!Read(Path, Rec)) return;
		const Flown Off = Fly(Rec, RowAs::Off), On = Fly(Rec, RowAs::On);
		const Sum A = SumOf(Off), B = SumOf(On);
		int FellOff = 0, FellOn = 0;
		bool bSame = Off.Fell.size() == On.Fell.size();
		for (const auto& Pair : Off.Fell)
		{
			FellOff += Pair.second;
			const auto It = On.Fell.find(Pair.first);
			if (It == On.Fell.end() || It->second != Pair.second) bSame = false;
		}
		for (const auto& Pair : On.Fell) FellOn += Pair.second;
		std::printf("%-22s %-34s | wing down: off %2d of %2d (%5.1f deg), on %2d of %2d (%5.1f) | 25 m: %5.1f s (%2d) -> %5.1f (%2d) | 60 m: %5.1f (%2d) -> %5.1f (%2d) | bay bank %.1f -> %.1f | screws hid %d turned %d stood %d, back %d again %d size %d step %.1f | fell %d -> %d%s | drops %d staggers %d\n",
			NameOf(Path).c_str(), Models(On).c_str(), A.Dropped, A.Judged, A.DropMid, B.Dropped, B.Judged, B.DropMid, A.At25, A.N25, B.At25, B.N25, A.At60, A.N60, B.At60, B.N60,
			Off.BayBank, On.BayBank, On.Hid, On.Turned, On.Stood, On.WentBack, On.MovedAgain, On.WrongSize, On.StepMost, FellOff, FellOn, bSame ? "" : " (by formation NOT the same)", On.WingDrops, On.Staggers);
		std::fflush(stdout);
	}

	// ---- T4: the Unreal side, from its source ----
	int Count(const std::string& Text, const std::string& What)
	{
		int N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + What.size())) ++N;
		return N;
	}

	void Source(const std::string& Src)
	{
		std::printf("T4 the Unreal side, read from its source\n");
		std::string Scene, Rules, Ship;
		const bool bRead = ReadText(Src + "/Battle/AirBattle.cpp", Scene) && ReadText(Src + "/Battle/LandLive.cpp", Rules) && ReadText(Src + "/Release2Ship.cpp", Ship);
		Check(bRead, "the scene's source reads", Src);
		if (!bRead) return;
		Check(Count(Scene, "return FLandLive::RuleNow(TEXT(\"flyEngineOut\"));") == 1 && Count(Scene, "Show.SetEngineOut(EngineOutOn());") == 1,
		      "the scene reads the row into the show", "EngineOutOn, EngineOutRead");
		Check(Count(Scene, "EngineOutRead(S.Show);") == 2, "as each battle opens, the replay and the campaign's", Say("%.0f calls", Count(Scene, "EngineOutRead(S.Show);")));
		Check(Count(Scene, "const double RunDown = bDead && DeadNth < P.DeadTurned.size() ? P.DeadTurned[DeadNth] : 0.0;") == 1
		      && Count(Scene, "const bool bStill = bDead && P.bFeathered && RunDown >= 0.0;") == 1,
		      "a feathered airscrew's blades show only once its run down says so", "none told: at once, as before");
		Check(Count(Scene, "bStill ? (RunDown > 0.0 ? FMath::Fmod(Turning->Phase + RunDown, 360.0) : Turning->Phase)") == 1
		      && Count(Scene, ": bDead && !P.bFeathered ? FMath::Fmod(RealT * Turns * 0.45 * 360.0 + Turning->Phase, 360.0) : Angle;") == 1,
		      "turned on from where the disc stood by what the show tells; a windmilling one as before", "Phase + RunDown");
		Check(Count(Rules, "{ TEXT(\"flyEngineOut\"), TEXT(\"An engine dies where you can see it\"), ") == 1
		      && Count(Rules, "TEXT(\"TheaterAirNoEngineOut\"), false, TEXT(\"TheaterAirEngineOut\") },") == 1,
		      "the Battle rules card has the row, off unless shipped on, with a switch each way", "flyEngineOut");
		Check(Count(Ship, "{ TEXT(\"flyEngineOut\"), EKind::LandRule, TEXT(\"\"), TEXT(\"\"), TEXT(\"flyEngineOut\"), ") == 1, "the ship list names it", "Release2Ship.cpp");
		// (the picture run's "10b-engine-dies": the moment is AirDiesShot's, the same law these checks fly)
		Check(Count(Scene, "{ TEXT(\"10b-engine-dies\"), 0.0, true, false, false, false, false, false, false, false, false, false, true },") == 1
		      && Count(Scene, "if (S.DiesWatch.See(S.Show.Planes(), S.Show.AirNow(), bDiesWanted && bEyeFree, Got))") == 1
		      && Count(Scene, "AirDiesShot::Step Do = AirDiesShot::Due(S.Show.Planes(), S.DiesOf, S.Show.AirNow(), AirDiesShot::After(S.Show), Toward, Turned);") == 1,
		      "the picture run has the picture of an engine dying, found and timed by AirDiesShot", "10b-engine-dies");
		Check(Count(Scene, "bool bEyeFree = MetRealT >= 0.0 && DiesRealT < 0.0 && S.Show.EngineOut() && !S.bClose && ShipsLook < 0 && GunsLook < 0 && !bChutesLook;") == 1
		      && Count(Scene, "if (!Shot.bDies && DiesEyeKey != INDEX_NONE && RealT >= Due - 2.0)") == 1 && Count(Scene, "if (Shot.bDies && !bDiesTake)") == 1,
		      "only with the row on and the eye free, and it holds the eye from every other picture until it is taken or let go", "bEyeFree, DiesEyeKey");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc >= 3 && std::string(Argv[1]) == "--table")
	{
		for (int A = 2; A < Argc; ++A) Table(Argv[A]);
		return 0;
	}
	if (Argc < 3)
	{
		std::fprintf(stderr, "usage: air_engine_out_test <Source/TheaterCommand> <recording.json> ...\n       air_engine_out_test --table <recording.json> ...\n");
		return 2;
	}
	RunDown();
	for (int A = 2; A < Argc; ++A) Raid(Argv[A], A == 2);
	Source(Argv[1]);
	std::printf(Bad == 0 ? "ALL CHECKS PASSED\n" : "SOME CHECKS FAILED\n");
	return Bad == 0 ? 0 : 1;
}
