// tc.Speed.RulesAhead, the session's half, for Tools/rules_ahead/run.sh: one start of the rules, as the game mode makes
// it (FCampaignSession::BeginRulesAhead before the table, Prepare once it stands), on the game's own text. cut.py cuts
// BeginRulesAhead, DropRulesAhead, Prepare and PrepareWith out of Campaign/CampaignSession.cpp, FChartChoice and
// ChartForeseen out of CampaignMapData, and they are compiled here with the game's own Rules/RulesHost.cpp and
// LaunchAhead.cpp on the stand-ins of Tools/rules_ahead/shim. Built with -DBEFORE it is the start as it was before the
// switch: Prepare cut out of the session as git has it, and nothing begun ahead.
//
// What stands in for the rest of the game: the session itself (the members those four use; its ReadNotebook asks the
// rules for "notebook" with the text given, as the game's does with the player's file), the map's data (the chart is
// what the launch is told below), and the four console variables Prepare looks up.
//
// One launch is one run; everything about it comes by the environment:
//   GAME          the game's folder: Content/Rules/campaign-rules.js in it is the book (none: the stand-in rules)
//   REPO          where src/generated and data/campaign lie (asked only for the stand-in rules)
//   LINE          the launch's words
//   HELD          console variables as the module's start leaves them (the ship list): "tc.UI.BuildDoor=1,..."
//   LATER         console variables the table lays as it is built (-TheaterSet=): set between the two halves
//   WISH          the map wished: any of "wide", "whole", "stagefar" (as FChartChoice's wish)
//   HASWHOLE      1: the whole world's chart is in this build
//   LAYS          what the table lays: "europe", "americas" or "whole"
//   NOTEBOOK      the player's notes as the start reads them; NOTEBOOK_LATER: as they read once the table stands
//   TABLE_MS      how long the table takes to build
//   KILL=1        the helper begun ahead is ended by someone else while the table is built
//   NOTABLE=1     no table stands: Prepare never comes
//   TWICE=1       the game mode starts twice (the first table never stood)
//   AGAIN=1       Prepare is asked a second time
//   ASK           what is asked of the rules after it: "starts;grand\t[1,0]"
//   ANSWERS       a file for those answers
// It prints one line: prepared, the error, how long Prepare took, the helpers ever begun and still running, and the
// process id of the helper the session ended with (run.sh reads what that one heard).
#include "CoreMinimal.h"
#include "Campaign/TheaterSpeed.h"
#include "LaunchAhead.h"
#include "Rules/RulesHost.h"
#include <csignal>
#include <fstream>
#include <unistd.h>

#define UE_BUILD_SHIPPING 0

#include "cut_chart_choice.inc"

namespace
{
	FChartChoice GChart;
	bool GHasWholeChart = false;
	std::string GRepo, GNotebook = "{}";
	int32 GDropped = 0;
	[[maybe_unused]] FChartChoice& TheChart() { return GChart; } // (ChartForeseen asks it; the start as it was before does not)

	// The four Prepare looks up by name, as the game has them, 0 as they come here.
	TAutoConsoleVariable<int32> CVarHomeFront(TEXT("tc.UI.HomeFront"), 0, TEXT(""));
	TAutoConsoleVariable<int32> CVarBuildDoor(TEXT("tc.UI.BuildDoor"), 0, TEXT(""));
	TAutoConsoleVariable<int32> CVarHoldOrder(TEXT("tc.UI.HoldOrder"), 0, TEXT(""));
	TAutoConsoleVariable<int32> CVarWorldMoves(TEXT("tc.UI.WorldMoves"), 0, TEXT(""));
}

class FCampaignMapData
{
public:
	static const FChartChoice& ChartChoice() { return GChart; }
	static FChartChoice ChartForeseen();
	static bool HasWholeChart() { return GHasWholeChart; }
	static FString ResolveDataFile(const TCHAR* Name, const TCHAR* Folder) { return FPaths::Combine(FString(GRepo), FString(Folder), FString(Name)); }
};

class FCampaignSession
{
public:
	bool Prepare(FString& OutError);
	static void BeginRulesAhead();
	static void DropRulesAhead();

