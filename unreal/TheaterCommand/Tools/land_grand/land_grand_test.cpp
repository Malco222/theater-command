// The two cameras that show how big a land battle is, tried on whole battles with no engine (Tools/land_grand/run.sh):
// the opening from among his men up to the command view (Battle/LandReveal, the trial word "grandopen") and the film's
// grand shots (Battle/LandEyeGrand.cpp, "grandshots"). For every frame of each: never under the ground, in a thing or in a
// man, no kick, no cut in the middle, and what it cost.
//
// Usage: land_grand_test check <recording.json or live folder> ...
//        land_grand_test dump <battle> <side 0|1> reveal <battle second> <file> [battle seconds a real second, 0.5]
//        land_grand_test dump <battle> <side 0|1> line|rise|charge|barrage <not before this battle second> <file> [pace]
//        land_grand_test look <battle> <dump file> <picture name before -0.pgm> [how many, 6] [how wide, 480]
// A dump is one line a frame, 60 a real second: the battle second, the eye x y z, the look x y z (field metres: x east, y
// north, z up over the field's own nought), the VERTICAL field of view in degrees. Lines beginning with # are words.
#include "grand_ground.h"
#include "Battle/LandDay.h"
#include "Battle/LandGeneralEye.h"
#include "Battle/LandReveal.h"

#include <chrono>
#include <cstdarg>
#include <cstdlib>

using namespace Grand;

namespace
{
	int Failed = 0, Checked = 0;
	void Check(bool bOk, const std::string& What)
	{
		++Checked;
		if (bOk) return;
		++Failed;
		std::printf("  FAILED: %s\n", What.c_str());
	}

	std::string Say(const char* Form, ...) __attribute__((format(printf, 1, 2)));
	std::string Say(const char* Form, ...)
	{
		char Out[600];
		va_list Args;
		va_start(Args, Form);
		std::vsnprintf(Out, sizeof Out, Form, Args);
		va_end(Args);
		return Out;
	}

	double Since(std::chrono::steady_clock::time_point From)
	{
		return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
	}

	std::string NameFrom(std::string Path)
	{
		while (!Path.empty() && Path.back() == '/') Path.pop_back();
		Path = Path.substr(Path.find_last_of('/') + 1);
		return Path.size() > 5 && Path.compare(Path.size() - 5, 5, ".json") == 0 ? Path.substr(0, Path.size() - 5) : Path;
	}

	/** How a run of frames moves: the most of each, and where the lens came nearest to what. */
	struct Moves
	{
		double Speed = 0.0, Push = 0.0, Turn = 0.0, TurnPush = 0.0;
		double Clear = 1e9, Man = 1e9, Vehicle = 1e9;
		int Frames = 0, Within = 0, Under = 0, Shut = 0;
		Vec Eye1, Eye2, Way1, Way2;
		int Run = 0;

		void Cut() { Run = 0; }
		void Frame(const Ground& G, const LandEye::Pose& P, double T, double Dt)
		{
			const Vec Way = (P.Look - P.Eye).Unit();
			if (Run >= 1)
			{
				Speed = std::max(Speed, (P.Eye - Eye1).Length() / Dt);
				Turn = std::max(Turn, (Way - Way1).Length() / Dt / Deg);
			}
			if (Run >= 2)
			{
				Push = std::max(Push, ((P.Eye - Eye1) - (Eye1 - Eye2)).Length() / (Dt * Dt));
				TurnPush = std::max(TurnPush, ((Way - Way1) - (Way1 - Way2)).Length() / (Dt * Dt) / Deg);
			}
			Eye2 = Eye1;
			Eye1 = P.Eye;
			Way2 = Way1;
			Way1 = Way;
			++Run;
			++Frames;
			const double Over = P.Eye.Z - G.World.Height(P.Eye.X, P.Eye.Y);
			Clear = std::min(Clear, Over);
			if (Over < 0.5) ++Under;
			if (Over < 12.0 && !G.World.Free(P.Eye)) ++Within;
			// (a thing: the point itself and a ring of 0.9 m round it)
			bool bShut = Over < 32.0 && G.World.Solid(P.Eye, -1) == 2;
			for (int K = 0; K < 12 && !bShut && Over < 32.0; ++K)
				bShut = G.World.Solid(P.Eye + Vec(std::sin(K * Pi / 6.0) * 0.9, std::cos(K * Pi / 6.0) * 0.9, K % 3 == 0 ? 0.4 : 0.0), -1) == 2;
			if (bShut) ++Shut;
			if (Over > 4.6) return;
			for (const LandFeed::Track& Tr : G.Rec.Tracks)
			{
				if (Tr.bTwin || Tr.At.empty() || Tr.Start() > T || (Tr.Out >= 0.0 && Tr.Out <= T)) continue;
				const LandFeed::Spot S = LandFeed::SpotAt(Tr, T);
				const double Gap = std::hypot(S.X - P.Eye.X, S.Y - P.Eye.Y);
				if (Gap > 60.0) continue;
				if (Tr.IsVehicle()) { Vehicle = std::min(Vehicle, Gap); continue; }
				const LandFeed::Change* const C = LandFeed::ChangeAt(Tr, T);
				if (C && C->Pose == "mounted") continue;
				const bool bLow = (Tr.Fell >= 0.0 && Tr.Fell <= T) || (C && (C->Pose == "fire_prone" || C->Pose == "hide" || C->Pose == "observe" || C->Pose == "crawl" || C->Pose == "cower" || C->Pose == "lmg_burst"));
				if (Over < (bLow ? 0.9 : 2.1)) Man = std::min(Man, Gap);
			}
		}
		std::string Words() const
		{
			return Say("eye %.1f m/s, push %.1f m/s2, turn %.1f deg/s, its push %.1f deg/s2; least over the ground %.2f m, man %.1f m, vehicle %.1f m", Speed, Push, Turn, TurnPush, Clear, std::min(Man, 99.0), std::min(Vehicle, 99.0));
		}
	};

