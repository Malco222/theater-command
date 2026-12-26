// The bomb run watched, a break in the clouds over the target, and the countdown to the target (AIR-SCENE.md item 88;
// Brian, 11 December 2026, of his Play build: "When the bombers were over their target, I never saw them open the bomb
// bay doors or drop their bombs", "it would be fun to be able to see the bombs hitting the ground as well too as they
// pass", and "When the bombers are flying on a raid, it should have a countdown how long until they're over their
// target and dropping their bombs"). Three rows of the Battle rules card: flyBombEye (AirDesk::BombEye), flyBombBreak
// (AirSky::Placing::bBreak, AirFeed::BreakOver) and flyRaidClock (AirDesk::RaidClock, Desk::SetRaidClock).
//
// It plays a recorded air battle (or a live one recorded through the game's own rules) through the code the game runs,
// as AAirBattle::Tick plays it: the screen's clock at x1 (the run-up's x10, the strike held at the player's pace, the
// slower pace's row as asked), the views a battle second ahead, the flight core with the bomb run's row on, the desk
// reached as the show is, and the bomb run's eye watching before the frame's effects are played. Then it measures:
// - what Brian's camera saw before: the strategy camera's own framing (800 m at a B-17's type distance, 12 degrees
//   down, the 55 degree lens) at the first bomb: whether the lead is near enough to be on her near shape (300 m, the
//   only shape with a bay), and whether the ground under the box is in the picture at all;
// - the eye's run: when it starts against the box's first doors opening; the bomber it goes with against the one who
//   drops first; that bomber in the middle of the picture and 40 to 160 m off on every frame, the eye under her; her
//   doors seen open and seen shut; her stick's first bombs in the picture as they leave;
// - its fall: the box's falling bombs in the picture; its bursts in the picture as they come down, and seen (no deck
//   tile between the eye and them) with the break and without; when it ends, and that it is never taken again;
// - the countdown: "OVER THE TARGET IN" against when the first box truly enters the ring and drops, "ON THE BOMB RUN"
//   against its drop, "BOMBS AWAY" on the view of the drop, "LEAVING THE TARGET AREA" against when the last box is
//   out of the flak's ring; never ticking up by more than 3 s within a part; and running down a battle second for
//   each battle second the clock runs, at x10 as at x1.
//
// Usage: air_bomb_eye_test <recording.json> [frames a second, 30] [slower pace 0|1, 1]
//        air_bomb_eye_test --source <Source/TheaterCommand>: the rows' Unreal side read from its source (it cannot be
//        built here): each row on the card off by default under its "fly" key, read once as each battle opens, and the
//        scene's hooks (the watch before the effects, BombEyeAim before the strategy camera, the ridden bomber, the
//        sky's break, the screen's line).
// Exit 1 on a failure. Writes <AIR_SHOW_OUT or .>/<key>-bombeye.csv for bomb_eye_picture.py's pictures of the run:
// t (battle s), air (air s), kind, key, group, x, y, z (board metres), a, b, c, d: "eye" each frame of the watch (key the
// bomber it goes with, group its part, 1 the run and 2 the fall; x y z the eye, a b c where it looks, d its lens);
// "lead" each frame of the run (a her bay, 0 shut to 1 full open; b her heading; c 1 once her stick has gone); and a
// frame in three "plane" (the box's bombers: a bay, b heading, c 1 falling), "bomb" (the box's bombs: key the bomber
// whose it is, a its age); "burst" as each bomb strikes (key 1 the watched box's).

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	using Vec = AirShow::Vec;

	struct Frac
	{
		long Yes = 0, All = 0;
		void Add(bool b) { ++All; Yes += b ? 1 : 0; }
		double Of() const { return All ? static_cast<double>(Yes) / static_cast<double>(All) : 1.0; }
		std::string Line() const { char B[64]; std::snprintf(B, sizeof B, "%ld of %ld (%.0f%%)", Yes, All, 100.0 * Of()); return B; }
	};

	/** Where a point falls in a picture from Eye looking at Look through a lens Lens degrees across, 16 by 9: -1 to 1
	 * across and up inside it; false behind the eye. */
	bool InPicture(const Vec& Eye, const Vec& Look, double Lens, const Vec& P, double* OutX = nullptr, double* OutY = nullptr, double Inside = 1.0)
	{
		Vec F = Look - Eye;
		const double Lf = std::sqrt(F.Dot(F));
		if (Lf < 1e-6) return false;
		F = F * (1.0 / Lf);
		Vec R(F.Y, -F.X, 0.0); // F x Up
		const double Lr = std::sqrt(R.Dot(R));
		if (Lr < 1e-6) R = Vec(1.0, 0.0, 0.0); else R = R * (1.0 / Lr);
		const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X);
		const Vec D = P - Eye;
		const double Z = D.Dot(F);
		if (Z <= 0.1) return false;
		const double Half = std::tan(Lens * 0.5 * Pi / 180.0);
		const double X = D.Dot(R) / (Z * Half), Y = D.Dot(U) / (Z * Half * 9.0 / 16.0);
		if (OutX) *OutX = X;
		if (OutY) *OutY = Y;
		return std::fabs(X) <= Inside && std::fabs(Y) <= Inside;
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

	size_t Count(const std::string& Text, const std::string& Word)
	{
		size_t N = 0;
		for (size_t P = Text.find(Word); P != std::string::npos; P = Text.find(Word, P + Word.size())) ++N;
		return N;
	}

	/** Whether a function's body (from its heading to its closing brace in the first column) holds Word. */
	size_t CountWithin(const std::string& Text, const std::string& Heading, const std::string& Word)
	{
		const size_t From = Text.find(Heading);
		if (From == std::string::npos) return 0;
		const size_t To = Text.find("\n}\n", From);
		return Count(Text.substr(From, To - From), Word);
	}

	void Check(bool bOk, const std::string& What, const std::string& Detail, int& Failed)
	{
		std::printf("  %s: %s (%s)\n", bOk ? "pass" : "FAIL", What.c_str(), Detail.c_str());
		if (!bOk) ++Failed;
	}

	int SourceChecks(const std::string& Source)
	{
		std::string Rules, Battle, Screen, State, HomeCode;
		const bool bRead = ReadText(Source + "/Battle/LandLive.cpp", Rules) && ReadText(Source + "/Battle/AirBattle.cpp", Battle)
			&& ReadText(Source + "/Battle/AirBattleScreen.cpp", Screen) && ReadText(Source + "/Battle/AirBattleState.h", State) && ReadText(Source + "/Battle/AirBattleHome.cpp", HomeCode);
		std::printf("the bomb run watched, the break and the countdown on the Unreal side, from its source (%s)\n", Source.c_str());
		int Failed = 0;
		Check(bRead, "LandLive.cpp, AirBattle.cpp, AirBattleScreen.cpp, AirBattleState.h and AirBattleHome.cpp read", Source + "/Battle", Failed);
		if (!bRead) return 1;
		const char* Rows[3][4] = {
			{ "flyBombEye", "The camera watches the bomb run", "TheaterAirNoBombEye", "TheaterAirBombEye" },
			{ "flyBombBreak", "A break in the clouds over the target", "TheaterAirNoBombBreak", "TheaterAirBombBreak" },
			{ "flyRaidClock", "Countdown to the target", "TheaterAirNoRaidClock", "TheaterAirRaidClock" } };
		const size_t Skip = Count(Rules, "if (RuleKey.StartsWith(TEXT(\"fly\"), ESearchCase::CaseSensitive)");
		for (const auto& R : Rows)
		{
			const size_t Row = Count(Rules, std::string("{ TEXT(\"") + R[0] + "\"), TEXT(\"" + R[1] + "\")");
			const size_t Off = Count(Rules, std::string("TEXT(\"") + R[2] + "\"), false, TEXT(\"" + R[3] + "\") }");
			const size_t Read = Count(Battle, std::string("return FLandLive::RuleNow(TEXT(\"") + R[0] + "\"));");
			Check(Row == 1 && Off == 1 && Skip == 1 && Read == 1, std::string("the row ") + R[0] + " on the card, off unless asked (-" + R[3] + "), never sent to the land rules, read by the air battle",
				std::to_string(Row) + " row, " + std::to_string(Off) + " off by default, " + std::to_string(Skip) + " skip, " + std::to_string(Read) + " read", Failed);
		}
		// (read as each battle opens, a recording's and a live one's)
		const char* Begins[2] = { "bool AAirBattle::BeginReplay(", "bool AAirBattle::BeginLiveCall(" };
		bool bEach = true;
		std::string Seen;
		for (const char* B : Begins)
		{
			const size_t Eye = CountWithin(Battle, B, "S.bBombEye = BombEyeOn();"), Break = CountWithin(Battle, B, "S.SkyPlace.bBreak = BombBreakOn() && AirFeed::BreakOver(S.Board, "),
				Clock = CountWithin(Battle, B, "S.Desk.SetRaidClock(RaidClockOn());"), Reset = CountWithin(Battle, B, "bBombEyeOn = false;");
			bEach = bEach && Eye == 1 && Break == 1 && Clock == 1 && Reset == 1;
			Seen += std::to_string(Eye) + std::to_string(Break) + std::to_string(Clock) + std::to_string(Reset) + " ";
		}
		Check(bEach, "each row read once as each battle opens (BeginReplay, BeginLiveCall), the eye's own state reset", Seen, Failed);
		// (the times on the screen in real seconds at x1, once the clock's pace is read)
		size_t Told = 0;
		for (const char* B : Begins)
		{
			const size_t From = Battle.find(std::string("\n") + B), Pace = Battle.find("RealPaceRead();", From), Second = Battle.find("S.Desk.SetSecond(S.Clock.SecondS(S.Board.Scale));", From);
			Told += CountWithin(Battle, B, "S.Desk.SetSecond(S.Clock.SecondS(S.Board.Scale));") == 1 && Pace < Second ? 1 : 0;
		}
		Check(Told == 2, "the clock and the countdown told in real seconds at x1, set as each battle opens after its pace is read", std::to_string(Told) + " of 2", Failed);
		// (the hooks: the watch before the effects are played and cleared; the eye before the strategy camera; the ridden
		// bomber on her near shape; the screen's line)
		const size_t Tick = CountWithin(Battle, "void AAirBattle::Tick(", "S.BombEye.Watch(S.Show, S.Desk.MySideIndex());");
		const size_t TickOrder = Battle.find("S.BombEye.Watch(S.Show, S.Desk.MySideIndex());") < Battle.find("\tPlayEffects();\n", Battle.find("void AAirBattle::Tick(")) ? 1 : 0;
		const size_t Aim = CountWithin(Battle, "void AAirBattle::AimEye(", "if ((S.bBombEye || S.bCityBurns || S.bShipFilm) && BombEyeAim(Real))");
		const size_t Ridden = Count(Battle, "|| (bBombEyeOn && S.BombEye.Now().Plane == P.Key)");
		const size_t Given = CountWithin(Battle, "bool AAirBattle::BombEyeAim(", "S.BombEye.GiveUp();");
		const size_t Line = Count(Screen, "if (!W.RunLine.empty() && !bClear)");
		// (the sun on the target: laid with the deck's shade, and again when the take-off's field opens its own gap)
		const size_t Sun = CountWithin(Battle, "void AAirBattle::LayDeckShade()", "AirSky::OpenTarget(Shade, State->Sky, Toward)"), SunKept = CountWithin(HomeCode, "void AAirBattle::HomeSun()", "AirSky::OpenTarget(Shade, State->Sky, Toward);");
		Check(Sun == 1 && SunKept == 1, "the target's sun opened with the deck's shade and kept when the take-off's field opens its own", std::to_string(Sun) + std::to_string(SunKept), Failed);
		const size_t Held = Count(State, "AirDesk::BombEye BombEye;");
		Check(Tick == 1 && TickOrder == 1 && Aim == 1 && Ridden == 1 && Given == 1 && Line == 1 && Held == 1,
			"the scene's hooks: the watch before the frame's effects, the eye before the strategy camera, his camera giving it up, the bomber it goes with ridden, the screen's line",
			std::to_string(Tick) + std::to_string(TickOrder) + std::to_string(Aim) + std::to_string(Given) + std::to_string(Ridden) + std::to_string(Line) + std::to_string(Held), Failed);
		std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
		return Failed ? 1 : 0;
	}

	/** A bomber's first bomb seen leaving her (her bombs in the air going up), and her bay as last seen. */
	struct Bomber
	{
		int Group = -1;
		int Seen = 0;
		double FirstBomb = -1.0;
	};
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source") return SourceChecks(Argv[2]);
	if (Argc < 2)
	{
		std::fprintf(stderr, "usage: air_bomb_eye_test <recording.json> [fps] [slower pace 0|1]\n       air_bomb_eye_test --source <Source/TheaterCommand>\n");
		return 2;
	}
	const std::string Path = Argv[1];
	const double Fps = Argc > 2 ? std::atof(Argv[2]) : 30.0;
	const bool bSlow = Argc > 3 ? std::string(Argv[3]) != "0" : true;
	std::string Text;
	if (!ReadText(Path, Text)) { std::fprintf(stderr, "cannot read %s\n", Path.c_str()); return 2; }
	AirFeed::Recording Rec;
	std::string Error;
	if (!AirFeed::ReadRecording(Text, Rec, Error)) { std::fprintf(stderr, "%s: %s\n", Path.c_str(), Error.c_str()); return 2; }
	const char* OutDir = std::getenv("AIR_SHOW_OUT");
	const std::string Out = OutDir && *OutDir ? OutDir : ".";

	// The game's own setting up, as BeginReplay does it, with the bomb run's row on.
	AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
	AirFeed::Apply(Rec.Board, Show);
	Show.SetSmooth(true);
	Show.SetBombRun(true);
	const std::shared_ptr<const AirGround::BoardLand> Land =
		Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
	if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
	// (the sky as the scene lays it, with the break and without: the eye's bursts seen through the deck or not)
	AirSky::Placing Place = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
	if (Land && !Land->IsEmpty())
	{
		Place.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		Place.GroundTop = AirGround::BoardLand::LandHigh;
	}
	const AirSky::Field Plain = AirSky::Lay(Rec.Board.Cloud, Place);
	const bool bBreaks = AirFeed::BreakOver(Rec.Board, Rec.Views.front().Groups);
	Place.bBreak = bBreaks;
	const AirSky::Field Broken = AirSky::Lay(Rec.Board.Cloud, Place);
	// (the show flies through the sky laid with the break, as the scene's would with the row on)
	Show.CloudTop = Broken.DeckTop;
	if (Broken.DeckTop > 0.0)
	{
		const AirSky::Field* Sky = &Broken;
		Show.DeckAt = [Sky](double X, double Y)
		{
			AirShow::DeckSpan Here;
			Here.Hide = Sky->DeckAt(X, Y, &Here.Foot);
			return Here;
		};
		Show.DeckReach = AirSky::Reach * 5.0 / 6.0;
	}
	AirDesk::Desk Desk;
	Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
	Desk.SetRaidClock(true);
	const int Mine = Desk.MySideIndex();
	AirDesk::Clock Clock;
	Clock.Speed = 1.0;
	Clock.SetRealPace(bSlow);
	AirDesk::BombEye Eye;
	const double Scale = std::max(0.1, Rec.Board.Scale);
	const double Real = 1.0 / Fps;

	// The truth from the views: each group of his, when it first stood inside the target ring, when the battle called
	// its bombs, and when it last stood inside the flak's ring after them.
	std::map<int, double> InRingAt, DropAt, OutAt;
	{
		std::map<int, bool> Dropped;
		for (const AirFeed::Frame& F : Rec.Views)
		{
			for (const AirShow::Event& E : F.Events)
				if (E.What == "air:bombs" && !DropAt.count(E.Unit)) { DropAt[E.Unit] = F.Head.T; Dropped[E.Unit] = true; }
			for (const AirShow::Group& G : F.Groups)
			{
				if (G.bFighter || G.Side != Mine) continue;
				const double R = std::hypot(G.X - Rec.Board.TargetX, G.Y - Rec.Board.TargetY);
				if (R <= Rec.Board.TargetR && !InRingAt.count(G.Id) && !Dropped[G.Id]) InRingAt[G.Id] = F.Head.T;
				if (Dropped[G.Id] && R < Rec.Board.FlakR && G.Figures > 0 && G.Doing != AirShow::Act::Down) OutAt[G.Id] = F.Head.T;
			}
		}
	}
	double FirstDrop = 1e18, LastOut = -1.0;
	int FirstBox = -1;
	for (const auto& [Id, T] : DropAt)
	{
		bool bHis = false;
		for (const AirShow::Group& G : Rec.Views.front().Groups) bHis = bHis || (G.Id == Id && G.Side == Mine && !G.bFighter);
		if (!bHis) continue;
		if (T < FirstDrop) { FirstDrop = T; FirstBox = Id; }
	}
	for (const auto& [Id, T] : OutAt) LastOut = std::max(LastOut, T);

	std::ofstream Csv(Out + "/" + Rec.Key + "-bombeye.csv");
	Csv << "t,air,kind,key,group,x,y,z,a,b,c,d\n";

	size_t Taken = 0;
	auto TakeNext = [&]()
	{
		const AirFeed::Frame& F = Rec.Views[Taken++];
		Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
		Desk.Take(F);
	};
	double T = Rec.Views.front().Head.T;
	const double EndT = Rec.Views.back().Head.T;
	while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
	Show.Advance(T);
	Show.Effects.clear();

	// The measures.
	std::map<int, Bomber> Bombers;
	double DoorsFrom = -1.0, WatchFirstBomb = -1.0, RealWatched = 0.0, RealRun = 0.0, RealFall = 0.0;
	int FirstAway = -1, RiddenAtFirst = -1;
	Frac LeadMiddle, LeadNear, EyeUnder, StickIn, FallBombsIn, BurstsIn, BurstsSeen, BurstsSeenPlain, Again, AllBurstsIn;
	std::vector<Vec> BurstsAt; // (the box's bursts that came down in the picture)
	std::vector<Vec> BoxBombsWere;
	bool bDoorsOpenSeen = false, bDoorsShutSeen = false, bHadBay = false, bCutBack = false;
	double OldAway = -1.0, OldUnder = 0.0;
	bool bOldNear = false, bOldGround = false;
	struct Count { double T, Left; AirDesk::RaidClock::Part What; bool bNext; double Speed; };
	std::vector<Count> Counts;
	// (as the screen writes them: the countdown's seconds and the clock's, -1 for none, against the real time gone by; the
	// clock at the player's x1 on that frame)
	struct Told { double At; int Left, Clock; AirDesk::RaidClock::Part What; bool bNext, bPlayers; };
	std::vector<Told> Tolds;
	const double SecondS = Clock.SecondS(Scale);
	Desk.SetSecond(SecondS);
	const auto SecondsIn = [](const std::string& Line)
	{
		const size_t Colon = Line.rfind(':');
		if (Colon == std::string::npos || Colon == 0 || Colon + 1 >= Line.size() || !std::isdigit(static_cast<unsigned char>(Line[Colon - 1])) || !std::isdigit(static_cast<unsigned char>(Line[Colon + 1]))) return -1;
		size_t From = Colon;
		while (From > 0 && std::isdigit(static_cast<unsigned char>(Line[From - 1]))) --From;
		return std::atoi(Line.c_str() + From) * 60 + std::atoi(Line.c_str() + Colon + 1);
	};
	AirDesk::BombEye::Part LastPart = AirDesk::BombEye::Part::None;
	int Frames = 0;
	while (T < EndT - 1e-9)
	{
		Clock.bStrike = Show.StrikeOn();
		std::string Tag;
		const double Run = Clock.Step(Real, Desk.Head(), Scale, Tag);
		if (Run <= 0.0 && Desk.Head().bOver) break;
		T = std::min(EndT, T + Run);
		while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		Desk.Reach(Show.Shown());
		Eye.Watch(Show, Mine);
		++Frames;
		const double Air = Show.AirNow();
		const AirDesk::BombEye::Shot& Shot = Eye.Now();
		if (Shot.What != AirDesk::BombEye::Part::None)
		{
			Show.Eye = Shot.Eye;
			RealWatched += Real;
			(Shot.What == AirDesk::BombEye::Part::Run ? RealRun : RealFall) += Real;
		}
		if (Eye.Over() && LastPart != AirDesk::BombEye::Part::None && Shot.What == AirDesk::BombEye::Part::None) bCutBack = true;
		if (Eye.Over()) Again.Add(Shot.What == AirDesk::BombEye::Part::None);
		LastPart = Shot.What;
		// (the countdown, as the screen would write it)
		const AirDesk::RaidClock& RC = Desk.Countdown();
		Counts.push_back({ Desk.Head().T, RC.Left(), RC.Now(), RC.Next(), Run / Real });
		AirDesk::Words Screen;
		Desk.Write(Real, Show.Groups(), Tag, Screen);
		Tolds.push_back({ Frames * Real, SecondsIn(Screen.RunLine), SecondsIn(Screen.Clock), RC.Now(), RC.Next(), std::fabs(Run / Real * SecondS - 1.0) < 1e-6 });

		// Bombers' first bombs, as the eye sees them leave.
		std::map<int, int> BombsOf;
		std::map<int, int> GroupOf;
		for (const AirShow::PlaneOut& P : Show.Planes()) GroupOf[P.Key] = P.Group;
		for (const AirShow::Thing& B : Show.Things())
			if (B.Kind == AirShow::ThingKind::Bomb && !B.bTorpedo) BombsOf[B.Key]++;
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.bFighter) continue;
			Bomber& Bm = Bombers[P.Key];
			Bm.Group = P.Group;
			const int N = BombsOf.count(P.Key) ? BombsOf[P.Key] : 0;
			if (N > Bm.Seen && Bm.FirstBomb < 0.0)
			{
				Bm.FirstBomb = Air;
				if (P.Group == Eye.Box() && FirstAway < 0) { FirstAway = P.Key; WatchFirstBomb = Air; RiddenAtFirst = Shot.Plane; }
			}
			Bm.Seen = N;
			if (P.Group == Eye.Box() && P.Bay > 0.0 && DoorsFrom < 0.0) DoorsFrom = Air;
		}
		// (before the eye takes the watched box: the first doors of every level box of his, to judge when it took it)
		if (Eye.Box() < 0)
			for (const AirShow::PlaneOut& P : Show.Planes())
				if (!P.bFighter && P.Bay > 0.0 && DoorsFrom < 0.0) DoorsFrom = Air;

		// What Brian's camera saw (the strategy camera on his box, 800 m at a B-17's type distance, 12 degrees down) as
		// the watched box's first bomb left.
		if (FirstAway >= 0 && OldAway < 0.0)
		{
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (P.Key != FirstAway) continue;
				const double Away = AirDesk::Overview::TypeAwayOf(P.Span);
				const double Down = 12.0 * Pi / 180.0, H = P.Heading * Pi / 180.0;
				const Vec Back(-std::sin(H) * std::cos(Down), -std::cos(H) * std::cos(Down), std::sin(Down));
				const Vec From = P.At + Back * Away;
				OldAway = Away;
				bOldNear = Away < 300.0;
				const Vec Under(P.At.X, P.At.Y, Show.Ground ? Show.Ground(P.At.X, P.At.Y) : 0.0);
				double Y = 0.0;
				InPicture(From, P.At, 55.0, Under, nullptr, &Y, 1e9);
				OldUnder = Y;
				bOldGround = InPicture(From, P.At, 55.0, Under);
			}
		}

		// The eye's run: the bomber it goes with in the middle of the picture, 40 to 160 m off, the eye under her; her
		// doors seen open and shut; her stick's first bombs in the picture as they leave.
		if (Shot.What == AirDesk::BombEye::Part::Run)
		{
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (P.Key != Shot.Plane) continue;
				double X = 0.0, Y = 0.0;
				const bool bIn = InPicture(Shot.Eye, Shot.Look, Shot.Lens, P.At, &X, &Y, 0.6);
				LeadMiddle.Add(bIn);
				const double D = std::sqrt((P.At - Shot.Eye).Dot(P.At - Shot.Eye));
				LeadNear.Add(D >= 40.0 && D <= 160.0);
				EyeUnder.Add(Shot.Eye.Z < P.At.Z - 10.0);
				if (P.Bay >= 1.0) bDoorsOpenSeen = true;
				if (P.Bay > 0.0) bHadBay = true;
				if (bDoorsOpenSeen && P.bBombsGone && P.Bay <= 0.0) bDoorsShutSeen = true;
				Csv << T << "," << Air << ",lead," << P.Key << "," << P.Group << "," << P.At.X << "," << P.At.Y << "," << P.At.Z << "," << P.Bay << "," << P.Heading << "," << (P.bBombsGone ? 1 : 0) << ",0\n";
			}
			for (const AirShow::Thing& B : Show.Things())
			{
				if (B.Kind != AirShow::ThingKind::Bomb || B.bTorpedo || B.Key != Shot.Plane || B.Age > 2.0) continue;
				StickIn.Add(InPicture(Shot.Eye, Shot.Look, Shot.Lens, B.At));
			}
		}
		if (Shot.What != AirDesk::BombEye::Part::None)
		{
			Csv << T << "," << Air << ",eye," << Shot.Plane << "," << static_cast<int>(Shot.What) << "," << Shot.Eye.X << "," << Shot.Eye.Y << "," << Shot.Eye.Z << "," << Shot.Look.X << "," << Shot.Look.Y << "," << Shot.Look.Z << "," << Shot.Lens << "\n";
			// (the box's bombers and bombs, a frame in three, for the picture)
			if (Frames % 3 == 0)
			{
				for (const AirShow::PlaneOut& P : Show.Planes())
					if (P.Group == Eye.Box() && P.bShown)
						Csv << T << "," << Air << ",plane," << P.Key << "," << P.Group << "," << P.At.X << "," << P.At.Y << "," << P.At.Z << "," << P.Bay << "," << P.Heading << "," << (P.bFalling ? 1 : 0) << ",0\n";
				for (const AirShow::Thing& B : Show.Things())
					if (B.Kind == AirShow::ThingKind::Bomb && !B.bTorpedo && GroupOf.count(B.Key) && GroupOf[B.Key] == Eye.Box())
						Csv << T << "," << Air << ",bomb," << B.Key << "," << Eye.Box() << "," << B.At.X << "," << B.At.Y << "," << B.At.Z << "," << B.Age << ",0,0,0\n";
			}
		}
		// Its fall: the box's falling bombs, its bursts in the picture and seen.
		if (Shot.What == AirDesk::BombEye::Part::Fall)
		{
			Vec Sum;
			int N = 0;
			for (const AirShow::Thing& B : Show.Things())
				if (B.Kind == AirShow::ThingKind::Bomb && !B.bTorpedo && GroupOf.count(B.Key) && GroupOf[B.Key] == Eye.Box()) { Sum = Sum + B.At; ++N; }
			if (N > 0) FallBombsIn.Add(InPicture(Shot.Eye, Shot.Look, Shot.Lens, Sum * (1.0 / N)));
		}
		for (const AirShow::Fx& E : Show.Effects)
		{
			if (E.Kind != AirShow::FxKind::BombHit) continue;
			// (the box's own: where one of its bombs was a frame ago, near the ground; another box's bursts are not this
			// shot's)
			bool bBox = false;
			for (const Vec& B : BoxBombsWere) bBox = bBox || std::hypot(B.X - E.At.X, B.Y - E.At.Y) < 60.0;
			Csv << T << "," << Air << ",burst," << (bBox ? 1 : 0) << ",0," << E.At.X << "," << E.At.Y << "," << E.At.Z << ",0,0,0,0\n";
			if (Shot.What != AirDesk::BombEye::Part::Fall) continue;
			AllBurstsIn.Add(InPicture(Shot.Eye, Shot.Look, Shot.Lens, E.At));
			if (!bBox) continue;
			const bool bIn = InPicture(Shot.Eye, Shot.Look, Shot.Lens, E.At);
			BurstsIn.Add(bIn);
			// (seen: no deck tile where the line from the eye to the burst crosses the deck's middle height)
			auto Seen = [&](const AirSky::Field& Sky)
			{
				if (!bIn) return false;
				if (Sky.DeckTop <= 0.0) return true;
				const double Mid = 0.5 * (Sky.Base + Sky.Top);
				if (Shot.Eye.Z <= Mid || E.At.Z >= Mid) return true;
				const double K = (Shot.Eye.Z - Mid) / (Shot.Eye.Z - E.At.Z);
				const Vec Cross = Shot.Eye + (E.At - Shot.Eye) * K;
				return Sky.DeckAt(Cross.X, Cross.Y) <= 0.0;
			};
			if (bIn) BurstsAt.push_back(E.At);
			BurstsSeen.Add(Seen(Broken));
			BurstsSeenPlain.Add(Seen(Plain));
		}
		Show.Effects.clear();
		BoxBombsWere.clear();
		for (const AirShow::Thing& B : Show.Things())
			if (B.Kind == AirShow::ThingKind::Bomb && !B.bTorpedo && GroupOf.count(B.Key) && GroupOf[B.Key] == Eye.Box()) BoxBombsWere.push_back(B.At);
	}
	Csv.close();

	// The report.
	int Failed = 0;
	const double S2B = 1.0 / Scale; // (air seconds to battle seconds)
	std::printf("%s, the bomb run watched (the slower pace %s, %.0f frames a second x1)\n", Rec.Key.c_str(), bSlow ? "on" : "off", Fps);
	std::printf("  the sky: %s, base %.0f m and top %.0f m as laid; the break %s\n", Plain.Sky.bDeck ? "a deck" : "cumulus", Plain.Base, Plain.Top,
		bBreaks ? (Plain.Sky.bDeck ? "kept over the target (a level raid on land by day)" : "asked, but no deck to break") : "not for this raid");
	if (Eye.Box() < 0)
	{
		std::printf("  no level box of his, or none reached its run: nothing watched\n");
		Check(Eye.RunFrom < 0.0, "nothing watched where no level box bombs", "", Failed);
	}
	else
	{
		std::printf("  before (the strategy camera as Brian had it, at the first bomb): %.0f m from the bomber who dropped first, so on her far shape with no bay: %s; the ground under her %.1f picture-halves below the middle: %s\n",
			OldAway, bOldNear ? "no" : "yes", -OldUnder, bOldGround ? "in the picture" : "out of the picture");
		std::printf("  watched: group %d from air %.1f s (its first doors open at %.1f s), its first bomb at %.1f s, the fall from %.1f s, back to the strategy camera at %.1f s\n",
			Eye.Box(), Eye.RunFrom, DoorsFrom, WatchFirstBomb, Eye.FallFrom, Eye.EndAt);
		std::printf("  real seconds watched at x1: %.0f (the run %.0f, the fall %.0f)\n", RealWatched, RealRun, RealFall);
		const double FrameAir = Real * (bSlow ? 0.5 : 1.0) * 1.01 + 1e-6;
		Check(DoorsFrom >= 0.0 ? std::fabs(Eye.RunFrom - DoorsFrom) <= FrameAir * Scale + 0.05 : Eye.RunFrom >= 0.0,
			"the eye goes to the run as the first doors open (or, with no bay, its first bomb goes)", "at " + std::to_string(Eye.RunFrom) + ", doors " + std::to_string(DoorsFrom), Failed);
		Check(FirstAway >= 0 && RiddenAtFirst == FirstAway, "the bomber it goes with is the one who drops first", std::to_string(RiddenAtFirst) + " with, " + std::to_string(FirstAway) + " first away", Failed);
		Check(LeadMiddle.Of() >= 0.99 && LeadNear.Of() >= 0.99 && EyeUnder.Of() >= 0.99, "she is in the middle of the picture, 40 to 160 m off, the eye under her, on every frame of the run",
			LeadMiddle.Line() + ", " + LeadNear.Line() + ", " + EyeUnder.Line(), Failed);
		Check(!bHadBay || (bDoorsOpenSeen && bDoorsShutSeen), "her doors seen full open, and seen shut once her stick has gone, before the eye leaves her",
			std::string(bHadBay ? "a bay: " : "no bay, ") + (bDoorsOpenSeen ? "open seen" : "open not seen") + ", " + (bDoorsShutSeen ? "shut seen" : "shut not seen"), Failed);
		Check(StickIn.All > 0 && StickIn.Of() >= 0.9, "her stick's bombs in the picture as they leave her (their first 2 air s)", StickIn.Line(), Failed);
		Check(FallBombsIn.All > 0 && FallBombsIn.Of() >= 0.9, "the fall: the middle of the box's falling bombs in the picture", FallBombsIn.Line(), Failed);
		Check(BurstsIn.All > 0 && BurstsIn.Of() >= 0.8, "the fall: the box's bursts in the picture as they come down", BurstsIn.Line() + "; every box's, " + AllBurstsIn.Line(), Failed);
		const bool bDeck = Plain.Sky.bDeck && Plain.DeckTop > 0.0;
		std::printf("  the box's bursts seen through the sky: with the break %s, without %s\n", BurstsSeen.Line().c_str(), BurstsSeenPlain.Line().c_str());
		Check(!bDeck || !bBreaks || BurstsSeen.Of() >= 0.8, "with the break, the bursts in the picture are seen through the deck", BurstsSeen.Line(), Failed);
		// (and the ground they strike in the sun, a low winter one or a high one: the light through the break itself falls
		// kilometres down-sun of it; the deck's own shade far off, and all of it where no break is kept)
		for (const Vec& Sun : { Vec(-0.2, -0.95, 0.2309), Vec(0.6, -0.61, 0.5), Vec(0.3, -0.4, 0.866) })
		{
			const AirSky::DeckShade Deck = AirSky::ShadeOf(Broken);
			AirSky::DeckShade Lit = Deck, Same = AirSky::ShadeOf(Plain);
			const std::vector<uint8_t> PlainWas = Same.Light;
			const bool bOpened = AirSky::OpenTarget(Lit, Broken, Sun), bPlain = AirSky::OpenTarget(Same, Plain, Sun);
			Check(!bPlain && Same.Light == PlainWas, "no gap in the shade where the sky keeps no break", "", Failed);
			if (!bDeck || !bBreaks)
			{
				Check(!bOpened && Lit.Light == Deck.Light, "none on this raid", "", Failed);
				break;
			}
			double Least = 1.0, LeastWas = 1.0, Round = 1.0;
			for (const Vec& P : BurstsAt) { Least = std::min(Least, Lit.At(P, Sun)); LeastWas = std::min(LeastWas, Deck.At(P, Sun)); }
			int Moved = 0, Darker = 0;
			for (int K = 0; K < 360; ++K)
			{
				const double A = K * 3.14159265358979 / 180.0, Cx = std::cos(A), Cy = std::sin(A);
				for (const double R : { 1000.0, 2500.0, 4000.0 }) Round = std::min(Round, Lit.At(Vec(Broken.TargetX + R * Cx, Broken.TargetY + R * Cy, 2.0), Sun));
				for (const double R : { 9000.0, 14000.0, 20000.0 })
				{
					const Vec P(Broken.TargetX + R * Cx, Broken.TargetY + R * Cy, 2.0);
					Moved += std::fabs(Lit.At(P, Sun) - Deck.At(P, Sun)) > 0.01 ? 1 : 0;
				}
			}
			for (size_t K = 0; K < Lit.Light.size(); ++K) Darker += Lit.Light[K] < Deck.Light[K] ? 1 : 0;
			char Said[160];
			std::snprintf(Said, sizeof(Said), "the sun %.0f degrees up: %.2f of it at the least on %zu bursts (%.2f through the deck alone), %.2f within 4 km", std::asin(Sun.Z) * 57.29578, Least, BurstsAt.size(), LeastWas, Round);
			Check(bOpened && !BurstsAt.empty() && Least > 0.98 && Round > 0.98 && Moved == 0 && Darker == 0, "the target under its break in the sun, the deck's own shade from 9 km out", Said, Failed);
		}
		Check(Eye.EndAt >= 0.0 && bCutBack && Again.Of() >= 1.0, "the watch ends, back to the strategy camera, and is never taken again", "ended at " + std::to_string(Eye.EndAt) + ", " + Again.Line() + " frames after it none", Failed);
		(void)S2B;
	}

	// The countdown.
	if (FirstBox < 0)
	{
		bool bAny = false;
		for (const Count& C : Counts) bAny = bAny || C.What != AirDesk::RaidClock::Part::None;
		std::printf("  the countdown: no box of his bombed\n");
		Check(!bAny || Mine != 0, "no countdown without his bombers bombing", "", Failed);
	}
	else
	{
		const double RunB = AirDesk::RaidClock::RunS / Scale;
		const double RingT = InRingAt.count(FirstBox) ? InRingAt[FirstBox] : -1.0;
		double WorstTo = 0.0, WorstRun = 0.0, WorstOut = 0.0, AwayAt = -1.0, Up = 0.0, FirstShown = -1.0;
		double RateWorst = 0.0;
		int ToN = 0, RunN = 0, OutN = 0;
		for (size_t K = 0; K < Counts.size(); ++K)
		{
			const Count& C = Counts[K];
			if (C.What == AirDesk::RaidClock::Part::ToTarget && !C.bNext)
			{
				if (FirstShown < 0.0) FirstShown = C.T;
				// (judged over the last ten minutes before the ring: far out, a box still climbs or forms up)
				if (RingT >= 0.0 && RingT - C.T <= 600.0) { WorstTo = std::max(WorstTo, std::fabs(C.T + C.Left - RingT) / std::max(30.0, RingT - C.T)); ++ToN; }
			}
			if (C.What == AirDesk::RaidClock::Part::OnRun && !C.bNext) { WorstRun = std::max(WorstRun, std::fabs(C.T + C.Left - FirstDrop)); ++RunN; }
			if (C.What == AirDesk::RaidClock::Part::BombsAway && AwayAt < 0.0) AwayAt = C.T;
			if (C.What == AirDesk::RaidClock::Part::Leaving && LastOut >= 0.0 && C.T + C.Left >= C.T) { WorstOut = std::max(WorstOut, std::fabs(C.T + C.Left - LastOut) / std::max(30.0, LastOut - C.T)); ++OutN; }
			if (K > 0 && Counts[K - 1].What == C.What && C.What != AirDesk::RaidClock::Part::None) Up = std::max(Up, C.Left - Counts[K - 1].Left);
			// (runs down as the clock runs: over a frame at x10 as at x1, the line's seconds fall as the battle's rise)
			if (K > 0 && Counts[K - 1].What == C.What && (C.What == AirDesk::RaidClock::Part::OnRun) && C.T > Counts[K - 1].T + 1e-9)
				RateWorst = std::max(RateWorst, std::fabs((Counts[K - 1].Left - C.Left) / (C.T - Counts[K - 1].T) - 1.0));
		}
		std::printf("  the countdown: first shown at %.1f battle s; the first box (%d) in the ring at %.1f s, its bombs called at %.1f s (%.1f s of run, the rules' %.1f); the last box out of the flak's ring at %.1f s\n",
			FirstShown, FirstBox, RingT, FirstDrop, FirstDrop - RingT, RunB, LastOut);
		Check(ToN > 0 && WorstTo <= 0.08, "\"OVER THE TARGET IN\" says when the first box reaches the ring (within 8% of the time left, at least 30 s, over its last ten minutes)",
			std::to_string(ToN) + " frames, worst " + std::to_string(WorstTo * 100.0) + "%", Failed);
		Check(RunN > 0 && WorstRun <= 1.0, "\"ON THE BOMB RUN: BOMBS AWAY IN\" says when its bombs are called (within a battle second)", std::to_string(RunN) + " frames, worst " + std::to_string(WorstRun) + " s", Failed);
		Check(AwayAt >= 0.0 && std::fabs(AwayAt - FirstDrop) <= 0.2, "\"BOMBS AWAY\" as the battle calls the first box's bombs", "at " + std::to_string(AwayAt) + ", called at " + std::to_string(FirstDrop), Failed);
		Check(LastOut < 0.0 || (OutN > 0 && WorstOut <= 0.25), "\"LEAVING THE TARGET AREA IN\" says when the last box is out of the flak's ring (within a quarter of the time left, at least 30 s)",
			std::to_string(OutN) + " frames, worst " + std::to_string(WorstOut * 100.0) + "%", Failed);
		Check(Up <= 3.0 + 1e-6, "within a part it never ticks up by more than 3 s", "most " + std::to_string(Up) + " s", Failed);
		Check(RateWorst <= 0.02, "on the run it runs down a battle second for each the clock runs, at every pace the clock ran (x10 and x1)", "worst " + std::to_string(RateWorst * 100.0) + "% off", Failed);
		// As the screen tells it (Desk::SetSecond): on the run at his x1, "BOMBS AWAY IN 1:28" is said 88 real seconds
		// before the word, and both it and the clock run second by second, never by the four of a battle second.
		double WordAt = -1.0, FromAt = -1.0, WorstTold = 0.0;
		for (const Told& M : Tolds)
			if (WordAt < 0.0 && M.What == AirDesk::RaidClock::Part::BombsAway) WordAt = M.At;
		for (const Told& M : Tolds)
			if (M.At < WordAt && !(M.What == AirDesk::RaidClock::Part::OnRun && M.bPlayers)) FromAt = M.At;
		int ToldN = 0, First = 0, Skips = 0, Steps = 0;
		for (size_t K = 1; K < Tolds.size(); ++K)
		{
			const Told &M = Tolds[K], &W = Tolds[K - 1];
			if (M.bPlayers && W.bPlayers && M.Clock >= 0 && W.Clock >= 0)
			{
				Steps += M.Clock != W.Clock ? 1 : 0;
				Skips += M.Clock < W.Clock || M.Clock > W.Clock + 1 ? 1 : 0;
			}
			if (M.At <= FromAt || M.At >= WordAt || M.Left < 0) continue;
			if (!ToldN++) First = M.Left;
			WorstTold = std::max(WorstTold, std::fabs(M.Left - (WordAt - M.At)));
			Skips += W.At > FromAt && W.Left >= 0 && (M.Left > W.Left || M.Left < W.Left - 1) ? 1 : 0;
		}
		std::printf("  as the screen tells it: a battle second lasts %.0f real ones at x1; on the run from %d:%02d\n", SecondS, First / 60, First % 60);
		Check(ToldN > 0 && WorstTold <= 1.5, "\"BOMBS AWAY IN\" is told in real seconds at x1", std::to_string(ToldN) + " frames, worst " + std::to_string(WorstTold) + " s off", Failed);
		Check(Steps > 0 && Skips == 0, "the clock and the countdown run second by second at x1", std::to_string(Steps) + " of the clock's seconds, " + std::to_string(Skips) + " skips", Failed);
	}
	// (a watch given up is never taken again)
	{
		AirDesk::BombEye Given;
		Given.GiveUp();
		Given.Watch(Show, Mine);
		Check(Given.Over() && Given.Now().What == AirDesk::BombEye::Part::None, "a watch given up (his own camera) is never taken again", "", Failed);
	}
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
