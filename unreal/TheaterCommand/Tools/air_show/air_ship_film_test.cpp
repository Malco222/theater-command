// The attacks on ships, filmed, and the torpedoes' tracks on the sea (Battle/AirShipFilm; AIR-SCENE.md item 149, release 2,
// 24 December 2026; Brian, that day: "realistic like I'm watching a World War II movie"; the Battle rules card's row
// "flyShipFilm").
//
// It plays each recorded battle as the scene does (AAirBattle::Tick: the clock at x1 with the slower pace, the show with its
// ships struck as the bombs land, the bomb run's eye, then this row) and measures:
// - the takes: one torpedo run and one or two dives over a fleet, none over a city, and a ship alone as she is struck by any
//   other bomb or torpedo; how long, how far apart, and that the ship is struck while she is watched; and, of every ship
//   the battle ends, how many are seen to go;
// - the picture on every frame: the aircraft big enough and inside it, the ship inside it, no other aircraft in the eye's
//   way, the eye over the sea and clear of every hull, no jump but a cut, no fast turn, no cloud between;
// - his hand: none begun while it was on the camera a moment ago; one ended at once by it, and no more that battle; none at
//   all where the ships are not struck as the bombs land;
// - the tracks: one at a ship's side in the moment each torpedo strikes her, the others past her bow and stern, all of them
//   over open sea; and the kit's trail of their kind lying on the sea where it was laid, whatever the wind;
// - with --source <Source/TheaterCommand>: the row and the scene's hooks, read from its source (it cannot be built here).
//
// Usage: air_ship_film_test <battle-fx.json> <recording.json> ...
//        air_ship_film_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShipFilm.h"
#include "Battle/AirShore.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"
#include "Battle/LandJson.h"
#include "Effects/TheaterFxCore.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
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
	using Take = AirShipFilm::Take;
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

	double Long(const Vec& V)
	{
		return std::sqrt(V.Dot(V));
	}

	/** Where a point falls in a shot's picture, 16 by 9: -1 to 1 across and up inside it; false behind the eye. OutWide:
	 * how much of the picture's width a thing Size metres long takes there. */
	bool InPicture(const AirDesk::BombEye::Shot& Shot, const Vec& P, double Size, double& OutX, double& OutY, double& OutWide)
	{
		Vec F = Shot.Look - Shot.Eye;
		F = F * (1.0 / std::max(1e-6, Long(F)));
		Vec R(F.Y, -F.X, 0.0);
		R = R * (1.0 / std::max(1e-6, Long(R)));
		const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X);
		const Vec D = P - Shot.Eye;
		const double Z = D.Dot(F);
		if (Z <= 0.1) return false;
		const double Half = std::tan(Shot.Lens * 0.5 * Pi / 180.0);
		OutX = D.Dot(R) / (Z * Half);
		OutY = D.Dot(U) / (Z * Half * 9.0 / 16.0);
		OutWide = 0.5 * Size / (Z * Half);
		return true;
	}

	/** How far P lies outside a ship's hull (0 or less: on her). */
	double OffHull(const AirShow::Ship& S, const Vec& P)
	{
		const double Dx = P.X - S.At.X, Dy = P.Y - S.At.Y, Sn = std::sin(S.Face), Cs = std::cos(S.Face);
		return std::max(std::fabs(Dx * Sn + Dy * Cs) - S.Long * 0.5, std::fabs(Dx * Cs - Dy * Sn) - S.Beam * 0.5);
	}

	/** One take as it was seen. */
	struct Seen
	{
		Take First = Take::None;
		int Ship = -1;
		double From = 0.0, Real = 0.0, Rest = 0.0;    // real seconds: begun, how long, since the last ended
		double StruckAt = -1.0, AfterStruck = 0.0;    // since it began; and held after
		int Frames = 0, Behind = 0;                   // frames; of them with the aircraft flown with
		int HersOut = 0, ShipOut = 0, Clouded = 0, Cuts = 0, LooseCuts = 0;
		double Small = 1e9, Big = 0.0;                // the aircraft, of the picture's width
		double ShipSmall = 1e9, ShipBig = 0.0;        // the ship, in the part that is hers
		double Nearest = 1e9, Hull = 1e9, Low = 1e9;  // metres: another aircraft, a hull, the ground or sea
		double Turn = 0.0, Jump = 0.0, Pace = 0.0;    // degrees a real second; metres a frame against her; battle seconds a second
	};

	struct Played
	{
		std::vector<Seen> Takes;
		std::vector<AirTorpedoTracks::Track> Tracks;
		int Torpedoed = 0, Untracked = 0;             // torpedo hits; of them with no track to her side in that moment
		double OffSide = 0.0, MissHull = 1e9, Aground = 0.0, Fastest = 0.0, Along = 1e9;
		bool bBusy = false, bUnstruck = false, bNeither = false;
		double TouchedReal = 0.0;
		bool bTouchedAgain = false, bTouchedOver = false;
		int Together = 0;                             // frames with the bomb run's eye on too, and not lending the picture
		int Ended = 0, EndsSeen = 0, Moments = 0;     // ships that end; of them in the picture; moments apart they end in
		bool bBombsThen = false;                      // the bomb run's eye had the moment the torpedo planes let go
		bool bHarbour = false;                        // among a harbour's works
		bool bLevelOnly = false;                      // neither torpedo planes nor dive bombers: nothing to ride along with
	};

	Played Play(const AirFeed::Recording& Rec, double Speed)
	{
		Played Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238u);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBombRun(true);
		Show.SetShipStruck(true);
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Rec.Board.Painted() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		AirSky::Placing Place = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
		if (Land && !Land->IsEmpty())
		{
			Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
			Place.Ground = Show.Ground;
			Place.GroundTop = AirGround::BoardLand::LandHigh;
		}
		const auto Rides = [](const AirShow::Group& G) { return G.Strike == "torpedo" || G.Strike == "dive"; };
		Out.bLevelOnly = std::none_of(Rec.Views.front().Groups.begin(), Rec.Views.front().Groups.end(), Rides);
		// (a harbour's works, as the scene tells the show of them: AIR-SCENE.md item 219)
		const AirShore::Standing Works(Rec.Board.Port.Yard, Rec.Board.Port.Tanks);
		if (!Rec.Board.Port.Yard.empty())
		{
			Show.Works = [&Works](double X, double Y) { return Works.At(X, Y); };
			Out.bHarbour = true;
		}
		const auto Under = [&Show](double X, double Y) { return std::max(Show.Ground ? std::max(0.0, Show.Ground(X, Y)) : 0.0, Show.Works ? Show.Works(X, Y) : 0.0); };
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
		AirDesk::Clock Clock;
		Clock.Speed = Speed;
		Clock.SetRealPace(true);
		AirDesk::TimeCut Cut;
		AirDesk::BombEye Bombs;
		Bombs.SetRide(true);
		double EndedAt = -1e9;
		bool bSeenThen = false;
		// (the row itself; the same with his hand never long off the camera; the same with his hand on it a second in)
		AirShipFilm Film, Busy, Touched;
		AirTorpedoTracks Tracks;
		size_t Next = 0;
		std::map<int, AirShow::Ship> Ships;
		auto TakeNext = [&]
		{
			const AirFeed::Frame& F = Rec.Views[Next++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Desk.Take(F);
		};
		const double End = Rec.Views.back().Head.T, Scale = std::max(0.1, Rec.Board.Scale), Dt = 1.0 / 30.0;
		double T = Rec.Views.front().Head.T, Real = 0.0, Ended = -1e9;
		while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		Show.Effects.clear();
		Take Was = Take::None;
		size_t TakesWas = 0;
		Vec EyeWas, WayWas, HersWas;
		const double Stands = std::sqrt(AirShipFilm::Beyond * AirShipFilm::Beyond + AirShipFilm::Aside * AirShipFilm::Aside + AirShipFilm::Above * AirShipFilm::Above);
		bool bWithWas = false;
		while (T < End - 1e-9)
		{
			Clock.bStrike = Show.StrikeOn() || Film.On();
			std::string Tag;
			const double Asked = Clock.Step(Dt, Desk.Head(), Scale, Tag);
			const double Run = Cut.Step(Asked, Clock.PlayerRun(), Clock.FastShare(), Clock.Home(), Dt, Scale);
			if (Run <= 0.0 && Desk.Head().bOver) break;
			Real += Dt;
			T = std::min(End, T + Run);
			while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Desk.Reach(Show.Shown());
			Bombs.Watch(Show, Desk.MySideIndex());
			const double Air = Show.AirNow();
			AirShipFilm::Told Now;
			Now.Real = Run > 0.0 ? Dt : 0.0;
			Now.QuietFor = 100.0;
			Now.bFree = Cut.Cover() <= 0.0;
			Now.bLends = Bombs.Lends();
			Now.bBombs = !Now.bLends && Bombs.Now().What != AirDesk::BombEye::Part::None;
			Now.Sun = Vec(0.5, -0.6, 0.62);
			Now.Seen = SeenPast;
			Film.Watch(Show, Now);
			Bombs.Lend(Film.On());
			AirShipFilm::Told Hand = Now;
			Hand.QuietFor = AirShipFilm::QuietS - 1.0;
			Busy.Watch(Show, Hand);
			Out.bBusy = Out.bBusy || Busy.On();
			Hand = Now;
			Hand.bFree = Now.bFree && Out.TouchedReal < 1.0;
			Touched.Watch(Show, Hand);
			Out.TouchedReal += Touched.On() ? Dt : 0.0;
			Out.bTouchedAgain = Out.bTouchedAgain || (Touched.Over() && Touched.On());
			Out.bTouchedOver = Touched.Over();
			Tracks.Watch(Show);
			for (const AirShow::Ship& S : Show.Ships()) Ships[S.Id] = S;
			for (const AirTorpedoTracks::Track& K : Tracks.All) Out.bBombsThen = Out.bBombsThen || (K.Began <= Air && Air <= K.Ends && Bombs.Now().What != AirDesk::BombEye::Part::None);
			Out.Together += Film.On() && Bombs.Now().What != AirDesk::BombEye::Part::None && !Bombs.Lends() ? 1 : 0;
			// (each torpedo that strikes: a track of its own ends at her side in that moment)
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind != AirShow::FxKind::ShipHit || E.What != "torpedo") continue;
				++Out.Torpedoed;
				const bool bOne = std::any_of(Tracks.All.begin(), Tracks.All.end(), [&](const AirTorpedoTracks::Track& K) { return K.bStrikes && K.Ship == E.Key && std::fabs(K.Ends - Air) < 0.2; });
				Out.Untracked += bOne ? 0 : 1;
			}
			const AirDesk::BombEye::Shot& Shot = Film.Now();
			if (Film.On())
			{
				const bool bFresh = Was == Take::None || Film.All.size() != TakesWas;
				if (bFresh)
				{
					Out.Takes.emplace_back();
					Out.Takes.back().First = Film.Of();
					Out.Takes.back().Ship = Film.Ship();
					Out.Takes.back().From = Real;
					Out.Takes.back().Rest = Was == Take::None ? Real - Ended : 0.0;
				}
				Seen& It = Out.Takes.back();
				++It.Frames;
				It.Real += Dt;
				It.Pace = std::max(It.Pace, Run / Dt / Speed);
				const bool bCut = bFresh || (Film.Of() == Take::Ship && Was != Take::Ship);
				TakesWas = Film.All.size();
				It.Cuts += Shot.bCut ? 1 : 0;
				It.LooseCuts += Shot.bCut != bCut ? 1 : 0;
				for (const AirShow::Fx& E : Show.Effects)
				{
					if ((E.Kind == AirShow::FxKind::ShipHit || E.Kind == AirShow::FxKind::ShipSunk) && E.Key == It.Ship && It.StruckAt < 0.0) It.StruckAt = It.Real;
				}
				It.AfterStruck += It.StruckAt >= 0.0 ? Dt : 0.0;
				double X = 0.0, Y = 0.0, Wide = 0.0;
				Vec Hers;
				bool bWith = false;
				const bool bOff = Film.Of() == Take::Ship;
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (!P.bShown) continue;
					if (P.Key == Shot.Plane && !bOff && !P.bFalling)
					{
						Hers = P.At;
						// (until the eye lets her go, near the ship)
						bWith = It.StruckAt < 0.0 && Long(P.At - Shot.Eye) < 1.03 * std::max(AirShipFilm::LeastSpan, P.Span) * Stands;
						if (bWith)
						{
							++It.Behind;
							const bool bIn = InPicture(Shot, P.At, P.Span, X, Y, Wide) && std::fabs(X) < 0.75 && std::fabs(Y) < 0.8;
							It.HersOut += bIn ? 0 : 1;
							It.Small = std::min(It.Small, Wide);
							It.Big = std::max(It.Big, Wide);
						}
					}
					else It.Nearest = std::min(It.Nearest, Long(P.At - Shot.Eye));
				}
				const AirShow::Ship& S = Ships[It.Ship];
				It.ShipOut += InPicture(Shot, S.At + Vec(0.0, 0.0, 0.07 * S.Long), S.Long, X, Y, Wide) && std::fabs(X) < 0.9 && std::fabs(Y) < 0.9 ? 0 : 1;
				if (bOff)
				{
					It.ShipSmall = std::min(It.ShipSmall, Wide);
					It.ShipBig = std::max(It.ShipBig, Wide);
				}
				It.Clouded += SeenPast(Shot.Eye, S.At) ? 0 : 1;
				It.Low = std::min(It.Low, Shot.Eye.Z - Under(Shot.Eye.X, Shot.Eye.Y));
				if (Shot.Eye.Z < 70.0)
				{
					for (const auto& One : Ships) It.Hull = std::min(It.Hull, OffHull(One.second, Shot.Eye));
				}
				Vec Way = Shot.Look - Shot.Eye;
				Way = Way * (1.0 / std::max(1e-6, Long(Way)));
				if (!bCut)
				{
					It.Turn = std::max(It.Turn, std::acos(std::clamp(Way.Dot(WayWas), -1.0, 1.0)) * 180.0 / Pi / Dt);
					if (bWith && bWithWas) It.Jump = std::max(It.Jump, Long((Shot.Eye - EyeWas) - (Hers - HersWas)));
					else if (bOff) It.Jump = std::max(It.Jump, Long(Shot.Eye - EyeWas));
				}
				EyeWas = Shot.Eye;
				WayWas = Way;
				HersWas = Hers;
				bWithWas = bWith;
			}
			else if (Was != Take::None) Ended = Real;
			// (the ships that end: in this picture or the bomb run's, or not seen)
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind != AirShow::FxKind::ShipSunk) continue;
				const AirDesk::BombEye::Shot& On = Film.On() ? Film.Now() : Bombs.Now();
				const AirShow::Ship& S = Ships[E.Key];
				double X = 0.0, Y = 0.0, Wide = 0.0;
				const bool bSeen = On.What != AirDesk::BombEye::Part::None && InPicture(On, S.At + Vec(0.0, 0.0, 0.07 * S.Long), S.Long, X, Y, Wide) && std::fabs(X) < 0.95 && std::fabs(Y) < 0.95 && Wide > 0.05;
				++Out.Ended;
				// (those of one moment: the picture can only be on one of them)
				if (Real - EndedAt > 6.0)
				{
					++Out.Moments;
					EndedAt = Real;
					bSeenThen = false;
				}
				Out.EndsSeen += bSeen && !bSeenThen ? 1 : 0;
				bSeenThen = bSeenThen || bSeen;
			}
			Was = Film.Of();
			Show.Effects.clear();
		}
		Out.Tracks = Tracks.All;
		for (const AirTorpedoTracks::Track& K : Tracks.All)
		{
			const AirShow::Ship& S = Ships[K.Ship];
			const Vec Way = K.Way();
			Out.Fastest = std::max(Out.Fastest, std::hypot(Way.X, Way.Y));
			Out.Along = std::min(Out.Along, std::fabs(Way.X * std::cos(S.Face) - Way.Y * std::sin(S.Face)) / std::max(1e-6, std::hypot(Way.X, Way.Y)));
			double Gap = 1e9;
			for (int I = 0; I <= 40; ++I)
			{
				const Vec P = K.From + (K.To - K.From) * (I / 40.0);
				Out.Aground = std::max(Out.Aground, Under(P.X, P.Y));
				for (const auto& One : Ships)
				{
					// (one that strikes ends at a hull)
					if (!K.bStrikes || I < 38) Gap = std::min(Gap, OffHull(One.second, P));
				}
			}
			Out.MissHull = std::min(Out.MissHull, Gap);
			if (K.bStrikes)
			{
				double Side = 1e9;
				for (const auto& One : Ships) Side = std::min(Side, std::fabs(OffHull(One.second, K.To)));
				Out.OffSide = std::max(Out.OffSide, Side);
			}
		}
		// (and where no ship is known to be struck as the bombs land, nothing)
		AirShow::Show Plain(1u);
		AirFeed::Apply(Rec.Board, Plain);
		AirShipFilm Never;
		AirTorpedoTracks None;
		for (size_t K = 0; K < Rec.Views.size(); ++K)
		{
			const AirFeed::Frame& F = Rec.Views[K];
			Plain.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Plain.Advance(F.Head.T - 1.0);
			AirShipFilm::Told Now;
			Now.Real = Dt;
			Now.QuietFor = 100.0;
			Never.Watch(Plain, Now);
			None.Watch(Plain);
			Out.bNeither = Out.bNeither || Never.On() || !None.All.empty();
			Plain.Effects.clear();
		}
		return Out;
	}

	const char* NameOf(Take What)
	{
		return What == Take::Torpedoes ? "the torpedo run" : What == Take::Dive ? "a dive" : What == Take::Ship ? "the ship alone" : "nothing";
	}

	void Battle(const std::string& Path, int& Fleets)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "read " + Path, Error);
			return;
		}
		int Told = 0;
		for (const AirFeed::Frame& F : Rec.Views) for (const AirShow::Event& E : F.Events) Told += E.What == "air:ship-hit" ? 1 : 0;
		const Played It = Play(Rec, 1.0);
		std::printf("%s: %d hits on ships\n", Rec.Key.c_str(), Told);
		Check(!It.bNeither, "nothing filmed and no track where the ships are not struck as the bombs land", "");
		if (Told == 0)
		{
			Check(It.Takes.empty() && It.Tracks.empty(), "no ship is struck here: nothing filmed, and no track", "");
			return;
		}
		++Fleets;
		int Runs = 0, Dives = 0, Alone = 0, Struck = 0;
		for (size_t K = 0; K < It.Takes.size(); ++K)
		{
			const Seen& S = It.Takes[K];
			// (over to the next ship at once, or on her to the end)
			const bool bGoesOver = K + 1 < It.Takes.size() && It.Takes[K + 1].Rest <= 0.0;
			Runs += S.First == Take::Torpedoes ? 1 : 0;
			Dives += S.First == Take::Dive ? 1 : 0;
			Alone += S.First == Take::Ship ? 1 : 0;
			Struck += S.StruckAt >= 0.0 ? 1 : 0;
			std::printf("  %s on ship %d: from %.0f real s, %.1f s long, struck %.1f s in\n", NameOf(S.First), S.Ship, S.From, S.Real, S.StruckAt);
			std::printf("    the aircraft %.0f to %.0f thousandths of the picture's width, the ship off her %.0f to %.0f; the next aircraft %.0f m off, a hull %.0f m, the sea %.0f m; %.1f degrees a second and %.2f m a frame at the most\n",
				1000.0 * S.Small, 1000.0 * S.Big, S.ShipBig > 0.0 ? 1000.0 * S.ShipSmall : 0.0, 1000.0 * S.ShipBig, S.Nearest, S.Hull, S.Low, S.Turn, S.Jump);
			if (S.First == Take::Ship)
			{
				Check(S.StruckAt > 0.0 && S.StruckAt < 8.0 && S.Real - S.StruckAt > AirShipFilm::HeldS - 0.2 && S.Real < 20.0, "cut to a moment before she is struck, and held after", Said("struck %.1f s in, %.1f s long", S.StruckAt, S.Real));
				Check(S.ShipOut == 0 && S.Clouded == 0 && S.ShipSmall > 0.25 && S.ShipBig < 0.75, "the ship in the picture on every frame, whole and large, no cloud between", Said("%.0f out, %.0f clouded; %.2f to %.2f of its width", S.ShipOut, S.Clouded, S.ShipSmall, S.ShipBig));
				Check(S.Nearest > 12.0 && S.Hull > 12.0 && S.Low > 11.0, "nothing in the eye's way", "");
				Check(S.LooseCuts == 0 && S.Cuts == 1 && S.Turn < 14.0 && S.Jump < 1.6, "one cut, then steady", Said("%.0f, %.1f degrees a second, %.2f m a frame", S.Cuts, S.Turn, S.Jump));
				Check(S.Pace < 0.26, "at the player's own pace, half a second of the air battle in each of his", Said("%.2f battle seconds a second", S.Pace));
				continue;
			}
			Check(S.Real > 10.0 && S.Real < 45.0 && S.Rest >= AirShipFilm::RestS - 0.1, "long enough to follow, not long enough to tire, and a rest before it", Said("%.1f s", S.Real));
			Check(S.Behind > 90 && S.Behind * 3 > S.Frames && S.HersOut == 0 && S.Small > 0.07 && S.Big < 0.35, "the aircraft in the picture, near and never filling it", Said("%.0f frames of %.0f, %.0f out of it", S.Behind, S.Frames, S.HersOut));
			Check(S.ShipOut == 0 && S.Clouded == 0, "the ship in the picture on every frame, no cloud between", Said("%.0f out, %.0f clouded of %.0f", S.ShipOut, S.Clouded, S.Frames));
			if (S.First == Take::Dive) Check(S.ShipSmall > 0.25 && S.ShipBig < 0.75, "the ship as the bomb comes down: whole, and large", Said("%.2f to %.2f of its width", S.ShipSmall, S.ShipBig));
			Check(S.Nearest > 12.0 && S.Hull > 12.0 && S.Low > 11.0, "nothing in the eye's way", "");
			Check(S.LooseCuts == 0 && S.Cuts == (S.First == Take::Dive ? 2 : 1), "a cut to begin, one more to the ship below a dive, no other", Said("%.0f", S.Cuts));
			Check(S.Turn < 14.0 && S.Jump < 1.6, "the eye steady, and no fast turn", Said("%.1f degrees a second, %.2f m a frame", S.Turn, S.Jump));
			Check(S.Pace < 0.26, "at the player's own pace, half a second of the air battle in each of his", Said("%.2f battle seconds a second", S.Pace));
			if (S.StruckAt >= 0.0) Check(S.AfterStruck > (bGoesOver ? AirShipFilm::HeldS : AirShipFilm::StruckS) - 0.2 && S.AfterStruck < AirShipFilm::EndedS + 0.2, "held on her after she is struck", Said("%.1f s", S.AfterStruck));
		}
		// (in over a harbour's breakwater the torpedo run is the longer one, and the dives may come down in the middle of it)
		if (It.bLevelOnly) Check(Runs + Dives == 0 && Alone >= 1, "none to ride along with, a ship seen struck by the big bombers", Said("%.0f", Alone));
		else Check(Runs == (It.bBombsThen ? 0 : AirShipFilm::RunsMost) && Dives >= (It.bHarbour ? 0 : 1) && Dives <= AirShipFilm::DivesMost && Struck >= static_cast<int>(It.Takes.size()) - 1, It.bBombsThen ? "a dive or two, the torpedo planes in while the bomb run's eye is on; a ship struck in all or all but one" : "one torpedo run and a dive or two, a ship struck in all or all but one",
			Said("%.0f, %.0f; %.0f struck", Runs, Dives, Struck));
		Check(Alone <= AirShipFilm::StrikesMost, "and a ship alone, as she is struck", Said("%.0f", Alone));
		Check(It.EndsSeen >= It.Moments - 1, "a ship that ends is seen to: every time but one at the most", Said("%.0f ships in %.0f moments, %.0f of those seen", It.Ended, It.Moments, It.EndsSeen));
		Check(It.Together == 0, "never with the bomb run's own eye, but as that lends the picture while its bombs fall", "");
		Check(!It.bBusy, "none while his hand was on the camera a moment ago", "");
		Check(It.bTouchedOver && !It.bTouchedAgain && It.TouchedReal > 0.9 && It.TouchedReal < 1.2, "his hand on the camera ends it at once, and for the battle", Said("%.2f real s", It.TouchedReal));
		int Strikes = 0;
		for (const AirTorpedoTracks::Track& K : It.Tracks) Strikes += K.bStrikes ? 1 : 0;
		if (It.bLevelOnly) Check(It.Tracks.empty(), "no torpedo's track where none is let go", Said("%.0f", static_cast<double>(It.Tracks.size())));
		else
		{
			Check(It.Torpedoed > 0 && It.Untracked == 0 && Strikes == It.Torpedoed, "a track to her side in the moment each torpedo strikes", Said("%.0f tracks for %.0f hits, %.0f without", Strikes, It.Torpedoed, It.Untracked));
			Check(static_cast<int>(It.Tracks.size()) > Strikes && static_cast<int>(It.Tracks.size()) <= 3 * Strikes, "and others that miss", Said("%.0f", static_cast<double>(It.Tracks.size()) - Strikes));
			Check(It.OffSide < 3.0 && It.MissHull > 3.0 && It.Aground < 0.6, "each to a hull's side or clear of every hull, over open sea", Said("%.1f m off her side at the most, %.0f m clear, %.1f m of land", It.OffSide, It.MissHull, It.Aground));
			Check(It.Fastest > 20.0 && It.Fastest < 36.0 && It.Along > 0.4, "as fast as a torpedo, and never along her", Said("%.0f m/s, %.2f of its way across her at the least", It.Fastest, It.Along));
		}
		// (and at his faster paces)
		for (const double Speed : { 2.0, 4.0 })
		{
			const Played Quick = Play(Rec, Speed);
			double Turn = 0.0, Off = 0.0;
			for (const Seen& S : Quick.Takes)
			{
				Turn = std::max(Turn, S.Turn / Speed);
				Off += S.ShipOut + S.HersOut;
			}
			Check(!Quick.Takes.empty() && static_cast<int>(Quick.Takes.size()) <= 3 + AirShipFilm::StrikesMost && Off <= 0.0 && Turn < 14.0 && Quick.Untracked == 0, "the same at x" + std::to_string(static_cast<int>(Speed)), Said("%.0f takes, %.1f degrees a second for each times his pace", static_cast<double>(Quick.Takes.size()), Turn));
		}
	}

	// ---- The track, as the kit lays it ----

	/** The effects recipe, flattened. */
	class Recipe : public TheaterFx::Recipe
	{
	public:
		std::map<std::string, double> Numbers;
		std::map<std::string, std::string> Words;
		void Walk(const LandJson::Json& J, const std::string& Path)
		{
			using Type = LandJson::Json::Type;
			if (J.Kind == Type::Object)
			{
				for (size_t I = 0; I < J.Keys.size(); ++I) Walk(J.Values[I], Path.empty() ? J.Keys[I] : Path + "." + J.Keys[I]);
			}
			else if (J.Kind == Type::Array)
			{
				for (size_t I = 0; I < J.Items.size(); ++I) Walk(J.Items[I], Path + "." + std::to_string(I));
			}
			else if (J.Kind == Type::Number || J.Kind == Type::Bool) Numbers[Path] = J.Num();
			else if (J.Kind == Type::String) Words[Path] = J.Text;
		}
		bool Find(const char* Path, double& Out) const override
		{
			const auto At = Numbers.find(Path);
			if (At == Numbers.end()) return false;
			Out = At->second;
			return true;
		}
		bool FindWord(const char* Path, std::string& Out) const override
		{
			const auto At = Words.find(Path);
			if (At == Words.end()) return false;
			Out = At->second;
			return true;
		}
	};

	void Trail(const Recipe& Fx)
	{
		std::printf("the track, as the effects kit lays it\n");
		TheaterFx::Battle Kit;
		Kit.Setup(&Fx, +[](void*, double, double) { return 0.0; }, nullptr, 7u);
		Kit.SetWind(TheaterFx::Vec(9.0, 0.0, 0.0));
		TheaterFx::Battle::View Look;
		Look.Eye = TheaterFx::Vec(-250.0, 0.0, 25.0);
		Look.Forward = TheaterFx::Vec(1.0, 0.0, -0.08).Unit();
		Look.Right = Look.Forward.Cross(TheaterFx::Vec(0.0, 0.0, 1.0)).Unit();
		Look.Up = Look.Right.Cross(Look.Forward).Unit();
		Look.HalfAcross = std::tan(21.0 * Pi / 180.0);
		Look.HalfUp = Look.HalfAcross * 9.0 / 16.0;
		Look.PixelsPerRadian = 1600.0 / (2.0 * Look.HalfAcross);
		// (32 metres a second along Y for twelve seconds, then no more of it)
		const double Mps = AirTorpedoTracks::RunMps, Runs = AirTorpedoTracks::SeenS;
		Kit.TrailStart(0.0, 144000, TheaterFx::Vec(0.0, 0.0, 0.4), TheaterFx::Vec(0.0, Mps, 0.0), "torpedo_track");
		int Most = 0, After = 0;
		double Off = 0.0, High = 0.0, Reach = 0.0, Ran = 0.0;
		for (int I = 1; I <= 1200; ++I)
		{
			const double Now = I / 30.0;
			if (Now <= Runs) Kit.TrailMove(Now, 144000, TheaterFx::Vec(0.0, Mps * Now, 0.4), TheaterFx::Vec(0.0, Mps, 0.0));
			else if (Now <= Runs + 1.0 / 30.0) Kit.TrailStop(144000);
			const int Pieces = Kit.Draw(Now, Look);
			Most = std::max(Most, Pieces);
			After = Now > Runs + 20.0 ? std::max(After, Pieces) : After;
			for (const TheaterFx::Vec& P : Kit.Points())
			{
				Off = std::max(Off, std::fabs(P.X));
				High = std::max(High, P.Z);
				Reach = Now <= Runs ? std::max(Reach, P.Y - Mps * Now) : Reach;
				Ran = std::max(Ran, P.Y);
			}
		}
		Check(Most >= 10 && Most < 400, "drawn, and cheaply", Said("%.0f pieces at the most", Most));
		Check(Off < 8.0 && High < 6.0, "it lies on the sea where it was laid, in a wind of 9 metres a second", Said("%.1f m to a side, %.1f m up at the most", Off, High));
		Check(Reach < 12.0 && Ran > 0.9 * Mps * Runs, "drawn out behind the torpedo, to where it strikes", Said("%.1f m before it at the most; %.0f m of %.0f", Reach, Ran, Mps * Runs));
		Check(After == 0, "and fades from the sea", Said("%.0f pieces 20 s after", After));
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
		std::string Rules, Ship, Scene, Film;
		if (!ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Battle/AirBattle.cpp", Scene) || !ReadText(Root + "/Battle/AirBattleShipFilm.cpp", Film))
		{
			Check(false, "read the scene's source", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyShipFilm\"), TEXT(\"The attacks on ships, filmed\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoShipFilm\"), false, TEXT(\"TheaterAirShipFilm\") }") == 1
			&& Count(Ship, "TEXT(\"flyShipFilm\"), EKind::LandRule") == 1 && Count(Film, "return FLandLive::RuleNow(TEXT(\"flyShipFilm\"));") == 1, "the row flyShipFilm on the card and in the ship list, read by the air battle", "");
		Check(Count(Film, "S.bShipFilm = ShipFilmOn() && S.Show.ShipStruck();") == 1, "only with \"Ships are struck as the bombs land\"", "");
		const std::string Tick = Body(Scene, "void AAirBattle::Tick("), Aim = Body(Scene, "bool AAirBattle::BombEyeAim(");
		for (const char* Open : { "bool AAirBattle::BeginReplay(", "bool AAirBattle::BeginLiveCall(" })
		{
			const std::string It = Body(Scene, Open);
			Check(Count(It, "\tShipFilmRead();") == 1 && It.find("\tShipFilmRead();") > It.find("ShipStruckRead(S.Show);"), "read once as a battle opens, after the row it needs", Open);
		}
		const size_t Bombs = Tick.find("S.BombEye.Watch("), City = Tick.find("CityLook(Real, Clocked > 0.0);"), Look = Tick.find("ShipLook(Real, Clocked > 0.0);"), Effects = Tick.find("\tPlayEffects();");
		Check(Bombs < City && City < Look && Look < Effects && Effects != std::string::npos && Count(Tick, "S.Clock.bStrike = (S.Show.StrikeOn() && !S.BombEye.Enough()) || S.LookBack.On() || S.ShipFilm.On() || S.BombEye.Stays();") == 1,
			"watched after the bomb run's eye and the look back, before the effects are cleared, the clock at the player's pace while it is on", "");
		Check(Count(Aim, "S.ShipFilm.GiveUp();") == 1 && Count(Aim, "Shot.OverGround * U") == 1 && Count(Scene, "if ((S.bBombEye || S.bCityBurns || S.bShipFilm) && BombEyeAim(Real))") == 1, "laid as the bomb run's eye is, and given up at a hand on the camera", "");
		Check(Count(Film, "144000 + Track.Number") == 1 && Count(Film, "TEXT(\"torpedo_track\")") == 1 && Count(Scene, "ShipStruckSide(E.Key, Strike)") == 1, "the tracks laid in the ground's own kit, and the ship struck on the side hers came from", "");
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
	std::string Text, Why;
	LandJson::Json Whole;
	if (Argc < 3 || !ReadText(Argv[1], Text) || !LandJson::Parse(Text, Whole, Why))
	{
		std::fprintf(stderr, "usage: air_ship_film_test <battle-fx.json> <recording.json> ...\n       air_ship_film_test --source <Source/TheaterCommand>\n");
		return 2;
	}
	Recipe Fx;
	Fx.Walk(Whole, "");
	Trail(Fx);
	int Fleets = 0;
	for (int I = 2; I < Argc; ++I) Battle(Argv[I], Fleets);
	std::printf("%d battles over ships\n", Fleets);
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
