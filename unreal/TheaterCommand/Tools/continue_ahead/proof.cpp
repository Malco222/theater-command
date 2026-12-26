// tc.Speed.ContinueAhead, for Tools/continue_ahead/run.sh: one sitting at the opening screen, as the game goes through
// it, on the game's own text. cut.py cuts out of Campaign/CampaignSession.cpp the saved war's reading (PeekChart, Load,
// ReadSaveChart, JsonQuote, ShipWarSwitches), everything the war told ahead is made of (BeginSaveAhead to
// DropSaveAhead) and what SettleOrder waits for; out of Campaign/CampaignGameMode.cpp FitsTable, FitsPeeked,
// ContinueCampaign, ReadSavedCampaign and ContinueAhead; out of Campaign/CampaignPlayerController.cpp the lines of its
// tick that ask for it. The start of the rules is the game's own too (Tools/rules_ahead/cut.py: Prepare and
// PrepareWith), and all of it is compiled here with the game's own Rules/RulesHost.cpp and LaunchAhead.cpp on the
// stand-ins of Tools/rules_ahead/shim and more_stand_ins.h. Built with -DBEFORE it is the game as it was before the
// switch: PeekChart, Load, FitsTable and ContinueCampaign cut out of the sources as git has them, and nothing told ahead.
//
// What stands in for the rest of the game: the session and the game mode themselves (the members those pieces use),
// the controller (its opening screen is four yes-or-noes), the picture of the war (its date and who is led, and the
// whole text the rules gave, which the proof sets against another's), the two things told after a war is read
// (teamFire, subSceneOn: told as the game tells them, with fixed words), and a new war's beginning (what Begin does to
// what is kept, then TC.start).
//
// One sitting is one run; everything about it comes by the environment:
//   GAME, REPO, LINE, HELD, WISH, HASWHOLE, LAYS     the launch, as Tools/rules_ahead/session_proof.cpp has them
//   SAVE          the saved campaign's file (CONTINUE's)
//   SHIP          the release 2 ship list's campaign rules, as Release2Ship::WarSwitchesJson gives them: ["a","b"]
//   STEPS=1       a run of steps;  PICTURES=1  a run that takes pictures
//   FRAME_MS      how long a frame takes (as it comes: 4)
//   PLAY          what happens, frame by frame: "0:show;2:nations;60:continue". At a frame, in the order written:
//                   show            the opening screen comes up: the rules are asked its questions (starts, peek,
//                                   notebook), and the countries that can be led are still being worked out. Where
//                                   SAVE is no file, the screen offers no CONTINUE
//                   nations         those are in (grand): the screen stands idle
//                   idle            the screen is looked at, frame after frame, until the rules have nothing left
//                                   to do (no thread of the session's at work for ten frames)
//                   reading         looked at until the rules have been given the war itself to read (or, where
//                                   they never are, as idle)
//                   wardue          a war is being begun under the opening's plate (the controller's WarDue)
//                   continue        CONTINUE is pressed
//                   new             a new war is begun instead (Germany, September 1939)
//                   tell=f|[args]   the game tells the rules something else
//                   peek=<file>     the game asks which map another saved war was saved on;  peeksame: this one
//                   restore=<file>  a saved war is laid by its text (the playtester's click-through)
//                   rewrite=<file>  the saved campaign's file is written over with another war
//                   answering=N     the rules are answering an order for N frames
//                   kill            the rules' helper is ended by someone else
//   ASK           what is asked of the rules after it: "save;view"
//   ANSWERS       a file for the picture the game took and for those answers
// It prints one line: whether the war was continued and why not, how long CONTINUE stood, how long the reading and
// the waiting for the rules took, what the host counts as told, threads begun, and the helper's process id.
#include "more_stand_ins.h"
#include "Campaign/TheaterSpeed.h"
#include "LaunchAhead.h"
#include "Rules/RulesHost.h"
#include <csignal>
#include <fstream>
#include <unistd.h>

#define UE_BUILD_SHIPPING 0

std::atomic<int32> GThreadsBegun{ 0 }, GThreadsRunning{ 0 };
std::map<std::string, double> GJobSeconds;