	TUniquePtr<FRulesHost> Host;
	bool bReady = false, bRunning = false, bNoScrambleMode = false, bNoSeaMode = false, bSeaModeAsks = false;
	FString ScrambleModeSent;

private:
	bool PrepareWith(TUniquePtr<FRulesHost>&& Begun, const FChartChoice& Chart, FString& OutError);
	void DropAside() { ++GDropped; }
	/** As the game's: the player's notes, handed to the rules; what they answer is not looked at. */
	void ReadNotebook()
	{
		FString Json, Error;
		if (Host.IsValid() && !Host->Call(TEXT("notebook"), FString::Printf(TEXT("[%s]"), GNotebook.c_str()), Json, Error))
		{
			UE_LOG(LogTheater, Display, TEXT("FIRST COMMAND: these rules keep no staff notes (%s)"), *Error);
		}
	}
};

#ifdef BEFORE
#include "cut_before_start.inc"
void FCampaignSession::BeginRulesAhead() {}
void FCampaignSession::DropRulesAhead() {}
#else
#include "cut_chart_foreseen.inc"
namespace
{
#include "cut_session_names.inc"
}
#include "cut_session_start.inc"
#endif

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
					std::fprintf(stderr, "(the proof has no console variable %s)\n", *Name);
					std::exit(2);
				}
			}
		}
	}
}

int main()
{
	std::signal(SIGPIPE, SIG_IGN); // (the game sets its pipe so that a helper that has gone is an error and no signal; Linux has no such setting)
	GProjectDir = Env("GAME");
	GRepo = Env("REPO");
	GCommandLine = Env("LINE", "-game");
	const std::string Wish = Env("WISH"), Lays = Env("LAYS", "europe");
	GChart.bWideAsked = Wish.find("wide") != std::string::npos;
	GChart.bWholeWished = Wish.find("whole") != std::string::npos;
	GChart.bStageFar = Wish.find("stagefar") != std::string::npos;
	GHasWholeChart = Env("HASWHOLE") == "1";
	GNotebook = Env("NOTEBOOK", "{}");

	// ---- the module's start: the ship list sets its rows
	SetVariables(Env("HELD"));

	int32 Final = 0;
	bool bPrepared = false;
	FString Error;
	double PrepareSeconds = 0.0;
	{
		// ---- the game mode's start
		FCampaignSession::BeginRulesAhead();
		if (Env("TWICE") == "1")
		{
			FCampaignSession::BeginRulesAhead();
		}
		const int32 BegunAhead = GHelpersRunning.empty() ? 0 : GHelpersRunning.back();
		// ---- the table is built: it lays the launch's -TheaterSet= words, and its map
		SetVariables(Env("LATER"));
		::usleep(static_cast<useconds_t>(std::atoi(Env("TABLE_MS", "0").c_str())) * 1000);
		GChart.bLaid = true;
		GChart.bWholeLaid = Lays == "whole";
		GChart.bWideLaid = Lays == "whole" || Lays == "americas";
		if (!Env("NOTEBOOK_LATER").empty())
		{
			GNotebook = Env("NOTEBOOK_LATER");
		}
		if (Env("KILL") == "1" && BegunAhead > 0)
		{
			::kill(BegunAhead, SIGKILL);
			::usleep(100000);
		}
		if (Env("NOTABLE") == "1")
		{
			FCampaignSession::DropRulesAhead();
		}
		else
		{
			FCampaignSession Session;
			const double Began = FPlatformTime::Seconds();
			bPrepared = Session.Prepare(Error);
			PrepareSeconds = FPlatformTime::Seconds() - Began;
			if (Env("AGAIN") == "1")
			{
				bPrepared = Session.Prepare(Error);
			}
			FCampaignSession::DropRulesAhead(); // (as the game mode does after the table's part)
			Final = GHelpersRunning.empty() ? 0 : GHelpersRunning.back();
			// ---- and the game goes on asking
			std::ofstream Answers(Env("ANSWERS", "/dev/null"), std::ios::binary);
			TArray<FString> Each;
			FString(Env("ASK")).ParseIntoArray(Each, TEXT(";"), true);
			for (const FString& One : Each)
			{
				FString Function = One, Arguments, Json, Why;
				One.Split(TEXT("\t"), &Function, &Arguments);
				const bool bGood = Session.Host.IsValid() && Session.Host->Call(Function, Arguments, Json, Why);
				Answers << *Function << (bGood ? " = " : " ! ") << (bGood ? *Json : *Why) << "\n";
			}
		}
	}
	std::printf("prepared=%d error=[%s] prepare_ms=%.0f helpers_ever=%d helpers_running=%d final=%d dropped=%d\n",
		bPrepared ? 1 : 0, *Error, PrepareSeconds * 1000.0, static_cast<int32>(GHelpersEver.size()), static_cast<int32>(GHelpersRunning.size()), Final, GDropped);
	return 0;
}
