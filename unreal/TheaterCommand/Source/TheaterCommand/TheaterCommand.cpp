#include "TheaterCommand.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreMisc.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "Battle/AirBands.h"
#include "Campaign/GroundAhead.h"
#include "LaunchAhead.h"
#include "Release2Ship.h"
#include "Look/SilentRun.h"
#include "Look/WholeLook.h"
#include "Campaign/LayoutWatch.h"
#include "Campaign/PicturesAhead.h"

DEFINE_LOG_CATEGORY(LogTheater);

namespace
{
	/**
	 * The Play icon runs the editor's own build as a game (-game), and the editor's Python wakes there too. The plugins of
	 * Claude's link to the editor (ToolsetRegistry and its toolsets) then run their start-up Python scripts, which need
	 * classes only the full editor has, and fill the game's log with errors. The game never uses Python, so a -game run
	 * leaves it off. Python reads this word only after the engine has started (OnPostEngineInit), well after this module
	 * starts. The full editor, and the command-line tools that run Python (Tools/build_content.sh), keep it; a run that
	 * does want it in the game can say -ForceEnablePython, which wins over this word.
	 */
	void KeepPythonOutOfTheGame()
	{
#if WITH_EDITOR
		if (IsRunningGame() && !FParse::Param(FCommandLine::Get(), TEXT("DisablePython")))
		{
			FCommandLine::Append(TEXT(" -DisablePython"));
		}
#endif
	}
}

/**
 * The game's module. At its start the release 2 ship list puts in the launch words of every release 2 feature that
 * ships on (Brian, 25 November 2026: "turn them on automatically"; Release2Ship.h), before anything reads them.
 */
class FTheaterCommandModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		KeepPythonOutOfTheGame();
		Release2Ship::Apply();
		// (the whole picture's looks, after the list has set their variables: Look/WholeLook.h)
		WholeLook::Start();
		// (a test run's -TheaterLayoutWatch: every change of the screen weighed for lines that jump; Campaign/LayoutWatch.h)
		LayoutWatch::Start();
		// (an update's last launch, -TheaterPicturesAhead: every picture of the project made ready once; Campaign/PicturesAhead.h)
		PicturesAhead::Start();
		// (a test run's -TheaterSilent: every sound worked out whole and none of it heard; Look/SilentRun.h)
		SilentRun::Start();
		// (tc.Speed.AssetsAhead: the engine's search of its asset files, begun now and not at the end of its start; LaunchAhead.h)
		LaunchAhead::Begin();
		// (tc.Speed.GroundAhead: the campaign map's ground, begun on other threads while the engine starts; Campaign/GroundAhead.h.
		// After the list, which sets its switch and the looks it is painted with.)
		GroundAhead::Begin();
	}

	virtual void ShutdownModule() override
	{
		GroundAhead::GoHome();
		// (an air battle's painters, if any is still at work: Battle/AirBands.h)
		AirBands::GoHome();
		SilentRun::Stop();
		PicturesAhead::Stop();
		LayoutWatch::Stop();
		WholeLook::Stop();
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FTheaterCommandModule, TheaterCommand, "TheaterCommand");
