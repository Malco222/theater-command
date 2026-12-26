// The live sea battle's cloud test (Tools/sea_live/run.sh): Battle/SeaLive and Battle/SeaLiveEye, the game's own code,
// against the game's own rules.
//
//   live_test small                                              made-up answers: refusals, failures, odd JSON
//   live_test play <serve.mjs> <rules.js> <place> <size> <att|def> <seed> <his> <theirs> <manner>
//       a whole battle by an admiral who points and clicks. Manner: fight (to the end), look (to the end, his hands at the
//       camera all the time), deck (as look, with living crews on the decks: he goes in among them all the time), throw (as look,
//       but all he does is to spin the wheel at a ship of his from far off, and out again), staff (handed over at 90 s), broken
//       (the rules stop answering at 60 s), hiccup (one call in fifty fails),
//       night (to the end, in the dark: what nobody of his has made out is not in the picture)
//   live_test drive <serve.mjs> <rules.js> <spec.json> <drive.txt> [crews]      (crews: living crews on the decks)
//       the Mac's own check (Tools/sea_live/mac), played here first: every step of it has to be taken

#include "stage.h"

#include "Battle/SeaLiveDrive.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <random>

using FreeEye::Vec;

namespace
{
	int Checks = 0, Failed = 0;

	void Is(bool bOk, const std::string& What)
	{
		++Checks;
		if (bOk) return;
		++Failed;
		std::printf("  FAILED %s\n", What.c_str());
	}

	std::string Said(const char* Form, double A, double B = 0.0, double C = 0.0)
	{
		char S[240];
		std::snprintf(S, sizeof(S), Form, A, B, C);
		return S;
	}

	void Small()
	{
		const std::string S = " { \"a\" : [1, {\"b\":\"}\\\"]\"}] , \"b\":-1.5e3,\"c\" : \"x,\\\\\" , \"look\":{\"q\":{}} , \"n\":null }";
		Is(SeaLive::FieldText(S, "a") == "[1, {\"b\":\"}\\\"]\"}]", "a list's text, brackets and quotes in its strings: " + SeaLive::FieldText(S, "a"));
		Is(SeaLive::FieldText(S, "b") == "-1.5e3", "a number's text");
		Is(SeaLive::FieldText(S, "c") == "\"x,\\\\\"", "a word's text");
		Is(SeaLive::FieldText(S, "look") == "{\"q\":{}}" && SeaLive::FieldText(S, "q").empty(), "its own fields only");
		Is(SeaLive::FieldText(S, "n").rfind("null", 0) == 0, "a last field's text");
		Is(SeaLive::FieldText("[1]", "a").empty() && SeaLive::FieldText("", "a").empty() && SeaLive::FieldText("{\"a", "a").empty() && SeaLive::FieldText("{\"a\":", "a").empty(), "no object, no text");

		const std::vector<std::pair<std::string, bool>> Openings = { { "null", true }, { "", true }, { "{", true }, { "{\"view\":{}}", true }, { "{\"look\":{},\"view\":{\"units\":3}}", true }, { "no", false } };
		for (const auto& [Answer, bAnswers] : Openings)
		{
			SeaLive::Action A;
			std::string Why;
			const bool bOpen = A.Begin([&](const std::string&, const std::string&, std::string& Reply, std::string& Error) { (bAnswers ? Reply : Error) = Answer; return bAnswers; }, "customSeaStart", "[{}]", Why);
			Is(!bOpen && !Why.empty(), "no battle from '" + Answer + "', and it says why");
		}

		// The text a battle plays itself by.
		SeaLive::Drive Drive;
		std::string Why;
		Is(SeaLive::ReadDrive("# his check\n\n2.5 press begin # now\r\n@600 order sea 0.5 0.25\nover+3 quit\n", Drive, Why) && Drive.Steps.size() == 3 && Drive.Steps[1].Number(2) == 0.25, "a drive reads: " + Why);
		Is(!Drive.Due(2.4, 900.0, -1.0) && Drive.Due(2.5, 0.0, -1.0) && !Drive.Due(99.0, 599.0, -1.0) && Drive.Due(99.0, 600.0, -1.0) && !Drive.Due(99.0, 900.0, -1.0) && !Drive.Due(99.0, 900.0, 2.9)
			&& Drive.Due(99.0, 900.0, 3.0) && !Drive.On(), "each step in its turn, by its own clock");
		Is(SeaLive::ReadDrive("3 key N\n+1.5 quit", Drive, Why) && Drive.Due(3.2, 0.0, -1.0) && !Drive.Due(4.6, 0.0, -1.0) && Drive.Due(4.7, 0.0, -1.0), "and by the step before it");
		Is(SeaLive::ReadDrive("shot:into-a-sea+2 picture a\nshot:into-a-sea+3 picture b\nshot:into-a-sea+2 picture c\nshot:drenched picture d\nover quit", Drive, Why) && Drive.Steps.size() == 5
			&& Drive.Steps[0].Shot == "into a sea" && Drive.Steps[3].Shot == "drenched" && Drive.Steps[3].At == 0.0, "a drive that waits for the camera reads: " + Why);
		Is(!Drive.Due(50.0, 90.0, -1.0) && !Drive.Due(50.0, 90.0, -1.0, "struck", 2.1) && !Drive.Due(50.0, 90.0, -1.0, "into a sea", 1.9) && Drive.Due(50.2, 90.0, -1.0, "into a sea", 2.1)
			&& !Drive.Due(51.0, 90.0, -1.0, "into a sea", 2.9) && Drive.Due(51.2, 90.0, -1.0, "into a sea", 3.1) && !Drive.Due(51.3, 90.0, -1.0, "into a sea", 3.2)
			&& !Drive.Due(80.0, 90.0, -1.0, "into a sea", 5.0) && Drive.Due(99.0, 90.0, -1.0, "into a sea", 2.0), "a step in the shot it names, two in one, and the next of that name for the third");
		Is(!Drive.Due(120.0, 200.0, -1.0) && Drive.Due(130.0, 200.0, 0.1)->Verb == "quit" && !Drive.On(), "a shot that never comes holds nothing up once the battle is over");
		for (const char* Wrong : { "press begin", "4", "4 dance", "4 pick mine", "over3 quit", "@ quit", "+ quit", "4x quit", "shot: quit", "shot:dancing+1 quit", "shot:struck+ quit" })
			Is(!SeaLive::ReadDrive(Wrong, Drive, Why) && !Drive.On() && Why.rfind("line 1: ", 0) == 0, std::string("it says what is wrong with '") + Wrong + "'");
	}

