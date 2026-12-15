// Gunners hold fire with a friend in the line (AIR-SCENE.md item 82; AirShow::Show::SetGunLine, release 2; Brian, 27
// November 2026 01:17:18Z: "make sure the bomber gunners dont shoot at the other bombers when trying to hit a fighter").
// Built as a row of the Battle rules card, "flyGunLine"; the design director ruled it a fault mended (28 November 2026
// 02:14Z), so it is on for everyone in the flight core with no row, and "the row off" below is a test's
// SetGunLine(false), the gunners as they fired before it.
//
//   air_gun_line_test <recording.json> [more recordings]
//   (AIR_GUN_LINE_SOURCE=<Source/TheaterCommand> checks the mend's text in the game as well; AIR_GUN_LINE_BOXKEEP=0 flies
//   the boxes as they flew before each bomber kept her place, the picture this test was first built on;
//   AIR_GUN_LINE_TIGHT=1 flies the tight combat box, as the game ships it)
//
// Each recording is flown with the row off and with it on, play K with the same dice either way, as the air show test
// flies its gunnery plays (its eye over the target, the board's ground, the day's cloud deck, the kit's gun budget):
// AIR_GUN_LINE_PLAYS=N plays (2 unless set; the first two at 60 frames a second, the rest at 30). Every play is watched
// from outside the core, as the eye will see it:
// - each gunner's stream frame (a Gun effect of a bomber's gunner: keys 32 to 63 of his aircraft's 64): whether a friend
//   (an aircraft of his side but his own, drawn, flying on as it flies) comes within 5 m of her reach (half her span or
//   her length, the larger) of his rounds' path out to the fighter's range (where the stream is aimed), or beyond it,
//   out to where its rounds end;
// - one round of each such stream frame flown frame by frame by the kit's own flight against the friends as drawn: the
//   nearest it came to a friend's airframe (through it, within 1.5, 3, 6 or 10 m), and whether it ended within 6 m of one
//   (a stream that stops on a bomber's skin looks as if it struck her);
// - every strike drawn on an aircraft of its shooter's own side;
// - the gunners' streams (one mount's frames of fire, a run with no gap of 0.3 s) that crossed a friend; the gunners'
//   fire share (mount frames fired, of the mount frames the core's gunners had a fighter in their arc, GunnerSees);
// - the gunners' kills the battle counted (Checks::GunnerKills), those seen struck first by a gunner's burst
//   (GunnerKillsSeen), those whose own gunner's stream crossed a friend while he carried it (with the row on, each must
//   wait for his line to clear or go to another window), and with the row on the core's own count of those that waited
//   and those handed back.
// The row on fails where any gunner's stream frame has a friend within 3 m of her reach of its line (5 m is the row's
// clearance; 2 m for the eye's reading of the core's flight from frame to frame), any gunner's round is drawn through
// or within 3 m of a friend's airframe, any strike is drawn on a friend, or fewer of the gunners' kills the battle
// counted are seen struck first than with it off, over the plays together, by more than one in ten (the dice: the
// plays' fights go otherwise once a stream is held). It fails too where a burst the battle counted is handed back to
// another window sooner than GunLineWait after the later of the first frame a friend held its gunner and his true aim
// (OnAt), or with no friend holding him the frame before, timed by the core's own marks of each hold, clear and
// hand-back (Checks::GunLineMarks, kept only with the row on) against the frames FireGuns ran in. With the row off it
// only reports: that off is today's, to the byte, is the base's track set beside the head's (the NOTES of the join).

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"
#include "Battle/ShipGuns.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using Vec = AirShow::Vec;

	struct Axes { Vec F, R, U; };
	/** An aircraft's own frame as it is drawn: forward, right, up (as the air show test's GunWatch reads it). */
	Axes AxesOf(const AirShow::PlaneOut& P)
	{
		const double Rad = 3.14159265358979323846 / 180.0;
		const double H = P.Heading * Rad, G = P.Pitch * Rad, Bk = P.Bank * Rad;
		Axes A;
		A.F = Vec(std::sin(H) * std::cos(G), std::cos(H) * std::cos(G), std::sin(G));
		const Vec R0(std::cos(H), -std::sin(H), 0.0), U0 = R0.Cross(A.F);
		A.R = R0 * std::cos(Bk) - U0 * std::sin(Bk);
		A.U = U0 * std::cos(Bk) + R0 * std::sin(Bk);
		return A;
	}
	Vec Into(const Axes& A, const Vec& D) { return Vec(D.Dot(A.F), D.Dot(A.R), D.Dot(A.U)); }

	/** What one play showed of the gunners' fire and the friends about it. */
	struct LineWatch
	{
		// The gunners' stream frames; those with a friend within 5 m of her reach of the line out to the fighter's range,
		// and only beyond it; of the first, a bomber's and a fighter's (an escort's); and within 3 m (the row's limit).
		long Frames = 0, CrossIn = 0, CrossBeyond = 0, CrossBomber = 0, CrossFighter = 0, Cross3 = 0;
		// Mount frames fired (a twin mount's two guns one frame); the streams (runs of a mount's fire) and those that
		// crossed a friend in or beyond the range.
		long MountFrames = 0, Streams = 0, StreamsCrossing = 0;
		// One round of each stream frame: flown out; through a friend's airframe, within 1.5, 3, 6, 10 m of one (the
		// nearest of each round); ended within 6 m of one.
		long Rounds = 0, Through = 0, Near15 = 0, Near3 = 0, Near6 = 0, Near10 = 0, EndsByFriend = 0;
		// Strikes drawn on aircraft, and on one of its shooter's own side.
		long Strikes = 0, StrikesOnFriend = 0;
		// The gunners' kills shown through to the fall by a gunner's burst, and those whose own gunner's stream crossed a
		// friend while he carried it.
		long KillsShown = 0, KillsCrossing = 0;
		AirShow::Checks Check;
		double Fps = 60.0;
		// The air times of the frames FireGuns ran in (the air clock moved on), in order; and the row's GunLineWait.
		std::vector<double> Fired;
		double Wait = 0.75;

		void Frame(const AirShow::Show& Show)
		{
			const double Air = Show.AirNow(), AirDt = Air - LastAir;
			const std::vector<AirShow::PlaneOut>& Planes = Show.Planes();
			std::map<int, const AirShow::PlaneOut*> ByKey;
			for (const AirShow::PlaneOut& P : Planes)
			{
				ByKey[P.Key] = &P;
				SideOf[P.Key] = P.Side;
			}
			for (const AirShow::Show::Moment& M : Show.Moments()) Told[M.Id] = M;
			// (each aircraft's velocity over the frame, and how that changed from the frame before, as the core's
			// TrackAll measures its own: so a fighter in a turn is flown on in his turn)
			std::map<int, Vec> VelOf, AccOf;
			for (const AirShow::PlaneOut& P : Planes)
			{
				const auto Was = LastAt.find(P.Key);
				VelOf[P.Key] = Was != LastAt.end() && AirDt > 1e-9 ? (P.At - Was->second) * (1.0 / AirDt) : Vec();
				const auto Before = LastVel.find(P.Key);
				Vec Acc = Before != LastVel.end() && Was != LastAt.end() && AirDt > 1e-9 ? (VelOf[P.Key] - Before->second) * (1.0 / AirDt) : Vec();
				if (Acc.Length() > 70.0) Acc = Acc * (70.0 / Acc.Length());
				const auto Had = LastAcc.find(P.Key);
				AccOf[P.Key] = Had != LastAcc.end() ? Had->second * 0.5 + Acc * 0.5 : Acc;
			}
			std::set<int> MountsNow;
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind == AirShow::FxKind::Hit && E.Text == "air" && E.Key > 0)
				{
					++Strikes;
					const auto M = Told.find(E.Id);
					if (M != Told.end() && SideOf.count(M->second.Shooter) && SideOf.count(E.Key) && SideOf[M->second.Shooter] == SideOf[E.Key])
					{
						++StrikesOnFriend;
						std::fprintf(stderr, "gun line: at %.2f a strike drawn on %d, of its shooter %d's own side (burst %d)\n", Air, E.Key, M->second.Shooter, E.Id);
					}
					continue;
				}
				if (E.Kind != AirShow::FxKind::Gun || ShipGuns::IsStream(E.Key) || E.Key % 64 < 32) continue;
				const int Shooter = E.Key / 64;
				const auto Own = ByKey.find(Shooter);
				if (Own == ByKey.end()) continue;
				++Frames;
				const int Mount = E.Key & ~3;
				MountsNow.insert(Mount);
				Vec Vel0 = (E.Aim - E.At).Unit() * (E.Mv > 0.0 ? E.Mv : 870.0) + E.Vel;
				double Drag = 0.36, Drop = 9.81, Life = 1.2;
				auto Row = Show.Rounds.find(E.What);
				if (Row == Show.Rounds.end()) Row = Show.Rounds.find("hmg");
				if (Row != Show.Rounds.end())
				{
					Drag = Row->second.Drag;
					Drop = Row->second.Drop;
					Life = Row->second.Life;
				}
				const double Range = (E.Aim - E.At).Length(), TEnd = E.Tof > 0.0 ? std::min(E.Tof, Life) : Life;
				// The line, against each friend flying on as it flies: the nearest of its rounds to her middle, less her
				// reach, out to the fighter's range and beyond it.
				double In = 1e9, Beyond = 1e9;
				bool bBomber = false, bFighter = false;
				const AirShow::PlaneOut* Nearest = nullptr;
				double NearestT = 0.0;
				const double Speed0 = Vel0.Length();
				const Vec Along = Vel0 * (1.0 / std::max(1.0, Speed0));
				for (const AirShow::PlaneOut& P : Planes)
				{
					if (P.Key == Shooter || P.Side != Own->second->Side || !P.bShown) continue;
					const AirShow::Shape& Sh = ShapeFor(P);
					const double Reach = 0.5 * std::max(Sh.Span, Sh.Long);
					const Vec V = VelOf[P.Key], Ac = AccOf[P.Key];
					const Vec Rel = P.At - E.At;
					const double On = Rel.Dot(Along), Wide = Reach + 12.0 + (V.Length() + 45.0) * TEnd + 10.0;
					if (On < -Wide || On > Speed0 * TEnd + Wide || Rel.Dot(Rel) - On * On > Wide * Wide) continue;
					double MineIn = 1e9, MineBeyond = 1e9;
					bool bPast = false;
					for (double T = 0.0; T <= TEnd + 1e-9; T += 0.004)
					{
						const Vec R = AirShow::RoundAt(E.At, Vel0, T, Drag, Drop);
						if (!bPast && (R - E.At).Length() >= Range) bPast = true;
						const double Off = (R - (P.At + V * T + Ac * (0.5 * T * T))).Length() - Reach;
						if (Off < std::min(In, Beyond) && Off < std::min(MineIn, MineBeyond)) { Nearest = &P; NearestT = T; }
						(bPast ? MineBeyond : MineIn) = std::min(bPast ? MineBeyond : MineIn, Off);
					}
					if (MineIn <= 5.0 || MineBeyond <= 5.0) (P.bFighter ? bFighter : bBomber) = true;
					In = std::min(In, MineIn);
					Beyond = std::min(Beyond, MineBeyond);
				}
				const bool bCross = In <= 5.0 || Beyond <= 5.0;
				CrossIn += In <= 5.0 ? 1 : 0;
				CrossBeyond += In > 5.0 && Beyond <= 5.0 ? 1 : 0;
				CrossBomber += bBomber ? 1 : 0;
				CrossFighter += bFighter ? 1 : 0;
				if (In <= 3.0 || Beyond <= 3.0)
				{
					++Cross3;
					if (bTell && Nearest)
						std::fprintf(stderr, "gun line: at %.2f gun %d (craft %d) fires with a friend, %s %d%s, %.1f m outside her reach of his line %s, %.2f s on (his rounds end at %.2f s, %s)\n", Air, E.Key, Shooter,
						             Nearest->bFighter ? "fighter" : "bomber", Nearest->Key, Nearest->bFalling ? " falling" : "", std::min(In, Beyond), In <= 3.0 ? "inside the range" : "beyond the range", NearestT, TEnd, E.Tof > 0.0 ? "told" : "their life");
				}
				// (its stream: a run of the mount's fire; crossing a friend if any frame of it did)
				Run& Stream = Runs[Mount];
				if (Air - Stream.Last > 0.3)
				{
					++Streams;
					Stream.bCrossed = false;
				}
				Stream.Last = Air;
				if (bCross && !Stream.bCrossed)
				{
					Stream.bCrossed = true;
					++StreamsCrossing;
				}
				if (bCross) CrossedAt[Mount].push_back(Air);
				Round Rd;
				Rd.Gun = E.Key;
				Rd.Side = Own->second->Side;
				Rd.From = E.At;
				Rd.Vel = Vel0;
				Rd.Born = Air;
				Rd.Drag = Drag;
				Rd.Drop = Drop;
				Rd.End = TEnd;
				Rd.bEnds = E.Tof > 0.0;
				Flying.push_back(Rd);
			}
			MountFrames += static_cast<long>(MountsNow.size());
			// The rounds fly on to this frame's time, each friend taken back along its own path of this frame to where it
			// was when the round was at each step (as GunWatch flies them).
			for (size_t K = 0; K < Flying.size();)
			{
				Round& R = Flying[K];
				const double Age = Air - R.Born, To = std::min(Age, R.End);
				const bool bOver = Age >= R.End;
				const Vec A = AirShow::RoundAt(R.From, R.Vel, R.LastAge, R.Drag, R.Drop), B = AirShow::RoundAt(R.From, R.Vel, To, R.Drag, R.Drop);
				const Vec Mid = (A + B) * 0.5;
				const double Half = (B - A).Length() * 0.5;
				for (const AirShow::PlaneOut& P : Planes)
				{
					if (!P.bShown || P.Key == R.Gun / 64 || P.Side != R.Side) continue;
					const Vec Moved = VelOf[P.Key] * AirDt;
					if ((P.At - Moved * 0.5 - Mid).Length() > Half + P.Span + Moved.Length() + 16.0) continue;
					const Axes Fr = AxesOf(P);
					const AirShow::Shape& Sh = ShapeFor(P);
					const Vec PlaneVel = VelOf[P.Key];
					const int Steps = std::max(2, static_cast<int>(Half * 2.0 / 0.4));
					for (int S = 0; S <= Steps; ++S)
					{
						const double At = R.LastAge + (To - R.LastAge) * (static_cast<double>(S) / Steps);
						const Vec L = Into(Fr, AirShow::RoundAt(R.From, R.Vel, At, R.Drag, R.Drop) - (P.At - PlaneVel * (Air - (R.Born + At))));
						double Least = 1e9;
						if (AirShow::InAirframe(Sh, L, 0.0)) Least = 0.0;
						else if (AirShow::InAirframe(Sh, L, 1.5)) Least = 1.5;
						else if (AirShow::InAirframe(Sh, L, 3.0)) Least = 3.0;
						else if (AirShow::InAirframe(Sh, L, 6.0)) Least = 6.0;
						else if (AirShow::InAirframe(Sh, L, 10.0)) Least = 10.0;
						R.Least = std::min(R.Least, Least);
						if (R.bEnds && bOver && S == Steps && Least <= 6.0) R.bEndsBy = true;
					}
				}
				R.LastAge = To;
				if (!bOver) { ++K; continue; }
				++Rounds;
				Through += R.Least <= 0.0 ? 1 : 0;
				Near15 += R.Least > 0.0 && R.Least <= 1.5 ? 1 : 0;
				Near3 += R.Least > 1.5 && R.Least <= 3.0 ? 1 : 0;
				Near6 += R.Least > 3.0 && R.Least <= 6.0 ? 1 : 0;
				Near10 += R.Least > 6.0 && R.Least <= 10.0 ? 1 : 0;
				EndsByFriend += R.bEndsBy ? 1 : 0;
				if (bTell && R.Least <= 3.0) std::fprintf(stderr, "gun line: a round of gun %d (craft %d) fired at %.2f drawn %s a friend\n", R.Gun, R.Gun / 64, R.Born, R.Least <= 0.0 ? "through" : "within 3 m of");
				Flying[K] = Flying.back();
				Flying.pop_back();
			}
			LastAt.clear();
			for (const AirShow::PlaneOut& P : Planes) LastAt[P.Key] = P.At;
			LastVel = VelOf;
			LastAcc = AccOf;
			LastAir = Air;
		}

		/** After the last frame: each gunner's kill shown, and whether his stream crossed a friend while he carried it. */
		void Close()
		{
			for (const auto& [Id, M] : Told)
			{
				if (bTell && M.Gun >= 0)
					std::fprintf(stderr, "gun line: %s %d by %d gun %d (%s) on %d: opens %.2f, strikes %.2f, falls %.2f, ended %.2f, stage %d\n", M.Kind.c_str(), Id, M.Shooter, M.Gun, M.Station.c_str(), M.Victim,
					             M.OpenAt, M.StrikeAt, M.FallAt, M.Ended, M.Stage);
				if (M.Kind != "gunner-kill" || M.Stage != 2 || M.Gun < 0) continue;
				++KillsShown;
				const auto Times = CrossedAt.find(M.Gun & ~3);
				bool bCrossed = false;
				if (Times != CrossedAt.end())
					for (double T : Times->second) bCrossed = bCrossed || (T >= M.OpenAt - 1e-6 && T <= M.FallAt + 1e-6);
				KillsCrossing += bCrossed ? 1 : 0;
			}
		}

		bool bTell = false;

	private:
		struct Round
		{
			int Gun = 0, Side = 0;
			Vec From, Vel;
			double Born = 0.0, End = 1.2, Drag = 0.36, Drop = 9.81, LastAge = 0.0, Least = 1e9;
			bool bEnds = false, bEndsBy = false;
		};
		struct Run
		{
			double Last = -1e9;
			bool bCrossed = false;
		};
		const AirShow::Shape& ShapeFor(const AirShow::PlaneOut& P)
		{
			const std::string Name = P.Model + (P.bFighter ? "/f" : "/b");
			auto It = Shapes.find(Name);
			if (It == Shapes.end()) It = Shapes.emplace(Name, AirShow::ShapeOf(P.Model, P.bFighter)).first;
			return It->second;
		}
		std::vector<Round> Flying;
		std::map<int, Run> Runs;
		std::map<int, std::vector<double>> CrossedAt;
		std::map<int, Vec> LastAt, LastVel, LastAcc;
		std::map<int, int> SideOf;
		std::map<int, AirShow::Show::Moment> Told;
		std::map<std::string, AirShow::Shape> Shapes;
		double LastAir = 0.0;
	};

	/** The setting a play is flown in: as the air show test sets its gunnery plays (FlyForGuns) from its first. */
	struct Setting
	{
		AirShow::Vec Eye;
		std::function<double(double, double)> Ground;
		double CloudTop = 0.0, DeckReach = 0.0, DeckBase = 0.0;
		std::function<AirShow::DeckSpan(double, double)> DeckAt;
	};

	LineWatch Fly(const AirFeed::Recording& Rec, const Setting& Set, uint64_t Seed, double Fps, bool bRow, bool bTell)
	{
		LineWatch Out;
		Out.bTell = bTell;
		Out.Fps = Fps;
		AirShow::Show Show(Seed);
		AirFeed::Apply(Rec.Board, Show);
		Show.Eye = Set.Eye;
		Show.Ground = Set.Ground;
		Show.CloudTop = Set.CloudTop;
		Show.DeckAt = Set.DeckAt;
		Show.DeckReach = Set.DeckReach;
		Show.DeckBase = Set.DeckBase;
		Show.SetGunLine(bRow);
		// (the box as the game flies it: each bomber keeping her place, flyBoxKeep, on in the flight core and in the
		// game, unless AIR_GUN_LINE_BOXKEEP=0, the picture this test was first built on; the tight combat box,
		// flyTightBox, with AIR_GUN_LINE_TIGHT=1)
		if (const char* Keep = std::getenv("AIR_GUN_LINE_BOXKEEP")) Show.SetBoxKeep(std::string(Keep) != "0");
		if (const char* Tight = std::getenv("AIR_GUN_LINE_TIGHT")) Show.SetTightBox(std::string(Tight) == "1");
		Out.Wait = Show.GunLineWait;
		size_t Taken = 0;
		auto TakeNext = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships);
		};
		TakeNext();
		if (Taken < Rec.Views.size()) TakeNext();
		double T = Rec.Views.front().Head.T;
		const double EndT = Rec.Views.back().Head.T, Dt = 1.0 / Fps;
		while (T < EndT - 1e-9)
		{
			T = std::min(EndT, T + Dt);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
			const double Was = Show.AirNow();
			Show.Advance(T);
			if (Show.AirNow() > Was) Out.Fired.push_back(Show.AirNow());
			Out.Frame(Show);
			Show.Effects.clear();
		}
		Out.Close();
		Out.Check = Show.Checked();
		return Out;
	}

	std::string Pc(long Part, long Whole)
	{
		char Buf[64];
		std::snprintf(Buf, sizeof Buf, "%.1f%%", Whole > 0 ? 100.0 * static_cast<double>(Part) / static_cast<double>(Whole) : 0.0);
		return Buf;
	}

	long SeesOf(const AirShow::Checks& C)
	{
		long All = 0;
		for (const auto& [Window, Steps] : C.GunnerSees) All += Steps;
		return All;
	}

	/** The row on's hand-backs timed by the core's own marks of them (Checks::GunLineMarks, kept only with the row on): a
	 * burst handed back ('g') at air time T, its gunner's hold the run of frames a friend held him ('h') since his line
	 * was last clear ('c'). The hand-back must come GunLineWait or more after the later of the run's first frame and his
	 * true aim (OnAt), and a friend must have held him in the frame before T (the last FireGuns ran in). */
	struct HandTiming
	{
		long Handed = 0;   // bursts handed back
		long Early = 0;    // of those, sooner than GunLineWait after the later of the hold's first frame and his true aim
		long Stale = 0;    // of those, with no friend holding him in the frame before
		long FromAim = 0;  // of those, whose wait counted from his true aim (it came after the hold's first frame)
		double Least = 1e9; // air seconds, the least a hand-back came after its time (negative: before it)
	};
	HandTiming TimeHandBacks(const LineWatch& W, bool bTell)
	{
		HandTiming Out;
		const std::vector<AirShow::Checks::LineMark>& Marks = W.Check.GunLineMarks;
		if (bTell)
		{
			// (AIR_GUN_LINE_TELL: each run of holds, a friend in a counted burst's gunner's line, until his line was
			// clear or the burst handed back or done)
			std::map<int, std::pair<double, double>> Runs; // (by burst: the run's first and last hold)
			std::map<int, double> AimOf;
			std::map<int, long> FramesOf;
			auto Tell = [&](int Id, const char* Ended)
			{
				const auto R = Runs.find(Id);
				if (R == Runs.end()) return;
				std::fprintf(stderr, "gun line: burst %d held by a friend from %.3f to %.3f (%ld frames), true aim %.3f%s, %s\n", Id, R->second.first, R->second.second, FramesOf[Id], AimOf[Id],
				             R->second.first < AimOf[Id] ? " (the hold began before it)" : "", Ended);
				Runs.erase(R);
				FramesOf.erase(Id);
			};
			for (const AirShow::Checks::LineMark& M : Marks)
			{
				AimOf[M.Id] = M.OnAt;
				if (M.What == 'h')
				{
					if (!Runs.count(M.Id)) Runs[M.Id] = { M.T, M.T };
					Runs[M.Id].second = M.T;
					FramesOf[M.Id]++;
				}
				else Tell(M.Id, M.What == 'c' ? "his line then clear" : "then handed back");
			}
			std::vector<int> Open;
			for (const auto& R : Runs) Open.push_back(R.first);
			for (int Id : Open) Tell(Id, "not cleared nor handed back after");
		}
		for (size_t K = 0; K < Marks.size(); ++K)
		{
			const AirShow::Checks::LineMark& G = Marks[K];
			if (G.What != 'g') continue;
			++Out.Handed;
			double Since = -1.0, HeldLast = -1.0;
			for (size_t J = 0; J < K; ++J)
			{
				const AirShow::Checks::LineMark& M = Marks[J];
				if (M.Id != G.Id) continue;
				if (M.What == 'c') Since = -1.0;
				if (M.What != 'h') continue;
				if (Since < 0.0) Since = M.T;
				HeldLast = M.T;
			}
			const auto At = std::lower_bound(W.Fired.begin(), W.Fired.end(), G.T - 1e-9);
			const double Before = At != W.Fired.begin() && At != W.Fired.end() && std::abs(*At - G.T) < 1e-9 ? *(At - 1) : -1.0;
			const double From = std::max(Since, G.OnAt);
			const bool bEarly = Since < 0.0 || G.T - From < W.Wait - 1e-9;
			const bool bStale = Before < 0.0 || HeldLast < 0.0 || std::abs(HeldLast - Before) > 1e-9;
			Out.Early += bEarly ? 1 : 0;
			Out.Stale += bStale ? 1 : 0;
			Out.FromAim += Since >= 0.0 && G.OnAt > Since ? 1 : 0;
			Out.Least = std::min(Out.Least, Since < 0.0 ? -1e9 : G.T - From - W.Wait);
			if (bTell || bEarly || bStale)
				std::fprintf(stderr, "gun line: burst %d handed back at %.3f: held by a friend since %.3f, true aim %.3f, so due at %.3f%s; held last at %.3f, the frame before %.3f%s\n", G.Id, G.T, Since, G.OnAt,
				             From + W.Wait, bEarly ? " (SOONER)" : "", HeldLast, Before, bStale ? " (NOT HELD THE FRAME BEFORE)" : "");
		}
		return Out;
	}

	void Report(const char* Name, const LineWatch& W)
	{
		const AirShow::Checks& C = W.Check;
		std::printf("    %s (%.0f frames a second): gunners' stream frames %ld; a friend within 5 m of her reach of the line %ld (%s) out to the fighter's range, %ld more beyond it"
		            " (a bomber %ld, an escort %ld), within 3 m %ld; streams %ld, %ld (%s) crossing a friend; mount frames fired %ld of %ld with a fighter in the arc (%s)\n",
		            Name, W.Fps, W.Frames, W.CrossIn, Pc(W.CrossIn, W.Frames).c_str(), W.CrossBeyond, W.CrossBomber, W.CrossFighter, W.Cross3, W.Streams, W.StreamsCrossing,
		            Pc(W.StreamsCrossing, W.Streams).c_str(), W.MountFrames, SeesOf(C), Pc(W.MountFrames, SeesOf(C)).c_str());
		std::printf("      rounds %ld: through a friend %ld, within 1.5 m %ld, 3 m %ld, 6 m %ld, 10 m %ld; ended within 6 m of one %ld; strikes on aircraft %ld, on a friend %ld;"
		            " gunners' kills to guns %d, seen struck first %d, shown %ld (%ld whose gunner's stream crossed a friend)\n",
		            W.Rounds, W.Through, W.Near15, W.Near3, W.Near6, W.Near10, W.EndsByFriend, W.Strikes, W.StrikesOnFriend, C.GunnerKills, C.GunnerKillsSeen, W.KillsShown, W.KillsCrossing);
		std::printf("      the core: gunners' bursts %d (%d struck); stream steps held %ld, for a friend %ld (%ld carrying a counted burst), mounts passed over %ld; counted bursts that waited %d"
		            " (losses %d), handed back %d (losses %d); losses held on for a line to clear %d, the named bomber's taken by another of her box %d; of the losses a friend held, struck %d,"
		            " with no strike %d; falls %d, losses to guns %d (seen struck first %d, from a burst before %d, with no strike %d)\n",
		            C.GunnerBursts, C.GunnerBurstsOn, C.HeldSteps, C.GunLineSteps, C.GunLineCarrying, C.GunLineSkips, C.GunLineBursts, C.GunLineKills, C.GunLineHanded, C.GunLineKillsHanded,
		            C.GunLineHeldOn, C.GunLineNamedElsewhere, C.GunLineKillsStruck, C.GunLineKillsUnstruck,
		            C.Falls, C.ToGuns, C.ToGunsStruck, C.ToGunsLate, C.ToGunsUnseen);
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::fprintf(stderr, "usage: air_gun_line_test <recording.json> [more recordings]\n");
		return 2;
	}
	int Plays = 2;
	if (const char* P = std::getenv("AIR_GUN_LINE_PLAYS")) Plays = std::max(1, std::atoi(P));
	const bool bTell = std::getenv("AIR_GUN_LINE_TELL") != nullptr;
	// (AIR_GUN_LINE_WANT_KILLS=1, as run.sh flies its fixture whose battle counts gunners' kills: the recording must give
	// the kill rows below kills to judge, and the row on must have flown its waits for a friend's line, not passed them as
	// 0 of 0)
	const bool bWantKills = std::getenv("AIR_GUN_LINE_WANT_KILLS") && std::string(std::getenv("AIR_GUN_LINE_WANT_KILLS")) == "1";
	int Failed = 0;
	// The hold of a loss whose time is up while a window bears on its fighter with a friend in its line (Show::Advance,
	// Show::LineWaits): GiveGunners marks it in one frame's FireGuns, and Advance reads the mark the next frame, its clock
	// a frame's air time on. No recording's play comes to it, so it is asked here: it must read the mark of the frame
	// before at every pace the game runs, 60 and 30 frames a second at x1 (0.033 and 0.067 air s a frame), x4 at 30 and
	// at 10 or fewer (0.133; 0.4, AirDesk's real step held to 0.1 s), the x10 run home at 60 and at 10 (0.333, 2.0); and
	// never a mark older than the frame before by more than a tenth of a second, nor none (-1).
	{
		std::string Bad;
		for (const double AirDt : { 2.0 / 60.0, 2.0 / 30.0, 4.0 / 30.0, 0.4, 20.0 / 60.0, 2.0 })
		{
			const double Marked = 700.0, Next = Marked + AirDt;
			char Buf[96];
			std::snprintf(Buf, sizeof Buf, " %.3f", AirDt);
			if (!AirShow::Show::LineWaits(Marked, Next, AirDt)) Bad += std::string(Buf) + " (the frame before's mark not read)";
			if (AirShow::Show::LineWaits(Marked, Next + AirDt + 0.11, AirDt)) Bad += std::string(Buf) + " (a mark a frame and 0.11 s older than that read)";
			if (AirShow::Show::LineWaits(-1.0, Next, AirDt)) Bad += std::string(Buf) + " (no mark read)";
		}
		std::printf("%s the hold of a loss whose time is up reads the window's mark of the frame before at every pace (0.033 to 2.0 air s a frame)%s\n", Bad.empty() ? "ok  " : "FAIL",
		            Bad.empty() ? "" : (": at" + Bad).c_str());
		Failed += Bad.empty() ? 0 : 1;
	}
	// The mend as the game has it (AIR_GUN_LINE_SOURCE: Source/TheaterCommand, as run.sh sets it). Text, not compiled
	// here. The design director ruled the gunners' hold a fault mended (28 November 2026 02:14Z): on for everyone, with no
	// row of the Battle rules card. So no "flyGunLine" row on the card, and the "fly" rows still never sent to the land
	// rules; the air battle never sets it, and says it in the log as each battle opens (a recording's and a live one's);
	// the flight core's switch on unless a test sets it off.
	if (const char* Source = std::getenv("AIR_GUN_LINE_SOURCE"))
	{
		auto Text = [](const std::string& File)
		{
			std::ifstream F(File, std::ios::binary);
			std::stringstream Out;
			Out << F.rdbuf();
			return Out.str();
		};
		auto Count = [](const std::string& In, const std::string& What)
		{
			int N = 0;
			for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + 1)) ++N;
			return N;
		};
		const std::string Rules = Text(std::string(Source) + "/Battle/LandLive.cpp"), Battle = Text(std::string(Source) + "/Battle/AirBattle.cpp"), Core = Text(std::string(Source) + "/Battle/AirShow.h");
		const bool bCard = Count(Rules, "flyGunLine") == 0 && Count(Rules, "GunLine") == 0 && Count(Rules, "RuleKey.StartsWith(TEXT(\"fly\"), ESearchCase::CaseSensitive)") == 1;
		const bool bRead = Count(Battle, "GunLineSay(S.Show);") == 2 && Count(Battle, "SetGunLine(") == 0 && Count(Battle, "flyGunLine") == 0;
		const bool bCore = Count(Core, "bool bGunLine = true;") == 1 && Count(Core, "bool bGunLine = false;") == 0;
		std::printf("the mend in the game's source: %s no row on the Battle rules card (a fault mended, on for everyone); %s the air battle never sets it, and says it as each battle opens; %s the flight core's"
		            " switch on unless a test sets it off\n", bCard ? "ok  " : "FAIL", bRead ? "ok  " : "FAIL", bCore ? "ok  " : "FAIL");
		Failed += (bCard ? 0 : 1) + (bRead ? 0 : 1) + (bCore ? 0 : 1);
	}
	for (int A = 1; A < Argc; ++A)
	{
		const std::string Path = Argv[A];
		std::ifstream In(Path, std::ios::binary);
		if (!In)
		{
			std::fprintf(stderr, "cannot read %s\n", Path.c_str());
			return 2;
		}
		std::stringstream Buffer;
		Buffer << In.rdbuf();
		AirFeed::Recording Rec;
		std::string Error;
		if (!AirFeed::ReadRecording(Buffer.str(), Rec, Error) || Rec.Views.empty())
		{
			std::fprintf(stderr, "%s: %s\n", Path.c_str(), Error.c_str());
			return 2;
		}
		// (the air show test's setting: its eye over the target, the board's ground where there is no stage, the deck)
		Setting Set;
		Set.Eye = Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		const std::shared_ptr<const AirGround::BoardLand> BoardGround =
			Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		const bool bBoardGround = BoardGround && !BoardGround->IsEmpty();
		if (bBoardGround) Set.Ground = [BoardGround](double X, double Y) { return BoardGround->At(X, Y); };
		AirSky::Placing SkyHere = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
		if (bBoardGround)
		{
			SkyHere.Ground = Set.Ground;
			SkyHere.GroundTop = AirGround::BoardLand::LandHigh;
		}
		const auto Sky = std::make_shared<const AirSky::Field>(AirSky::Lay(Rec.Board.Cloud, SkyHere));
		Set.CloudTop = Sky->DeckTop;
		if (Sky->DeckTop > 0.0)
		{
			Set.DeckAt = [Sky](double X, double Y)
			{
				AirShow::DeckSpan Here;
				Here.Hide = Sky->DeckAt(X, Y, &Here.Foot);
				return Here;
			};
			Set.DeckReach = AirSky::Reach * 5.0 / 6.0;
		}
		std::printf("%s: the gunners' line of fire (row flyGunLine), %d plays each way\n", Rec.Key.c_str(), Plays);
		std::vector<LineWatch> Off, On;
		const int Only = std::getenv("AIR_GUN_LINE_ONLY") ? std::atoi(std::getenv("AIR_GUN_LINE_ONLY")) : 0; // (a play alone, to look into it)
		for (int K = 0; K < Plays; ++K)
		{
			if (Only > 0 && K + 1 != Only) continue;
			const uint64_t Seed = (Rec.Seed ? Rec.Seed : 238) + static_cast<uint64_t>(K) * 7919;
			const double Fps = K < 2 ? 60.0 : 30.0;
			Off.push_back(Fly(Rec, Set, Seed, Fps, false, bTell && std::string(std::getenv("AIR_GUN_LINE_TELL")) == "2"));
			On.push_back(Fly(Rec, Set, Seed, Fps, true, bTell));
			std::printf("  play %d\n", K + 1);
			Report("row off", Off.back());
			Report("row on ", On.back());
		}
		auto Sum = [](const std::vector<LineWatch>& Ws, auto Field)
		{
			long All = 0;
			for (const LineWatch& W : Ws) All += static_cast<long>(Field(W));
			return All;
		};
		const long OffFrames = Sum(Off, [](const LineWatch& W) { return W.Frames; }), OnFrames = Sum(On, [](const LineWatch& W) { return W.Frames; });
		const long OffCross = Sum(Off, [](const LineWatch& W) { return W.CrossIn + W.CrossBeyond; }), OnCross = Sum(On, [](const LineWatch& W) { return W.CrossIn + W.CrossBeyond; });
		const long OnCross3 = Sum(On, [](const LineWatch& W) { return W.Cross3; });
		const long OffStreams = Sum(Off, [](const LineWatch& W) { return W.StreamsCrossing; }), OnStreams = Sum(On, [](const LineWatch& W) { return W.StreamsCrossing; });
		const long OffNear = Sum(Off, [](const LineWatch& W) { return W.Through + W.Near15 + W.Near3; }), OnNear = Sum(On, [](const LineWatch& W) { return W.Through + W.Near15 + W.Near3; });
		const long OffEnds = Sum(Off, [](const LineWatch& W) { return W.EndsByFriend; }), OnEnds = Sum(On, [](const LineWatch& W) { return W.EndsByFriend; });
		const long OnFriendStrikes = Sum(On, [](const LineWatch& W) { return W.StrikesOnFriend; }) + Sum(Off, [](const LineWatch& W) { return W.StrikesOnFriend; });
		const long OffMounts = Sum(Off, [](const LineWatch& W) { return W.MountFrames; }), OnMounts = Sum(On, [](const LineWatch& W) { return W.MountFrames; });
		const long OffSees = Sum(Off, [](const LineWatch& W) { return SeesOf(W.Check); }), OnSees = Sum(On, [](const LineWatch& W) { return SeesOf(W.Check); });
		const long OffKills = Sum(Off, [](const LineWatch& W) { return W.Check.GunnerKills; });
		const long OffSeen = Sum(Off, [](const LineWatch& W) { return W.Check.GunnerKillsSeen; }), OnSeen = Sum(On, [](const LineWatch& W) { return W.Check.GunnerKillsSeen; });
		const long OffKillsCrossing = Sum(Off, [](const LineWatch& W) { return W.KillsCrossing; }), OnKillsCrossing = Sum(On, [](const LineWatch& W) { return W.KillsCrossing; });
		const long OnWaited = Sum(On, [](const LineWatch& W) { return W.Check.GunLineKills; }), OnHanded = Sum(On, [](const LineWatch& W) { return W.Check.GunLineKillsHanded; });
		const long OnHeldStruck = Sum(On, [](const LineWatch& W) { return W.Check.GunLineKillsStruck; }), OnHeldUnstruck = Sum(On, [](const LineWatch& W) { return W.Check.GunLineKillsUnstruck; });
		const long OffFalls = Sum(Off, [](const LineWatch& W) { return W.Check.Falls; }), OnFalls = Sum(On, [](const LineWatch& W) { return W.Check.Falls; });
		const long OnSkips = Sum(On, [](const LineWatch& W) { return W.Check.GunLineSkips; });
		const long OnHandedAll = Sum(On, [](const LineWatch& W) { return W.Check.GunLineHanded; });
		// (the row on's hand-backs timed by its marks, over the plays together)
		HandTiming Timed;
		double Wait = 0.75;
		for (const LineWatch& W : On)
		{
			const HandTiming One = TimeHandBacks(W, bTell);
			Timed.Handed += One.Handed;
			Timed.Early += One.Early;
			Timed.Stale += One.Stale;
			Timed.FromAim += One.FromAim;
			Timed.Least = std::min(Timed.Least, One.Least);
			Wait = W.Wait;
		}
		std::printf("  over the plays, off then on: gunners' stream frames %ld, %ld; crossing a friend %ld (%s), %ld (%s); streams crossing a friend %ld, %ld; rounds through or within 3 m of one %ld, %ld;"
		            " ended within 6 m of one %ld, %ld; fire share %s, %s; gunners' kills seen struck first %ld, %ld of %ld; of the kills shown, their gunner's stream crossing a friend %ld, %ld;"
		            " with the row on, counted kills that waited for a friend %ld, handed to another window %ld, of all a friend held then struck %ld, shown with no strike %ld; falls %ld, %ld\n",
		            OffFrames, OnFrames, OffCross, Pc(OffCross, OffFrames).c_str(), OnCross, Pc(OnCross, OnFrames).c_str(), OffStreams, OnStreams, OffNear, OnNear, OffEnds, OnEnds,
		            Pc(OffMounts, OffSees).c_str(), Pc(OnMounts, OnSees).c_str(), OffSeen, OnSeen, OffKills, OffKillsCrossing, OnKillsCrossing, OnWaited, OnHanded, OnHeldStruck, OnHeldUnstruck, OffFalls, OnFalls);
		struct Row
		{
			std::string Name;
			bool bOk;
			std::string Got, Want;
		};
		const long SeenFloor = OffSeen - (OffSeen + 9) / 10;
		std::vector<Row> Rows = {
			{ "row on: no gunner fires with a friend in his line", OnCross3 == 0, std::to_string(OnCross3) + " stream frames of " + std::to_string(OnFrames), "0 within 3 m of her reach (the row holds at 5)" },
			{ "row on: no gunner's round is drawn through or by a friend", OnNear == 0, std::to_string(OnNear) + " rounds through or within 3 m of a friend's airframe", "0" },
			{ "no strike is drawn on a friend", OnFriendStrikes == 0, std::to_string(OnFriendStrikes) + ", off and on", "0" },
			{ "row on: the gunners' kills the battle counted are still seen struck first", OnSeen >= SeenFloor, std::to_string(OnSeen) + " (off " + std::to_string(OffSeen) + ")",
			  "at least " + std::to_string(SeenFloor) + " (off, less one in ten for the dice)" },
			{ "row on: no gunners' kill the battle counted is lost to the hold", OnHeldUnstruck == 0,
			  std::to_string(OnHeldUnstruck) + " of " + std::to_string(OnHeldStruck + OnHeldUnstruck) + " a friend in a line held, shown with no strike", "0 (each struck by a window with a clear line)" },
			{ "a model falls as often either way", OnFalls == OffFalls, std::to_string(OnFalls) + " (off " + std::to_string(OffFalls) + ")", "the same" },
		};
		{
			// The hand-back's timing (FireGuns), from the core's marks: never sooner than GunLineWait after the later of the
			// hold's first frame and his true aim (not his ranging stream before it), and only while a friend held him the
			// frame before (not a hold left over after his line cleared). With AIR_GUN_LINE_WANT_KILLS the fixture must
			// hand one back, and the marks must count every hand-back the core counts, so neither row passes as 0 of 0.
			char Buf[64];
			std::snprintf(Buf, sizeof Buf, "%.2f", Wait);
			const std::string WaitS = Buf;
			std::snprintf(Buf, sizeof Buf, "%+.3f", Timed.Handed > 0 ? Timed.Least : 0.0);
			const bool bSeen = Timed.Handed == OnHandedAll && (!bWantKills || Timed.Handed > 0);
			const std::string Seen = bWantKills ? ", and at least 1 handed back" : "";
			const std::string Of = " of " + std::to_string(Timed.Handed) + " handed back (the core counts " + std::to_string(OnHandedAll) + ")";
			Rows.push_back({ "row on: a burst is handed back only once a friend has held its gunner " + WaitS + " s, counted from his true aim if that is later", bSeen && Timed.Early == 0,
			                 std::to_string(Timed.Early) + Of + " came sooner; " + std::to_string(Timed.FromAim) + " counted from his true aim; the least time to spare " + Buf + " s",
			                 "0 sooner" + Seen });
			Rows.push_back({ "row on: a burst is handed back only while a friend held its gunner the frame before", bSeen && Timed.Stale == 0,
			                 std::to_string(Timed.Stale) + Of + " with no friend holding him the frame before", "0" + Seen });
		}
		if (bWantKills)
		{
			// (the kill rows above judge something: the battle counts gunners' kills in these plays; and with the row on a
			// window was passed over for a friend in its line to a counted fighter, GiveGunners, a counted burst waited
			// for one, FireGuns, and one was handed back to be taken up by a window with a clear line)
			Rows.push_back({ "the battle counts gunners' kills here (AIR_GUN_LINE_WANT_KILLS)", OffKills > 0, std::to_string(OffKills) + " over the plays",
			                 "at least 1, or the kill rows above pass as 0 of 0" });
			Rows.push_back({ "row on: windows passed over for a friend in their line, counted bursts that waited for one, bursts handed back", OnSkips > 0 && OnWaited > 0 && OnHandedAll > 0,
			                 std::to_string(OnSkips) + " windows, " + std::to_string(OnWaited) + " bursts, " + std::to_string(OnHandedAll) + " handed back", "at least 1 of each" });
		}
		for (const Row& R : Rows)
		{
			std::printf("  %s %s: %s (want %s)\n", R.bOk ? "ok  " : "FAIL", R.Name.c_str(), R.Got.c_str(), R.Want.c_str());
			Failed += R.bOk ? 0 : 1;
		}
	}
	return Failed ? 1 : 0;
}