// ---- JSON, as much as is asked: the whole text must be one value and that value an object
namespace
{
	struct FScan
	{
		const std::string& S;
		size_t At = 0;
		void Space() { while (At < S.size() && (S[At] == ' ' || S[At] == '\t' || S[At] == '\n' || S[At] == '\r')) { ++At; } }
		bool Word(const char* W) { const size_t N = std::strlen(W); if (S.compare(At, N, W) != 0) { return false; } At += N; return true; }
		bool String(std::string* Out)
		{
			if (At >= S.size() || S[At] != '"') { return false; }
			for (++At; At < S.size(); ++At)
			{
				const char C = S[At];
				if (C == '"') { ++At; return true; }
				if (C != '\\') { if (Out) { Out->push_back(C); } continue; }
				if (++At >= S.size()) { return false; }
				const char E = S[At];
				if (E == 'u')
				{
					if (At + 4 >= S.size()) { return false; }
					const unsigned long Code = std::strtoul(S.substr(At + 1, 4).c_str(), nullptr, 16);
					At += 4;
					if (Out) { Out->push_back(Code < 128 ? static_cast<char>(Code) : '?'); }
				}
				else if (Out) { Out->push_back(E == 'n' ? '\n' : E == 't' ? '\t' : E == 'r' ? '\r' : E == 'b' ? '\b' : E == 'f' ? '\f' : E); }
			}
			return false;
		}
		bool Value(FJsonObject* Top)
		{
			Space();
			if (At >= S.size()) { return false; }
			const char C = S[At];
			if (C == '"') { return String(nullptr); }
			if (C == '{')
			{
				++At; Space();
				if (At < S.size() && S[At] == '}') { ++At; return true; }
				for (;;)
				{
					std::string Key, Text;
					Space();
					if (!String(&Key)) { return false; }
					Space();
					if (At >= S.size() || S[At] != ':') { return false; }
					++At; Space();
					if (Top && At < S.size() && S[At] == '"') { if (!String(&Text)) { return false; } Top->Strings[Key] = Text; }
					else if (Top && S.compare(At, 4, "true") == 0) { At += 4; Top->Bools[Key] = true; }
					else if (Top && S.compare(At, 5, "false") == 0) { At += 5; Top->Bools[Key] = false; }
					else if (!Value(nullptr)) { return false; }
					Space();
					if (At < S.size() && S[At] == ',') { ++At; continue; }
					if (At < S.size() && S[At] == '}') { ++At; return true; }
					return false;
				}
			}
			if (C == '[')
			{
				++At; Space();
				if (At < S.size() && S[At] == ']') { ++At; return true; }
				for (;;)
				{
					if (!Value(nullptr)) { return false; }
					Space();
					if (At < S.size() && S[At] == ',') { ++At; continue; }
					if (At < S.size() && S[At] == ']') { ++At; return true; }
					return false;
				}
			}
			if (Word("true") || Word("false") || Word("null")) { return true; }
			const size_t From = At;
			while (At < S.size() && (std::isdigit(static_cast<unsigned char>(S[At])) || S[At] == '-' || S[At] == '+' || S[At] == '.' || S[At] == 'e' || S[At] == 'E')) { ++At; }
			return At > From;
		}
	};
}

bool FJsonSerializer::Deserialize(const FJsonReader& Reader, TSharedPtr<FJsonObject>& Out)
{
	const std::string& Text = Reader.Text->S;
	FScan Scan{ Text };
	Scan.Space();
	if (Scan.At >= Text.size() || Text[Scan.At] != '{')
	{
		return false; // (null, a list, a word: no object)
	}
	std::shared_ptr<FJsonObject> Made = std::make_shared<FJsonObject>();
	if (!Scan.Value(Made.get()))
	{
		return false;
	}
	Scan.Space();
	if (Scan.At != Text.size())
	{
		return false;
	}
	Made->Whole = Text;
	Out = TSharedPtr<FJsonObject>(Made);
	return true;
}

#include "cut_chart_choice.inc"
#include "cut_save_chart.inc"

namespace
{
	FChartChoice GChart;
	bool GHasWholeChart = false, GPictureRun = false;
	std::string GRepo, GNotebook = "{}", GSaveFile, GShip = "[]", GViewTaken;
	int32 GAnswering = 0, GViewsChanged = 0;
	[[maybe_unused]] FChartChoice& TheChart() { return GChart; }