	/** Of his men (and guns and tanks) in the end's picture within 250 m of its eye, how many the sun is laid over
	 * (LandReveal::SunAt; 1 with none there). */
	double SunnyShare(const Ground& G, const LandReveal::Plan& Move, int Side, double T)
	{
		const Vec Sun = LandReveal::SunAt(Move);
		Vec Way = Move.End.Look - Move.End.Eye;
		Way.Z = 0.0;
		Way = Way.Unit();
		int Seen = 0, Lit = 0;
		for (const LandFeed::Track& Tr : G.Rec.Tracks)
		{
			const LandFeed::Block* const B = G.Rec.BlockOf(Tr.Block);
			if (Tr.bTwin || Tr.At.empty() || Tr.Start() > T || !B || B->Side != Side) continue;
			const LandFeed::Spot S = LandFeed::SpotAt(Tr, T);
			const Vec Off(S.X - Move.End.Eye.X, S.Y - Move.End.Eye.Y, 0.0);
			const double Far = Off.Length();
			if (Far > 250.0 || Off.Dot(Way) < 0.6 * Far) continue;
			++Seen;
			Lit += std::hypot(S.X - Sun.X, S.Y - Sun.Y) < LandDay::ShadeClear ? 1 : 0;
		}
		return Seen > 0 ? static_cast<double>(Lit) / Seen : 1.0;
	}

	/** His own eye as the battle opens, and the opening of the row "grandopen": all that LandBattleCommand.cpp does. */
	struct Opening
	{
		LandGeneralEye::Eye Own;
		LandGeneralEye::OpenShot End;
		LandEye::Pose Rest;
		LandReveal::Plan Move;
		double EndMs = 0.0, FindMs = 0.0;

		bool Find(Ground& G, int Side, double T, double Pace)
		{
			G.Place(T);
			Vec Middle;
			int N = 0;
			for (const LandFeed::Track& Tr : G.Rec.Tracks)
			{
				const LandFeed::Block* const B = G.Rec.BlockOf(Tr.Block);
				if (Tr.bTwin || Tr.At.empty() || Tr.Start() > T || !B || B->Side != Side) continue;
				const LandFeed::Spot S = LandFeed::SpotAt(Tr, T);
				Middle = Middle + Vec(S.X, S.Y, 0.0);
				++N;
			}
			if (N == 0) return false;
			Middle = Middle * (1.0 / N);
			LandGeneralEye::Settings Set;
			Set.bLowByHand = Set.bStopShort = Set.bUnitLead = true;
			const double Facing = Side == 0 ? 0.0 : Pi;
			Own.Begin(G.Rec, G.World, Middle, Facing, 250.0, Set);
			auto From = std::chrono::steady_clock::now();
			End = LandReveal::FindEnd(G.Rec, Side, T, Facing, G.World, Set);
			EndMs = Since(From);
			if (!End.bFound) return false;
			From = std::chrono::steady_clock::now();
			Move = LandReveal::FindWhole(G.Rec, Side, T, Pace, Facing, G.World, Own, End, Set);
			Rest = Move.End;
			FindMs = Since(From);
			return true;
		}
	};

	bool Same(const LandEye::Pose& A, const LandEye::Pose& B)
	{
		return A.Eye.X == B.Eye.X && A.Eye.Y == B.Eye.Y && A.Eye.Z == B.Eye.Z && A.Look.X == B.Look.X && A.Look.Y == B.Look.Y && A.Look.Z == B.Look.Z && A.Fov == B.Fov && A.Roll == B.Roll;
	}

	/** Whether the cameras take every building of a city for as tall as its model stands: a lens beside a roof has a wall
	 * before it (Solid), and nobody behind the house is seen through it (Open). They took all for 7 m, and an opening in a
	 * ruined city ended with a gable over half the picture. */
	void CheckHouses(const std::string& Path)
	{
		Ground G;
		if (!G.Read(Path)) return;
		int Tall = 0, Low = 0, Asked = 0, Through = 0, Seen = 0;
		double Highest = 0.0;
		for (int K = 0; K < static_cast<int>(LandField::Base::Count); ++K)
		{
			const LandField::BaseMesh& Model = G.Field->BaseOf(static_cast<LandField::Base>(K));
			if (Model.Name.rfind("CityRow", 0) != 0) continue;
			for (const LandField::Placed& One : G.Field->Instances(static_cast<LandField::Base>(K)))
			{
				const double High = static_cast<double>(Model.Height) * static_cast<double>(One.ScaleZ);
				if (High < 9.0) continue;
				++Tall;
				Highest = std::max(Highest, High);
				if (G.Field->HouseTopAt(One.X, One.Y) < High - 0.1) ++Low;
			}
		}
		// (under the eaves at all four corners, where the round shape that stood for a house let the lens in)
		for (const LandField::HouseFoot& Foot : G.Field->HouseFeet())
		{
			if (G.Field->HouseTopAt(Foot.X, Foot.Y) < 9.0) continue;
			const double Along = 0.42 * Foot.Long, Across = 0.42 * Foot.Deep, C = std::cos(Foot.Yaw), S = std::sin(Foot.Yaw);
			for (int Corner = 0; Corner < 4; ++Corner)
			{
				const double U = (Corner & 1) != 0 ? Along : -Along, V = (Corner & 2) != 0 ? Across : -Across;
				const Vec At(Foot.X + U * C - V * S, Foot.Y + U * S + V * C, 0.0);
				const double Top = G.Field->HouseTopAt(At.X, At.Y);
				if (Top < 9.0) continue;
				++Asked;
				const Vec Under(At.X, At.Y, G.World.Height(At.X, At.Y) + 0.9 * Top);
				if (G.World.Solid(Under, -1) != static_cast<int>(LandSight::Hit::Thing)) ++Through;
				if (G.World.Open(Under + Vec(-12.0, 0.0, 0.0), Under + Vec(12.0, 0.0, 0.0))) ++Seen;
			}
		}
		if (Tall == 0) return;
		std::printf("Houses of %s: %d of a city's, up to %.1f m tall\n", Path.c_str(), Tall, Highest);
		Check(Low == 0, Say("%d of %d houses stand higher than the cameras are told", Low, Tall));
		Check(Asked >= 3 * Tall && Through == 0, Say("a lens goes through the upper floors at %d of %d houses' corners", Through, Asked));
		Check(Seen == 0, Say("the cameras see through the upper floors at %d of %d houses' corners", Seen, Asked));
	}

