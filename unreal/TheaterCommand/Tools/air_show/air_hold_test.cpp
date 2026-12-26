// What the strategy camera holds when nothing is chosen (Battle/AirHold; AIR-SCENE.md item 146, the Battle rules card's row
// "flyHoldFight"; 24 December 2026, the Mac's own pictures of Bremen, Midway and Oahu: minutes of cloud with one to three
// specks in it; Brian, that day: "easy and fun yet realistic like I'm watching a World War II movie").
//
// It plays each recorded battle as the scene does (AAirBattle::Tick: the clock at x1 with the slower pace, the show) under
// the strategy camera of AimEye, once as it was and once with the row on, and measures each real second the camera is the
// player's: how many aircraft stand in the picture at 40 pixels or more (of 1920), how often it is all but empty, how large
// the largest is, how often it changes to something else, and how evenly it moves. Then the same with a fighter squadron
// followed. Then what the law must do on skies made up for it, and, with --source, the scene's hooks.
//
// Usage: air_hold_test <recording.json> ... [--mixed <recording.json> ...]
//        air_hold_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirHold.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Pi = 3.14159265358979323846;
	int Failed = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s: %s%s%s%s\n", bOk ? "pass" : "FAIL", What.c_str(), Detail.empty() ? "" : " (", Detail.c_str(), Detail.empty() ? "" : ")");
		Failed += bOk ? 0 : 1;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Text;
		Text << In.rdbuf();
		Out = Text.str();
		return true;
	}

	std::string Said(const char* How, double A, double B = 0.0, double C = 0.0)
	{
		char Line[240];
		std::snprintf(Line, sizeof Line, How, A, B, C);
		return Line;
	}

	/** The strategy camera, as AimEye has it at the player's own zoom, turn and tilt (800 m, along his raid, -12). */
	struct Camera
	{
		bool bHold = false, bPart = false;
		int Watch = -1;
		AirHold Hold;
		AirDesk::Overview Over;
		std::vector<AirShow::PlaneOut> Seen;
		int Anchor = -1, Cuts = 0;
		bool bSet = false;
		Vec Look, F, Eye;
		// (measured)
		double Real = 0.0, Empty = 0.0, Bare = 0.0, Boxed = 0.0, Hollow = 0.0; // (Boxed: a formation held; Hollow: with nobody in the middle of the picture)
		std::vector<double> Counts, Largest, Steps, Middling; // (Middling: a formation held, its middle aircraft's size in the picture over the size its type is framed at)
		Vec EyeWas[2];
		int Run = 0;
		// (what it holds now, and a formation of his own that is up, the largest of them: how long it looked at a duel, two
		// to four aircraft, though that formation was there to see, at the longest stretch; and what it held as a shot of the game's own began)
		int Plane = -1, Group = -1, Holds = 0, Shots = 0, Astray = 0;
		double Duels = 0.0, Stretch = 0.0;
		std::set<int> Its;
		AirHold::Aim Before;
		bool bAway = false;

		/** A shot of the game's own: the scene does not ask the strategy camera, and starts it afresh after (BombEyeAim). */
		void Leave()
		{
			if (!bAway && bSet) { Before.Group = Group; Before.Plane = Plane; ++Shots; }
			bAway = true;
			bSet = false;
			Run = 0;
		}

		void Judge(const AirShow::Show& Show, int Mine, double Dt)
		{
			std::map<int, std::vector<const AirShow::PlaneOut*>> Own;
			for (const AirShow::PlaneOut& P : Show.Planes())
				if (P.bShown && !P.bFalling && !P.bOnGround && !P.bFighter && P.Side == Mine) Own[P.Group].push_back(&P);
			std::map<int, int> Boxes;
			int Most = 0;
			for (const auto& [Id, In] : Own)
				for (const AirShow::PlaneOut* A : In)
				{
					const double Box = std::clamp(AirHold::BoxSpans * A->Span, 0.5 * AirHold::BoxM, AirHold::BoxM);
					int Near = 0;
					for (const AirShow::PlaneOut* B : In) Near += (B->At - A->At).Length() <= Box ? 1 : 0;
					Boxes[Id] = std::max(Boxes[Id], Near);
					Most = std::max(Most, Near);
				}
			bool bFighter = false;
			for (const AirShow::PlaneOut& P : Show.Planes()) bFighter = bFighter || (P.Key == Plane && P.bFighter);
			const bool bDuel = bFighter && Holds < AirHold::FightLeast;
			Stretch = bDuel && Most >= AirHold::BoxLeast ? Stretch + Dt : 0.0;
			Duels = std::max(Duels, Stretch);
			// (the first frame after such a shot: the formation held before it, if it is still one, or a fight worth it)
			if (bAway && Before.Plane < 0 && Before.Group >= 0 && Boxes[Before.Group] >= AirHold::BoxLeast && Group != Before.Group && std::max(Holds, Boxes[Group]) < AirHold::FightLeast) ++Astray;
			bAway = false;
		}

		void Aim(const AirShow::Show& Show, int Mine, double Yaw, double Dt)
		{
			std::vector<int> Picked;
			for (const auto& Pair : Show.Groups())
				if (Watch >= 0 ? Pair.first == Watch : Pair.second.Doing == AirShow::Act::Fight) Picked.push_back(Pair.first);
			if (Picked.empty())
				for (const auto& Pair : Show.Groups())
					if (Pair.second.Side == Mine && !Pair.second.bFighter && Pair.second.Doing != AirShow::Act::Down) Picked.push_back(Pair.first);
			AirDesk::Overview::Aim A;
			const std::set<int>* Keys = nullptr;
			if (bHold)
			{
				AirHold::Told Told;
				Told.Real = Dt;
				Told.MySide = Mine;
				Told.Only = Watch;
				Told.Heading = Yaw;
				Told.bCut = !bSet;
				Told.bPart = bPart;
				const AirHold::Aim& Held = Hold.Step(Show.Planes(), Show.Groups(), Told);
				Group = Held.Group;
				Plane = Held.Plane;
				Holds = static_cast<int>(Held.Keys.size());
				if (!Held.Keys.empty())
				{
					if (Held.bCut) { bSet = false; ++Cuts; Run = 0; }
					Seen.clear();
					for (const AirShow::PlaneOut& P : Show.Planes())
					{
						AirShow::PlaneOut S;
						S.Key = P.Key;
						S.Group = Held.Keys.count(P.Key) ? 1 : 0;
						S.At = P.At;
						S.Span = P.Span;
						S.bShown = P.bShown;
						S.bFalling = P.bFalling;
						S.bOnGround = P.bOnGround;
						Seen.push_back(S);
					}
					Keys = &Held.Keys;
					Its = Held.Keys;
					A = Over.Step(Seen, { 1 }, Dt, Anchor, !bSet, Held.Away);
				}
			}
			if (!Keys) A = Over.Step(Show.Planes(), Picked, Dt, Anchor, !bSet);
			if (A.bFound)
			{
				Look = bSet ? Over.Look(Look, A.Focus, Dt) : A.Focus;
				bSet = true;
			}
			const double H = Yaw * Pi / 180.0, P = -12.0 * Pi / 180.0;
			F = Vec(std::sin(H) * std::cos(P), std::cos(H) * std::cos(P), std::sin(P));
			Eye = Look - F * A.TypeAway;
		}

		void Measure(const AirShow::Show& Show, double Dt, bool bCount)
		{
			// (only while the picture is the player's: not under the bombs' own shots or a cut in time)
			if (!bCount) { Run = 0; return; }
			// (how evenly the eye goes: each frame's step past the last frame's own, in pixels at what it looks at)
			const double Away = std::max(1.0, (Look - Eye).Length()), Half = std::tan(27.5 * Pi / 180.0);
			if (Run >= 2) Steps.push_back((Eye - EyeWas[0] - (EyeWas[0] - EyeWas[1])).Length() * 1920.0 / (2.0 * Half * Away));
			EyeWas[1] = EyeWas[0];
			EyeWas[0] = Eye;
			Run = std::min(Run + 1, 2);
			Vec R(F.Y, -F.X, 0.0);
			R = R * (1.0 / std::sqrt(R.Dot(R)));
			const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X);
			int In = 0, Midst = 0;
			double Big = 0.0;
			std::vector<double> Sizes;
			bool bBombers = bHold && Plane < 0 && Group >= 0; // (or one of them alone, where they are strewn too wide)
			for (const AirShow::PlaneOut& Q : Show.Planes())
			{
				if (!Q.bShown || Q.bOnGround) continue;
				bBombers = bBombers || (bHold && Q.Key == Plane && !Q.bFighter);
				const Vec D = Q.At - Eye;
				const double Z = D.Dot(F);
				const bool bIts = bHold && Plane < 0 && Its.count(Q.Key) > 0;
				if (bIts) Sizes.push_back(0.0); // (out of the picture, no size at all)
				if (Z < 5.0 || std::fabs(D.Dot(R)) > 0.97 * Z * Half || std::fabs(D.Dot(U)) > 0.97 * Z * Half * 9.0 / 16.0) continue;
				const double Pixels = (Q.Span > 1.0 ? Q.Span : 12.0) * 1920.0 / (2.0 * Half * Z);
				In += Pixels >= 40.0 ? 1 : 0;
				Big = std::max(Big, Pixels);
				Midst += Pixels >= 30.0 && std::fabs(D.Dot(R)) < 0.4 * Z * Half && std::fabs(D.Dot(U)) < 0.4 * Z * Half * 9.0 / 16.0 ? 1 : 0;
				if (bIts) Sizes.back() = AirDesk::Overview::TypeAwayOf(Q.Span) / Z;
			}
			if (!Sizes.empty()) Middling.push_back(Nth(Sizes, 0.5));
			Boxed += bBombers ? Dt : 0.0;
			Hollow += bBombers && Midst == 0 ? Dt : 0.0;
			Real += Dt;
			Empty += In <= 1 ? Dt : 0.0;
			Bare += Big < 60.0 ? Dt : 0.0;
			Counts.push_back(In);
			Largest.push_back(Big);
		}

		double EmptyShare() const { return Empty / std::max(Real, 1e-9); }
		double BareShare() const { return Bare / std::max(Real, 1e-9); }

		static double Nth(std::vector<double> Of, double Share)
		{
			if (Of.empty()) return 0.0;
			const size_t N = static_cast<size_t>(Share * static_cast<double>(Of.size() - 1));
			std::nth_element(Of.begin(), Of.begin() + static_cast<std::ptrdiff_t>(N), Of.end());
			return Of[N];
		}
	};

	void Play(const std::string& Path, bool bMixed)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "read " + Path, Error);
			return;
		}
		if (bMixed)
		{
			// (some of a formation's squadrons higher than others, as the row flyHighRaid draws them)
			AirFeed::RaiseTo(Rec.Board, true, AirHeights::Level::Mixed);
			AirFeed::RaiseViews(Rec.Board, Rec.Views);
		}
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBombRun(true);
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		AirDesk::Desk Desk;
		Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
		const int Mine = Desk.MySideIndex();
		AirDesk::Clock Clock;
		Clock.Speed = 1.0;
		Clock.SetRealPace(true);
		AirDesk::BombEye Bombs;
		AirDesk::TimeCut Cut;
		size_t Taken = 0;
		auto TakeNext = [&]() {
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Desk.Take(F);
		};
		double T = Rec.Views.front().Head.T, Yaw = 200.0;
		const double EndT = Rec.Views.back().Head.T, Scale = std::max(0.1, Rec.Board.Scale), Dt = 1.0 / 20.0;
		while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		int Squadron = -1;
		for (const auto& Pair : Show.Groups())
		{
			const AirShow::Group& G = Pair.second;
			if (G.Side == Mine && !G.bFighter && Yaw == 200.0) Yaw = G.Face * 180.0 / Pi;
			if (G.Side == Mine && G.bFighter && Squadron < 0) Squadron = G.Id;
		}
		// (Broken: the camera held, with eight seconds in every forty-five taken from it for a shot of the game's own)
		// (Parted: with the row "flyRoam", of a formation in two parts the larger)
		Camera Was, Now, Broken, Parted, FollowWas, FollowNow;
		Now.bHold = Broken.bHold = Parted.bHold = Parted.bPart = FollowNow.bHold = true;
		double Real = 0.0;
		bool bBombers = false;
		FollowWas.Watch = FollowNow.Watch = Squadron;
		while (T < EndT - 1e-9)
		{
			Clock.bStrike = Show.StrikeOn();
			Clock.bLights = Desk.AtTheLights();
			std::string Tag;
			const double Asked = Clock.Step(Dt, Desk.Head(), Scale, Tag);
			const double Run = Cut.Step(Asked, Clock.PlayerRun(), Clock.FastShare(), Clock.Home(), Dt, Scale);
			if (Run <= 0.0 && Desk.Head().bOver) break;
			T = std::min(EndT, T + Run);
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Desk.Reach(Show.Shown());
			Bombs.Watch(Show, Mine);
			Show.Effects.clear();
			const bool bShot = Bombs.Now().What != AirDesk::BombEye::Part::None, bHis = !bShot && Cut.Cover() <= 0.0;
			Real += Dt;
			bool bUp = false;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				bUp = bUp || (P.Group == Squadron && P.bShown && !P.bFalling && !P.bOnGround);
				bBombers = bBombers || !P.bFighter;
			}
			for (Camera* C : { &Was, &Now, &Broken, &Parted })
			{
				if (bShot || (C == &Broken && std::fmod(Real, 45.0) >= 37.0))
				{
					C->Leave();
					continue;
				}
				C->Aim(Show, Mine, Yaw, Dt);
				C->Measure(Show, Dt, bHis);
				if (C != &Was) C->Judge(Show, Mine, Dt);
			}
			if (Squadron < 0 || !bUp) continue;
			for (Camera* C : { &FollowWas, &FollowNow })
			{
				if (bShot)
				{
					C->Leave();
					continue;
				}
				C->Aim(Show, Mine, Yaw, Dt);
				C->Measure(Show, Dt, bHis);
			}
		}
		std::printf("%s%s\n", Rec.Key.c_str(), bMixed ? ", at mixed heights" : "");
		const auto Tell = [](const char* Name, const Camera& C) {
			std::printf("    %-34s %4.0f real s: all but empty %2.0f%%, nothing of 60 px %2.0f%%, middle count %2.0f, middle largest %3.0f px, step 99%% %.2f px, most %.1f; %d changes, %d of them cuts\n", Name, C.Real,
				100.0 * C.EmptyShare(), 100.0 * C.BareShare(), Camera::Nth(C.Counts, 0.5), Camera::Nth(C.Largest, 0.5), Camera::Nth(C.Steps, 0.99), Camera::Nth(C.Steps, 1.0), C.Hold.Changes, C.Cuts);
		};
		Tell("nothing chosen, as it was", Was);
		Tell("nothing chosen, held", Now);
		Tell("the same, the larger part", Parted);
		if (Squadron >= 0) Tell("a fighter squadron, as it was", FollowWas);
		if (Squadron >= 0) Tell("a fighter squadron, held", FollowNow);
		if (!bBombers)
		{
			// (a fight for the sky: a dozen duels strewn over miles, each its own; what is asked is that it finds them, and stays a while)
			Check(Parted.EmptyShare() <= 0.5 * Was.EmptyShare() + 0.01 && Parted.BareShare() <= Was.BareShare(), "a fight for the sky: half as often a lone one or none", Said("all but empty %.1f%% of the time, was %.1f%%", 100.0 * Parted.EmptyShare(), 100.0 * Was.EmptyShare()));
			Check(Parted.Cuts <= std::ceil(Parted.Real / 20.0), "and three cuts a minute at most", Said("%.0f in %.0f real s", Parted.Cuts, Parted.Real));
			return;
		}
		// (nothing chosen: never an empty sky again, whatever the battle; and less often one of specks than before)
		Check(Now.EmptyShare() <= (Rec.Board.Dark.bGiven ? 0.04 : 0.02) && Now.EmptyShare() <= (Rec.Board.Dark.bGiven ? std::max(Was.EmptyShare(), 0.04) : Was.EmptyShare()) + 1e-9, "nothing chosen: there is always something to look at", Said("all but empty %.1f%% of the time, was %.1f%%", 100.0 * Now.EmptyShare(), 100.0 * Was.EmptyShare()));
		Check(Now.BareShare() <= 0.15 && Now.BareShare() <= std::max(Was.BareShare(), 0.05) + 0.01, "and it is near enough to tell what it is", Said("nothing of 60 px %.1f%% of the time, was %.1f%%", 100.0 * Now.BareShare(), 100.0 * Was.BareShare()));
		Check(Camera::Nth(Now.Largest, 0.5) >= std::min(80.0, Camera::Nth(Was.Largest, 0.5)), "the largest aircraft as large as before, or 80 pixels", Said("%.0f px, was %.0f", Camera::Nth(Now.Largest, 0.5), Camera::Nth(Was.Largest, 0.5)));
		// (a stream by night is no formation: each bomber some hundreds of metres from the next, so of those the look is on
		// the middle one may stand just outside. A handful near enough to tell what they are is what is asked there, or where they
		// fly too loose for that, one of them close, and one more)
		if (Rec.Board.Dark.bGiven) Check((Camera::Nth(Now.Counts, 0.05) >= 3.0 && Camera::Nth(Now.Largest, 0.05) >= 60.0) || (Camera::Nth(Now.Counts, 0.05) >= 2.0 && Camera::Nth(Now.Largest, 0.05) >= 95.0), "by night a handful of the stream in the picture, near enough to tell what they are", Said("in the poorest twentieth of the time %.0f aircraft, the largest %.0f px", Camera::Nth(Now.Counts, 0.05), Camera::Nth(Now.Largest, 0.05)));
		else if (!Now.Middling.empty()) Check(Camera::Nth(Now.Middling, 0.05) >= 0.8, "and a formation's aircraft in the picture, as large as its type is framed at or nearly, not the largest alone", Said("its middle aircraft %.2f of it, %.2f in the smallest twentieth of the time", Camera::Nth(Now.Middling, 0.5), Camera::Nth(Now.Middling, 0.05)));
		Check(Camera::Nth(Now.Steps, 0.99) <= std::max(6.0, Camera::Nth(Was.Steps, 0.99)) && Camera::Nth(Now.Steps, 1.0) <= 40.0, "it moves evenly between its cuts", Said("the uneven part of a frame's step %.2f px in the 99th of 100, %.1f px at most", Camera::Nth(Now.Steps, 0.99), Camera::Nth(Now.Steps, 1.0)));
		Check(Now.Cuts <= std::ceil(Now.Real / 60.0), "a cut a minute at most", Said("%.0f in %.0f real s", Now.Cuts, Now.Real));
		Check(Now.Astray + Broken.Astray == 0, "after a shot of the game's own it is back with the formation it held, or at a real fight", Said("%.0f of %.0f times astray", Now.Astray + Broken.Astray, Now.Shots + Broken.Shots));
		Check(std::max(Now.Duels, Broken.Duels) <= AirHold::BetterS + 1.0, "it does not sit on two to four fighters while his bombers are up in formation", Said("%.1f real s at the longest, %.1f with the shots", Now.Duels, Broken.Duels));
		Check(Broken.EmptyShare() <= 0.02 && Broken.BareShare() <= 0.18, "and with such shots taken from it there is still always something to look at", Said("all but empty %.1f%%, nothing of 60 px %.1f%%", 100.0 * Broken.EmptyShare(), 100.0 * Broken.BareShare()));
		// (a formation in two parts, one high over the other)
		const auto Hollows = [](const Camera& C) { return 100.0 * C.Hollow / std::max(C.Boxed, 1e-9); };
		Check(Hollows(Parted) <= 0.5 * Hollows(Now) + 1.0, "of a formation in two parts the larger is in the middle of the picture", Said("nobody in the middle %.1f%% of the time, %.1f%% with both looked at, over %.0f real s", Hollows(Parted), Hollows(Now), Parted.Boxed));
		Check(Parted.EmptyShare() <= (Rec.Board.Dark.bGiven ? 0.04 : 0.02) && Parted.BareShare() <= std::max(Now.BareShare(), 0.05) + 0.01 && Camera::Nth(Parted.Middling, 0.5) >= 0.97 * Camera::Nth(Now.Middling, 0.5), "and its aircraft as large as before or larger", Said("the middle one %.2f of its type's framing, %.2f with both; nothing of 60 px %.1f%%", Camera::Nth(Parted.Middling, 0.5), Camera::Nth(Now.Middling, 0.5), 100.0 * Parted.BareShare()));
		Check(Camera::Nth(Parted.Steps, 0.99) <= std::max(6.0, Camera::Nth(Now.Steps, 0.99)) && Camera::Nth(Parted.Steps, 1.0) <= 40.0 && Parted.Cuts <= std::ceil(Parted.Real / 60.0), "as evenly, with no more cuts", Said("%.2f px in the 99th of 100, %.1f px at most, %.0f cuts", Camera::Nth(Parted.Steps, 0.99), Camera::Nth(Parted.Steps, 1.0), Parted.Cuts));
		if (Squadron < 0) return;
		Check(FollowNow.BareShare() <= 0.2 && FollowNow.EmptyShare() <= FollowWas.EmptyShare(), "a fighter squadron followed: near enough to see, and with company more often than before",
			Said("nothing of 60 px %.1f%%, all but empty %.1f%%, was %.1f%%", 100.0 * FollowNow.BareShare(), 100.0 * FollowNow.EmptyShare(), 100.0 * FollowWas.EmptyShare()));
		Check(FollowNow.Cuts <= std::ceil(FollowNow.Real / 30.0), "and two cuts a minute at most", Said("%.0f in %.0f real s", FollowNow.Cuts, FollowNow.Real));
	}

	// ---- The law, on skies made up for it: a formation of ours, one of theirs, and a fight elsewhere ----
	struct Sky
	{
		std::vector<AirShow::PlaneOut> Planes;
		std::map<int, AirShow::Group> Groups;

		void Put(int Group, int Side, bool bFighter, int Count, const Vec& At, double Apart, bool bBombsGone = false)
		{
			AirShow::Group& G = Groups[Group];
			G.Id = Group;
			G.Side = Side;
			G.bFighter = bFighter;
			G.Doing = AirShow::Act::Fight;
			for (int I = 0; I < Count; ++I)
			{
				AirShow::PlaneOut P;
				P.Key = Group * 100 + I;
				P.Group = Group;
				P.Side = Side;
				P.bFighter = bFighter;
				P.Span = bFighter ? 11.0 : 31.6;
				P.At = At + Vec(Apart * (I % 4), Apart * (I / 4), 0.0);
				P.bBombsGone = bBombsGone;
				Planes.push_back(P);
			}
		}

		void Drop(int Key)
		{
			for (AirShow::PlaneOut& P : Planes) P.bFalling = P.bFalling || P.Key == Key;
		}
	};

	/** Which group is held after so many real seconds of this sky, and how many cuts it took. */
	int Held(AirHold& Hold, const Sky& In, double Seconds, int Only = -1, double Quiet = 1e9, int* Cuts = nullptr)
	{
		AirHold::Aim Last;
		for (double At = 0.0; At < Seconds; At += 0.05)
		{
			AirHold::Told Told;
			Told.Real = 0.05;
			Told.QuietFor = Quiet;
			Told.Only = Only;
			Last = Hold.Step(In.Planes, In.Groups, Told);
			if (Cuts) *Cuts += Last.bCut ? 1 : 0;
		}
		return Last.Keys.empty() ? -1 : Last.Group;
	}

	void Law()
	{
		std::printf("the law, on skies made up for it\n");
		const Vec Here(0.0, 0.0, 7000.0), There(9000.0, 0.0, 7000.0);
		{
			Sky In;
			In.Put(1, 0, false, 12, Here, 60.0);
			In.Put(2, 0, true, 8, There, 60.0);
			In.Put(3, 1, true, 8, There, 60.0);
			AirHold Hold;
			Check(Held(Hold, In, 60.0) == 1 && Hold.Changes == 0, "bombers with their bombs aboard are held, whatever is fought elsewhere", "");
			// (homeward, and left alone: the fight elsewhere is what there is to see)
			for (AirShow::PlaneOut& P : In.Planes) P.bBombsGone = !P.bFighter;
			int Cuts = 0;
			Check(Held(Hold, In, 60.0, -1, 1.0) == 1, "his hand on the camera: it stays with what it held", "");
			const int Next = Held(Hold, In, 30.0, -1, 1e9, &Cuts);
			Check((Next == 2 || Next == 3) && Cuts == 1 && Hold.Changes == 1, "their bombs gone and nobody at them, it goes over to the fight, in one cut", Said("group %.0f, %.0f cuts", Next, Cuts));
		}
		{
			// (the Mac over Bremen, 24 December 2026: seven bombers homeward, a duel elsewhere, a shot of the game's own)
			Sky In;
			In.Put(1, 0, false, 7, Here, 60.0, true);
			In.Put(2, 0, true, 2, There, 60.0);
			In.Put(3, 1, true, 2, There, 60.0);
			AirHold Hold;
			Check(Held(Hold, In, 60.0) == 1 && Hold.Changes == 0, "his bombers homeward and left alone are held before a duel of four", "");
			AirHold::Told After;
			After.Real = 0.05;
			After.bCut = true;
			Check(Hold.Step(In.Planes, In.Groups, After).Group == 1 && Hold.Changes == 0, "a shot of the game's own over, it is back with them", "");
			In.Put(4, 1, true, 8, There, 60.0);
			const int Fight = Held(Hold, In, 30.0);
			Check(Fight > 1 && Hold.Changes == 1, "a real fight is gone over to", Said("group %.0f", Fight));
			for (const AirShow::PlaneOut& P : std::vector<AirShow::PlaneOut>(In.Planes)) if (P.Group == 4) In.Drop(P.Key);
			Check(Held(Hold, In, AirHold::BetterS + 0.5) == 1 && Hold.Changes == 2, "come down to a duel, it is left for them in four seconds, not twelve", "");
		}
		{
			Sky In;
			In.Put(1, 0, false, 12, Here, 60.0, true);
			In.Put(2, 0, true, 8, There, 60.0);
			In.Put(3, 1, true, 8, Here + Vec(200.0, 200.0, 100.0), 60.0);
			In.Put(4, 1, true, 8, There, 60.0);
			AirHold Hold;
			Check(Held(Hold, In, 60.0) == 1, "homeward with the enemy's fighters at them they are still what it holds", "");
			const std::vector<AirShow::PlaneOut> All = In.Planes;
			for (const AirShow::PlaneOut& P : All) if (P.Group == 1) In.Drop(P.Key);
			int Cuts = 0;
			const int Next = Held(Hold, In, 0.05, -1, 0.0, &Cuts);
			Check(Next > 1 && Hold.Changes == 1, "the whole formation shot down: it goes over at once, his hand on the camera or not", Said("group %.0f", Next));
		}
		{
			// (a squadron followed: two alone, six in a fight; the camera is with the six)
			Sky In;
			In.Put(2, 0, true, 2, Here, 60.0);
			In.Put(2, 0, true, 6, There, 60.0);
			for (size_t I = 0; I < In.Planes.size(); ++I) In.Planes[I].Key = static_cast<int>(200 + I);
			In.Put(3, 1, true, 6, There, 60.0);
			In.Put(1, 0, false, 12, Here + Vec(0.0, 4000.0, 0.0), 60.0);
			AirHold Hold;
			AirHold::Told Told;
			Told.Only = 2;
			const AirHold::Aim& Aim = Hold.Step(In.Planes, In.Groups, Told);
			Check(Aim.Group == 2 && Aim.Plane >= 202 && Aim.Keys.count(300) == 1 && Aim.Keys.count(100) == 0, "a squadron he follows is his: the one of them in the fight is held, not the bombers", Said("aircraft %.0f", Aim.Plane));
			for (AirShow::PlaneOut& P : In.Planes) P.bShown = P.Group != 2;
			Check(Hold.Step(In.Planes, In.Groups, Told).Keys.empty(), "none of them up: nothing held, and the scene looks as it did", "");
		}
		{
			// (one formation in two parts, six of it 390 m over the other nine, as the row flyHighRaid draws some)
			Sky In;
			In.Put(1, 0, false, 9, Here, 60.0);
			In.Put(1, 0, false, 6, Here + Vec(0.0, 0.0, 390.0), 60.0);
			for (size_t I = 0; I < In.Planes.size(); ++I) In.Planes[I].Key = static_cast<int>(100 + I);
			AirHold Whole, Parted;
			AirHold::Told Told;
			const AirHold::Aim All = Whole.Step(In.Planes, In.Groups, Told);
			Told.bPart = true;
			const AirHold::Aim Nine = Parted.Step(In.Planes, In.Groups, Told);
			Check(All.Keys.size() == 15 && Nine.Keys.size() == 9 && Nine.Keys.count(100) == 1 && Nine.Keys.count(109) == 0, "a formation in two parts: the larger is held, and all of it without the row", Said("%.0f and %.0f of 15", Nine.Keys.size(), All.Keys.size()));
			Check(Nine.Away < 0.75 * All.Away, "and it stands nearer for it", Said("%.0f m for %.0f m", Nine.Away, All.Away));
			// (as many in each a while: it does not go over; half as many again in the other: it does)
			Told.Real = 0.05;
			for (const int Key : { 100, 101, 102, 103 }) In.Drop(Key);
			const bool bStays = Parted.Step(In.Planes, In.Groups, Told).Keys.count(108) == 1;
			for (const int Key : { 104, 105 }) In.Drop(Key);
			Check(bStays && Parted.Step(In.Planes, In.Groups, Told).Keys.count(114) == 1, "it keeps to that part until the other has half as many again", "");
		}
		{
			// (nine bombers strewn 700 m apart, a duel elsewhere: Berlin by night, 26 December 2026)
			Sky In;
			In.Put(1, 0, false, 9, Here, 700.0);
			In.Put(2, 0, true, 1, There, 60.0);
			In.Put(3, 1, true, 1, There, 60.0);
			AirHold Hold, Without;
			AirHold::Told Told;
			const int Was = Without.Step(In.Planes, In.Groups, Told).Plane;
			Told.bPart = true;
			const AirHold::Aim One = Hold.Step(In.Planes, In.Groups, Told);
			Check(Was >= 200 && One.Group == 1 && One.Plane >= 100 && One.Plane < 200 && One.Keys == std::set<int>{ One.Plane }, "bombers strewn too wide for a formation: one of them is held, not a duel, and the look is on her", Said("aircraft %.0f, without the row %.0f", One.Plane, Was));
			const double Pixels = 31.6 * 1920.0 / (One.Away * 2.0 * std::tan(27.5 * Pi / 180.0));
			Check(std::fabs(Pixels - AirHold::LonePixels) < 0.5, "she a hundred pixels", Said("%.1f", Pixels));
		}
		{
			// (five 300 m apart: together they are a formation, and the middle of them is empty sky)
			Sky In;
			In.Put(1, 0, false, 5, Here, 300.0);
			AirHold Hold;
			AirHold::Told Told;
			Told.bPart = true;
			Told.Real = 0.05;
			const AirHold::Aim One = Hold.Step(In.Planes, In.Groups, Told);
			for (int I = 0; I < 5; ++I) In.Planes[static_cast<size_t>(I)].At = Here + Vec(300.0 + 80.0 * I, 0.0, 0.0);
			double At = 0.0;
			size_t Many = 1;
			for (; At < 20.0 && Many == 1; At += Told.Real) Many = Hold.Step(In.Planes, In.Groups, Told).Keys.size();
			Check(One.Keys.size() == 1 && Many >= 3 && std::fabs(At - AirHold::BetterS) < 0.2, "a loose five: the look is on one of them, and on all once they have flown together for four seconds", Said("%.0f at first, %.0f after %.1f s", One.Keys.size(), Many, At));
		}
		{
			// (a stream by night: the one it was on and those with her lost, the next with company 8 km down it)
			Sky In;
			In.Put(1, 0, false, 6, Here, 200.0);
			In.Put(1, 0, false, 5, Here + Vec(0.0, -8000.0, 0.0), 200.0);
			for (size_t I = 0; I < In.Planes.size(); ++I) In.Planes[I].Key = static_cast<int>(100 + I);
			In.Groups[1].Dark.bTold = true;
			AirHold Hold;
			AirHold::Told Told;
			Told.bPart = true;
			Told.Real = 0.05;
			const bool bFirst = *Hold.Step(In.Planes, In.Groups, Told).Keys.begin() < 106;
			for (int Key = 100; Key < 106; ++Key) In.Drop(Key);
			const AirHold::Aim Next = Hold.Step(In.Planes, In.Groups, Told);
			Check(bFirst && Next.bCut && *Next.Keys.begin() >= 106 && !Hold.Step(In.Planes, In.Groups, Told).bCut, "a stream by night: over to those miles down it in a cut, not a sweep", "");
		}
		{
			// (torpedo planes homeward in a line abreast, two kilometres of it: now one end has one more beside it, now the other;
			// then she the look was on is lost)
			const auto Swings = [&Here](bool bPart) {
				Sky In;
				In.Put(1, 0, false, 18, Here, 60.0, true);
				AirHold Hold;
				AirHold::Told Told;
				Told.bPart = bPart;
				Told.Real = 0.05;
				double Most = 0.0;
				Vec Was;
				for (int Frame = 0; Frame < 400; ++Frame)
				{
					for (size_t I = 0; I < In.Planes.size(); ++I)
					{
						const bool bFar = I >= 9, bLast = I % 9 == 8, bOut = (Frame / 40) % 2 == (bFar ? 1 : 0);
						In.Planes[I].At = Here + Vec((bFar ? 2500.0 : 0.0) + 100.0 * static_cast<double>(I % 9), 5.0 * Frame - (bLast && bOut ? 3000.0 : 0.0), 0.0);
					}
					const AirHold::Aim& Its = Hold.Step(In.Planes, In.Groups, Told);
					Vec Mid;
					for (const AirShow::PlaneOut& P : In.Planes)
						if (Its.Keys.count(P.Key)) Mid += P.At * (1.0 / static_cast<double>(Its.Keys.size()));
					if (Frame > 0) Most = std::max(Most, std::fabs(Mid.X - Was.X));
					Was = Mid;
					if (Frame == 200) In.Drop(*std::next(Its.Keys.begin(), static_cast<std::ptrdiff_t>(Its.Keys.size() / 2)));
				}
				return Most;
			};
			const double Now = Swings(false), Steady = Swings(true);
			Check(Steady <= 200.0 && Now > 2000.0, "a line abreast, two kilometres of it: the look stays with those it is on, and does not run from one end to the other", Said("%.0f m at the most from one frame to the next, %.0f without the row", Steady, Now));
		}
		{
			// (dive bombers strewn over two kilometres of height, one group: those it is on go down on the ships, and the look goes
			// over to the others, far below; the air tester over the China Fleet, 26 December 2026)
			const auto Over = [&Here](bool bPart, int& Cuts) {
				Sky In;
				In.Put(1, 0, false, 9, Here, 60.0, true);
				for (size_t I = 5; I < 9; ++I) In.Planes[I].At.Z -= 1950.0;
				AirHold Hold;
				AirHold::Told Told;
				Told.bPart = bPart;
				Told.Real = 0.05;
				bool bHigh = false, bLow = false;
				for (int Frame = 0; Frame < 200; ++Frame)
				{
					if (Frame == 100) for (int K = 0; K < 5; ++K) In.Drop(In.Planes[static_cast<size_t>(K)].Key);
					const AirHold::Aim& Its = Hold.Step(In.Planes, In.Groups, Told);
					Cuts += Its.bCut ? 1 : 0;
					for (const AirShow::PlaneOut& P : In.Planes)
						if (Its.Keys.count(P.Key)) (P.At.Z > Here.Z - 900.0 ? bHigh : bLow) = true;
				}
				return bHigh && bLow;
			};
			int Now = 0, Sweeps = 0;
			const bool bBoth = Over(true, Now) && Over(false, Sweeps);
			Check(bBoth && Now == 1 && Sweeps == 0, "from those that have gone down to others of the same group two kilometres below: one cut, not a sweep across empty sky", Said("%.0f, %.0f without the row", Now, Sweeps));
		}
		{
			// (nothing but fighters: one duel, and soon a fight elsewhere)
			const auto Until = [&Here, &There](bool bPart) {
				Sky In;
				In.Put(2, 0, true, 1, Here, 60.0);
				In.Put(3, 1, true, 1, Here, 60.0);
				AirHold Hold;
				AirHold::Told Told;
				Told.bPart = bPart;
				Told.Real = 0.05;
				Hold.Step(In.Planes, In.Groups, Told);
				In.Put(4, 0, true, 6, There, 60.0);
				In.Put(5, 1, true, 6, There, 60.0);
				double At = 0.0;
				while (At < 60.0 && Hold.Step(In.Planes, In.Groups, Told).Group < 4) At += Told.Real;
				return At;
			};
			const double Now = Until(false), Longer = Until(true);
			Check(std::fabs(Now - AirHold::BetterS) < 0.2 && std::fabs(Longer - AirHold::HeldS) < 0.2, "a sky of fighters alone: a duel is held twelve seconds, four without the row", Said("%.1f s, %.1f s", Longer, Now));
		}
		{
			// (his bombers homeward, a fight elsewhere that lasts six seconds)
			Sky In;
			In.Put(1, 1, false, 12, Here, 60.0, true);
			AirHold Hold;
			AirHold::Told Told;
			Told.bPart = true;
			Told.Real = 0.05;
			for (double At = 0.0; At < 20.0; At += Told.Real) Hold.Step(In.Planes, In.Groups, Told);
			In.Put(4, 0, true, 6, There, 60.0);
			bool bStayed = true;
			for (double At = 0.0; At < 6.0; At += Told.Real) bStayed = bStayed && Hold.Step(In.Planes, In.Groups, Told).Group == 1;
			for (double At = 0.0; At < 3.0; At += Told.Real) Hold.Step(In.Planes, In.Groups, Told);
			Check(bStayed && Hold.Step(In.Planes, In.Groups, Told).Group == 4, "from a formation to a fight only once that has lasted eight seconds", "");
		}
		{
			// (how near: most of them within the picture, never larger than the most, never farther than it was)
			Sky Close, Wide;
			Close.Put(1, 0, false, 3, Here, 20.0);
			Wide.Put(1, 0, false, 12, Here, 140.0);
			AirHold A, B;
			const double Near = A.Step(Close.Planes, Close.Groups, AirHold::Told()).Away, Far = B.Step(Wide.Planes, Wide.Groups, AirHold::Told()).Away;
			const double Most = 31.6 * 1920.0 / (AirHold::MostPixels * 2.0 * std::tan(27.5 * Pi / 180.0));
			Check(std::fabs(Near - Most) < 1.0 && Far > Near && Far <= AirDesk::Overview::TypeAwayOf(31.6) + 1e-9, "it stands as near as they fit, no nearer than an aircraft of 130 pixels", Said("%.0f m for three close together, %.0f m for a dozen spread out", Near, Far));
		}
		{
			// (homeward, the wounded falling behind: five together and two trailing by 260 and 420 m, seen from the side)
			const auto Asked = [&Here](int Count, bool bBombsGone) {
				Sky In;
				In.Put(1, 0, false, Count, Here, 60.0, bBombsGone);
				for (int I = 5; I < Count; ++I) In.Planes[static_cast<size_t>(I)].At = Here + Vec(-260.0 - 160.0 * (I - 5), 0.0, 0.0);
				AirHold Hold;
				return Hold.Step(In.Planes, In.Groups, AirHold::Told()).Away;
			};
			const double Five = Asked(5, true), Seven = Asked(7, true), Laden = Asked(7, false);
			Check(Seven <= 1.5 * Five && Laden <= AirDesk::Overview::TypeAwayOf(31.6) && Seven <= Laden, "two that fall behind on the way home do not push it away from the rest", Said("%.0f m with them, %.0f m without, %.0f m with their bombs aboard", Seven, Five, Laden));
		}
	}

	// ---- The scene's side, read from its source ----
	size_t Count(const std::string& Text, const std::string& What)
	{
		size_t N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + What.size())) ++N;
		return N;
	}

	/** The body of the function whose definition starts with Head: to the first brace at a line's start. */
	std::string Body(const std::string& Text, const std::string& Head)
	{
		const size_t From = Text.find(Head);
		return From == std::string::npos ? std::string() : Text.substr(From, Text.find("\n}", From) - From);
	}

	void Source(const std::string& Root)
	{
		std::printf("the scene's side, from its source (%s)\n", Root.c_str());
		std::string Rules, Ship, Scene, Mine;
		if (!ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Battle/AirBattle.cpp", Scene) || !ReadText(Root + "/Battle/AirBattleHold.cpp", Mine))
		{
			Check(false, "read the scene's source", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyHoldFight\"), TEXT(\"The camera keeps to the fight\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoHoldFight\"), false, TEXT(\"TheaterAirHoldFight\") }") == 1
			&& Count(Ship, "{ TEXT(\"flyHoldFight\"), EKind::LandRule") == 1 && Count(Mine, "return FLandLive::RuleNow(TEXT(\"flyHoldFight\"));") == 1, "the row flyHoldFight on the card and in the ship list, read by the air battle", "");
		Check(Count(Body(Scene, "bool AAirBattle::BeginReplay("), "\tHoldRead();") == 1 && Count(Body(Scene, "bool AAirBattle::BeginLiveCall("), "\tHoldRead();") == 1, "read once as each battle opens, a recording's and a live one's", "");
		const size_t Steady = Scene.find("if (S.Show.Smooth() && S.bSteadyEye)"), Asked = Scene.find("if (HoldAim(Real, HeldAt, CrowdSpan, OverAway))"), Old = Scene.find("S.Over.Step(S.Show.Planes(), Picked, Real, FocusAnchor, !bLookSet);");
		Check(Steady < Asked && Asked < Old && Old != std::string::npos && Count(Scene, "HoldAim(") == 1, "asked in the strategy camera alone, the old pick of groups where it holds nothing", "");
		const std::string Held_ = Body(Mine, "bool AAirBattle::HoldAim(");
		Check(Count(Held_, "(S.Watch < 0 && !S.Hand.empty())") == 1 && Count(Held_, "Told.Only = S.Watch;") == 1 && Count(Held_, "Told.QuietFor = S.HoldQuiet;") == 1, "several squadrons in his hand: as it was; one followed: his; his hand on the camera told", "");
		// (each switch's Off leaves the state it had: nothing before the row's own test but how long his hand has been off)
		Check(Held_.find("if (!S.bHoldFight ") < Held_.find("S.Hold.Step(") && Held_.find("if (!S.bHoldFight ") < Held_.find("bLookSet = false;"), "off, nothing of it runs", "");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source") Source(Argv[2]);
	else
	{
		Law();
		bool bMixed = false;
		for (int I = 1; I < Argc; ++I)
		{
			if (std::string(Argv[I]) == "--mixed") bMixed = true;
			else Play(Argv[I], bMixed);
		}
	}
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