	// The four Prepare looks up by name, as the game has them, 0 as they come here.
	TAutoConsoleVariable<int32> CVarHomeFront(TEXT("tc.UI.HomeFront"), 0, TEXT(""));
	TAutoConsoleVariable<int32> CVarBuildDoor(TEXT("tc.UI.BuildDoor"), 0, TEXT(""));
	TAutoConsoleVariable<int32> CVarHoldOrder(TEXT("tc.UI.HoldOrder"), 0, TEXT(""));
	TAutoConsoleVariable<int32> CVarWorldMoves(TEXT("tc.UI.WorldMoves"), 0, TEXT(""));
}

namespace TheaterSpeed
{
	bool PictureRun() { return GPictureRun; }
}
namespace Release2Ship
{
	FString WarSwitchesJson() { return FString(GShip); }
}

class FCampaignMapData
{
public:
	static const FChartChoice& ChartChoice() { return GChart; }
	static FChartChoice ChartForeseen();
	static bool HasWholeChart() { return GHasWholeChart; }
	static FString ResolveDataFile(const TCHAR* Name, const TCHAR* Folder) { return FPaths::Combine(FString(GRepo), FString(Folder), FString(Name)); }
};

/** The picture of the war, as much as the reading's own log line asks. */
struct FCampaignView
{
	FString Date, Human;
};

class FCampaignSession
{
public:
	~FCampaignSession();
	bool Prepare(FString& OutError);
	static void BeginRulesAhead();
	static void DropRulesAhead();
	FSaveChart PeekChart(const FString& SaveText);
	bool Load(const FString& SaveText);
#ifndef BEFORE
#include "cut_session_public.inc"
#endif
	bool IsRunning() const { return bRunning; }
	/** (The game's: an order is being answered on the rules' thread, or its answer waits to be taken. Here: the sitting says so.) */
	bool IsAnswering() const { return GAnswering > 0; }
	/** A new war, in what Begin does to the saved war told ahead and to the rules (cut.py holds the game's Begin to the same two lines). */
	bool BeginNew(const FString& Arguments);

	TUniquePtr<FRulesHost> Host;
	bool bReady = false, bRunning = false, bNoScrambleMode = false, bNoSeaMode = false, bSeaModeAsks = false;
	FString ScrambleModeSent;
	FCampaignView View;
	int32 WarsBegun = 0;
	struct { void Broadcast() { ++GViewsChanged; } } OnViewChanged;

private:
	bool PrepareWith(TUniquePtr<FRulesHost>&& Begun, const FChartChoice& Chart, FString& OutError);
	void Settle() { SettleOrder(); }
	void SettleOrder();
	void DropAside() { Settle(); }
	void WaitSceneAsk() {}
	struct { void Reset() {} } RulesMemo;
	TSharedPtr<int32> SceneAsk, HandAsk; // (a month's scene and a hand's questions asked aside: never in a sitting at the opening screen)
	/** As the game's: the player's notes, handed to the rules; what they answer is not looked at. */
	void ReadNotebook()
	{
		FString Json, Error;
		if (Host.IsValid() && !Host->Call(TEXT("notebook"), FString::Printf(TEXT("[%s]"), GNotebook.c_str()), Json, Error))
		{
			UE_LOG(LogTheater, Display, TEXT("FIRST COMMAND: these rules keep no staff notes (%s)"), *Error);
		}
	}
	/** As the game's two: told after every war read in, whatever came of it. */
	void TellBattleRules()
	{
		FString Json, Error;
		Host->Call(TEXT("teamFire"), TEXT("[false]"), Json, Error);
	}
	void TellSubScene()
	{
		FString Json, Error;
		Host->Call(TEXT("subSceneOn"), TEXT("[true]"), Json, Error);
	}
	FCampaignView ParseView(const TSharedPtr<FJsonObject>& Object)
	{
		FCampaignView Out;
		Object->TryGetStringField(TEXT("date"), Out.Date);
		Object->TryGetStringField(TEXT("human"), Out.Human);
		GViewTaken = Object->Whole;
		return Out;
	}
#ifndef BEFORE
#include "cut_session_private.inc"
#endif
};

