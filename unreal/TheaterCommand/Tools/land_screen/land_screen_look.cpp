// The general's battle screen drawn in the cloud by its own code: a live battle's deltas (Tools/land_live/deltas.ts) read
// to a battle time as the game reads them, the clipboard, the desk's words and the general's own view made as the game
// makes them, SLandBattleScreen::OnPaint asked to paint (compiled as it stands, over the stand-in in shim/), and what it
// would hand to Slate written to a file for picture.py. The field behind is a plain drawing: only the screen is the
// game's. The last lines printed say where the screen's own buttons run over one another or off the screen.
// Usage: land_screen_look <battle folder> <widths> <out.txt> key=value ...
//   at=<battle seconds>, w=, h=, rules=<row,row>, hand=<how many units of his in hand>, x=, y= (the pointer), up=<metres>,
//   ties=<key>:<block>.<block>/<key>:<block> (those blocks tied to that number key, his hand left as it was),
//   press=<key,key: letters, or words as "enter">, speed=, words=<note>, woods (a wood on his ground in the setup;
//   woods=late: known only from the second frame on), paints=<frames of a twentieth of a second, 40>, would=<the words at
//   the pointer, laid at x, y>, tip=<0 to 6, 7 with the rule nextmoment: a new general's staff note of that number up; its
//   own, 5, wants quiet=1 too>,
//   film=1 (the film over his battle), replay=<real seconds> (the after card's replay map that far on),
//   pass=<real seconds> (N pressed at the time shown, that far into the skip; the rules fight on ahead of it),
//   quick=<battle seconds> (with pass: the quick way, the rule quickpass; the scout back after 0.3 s, the next moment there),
//   quiet=1 (as if nothing had been happening for a while), odds="costly 1.8 3 1" (the rule odds: the rules' note on what an attack would
//   cost, at x, y; on an enemy's tag there, on its card), opening="1 60 75 3 9 4 flank even" (the rule opening: the rules' note on an opening, up at the time
//   shown, and its way on the ground), attacks=<n> and against=<k> of them (the rule nexttime, with over: the attacks he sent in, and
//   those where his pointer said COSTLY), away=<0 to 1> (the battle's first shot filmed, his screen so far
//   away; taken: and he has pressed something), click=<x,y>, wheel=<notches> (after the keys; "does:" lines tell what each
//   of them reached), rest=<real seconds> (the rule stepback: he has touched nothing for so long; the keys, the click and
//   the wheel come after it; with the rule quietpass the plate of the key N counts too), keepup=1 (the rule keepup: his view keeps up with the fighting)

#include "Battle/LandBattle.h"
#include "Battle/LandBattleScreen.h"
#include "Battle/LandBattleState.h"
#include "Battle/LandJson.h"
#include "Battle/LandLive.h"

#include <fstream>
#include <sstream>

std::wstring FCommandLine::Given;
std::wstring FPaths::Content;
double FPlatformTime::Now = 100.0;
std::set<std::wstring> FLandLive::On;
std::map<std::string, std::map<std::uint32_t, double>> FSlateFontMeasure::Advances;

// (Where the battle's state can hold the soldiers' files read ahead, Battle/LandSoldiers.h of 25 December 2026: the
// screen never asks for them, and here there are none; the state only has to be able to let go of what it does not hold.)
#if __has_include("Battle/LandSoldiers.h")
struct LandSoldiers::FAhead::FOne {};
LandSoldiers::FAhead::~FAhead() = default;
#endif

