// The air battle's screen drawn in the cloud by its own code: a recorded battle (Content/Data/AirBattles) flown to a battle
// time by the game's own flight core and its words written by the game's own desk, SAirBattleScreen::OnPaint asked to
// paint (compiled as it stands, over Tools/land_screen's stand-in for the engine), and what it would hand to Slate
// written to a file for picture.py. The sky behind is a plain drawing with every aircraft where the strategy camera would
// see it: only the screen is the game's. The last lines printed say which buttons run over one another or off the screen.
// Usage: air_screen_look <battle.json> <widths> <out.txt> key=value ...
//   at=<battle seconds>, w=, h=, scale= (the window in the screen's units and the Mac's pixels to one: on the MacBook Air's
//   2,882 by 1,786 pixels the game-screen size is 1.65 and the screen's own letters 1.25 of it), rows=<row,row>, live (his to fight, not a recording's), me=att|def, hand=<how many of his
//   groups in hand>, hand=ids:<id,id>, close (the close view), x=, y= (the pointer, in the screen's units), press=<key,key>,
//   click=<x,y>, speed=, ask=1|2, card, note=, away=<metres>, yaw=, pitch=, ship=<id> (the camera staying with that ship),
//   over=<id> (that ship under the pointer, which has rested at x=, y= for a second), word (with the row
//   flyFirstOrders: he has given his word in the film), ordered=<hunt> (with the row flyOrderWords: the order he has just
//   given with a key), watch=<id> (the squadron followed), cut=<real seconds>
//   (that far into the black of the row flyTimeCut; with the row flyStraightIn, into its blink, and lift=<real seconds> that
//   far out of it again), film (in the opening film's frame), paints=<n> (the last paint n times over, to time it),
//   rest=<real seconds> (the rows stepback and quietpass: he has touched nothing for so long; the pointer, clicks and keys
//   come after it),
//   then=<real seconds> (so long after those)

#include "Battle/AirBattle.h"
#include "Battle/AirBattleScreen.h"
#include "Battle/AirBattleState.h"
#include "Battle/AirHand.h"
#include "Battle/AirMoments.h"
#include "Battle/AirShipStay.h"
#include "Battle/LandLive.h"

#include <fstream>
#include <sstream>

bool AAirBattle::FirstWordOffered() const
{
	const FAirBattleState& S = *State;
	return S.bFirstOrders && !S.bReplay && S.bFlying && S.GlideT < 0.0 && !S.First.Given() && S.Desk.Head().Contact < 0.0
		&& AirFirstOrders::Asks(S.Show.Groups(), S.Desk.MySideIndex(), S.Board.TargetX, S.Board.TargetY, S.Board.Scale);
}

void AAirBattle::GiveFirstWord()
{
	Done.push_back(FirstWordOffered() ? "climb above them" : "no word asked");
	State->First.Give();
}

bool AAirBattle::AllFightersOn()
{
	return ClearHudOn() && FLandLive::RuleNow(TEXT("flyAllFighters"));
}

bool AAirBattle::WingCardsOn()
{
	return ClearHudOn() && FLandLive::RuleNow(TEXT("flyWingCards"));
}

void AAirBattle::TakeSquadrons(const std::vector<int>& Ids, bool bAdd)
{
	FAirBattleState& S = *State;
	std::string Says = std::string(bAdd ? "take and add" : "take") + " a formation of " + std::to_string(Ids.size()) + ":";
	for (const int Id : Ids) Says += " " + std::to_string(Id);
	Done.push_back(Says);
	if (!bAdd) S.Hand.clear();
	S.Hand.insert(S.Hand.end(), Ids.begin(), Ids.end());
	S.Watch = Ids.front();
}

void AAirBattle::TakeFighters()
{
	FAirBattleState& S = *State;
	const std::vector<int> Took = AirHand::Next(S.Show.Groups(), S.Desk.MySideIndex(), S.Hand);
	Done.push_back("take " + std::to_string(Took.size()) + " fighter squadrons");
	if (!Took.empty()) S.Hand = Took;
	S.Note = AirHand::Says(S.Show.Groups(), S.Desk.MySideIndex(), Took);
	S.NoteAge = 0.0;
}

bool AAirBattle::NextMomentOn()
{
	return ClearHudOn() && FLandLive::RuleNow(TEXT("flyNextMoment"));
}