	void CheckOpening(const std::string& Path)
	{
		Ground G;
		if (!G.Read(Path)) { ++Failed; return; }
		const bool bLive = !G.Pieces.empty();
		std::printf("The opening from among his men, %s:\n", NameFrom(Path).c_str());
		// (a live battle opens at its beginning; a recording's middle as well, men deployed and marching, and under fire)
		for (const double T : bLive ? std::vector<double>{ 0.0, 3.0 } : std::vector<double>{ 0.0, 20.0, 44.0, 62.0, 90.0, 140.0 })
		{
			G.Grow(T);
			for (const int Side : { 0, 1 })
			{
				const std::string Where = Say("%s, side %d at %.0f s", NameFrom(Path).c_str(), Side, T);
				Opening O;
				const bool bEnd = O.Find(G, Side, T, 0.5);
				Check(bEnd, Where + ": no place to end");
				if (!bEnd) continue;
				Check(O.Move.bFound, Where + ": no way found");
				if (!O.Move.bFound) continue;
				// (where he takes command as the battle opens, which is when the game does this, he sees men, not specks: so many of his stand 15 lines or taller on a window 863 high,
				// out of the corn and with nothing between, at the moment the crane comes to rest: ten seconds at half life's pace on, which is when FindEnd looks at them)
				const double Rests = T + 0.5 * O.Move.Seconds;
				int Large = 0, Whole = 0;
				for (const LandFeed::Track& Tr : G.Rec.Tracks)
				{
					const LandFeed::Block* const B = G.Rec.BlockOf(Tr.Block);
					if (Tr.bTwin || Tr.At.empty() || Tr.IsVehicle() || Tr.Start() > Rests || (Tr.Fell >= 0.0 && Tr.Fell <= Rests) || !B || B->Side != Side) continue;
					++Whole;
					const LandFeed::Spot S = LandFeed::SpotAt(Tr, Rests);
					const Vec At(S.X, S.Y, G.World.Height(S.X, S.Y) + 1.2);
					if (G.World.Growth(S.X, S.Y) > 0.9 || !LandEye::InPicture(O.Rest, At) || !G.World.Open(O.Rest.Eye, At)) continue;
					Large += 1.75 * 863.0 / (2.0 * (At - O.Rest.Eye).Length() * std::tan(0.5 * O.Rest.Fov * Deg)) >= 15.0 ? 1 : 0;
				}
				std::printf("  side %d at %5.1f s: ends %.0f m up, %d of his %d men large there\n", Side, T, O.Rest.Eye.Z - G.World.Height(O.Rest.Eye.X, O.Rest.Eye.Y), Large, Whole);
				Check(T > 1.0 || Large >= std::min(24, Whole / 20), Where + Say(": it ends on %d men large enough to be men, of %d", Large, Whole));
				Moves M;
				const double Dt = 1.0 / 60.0;
				double Away = 0.0, AwayWas = 0.0, AwayAt = -1.0;
				LandReveal::Runner Run;
				Run.Begin(O.Move);
				bool bCutOnce = true, bAwayDown = true, bAwayUp = true, bFirst = true;
				LandEye::Pose Last;
				for (double Real = 0.0; Run.On() && Real < 20.0; Real += Dt)
				{
					const LandEye::Pose Own = O.Own.Update(LandGeneralEye::Input(), Dt, T);
					Last = Run.Update(bFirst ? 0.0 : Dt, Own, Away);
					bCutOnce = bCutOnce && Last.bCut == (bFirst && Run.On());
					bFirst = false;
					// (his screen goes over the first Gone seconds, never a frame of the move with all of it, and comes
					// back over the last Back)
					const bool bGoing = Real <= O.Move.Gone + 0.5 * Dt;
					if (bGoing) bAwayUp = bAwayUp && Away > 0.0 && Away >= AwayWas - 1e-12;
					else
					{
						if (Away < 1.0 && AwayAt < 0.0) AwayAt = Real;
						bAwayDown = bAwayDown && Away <= std::max(AwayWas, 1.0) + 1e-12 && (AwayAt < 0.0 || Away <= AwayWas + 1e-12);
						if (std::abs(Run.Real() - (O.Move.Seconds - O.Move.Back)) > 1e-6) Check(Run.Closing() == (Run.On() && Away < 1.0), Where + ": it does not say that it closes");
					}
					AwayWas = Away;
					const double Now = T + Real * 0.5;
					if (bLive) G.Grow(Now);
					// (men and vehicles stand in the way as things do: placed where they are that moment, ten times a second)
					if (M.Frames % 6 == 0) G.Place(Now);
					M.Frame(G, Last, Now, Dt);
					if (!Run.On()) Check(Same(Last, Own) && Same(O.Own.Current(), O.Rest), Where + ": it does not end on his own view to the bit");
				}
				std::printf("  side %d at %5.1f s: %s, %d men near%s, %d ways flown; view %.1f ms, way %.1f ms; %s\n", Side, T, LandReveal::NameOf(O.Move.From), O.Move.Men, O.Move.Vehicle >= 0 ? " and a vehicle" : "", O.Move.Tried, O.EndMs, O.FindMs, M.Words().c_str());
				Check(!Run.On() && Away == 0.0, Where + ": it did not end");
				Check(bCutOnce, Where + ": a cut in the middle, or none as it begins");
				Check(bAwayUp, Where + ": the screen does not go as it begins");
				Check(bAwayDown && AwayAt > O.Move.Seconds - O.Move.Back - 0.05 && AwayAt < O.Move.Seconds - O.Move.Back + 0.5, Where + ": the screen comes back at the wrong time");
				Check(M.Under == 0 && M.Within == 0 && M.Shut == 0, Where + Say(": in the ground or a thing (%d under, %d in a house or bank, %d at a thing)", M.Under, M.Within, M.Shut));
				Check(M.Man >= 1.4, Where + Say(": a man %.2f m from the lens", M.Man));
				Check(M.Vehicle >= 4.0, Where + Say(": a vehicle %.2f m from the lens", M.Vehicle));
				Check(M.Speed < 75.0 && M.Push < 60.0 && M.Turn < 20.0 && M.TurnPush < 12.0, Where + ": it lurches: " + M.Words());
				Check(O.Move.From != LandReveal::Start::Among || O.Move.Men >= 1, Where + ": among the men with none in the picture");
				Check(SunnyShare(G, O.Move, Side, T) > 0.99, Where + Say(": %.0f %% of the men near before its end lie outside the clear disc of the clouds' shadows", 100.0 * (1.0 - SunnyShare(G, O.Move, Side, T))));

				// His hand on it: the rest of the way in TakeOver, along the way that is known to be clear, and his own view
				// moving meanwhile as he drags it.
				for (const double At : { 0.0, 1.3, 3.4, 5.2, 7.7, 9.6 })
				{
					Opening Q = O;
					LandReveal::Runner Taken;
					Taken.Begin(Q.Move);
					Moves Mt;
					double Real = 0.0, Until = -1.0, Aw = 0.0, Was = 1.0;
					bool bDown = true;
					Vec E1, E2;
					double Jolt = 0.0, Rest = 0.0;
					int N = 0;
					for (int K = 0; Taken.On() && K < 2000; ++K, Real += Dt)
					{
						if (Until < 0.0 && Real >= At)
						{
							Taken.Take();
							Until = Real + Q.Move.TakeOver;
							Rest = (E1 - Q.Own.Current().Eye).Length();
						}
						LandGeneralEye::Input In;
						const LandEye::Pose Own = Q.Own.Update(In, Dt, T);
						const LandEye::Pose P = Taken.Update(K == 0 ? 0.0 : Dt, Own, Aw);
						bDown = bDown && (Until < 0.0 || Aw <= Was + 1e-12);
						Was = Aw;
						// (the step of its speed as he takes it, against how fast the rest has to go)
						if (N >= 2 && std::abs(Real - Until + Q.Move.TakeOver) < 0.5 * Dt) Jolt = ((P.Eye - E1) - (E1 - E2)).Length() / Dt;
						E2 = E1;
						E1 = P.Eye;
						++N;
						const double Over = P.Eye.Z - G.World.Height(P.Eye.X, P.Eye.Y);
						if (Over < 0.5 || (Over < 12.0 && !G.World.Free(P.Eye)) || G.World.Solid(P.Eye, -1) == 2) ++Mt.Shut;
					}
					Check(!Taken.On() && Real <= std::max(Until, Q.Move.TakeOver) + 0.05 && Aw == 0.0, Where + Say(": taken at %.1f s, not his within the time", At));
					Check(Mt.Shut == 0 && bDown, Where + Say(": taken at %.1f s, through a thing", At));
					// (what a way of that length with no speed at its ends needs in that time, a frame of it, and a little)
					Check(Jolt < 2.0 + 6.5 * Rest / (Q.Move.TakeOver * Q.Move.TakeOver) * Dt, Where + Say(": taken at %.1f s, a jolt of %.1f m/s", At, Jolt));
				}
			}
		}
	}

