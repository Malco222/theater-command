// Which way the strategy camera looks at a fight between fighters (Battle/AirView; AIR-SCENE.md item 210, the Battle rules
// card's row "flyFightView"; 26 December 2026, the Mac's own pictures: a fighter squadron followed over the Rhineland, two
// aircraft and a deck of cloud, in a battle of hundreds; Brian: "more realistic, and dramatic battles").
//
// It plays each recorded battle as the scene does (AAirBattle::Tick: the clock at x1 with the slower pace, the show) with a
// fighter squadron of his followed, once along the raid's course as it was and once with the row on, and counts, each half
// second the camera is the player's, what stands in the picture: more of the battle, seldom nothing but her; how often it
// goes round, how fast at the most, and that no frame's turn jumps. Then what the law must do on skies made up for it; and, with
// --source, the scene's hooks.
//
// Usage: air_view_test <recording.json> ...
//        air_view_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirHold.h"
#include "Battle/AirShow.h"
#include "Battle/AirView.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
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

	double Round(double Degrees) { return Degrees - 360.0 * std::floor((Degrees + 180.0) / 360.0); }

	double Nth(std::vector<double> Of, double Share)
	{
		if (Of.empty()) return 0.0;
		const size_t N = static_cast<size_t>(Share * static_cast<double>(Of.size() - 1));
		std::nth_element(Of.begin(), Of.begin() + static_cast<std::ptrdiff_t>(N), Of.end());
		return Of[N];
	}

	/** Whether a place is in the picture of the strategy camera's lens, and how many pixels of 1920 a thing so far across is there. */
	double PixelsAt(const Vec& At, double Across, const Vec& Look, double Yaw, double Pitch, double Away)
	{
		const double H = Yaw * Pi / 180.0, P = Pitch * Pi / 180.0, Half = std::tan(27.5 * Pi / 180.0);
		const Vec F(std::sin(H) * std::cos(P), std::cos(H) * std::cos(P), std::sin(P)), R(std::cos(H), -std::sin(H), 0.0);
		const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X), D = At - (Look - F * Away);
		const double Z = D.Dot(F);
		if (Z < 5.0 || std::fabs(D.Dot(R)) > 0.97 * Z * Half || std::fabs(D.Dot(U)) > 0.97 * Z * Half * 9.0 / 16.0) return 0.0;
		return Across * 1920.0 / (2.0 * Half * Z);
	}

	/** How far from the picture's middle a place is, 1 at its edge (across or up, whichever is more). */
	double EdgeAt(const Vec& At, const Vec& Look, double Yaw, double Pitch, double Away)
	{
		const double H = Yaw * Pi / 180.0, P = Pitch * Pi / 180.0, Half = std::tan(27.5 * Pi / 180.0);
		const Vec F(std::sin(H) * std::cos(P), std::cos(H) * std::cos(P), std::sin(P)), R(std::cos(H), -std::sin(H), 0.0);
		const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X), D = At - (Look - F * Away);
		const double Z = D.Dot(F);
		return Z < 5.0 ? 9.0 : std::max(std::fabs(D.Dot(R)), std::fabs(D.Dot(U)) * 16.0 / 9.0) / (Z * Half);
	}

	/** The strategy camera with a squadron followed, as AimEye has it at the player's own zoom, turn and tilt (800 m, along his
	 * raid, -12), and with the row on what AirView lays over it. */
	struct Camera
	{
		bool bView = false;
		int Watch = -1;
		AirHold Hold;
		AirDesk::Overview Over;
		AirView View;
		AirView::Turn Turn;
		std::vector<AirShow::PlaneOut> Seen;
		int Anchor = -1, Cuts = 0, Jumps = 0;
		bool bSet = false;
		Vec Look;
		Vec Kept; // (what the look is moved by so that the fighter held stays in the picture, AirView::Keep)
		int Plane = -1;
		double Seen_ = 0.0, Out = 0.0, AtEdge = 0.0; // (the counts with a fighter held; with her out of the picture, and near its edge)
		double Away = 800.0, Fastest = 0.0, Unsteady = 0.0, Was = 0.0, Vel = 0.0;
		// (each half second: aircraft and ships in the picture)
		std::vector<double> Counts, Ships;
		double Lonely = 0.0, Looked = 0.0, Real = 0.0;

		void Aim(const AirShow::Show& Show, int Mine, double Yaw, double Dt)
		{
			AirHold::Told Told;
			Told.Real = Dt;
			Told.MySide = Mine;
			Told.Only = Watch;
			Told.Heading = Yaw;
			Told.bCut = !bSet;
			Told.bDeep = bView;
			const AirHold::Aim& Held = Hold.Step(Show.Planes(), Show.Groups(), Told);
			Plane = Held.Plane;
			if (Held.Keys.empty()) { bSet = false; return; }
			if (Held.bCut) { bSet = false; ++Cuts; }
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
			const AirDesk::Overview::Aim A = Over.Step(Seen, { 1 }, Dt, Anchor, !bSet, Held.Away);
			if (!A.bFound) { bSet = false; return; }
			const bool bCut = !bSet;
			Look = bSet ? Over.Look(Look, A.Focus, Dt) : A.Focus;
			Away = A.TypeAway;
			bSet = true;
			Real += Dt;
			if (!bView) return;
			AirView::Told View_;
			View_.Real = Dt;
			View_.Plane = Held.Plane;
			View_.bCut = bCut;
			View_.Yaw = Yaw;
			View_.Pitch = -12.0;
			View_.Away = Away;
			View_.Look = A.Focus;
			for (const AirShow::Ship& Ship : Show.Ships()) if (!Ship.bSunk) View_.Ships.push_back(Ship.At);
			Turn = View.Step(Show.Planes(), View_);
			View_.Yaw = Yaw + Turn.Yaw;
			View_.Pitch = -12.0 + Turn.Pitch;
			View_.Look = Look;
			Kept = View.Keep(Show.Planes(), View_);
			const double Now = Round(Turn.Yaw - Was) / Dt;
			if (!bCut)
			{
				Fastest = std::max(Fastest, std::fabs(Now));
				Unsteady = std::max(Unsteady, std::fabs(Now - Vel) / Dt);
			}
			Vel = bCut ? 0.0 : Now;
			Was = Turn.Yaw;
		}

		void Count(const AirShow::Show& Show, double Yaw)
		{
			if (!bSet) return;
			int In = 0, Afloat = 0;
			const Vec Look_ = Look + Kept;
			for (const AirShow::PlaneOut& Q : Show.Planes())
			{
				if (Plane < 0 || Q.Key != Plane || !Q.bShown || Q.bFalling) continue;
				const double Edge = EdgeAt(Q.At, Look_, Yaw + Turn.Yaw, -12.0 + Turn.Pitch, Away);
				Seen_ += 1.0;
				Out += Edge > 1.0 ? 1.0 : 0.0;
				AtEdge += Edge > 0.8 ? 1.0 : 0.0;
			}
			for (const AirShow::PlaneOut& Q : Show.Planes())
				if (Q.bShown && !Q.bOnGround && PixelsAt(Q.At, Q.Span > 1.0 ? Q.Span : 12.0, Look_, Yaw + Turn.Yaw, -12.0 + Turn.Pitch, Away) >= 12.0) ++In;
			for (const AirShow::Ship& Ship : Show.Ships())
				if (!Ship.bSunk && PixelsAt(Ship.At, Ship.Long, Look_, Yaw + Turn.Yaw, -12.0 + Turn.Pitch, Away) >= 12.0) ++Afloat;
			Counts.push_back(In);
			Ships.push_back(Afloat);
			Lonely += In <= 2 && Afloat == 0 ? 1.0 : 0.0;
			Looked += 1.0;
		}

		double Mean() const
		{
			double Sum = 0.0;
			for (size_t I = 0; I < Counts.size(); ++I) Sum += Counts[I] + Ships[I];
			return Counts.empty() ? 0.0 : Sum / static_cast<double>(Counts.size());
		}
	};

	void Play(const std::string& Path)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "read " + Path, Error);
			return;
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
		const auto TakeNext = [&]() {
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
		std::printf("%s\n", Rec.Key.c_str());
		if (Squadron < 0)
		{
			std::printf("    no fighters of his to follow\n");
			return;
		}
		Camera Was, Now;
		Now.bView = true;
		Was.Watch = Now.Watch = Squadron;
		for (int Frame = 0; T < EndT - 1e-9; ++Frame)
		{
			Clock.bStrike = Show.StrikeOn();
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
			const bool bShot = Bombs.Now().What != AirDesk::BombEye::Part::None;
			bool bUp = false;
			for (const AirShow::PlaneOut& P : Show.Planes()) bUp = bUp || (P.Group == Squadron && P.bShown && !P.bFalling && !P.bOnGround);
			if (!bUp) continue;
			for (Camera* C : { &Was, &Now })
			{
				if (bShot)
				{
					C->bSet = false;
					continue;
				}
				C->Aim(Show, Mine, Yaw, Dt);
				if (Cut.Cover() <= 0.0 && Frame % 10 == 0) C->Count(Show, Yaw);
			}
		}
		for (const Camera* C : { &Was, &Now })
			std::printf("    %-9s %4.0f real s: %4.1f in the picture (aircraft of 12 px or more, ships), aircraft: a quarter %2.0f, middle %2.0f, three quarters %2.0f; two or fewer and no ship %2.0f%%; %d cuts, %d times round\n", C->bView ? "row on" : "as it was", C->Real,
				C->Mean(), Nth(C->Counts, 0.25), Nth(C->Counts, 0.5), Nth(C->Counts, 0.75), 100.0 * C->Lonely / std::max(1.0, C->Looked), C->Cuts, C->View.Rounds);
		for (const Camera* C : { &Was, &Now }) std::printf("    the fighter held: out of the picture %2.0f%% of the time, out of it or at its edge %2.0f%%\n", 100.0 * C->Out / std::max(1.0, C->Seen_), 100.0 * C->AtEdge / std::max(1.0, C->Seen_));
		Check(Now.Seen_ < 20.0 || (Now.Out <= 0.04 * Now.Seen_ && Now.AtEdge <= 0.12 * Now.Seen_), "the fighter held stays in the picture", Said("out of it %.1f%% of the time, was %.1f%%", 100.0 * Now.Out / std::max(1.0, Now.Seen_), 100.0 * Was.Out / std::max(1.0, Was.Seen_)));
		const double LonelyWas = Was.Lonely / std::max(1.0, Was.Looked), LonelyNow = Now.Lonely / std::max(1.0, Now.Looked);
		// (over a fleet most of what is in the picture are its ships, there either way)
		const bool bFleet = Nth(Was.Ships, 0.75) > 0.0;
		Check(Now.Mean() >= (bFleet ? 1.0 : 1.4) * Was.Mean(), "more of the battle in the picture of the squadron he follows", Said("%.1f, was %.1f", Now.Mean(), Was.Mean()));
		Check(LonelyNow <= std::max(LonelyWas, 0.08), "and no more often an empty sky about one or two, or seldom", Said("%.0f%% of the time, was %.0f%%", 100.0 * LonelyNow, 100.0 * LonelyWas));
		Check(Now.View.Rounds <= 1.0 + Now.Real / 45.0, "it goes round once in three quarters of a minute at the most, over the battle", Said("%.0f times in %.0f real s", Now.View.Rounds, Now.Real));
		Check(Now.Fastest <= AirView::TurnMost + 0.01, "never faster than a slow walk round her", Said("%.1f degrees a real second", Now.Fastest));
		Check(Now.Unsteady <= 2.0 * AirView::TurnMost / AirView::TurnEase, "and without a jolt", Said("its speed changes by %.1f degrees a second in a second at the most", Now.Unsteady));
		Check(Now.Cuts <= std::ceil(Now.Real / 30.0), "two cuts a minute at most, as with the camera as it was", Said("%.0f in %.0f real s", Now.Cuts, Now.Real));
	}

	// ---- The law, on skies made up for it: a fighter held at Here, and a crowd some way off ----
	struct Sky
	{
		std::vector<AirShow::PlaneOut> Planes;
		void Put(int Group, int Count, const Vec& At, double Span, double Apart = 60.0)
		{
			for (int I = 0; I < Count; ++I)
			{
				AirShow::PlaneOut P;
				P.Key = Group * 100 + I;
				P.Group = Group;
				P.Span = Span;
				P.bFighter = Span < 20.0;
				P.bShown = true;
				P.At = At + Vec(Apart * (I % 4), Apart * (I / 4), 0.0);
				Planes.push_back(P);
			}
		}
		void Move(int Group, const Vec& By)
		{
			for (AirShow::PlaneOut& P : Planes) if (P.Group == Group) P.At = P.At + By;
		}
	};

	struct Watcher
	{
		AirView View;
		AirView::Told Told;
		AirView::Turn Out;
		double Fastest = 0.0;
		Watcher()
		{
			Told.Real = 0.05;
			Told.Plane = 100;
			Told.Yaw = 200.0;
			Told.Away = 400.0;
			Told.Look = Vec(0.0, 0.0, 7000.0);
			Told.bCut = true;
		}
		void For(const Sky& In, double Seconds)
		{
			for (double At = 0.0; At < Seconds; At += Told.Real)
			{
				const double Was = Out.Yaw;
				const bool bCut = Told.bCut || Told.bHand; // (his hand: the scene has it in his own turn)
				Out = View.Step(In.Planes, Told);
				if (!bCut) Fastest = std::max(Fastest, std::fabs(Round(Out.Yaw - Was)) / Told.Real);
				Told.bCut = Told.bHand = false;
			}
		}
		/** How far the way it looks is off a way of the compass, degrees. */
		double Off(double Way) const { return std::fabs(Round(Told.Yaw + Out.Yaw - Way)); }
	};

	void Law()
	{
		std::printf("the law, on skies made up for it\n");
		const Vec Here(0.0, 0.0, 7000.0), East(1800.0, 0.0, 7000.0), North(0.0, 1800.0, 7000.0);
		{
			Sky In;
			In.Put(1, 1, Here, 11.0);
			In.Put(2, 16, East, 31.6);
			Watcher W;
			W.For(In, 0.05);
			Check(W.Off(90.0) < 27.5, "the picture is cut to a fighter: the bombers are behind her from the first frame", Said("looks %.0f degrees off them", W.Off(90.0)));
			const double First = W.Out.Yaw;
			W.For(In, 120.0);
			Check(W.Out.Yaw == First && W.View.Rounds == 0, "nothing changes: it stands", "");
			// (they are gone round to the north, a few of them left behind on either side: never an empty sky)
			In.Put(3, 4, East, 31.6);
			In.Put(4, 4, North, 31.6);
			In.Move(2, North - East);
			W.For(In, AirView::BetterS - 0.6);
			Check(W.View.Rounds == 0, "they are elsewhere for a few seconds: it stays", "");
			W.For(In, 40.0);
			Check(W.Off(0.0) < 27.5 && W.View.Rounds == 1 && W.Fastest <= AirView::TurnMost + 1e-6, "they are elsewhere for good: it goes round to them, slowly", Said("%.0f degrees off them, %.1f degrees a second at the most", W.Off(0.0), W.Fastest));
			// (a new crowd every six seconds: not after each)
			const int Rounds = W.View.Rounds;
			for (int I = 0; I < 20; ++I)
			{
				In.Move(2, (I % 2 ? North - East : East - North));
				W.For(In, 6.0);
			}
			Check(W.View.Rounds - Rounds <= 120.0 / AirView::StayS + 1.0, "a battle that swirls: it goes round no oftener than every quarter of a minute", Said("%.0f times in 120 s", W.View.Rounds - Rounds));
		}
		{
			// (all of them gone from behind her at once: sooner, she is alone in the picture)
			Sky In;
			In.Put(1, 1, Here, 11.0);
			In.Put(2, 16, East, 31.6);
			Watcher W;
			W.For(In, 10.0);
			In.Move(2, North - East);
			W.For(In, AirView::BareBetterS + 1.0);
			Check(W.View.Rounds == 1, "nobody left behind her: it goes round to where they are in two seconds", "");
			W.For(In, 30.0);
			// (and they fly round her, two degrees a second: it goes with them)
			double Farthest = 0.0;
			W.Fastest = 0.0;
			for (double Way = 0.0; Way < 180.0; Way += 0.1)
			{
				Vec Mid;
				for (const AirShow::PlaneOut& P : In.Planes) if (P.Group == 2) Mid = Mid + P.At * (1.0 / 16.0);
				In.Move(2, Here + Vec(1800.0 * std::sin(Way * Pi / 180.0), 1800.0 * std::cos(Way * Pi / 180.0), 0.0) - Mid);
				W.For(In, 0.05);
				Farthest = std::max(Farthest, W.Off(Way));
			}
			Check(Farthest < 27.5 && W.View.Rounds == 1 && W.Fastest <= AirView::DriftMost + 1e-6, "they fly round her: it goes with them, no faster than it must", Said("%.0f degrees off them at the most, %.1f degrees a second", Farthest, W.Fastest));
		}
		{
			Sky In;
			In.Put(1, 1, Here, 11.0);
			In.Put(2, 16, East, 31.6);
			Watcher W;
			W.For(In, 1.0);
			// (his hand: the scene takes the turn into his own, and tells of it)
			const double Looked = W.Told.Yaw + W.Out.Yaw;
			W.Told.Yaw = Looked + 100.0;
			W.Told.bHand = true;
			W.For(In, 60.0);
			Check(W.Out.Yaw == 0.0 && W.Out.Pitch == 0.0 && W.View.Rounds == 0, "his hand on the camera: the way he turned it, for as long as the picture is not cut", "");
			W.Told.bCut = true;
			W.For(In, 0.05);
			Check(W.Off(90.0) < 27.5, "cut to another fighter, it is the camera's again", "");
			W.Told.Plane = -1;
			W.For(In, 40.0);
			Check(std::fabs(W.Out.Yaw) < 0.1 && std::fabs(W.Out.Pitch) < 0.1 && W.Fastest <= AirView::TurnMost + 1e-6, "from her to a formation without a cut: eased back to his own way of looking", Said("%.2f degrees off it", W.Out.Yaw));
			W.Told.bCut = true;
			W.For(In, 1.0);
			Check(W.Out.Yaw == 0.0 && W.Out.Pitch == 0.0, "a formation held: his own way of looking", "");
		}
		{
			Sky In;
			In.Put(1, 1, Here, 11.0);
			Watcher W;
			W.For(In, 60.0);
			Check(W.Out.Yaw == 0.0 && W.Out.Pitch == 0.0, "nobody else in the sky: his own way of looking", "");
			// (ships below, to the west)
			W.Told.Ships = { Vec(-9000.0, 0.0, 0.0), Vec(-9600.0, 700.0, 0.0), Vec(-10500.0, -900.0, 0.0) };
			W.Told.Look = Vec(0.0, 0.0, 3000.0);
			In.Planes.front().At = W.Told.Look;
			W.Told.bCut = true;
			W.For(In, 0.05);
			Check(W.Off(270.0) < 27.5, "a fleet below: she is seen against it", Said("%.0f degrees off it", W.Off(270.0)));
		}
		{
			// (a crowd on either side, a low sun behind the nearer: that one from above, the glare over the picture's edge, or the other)
			Sky In;
			In.Put(1, 1, Here, 11.0);
			In.Put(2, 16, Vec(-90.0, -1800.0, 7000.0), 31.6);
			In.Put(3, 16, Vec(-90.0, 1800.0, 7000.0), 31.6);
			Watcher W;
			W.Told.Yaw = 150.0;
			W.Told.Sun = Vec(0.0, -0.995, 0.1);
			W.For(In, 0.05);
			const auto Seen = [&W](const Vec& At, double Across) { return PixelsAt(At, Across, W.Told.Look, W.Told.Yaw + W.Out.Yaw, W.Told.Pitch + W.Out.Pitch, W.Told.Away); };
			int Bombers = 0;
			for (const AirShow::PlaneOut& P : In.Planes) Bombers += !P.bFighter && Seen(P.At, P.Span) > 12.0 ? 1 : 0;
			Check(Bombers >= 12 && Seen(W.Told.Look + W.Told.Sun * 1e8, 1e6) <= 0.0, "a crowd on either side: one of them, and never the glare of a low sun beside it", Said("%.0f of 16 bombers in the picture", Bombers));
		}
	}

	/** The look goes with the fighter held (AirView::Keep), on one flown by hand. */
	void Keeps()
	{
		const Vec Here(0.0, 0.0, 6000.0), Right(1.0, 0.0, 0.0), Up(0.0, 0.0, 1.0);
		const double Half = 800.0 * std::tan(27.5 * Pi / 180.0), Dt = 1.0 / 60.0;
		AirView::Told Told;
		Told.Real = Dt;
		Told.Plane = 100;
		Told.Yaw = 0.0;
		Told.Pitch = 0.0;
		Told.Away = 800.0;
		Told.Look = Here;
		Sky In;
		In.Put(1, 1, Here, 11.0);
		Vec& Her = In.Planes.front().At;
		const auto Edge = [&](const Vec& Kept) { return EdgeAt(Her, Here + Kept, 0.0, 0.0, 800.0); };
		{
			AirView V;
			Her = Here + Right * (0.4 * Half) + Up * (0.4 * Half * 9.0 / 16.0);
			for (int I = 0; I < 120; ++I) V.Keep(In.Planes, Told);
			Check(V.Kept().Length() == 0.0, "well inside the picture: the look is not moved", "");
			Told.Plane = -1;
			Her = Here + Right * (2.0 * Half);
			for (int I = 0; I < 120; ++I) V.Keep(In.Planes, Told);
			Check(V.Kept().Length() == 0.0, "a formation held: nor there", "");
			Told.Plane = 100;
		}
		for (const bool bUp : { false, true })
		{
			// (she pulls away at 150 metres a second, turns about and comes back)
			AirView V;
			double Far = 0.0, Most = 0.0, Hop = 0.0;
			Vec One, Two;
			for (int I = 0; I < 60 * 24; ++I)
			{
				const double T = I * Dt, Off = 900.0 * std::sin(2.0 * Pi * T / 24.0 * 1.0) * (bUp ? 0.6 : 1.0);
				Her = Here + (bUp ? Up : Right) * Off;
				const Vec Now = V.Keep(In.Planes, Told);
				Far = std::max(Far, Edge(Now));
				Most = std::max(Most, std::fabs(Off) / (Half * (bUp ? 9.0 / 16.0 : 1.0)));
				if (I > 2) Hop = std::max(Hop, (Now - Two * 2.0 + One).Length() * 960.0 / Half);
				One = Two;
				Two = Now;
			}
			Check(Most > 1.8 && Far < 0.95, bUp ? "she climbs out of the picture: the look goes up with her" : "she flies out of the picture: the look goes with her", Said("%.2f of the way to its edge at the most (she went %.2f)", Far, Most));
			Check(Hop < 1.0, "and without a jolt", Said("%.2f pixels a frame in a frame at the most", Hop));
			Check(V.Kept().Length() < 1.0, "she is back in its middle: so is the look", Said("%.2f m", V.Kept().Length()));
		}
		{
			AirView V;
			Her = Here + Right * (1.6 * Half);
			Told.bCut = true;
			V.Keep(In.Planes, Told);
			Check(Edge(V.Kept()) <= AirView::KeepAcross, "a cut to her: she is in it from the first frame", Said("%.2f of the way to its edge", Edge(V.Kept())));
			Told.bCut = false;
			// (another of her squadron is looked at, on the other side: over to her, no faster than KeepMost)
			Sky Two;
			Two.Put(1, 2, Here, 11.0);
			Two.Planes[0].At = Her;
			Two.Planes[1].At = Here - Right * (1.6 * Half);
			Told.Plane = 101;
			double Fast = 0.0, Past = 0.0;
			Vec Was = V.Kept();
			for (int I = 0; I < 60 * 6; ++I)
			{
				const Vec Now = V.Keep(Two.Planes, Told);
				Fast = std::max(Fast, (Now - Was).Length() / Dt / Half);
				Past = std::max(Past, EdgeAt(Two.Planes[1].At, Here + Now, 0.0, 0.0, 800.0) < 0.6 ? 1.0 : 0.0);
				Was = Now;
			}
			Check(Fast <= AirView::KeepMost * 1.01 && Past == 0.0 && EdgeAt(Two.Planes[1].At, Here + Was, 0.0, 0.0, 800.0) <= AirView::KeepAcross + 0.001, "over to another: at a walk, not past her", Said("%.2f half pictures a second at the most", Fast));
			V.KeepNone();
			Check(V.Kept().Length() == 0.0, "the look somebody else's: nothing kept", "");
			for (const double Long : { 0.5, 2.0, 0.0 })
			{
				Told.Real = Long;
				for (int I = 0; I < 20; ++I) V.Keep(Two.Planes, Told);
				Check(std::isfinite(V.Kept().X) && V.Kept().Length() < 2.0 * Half, "a long frame, or none: it holds", Said("%.1f s, %.0f m", Long, V.Kept().Length()));
			}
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
		std::string Rules, Ship, Scene, Mine, Hold, Camera_;
		if (!ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Battle/AirBattle.cpp", Scene) || !ReadText(Root + "/Battle/AirBattleView.cpp", Mine)
			|| !ReadText(Root + "/Battle/AirBattleHold.cpp", Hold) || !ReadText(Root + "/Battle/AirBattleCamera.cpp", Camera_))
		{
			Check(false, "read the scene's source", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyFightView\"), TEXT(\"The camera looks into the fight\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoFightView\"), false, TEXT(\"TheaterAirFightView\") }") == 1
			&& Count(Ship, "{ TEXT(\"flyFightView\"), EKind::LandRule") == 1 && Count(Mine, "return FLandLive::RuleNow(TEXT(\"flyFightView\"));") == 1, "the row flyFightView on the card and in the ship list, read by the air battle", "");
		Check(Count(Body(Scene, "bool AAirBattle::BeginReplay("), "\tFightViewRead();") == 1 && Count(Body(Scene, "bool AAirBattle::BeginLiveCall("), "\tFightViewRead();") == 1, "read once as each battle opens, a recording's and a live one's", "");
		const size_t Own = Scene.find("Down = Pitch, Heading = Yaw;"), Asked = Scene.find("FightViewLook(Real, Focus, Away, Heading, Down);"), Faced = Scene.find("const FRotator Facing(Down, Heading, 0.0);");
		Check(Own < Asked && Asked < Faced && Faced != std::string::npos && Count(Scene, "FightViewLook(") == 1, "laid over his own turn and tilt in the strategy camera alone, before the eye is placed", "");
		// (each switch's Off leaves the state it had: nothing before the row's own test)
		const size_t Eased = Scene.find("const AirShow::Vec LookWas = AirShow::Vec(LookAt.Y / U, LookAt.X / U, LookAt.Z / U) - S.View.Kept();"), Moved = Scene.find("const AirShow::Vec LookNow = FightViewKeep(Real, S.Over.Look(LookWas, Focus, Real), Away, Heading, Down);"),
			None = Scene.find("S.View.KeepNone();"), Cut = Scene.find("const AirShow::Vec LookNow = FightViewKeep(Real, Focus, Away, Heading, Down);");
		Check(Asked < Eased && Eased < Moved && Moved < None && None < Cut && Cut < Faced && Count(Scene, "FightViewKeep(") == 2 && Count(Scene, "S.View.KeepNone();") == 1, "the look moved for the fighter held once it is eased, and what it was moved by taken off it first; begun afresh on a cut", "");
		for (const char* Of : { "void AAirBattle::FightViewLook(", "void AAirBattle::FightViewTaken(", "AirShow::Vec AAirBattle::FightViewKeep(" })
		{
			const std::string Its = Body(Mine, Of);
			const size_t Off = Its.find("if (!S.bFightView)");
			Check(Off != std::string::npos && Off < Its.find("Yaw") && Off < Its.find("S.View"), std::string("off, nothing of it runs: ") + Of, "");
		}
		Check(Count(Hold, "Told.bDeep = S.bFightView;") == 1 && Count(Hold, "S.HeldPlane = Held.Plane;") == 1 && Hold.find("S.HeldPlane = -1;") < Hold.find("if (!S.bHoldFight "), "what is held is AirHold's, told once a frame, and nobody where it holds nothing", "");
		// (his own Yaw is written by his hand alone: the films of a moment take a change of it for that)
		Check(Count(Body(Mine, "void AAirBattle::FightViewLook("), "\tYaw ") == 0 && Count(Body(Scene, "void AAirBattle::Orbit("), "FightViewTaken();") == 1
			&& Body(Scene, "void AAirBattle::Orbit(").find("FightViewTaken();") < Body(Scene, "void AAirBattle::Orbit(").find("Yaw += DeltaPixels.X"), "his drag goes on from where the picture stands, and nothing else writes his own turn", "");
		Check(Count(Camera_, "S.bViewHand = true;") == 1, "let go of an aircraft, the way he looked at it is his", "");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source") Source(Argv[2]);
	else
	{
		Law();
		Keeps();
		for (int I = 1; I < Argc; ++I) Play(Argv[I]);
	}
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