void AAirBattle::Watches(double Real, bool bIdle, bool bTouched)
{
	FAirBattleState& S = *State;
	const bool bQuiet = bIdle && FLandLive::RuleNow(TEXT("quietpass")) && S.bNextMoment && !S.bPassing && !S.bClose && S.LockKey < 0 && S.Moments.Quiet();
	if (S.QuietPass.Step(Real, bQuiet, S.Moments.OnlyFlak() ? ScreenRest::QuietPass::UnderFlak : ScreenRest::QuietPass::InTheAir, bTouched, !S.Moments.Quiet())) std::printf("the quiet passes by itself\n");
}

void AAirBattle::NextMoment()
{
	if (State->Moments.Quiet())
	{
		Done.push_back("on to the next thing that happens");
		return;
	}
	const int Id = State->Moments.Take(State->Show.Shown());
	Done.push_back("the eye to " + std::to_string(Id));
	if (Id >= 0) State->Watch = Id;
}

std::wstring FCommandLine::Given;
std::wstring FPaths::Content;
double FPlatformTime::Now = 100.0;
std::set<std::wstring> FLandLive::On;
std::map<std::string, std::map<std::uint32_t, double>> FSlateFontMeasure::Advances;

bool FSlateFontMeasure::Load(const char* File)
{
	std::ifstream In(File);
	std::string Font;
	std::uint32_t Letter = 0;
	double Wide = 0.0;
	while (In >> Font >> Letter >> Wide)
	{
		Advances[Font][Letter] = Wide;
	}
	return !Advances.empty();
}