	struct Taken
	{
		LandEye::Director::GrandBeat Beat;
		Moves M;
		int Fore = -1; // (his own men seen near before a barrage, half a second into it)
	};

	/** His men within 45 m of the lens and in its picture who show a hand and more over what grows where they stand. */
	int SeenNear(const Ground& G, const LandEye::Pose& P, double T, int Side)
	{
		int N = 0;
		for (const LandFeed::Track& Tr : G.Rec.Tracks)
		{
			const LandFeed::Block* const B = G.Rec.BlockOf(Tr.Block);
			if (Tr.bTwin || Tr.IsVehicle() || Tr.At.empty() || Tr.Start() > T || (Tr.Fell >= 0.0 && Tr.Fell <= T) || (Tr.Out >= 0.0 && Tr.Out <= T) || !B || B->Side != Side) continue;
			const LandFeed::Spot S = LandFeed::SpotAt(Tr, T);
			if (std::hypot(S.X - P.Eye.X, S.Y - P.Eye.Y) > 45.0) continue;
			const LandFeed::Change* const C = LandFeed::ChangeAt(Tr, T);
			const bool bLow = C && (C->Pose == "fire_prone" || C->Pose == "hide" || C->Pose == "observe" || C->Pose == "crawl" || C->Pose == "cower" || C->Pose == "lmg_burst");
			const double Top = C && C->Cover == "trench" ? 0.8 : bLow ? 0.45 : C && (C->Pose == "fire_kneel" || C->Pose == "wait") ? 1.2 : 1.78;
			if (LandEye::InPicture(P, Vec(S.X, S.Y, G.World.Height(S.X, S.Y) + Top - 0.1), 1.0) && Top - G.World.Growth(S.X, S.Y) > 0.15) ++N;
		}
		return N;
	}

