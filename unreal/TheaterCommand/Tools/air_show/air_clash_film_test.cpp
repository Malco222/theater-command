// The first attack, filmed (Battle/AirClashFilm; AIR-SCENE.md item 201, release 2, 25 December 2026; Brian, that day: "i want
// the air battles to be grand and epic feeling", "make it realistic and cinimatic feeling"; the Battle rules card's row
// "flyClashFilm").
//
// It plays each recorded battle as the scene does (AAirBattle::Tick: the show with the rows that ship on, the bomb run's eye,
// then this row, at the player's own pace) and measures:
// - the films: one a battle at the most; how long each part of it is, and all of it;
// - the picture on every frame: the one gone in with, large, and the one he goes for; the bomber while the eye is beside her,
//   and he who comes at her until he is past; an engine of hers set on fire, soon seen past her body; and the formation as it
//   ends; no cloud between, clear of the ground;
// - the eye: a cut to each take but the last, no other; no jolt, no fast turn; no aircraft near it;
// - his hand: none begun while it was on the camera a moment ago; one ended at once by it, and no more that battle; none
//   with the bomb run's own eye;
// - with --high: the raid drawn at its real height (the row flyHighRaid), the same again; with --mixed, some boxes higher;
// - with --source <Source/TheaterCommand>: the row and the scene's hooks, read from its source (it cannot be built here).
//
// Usage: air_clash_film_test [--high | --mixed] [--least N] [--list] <recording.json> ...   (N: a whole film in so many at the least)
//        air_clash_film_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirClashFilm.h"
#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirLee.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	using Vec = AirShow::Vec;
	using Take = AirClashFilm::Take;
	using Part = AirDesk::BombEye::Part;
	int Failed = 0;
	bool bList = false;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s: %s%s%s%s\n", bOk ? "pass" : "FAIL", What.c_str(), Detail.empty() ? "" : " (", Detail.c_str(), Detail.empty() ? "" : ")");
		Failed += bOk ? 0 : 1;
	}

	std::string Said(const char* How, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Line[240];
		std::snprintf(Line, sizeof Line, How, A, B, C, D);
		return Line;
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

	/** Where a point falls in a shot's picture, 16 by 9: -1 to 1 across and up inside it; false behind the eye. OutWide:
	 * how much of the picture's width a thing Size metres long takes there. */
	bool InPicture(const AirDesk::BombEye::Shot& Shot, const Vec& P, double Size, double& OutX, double& OutY, double& OutWide)
	{
		const Vec F = (Shot.Look - Shot.Eye).Unit(), R = F.Cross(Vec(0.0, 0.0, 1.0)).Unit(), U = R.Cross(F), D = P - Shot.Eye;
		const double Z = D.Dot(F), Half = std::tan(Shot.Lens * 0.5 * Pi / 180.0);
		if (Z <= 0.1) return false;
		OutX = D.Dot(R) / (Z * Half);
		OutY = D.Dot(U) / (Z * Half * 9.0 / 16.0);
		OutWide = 0.5 * Size / (Z * Half);
		return true;
	}

	bool Inside(double X, double Y, double Most)
	{
		return std::fabs(X) < Most && std::fabs(Y) < Most;
	}

	/** Whether her body (a twentieth of her span to each side of its middle line: 1.6 m for a Lancaster) is between an eye and the engine that burns on her. */
	bool Hidden(const AirShow::PlaneOut& Her, const Vec& Eye)
	{
		const double Up = Her.Pitch * Pi / 180.0, East = Her.Heading * Pi / 180.0, Low = Her.Bank * Pi / 180.0;
		const Vec Nose(std::sin(East) * std::cos(Up), std::cos(East) * std::cos(Up), std::sin(Up)), Flat(std::cos(East), -std::sin(East), 0.0), Over = Flat.Cross(Nose);
		const Vec Right = Flat * std::cos(Low) - Over * std::sin(Low), Top = Over * std::cos(Low) + Flat * std::sin(Low), Off = Eye - Her.At;
		const double Y = Off.Dot(Right), T = Her.Burns.Y / (Her.Burns.Y - Y);
		return Her.Burns.Y * Y < 0.0 && std::fabs(Her.Burns.Z + (Off.Dot(Top) - Her.Burns.Z) * T) < 0.052 * Her.Span;
	}

	/** A film as it was seen. */
	struct Seen
	{
		double FireHid = 0.0, FireSeen = 0.0; // beside her as she burns, he past her: real seconds her body hid it, and did not
		int FireLate = 0; // frames of it hidden more than FireS air seconds after that
		int Frames = 0, Cuts = 0, LooseCuts = 0, Smoked = 0; // (Smoked: cuts to beside her, or to the formation, in the smoke of one who burns)
		int HerOut = 0, ComesOut = 0, ComesSeen = 0, HimOut = 0, PreyOut = 0, Clouded = 0; // frames that failed (or, Seen, were looked at)
		double Real = 0.0, First = 0.0, Beside = 0.0, With = 0.0, Away = 0.0;     // real seconds of each part
		double ComesBig = 0.0, HimSmall = 1e9, HimBig = 0.0;        // of the picture's width: he who comes, and the one gone in with
		double Nearest = 1e9, Low = 1e9;                            // metres (over what is kept off, times 1.1 spans): another aircraft; the ground
		double Turn = 0.0, Jolt = 0.0, Pace = 0.0;                  // degrees a real second; metres a real second, squared; air seconds a real one
		int Rest = 0;                                              // bombers in the last picture
		double RestBig = 0.0;                                      // and the largest of them, of the picture's width
		std::string Close;                                         // who came nearest, and when
		int Fires = 0;                                             // frames with a gun of his firing in the picture
	};

	struct Played
	{
		std::vector<Seen> Films;
		std::vector<AirClashFilm::Taken> All;
		int Together = 0;
		bool bBusy = false, bTouchedOver = false, bTouchedAgain = false;
		double Touched = 0.0, RunFrom = -1.0;
	};

	Played Play(const AirFeed::Recording& Rec)
	{
		Played Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238u);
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
		Show.SetPressOn(true);
		Show.SetPassFire(true);
		Show.SetEngineOut(true);
		Show.SetEngineSpent(true);
		Show.SetBail(true);
		Show.SetCrashes(true);
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		AirSky::Placing Place = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
		if (Land && !Land->IsEmpty())
		{
			Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
			Place.Ground = Show.Ground;
			Place.GroundTop = AirGround::BoardLand::LandHigh;
		}
		Place.bBreak = AirFeed::BreakOver(Rec.Board, Rec.Views.front().Groups);
		const AirSky::Field Sky = AirSky::Lay(Rec.Board.Cloud, Place);
		Show.CloudTop = Sky.DeckTop;
		const auto SeenPast = [&Sky](const Vec& A, const Vec& B) {
			const double Mid = 0.5 * (Sky.Base + Sky.Top);
			if (Sky.DeckTop <= 0.0 || (A.Z - Mid) * (B.Z - Mid) >= 0.0) return true;
			const Vec Cross = A + (B - A) * ((A.Z - Mid) / (A.Z - B.Z));
			return Sky.DeckAt(Cross.X, Cross.Y) <= 0.0;
		};
		AirDesk::Desk Desk;
		Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
		AirDesk::BombEye Bombs;
		// (the row itself; the same with his hand never long off the camera; the same with his hand on it a second in)
		AirClashFilm Film, Busy, Touched;
		size_t Next = 0;
		auto TakeNext = [&]
		{
			const AirFeed::Frame& F = Rec.Views[Next++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Desk.Take(F);
		};
		const double End = Rec.Views.back().Head.T, Scale = std::max(0.1, Rec.Board.Scale);
		double T = Rec.Views.front().Head.T, AirWas = 0.0;
		while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		Show.Effects.clear();
		Vec EyeWas, GoWas, WayWas;
		int Smooth = 0;
		double Told = 0.0, FiredAt = -1.0;
		while (T < End - 1e-9)
		{
			// (half an air second in each of his, as the player's own pace is)
			const double Dt = 1.0 / 30.0;
			T = std::min(End, T + 0.5 * Dt / Scale);
			while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Desk.Reach(Show.Shown());
			Bombs.Watch(Show, Desk.MySideIndex());
			const double Air = Show.AirNow();
			AirClashFilm::Told Now;
			Now.Real = Dt;
			Now.QuietFor = 100.0;
			Now.bFree = Bombs.Now().What == Part::None;
			Now.Sun = Vec(0.5, -0.6, 0.62).Unit();
			Now.Base = Sky.Base;
			const Take Was = Film.Of();
			Film.Watch(Show, Now);
			AirClashFilm::Told Hand = Now;
			Hand.QuietFor = AirClashFilm::QuietS - 1.0;
			Busy.Watch(Show, Hand);
			Out.bBusy = Out.bBusy || Busy.On();
			Touched.Watch(Show, Now);
			Out.bTouchedAgain = Out.bTouchedAgain || (Out.bTouchedOver && Touched.On());
			if (Touched.On())
			{
				Out.Touched += Dt;
				if (Out.Touched >= 1.0)
				{
					Touched.GiveUp();
					Out.bTouchedOver = true;
				}
			}
			Out.Together += Film.On() && Bombs.Now().What != Part::None ? 1 : 0;
			const AirDesk::BombEye::Shot& Shot = Film.Now();
			if (Film.On())
			{
				if (Was == Take::None) Out.Films.emplace_back();
				if (Shot.bCut) Smooth = 0;
				Seen& It = Out.Films.back();
				const AirClashFilm::Taken& Whom = Film.All.back();
				++It.Frames;
				It.Real += Dt;
				It.Cuts += Shot.bCut ? 1 : 0;
				It.LooseCuts += Shot.bCut && Film.Of() == Was ? 1 : 0;
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					const double Up = P.Pitch * Pi / 180.0, East = P.Heading * Pi / 180.0;
					It.Smoked += Shot.bCut && (Film.Of() == Take::Beside || Film.Of() == Take::Away) && P.bShown && P.bBurning
						&& AirLee::Blown(P.At, Vec(std::sin(East) * std::cos(Up), std::cos(East) * std::cos(Up), std::sin(Up)) * P.Speed, Shot.Eye, Vec(), 0.0) ? 1 : 0;
				}
				It.Pace = std::max(It.Pace, (Air - AirWas) / Dt);
				double X = 0.0, Y = 0.0, Wide = 0.0;
				std::map<int, const AirShow::PlaneOut*> By;
				It.Rest = 0;
				It.RestBig = 0.0;
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (!P.bShown) continue;
					By[P.Key] = &P;
					const double Off = (P.At - Shot.Eye).Length() / std::max(1.0, P.Span);
					if (Off < It.Nearest && !(Film.Of() != Take::Beside && Film.Of() != Take::Away && P.Key == (Film.Of() == Take::First || Whom.Next < 0 ? Whom.First : Whom.Next)))
					{
						It.Nearest = Off;
						It.Close = Said("%.0f", P.Key) + (P.bFighter ? ", a fighter" : ", a bomber") + (P.bFalling ? " going down" : "") + Said(", at air %.1f s", Air);
					}
					if (!P.bFighter && !P.bFalling && InPicture(Shot, P.At, P.Span, X, Y, Wide) && Inside(X, Y, 1.0) && Wide > 0.012)
					{
						++It.Rest;
						It.RestBig = std::max(It.RestBig, Wide);
					}
					It.Fires += P.bFighter && P.bFiring && InPicture(Shot, P.At, P.Span, X, Y, Wide) && Inside(X, Y, 1.0) && Wide > 0.01 ? 1 : 0;
				}
				It.Low = std::min(It.Low, Shot.Eye.Z - (Show.Ground ? std::max(0.0, Show.Ground(Shot.Eye.X, Shot.Eye.Y)) : 0.0));
				const auto Of = [&By](int Key) { const auto I = By.find(Key); return I == By.end() ? nullptr : I->second; };
				std::string Line;
				if (Film.Of() == Take::Beside)
				{
					It.Beside += Dt;
					const AirShow::PlaneOut* Her = Of(Whom.Bomber);
					if (Her && Her->bBurning && !Her->bFalling && Whom.PastAt >= 0.0)
					{
						FiredAt = FiredAt < 0.0 ? Air : FiredAt;
						const bool bHid = Hidden(*Her, Shot.Eye);
						(bHid ? It.FireHid : It.FireSeen) += Dt;
						It.FireLate += bHid && Air - FiredAt > AirClashFilm::FireS ? 1 : 0;
					}
					const bool bHer = Her && InPicture(Shot, Her->At, Her->Span, X, Y, Wide) && Inside(X, Y, 0.95);
					It.HerOut += bHer || !Her || Her->bFalling ? 0 : 1;
					if (Her) Line += Said("she %.2f %.2f wide %.2f; ", X, Y, Wide);
					const AirShow::PlaneOut* Him = Of(Whom.First);
					if (Him && Whom.PastAt < 0.0)
					{
						const bool bIn = InPicture(Shot, Him->At, Him->Span, X, Y, Wide) && Inside(X, Y, 1.0);
						++It.ComesSeen;
						It.ComesOut += bIn ? 0 : 1;
						It.ComesBig = std::max(It.ComesBig, bIn ? Wide : 0.0);
						It.Clouded += SeenPast(Shot.Eye, Him->At) ? 0 : 1;
						Line += Said("he %.2f %.2f wide %.3f, %.0f m", X, Y, Wide, (Him->At - Shot.Eye).Length());
					}
				}
				else
				{
					const bool bFirst = Film.Of() == Take::First || Whom.Next < 0;
					const AirShow::PlaneOut* Him = Of(bFirst ? Whom.First : Whom.Next);
					const AirShow::PlaneOut* Prey = Of(Film.Her());
					(Film.Of() == Take::First ? It.First : Film.Of() == Take::Next ? It.With : It.Away) += Dt;
					if (Him)
					{
						const bool bIn = InPicture(Shot, Him->At, Him->Span, X, Y, Wide);
						Line += Said("he %.2f %.2f wide %.3f; ", X, Y, Wide);
						if (Film.Of() != Take::Away)
						{
							It.HimOut += bIn && Inside(X, Y, 0.9) ? 0 : 1;
							It.HimSmall = std::min(It.HimSmall, Wide);
							It.HimBig = std::max(It.HimBig, Wide);
						}
					}
					if (Prey)
					{
						const bool bIn = InPicture(Shot, Prey->At, Prey->Span, X, Y, Wide) && Inside(X, Y, 0.95);
						It.PreyOut += bIn || Prey->bFalling ? 0 : 1;
						It.Clouded += SeenPast(Shot.Eye, Prey->At) ? 0 : 1;
						Line += Said("she %.2f %.2f wide %.3f, %.0f m", X, Y, Wide, (Prey->At - Shot.Eye).Length());
					}
				}
				const Vec Way = (Shot.Look - Shot.Eye).Unit(), Go = (Shot.Eye - EyeWas) * (1.0 / Dt);
				double Turned = 0.0, Jolted = 0.0;
				if (Smooth >= 1) Turned = std::acos(std::clamp(Way.Dot(WayWas), -1.0, 1.0)) * 180.0 / Pi / Dt;
				if (Smooth >= 2) Jolted = (Go - GoWas).Length() / Dt;
				It.Turn = std::max(It.Turn, Turned);
				It.Jolt = std::max(It.Jolt, Jolted);
				++Smooth;
				EyeWas = Shot.Eye;
				GoWas = Go;
				WayWas = Way;
				if (bList && Air >= Told)
				{
					std::printf("    air %.2f %s: %s; %d bombers in it; turn %.0f, jolt %.0f\n", Air, Film.Of() == Take::First ? "first" : Film.Of() == Take::Beside ? "beside" : Film.Of() == Take::Next ? "next" : "away", Line.c_str(), It.Rest, Turned, Jolted);
					Told = Air + 0.5;
				}
			}
			AirWas = Air;
			Show.Effects.clear();
			if (Film.All.size() && !Film.On() && !Touched.On() && Air > Film.All.back().Till + 60.0) break;
		}
		Out.RunFrom = Bombs.RunFrom;
		Out.All = Film.All;
		return Out;
	}

	void Battle(const std::string& Path, bool bHigh, bool bMixed, int& Taken)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "read " + Path, Error);
			return;
		}
		if (bHigh || bMixed)
		{
			AirFeed::RaiseTo(Rec.Board, true, bMixed ? AirHeights::Level::Mixed : AirHeights::Level::High);
			AirFeed::RaiseViews(Rec.Board, Rec.Views);
		}
		const Played It = Play(Rec);
		std::printf("%s%s: %d filmed\n", Path.substr(Path.find_last_of('/') + 1).c_str(), bHigh ? ", at its real height" : bMixed ? ", at mixed heights" : "", static_cast<int>(It.Films.size()));
		Check(!It.bBusy, "none while his hand was on the camera a moment ago", "");
		Check(It.Together == 0, "never with the bomb run's own eye", "");
		Check(static_cast<int>(It.Films.size()) <= AirClashFilm::FilmsMost, "one a battle at the most", "");
		for (size_t K = 0; K < It.Films.size(); ++K)
		{
			const Seen& S = It.Films[K];
			const AirClashFilm::Taken& Told = It.All[K];
			const bool bWhole = Told.BesideAt >= 0.0 && S.ComesSeen > 0, bNext = Told.NextAt >= 0.0, bAway = Told.AwayAt >= 0.0;
			Taken += bWhole ? 1 : 0;
			std::printf("  from air %.1f s: %.1f real s behind %d, %.1f beside bomber %d; then %.1f behind %d at %d, and %.1f along them off bomber %d; %.1f in all\n", Told.From, S.First, Told.First, S.Beside, Told.Bomber, S.With, Told.Next, Told.Second, S.Away, Told.Last, S.Real);
			std::printf("    he who comes %.0f thousandths of the picture's width at the most, the one gone in with %.0f to %.0f; %d bombers in the last picture, the largest %.0f; the nearest aircraft %.2f spans, the ground %.0f m; %.0f degrees a second, %.0f m a second squared; %d frames with guns firing\n",
				1000.0 * S.ComesBig, 1000.0 * S.HimSmall, 1000.0 * S.HimBig, S.Rest, 1000.0 * S.RestBig, S.Nearest, S.Low, S.Turn, S.Jolt, S.Fires);
			// (nor cut from in a blink where her gunners hit him as it begins: it was a picture of 1.4 to 2.5 s)
			Check(S.First > 2.6 && S.Real > 7.0 && S.Real < 33.0, "behind the first, and not too long in all", Said("%.1f and %.1f s", S.First, S.Real));
			Check(S.HimOut == 0 && S.HimSmall > 0.15 && S.HimBig < 0.62, "he large in the picture while the eye is behind him", Said("%.0f frames not", S.HimOut));
			if (bWhole)
			{
				Check(S.Beside > 4.5 && S.Beside < (S.FireHid + S.FireSeen > 0.0 ? 16.5 : 12.0), "beside her long enough to see him come and go", Said("%.1f s", S.Beside));
				Check(S.HerOut == 0, "she in the picture while the eye is beside her", Said("%.0f frames not", S.HerOut));
				Check(S.ComesOut == 0 && (S.ComesBig > 0.03 || Told.PastAt - Told.BesideAt < 1.8), "he who comes at her in it until he is past, and grown", Said("%.0f of %.0f frames not; %.3f", S.ComesOut, S.ComesSeen, S.ComesBig));
			}
			if (bNext)
			{
				Check(S.With > 2.0, "gone in with the next", Said("%.1f s", S.With));
			}
			if (bAway)
			{
				Check(S.Away > 2.0 && S.Away < 6.6 && S.Rest > AirClashFilm::AlongLeast - 1 && S.RestBig > 0.15, "the formation as it ends, one of them large and others beyond her", Said("%.1f s, %.0f bombers, %.2f", S.Away, S.Rest, S.RestBig));
			}
			if (bNext || bAway)
			{
				Check(S.PreyOut == 0, "she he goes for, and she the eye is off, in the picture", Said("%.0f frames not", S.PreyOut));
			}
			Check(S.Smoked == 0, "no place taken in the smoke of one who burns", Said("%.0f", S.Smoked));
			Check(S.FireLate == 0 && (S.FireHid <= 0.0 || S.FireSeen > 2.0), "an engine set on fire beyond her body is soon seen past it", Said("%.1f real s hidden, %.1f not", S.FireHid, S.FireSeen));
			Check(S.Clouded == 0, "no cloud between", Said("%.0f frames", S.Clouded));
			Check(S.Nearest > 0.8 && S.Low > 11.0, "nothing in the eye's way", S.Close);
			Check(S.Cuts == 1 + (Told.BesideAt >= 0.0 ? 1 : 0) + (bNext ? 1 : 0) + (bAway ? 1 : 0) && S.LooseCuts == 0, "a cut to each of them, no other", Said("%.0f", S.Cuts));
			Check(S.Turn < 32.0 && S.Jolt < 45.0, "the eye steady, and no fast turn", Said("%.0f degrees a second, %.0f m a second squared", S.Turn, S.Jolt));
			Check(S.Pace < 0.52, "at the player's own pace, half a second of the air battle in each of his", Said("%.2f", S.Pace));
			Check(It.bTouchedOver && !It.bTouchedAgain && It.Touched < 1.1, "his hand on the camera ends it at once, and for the battle", Said("%.2f real s", It.Touched));
		}
	}

	// ---- The scene's side, read from its source ----

	size_t Count(const std::string& Text, const std::string& Asked)
	{
		size_t N = 0;
		for (size_t At = Text.find(Asked); At != std::string::npos; At = Text.find(Asked, At + Asked.size())) ++N;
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
		std::string Rules, Ship, Scene, Film, Crew, City, Ships;
		if (!ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Battle/AirBattle.cpp", Scene) || !ReadText(Root + "/Battle/AirBattleClashFilm.cpp", Film)
			|| !ReadText(Root + "/Battle/AirBattleBailFilm.cpp", Crew) || !ReadText(Root + "/Battle/AirBattleCity.cpp", City) || !ReadText(Root + "/Battle/AirBattleShipFilm.cpp", Ships))
		{
			Check(false, "read the scene's source", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyClashFilm\"), TEXT(\"The first attack, filmed\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoClashFilm\"), false, TEXT(\"TheaterAirClashFilm\") }") == 1
			&& Count(Ship, "TEXT(\"flyClashFilm\"), EKind::LandRule") == 1 && Count(Film, "return FLandLive::RuleNow(TEXT(\"flyClashFilm\"));") == 1, "the row flyClashFilm on the card and in the ship list, read by the air battle", "");
		Check(Count(Film, "S.bClashFilm = ClashFilmOn();") == 1 && Count(Body(Film, "void AAirBattle::ClashLook("), "if (!S.bClashFilm || S.ClashFilm.Over())") == 1, "off, nothing of it runs", "");
		const std::string Tick = Body(Scene, "void AAirBattle::Tick("), Aim = Body(Scene, "bool AAirBattle::BombEyeAim(");
		for (const char* Open : { "bool AAirBattle::BeginReplay(", "bool AAirBattle::BeginLiveCall(" }) Check(Count(Body(Scene, Open), "\tClashFilmRead();") == 1, "read once as a battle opens", Open);
		const size_t Others = Tick.find("ShipLook(Real, Clocked > 0.0);"), Look = Tick.find("ClashLook(Real, Clocked > 0.0);"), Bail = Tick.find("BailLook(Real, Clocked > 0.0);"), Effects = Tick.find("\tPlayEffects();");
		Check(Others < Look && Look < Bail && Bail < Effects && Effects != std::string::npos && Count(Tick, "S.Clock.bStrike = S.Clock.bStrike || S.ClashFilm.On();") == 1,
			"watched after the other shots and before a crew that bails out, the clock at the player's pace while it is on", "");
		Check(Count(Aim, "S.ClashFilm.GiveUp();") == 1 && Count(Aim, ": bClash ? S.ClashFilm.Now() : ") == 1 && Count(Scene, "S.ClashFilm.Now().Plane == P.Key)") == 1, "laid as the bomb run's eye is, the one it is with in its near shape, and given up at a hand on the camera", "");
		Check(Count(Film, "!S.LookBack.On() && !S.ShipFilm.On() && !S.BailFilm.On()") == 1 && Count(City, "&& !S.ClashFilm.On()") == 1 && Count(Ships, "&& !S.ClashFilm.On()") == 1 && Count(Crew, "&& !S.ClashFilm.On()") == 1
			&& Count(Film, "Told.bSoon = S.bBombEye") == 1, "never two shots at once, nor one just before the bomb run", "");
		Check(Count(Film, "Told.bSoon = Told.bSoon || (S.bBailFilm && S.BailFilm.Waits(S.Show));") == 1, "nor as a crew is about to bail out whose film is still to come", "");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source")
	{
		Source(Argv[2]);
		std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
		return Failed ? 1 : 0;
	}
	int Least = 0, Taken = 0;
	bool bHigh = false, bMixed = false;
	for (int A = 1; A < Argc; ++A)
	{
		const std::string Arg = Argv[A];
		if (Arg == "--high") bHigh = true;
		else if (Arg == "--mixed") bMixed = true;
		else if (Arg == "--list") bList = true;
		else if (Arg == "--least" && A + 1 < Argc) Least = std::atoi(Argv[++A]);
		else Battle(Arg, bHigh, bMixed, Taken);
	}
	Check(Taken >= Least, "whole films in enough of them", Said("%.0f, asked %.0f", Taken, Least));
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