	std::string TextOf(const char* Path)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) throw std::runtime_error(std::string("no file ") + Path);
		return std::string(std::istreambuf_iterator<char>(In), {});
	}

	int DriveIt(char** Argv, bool bCrews)
	{
		LiveBench::Pipe Rules(Argv[2], Argv[3]);
		LiveBench::Stage S([&](const std::string& Function, const std::string& Arguments, std::string& Reply, std::string& Why) { return Rules.Ask(Function, Arguments, Reply, Why); });
		S.bCrews = bCrews;
		SeaLive::Drive Drive;
		std::string Why;
		Is(SeaLive::ReadDrive(TextOf(Argv[5]), Drive, Why), "the drive reads: " + Why);
		std::string Spec = TextOf(Argv[4]);
		std::replace(Spec.begin(), Spec.end(), '\n', ' '); // (the pipe asks in lines)
		if (!S.Open("customSeaStart", "[" + Spec + "]")) throw std::runtime_error("it did not open: " + S.Why);
		SeaLive::Bench Hand;
		std::vector<int> Sides;
		Hand.Desk = &S.Live.Desk();
		Hand.Hands = &S.Hands;
		Hand.Stands = &S.Stands;
		Hand.Sides = &Sides;
		Hand.MySide = S.Side;
		Hand.Wide = S.Wide;
		Hand.High = S.High;
		double Real = 0.0, OverFor = -1.0;
		int Pictures = 0;
		bool bQuit = false;
		while (!bQuit && !S.Live.Closed() && Real < 1500.0)
		{
			const double Dt = 1.0 / 30.0;
			S.Frame(Dt);
			Real += Dt;
			OverFor = S.Live.Over() ? std::max(OverFor, 0.0) + Dt : -1.0;
			if (S.Live.Desk().AsksChase(3.0)) S.Live.Desk().Press("no"); // (as the game does for a drive)
			SeaLive::SidesOf(*S.Show, S.Stands, Sides);
			Hand.Glass = SeaLive::GlassOf(S.Seen.Eye, S.Seen.Look, S.Seen.Lens, S.Wide / S.High);
			const SeaLive::DriveStep* Step = Drive.Due(Real, S.T, OverFor);
			if (!Step) continue;
			std::string Words;
			for (const std::string& Word : Step->Words) Words += " " + Word;
			const int Sent = S.Live.OrdersSent;
			const bool bTook = SeaLive::Do(*Step, Hand);
			if (std::getenv("SEA_LIVE_WORDS")) std::printf("    %6.1f s, battle %6.1f: %s%s%s, eye %.0f %.0f %.0f, orders %d\n", Real, S.T, Step->Verb.c_str(), Words.c_str(), bTook ? "" : " (NOT TAKEN)", S.Seen.Eye.X, S.Seen.Eye.Y, S.Seen.Eye.Z, Sent);
			Is(bTook, Said("battle %.0f s: ", S.T) + Step->Verb + Words + " was not taken");
			Pictures += Step->Verb == "picture" ? 1 : 0;
			bQuit = Step->Verb == "quit";
		}
		Is(S.Live.Closed() || bQuit, "it plays to its end");
		// (a battle only watched, as a film, gives none)
		const bool bOrders = std::any_of(Drive.Steps.begin(), Drive.Steps.end(), [](const SeaLive::DriveStep& Step) { return Step.Verb == "order" || Step.Verb == "pick" || Step.Verb == "key"; });
		Is((S.Live.OrdersSent > 0 || !bOrders) && S.Live.OrdersRefused == 0, Said("the rules take its orders: %.0f sent, %.0f refused", S.Live.OrdersSent, S.Live.OrdersRefused));
		std::printf("  %s: %.0f battle s in %.0f s, %d pictures, %d orders\n", Argv[5], S.T, Real, Pictures, S.Live.OrdersSent);
		return Failed ? 1 : 0;
	}

	struct Admiral
	{
		LiveBench::Stage& S;
		std::mt19937 Dice;
		double Real = 0.0, NextAct = 0.0, NextLook = 0.0;
		bool bOrdered = false;
		int Chases = 0;

		std::vector<const SeaShow::ShipOut*> Of(bool bMine) const
		{
			std::vector<const SeaShow::ShipOut*> Out;
			for (const SeaShow::ShipOut& Ship : S.Show->Ships())
				if ((Ship.Side == S.Side) == bMine && Ship.bShown && Ship.Doing == SeaShow::Fate::Line) Out.push_back(&Ship);
			return Out;
		}

		void Key(const char* Name)
		{
			S.Live.Desk().Key(Name, true, false, false, false);
			S.Live.Desk().Key(Name, false, false, false, false);
		}

		/** Right click on a ship of theirs, where she stands in the picture. */
		bool Engage()
		{
			SeaAdmiral::Desk& D = S.Live.Desk();
			for (const SeaShow::ShipOut* Foe : Of(false))
			{
				double X = 0.0, Y = 0.0;
				if (!S.OnScreen(Foe->At.X, Foe->At.Y, 8.0, X, Y) || Y < 80.0 || Y > S.High - 170.0) continue;
				D.Move(X, Y);
				D.Down(1, X, Y, false, false);
				D.Up(1, X, Y);
				return true;
			}
			return false;
		}

		void Act()
		{
			SeaAdmiral::Desk& D = S.Live.Desk();
			if (D.Waiting()) { if (Real > 4.0) Key("Space"); return; }
			if (D.AsksChase(1.0)) { Key(Dice() % 3 ? "P" : "L"); ++Chases; return; }
			if (Real < NextAct) return;
			NextAct = Real + 6.0;
			if (D.Press("no")) return; // (his own right click on the sea in a pursuit asked him "Let them go?", and the battle waits for the answer)
			const std::vector<const SeaShow::ShipOut*> Mine = Of(true);
			if (Mine.empty()) return;
			bool bFirst = true;
			int Last = -1;
			for (const SeaShow::ShipOut* Ship : Mine)
			{
				if (Ship->Piece == Last) continue;
				Last = Ship->Piece;
				if (bFirst) D.Press("clear");
				bFirst = false;
				D.Press("pick:" + std::to_string(Ship->Piece));
			}
			if (!bOrdered) D.Press("speed:4");
			bOrdered = Engage() || bOrdered;
			if (!bOrdered) { D.Press("main"); }
		}
	};

	double Lens(const SeaLiveEye::Shot& P) { return P.Lens; }

	/** A night action as the scene shows it to him: every enemy ship still in the fight in the picture exactly while the rules
	 * say that his side has made her out, and nothing in the picture that gives another away. */
	struct Dark
	{
		bool bOn = false;
		std::map<int, bool> Unseen;       // by piece, as the view of the moment says
		int Frames = 0, Wrong = 0, Hid = 0, Seen = 0, Given = 0, Stars = 0, BadStars = 0, Tracks = 0;

		/** How the camera's way lies to the enemy's side of the board (1: straight at it). */
		static double Toward(const LiveBench::Stage& S)
		{
			double X[2] = {}, Y[2] = {};
			int N[2] = {};
			for (const SeaShow::ShipOut& Ship : S.Show->Ships())
			{
				const int K = Ship.Side == S.Side ? 0 : 1;
				X[K] += Ship.At.X; Y[K] += Ship.At.Y; ++N[K];
			}
			if (!N[0] || !N[1]) return -1.0;
			const double Dx = X[1] / N[1] - X[0] / N[0], Dy = Y[1] / N[1] - Y[0] / N[0], Off = std::max(std::hypot(Dx, Dy), 1.0);
			const Vec Way = S.Seen.Look - S.Seen.Eye;
			return (Way.X * Dx + Way.Y * Dy) / Off / std::max(std::hypot(Way.X, Way.Y), 1e-6);
		}

		void Hear(LiveBench::Stage& S)
		{
			if (!bOn) return;
			S.OnEffects = [this, &S](const std::vector<SeaShow::Fx>& All)
			{
				for (const SeaShow::Fx& E : All)
				{
					if (E.Kind == SeaShow::FxKind::Starshell)
					{
						++Stars;
						BadStars += E.Size > 1.0 && E.Until - S.T > E.Size + 20.0 && E.At.Z > 300.0 ? 0 : 1;
					}
					if (E.Side == S.Side || E.Side < 0) continue;
					if (E.Kind == SeaShow::FxKind::TrackStart) ++Tracks;
					const SeaShow::ShipOut* Doer = S.Show->Ship(E.Key);
					const bool bHers = E.Kind == SeaShow::FxKind::Salvo || E.Kind == SeaShow::FxKind::Gun;
					if (bHers && Doer && Doer->Doing == SeaShow::Fate::Line && !Doer->bShown) { ++Given; if (Given < 4) std::printf("    given away at %.1f: kind %d, ship %d (%s)\n", S.T, static_cast<int>(E.Kind), E.Key, Doer->Class.c_str()); }
				}
			};
		}

		void Look(const LiveBench::Stage& S)
		{
			if (!bOn) return;
			++Frames;
			Unseen.clear();
			size_t Last = S.Taken;
			while (Last > 1 && S.Rec.Views[Last - 1].Head.T > S.T + 1e-9) --Last;
			if (Last > 0) for (const SeaShow::Piece& P : S.Rec.Views[Last - 1].Pieces) Unseen[P.Id] = P.bUnseen;
			for (const SeaShow::ShipOut& Ship : S.Show->Ships())
			{
				if (Ship.Side == S.Side) { Wrong += Ship.bShown || Ship.Doing == SeaShow::Fate::Gone ? 0 : 1; continue; }
				if (Ship.Doing != SeaShow::Fate::Line) continue;
				const auto It = Unseen.find(Ship.Piece);
				const bool bHide = It != Unseen.end() && It->second;
				(bHide ? Hid : Seen) += 1;
				if (Ship.bShown == bHide) { ++Wrong; if (Wrong < 4) std::printf("    wrong at %.1f: ship %d (%s) %s\n", S.T, Ship.Key, Ship.Class.c_str(), bHide ? "shown" : "hidden"); }
				if (bHide && (Ship.Wake > 0.0 || Ship.Funnel > 0.0)) ++Given;
			}
		}

		void Told(const LiveBench::Stage& S) const
		{
			std::printf("    by night: %d ships hidden and %d shown over %d frames, %d star shells, %d enemy torpedo tracks\n", Hid, Seen, Frames, Stars, Tracks);
			Is(S.Rec.Board.bLight && S.Rec.Board.SunUp < -12.0, "the scene is told that it is night");
			Is(Hid > 0 && Seen > 0, "the enemy lies in the dark first, and is made out");
			Is(Wrong == 0, Said("a ship is in the picture when she is made out, and not before: %.0f times not", Wrong));
			Is(Given == 0, Said("no wake, smoke or gun flash gives a hidden ship away: %.0f did", Given));
			Is(Stars > 0 && BadStars == 0, Said("star shells burst some seconds after the gun and hang: %.0f of %.0f do not", BadStars, Stars));
		}
	};

	int Play(int Argc, char** Argv)
	{
		if (Argc < 11) return 2;
		// (throw: as look, but all he does is to go to a ship of his, spin the wheel at her, and out again)
		const bool bThrows = std::string(Argv[10]) == "throw";
		const std::string Manner = bThrows ? "look" : Argv[10];
		LiveBench::Pipe Rules(Argv[2], Argv[3]);
		std::string Spec, Error;
		if (!Rules.Ask("~spec", std::string("[") + Argv[4] + "," + Argv[5] + ",\"" + Argv[6] + "\"," + Argv[7] + ",\"" + Argv[8] + "\",\"" + Argv[9] + (Manner == "night" ? "\",true]" : "\"]"), Spec, Error)) throw std::runtime_error(Error);
		Dark Night;
		Night.bOn = Manner == "night";

		size_t Told = 0;
		bool bCount = false, bDead = false;
		int Calls = 0;
		LiveBench::Stage S([&](const std::string& Function, const std::string& Arguments, std::string& Reply, std::string& Why)
		{
			++Calls;
			if (bDead || (Manner == "hiccup" && Calls > 5 && Calls % 50 == 0)) { Why = "made to fail"; return false; }
			if (!Rules.Ask(Function, Arguments, Reply, Why)) return false;
			if (bCount && (Function == "battleTick" || Function == "battleView"))
			{
				SeaFeed::Json J;
				std::string Bad;
				if (AirFeed::Parse(Reply, J, Bad)) Told += J["events"].Count();
			}
			return true;
		});
		Night.Hear(S);
		if (!S.Open("customSeaStart", "[" + Spec + "]")) { std::printf("  FAILED to open: %s\n", S.Why.c_str()); return 1; }
		bCount = true;
		const size_t Before = S.Rec.Views.front().Events.size();
		// (throwing the camera about, over ships without living crews and over ships with them)
		S.bCrews = Manner == "deck";
		const bool bHands = Manner == "look" || Manner == "deck";
		SeaAdmiral::Desk& D = S.Live.Desk();
		Admiral His{ S, std::mt19937(static_cast<unsigned>(std::atoi(Argv[7]))) };
		std::mt19937& Dice = His.Dice;
		auto Roll = [&Dice](double A, double B) { return std::uniform_real_distribution<double>(A, B)(Dice); };

		// The opening's picture.
		S.Frame(0.0);
		{
			const Vec E = S.Seen.Eye;
			double X = 0.0, Y = 0.0, Near = 1e9;
			for (const SeaShow::ShipOut* Ship : His.Of(true))
				if (S.OnScreen(Ship->At.X, Ship->At.Y, 8.0, X, Y)) Near = std::min(Near, std::hypot(Ship->At.X - E.X, Ship->At.Y - E.Y));
			if (std::getenv("SEA_LIVE_WORDS"))
				for (const SeaShow::ShipOut* Ship : His.Of(true)) std::printf("    %d %s %.0f %.0f head %.0f long %.0f; eye %.0f %.0f %.0f look %.0f %.0f lens %.0f\n", Ship->Key, Ship->Class.c_str(), Ship->At.X, Ship->At.Y, Ship->Heading, Ship->Long, E.X, E.Y, E.Z, S.Seen.Look.X, S.Seen.Look.Y, S.Seen.Lens);
			Is(Near < 260.0, Said("it opens on a ship of his: the nearest in the picture %.0f m off", Near));
			Is(E.Z > 8.0 && E.Z < 45.0, Said("low beside her: %.1f m up", E.Z));
			Is(SeaLiveEye::NearestHull(S.Looking(0.0), E.X, E.Y) > 15.0, "in open water");
			int InPicture = 0;
			for (const SeaShow::ShipOut* Foe : His.Of(false)) InPicture += S.OnScreen(Foe->At.X, Foe->At.Y, 8.0, X, Y) ? 1 : 0;
			if (Night.bOn) Is(InPicture == 0 && Night.Toward(S) > 0.0, "looking past her the way the enemy lies, whom nobody has made out");
			else Is(InPicture > 0, "looking past her at the enemy");
		}

		const double Dt = 1.0 / 30.0;
		double DeckKick = 0.0, DeckKickAt = 0.0, DeckPace = 0.0;
		double ThrowAt[2] = { -1.0, -1.0 };
		double LeastUp = 1e9, WorstKick = 0.0, KickAt = 0.0, LastT = S.T, Longest = 0.0, OverFor = 0.0, LowFor = 0.0, LowLost = 0.0, LowShip = 0.0, LockLost = 0.0, RideFor = 0.0, RideLost = 0.0;
		int Inside = 0, Cuts = 0, Bad = 0, Backs = 0, Frames = 0, Steady = 0, Starved = 0, Filmed = 0, Empty = 0, Ends = 0, EndsEmpty = 0;
		Vec WasEye = S.Seen.Eye, WasSpeed;
		Vec WasWay = (S.Seen.Look - S.Seen.Eye).Unit(), WasTurn;
		double WasPace = -1.0, KeepUntil = 0.0;
		int Watched = -1, FilmLeft = 0;
		bool bStaff = false, bCardSeen = false, bRode = false, bCraneSeen = false;
		std::string LastLook = "opening", KickIn;
		// (alongside his ships: since when he has been on his way there; how long he was, how often, how near, and how near her steel)
		double DeckFrom = -1e9, DeckFor = 0.0, DeckOff = 1e9, DeckNear = 1e9, DeckLeft = 1e9;
		int DeckTimes = 0, WasDeck = -1;
		int LookKind = 0, Leaps = 0;
		double SkipFrom = 0.0, StoppedAt = -1.0, Arrived = -1.0, FirstShot = -1.0;
		size_t Heard = 0;
		std::string FirstWhat = "none";
		while (!S.Live.Closed() && Frames < 60000)
		{
			++Frames;
			const double Step = Manner == "look" && Frames % 997 == 0 ? 0.6 : Dt;
			His.Real += Step;
			// (N: from three seconds in until the first shot; every raid on the way is passed over with another N)
			bool bLeaps = false;
			if (Manner == "skip" && His.Real > 3.0 && SkipFrom >= 0.0 && Arrived < 0.0)
			{
				bLeaps = true;
				if (SkipFrom == 0.0) SkipFrom = His.Real;
				if (S.Live.Pace() <= 4.0)
				{
					His.Key("N");
					// (it no longer leaves: the guns are at it)
					if (S.Live.Pace() <= 4.0) Arrived = StoppedAt;
					else ++Leaps;
				}
			}
			if (!S.Live.Over() && !bLeaps) His.Act();
			if (Manner == "staff" && !bStaff && S.T > 90.0) { D.Press("staff"); bStaff = true; }
			else if (bStaff) D.Press("yes");
			if (Manner == "broken" && S.T > 60.0) bDead = true;

			// His hands at the camera.
			if (bHands && !D.Waiting() && !S.Live.Over())
			{
				if (His.Real > His.NextLook)
				{
					S.Hands = SeaFreeEye::Hands();
					Watched = -1;
					const auto Mine = His.Of(true);
					const bool bFromFilm = D.Looking() == SeaAdmiral::View::Film;
					if (bFromFilm) { D.Press("back"); FilmLeft = 2; }
					LookKind = bFromFilm ? -1 : bThrows ? 3 : std::uniform_int_distribution<int>(0, S.bCrews ? 19 : 9)(Dice);
					His.NextLook = His.Real + Roll(4.0, 14.0);
					KeepUntil = His.Real + 1.5;
					ThrowAt[0] = bThrows ? His.Real + 2.5 : -1.0;
					ThrowAt[1] = bThrows ? His.Real + 5.5 : -1.0;
					if (!Mine.empty())
					{
						const SeaShow::ShipOut* One = Mine[std::uniform_int_distribution<size_t>(0, Mine.size() - 1)(Dice)];
						const std::string Name = std::to_string(One->Piece);
						if (LookKind <= 2) { D.Press("clear"); D.Press("pick:" + Name); }
						if (LookKind == 0) { D.Press("low"); LastLook = "low"; Watched = One->Piece; }
						if (LookKind == 1) { D.Press("lock"); LastLook = "lock"; }
						if (LookKind == 2) { D.Press("ride"); LastLook = "ride"; }
						if (LookKind == 3) { D.Press("look:" + Name); LastLook = "look"; }
						if (LookKind == 4) { SeaFreeEye::KeyEvent(S.Hands, SeaFreeEye::KeyName::W, true, false, false); LastLook = "ahead"; }
						if (LookKind == 5) { SeaFreeEye::KeyEvent(S.Hands, SeaFreeEye::KeyName::Q, true, false, false); LastLook = "turn"; }
						if (LookKind == 6) { S.Hands.Wheel = Roll(-14.0, 14.0); LastLook = "wheel"; }
						if (LookKind == 7) { SeaFreeEye::KeyEvent(S.Hands, SeaFreeEye::KeyName::W, true, true, false); LastLook = "tilt"; }
						if (LookKind == 8) { SeaFreeEye::KeyEvent(S.Hands, SeaFreeEye::KeyName::D, true, false, false); LastLook = "right"; }
						if (LookKind == 9) { D.Press("film"); LastLook = "film"; His.NextLook += 15.0; }
						// (to one of his ships, or one he follows, and in to her crew by the wheel; there he does everything at once)
						if (LookKind > 9) { D.Press(LookKind == 10 ? "ride" : LookKind == 11 ? "low" : "look:" + Name); LastLook = "deck"; His.NextLook += 12.0; DeckFrom = His.Real; }
					}
				}
			}
			if (bHands && LookKind > 9 && !D.Waiting() && !S.Live.Over())
			{
				const double For = His.Real - DeckFrom;
				const auto Key = [&Dice]() { return std::uniform_int_distribution<int>(0, 5)(Dice) == 0; };
				if (For > 1.5 && For < 7.0 && S.Camera.Alongside() < 0) S.Hands.Wheel += 0.35;
				if (S.Camera.Alongside() >= 0 && For > 7.0 && Frames % 17 == 0)
				{
					S.Hands = SeaFreeEye::Hands();
					for (const auto Name : { SeaFreeEye::KeyName::W, SeaFreeEye::KeyName::A, SeaFreeEye::KeyName::S, SeaFreeEye::KeyName::D, SeaFreeEye::KeyName::Q, SeaFreeEye::KeyName::E })
						if (Key()) SeaFreeEye::KeyEvent(S.Hands, Name, true, Key(), false);
					S.Hands.Wheel = Roll(-1.0, 2.2);
					S.Hands.SlideRight = Key() ? Roll(-0.4, 0.4) : 0.0;
				}
				if (For > 7.0 && S.Camera.Alongside() < 0) S.Hands = SeaFreeEye::Hands();
			}
			for (int Out = 0; Out < 2; ++Out)
			{
				if (ThrowAt[Out] < 0.0 || His.Real < ThrowAt[Out] || S.Live.Over()) continue;
				S.Hands.Wheel = Out ? -11.0 : 14.0;
				LastLook = Out ? "wheel out" : "wheel in";
				ThrowAt[Out] = -1.0;
			}
			// (a key still down as the battle ends is let go soon after: flown on over empty water, the card stands there by his own hand)
			if (bHands && S.Live.Over() && OverFor > 1.5) S.Hands = SeaFreeEye::Hands();

			const auto Began = std::chrono::steady_clock::now();
			S.Frame(Step);
			Night.Look(S);
			if (bLeaps && !S.Rec.Views.empty())
				for (; Heard < S.Rec.Views.size(); ++Heard)
					for (const SeaShow::Event& E : S.Rec.Views[Heard].Events)
						if (FirstShot < 0.0 && (E.What == "sea:gun" || E.What == "sea:gunHit" || E.What == "sea:torpedo" || E.What == "sea:torpedoHit" || E.What == "sea:sunk")) { FirstShot = E.T; FirstWhat = E.What; }
			Longest = std::max(Longest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count());
			if (S.T < LastT - 1e-9) ++Backs;
			LastT = S.T;
			if (S.Rec.Views.back().Head.T < S.T - 1e-9 || S.Show->Latest() < S.T - 1e-9) ++Starved;

			// The picture.
			const Vec Eye = S.Seen.Eye, Way = (S.Seen.Look - Eye).Unit();
			if (!Eye.Finite() || !S.Seen.Look.Finite() || !(Lens(S.Seen) > 5.0) || Lens(S.Seen) > 120.0) ++Bad;
			LeastUp = std::min(LeastUp, Eye.Z);
			int Key = -1;
			const double Off = SeaLiveEye::NearestHull(S.Looking(Step), Eye.X, Eye.Y, &Key);
			const SeaShow::ShipOut* Near = S.Show->Ship(Key);
			// (alongside a ship, and swinging to and from there, he stands nearer to her than his own view may: held to her steel)
			const int Aside = S.Camera.Alongside();
			if (Aside >= 0)
			{
				DeckFor += Step;
				DeckTimes += WasDeck < 0 ? 1 : 0;
				DeckNear = std::min(DeckNear, S.Camera.Deck().Arm());
				DeckLeft = 0.0;
			}
			else DeckLeft += Step;
			WasDeck = Aside;
			const bool bBeside = DeckLeft < 2.0;
			if (bBeside && Near)
			{
				const double Steel = LiveBench::Crews::Off(*Near, Eye);
				DeckOff = std::min(DeckOff, Steel);
				if (Steel < 0.5) { ++Inside; if (Inside < 4) std::printf("    in the steel of %d (%s) at %.1f: eye %.0f %.0f %.1f, off %.1f, %s\n", Key, Near->Class.c_str(), S.T, Eye.X, Eye.Y, Eye.Z, Steel, LastLook.c_str()); }
			}
			if (!bBeside && Near && Off < 3.0 && Eye.Z < std::clamp(0.155 * Near->Long, 8.0, 42.0) && Near->Down < 0.3) { ++Inside; if (Inside < 4) std::printf("    inside %d (%s) at %.1f: eye %.0f %.0f %.1f, off %.1f, %s\n", Key, Near->Class.c_str(), S.T, Eye.X, Eye.Y, Eye.Z, Off, LastLook.c_str()); }
			const bool bCut = S.Seen.bCut;
			Cuts += bCut ? 1 : 0;
			if (bLeaps && Leaps > 0 && bCut && S.Live.Pace() <= 1.0)
			{
				double X = 0.0, Y = 0.0, NearHis = 1e9;
				int Foes = 0;
				for (const SeaShow::ShipOut* Ship : His.Of(true)) if (S.OnScreen(Ship->At.X, Ship->At.Y, 8.0, X, Y)) NearHis = std::min(NearHis, std::hypot(Ship->At.X - Eye.X, Ship->At.Y - Eye.Y));
				for (const SeaShow::ShipOut* Foe : His.Of(false)) Foes += S.OnScreen(Foe->At.X, Foe->At.Y, 8.0, X, Y) ? 1 : 0;
				Is(NearHis < 260.0 && Foes > 0, Said("N %.0f: it stops beside a ship of his (%.0f m), the enemy past her", Leaps, NearHis));
				std::printf("    N %d: %.1f s after the first, at battle %.0f s\n", Leaps, His.Real - SkipFrom, S.T);
				StoppedAt = S.T;
			}
			const Vec Speed = (Eye - WasEye) * (1.0 / Step), Turn = (Way - WasWay) * (1.0 / Step);
			const double Pace = S.Live.Pace();
			Steady = bCut || Pace != WasPace || Step != Dt ? 0 : Steady + 1;
			if (Steady > 3)
			{
				// (beside a ship's deck and on the way there and back the ship is as near as that view has her)
				const bool bClose = S.Camera.Alongside() >= 0 || S.Camera.Swinging();
				const double Arm = bClose ? std::max((S.Seen.Look - Eye).Length(), 10.0) : std::max(S.Camera.Core().Arm(), 60.0);
				const double Kick = ((Speed - WasSpeed).Length() / (Arm * Dt) + (Turn - WasTurn).Length() / Dt) * 180.0 / 3.14159265358979;
				if (Kick > 1200.0 && std::getenv("SEA_LIVE_WORDS"))
					std::printf("    %skick %.0f at %.2f (%.2f): move %.0f turn %.0f, arm %.0f tilt %.1f lift %.1f, eye %.0f %.0f %.1f, off %.0f, %s %.1f s in\n", bClose ? "beside " : "", Kick, S.T, His.Real, (Speed - WasSpeed).Length() / (Arm * Dt) * 57.3, (Turn - WasTurn).Length() / Dt * 57.3,
						S.Camera.Core().Arm(), S.Camera.Core().Tilt() * 57.3, S.Camera.Core().Lift(), Eye.X, Eye.Y, Eye.Z, Off, LastLook.c_str(), His.Real - KeepUntil + 1.5);
				if (bClose)
				{
					DeckPace = std::max(DeckPace, Pace);
					if (Kick > DeckKick) { DeckKick = Kick; DeckKickAt = S.T; }
				}
				else if (Kick > WorstKick) { WorstKick = Kick; KickAt = S.T; KickIn = LastLook; }
			}
			if (const char* Around = std::getenv("SEA_LIVE_AROUND"); Around && std::fabs(His.Real - std::atof(Around)) < 0.25)
				std::printf("    %.2f %s: eye %.1f %.1f %.1f, %.0f m/s, turning %.1f, arm %.0f want %.0f, lock %d, pace %.0f%s\n", His.Real, LastLook.c_str(), Eye.X, Eye.Y, Eye.Z, Speed.Length(), Turn.Length() * 57.3, S.Camera.Core().Arm(), S.Camera.Core().ArmOf(S.Camera.Core().WantZoom()), S.Camera.Core().Locked(), Pace, bCut ? " CUT" : "");
			WasEye = Eye; WasSpeed = Speed; WasWay = Way; WasTurn = Turn; WasPace = Pace;

			if (!bCraneSeen && !S.Camera.Craning())
			{
				bCraneSeen = true;
				if (!bHands)
				{
					int Shown = 0, All = 0, Foes = 0;
					double X = 0.0, Y = 0.0;
					for (const SeaShow::ShipOut* Ship : His.Of(true)) { ++All; Shown += S.OnScreen(Ship->At.X, Ship->At.Y, 8.0, X, Y) ? 1 : 0; }
					for (const SeaShow::ShipOut* Ship : His.Of(false)) Foes += S.OnScreen(Ship->At.X, Ship->At.Y, 8.0, X, Y) ? 1 : 0;
					Is(Shown * 10 >= All * 6, Said("the crane ends over his fleet: %.0f of %.0f of his ships in the picture", Shown, All));
					Is(Night.bOn || Foes > 0, "and the enemy in it");
					Is(Eye.Z > 300.0 && Eye.Z < 700.0, Said("at %.0f m", Eye.Z));
				}
			}
			if (bHands && His.Real > KeepUntil && !S.Live.Over())
			{
				double X = 0.0, Y = 0.0;
				if (Watched >= 0 && LookKind == 0 && S.Camera.IsLow() && D.Looking() == SeaAdmiral::View::Fleet)
				{
					const SeaShow::ShipOut* Ship = S.Show->Ship(S.Camera.Following());
					if (Ship) { LowFor += Step; LowShip = std::max(LowShip, Eye.Z); if (!S.OnScreen(Ship->At.X, Ship->At.Y, 5.0, X, Y)) { if (LowLost == 0.0 && std::getenv("SEA_LIVE_WORDS")) std::printf("    low lost at %.1f: ship %d %.0f %.0f, eye %.0f %.0f %.0f, look %.0f %.0f, arm %.0f\n", S.T, Ship->Key, Ship->At.X, Ship->At.Y, Eye.X, Eye.Y, Eye.Z, S.Seen.Look.X, S.Seen.Look.Y, S.Camera.Core().Arm()); LowLost += Step; } }
				}
				if (D.Locked() >= 0)
					if (const SeaShow::ShipOut* Ship = S.Show->Ship(S.Camera.Following()); Ship && !S.OnScreen(Ship->At.X, Ship->At.Y, 5.0, X, Y)) LockLost += Step;
				if (D.Looking() == SeaAdmiral::View::Ride && D.RideOn() >= 0)
				{
					bRode = true;
					RideFor += Step;
					if (const SeaShow::ShipOut* Ship = S.Show->Ship(S.Camera.Following()); Ship && !S.OnScreen(Ship->At.X, Ship->At.Y, 5.0, X, Y)) RideLost += Step;
				}
			}
			if (FilmLeft > 0 && --FilmLeft == 0 && !S.Live.Over() && !His.Of(true).empty())
			{
				// (from the film he comes back to ships of his, wherever they have gone meanwhile)
				double X = 0.0, Y = 0.0;
				bool bAny = false;
				for (const SeaShow::ShipOut* Ship : His.Of(true)) bAny = bAny || S.OnScreen(Ship->At.X, Ship->At.Y, 8.0, X, Y);
				++Filmed;
				Empty += bAny ? 0 : 1;
			}
			if (S.Live.Over())
			{
				OverFor += Step;
				if (OverFor > 3.0)
				{
					double X = 0.0, Y = 0.0;
					bool bAny = false;
					for (const SeaShow::ShipOut& Ship : S.Show->Ships())
						bAny = bAny || (Ship.bShown && Ship.Doing != SeaShow::Fate::Gone && std::hypot(Ship.At.X - Eye.X, Ship.At.Y - Eye.Y) < 3000.0 && S.OnScreen(Ship.At.X, Ship.At.Y, 8.0, X, Y));
					++Ends;
					EndsEmpty += bAny ? 0 : 1;
				}
				if (OverFor > 8.0) { bCardSeen = true; D.Press("continue"); }
			}
		}

		size_t Given = 0;
		bool bOrder = true;
		for (size_t I = 0; I < S.Rec.Views.size(); ++I)
		{
			Given += S.Rec.Views[I].Events.size();
			bOrder = bOrder && (I == 0 || S.Rec.Views[I].Head.T > S.Rec.Views[I - 1].Head.T);
		}
		std::printf("  %s/%s %s %s seed %s %s: %.0f battle s in %.0f s of play, %d views, %d orders (%d refused), %d cuts, kick %.0f at %.0f (%s), least %.1f m up; a tick %.2f ms, worst %.1f; a frame's worst %.1f ms\n",
			Argv[4], Argv[5], Argv[6], Manner.c_str(), Argv[7], S.Live.Desk().Side() == 0 ? "attacks" : "defends", S.T, His.Real, S.Live.Views, S.Live.OrdersSent, S.Live.OrdersRefused, Cuts, WorstKick, KickAt, KickIn.c_str(), LeastUp,
			Rules.TickMs / std::max(1, Rules.Ticks), Rules.WorstMs, Longest);
		Is(S.Live.Closed() && bCardSeen, "it ends, and CONTINUE hands back");
		Is(bOrder && Backs == 0, "its views and its clock only go on");
		Is(Starved == 0, Said("the show always has the next view: %.0f frames without", Starved));
		Is(Bad == 0, Said("every picture is a picture: %.0f are not", Bad));
		Is(LeastUp > 2.0, Said("the eye never under 2 m: %.2f", LeastUp));
		Is(Inside == 0, Said("nor inside a ship: %.0f frames", Inside));
		// (a wheel thrown at a hull from far off has the rise over her jump, with crews on the decks or without: this player
		// does it all the time, so the view beside the deck is judged by itself, below)
		if (!S.bCrews) Is(WorstKick < 1500.0, Said("no jolt: %.0f degrees a second squared at %.0f s", WorstKick, KickAt) + " (" + KickIn + ")");
		Is(Ends > 0 && EndsEmpty * 10 <= Ends, Said("the end's card stands over ships: %.0f of %.0f frames without", EndsEmpty, Ends));
		Is(Empty == 0, Said("from the film he comes back to his ships: %.0f times of %.0f to empty water", Empty, Filmed));
		if (Manner == "broken")
		{
			Is(S.Live.Answer().empty() && S.T < 75.0, "the rules gone: the card says so, and nothing is handed back");
		}
		else
		{
			SeaFeed::Json J;
			Is(AirFeed::Parse(S.Live.Answer(), J, Error) && J["after"].IsObject(), "the hand back is the rules' own answer");
			Is(Before + Told == Given, Said("every event told is shown once: %.0f told, %.0f given", static_cast<double>(Before + Told), static_cast<double>(Given)));
			Is(S.Live.OrdersSent > 0 && S.Live.OrdersRefused * 3 <= S.Live.OrdersSent, "the rules take his orders");
		}
		if (Night.bOn) Night.Told(S);
		if (Manner == "skip")
		{
			Is(Arrived > 0.0 && Leaps > 0, Said("N leads to the first gun: %.0f of them, battle second %.0f", Leaps, Arrived));
			Is(FirstShot < 0.0 || FirstShot > Arrived - 5.0, Said("and no fight is passed over: the first word of one at %.0f s, he is there at %.0f", FirstShot, Arrived) + " (" + FirstWhat + ")");
		}
		if (S.bCrews)
		{
			std::printf("    alongside %d times, %.0f s; %.1f m at the nearest, %.1f m off her steel\n", DeckTimes, DeckFor, DeckNear, DeckOff);
			Is(DeckTimes >= 3 && DeckFor > 20.0, Said("the wheel takes him alongside his ships: %.0f times, %.0f s", DeckTimes, DeckFor));
			Is(DeckNear < 9.0, Said("and in among her men: %.1f m", DeckNear));
			Is(DeckPace <= 4.0, Said("the quiet does not rush past them: %.0f times the pace at the most", DeckPace));
			Is(DeckKick < 3500.0, Said("no jolt there, nor on the way there and back: %.0f degrees a second squared at %.0f s", DeckKick, DeckKickAt));
		}
		if (bHands)
		{
			Is(LowFor < 4.0 || LowLost < 0.15 * LowFor, Said("low beside a ship, she stays in the picture: lost %.1f of %.1f s", LowLost, LowFor));
			Is(LockLost < 0.5, Said("a ship followed stays in it: lost %.1f s", LockLost));
			Is(!bRode || RideLost < 0.5, Said("riding, she stays in it: lost %.1f of %.1f s", RideLost, RideFor));
		}
		return Failed ? 1 : 0;
	}
}

int main(int Argc, char** Argv)
{
	const std::string What = Argc > 1 ? Argv[1] : "";
	if (What == "small") Small();
	else if (What == "play") Play(Argc, Argv);
	else if (What == "drive" && Argc > 5) DriveIt(Argv, Argc > 6 && std::string(Argv[6]) == "crews");
	else { std::printf("usage: see live_test.cpp\n"); return 2; }
	std::printf("%s: %d checks, %d failed\n", What.c_str(), Checks, Failed);
	return Failed ? 1 : 0;
}