	/** The whole film of a battle with the grand shots on. Pace 0: a recording's film (twice life's clock up to ten seconds
	 * before the armies meet); else battle seconds a real second throughout, as his own battle plays. bFind: the row
	 * "findmen" with it and the camera there before a gun fires or a shell lands (Settings::bThere), as the game has it. */
	void CheckFilm(const std::string& Path, int Side, double Pace, bool bHide, bool bFind = true)
	{
		Ground G;
		if (!G.Read(Path)) { ++Failed; return; }
		LandEye::Settings Set;
		Set.Own = Side;
		Set.Seed = 11;
		Set.ChooseMs = 0.0;
		Set.bGrand = true;
		Set.bFindMen = bFind;
		Set.bThere = bFind;
		// (two of the other side's units on foot hidden from the player all battle long, as ones he has not found)
		std::vector<int> Hidden;
		if (bHide)
			for (const LandFeed::Block& B : G.Rec.Blocks)
				if (B.Side != Side && B.Kind == "inf" && Hidden.size() < 2) Hidden.push_back(B.Id);
		if (bHide) G.World.Hidden = [&Hidden](int Block) { return std::find(Hidden.begin(), Hidden.end(), Block) != Hidden.end(); };
		LandEye::Director Eye;
		G.Grow(0.0);
		G.Place(0.0);
		Eye.Begin(G.Rec, G.World, Set);
		std::vector<Taken> Shots;
		const double Dt = 1.0 / 60.0;
		double Battle = 0.0, Real = 0.0, Ms = 0.0, MsMost = 0.0, Focus = 0.0;
		long Frames = 0, StepsMost = 0;
		int Shown = 0, Wrong = 0, Named = 0;
		// (the shots gone to before something happens: whether the camera is still there as it does, and has it in the picture)
		size_t Asked = 0;
		int CutThen = 0, Still = 0, Seen = 0, Aims = 0, AimSeen = 0, OfHidden = 0;
		LandEye::Pose Last;
		while (!G.Over(Battle - 5.0) && Real < 900.0)
		{
			Battle += Dt * (Pace > 0.0 ? Pace : G.Rec.Contact >= 0.0 && Battle < G.Rec.Contact - 10.0 ? 2.0 : 0.5);
			Real += Dt;
			G.Grow(Battle);
			G.Place(Battle);
			if (Frames % 6 == 0) G.Burn(Battle, 6.0 * Dt);
			const long Steps = Eye.Steps();
			const auto From = std::chrono::steady_clock::now();
			const LandEye::Pose P = Eye.Update(Battle, Real, Dt);
			const double Took = Since(From);
			Ms += Took;
			MsMost = std::max(MsMost, Took);
			StepsMost = std::max(StepsMost, Eye.Steps() - Steps);
			++Frames;
			Last = P;
			const auto& There = Eye.ThereBeats();
			if (P.bCut) CutThen = Eye.Cuts();
			if (Asked < There.size() && Battle >= There.back().Land)
			{
				const LandEye::Director::ThereBeat& M = There.back();
				const LandFeed::Track& Tr = G.Rec.Tracks[static_cast<size_t>(M.Who)];
				const LandFeed::Spot S = LandFeed::SpotAt(Tr, Battle);
				if (P.Subject == M.Who && Eye.ThereNow() == M.Of && CutThen == Eye.Cuts())
				{
					++Still;
					if (LandEye::InPicture(P, Vec(S.X, S.Y, G.World.Height(S.X, S.Y) + 1.0), 1.0)) ++Seen;
					Aims += M.bAim ? 1 : 0;
					if (M.bAim && LandEye::InPicture(P, M.Aim + Vec(0.0, 0.0, 3.0), 1.0)) ++AimSeen;
				}
				if (std::find(Hidden.begin(), Hidden.end(), Tr.Block) != Hidden.end()) ++OfHidden;
				Asked = There.size();
			}
			if (Eye.GrandBeats().size() > Shots.size())
			{
				Shots.emplace_back();
				Named += P.bCut ? 0 : 1;
			}
			if (!Shots.empty()) Shots.back().Beat = Eye.GrandBeats().back();
			if ((P.Big != LandEye::Grand::None) != (Eye.GrandNow() != LandEye::Grand::None)) ++Named;
			if (P.Big == LandEye::Grand::None) continue;
			if (P.Shot != LandEye::Kind::Wide || P.Subject != -1) ++Named;
			Focus = std::max(Focus, P.Focus);
			Taken& Now = Shots.back();
			Now.M.Frame(G, P, Battle, Dt);
			if (Now.M.Frames == 30 && (P.Big == LandEye::Grand::Barrage || P.Big == LandEye::Grand::Blaze) && Now.Beat.Men > 0) Now.Fore = SeenNear(G, P, Battle, Side);
			if (bHide && Now.M.Frames % 15 == 1)
				for (const LandFeed::Track& Tr : G.Rec.Tracks)
				{
					if (Tr.bTwin || Tr.At.empty() || Tr.Start() > Battle || (Tr.Fell >= 0.0 && Tr.Fell <= Battle) || std::find(Hidden.begin(), Hidden.end(), Tr.Block) == Hidden.end()) continue;
					const LandFeed::Spot S = LandFeed::SpotAt(Tr, Battle);
					if (std::hypot(S.X - P.Eye.X, S.Y - P.Eye.Y) < 400.0 && LandEye::InPicture(P, Vec(S.X, S.Y, G.World.Height(S.X, S.Y) + 1.0), 0.5)) ++Shown;
				}
		}
		const std::string Where = Say("%s, side %d%s%s%s", NameFrom(Path).c_str(), Side, Pace > 0.0 ? ", life's pace" : "", bHide ? ", two units hidden" : "", bFind ? "" : ", findmen off");
		int Of[LandEye::Grands] = {};
		for (const Taken& S : Shots) ++Of[static_cast<int>(S.Beat.Of)];
		std::printf("The film, %s: %zu grand shots in %.0f real seconds (%d line, %d rise, %d charge, %d barrage, %d blaze) of %d shots; %d looks, %d places flown; %.3f ms a frame, most %.1f, most steps %ld\n",
			Where.c_str(), Shots.size(), Real, Of[1], Of[2], Of[3], Of[4], Of[5], Eye.Cuts(), Eye.GrandLooks(), Eye.GrandFlown(), Ms / static_cast<double>(std::max(1L, Frames)), MsMost, StepsMost);
		for (size_t K = 0; K < Shots.size(); ++K)
		{
			const LandEye::Director::GrandBeat& B = Shots[K].Beat;
			const double Ran = B.Left >= 0.0 ? B.Left - B.CutReal : Real - B.CutReal;
			std::printf("  %-7s at %5.1f s, real %5.1f: %4.1f s, lens %2.0f, unit %2d, %3d men %2d vehicles (large %d, %d), left for %s; %s\n", LandEye::NameOf(B.Of), B.Cut, B.CutReal, Ran, B.Lens, B.Block, B.Men, B.Vehicles, B.Tall, B.NearVehicles,
				B.Left >= 0.0 ? LandEye::NameOf(B.LeftWhy) : "the end", Shots[K].M.Words().c_str());
			const std::string Which = Where + Say(": the %s at %.1f s", LandEye::NameOf(B.Of), B.Cut);
			const Moves& M = Shots[K].M;
			Check(M.Under == 0 && M.Within == 0 && M.Shut <= 2, Which + Say(" in the ground or a thing (%d under, %d in a house or bank, %d at a thing)", M.Under, M.Within, M.Shut));
			Check(M.Man >= 1.2, Which + Say(" has a man %.2f m from the lens", M.Man));
			Check(M.Vehicle >= 4.5, Which + Say(" has a vehicle %.2f m from the lens", M.Vehicle));
			// (a recording's film goes from twice life's clock to life's in one step ten seconds before the armies meet, and
			// all that moves in any picture with it: his own battle has one clock throughout)
			const bool bClock = Pace <= 0.0 && B.Cut < G.Rec.Contact - 10.0 && B.Cut + 2.0 * Set.GrandLong + 3.0 > G.Rec.Contact - 10.0;
			Check(M.Speed < 6.0 && M.Push < 6.0 && M.Turn < 0.98 * B.Lens + 0.5 && (bClock || M.TurnPush < 16.0), Which + " lurches: " + M.Words());
			// (left short of seven seconds only for a shell or something at the lens, or a moment that comes before it)
			const bool bShort = B.LeftWhy == LandEye::Why::Burst || B.LeftWhy == LandEye::Why::Rescue;
			if (B.Left >= 0.0 && Ran < Set.GrandShort - 0.05 && !bShort) ++Wrong;
			Check(Ran <= Set.GrandLong + 1.2, Which + Say(" ran %.1f s", Ran));
			if (B.Of == LandEye::Grand::Line) Check(B.Tall <= Set.GrandTallMen && B.NearVehicles <= Set.GrandNearTanks, Which + " has too much large in it");
			if (B.Of == LandEye::Grand::Charge) Check(B.Vehicles >= Set.GrandTanks && B.NearVehicles <= Set.GrandNearTanks, Which + " has too few tanks, or too many near");
			if ((B.Of == LandEye::Grand::Barrage || B.Of == LandEye::Grand::Blaze) && Shots[K].Fore >= 0) Check(Shots[K].Fore >= 1, Which + Say(" is laid over his men (%d), and none is seen", B.Men));
			if (K == 0) continue;
			const LandEye::Director::GrandBeat& A = Shots[K - 1].Beat;
			Check(A.Of != B.Of, Which + " is of the same kind as the one before");
			Check(B.CutReal - A.CutReal >= Set.GrandSoonest - 0.05, Which + Say(" comes %.1f s after the one before", B.CutReal - A.CutReal));
		}
		const int There = static_cast<int>(Eye.ThereBeats().size());
		if (bFind)
		{
			int Up = 0, Shot = 0;
			for (const LandFeed::Track& Tr : G.Rec.Tracks)
			{
				if (Tr.bTwin || Tr.IsVehicle() || Tr.At.empty() || Tr.Start() > Battle || (Tr.Fell >= 0.0 && Tr.Fell <= Battle) || (Tr.Out >= 0.0 && Tr.Out <= Battle)) continue;
				const LandFeed::Spot S = LandFeed::SpotAt(Tr, Battle);
				const Vec At(S.X, S.Y, G.World.Height(S.X, S.Y) + 1.0);
				++Up;
				if ((At - Last.Eye).Length() < 200.0 && LandEye::InPicture(Last, At, 1.0)) ++Shot;
			}
			std::printf("  there first: %d shots, on the screen as it happened %d (%d in the picture; of %d places %d); the last picture: %d men of %d\n", There, Still, Seen, Aims, AimSeen, Shot, Up);
			// (a recording's film goes from twice life's clock to half of it, and what is seconds ahead with it: his own battle
			// has one clock throughout, and is held to it)
			if (Pace > 0.0)
			{
				Check(There >= Real / 40.0, Where + Say(": gone to hardly any moment before it happened (%d)", There));
				Check(Still * 10 >= There * 8, Where + Say(": left before it happened, %d of %d moments", There - Still, There));
				Check(Seen * 20 >= Still * 19 && AimSeen * 10 >= Aims * 9, Where + Say(": the moment out of the picture (%d of %d; its place %d of %d)", Still - Seen, Still, Aims - AimSeen, Aims));
			}
			Check(OfHidden == 0, Where + Say(": %d moments of units the player has not found", OfHidden));
			Check(Up < 60 || Shot >= 3, Where + Say(": the film ends on an empty field (%d men in it)", Shot));
		}
		else Check(There == 0, Where + ": moments gone to with the switch off");
		Check(Wrong == 0, Where + Say(": %d grand shots left early for nothing", Wrong));
		Check(Named == 0, Where + Say(": %d frames whose pose does not say what they are", Named));
		Check(Focus == 0.0, Where + ": a grand shot in shallow focus");
		Check(Shown == 0, Where + Say(": hidden men in the middle of a grand shot %d times", Shown));
		// (on the field with all its looks on, corn and grass hide more: hedged country gave four to eight in 590 s over twelve
		// throws of the dice, six on average, so one run of it is held to less)
		const bool bLooks = std::getenv("LAND_FIELD_TRIAL") != nullptr;
		Check(static_cast<double>(Shots.size()) >= Real / (bLooks ? 130.0 : 95.0), Where + ": hardly any grand shots");
		Check(StepsMost < 40000, Where + ": a frame's work ran away");
	}