FVector2D FSlateFontMeasure::Measure(const FString& Words, const FSlateFontInfo& Font, float Scale) const
{
	// (points to pixels as Slate's: 96 to the inch; each letter's advance to a whole pixel, up)
	const double Em = static_cast<double>(Font.Size) * 96.0 / 72.0 * static_cast<double>(Scale);
	const auto Table = Advances.find(Font.File());
	double Wide = 0.0;
	for (const wchar_t C : Words.S)
	{
		double Share = 0.6;
		if (Table != Advances.end())
		{
			const auto It = Table->second.find(static_cast<std::uint32_t>(C));
			Share = It == Table->second.end() ? 0.6 : It->second;
		}
		Wide += std::ceil(Share * Em - 0.05) + Font.LetterSpacing * Em / 1000.0;
	}
	return FVector2D(Wide, 1.2 * Em);
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::printf("usage: air_screen_look <battle.json> <widths> <out> key=value ...\n");
		return 2;
	}
	std::map<std::string, std::string> Asked;
	for (int K = 4; K < Argc; ++K)
	{
		const std::string One = Argv[K];
		const size_t Cut = One.find('=');
		Asked[One.substr(0, Cut)] = Cut == std::string::npos ? "" : One.substr(Cut + 1);
	}
	auto Num = [&](const char* Key, double Else) { return Asked.count(Key) ? std::atof(Asked[Key].c_str()) : Else; };
	auto Parts = [](const std::string& Of)
	{
		std::vector<std::string> Out;
		std::stringstream In(Of);
		for (std::string One; std::getline(In, One, ',');) { if (!One.empty()) Out.push_back(One); }
		return Out;
	};
	const char* Root = std::getenv("THEATER_ROOT");
	FPaths::Content = ShimWide(((Root ? std::string(Root) : std::string(".")) + "/Content").c_str());
	FSlateFontMeasure::Load(Argv[2]);
	for (const std::string& Row : Parts(Asked["rows"])) FLandLive::On.insert(ShimWide(Row.c_str()));

	auto State = std::make_unique<FAirBattleState>();
	FAirBattleState& S = *State;
	{
		std::ifstream In(Argv[1]);
		std::stringstream Whole;
		Whole << In.rdbuf();
		std::string Error;
		if (!AirFeed::ReadRecording(Whole.str(), S.Recording, Error) || S.Recording.Views.empty())
		{
			std::printf("%s: %s\n", Argv[1], Error.c_str());
			return 1;
		}
	}
	S.bReplay = !Asked.count("live");
	S.Board = S.Recording.Board;
	S.Show = AirShow::Show(S.Recording.Seed ? S.Recording.Seed : 238);
	AirFeed::Apply(S.Board, S.Show);
	S.Show.SetSmooth(true);
	S.Show.SetBombRun(FLandLive::RuleNow(TEXT("flyBombRun")));
	S.Show.SetShipStruck(FLandLive::RuleNow(TEXT("flyShipStruck")));
	S.Desk.SetLanded(S.Show.ShipStruck()); // (the words wait for what has been seen to come down, as the scene has it)
	S.Desk.SetRaidClock(FLandLive::RuleNow(TEXT("flyRaidClock")));
	S.Clock.SetRealPace(FLandLive::RuleNow(TEXT("airRealPace")));
	S.Desk.SetSecond(S.Clock.SecondS(S.Board.Scale));
	S.Desk.SetHomeWords(true);
	S.Desk.SetChanceBar(true);
	const std::string Me = Asked.count("me") ? Asked["me"] : S.Recording.Views.front().Head.Me;
	S.Desk.SetDefendRead(Me == "def");
	S.Desk.Begin(S.Board, Me);
	S.Card = S.Desk.CardOf(S.Recording.Card, &S.Recording.Views.front());
	S.bFollowKeep = S.bLockOn = true;
	S.bFirstOrders = FLandLive::RuleNow(TEXT("flyFirstOrders"));
	S.bNextMoment = FLandLive::RuleNow(TEXT("flyNextMoment"));
	S.bOrderWords = FLandLive::RuleNow(TEXT("flyOrderWords"));
	if (S.bOrderWords && Asked.count("ordered"))
	{
		S.Ordered = ShimWide(Asked["ordered"].c_str());
		S.OrderedAt = FPlatformTime::Seconds();
	}
	S.Watch = static_cast<int>(Num("watch", -1.0));

	// The battle flown to the time asked, one view in hand ahead of what is shown, at the clock's own paces.
	const double At = std::min(Num("at", 60.0), S.Recording.Views.back().Head.T);
	S.BattleT = S.Recording.Views.front().Head.T;
	const double Real = 1.0 / 30.0;
	while (S.BattleT < At - 1e-9)
	{
		S.Clock.bStrike = S.Show.StrikeOn(); // (AAirBattle::Tick: while bombs or torpedoes are still on their way it runs at his own pace)
		S.Clock.bLights = S.Desk.AtTheLights();
		const double Run = S.Clock.Step(Real, S.Desk.Head(), S.Board.Scale, S.ClockTag);
		S.BattleT = std::min(At, S.BattleT + std::max(Run, 1e-4));
		while (S.NextView < S.Recording.Views.size() && S.Recording.Views[S.NextView].Head.T <= S.BattleT + 1.0 + 1e-9)
		{
			const AirFeed::Frame& View = S.Recording.Views[S.NextView++];
			S.Show.Take(View.Head.T, View.Groups, View.Events, View.Ships, &View.Marks);
			S.Desk.Take(View);
		}
		S.Show.Advance(S.BattleT);
		S.Desk.Reach(S.Show.Shown());
		for (const AirShow::Fx& E : S.Show.Effects)
		{
			if (E.Kind == AirShow::FxKind::Dispatch)
			{
				S.Desk.Say(E.What, E.Text, E.Side, E.Key);
				S.Ledger.Told(E.What, E.Side, E.Key);
			}
		}
		S.Show.Effects.clear();
		S.Desk.Struck(S.Show.Marks(), S.Show.MarksCut());
		S.Desk.Landed(S.Show.Landed());
		S.Desk.Write(Real, S.Show.Groups(), S.ClockTag, S.Words);
		if (S.bNextMoment)
		{
			// (AAirBattle::CalmNow, for a battle that runs)
			const AirFeed::Top& Head = S.Desk.Head();
			const bool bFlown = FLandLive::RuleNow(TEXT("flyStraightIn")) && (Head.Contact >= 0.0 || S.Desk.AtTheLights()) && !Head.bWinding && !Head.bOver && !S.Show.StrikeOn();
			const AirFeed::NightNow::Flares *Red = Head.Night.Of(false), *Green = Head.Night.Of(true);
			const double Flares = AirMoments::FlaresIn(Red ? Red->At : -1.0, Green ? Green->At : -1.0, S.Show.Shown(), S.Board.Scale);
			AirMoments::Field Over{ S.Board.TargetX, S.Board.TargetY, S.Board.TargetR, S.Board.FlakR, S.Board.Scale, Flares };
			Over.Mark(S.Show.Markers());
			S.Moments.Read(AirMoments::Now(S.Show.Groups(), S.Show.Planes(), S.Desk.MySideIndex(), &Over), S.Show.Shown(), S.Watch);
			S.Moments.Rest(bFlown ? AirMoments::CalmFor(S.Show.Groups(), S.Show.Planes(), Over) : 0.0, AirMoments::UnderFlak(S.Show.Groups()), S.Show.Shown(), S.Board.Dark.bGiven, AirMoments::GreenNext(S.Show.Groups(), Flares), AirMoments::OnRun(S.Show.Groups(), S.Show.Planes(), Over));
		}
	}
	S.bOver = S.Desk.Head().bOver && S.Show.Shown() >= S.Desk.Head().T - 1e-6; // (AAirBattle::Tick; its card four seconds on)
	if (Asked.count("tag")) S.ClockTag = S.Words.ClockTag = Asked["tag"];
	S.Clock.Speed = Num("speed", 1.0);
	if (S.bFirstOrders && Asked.count("word")) S.First.Give();
	if (S.bFirstOrders && Asked.count("lasttime")) S.First.AsLastTime();
	S.bTimeCut = Asked.count("cut") > 0;
	S.bStraightIn = S.bTimeCut && FLandLive::RuleNow(TEXT("flyStraightIn"));
	S.Cut.SetStraight(S.bStraightIn);
	S.bFlying = Asked.count("film") > 0;
	S.FlyBars = S.bFlying ? 1.0 : 0.0;
	for (double T = 0.0; S.bTimeCut && T < Num("cut", 0.0); T += Real) S.Cut.Step(Real, Real / S.Board.Scale, 1.0, false, Real, S.Board.Scale);
	for (double T = 0.0; S.bTimeCut && T < Num("lift", 0.0); T += Real) S.Cut.Step(Real / S.Board.Scale, Real / S.Board.Scale, 0.0, false, Real, S.Board.Scale);
	S.Question = static_cast<int>(Num("ask", 0.0));
	S.bCard = Asked.count("card") > 0;
	// (AAirBattle::TipFor; gave=<order>;<order>: what he ordered, in the rules' own words, with the fight on)
	if (S.bFirstOrders) S.Ledger.FilmAsked();
	{
		std::stringstream Gave(Asked["gave"]);
		for (std::string One; std::getline(Gave, One, ';');) S.Ledger.Took(One, true);
	}
	if (S.bCard && S.bOrderWords) S.NextTime = AirNextTime::Tip(AirNextTime::DayOf(S.Card, S.Words.Tags, S.Desk.MySideIndex(), FLandLive::RuleNow(TEXT("flySendEscort")), S.Desk.Board().bNight, S.Desk.Head().Contact >= 0.0, S.Desk.Head().Night, S.Desk.Head().Ratio), S.Ledger);
	S.Note = Asked["note"];
	if (Asked["hand"].rfind("ids:", 0) == 0)
	{
		for (const std::string& Id : Parts(Asked["hand"].substr(4))) S.Hand.push_back(std::atoi(Id.c_str()));
	}
	else
	{
		const int Most = static_cast<int>(Num("hand", 0.0));
		for (const AirDesk::Tag& T : S.Words.Tags)
		{
			if (T.bMine && !T.bGone && static_cast<int>(S.Hand.size()) < Most) S.Hand.push_back(T.Id);
		}
	}

	// The strategy camera as AAirBattle::AimEye has it, plainly: on the group in hand, else the fight, else his bombers;
	// the close view behind the first aircraft of the squadron ridden.
	const double Scale = Num("scale", 2.07);
	const FVector2D Size(Num("w", 1393.0), Num("h", 863.0));
	S.ViewportPixels = Size * Scale;
	std::vector<int> Picked;
	for (const auto& Pair : S.Show.Groups())
	{
		const bool bInHand = std::find(S.Hand.begin(), S.Hand.end(), Pair.first) != S.Hand.end();
		if (S.Hand.empty() ? Pair.second.Doing == AirShow::Act::Fight : bInHand) Picked.push_back(Pair.first);
	}
	if (Picked.empty())
	{
		for (const auto& Pair : S.Show.Groups())
		{
			if (Pair.second.Side == S.Desk.MySideIndex() && !Pair.second.bFighter) Picked.push_back(Pair.first);
		}
	}
	AirShow::Vec Focus(S.Board.TargetX, S.Board.TargetY, 3000.0);
	int Anchor = -1;
	AirDesk::CrowdOf(S.Show.Planes(), Picked, 1200.0, Anchor, Focus);
	double Yaw = Num("yaw", 200.0), Pitch = Num("pitch", -12.0), Away = Num("away", 1500.0);
	if (Asked.count("close"))
	{
		S.bClose = true;
		const int Group = !S.Hand.empty() ? S.Hand.front() : Picked.empty() ? -1 : Picked.front();
		S.RideGroup = S.Hand.empty() ? -1 : Group;
		S.Subject.Plane = AirDesk::RideStep(S.Show.Planes(), Group, -1, 0);
		for (const AirShow::PlaneOut& P : S.Show.Planes())
		{
			if (P.Key == S.Subject.Plane)
			{
				Focus = P.At;
				Yaw = P.Heading;
				Pitch = -14.0;
				Away = P.Span * 1.9;
			}
		}
	}
	const double Rad = UE_DOUBLE_PI / 180.0;
	if (const AirShow::Ship* Her = AirShipStay::ShipOf(S.Show, AirShipStay::KeyOf(static_cast<int>(Num("ship", -1.0)))))
	{
		S.LockKey = AirShipStay::KeyOf(Her->Id);
		S.LockLabel = AirShipStay::Words(*Her, S.Desk.ShipSeen(Her->Id), " \xC2\xB7 ");
		Focus = Her->At;
		Yaw = Num("yaw", Her->Face / Rad + 60.0);
		Pitch = Num("pitch", -13.0);
		Away = Num("away", AirShipStay::Arm(*Her));
	}
	const AirShow::Vec Ahead(std::sin(Yaw * Rad) * std::cos(Pitch * Rad), std::cos(Yaw * Rad) * std::cos(Pitch * Rad), std::sin(Pitch * Rad));
	const AirShow::Vec Right(std::cos(Yaw * Rad), -std::sin(Yaw * Rad), 0.0);
	const AirShow::Vec Up(-std::sin(Yaw * Rad) * std::sin(Pitch * Rad), -std::cos(Yaw * Rad) * std::sin(Pitch * Rad), std::cos(Pitch * Rad));
	const AirShow::Vec Eye = Focus - Ahead * Away;
	const double Focal = S.ViewportPixels.X * 0.5 / std::tan((S.bClose ? 62.0 : 55.0) * 0.5 * Rad);
	auto Pixel = [&](const AirShow::Vec& P, FVector2D& Out)
	{
		const AirShow::Vec D = P - Eye;
		const double Deep = D.Dot(Ahead);
		if (Deep < 1.0) return false;
		Out = FVector2D(S.ViewportPixels.X * 0.5 + Focal * D.Dot(Right) / Deep, S.ViewportPixels.Y * 0.5 - Focal * D.Dot(Up) / Deep);
		return true;
	};
	for (const AirDesk::Tag& T : S.Words.Tags)
	{
		AirShow::Vec Middle;
		double Face = 0.0;
		FVector2D On;
		if (!T.bGone && S.Show.Middle(T.Id, Middle, Face) && Pixel(Middle + AirShow::Vec(0.0, 0.0, 80.0), On)
			&& On.X >= 0.0 && On.Y >= 0.0 && On.X <= S.ViewportPixels.X && On.Y <= S.ViewportPixels.Y)
		{
			S.TagAt[T.Id] = On;
		}
	}
	AAirBattle Scene;
	AAirBattle::ShimClearHud = FLandLive::RuleNow(TEXT("flyClearHud"));
	Scene.State = &S;
	Scene.EyeX = Eye.X;
	Scene.EyeY = Eye.Y;
	Scene.EyeWay = Yaw;
	if (S.LockKey >= 0)
	{
		Pixel(Focus, S.LockLabelAt);
	}
	if (const AirShow::Ship* Under = AirShipStay::ShipOf(S.Show, AirShipStay::KeyOf(static_cast<int>(Num("over", -1.0)))))
	{
		Scene.OverShip = FString(UTF8_TO_TCHAR(AirShipStay::Words(*Under, S.Desk.ShipSeen(Under->Id), ", ").c_str())) + TEXT(". Click to stay with her.");
	}

	SAirBattleScreen Screen;
	SAirBattleScreen::FArguments Args;
	Args._Battle = &Scene;
	Screen.Construct(Args);
	FGeometry Geometry;
	Geometry.Size = Size;
	Geometry.Scale = static_cast<float>(Scale);
	FSlateWindowElementList Drawn;
	Screen.OnPaint(FPaintArgs(), Geometry, FSlateRect(), Drawn, 0, FWidgetStyle(), true);
	// (the frames of a while in which nothing new is asked of the screen)
	auto Sit = [&](double Seconds)
	{
		for (double T = 0.0; T < Seconds; T += 0.02)
		{
			FPlatformTime::Now += 0.02;
			Screen.Tick(Geometry, FPlatformTime::Now, 0.02f);
		}
		Screen.OnPaint(FPaintArgs(), Geometry, FSlateRect(), Drawn, 0, FWidgetStyle(), true);
	};
	Sit(Num("rest", 0.0));
	if (Asked.count("x"))
	{
		FPointerEvent Move;
		Move.At = FVector2D(Num("x", 0.0), Num("y", 0.0)) * Scale;
		Screen.OnMouseMove(Geometry, Move);
		FPlatformTime::Now += Asked.count("over") ? 1.0 : 0.0;
	}
	for (const char* const Kind : { "click", "right" })
	{
		if (!Asked.count(Kind)) continue;
		const std::vector<std::string> Where = Parts(Asked[Kind]);
		FPointerEvent Press; // (click alone: where the pointer is)
		Press.At = FVector2D(Where.size() > 1 ? std::atof(Where[0].c_str()) : Num("x", 0.0), Where.size() > 1 ? std::atof(Where[1].c_str()) : Num("y", 0.0)) * Scale;
		Press.Button = Kind[0] == 'c' ? EKeys::LeftMouseButton : EKeys::RightMouseButton;
		Screen.OnMouseButtonDown(Geometry, Press);
		Screen.OnMouseButtonUp(Geometry, Press);
	}
	for (const std::string& Key : Parts(Asked["press"]))
	{
		FKeyEvent Event;
		static const std::map<std::string, FKey> Keys = { { "m", EKeys::M }, { "0", EKeys::Zero }, { "1", EKeys::One }, { "2", EKeys::Two }, { "3", EKeys::Three }, { "enter", EKeys::Enter }, { "space", EKeys::SpaceBar }, { "minus", EKeys::Hyphen },
			{ "plus", EKeys::Equals }, { "esc", EKeys::Escape }, { "tab", EKeys::Tab }, { "c", EKeys::C }, { "h", EKeys::H }, { "r", EKeys::R }, { "j", EKeys::J }, { "left", EKeys::Left },
			{ "l", EKeys::L }, { "b", EKeys::B }, { "g", EKeys::G }, { "t", EKeys::T }, { "f", EKeys::F }, { "w", EKeys::W }, { "a", EKeys::A }, { "right", EKeys::Right }, { "up", EKeys::Up }, { "u", EKeys::U }, { "n", EKeys::N } };
		const auto It = Keys.find(Key);
		if (It == Keys.end()) { std::fprintf(stderr, "no key called %s\n", Key.c_str()); return 1; }
		Event.Key = It->second;
		Screen.OnKeyDown(Geometry, Event);
	}
	Sit(Num("then", 0.0));
	if (Asked.count("rest")) std::printf("the pointer: %s\n", Screen.OnCursorQuery(Geometry, FPointerEvent()).bNone ? "gone" : "there");
	// (paints=<n>: painted n times over, to time a paint: the difference between two runs, by the paints between them)
	for (int K = static_cast<int>(Num("paints", 1.0)); K > 0; --K)
	{
		Drawn.All.clear();
		Screen.OnPaint(FPaintArgs(), Geometry, FSlateRect(), Drawn, 0, FWidgetStyle(), true);
	}
	for (const std::string& Did : Scene.Done) std::printf("does: %s\n", Did.c_str());

	std::ofstream Out(Argv[3]);
	Out << "size " << Size.X << ' ' << Size.Y << ' ' << Yaw << ' ' << Pitch << ' ' << Focal / Scale << ' ' << (S.Board.bNight ? 1 : 0) << '\n';
	for (const AirShow::PlaneOut& P : S.Show.Planes())
	{
		if (!P.bShown) continue;
		const AirShow::Vec Nose(std::sin(P.Heading * Rad), std::cos(P.Heading * Rad), 0.0), Wing(std::cos(P.Heading * Rad) * std::cos(P.Bank * Rad), -std::sin(P.Heading * Rad) * std::cos(P.Bank * Rad), -std::sin(P.Bank * Rad));
		const double Half = P.Span * 0.5, Long = P.Span * (P.bFighter ? 0.42 : 0.36);
		const AirShow::Vec Points[] = { P.At + Nose * Long, P.At - Nose * Long, P.At + Wing * Half + Nose * (Long * 0.2), P.At - Wing * Half + Nose * (Long * 0.2), P.At - Nose * Long + AirShow::Vec(0.0, 0.0, P.Span * 0.16) };
		FVector2D On[5];
		bool bSeen = true;
		for (int K = 0; K < 5; ++K) bSeen = Pixel(Points[K], On[K]) && bSeen;
		if (!bSeen) continue;
		Out << "p " << P.Side << ' ' << (P.bFighter ? 1 : 0) << ' ' << (P.bFalling ? 1 : 0);
		for (const FVector2D& One : On) Out << ' ' << One.X / Scale << ' ' << One.Y / Scale;
		Out << '\n';
	}
	std::stable_sort(Drawn.All.begin(), Drawn.All.end(), [](const auto& A, const auto& B) { return A.Layer < B.Layer; });
	for (const FSlateWindowElementList::FOne& E : Drawn.All)
	{
		const FColor C = E.Ink.ToFColor(true);
		Out << E.Kind << ' ' << E.Layer << ' ' << int(C.R) << ' ' << int(C.G) << ' ' << int(C.B) << ' ' << std::clamp(E.Ink.A, 0.0f, 1.0f);
		if (E.Kind == 'l')
		{
			Out << ' ' << E.Thick;
			for (const FVector2D& P : E.Points) Out << ' ' << P.X << ' ' << P.Y;
		}
		else
		{
			Out << ' ' << E.At.X << ' ' << E.At.Y << ' ' << E.At.W << ' ' << E.At.H;
			if (E.Kind == 't') Out << ' ' << E.Font << ' ' << E.Size << ' ' << E.Spacing << '\t' << E.Words;
			else if (!E.Picture.empty()) Out << ' ' << E.Picture;
		}
		Out << '\n';
	}
	// Words that run off the screen, and words of the foot that run over one another (each word's own box).
	struct FWord { double L, T, R, B; std::string Text; int Layer; };
	std::vector<FWord> Said;
	for (const FSlateWindowElementList::FOne& E : Drawn.All)
	{
		if (E.Kind != 't' || E.Words.empty() || E.Ink.A < 0.05f) continue;
		FString Text1 = UTF8_TO_TCHAR(E.Words.c_str());
		double Em = E.Size * 96.0 / 72.0 * Scale, Wd = 0.0;
		const auto Table = FSlateFontMeasure::Advances.find(E.Font);
		for (const wchar_t C : Text1.S)
		{
			double Share = 0.6;
			if (Table != FSlateFontMeasure::Advances.end() && Table->second.count(static_cast<std::uint32_t>(C))) Share = Table->second.at(static_cast<std::uint32_t>(C));
			Wd += std::ceil(Share * Em - 0.05) + E.Spacing * Em / 1000.0;
		}
		Said.push_back({ E.At.X, E.At.Y + 0.2 * Em / Scale, E.At.X + Wd / Scale, E.At.Y + 1.0 * Em / Scale, E.Words, E.Layer });
	}
	int Off = 0, Over = 0;
	for (size_t A = 0; A < Said.size(); ++A)
	{
		if (Said[A].L < -0.5 || Said[A].R > Size.X + 0.5 || Said[A].B > Size.Y + 0.5)
		{
			++Off;
			std::printf("off the screen: %s\n", Said[A].Text.c_str());
		}
		for (size_t B = A + 1; B < Said.size(); ++B)
		{
			if (Said[A].Layer == Said[B].Layer && Said[A].L < Said[B].R - 1.0 && Said[B].L < Said[A].R - 1.0 && Said[A].T < Said[B].B - 1.0 && Said[B].T < Said[A].B - 1.0)
			{
				++Over;
				std::printf("over one another: \"%s\" and \"%s\"\n", Said[A].Text.c_str(), Said[B].Text.c_str());
			}
		}
	}
	std::printf("%zu pieces drawn at %.0f s of %s; %d off the screen, %d over one another\n", Drawn.All.size(), At, S.Recording.Key.c_str(), Off, Over);
	return 0;
}