void ALandBattle::GeneralDo(const FString& Word)
{
	Done.push_back(ShimNarrow(Word.S));
	State->bScreenTaken = State->bScreenTaken || Done.back() == "takeview"; // (as the scene does)
	// (a corps' plate clicked, the row corpsnames: all under it in hand, as the scene does)
	const bool bMore = Done.back().rfind("takemore:", 0) == 0;
	if (bMore || Done.back().rfind("take:", 0) == 0)
	{
		std::vector<int> Taken;
		std::stringstream In(Done.back().substr(bMore ? 9 : 5));
		for (std::string One; std::getline(In, One, ',');) { if (!One.empty()) Taken.push_back(std::atoi(One.c_str())); }
		State->General.Clipboard.Choose(Taken, bMore);
	}
}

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
		std::printf("usage: land_screen_look <battle folder> <widths> <out> key=value ...\n");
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
	auto List = [&](const char* Key)
	{
		std::vector<std::string> Out;
		std::stringstream In(Asked[Key]);
		for (std::string One; std::getline(In, One, ',');) { if (!One.empty()) Out.push_back(One); }
		return Out;
	};
	const char* Root = std::getenv("THEATER_ROOT");
	FPaths::Content = ShimWide(((Root ? std::string(Root) : std::string(".")) + "/Content").c_str());
	FCommandLine::Given = ShimWide(Asked.count("line") ? Asked["line"].c_str() : "-TheaterLandTrial=tagroom");
	FSlateFontMeasure::Load(Argv[2]);
	for (const std::string& Row : List("rules")) FLandLive::On.insert(ShimWide(Row.c_str()));

	auto State = std::make_unique<FLandBattleState>();
	FLandBattleState& S = *State;
	std::string Header, Error;
	const std::string Folder = Argv[1];
	if (!LandJson::ReadFile(Folder + "/header.json", Header) || !LandFeed::ReadRecording(Header, S.Rec, Error))
	{
		std::printf("%s: %s\n", Folder.c_str(), Error.c_str());
		return 1;
	}
	const double At = Num("at", 0.0);
	{
		std::ifstream In(Folder + "/deltas.jsonl");
		std::string Line;
		LandFeed::Grown Grown;
		// (a little past the time shown, as the rules run ahead of the screen)
		while (S.Rec.Fought < At + 3.0 && std::getline(In, Line))
		{
			if (!Line.empty() && !LandFeed::AppendDelta(Line, S.Rec, Grown, Error))
			{
				std::printf("delta: %s\n", Error.c_str());
				return 1;
			}
		}
	}
	// (the moments, the row nextmoment: what the screen offers now, or the skip begun here and played on)
	const bool bMoments = FLandLive::RuleNow(TEXT("nextmoment")) && !S.Rec.bSetup;
	double Shown = At;
	// (how each of his fights is going, the row fares: read as the scene reads it)
	const bool bFares = FLandLive::RuleNow(TEXT("fares")) && !S.Rec.bSetup;
	if (bFares)
	{
		S.Fares.Read(S.Rec);
	}
	if (bMoments)
	{
		S.Moments.Read(S.Rec);
		if (Asked.count("pass"))
		{
			std::ifstream In(Folder + "/deltas.jsonl");
			std::string Line;
			LandFeed::Grown Grown;
			LandFeed::Recording Ahead;
			LandFeed::ReadRecording(Header, Ahead, Error);
			S.Pass.Start(At, Asked.count("quick") > 0);
			for (double Real = 0.0; Real < Num("pass", 0.0) && S.Pass.IsOn(); Real += 1.0 / 30.0)
			{
				if (Real >= 0.3 && S.Pass.WantsScout()) S.Pass.Goal(Num("quick", 0.0));
				while (Ahead.Fought < Shown + S.Pass.AheadOf(Shown) && std::getline(In, Line) && LandFeed::AppendDelta(Line, Ahead, Grown, Error)) {}
				S.Moments.Read(Ahead);
				Shown = S.Pass.Step(1.0 / 30.0, Shown, Ahead, S.Moments).Battle;
			}
			S.Rec = Ahead;
			std::string Why;
			S.PassLaid = LandReplay::Build(S.Rec, S.PassMap, Why) ? 1 : -1;
			std::printf("pass: from %.1f s to %.1f s, the map at %.1f s, the cover %.2f, came to %d\n", At, Shown, S.Pass.MapAt(Shown), S.Pass.Cover(), S.Pass.CameTo());
		}
		else
		{
			if (bFares)
			{
				S.Fares.Tell(S.Moments, S.Rec, At);
			}
			S.MomentHere = S.Moments.Here(S.Rec, At);
			S.QuietFor = Asked.count("quiet") || S.Moments.IsQuiet(S.Rec, At) ? 10.0 : 0.0;
		}
	}
	ALandBattle Scene;
	Scene.bMoments = bMoments;
	Scene.State = &S;
	for (int Side = 0; Side < 2; ++Side) Scene.Cloth[Side].Name = "flag:" + S.Rec.Sides[Side].Nat;
	S.General.bOn = S.Rec.bLive && S.Rec.Me >= 0;
	S.General.bFilm = Asked.count("film") > 0;
	S.bFreeView = FLandLive::RuleNow(TEXT("freeview"));
	S.Battle = Shown;
	S.Real = 100.0;
	S.Speed = Num("speed", 1.0);
	S.SpeedNow = S.General.bOn && S.Rec.bSetup ? 0.0 : S.Speed;
	LandCommand::General& Clip = S.General.Clipboard;
	Clip.Begin(S.Rec);
	Clip.Update(S.Rec, At);
	std::vector<int> Mine;
	double X = 0.0, Y = 0.0;
	for (const LandCommand::Tag& T : Clip.Tags())
	{
		if (T.bMine && T.bOrderable) { Mine.push_back(T.Block); X += T.X; Y += T.Y; }
	}
	const size_t Hand = static_cast<size_t>(Num("hand", 0.0));
	if (Hand > 0) Clip.Choose(std::vector<int>(Mine.begin(), Mine.begin() + static_cast<std::ptrdiff_t>(std::min(Hand, Mine.size()))), false);
	if (Asked.count("tie")) Clip.Tie(1);
	// (ties=<key>:<block>.<block>/<key>:<block>...: those blocks tied to that number key, his hand left as it was)
	if (Asked.count("ties"))
	{
		const std::vector<int> Held = Clip.Chosen();
		std::stringstream Each(Asked["ties"]);
		for (std::string One; std::getline(Each, One, '/');)
		{
			const size_t Colon = One.find(':');
			if (Colon == std::string::npos) continue;
			std::vector<int> Blocks;
			std::stringstream Ids(One.substr(Colon + 1));
			for (std::string Id; std::getline(Ids, Id, '.');) if (!Id.empty()) Blocks.push_back(std::atoi(Id.c_str()));
			Clip.Choose(Blocks, false);
			Clip.Tie(std::atoi(One.substr(0, Colon).c_str()));
		}
		Clip.Choose(Held, false);
	}
	Clip.Update(S.Rec, At);
	S.Desk.Begin(S.Rec, S.Rec.Me == 1 ? 1 : 0);
	for (double T = std::max(0.0, At - 20.0); T < At; T += 0.25) S.Desk.Update(T, 0.25);
	S.Words = S.Desk.Update(At, 0.1);
	S.Note = Asked["note"];
	S.ScreenAway = Num("away", 0.0);
	S.bScreenTaken = Asked.count("taken") > 0;
	const bool bRests = Asked.count("rest") > 0 && FLandLive::RuleNow(TEXT("stepback"));
	Scene.bKeepUp = FLandLive::RuleNow(TEXT("keepup"));
	if (Asked.count("keepup") && Scene.bKeepUp) S.KeepUp.Begin(0.0, 0.0);

	const FVector2D Size(Num("w", 1441.0), Num("h", 893.0));
	const double Scale = 2.0;
	LandGeneralEye::Settings EyeSet;
	EyeSet.bLowByHand = EyeSet.bStopShort = S.bFreeView;
	LandEye::World Around;
	Around.Height = [&S](double Px, double Py) { return S.Rec.Ground.HeightAt(Px, Py); };
	S.EyeWorld = Around;
	const double Heads = Clip.Side() == 1 ? UE_DOUBLE_PI : 0.0;
	S.bGeneralEye = !Mine.empty() && S.GeneralEye.Begin(S.Rec, S.EyeWorld, LandPlay::Vec(X / static_cast<double>(Mine.size()), Y / static_cast<double>(Mine.size()), 0.0), Heads, Num("up", 250.0), EyeSet);
	if (Asked.count("hill"))
	{
		LandGeneralEye::Input In;
		In.bHillView = true;
		S.GeneralEye.Update(In, 0.016, At);
		In.bHillView = false;
		for (int K = 0; K < 400; ++K) S.GeneralEye.Update(In, 0.016, At);
	}
	const LandEye::Pose Pose = S.GeneralEye.Update(LandGeneralEye::Input(), 0.016, At);
	S.Pose = Pose;
	S.Pose.Card = -1;
	// (the pinhole: the pose's lens is the picture's height)
	const double Fx = Pose.Look.X - Pose.Eye.X, Fy = Pose.Look.Y - Pose.Eye.Y, Fz = Pose.Look.Z - Pose.Eye.Z, Fl = std::sqrt(Fx * Fx + Fy * Fy + Fz * Fz);
	const double Ax = Fx / Fl, Ay = Fy / Fl, Az = Fz / Fl, Rl = std::hypot(Ax, Ay), Rx = Ay / Rl, Ry = -Ax / Rl;
	const double Ux = Ry * Az, Uy = -Rx * Az, Uz = Rx * Ay - Ry * Ax;
	const double Sign = Uz < 0.0 ? -1.0 : 1.0, Focal = Size.Y * Scale * 0.5 / std::tan(Pose.Fov * 0.5 * UE_DOUBLE_PI / 180.0);
	auto Pixel = [&](double Px, double Py, double Lift, double& OutX, double& OutY)
	{
		const double Dx = Px - Pose.Eye.X, Dy = Py - Pose.Eye.Y, Dz = S.Rec.Ground.HeightAt(Px, Py) + Lift - Pose.Eye.Z;
		const double Deep = Dx * Ax + Dy * Ay + Dz * Az;
		if (Deep < 1.0) return false;
		OutX = Size.X * Scale * 0.5 + Focal * (Dx * Rx + Dy * Ry) / Deep;
		OutY = Size.Y * Scale * 0.5 - Focal * Sign * (Dx * Ux + Dy * Uy + Dz * Uz) / Deep;
		return true;
	};
	FLandGeneralShown& G = S.General;
	G.ViewW = Size.X * Scale;
	G.ViewH = Size.Y * Scale;
	for (const LandCommand::Tag& T : Clip.Tags())
	{
		if (T.Says == LandCommand::Chip::Gone || (!T.bMine && T.bHidden)) continue;
		FLandGeneralShown::Mark M;
		M.Block = T.Block;
		if (Pixel(T.X, T.Y, 0.0, M.FootX, M.FootY) && Pixel(T.X, T.Y, 14.0, M.X, M.Y)) G.Marks.push_back(M);
	}
	// (a wood on his ground in the setup step: the woods' own line of words, which ALandBattle asks for)
	const std::vector<std::pair<double, double>> Woods = { { 100.0, 100.0 }, { 140.0, 100.0 } };
	if (Asked.count("woods") && Asked["woods"] != "late")
	{
		G.WoodsField = Woods;
	}
	if (Asked.count("would"))
	{
		G.Would = Asked["would"];
		G.PointerX = Num("x", 600.0) * Scale;
		G.PointerY = Num("y", 300.0) * Scale;
	}
	// (what an attack would cost, by the pointer: the rules' own note, as "costly 1.8 3 1")
	if (Asked.count("odds"))
	{
		std::string Question;
		G.Would = "ATTACK";
		G.PointerX = Num("x", 600.0) * Scale;
		G.PointerY = Num("y", 300.0) * Scale;
		G.Odds.Ask({ 1 }, 2, 0.0, Question);
		G.Odds.Take(Question, Asked["odds"]);
	}
	// (an opening his chief of staff points out: the rules' own note, and the way from the one unit to the other)
	if (Asked.count("opening"))
	{
		Scene.bOpenings = FLandLive::RuleNow(TEXT("opening"));
		S.Opening.Take(Asked["opening"]);
		const LandOpening::Read* const Up = Scene.bOpenings ? S.Opening.Up(At) : nullptr;
		const LandCommand::Tag* const Unit = Up ? Clip.TagOf(Up->Unit) : nullptr;
		const LandCommand::Tag* const Foe = Up ? Clip.TagOf(Up->Target) : nullptr;
		if (Unit && Foe)
		{
			FLandGeneralShown::Route R;
			R.Block = Up->Unit;
			R.bAttack = R.bOpening = true;
			for (int K = 0; K <= 20; ++K)
			{
				double Px = 0.0, Py = 0.0;
				if (Pixel(Unit->X + (Foe->X - Unit->X) * K / 20.0, Unit->Y + (Foe->Y - Unit->Y) * K / 20.0, 0.6, Px, Py)) R.Points.push_back({ Px, Py });
			}
			G.Routes.push_back(R);
		}
	}
	if (FLandLive::RuleNow(TEXT("fieldmap")))
	{
		LandPlay::Vec Corner[4];
		if (LandGeneralEye::Seen(Pose, Size.X / Size.Y, 2.0 * std::hypot(S.Rec.Ground.W, S.Rec.Ground.H), Corner))
		{
			for (const LandPlay::Vec& C : Corner) { G.MapView.push_back(C.X); G.MapView.push_back(C.Y); }
		}
	}
	for (int K = 0; K < Num("attacks", 0.0); ++K)
	{
		const LandOdds::Read Said = { K < Num("against", 0.0) ? LandOdds::Word::Costly : LandOdds::Word::Good, 1.0, 0, 0 };
		G.Attacks.Took({ K }, 1000, &Said);
	}
	if (Asked.count("over"))
	{
		S.bOver = S.bCard = true;
		S.Words.bOver = true;
	}
	if (Asked.count("replay"))
	{
		std::string Why;
		S.bCard = true;
		S.ReplayLaid = LandReplay::Build(S.Rec, S.ReplayMap, Why) ? 1 : -1;
		S.Replay.Open();
		S.Replay.Tick(Num("replay", 0.0));
		Scene.bReplay = S.ReplayLaid > 0;
	}
	if (Asked.count("ask")) G.bAllBackAsk = true;
	// (ALL FALL BACK given in the recording: the button's own word for it, as the scene keeps it)
	for (const LandFeed::Event& E : S.Rec.Events) G.bAllBack = G.bAllBack || (E.What == "land:fallBack" && E.T <= At && LandFeed::SideOf(E.Side) == S.Rec.Me);
	if (Asked.count("broke")) { S.Rec.After = std::atoi(Asked["broke"].c_str()); S.Rec.AfterWinner = S.Rec.Me; S.AfterUp = S.Rec.After == 1 ? 1.0 : 0.0; }

	if (Asked.count("tip"))
	{
		// (the notes before it done, its words as the rows asked for have them, and its moment come)
		std::string Text, Why;
		FieldNotes::Words Tips;
		if (!LandJson::ReadFile((std::string(Root ? Root : ".") + "/Content/Data/Battle/field-notes.json").c_str(), Text) || !FieldNotes::ReadWords(Text, Tips, Why, List("rules")))
		{
			std::printf("tips: %s\n", Why.c_str());
			return 1;
		}
		FieldNotes::Book Known;
		for (size_t K = 0; K < Tips.Notes.size() && K < static_cast<size_t>(Num("tip", 0.0)); ++K) Known.MarkDone(Tips.Notes[K].Id);
		S.FieldDesk.Begin(Tips, Known, true);
		FieldNotes::Facts Facts;
		Facts.bGeneral = true;
		Facts.bDeploying = Clip.Deploying();
		Facts.bQuiet = Asked.count("quiet") > 0;
		Facts.Battle = At;
		for (int K = 0; K < 20; ++K)
		{
			Facts.Real = 90.0 + 0.5 * K;
			S.FieldDesk.Tick(Facts);
		}
	}

	SLandBattleScreen Screen;
	SLandBattleScreen::FArguments Args;
	Args._Battle = &Scene;
	Screen.Construct(Args);
	FGeometry Geometry;
	Geometry.Size = Size;
	Geometry.Scale = static_cast<float>(Scale);
	FSlateWindowElementList Drawn;
	Screen.OnPaint(FPaintArgs(), Geometry, FSlateRect(), Drawn, 0, FWidgetStyle(), true);
	// (what must not go with the rest, as the battle's own TickWatch asks it)
	const bool bUrgent = LandHudWords::AimAt(S.Rec, At, S.General.bAllBack, S.Words.BreakOwn, S.Words.BreakEnemy).IsUrgent();
	if (bRests)
	{
		for (double T = 0.0; T < Num("rest", 0.0); T += 0.02) S.Rest.Step(0.02, false, true, ScreenRest::Rest::After, bUrgent);
		// (the rule quietpass: the last seconds before the key N presses itself, as TickWatch counts them)
		for (double T = 0.0; FLandLive::RuleNow(TEXT("quietpass")) && T < Num("rest", 0.0); T += 0.02) S.QuietPass.Step(0.02, S.QuietFor > 0.0 && S.MomentHere < 0, ScreenRest::QuietPass::OnLand);
		Drawn.All.clear();
		Screen.OnPaint(FPaintArgs(), Geometry, FSlateRect(), Drawn, 0, FWidgetStyle(), true);
	}
	if (Asked.count("x"))
	{
		FPointerEvent Move;
		Move.At = FVector2D(Num("x", 0.0), Num("y", 0.0)) * Scale;
		Screen.OnMouseMove(Geometry, Move);
		// (what an attack would cost, asked of the enemy whose tag he points at: on its card; of nobody's: by the pointer)
		G.OddsFoe = Asked.count("odds") ? S.FieldHover : -1;
	}
	for (const std::string& Key : List("press"))
	{
		FKeyEvent Event;
		static const std::map<std::string, FKey> Keys = { { "m", EKeys::M }, { "1", EKeys::One }, { "enter", EKeys::Enter }, { "space", EKeys::SpaceBar }, { "minus", EKeys::Hyphen }, { "plus", EKeys::Equals }, { "u", EKeys::U }, { "p", EKeys::P }, { "slash", EKeys::Slash }, { "n", EKeys::N }, { "y", EKeys::Y }, { "o", EKeys::O }, { "w", EKeys::W }, { "esc", EKeys::Escape }, { "shift", EKeys::LeftShift } };
		// ("held:" before a key: its repeat, as while it is held down)
		Event.bRepeat = Key.rfind("held:", 0) == 0;
		const auto It = Keys.find(Event.bRepeat ? Key.substr(5) : Key);
		if (It != Keys.end()) { Event.Key = It->second; Screen.OnKeyDown(Geometry, Event); }
	}
	if (Asked.count("click"))
	{
		FPointerEvent Event;
		Event.Button = EKeys::LeftMouseButton;
		std::sscanf(Asked["click"].c_str(), "%lf,%lf", &Event.At.X, &Event.At.Y);
		Event.At = Event.At * Scale;
		Screen.OnMouseButtonDown(Geometry, Event);
		Screen.OnMouseButtonUp(Geometry, Event);
	}
	if (Asked.count("wheel"))
	{
		FPointerEvent Event;
		Event.Wheel = static_cast<float>(Num("wheel", 1.0));
		Screen.OnMouseWheel(Geometry, Event);
	}
	if (Asked.count("woods"))
	{
		G.WoodsField = Woods;
	}
	// (painted a few times over, as a name slides to its place)
	const int Paints = static_cast<int>(Num("paints", 40.0));
	for (int K = 0; K < Paints; ++K)
	{
		FPlatformTime::Now += 0.05;
		S.Real += 0.05;
		if (bRests) { S.Rest.Step(0.05, S.bRestTouched, true, ScreenRest::Rest::After, bUrgent); S.bRestTouched = false; }
		Drawn.All.clear();
		Screen.OnPaint(FPaintArgs(), Geometry, FSlateRect(), Drawn, 0, FWidgetStyle(), true);
	}
	for (const std::string& Did : Scene.Done) std::printf("does: %s\n", Did.c_str());
	std::printf("the shot taken: %s, the wheel's notches %.0f, his pan %.0f %.0f, at the edge %.0f %.0f\n", S.bScreenTaken ? "yes" : "no", S.GeneralIn.Zoom, S.GeneralIn.PanRight, S.GeneralIn.PanAhead,
		S.GeneralIn.EdgeRight, S.GeneralIn.EdgeAhead);

	if (bRests) std::printf("his screen has stepped aside: %.2f, the pointer %s\n", S.Rest.Away(), Screen.OnCursorQuery(Geometry, FPointerEvent()).bNone ? "gone" : "there");

	std::ofstream Out(Argv[3]);
	Out << "size " << Size.X << ' ' << Size.Y << '\n';
	Out << "eye " << Pose.Eye.X << ' ' << Pose.Eye.Y << ' ' << Pose.Eye.Z << ' ' << Ax << ' ' << Ay << ' ' << Az << ' ' << Focal / Scale << '\n';
	Out << "field " << S.Rec.Ground.W << ' ' << S.Rec.Ground.H << ' ' << S.Rec.Ground.Cols << ' ' << S.Rec.Ground.Rows << '\n';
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
	std::printf("%zu pieces drawn at %.0f s\n", Drawn.All.size(), At);
	return 0;
}