	/** The switch off: nothing of it is asked. */
	void CheckOff(const std::string& Path)
	{
		Ground G;
		if (!G.Read(Path)) { ++Failed; return; }
		LandEye::Settings Set;
		Set.ChooseMs = 0.0;
		LandEye::Director Eye;
		G.Grow(0.0);
		G.Place(0.0);
		Eye.Begin(G.Rec, G.World, Set);
		Eye.AskGrand(LandEye::Grand::Rise);
		int Big = 0;
		for (int K = 1; K < 60 * 90; ++K)
		{
			G.Grow(K / 60.0 * 0.5);
			if (K % 6 == 1) G.Place(K / 60.0 * 0.5);
			Big += Eye.Update(K / 60.0 * 0.5, K / 60.0, 1.0 / 60.0).Big != LandEye::Grand::None ? 1 : 0;
		}
		Check(Big == 0 && Eye.GrandLooks() == 0 && Eye.GrandBeats().empty(), NameFrom(Path) + ": the switch off, a grand shot looked for");
	}

	void Line(std::FILE* F, double T, const LandEye::Pose& P)
	{
		std::fprintf(F, "%.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f\n", T, P.Eye.X, P.Eye.Y, P.Eye.Z, P.Look.X, P.Look.Y, P.Look.Z, P.Fov);
	}

