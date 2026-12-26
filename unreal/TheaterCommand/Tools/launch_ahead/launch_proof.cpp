// The proof of LaunchAhead.cpp's own part (Tools/launch_ahead/run.sh): the game's file itself, built on stand-ins, asked
// in every way a launch can ask. What the engine then does with the early search only a Mac can tell.
#include "LaunchAhead.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CoreDelegates.h"
#include <cstdio>
#include <cstdlib>
#include <string>

IAssetRegistry* IAssetRegistry::GThere = nullptr;
std::vector<std::string> IAssetRegistry::GAsked;
FShimDelegate FCoreDelegates::OnFEngineLoopInitComplete;
std::string GCommandLine;
bool GRunningGame = true, GRunningCommandlet = false;

static std::string Env(const char* Name, const char* Else) { const char* V = getenv(Name); return V ? V : Else; }

int main()
{
	// GAME=0: the editor. TOOL=1: a command-line tool. LINE: the launch's words. HELD: the variable as the ship list
	// left it. THERE=0: no list of assets yet. BEGUN=1: the engine had begun its search already. TWICE=1: the module's
	// start asked twice.
	GRunningGame = Env("GAME", "1") != "0";
	GRunningCommandlet = Env("TOOL", "0") == "1";
	GCommandLine = Env("LINE", "");
	if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable("tc.Speed.AssetsAhead"))
	{
		Variable->Set(Env("HELD", "0").c_str(), ECVF_SetByCode);
	}
	else
	{
		std::printf("no variable tc.Speed.AssetsAhead\n");
		return 2;
	}
	IAssetRegistry Registry;
	Registry.bSearchAll = Env("BEGUN", "0") == "1";
	IAssetRegistry::GThere = Env("THERE", "1") == "0" ? nullptr : &Registry;

	LaunchAhead::Begin();
	if (Env("TWICE", "0") == "1")
	{
		LaunchAhead::Begin();
	}
	std::string Told;
	for (const std::string& One : IAssetRegistry::GAsked) { Told += One + " "; }
	Told += "| bound " + std::to_string(FCoreDelegates::OnFEngineLoopInitComplete.Bound.size()) + " | ";
	IAssetRegistry::GAsked.clear();
	FCoreDelegates::OnFEngineLoopInitComplete.Broadcast();
	FCoreDelegates::OnFEngineLoopInitComplete.Broadcast(); // (a second time: nothing more is asked)
	for (const std::string& One : IAssetRegistry::GAsked) { Told += One + " "; }
	std::printf("%s\n", Told.c_str());
	return 0;
}
