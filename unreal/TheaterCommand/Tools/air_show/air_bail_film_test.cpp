// A crew that bails out, filmed (Battle/AirBailFilm; AIR-SCENE.md item 185, release 2, 25 December 2026; Brian, that night:
// "make it realistic and cinimatic feeling" and "remember parachutes"; the Battle rules card's row "flyBailFilm").
//
// It plays each recorded battle as the scene does (AAirBattle::Tick: the show with its crews' parachutes, the bomb run's eye,
// then this row, at the player's own pace) and measures:
// - the takes: one a battle at the most, only of a crew of four or more out of a bomber still going fast; how long it is
//   beside her, with the man before his canopy is full, and after;
// - the picture on every frame: she in it while the eye is beside her; then the man in it and large enough, and his canopy
//   too once it is full; she never in the way between, no other aircraft near the eye, no cloud between, clear of the ground;
// - the eye: one cut to begin, one more to the man at the most, no jolt, no fast turn;
// - his hand: none begun while it was on the camera a moment ago; one ended at once by it, and no more that battle; none
//   with the bomb run's own eye, nor just before it; none at all where no crew is seen to bail out (Show::SetBail off);
// - with --high or --mixed: the raid drawn at its real height (the row flyHighRaid), all of it or with its high squadrons
//   over the rest, the same again;
// - with --source <Source/TheaterCommand>: the row and the scene's hooks, read from its source (it cannot be built here).
//
// Usage: air_bail_film_test [--high|--mixed] [--least N] <recording.json> ...   (N: a take in so many of them at the least)
//        air_bail_film_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirBailFilm.h"
#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"
#include "Battle/LandJson.h"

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
	using Take = AirBailFilm::Take;
	using Part = AirDesk::BombEye::Part;
	int Failed = 0;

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

	/** How near the line from A to B passes a point. */
	double OffLine(const Vec& A, const Vec& B, const Vec& P)
	{
		const Vec D = B - A;
		const double T = std::clamp((P - A).Dot(D) / std::max(1e-9, D.Dot(D)), 0.0, 1.0);
		return (P - (A + D * T)).Length();
	}

	/** How near him, in metres where he is, a flame streaming Long metres from Root along Way stands to a man as the eye sees them. */
	double BesideFlame(const Vec& Eye, const Vec& Him, const Vec& Root, const Vec& Way, double Long)
	{
		const Vec To = Him - Eye;
		const double Far = To.Length();
		double Least = 1e9;
		for (double S = 0.0; S <= Long; S += 1.0)
		{
			const Vec On = Root + Way * S - Eye;
			Least = std::min(Least, std::acos(std::clamp(To.Dot(On) / std::max(1e-9, Far * On.Length()), -1.0, 1.0)) * Far);
		}
		return Least;
	}

	/** A take as it was seen. */
	struct Seen
	{
		int Frames = 0, Cuts = 0, LooseCuts = 0;
		int HerOut = 0, ManOut = 0, SilkOut = 0, FillOut = 0, Hidden = 0, Clouded = 0; // frames that failed
		double Real = 0.0, Beside = 0.0, Falling = 0.0, Hanging = 0.0;    // real seconds of each part
		double Small = 1e9, Big = 0.0, SilkBig = 0.0, FillFar = 0.0, ManFar = 0.0; // of the picture's width: the man, his canopy; and how far to its edge
		double Her = 1e9, Nearest = 1e9, Low = 1e9;                       // metres: the bomber, another aircraft, the ground
		double Turn = 0.0, Jolt = 0.0, Pace = 0.0;                        // degrees a real second; metres a real second, squared; air seconds a real one
		double Fast = 0.0;
		double Flames = 0.0;                                              // real seconds a man stood in the picture where her flames are
	};

	struct Played
	{
		std::vector<Seen> Takes;
		std::vector<AirBailFilm::Taken> All;
		int Together = 0, Crews = 0;
		bool bBusy = false, bUnasked = false, bTouchedOver = false, bTouchedAgain = false;
		double Touched = 0.0;
	};

	Played Play(const AirFeed::Recording& Rec)
	{
		Played Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238u);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBombRun(true);
		Show.SetEngineOut(true);
		Show.SetStragFall(true);
		Show.SetBail(true);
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
		AirBailFilm Film, Busy, Touched;
		size_t Next = 0;
		auto TakeNext = [&]
		{
			const AirFeed::Frame& F = Rec.Views[Next++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Desk.Take(F);
		};
		const double End = Rec.Views.back().Head.T, Scale = std::max(0.1, Rec.Board.Scale);
		double T = Rec.Views.front().Head.T, AirWas = 0.0, DtWas = 0.0;
		while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		Show.Effects.clear();
		Vec EyeWas, GoWas, WayWas, HerWas;
		int Smooth = 0;
		std::map<int, Vec> Fires; // (where each burning aircraft's fire is, by its trail's key: eight a craft, the first its own)
		while (T < End - 1e-9)
		{
			// (half an air second in each of his, as the player's own pace is; coarser while nothing is filmed, to be quick)
			const double Dt = Film.On() || Touched.On() ? 1.0 / 30.0 : 1.0 / 8.0;
			T = std::min(End, T + 0.5 * Dt / Scale);
			while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Desk.Reach(Show.Shown());
			Bombs.Watch(Show, Desk.MySideIndex());
			const double Air = Show.AirNow();
			AirBailFilm::Told Now;
			Now.Real = Dt;
			Now.QuietFor = 100.0;
			Now.bFree = Bombs.Now().What == Part::None;
			Now.bSoon = Bombs.RunFrom < 0.0 && AirBailFilm::RunSoon(Show, Desk.MySideIndex(), Rec.Board.TargetX, Rec.Board.TargetY);
			Now.Sun = Vec(0.5, -0.6, 0.62);
			Now.Base = Sky.Base;
			for (const AirShow::Thing& One : Show.Things())
			{
				Out.Crews += One.Kind == AirShow::ThingKind::Chute && One.Man.bOn && One.Man.Nth == 0 && One.Man.Of >= AirBailFilm::MenLeast && One.Age > 0.0 && One.Age <= Air - AirWas ? 1 : 0;
			}
			const Take Was = Film.Of();
			Film.Watch(Show, Now);
			AirBailFilm::Told Hand = Now;
			Hand.QuietFor = AirBailFilm::QuietS - 1.0;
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
			for (const AirShow::Fx& One : Show.Effects)
			{
				if (One.Kind == AirShow::FxKind::TrailStart && One.What != "fire") Fires.erase(One.Key);
				else if (One.Kind == AirShow::FxKind::TrailStart || (One.Kind == AirShow::FxKind::TrailMove && Fires.count(One.Key))) Fires[One.Key] = One.At;
			}
			Out.Together += Film.On() && Bombs.Now().What != Part::None ? 1 : 0;
			const AirDesk::BombEye::Shot& Shot = Film.Now();
			if (Film.On())
			{
				if (Was == Take::None) Out.Takes.emplace_back();
				if (Shot.bCut) Smooth = 0;
				Seen& It = Out.Takes.back();
				const AirBailFilm::Taken& Told = Film.All.back();
				++It.Frames;
				It.Real += Dt;
				It.Cuts += Shot.bCut ? 1 : 0;
				It.LooseCuts += Shot.bCut && Film.Of() == Was ? 1 : 0;
				It.Pace = std::max(It.Pace, (Air - AirWas) / Dt);
				double X = 0.0, Y = 0.0, Wide = 0.0;
				const AirShow::PlaneOut* Her = nullptr;
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (!P.bShown) continue;
					if (P.Key == Told.Plane) Her = &P;
					else It.Nearest = std::min(It.Nearest, (P.At - Shot.Eye).Length());
				}
				const auto Burns = Her ? Fires.find(Her->Key * 8 + 1) : Fires.end();
				if (Burns != Fires.end() && Was != Take::None)
				{
					// (a man out of her a moment ago, seen where her flames stream from her engine: it looks as if he fell through them)
					const Vec Back = (HerWas - Her->At).Unit(Vec(0.0, 0.0, 1.0));
					It.Flames += std::any_of(Show.Things().begin(), Show.Things().end(), [&](const AirShow::Thing& One) {
						return One.Kind == AirShow::ThingKind::Chute && One.Man.bOn && !One.Man.bHeld && One.Man.From == Told.Plane && (One.At - Her->At).Length() < 30.0
							&& InPicture(Shot, One.At, 1.8, X, Y, Wide) && Inside(X, Y, 1.0) && BesideFlame(Shot.Eye, One.At, Burns->second, Back, 17.0) < 1.9;
					}) ? Dt : 0.0;
				}
				HerWas = Her ? Her->At : Vec();
				if (Her) It.Her = std::min(It.Her, (Her->At - Shot.Eye).Length() / Her->Span);
				It.Low = std::min(It.Low, Shot.Eye.Z - (Show.Ground ? std::max(0.0, Show.Ground(Shot.Eye.X, Shot.Eye.Y)) : 0.0));
				if (Film.Of() == Take::Beside)
				{
					It.Beside += Dt;
					It.HerOut += Her && !(InPicture(Shot, Her->At, Her->Span, X, Y, Wide) && Inside(X, Y, 0.9)) ? 1 : 0;
					It.Fast = std::max(It.Fast, Her ? Her->Speed : 0.0);
				}
				else
				{
					const AirShow::Thing* Him = nullptr;
					for (const AirShow::Thing& One : Show.Things())
					{
						if (One.Kind == AirShow::ThingKind::Chute && One.Man.bOn && One.Man.From == Told.Plane && One.Man.Nth == Told.Nth) Him = &One;
					}
					(Told.FullAt >= 0.0 ? It.Hanging : It.Falling) += Dt;
					if (Him && Air - Told.OutAt > 0.9)
					{
						const bool bIn = InPicture(Shot, Him->At, 1.8, X, Y, Wide);
						It.ManFar = std::max(It.ManFar, std::max(std::fabs(X), std::fabs(Y)));
						It.ManOut += bIn && Inside(X, Y, 0.92) ? 0 : 1;
						It.Small = std::min(It.Small, Wide);
						It.Big = std::max(It.Big, Wide);
						if (Told.FullAt >= 0.0 && Air - Told.FullAt > 1.2)
						{
							// (his canopy: its middle some 6.5 m over him along his lines)
							const bool bSilk = InPicture(Shot, Him->At + Vec(0.0, 0.0, 6.5), 7.0, X, Y, Wide);
							It.SilkOut += bSilk && Inside(X, Y, 0.92) ? 0 : 1;
							It.SilkBig = std::max(It.SilkBig, Wide);
						}
						if (Him->Age > Him->Man.Opens - 0.8 * AirBail::FillS && Told.FullAt < 0.0)
						{
							// (and as the silk fills, streaming from him yet: the moment the take is for)
							const bool bSilk = InPicture(Shot, Him->At + (Show.BailsIn() - Him->Vel).Unit(Vec(0.0, 0.0, 1.0)) * 6.5, 7.0, X, Y, Wide);
							It.FillOut += bSilk && Inside(X, Y, 0.95) ? 0 : 1;
							It.FillFar = std::max(It.FillFar, std::max(std::fabs(X), std::fabs(Y)));
						}
						It.Hidden += Her && OffLine(Shot.Eye, Him->At, Her->At) < 0.5 * Her->Span ? 1 : 0;
						It.Clouded += SeenPast(Shot.Eye, Him->At) ? 0 : 1;
					}
				}
				const Vec Way = (Shot.Look - Shot.Eye).Unit(), Go = (Shot.Eye - EyeWas) * (1.0 / Dt);
				if (Smooth >= 1) It.Turn = std::max(It.Turn, std::acos(std::clamp(Way.Dot(WayWas), -1.0, 1.0)) * 180.0 / Pi / Dt);
				if (Smooth >= 2 && DtWas == Dt) It.Jolt = std::max(It.Jolt, (Go - GoWas).Length() / Dt);
				++Smooth;
				EyeWas = Shot.Eye;
				GoWas = Go;
				WayWas = Way;
			}
			AirWas = Air;
			DtWas = Dt;
			Show.Effects.clear();
		}
		Out.All = Film.All;
		// (and where no crew is seen to bail out, nothing)
		AirShow::Show Plain(1u);
		AirFeed::Apply(Rec.Board, Plain);
		AirBailFilm Never;
		for (const AirFeed::Frame& F : Rec.Views)
		{
			Plain.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Plain.Advance(F.Head.T - 1.0);
			AirBailFilm::Told Now;
			Now.Real = 0.1;
			Now.QuietFor = 100.0;
			Never.Watch(Plain, Now);
			Out.bUnasked = Out.bUnasked || Never.On();
			Plain.Effects.clear();
		}
		return Out;
	}

	void Battle(const std::string& Path, AirHeights::Level Asked, int& Taken)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "read " + Path, Error);
			return;
		}
		const bool bHigh = Asked != AirHeights::Level::Rules;
		if (bHigh)
		{
			AirFeed::RaiseTo(Rec.Board, true, Asked);
			AirFeed::RaiseViews(Rec.Board, Rec.Views);
		}
		const Played It = Play(Rec);
		std::printf("%s%s: %d crews of %d or more get out, %d filmed\n", Path.substr(Path.find_last_of('/') + 1).c_str(), bHigh ? ", at its real height" : "", It.Crews, AirBailFilm::MenLeast, static_cast<int>(It.Takes.size()));
		Check(!It.bUnasked, "nothing filmed where no crew is seen to bail out", "");
		Check(!It.bBusy, "none while his hand was on the camera a moment ago", "");
		Check(It.Together == 0, "never with the bomb run's own eye", "");
		Check(static_cast<int>(It.Takes.size()) <= AirBailFilm::TakesMost, "one crew a battle at the most", "");
		for (size_t K = 0; K < It.Takes.size(); ++K)
		{
			const Seen& S = It.Takes[K];
			const AirBailFilm::Taken& Told = It.All[K];
			++Taken;
			std::printf("  bomber %d, %d men, from air %.1f s: %.1f real s beside her, %.1f with man %d as he falls, %.1f under his canopy\n", Told.Plane, Told.Men, Told.From, S.Beside, S.Falling, Told.Nth, S.Hanging);
			std::printf("    he is %.0f to %.0f thousandths of the picture's width, his canopy %.0f; she %.2f spans off at the nearest, the next aircraft %.0f m, the ground %.0f m; %.0f degrees a second and %.0f m a second squared at the most\n",
				1000.0 * S.Small, 1000.0 * S.Big, 1000.0 * S.SilkBig, S.Her, S.Nearest, S.Low, S.Turn, S.Jolt);
			Check(Told.Men >= AirBailFilm::MenLeast && S.Fast > AirBailFilm::FastLeast, "a crew of four or more, out of a bomber going fast", Said("%.0f men, %.0f m a second", Told.Men, S.Fast));
			Check(S.Beside > 1.5 && S.Beside < 12.0 && S.Falling > 1.5 && S.Hanging > AirBailFilm::HoldS - 0.2 && S.Real < AirBailFilm::MostS, "beside her, out with one of them, and held on him under his canopy", Said("%.1f, %.1f and %.1f s", S.Beside, S.Falling, S.Hanging));
			Check(S.HerOut == 0, "she in the picture while the eye is beside her", Said("%.0f frames not", S.HerOut));
			Check(S.Flames < 0.5, "no man seen for long where her flames are", Said("%.2f s", S.Flames));
			Check(S.ManOut == 0 && S.SilkOut == 0 && S.Small > 0.012 && S.Big < 0.25, "he in the picture from a second after he is out, and his canopy when it is full", Said("%.0f and %.0f frames not; he %.2f of the way to its edge at the most", S.ManOut, S.SilkOut, S.ManFar));
			Check(S.FillOut == 0, "and his canopy as it fills", Said("%.0f frames not, %.2f of the way to the picture's edge at the most", S.FillOut, S.FillFar));
			Check(S.Hidden == 0 && S.Clouded == 0, "neither she nor a cloud between", Said("%.0f and %.0f frames", S.Hidden, S.Clouded));
			Check(S.Her > 0.95 && S.Nearest > 25.0 && S.Low > 11.0, "nothing in the eye's way", "");
			Check(S.Cuts >= 1 && S.Cuts <= 2 && S.LooseCuts == 0, "a cut to begin, one more to him at the most, no other", Said("%.0f", S.Cuts));
			Check(S.Turn < 32.0 && S.Jolt < 40.0, "the eye steady, and no fast turn", Said("%.0f degrees a second, %.0f m a second squared", S.Turn, S.Jolt));
			Check(S.Pace < 0.52, "at the player's own pace, half a second of the air battle in each of his", Said("%.2f", S.Pace));
			Check(It.bTouchedOver && !It.bTouchedAgain && It.Touched < 1.1, "his hand on the camera ends it at once, and for the battle", Said("%.2f real s", It.Touched));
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
		std::string Rules, Ship, Scene, Film, City, Ships;
		if (!ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Battle/AirBattle.cpp", Scene) || !ReadText(Root + "/Battle/AirBattleBailFilm.cpp", Film)
			|| !ReadText(Root + "/Battle/AirBattleCity.cpp", City) || !ReadText(Root + "/Battle/AirBattleShipFilm.cpp", Ships))
		{
			Check(false, "read the scene's source", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyBailFilm\"), TEXT(\"A crew bails out, filmed\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoBailFilm\"), false, TEXT(\"TheaterAirBailFilm\") }") == 1
			&& Count(Ship, "TEXT(\"flyBailFilm\"), EKind::LandRule") == 1 && Count(Film, "return FLandLive::RuleNow(TEXT(\"flyBailFilm\"));") == 1, "the row flyBailFilm on the card and in the ship list, read by the air battle", "");
		Check(Count(Film, "S.bBailFilm = BailFilmOn() && S.Show.Bail();") == 1 && Count(Body(Film, "void AAirBattle::BailLook("), "if (!S.bBailFilm || S.BailFilm.Over())") == 1, "only with crews who leave by their own hatches; off, nothing of it runs", "");
		const std::string Tick = Body(Scene, "void AAirBattle::Tick("), Aim = Body(Scene, "bool AAirBattle::BombEyeAim(");
		for (const char* Open : { "bool AAirBattle::BeginReplay(", "bool AAirBattle::BeginLiveCall(" })
		{
			const std::string It = Body(Scene, Open);
			Check(Count(It, "\tBailFilmRead();") == 1 && It.find("\tBailFilmRead();") > It.find("EngineOutRead(S.Show);") && It.find("EngineOutRead(S.Show);") != std::string::npos, "read once as a battle opens, after the crews are", Open);
		}
		const size_t Others = Tick.find("ShipLook(Real, Clocked > 0.0);"), Look = Tick.find("BailLook(Real, Clocked > 0.0);"), Effects = Tick.find("\tPlayEffects();");
		Check(Others < Look && Look < Effects && Effects != std::string::npos && Count(Tick, "S.Clock.bStrike = S.Clock.bStrike || S.BailFilm.On();") == 1, "watched after the other shots, before the effects are cleared, the clock at the player's pace while it is on", "");
		Check(Count(Aim, "S.BailFilm.GiveUp();") == 1 && Count(Aim, ": bCrew ? S.BailFilm.Now() : S.BombEye.Now();") == 1 && Count(Scene, "S.BailFilm.Now().Plane == P.Key)") == 1, "laid as the bomb run's eye is, she in her near shape, and given up at a hand on the camera", "");
		Check(Count(Film, "!S.LookBack.On() && !S.ShipFilm.On()") == 1 && Count(City, "!S.ShipFilm.On() && !S.BailFilm.On()") == 1 && Count(Ships, "!S.LookBack.On() && !S.BailFilm.On()") == 1 && Count(Film, "Told.bSoon = S.bBombEye") == 1, "never two shots at once, nor one just before the bomb run", "");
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
	AirHeights::Level Asked = AirHeights::Level::Rules;
	for (int A = 1; A < Argc; ++A)
	{
		const std::string Arg = Argv[A];
		if (Arg == "--high") Asked = AirHeights::Level::High;
		else if (Arg == "--mixed") Asked = AirHeights::Level::Mixed;
		else if (Arg == "--least" && A + 1 < Argc) Least = std::atoi(Argv[++A]);
		else Battle(Arg, Asked, Taken);
	}
	Check(Taken >= Least, "filmed in enough of them", Said("%.0f, asked %.0f", Taken, Least));
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