	int Dump(const std::string& Path, int Side, const std::string& What, double From, const std::string& Out, double Pace)
	{
		Ground G;
		if (!G.Read(Path)) return 1;
		const double Dt = 1.0 / 60.0;
		if (What == "reveal")
		{
			G.Grow(From);
			Opening O;
			if (!O.Find(G, Side, From, Pace) || !O.Move.bFound) { std::printf("no opening there\n"); return 1; }
			std::FILE* const F = std::fopen(Out.c_str(), "w");
			if (!F) return 1;
			std::fprintf(F, "# %s, side %d, the opening from %s: battle second, eye x y z, look x y z, vertical field of view; 60 lines a real second, %.2f battle seconds each; the last second is his own view at rest\n", NameFrom(Path).c_str(), Side, LandReveal::NameOf(O.Move.From), Pace);
			for (int K = 0; K * Dt <= O.Move.Seconds + 1.0; ++K) Line(F, From + K * Dt * Pace, LandReveal::At(O.Move, K * Dt));
			std::fclose(F);
			std::printf("%s: %s, %d men near, from (%.0f, %.0f) to (%.0f, %.0f, %.0f)\n", Out.c_str(), LandReveal::NameOf(O.Move.From), O.Move.Men, O.Move.Eye.X, O.Move.Eye.Y, O.Rest.Eye.X, O.Rest.Eye.Y, O.Rest.Eye.Z);
			return 0;
		}
		LandEye::Grand Of = LandEye::Grand::None;
		for (const LandEye::Grand K : { LandEye::Grand::Line, LandEye::Grand::Rise, LandEye::Grand::Charge, LandEye::Grand::Barrage, LandEye::Grand::Blaze })
			if (What == LandEye::NameOf(K)) Of = K;
		if (Of == LandEye::Grand::None) { std::printf("no such shot: %s\n", What.c_str()); return 1; }
		LandEye::Settings Set;
		Set.Own = Side;
		Set.ChooseMs = 0.0;
		Set.bGrand = Set.bFindMen = Set.bThere = true;
		Set.GrandFirst = 1e9;
		LandEye::Director Eye;
		double Battle = std::max(0.0, From - 6.0), Real = 0.0;
		for (double Was = 0.0; G.Fires && Was < Battle; Was += 0.1)
		{
			G.Grow(Was);
			G.Burn(Was, 0.1 / Pace);
		}
		G.Grow(Battle);
		G.Place(Battle);
		Set.Opening = 0.5;
		Set.MassFrom = 0.0;
		Eye.Begin(G.Rec, G.World, Set);
		std::FILE* F = nullptr;
		bool bAsked = false;
		while (!G.Over(Battle) && Real < 900.0)
		{
			Battle += Dt * Pace;
			Real += Dt;
			G.Grow(Battle);
			G.Place(Battle);
			G.Burn(Battle, Dt);
			if (!bAsked && Battle >= From) { bAsked = true; Eye.AskGrand(Of); }
			const LandEye::Pose P = Eye.Update(Battle, Real, Dt);
			if (P.Big == LandEye::Grand::None)
			{
				if (F) break;
				continue;
			}
			if (!F)
			{
				F = std::fopen(Out.c_str(), "w");
				if (!F) return 1;
				std::fprintf(F, "# %s, side %d, %s: battle second, eye x y z, look x y z, vertical field of view; 60 lines a real second, %.2f battle seconds each\n", NameFrom(Path).c_str(), Side, What.c_str(), Pace);
			}
			Line(F, Battle, P);
		}
		if (!F) { std::printf("the battle offered no %s from there on\n", What.c_str()); return 1; }
		std::fclose(F);
		const LandEye::Director::GrandBeat& B = Eye.GrandBeats().back();
		std::printf("%s: %s at %.1f s, %.1f s long, lens %.1f, unit %d, %d men, %d vehicles (large %d, %d), left for %s\n", Out.c_str(), What.c_str(), B.Cut, (B.Left >= 0.0 ? B.Left : Real) - B.CutReal, B.Lens, B.Block, B.Men, B.Vehicles, B.Tall, B.NearVehicles, LandEye::NameOf(B.LeftWhy));
		return 0;
	}