class ACampaignGameMode
{
public:
	bool ContinueCampaign(FString& Why);
#ifndef BEFORE
	void ContinueAhead(bool bRunOfSteps);
#endif
	/** As the game's RestoreCampaign. */
	bool RestoreCampaign(const FString& SaveText)
	{
		if (!Session.IsValid() || !Session->Load(SaveText))
		{
			return false;
		}
		LayOutWar();
		return true;
	}
	TSharedPtr<FCampaignSession> Session;
	int32 Laid = 0;

private:
	void WaitForSave() {}
	FString SaveFile() const { return FString(GSaveFile); }
	void LayOutWar() { ++Laid; }
#ifdef BEFORE
	bool FitsTable(const FString& Text, FString& Why, FString* OutChart = nullptr);
#else
#include "cut_mode_private.inc"
	// (Since the saves are kept (Campaign/SaveKeeping.h) CONTINUE reads the save or, where it would not open, the one kept
	// before it. In these sittings there is never one before it, so the save itself is read and nothing else is found;
	// the keeping has a test of its own, Tools/save_keeping.)
	FString KeptFile() const { return SaveFile(); }
	FString DescribeSavedCampaign() { return FString(); }
	int32 KeptFrom = 0;
	bool bSaveDamaged = false;
#endif
};

/** The controller: its opening screen, and the lines of its tick that ask for the saved war ahead. */
struct FProofController
{
	struct { bool bVisible = false, bWorking = false; FString SavedLine; } Opening;
	std::function<bool(ACampaignGameMode&)> WarDue;
	bool bEnterWhenLaid = false, bScripted = false;
	ACampaignGameMode* Mode = nullptr;
	ACampaignGameMode* GetMode() const { return Mode; }
	void PlayerTick()
	{
#ifndef BEFORE
#include "cut_tick.inc"
#endif
	}
};

#include "cut_chart_foreseen.inc"
namespace
{
#include "cut_session_names.inc"
#include "cut_json_quote.inc"
#include "cut_ship_switches.inc"
#ifndef BEFORE
#include "cut_switch.inc"
#include "cut_read_chart.inc"
#endif
}
#include "cut_session_start.inc"
#include "cut_peek_load.inc"
#include "cut_mode_fits.inc"
#include "cut_mode_continue.inc"
#ifdef BEFORE
void FCampaignSession::SettleOrder() { WaitSceneAsk(); }
FCampaignSession::~FCampaignSession() {}
#else
#include "cut_settle_order.inc"
}
#include "cut_save_ahead.inc"
FCampaignSession::~FCampaignSession()
{
	if (SaveAheadRun.IsValid())
	{
		SaveAheadRun.Wait(); // (as the game's: cut.py holds its destructor to this)
	}
}
#endif

bool FCampaignSession::BeginNew(const FString& Arguments)
{
	FString Json, Error;
	bRunning = false;
	DropAside();
#ifndef BEFORE
	DropSaveAhead(TEXT("a new war is begun instead")); // (tc.Speed.ContinueAhead)
#endif
	RulesMemo.Reset();
	TellSubScene();
	if (!bReady || !Host->Call(TEXT("start"), Arguments, Json, Error))
	{
		UE_LOG(LogTheater, Error, TEXT("Rules: %s"), *Error);
		return false;
	}
	ShipWarSwitches(*Host, Json);
	TellBattleRules();
	TSharedPtr<FJsonObject> Object;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Object) || !Object.IsValid())
	{
		return false;
	}
	View = ParseView(Object);
	bRunning = true;
	++WarsBegun;
	return true;
}

namespace
{
	std::string Env(const char* Name, const char* Else = "")
	{
		const char* Value = std::getenv(Name);
		return Value ? Value : Else;
	}

	void SetVariables(const std::string& Pairs)
	{
		TArray<FString> Each;
		FString(Pairs).ParseIntoArray(Each, TEXT(","), true);
		for (const FString& One : Each)
		{
			FString Name, Value;
			if (One.Split(TEXT("="), &Name, &Value))
			{
				if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Name))
				{
					Variable->Set(*Value, ECVF_SetByCode);
				}
				else
				{
#ifdef BEFORE
					if (Name.S == "tc.Speed.ContinueAhead") { continue; } // (the game as it was has no such variable)
#endif
					std::fprintf(stderr, "(the proof has no console variable %s)\n", *Name);
					std::exit(2);
				}
			}
		}
	}

	FString FileText(const std::string& Path)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, Path.c_str()))
		{
			std::fprintf(stderr, "(the proof cannot read %s)\n", Path.c_str());
			std::exit(2);
		}
		return Text;
	}

	/** Text as a JSON string. (The proof's own, for what the sitting itself tells the rules.) */
	std::string Quoted(const std::string& Text)
	{
		std::string Out = "\"";
		for (const char C : Text)
		{
			if (C == '"' || C == '\\') { Out.push_back('\\'); Out.push_back(C); }
			else if (C == '\n') { Out += "\\n"; }
			else if (C == '\r') { Out += "\\r"; }
			else if (C == '\t') { Out += "\\t"; }
			else { Out.push_back(C); }
		}
		return Out + "\"";
	}
}