	int Look(const std::string& Path, const std::string& File, const std::string& Name, int Many, int Wide)
	{
		Ground G;
		if (!G.Read(Path)) return 1;
		std::ifstream In(File);
		struct Frame { double T = 0.0; LandEye::Pose P; };
		std::vector<Frame> All;
		for (std::string Text; std::getline(In, Text);)
		{
			Frame F;
			if (Text.empty() || Text[0] == '#') continue;
			if (std::sscanf(Text.c_str(), "%lf %lf %lf %lf %lf %lf %lf %lf", &F.T, &F.P.Eye.X, &F.P.Eye.Y, &F.P.Eye.Z, &F.P.Look.X, &F.P.Look.Y, &F.P.Look.Z, &F.P.Fov) == 8) All.push_back(F);
		}
		if (All.empty()) { std::printf("no frames in %s\n", File.c_str()); return 1; }
		for (int K = 0; K < Many; ++K)
		{
			const Frame& F = All[(All.size() - 1) * static_cast<size_t>(K) / static_cast<size_t>(std::max(1, Many - 1))];
			G.Grow(F.T);
			Picture(G, F.P, F.T, Name + "-" + std::to_string(K) + ".pgm", Wide, Wide * 9 / 16);
		}
		return 0;
	}
}

int main(int Count, char** Args)
{
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	const std::string Mode = Count > 1 ? Args[1] : "";
	if (Mode == "dump" && Count > 6) return Dump(Args[2], std::atoi(Args[3]), Args[4], std::atof(Args[5]), Args[6], Count > 7 ? std::atof(Args[7]) : 0.5);
	if (Mode == "look" && Count > 4) return Look(Args[2], Args[3], Args[4], Count > 5 ? std::atoi(Args[5]) : 6, Count > 6 ? std::atoi(Args[6]) : 480);
	if (Mode != "check" || Count < 3)
	{
		std::printf("usage: see the top of land_grand_test.cpp\n");
		return 2;
	}
	for (int A = 2; A < Count; ++A)
	{
		const std::string Path = Args[A];
		const bool bLive = Path.size() < 5 || Path.compare(Path.size() - 5, 5, ".json") != 0;
		CheckHouses(Path);
		CheckOpening(Path);
		if (bLive)
		{
			CheckFilm(Path, 0, 0.5, false);
			CheckFilm(Path, 1, 0.5, false);
		}
		else
		{
			CheckFilm(Path, 0, 0.0, false);
			CheckFilm(Path, 1, 0.0, false);
			CheckFilm(Path, 0, 0.5, false);
			CheckFilm(Path, 0, 0.5, true);
			CheckFilm(Path, 1, 0.5, true, false);
		}
		CheckOff(Path);
	}
	std::printf("%s: %d checks, %d failed\n", Failed == 0 ? "PASS" : "FAIL", Checked, Failed);
	return Failed == 0 ? 0 : 1;
}