int main()
{
	std::signal(SIGPIPE, SIG_IGN); // (the game sets its pipe so that a helper that has gone is an error and no signal; Linux has no such setting)
	GProjectDir = Env("GAME");
	GRepo = Env("REPO");
	GCommandLine = Env("LINE", "-game");
	GSaveFile = Env("SAVE");
	GShip = Env("SHIP", "[]");
	GPictureRun = Env("PICTURES") == "1";
	const std::string Wish = Env("WISH"), Lays = Env("LAYS", "europe");
	GChart.bWideAsked = Wish.find("wide") != std::string::npos;
	GChart.bWholeWished = Wish.find("whole") != std::string::npos;
	GChart.bStageFar = Wish.find("stagefar") != std::string::npos;
	GHasWholeChart = Env("HASWHOLE") == "1";
	const int FrameMs = std::atoi(Env("FRAME_MS", "4").c_str());
	SetVariables(Env("HELD"));

	// ---- the game mode's start: the table, then the rules
	GChart.bLaid = true;
	GChart.bWholeLaid = Lays == "whole";
	GChart.bWideLaid = Lays == "whole" || Lays == "americas";
	ACampaignGameMode Mode;
	Mode.Session = MakeShared<FCampaignSession>();
	FCampaignSession& Session = *Mode.Session;
	FString Error;
	if (!Session.Prepare(Error))
	{
		std::fprintf(stderr, "(the rules did not start: %s)\n", *Error);
		return 2;
	}
	const int32 Helper = GHelpersRunning.empty() ? 0 : GHelpersRunning.back();
	FProofController Controller;
	Controller.Mode = &Mode;
	Controller.bScripted = Env("STEPS") == "1";

	// ---- the sitting
	std::multimap<int, FString> Play;
	int LastFrame = 0;
	{
		TArray<FString> Each;
		FString(Env("PLAY")).ParseIntoArray(Each, TEXT(";"), true);
		for (const FString& One : Each)
		{
			FString At, What;
			if (!One.Split(TEXT(":"), &At, &What))
			{
				std::fprintf(stderr, "(the proof does not understand %s)\n", *One);
				return 2;
			}
			Play.emplace(std::atoi(*At), What);
			LastFrame = std::max(LastFrame, std::atoi(*At));
		}
	}
	const auto Tell = [&Session](const FString& Function, const FString& Arguments)
	{
		FString Json, Why;
		Session.Host->Call(Function, Arguments, Json, Why);
	};
	bool bPressed = false, bContinued = false;
	FString Why;
	double ContinueSeconds = 0.0;
	for (int Frame = 0; Frame <= LastFrame; ++Frame)
	{
		const auto Range = Play.equal_range(Frame);
		for (auto It = Range.first; It != Range.second; ++It)
		{
			FString What = It->second, With;
			It->second.Split(TEXT("="), &What, &With);
			if (What.S == "show")
			{
				FString Kept;
				Tell(TEXT("starts"), TEXT("[]"));
				if (FFileHelper::LoadFileToString(Kept, GSaveFile.c_str()))
				{
					Tell(TEXT("peek"), FString("[" + Quoted(Kept.S) + "]"));
					Controller.Opening.SavedLine = TEXT("a war is kept");
				}
				Tell(TEXT("notebook"), TEXT("[]"));
				Controller.Opening.bVisible = true;
				Controller.Opening.bWorking = true;
			}
			else if (What.S == "idle" || What.S == "reading")
			{
				// (frames of their own: the screen is looked at for as long as the rules take, on whatever machine)
				for (int Quiet = 0, Looked = 0; Quiet < 10 && Looked < 15000; ++Looked)
				{
					Controller.PlayerTick();
					if (What.S == "reading" && GThreadsBegun.load() >= 2)
					{
						break;
					}
					Quiet = GThreadsRunning.load() == 0 ? Quiet + 1 : 0;
					::usleep(static_cast<useconds_t>(FrameMs) * 1000);
				}
			}
			else if (What.S == "wardue")
			{
				Controller.WarDue = [](ACampaignGameMode&) { return true; };
			}
			else if (What.S == "nations")
			{
				Tell(TEXT("grand"), FString::Printf(TEXT("[1,1939,%s]"), GChart.bWholeLaid ? "true" : "false"));
				Controller.Opening.bWorking = false;
			}
			else if (What.S == "continue")
			{
				GJobSeconds.clear();
				const double Began = FPlatformTime::Seconds();
				bPressed = true;
				bContinued = Mode.ContinueCampaign(Why);
				ContinueSeconds = FPlatformTime::Seconds() - Began;
				Controller.Opening.bVisible = !bContinued;
			}
			else if (What.S == "new")
			{
				Session.BeginNew(FString::Printf(TEXT("[{\"human\":\"GER\",\"from\":1,\"seed\":1939,\"world\":%s}]"), GChart.bWholeLaid ? "true" : "false"));
				Controller.Opening.bVisible = false;
			}
			else if (What.S == "tell")
			{
				FString Function = With, Arguments = TEXT("[]");
				With.Split(TEXT("|"), &Function, &Arguments);
				Tell(Function, Arguments);
			}
			else if (What.S == "peek" || What.S == "peeksame")
			{
				const FSaveChart Peeked = Session.PeekChart(FileText(What.S == "peek" ? With.S : GSaveFile));
				UE_LOG(LogTheater, Display, TEXT("(the sitting asked which map: asked %d, valid %d, %s, fits %d)"), Peeked.bAsked ? 1 : 0, Peeked.bValid ? 1 : 0, *Peeked.Chart, Peeked.bFits ? 1 : 0);
			}
			else if (What.S == "restore")
			{
				bPressed = true;
				bContinued = Mode.RestoreCampaign(FileText(With.S));
				Controller.Opening.bVisible = !bContinued;
			}
			else if (What.S == "rewrite")
			{
				FFileHelper::SaveStringToFile(FileText(With.S), GSaveFile.c_str());
			}
			else if (What.S == "answering")
			{
				GAnswering = std::atoi(*With);
			}
			else if (What.S == "kill")
			{
				::kill(Helper, SIGKILL);
				::usleep(100000);
			}
			else
			{
				std::fprintf(stderr, "(the proof does not understand %s)\n", *It->second);
				return 2;
			}
		}
		Controller.PlayerTick();
		if (GAnswering > 0 && --GAnswering == 0)
		{
			UE_LOG(LogTheater, Display, TEXT("(the sitting: the rules have answered the order)"));
		}
		::usleep(static_cast<useconds_t>(FrameMs) * 1000);
	}

	// ---- and the game goes on asking
	{
		std::ofstream Answers(Env("ANSWERS", "/dev/null"), std::ios::binary);
		Answers << "the picture the game took = " << GViewTaken << "\n";
		TArray<FString> Each;
		FString(Env("ASK")).ParseIntoArray(Each, TEXT(";"), true);
		for (const FString& One : Each)
		{
			FString Function = One, Arguments = TEXT("[]"), Json, Said;
			One.Split(TEXT("|"), &Function, &Arguments);
			const bool bGood = Session.Host->Call(Function, Arguments, Json, Said);
			Answers << *Function << (bGood ? " = " : " ! ") << (bGood ? *Json : *Said) << "\n";
		}
	}
	const int64 Told = static_cast<int64>(
#ifdef BEFORE
		0
#else
		Session.Host->Told()
#endif
	);
#ifndef BEFORE
	const int32 Kept = Session.HasSaveAhead() ? 1 : 0;
#else
	const int32 Kept = 0;
#endif
	std::printf("pressed=%d continued=%d why=[%s] laid=%d running=%d wars=%d human=%s date=[%s] view_bytes=%d continue_ms=%.0f read_ms=%.0f wait_ms=%.0f told=%lld kept=%d threads=%d final=%d\n",
		bPressed ? 1 : 0, bContinued ? 1 : 0, *Why, Mode.Laid, Session.IsRunning() ? 1 : 0, Session.WarsBegun, *Session.View.Human, *Session.View.Date,
		static_cast<int32>(GViewTaken.size()), ContinueSeconds * 1000.0, GJobSeconds["ReadSavedWar"] * 1000.0, GJobSeconds["RulesWait"] * 1000.0,
		static_cast<long long>(Told), Kept, GThreadsBegun.load(), Helper);
	Mode.Session.Reset(); // (the session goes, and with it the rules' helper: it waits for the thread first)
	if (GThreadsRunning.load() != 0)
	{
		std::fprintf(stderr, "(a thread was still at work when the session had gone)\n");
		return 3;
	}
	return 0;
}
