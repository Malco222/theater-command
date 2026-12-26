#include "LaunchAhead.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/CoreMisc.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"

namespace
{
	TAutoConsoleVariable<int32> CVarAssetsAhead(
		TEXT("tc.Speed.AssetsAhead"), 0,
		TEXT("1: the engine's search through every asset file (13,577 on the Mac, 0.5 to 1.8 s) is begun on the engine's own thread for it as the game's module starts, and what is left of it is waited for at the engine's last step, where the engine began and waited for the whole of it before. 0 (as it comes): as before. Only in a -game run; the same list of assets when the start is over. Read once, as the module starts: set it with -TheaterSet or in the ship list. The log tells it: \"Assets ahead: ...\", the engine's \"AssetRegistryGather time\" and \"(Engine Initialization) Total time\"."));

	/** When the search was begun here (seconds of the machine's clock); 0 while it was not. */
	double AssetsBegunAt = 0.0;

	/**
	 * The engine's last step of its start (FCoreDelegates::OnFEngineLoopInitComplete), where the engine itself began and
	 * waited for the search before. Whatever the engine does there now that the search has been begun, the list is whole
	 * when this returns: the wait costs nothing where the search is over.
	 */
	void AssetsAtTheStartsEnd()
	{
		IAssetRegistry* Registry = IAssetRegistry::Get();
		if (!Registry || AssetsBegunAt == 0.0)
		{
			return;
		}
		const double Came = FPlatformTime::Seconds();
		Registry->WaitForCompletion();
		const double Done = FPlatformTime::Seconds();
		UE_LOG(LogTheater, Display, TEXT("Assets ahead: the search was begun %.2f s before the engine's last step; %.0f ms were left to wait for there"),
			Came - AssetsBegunAt, (Done - Came) * 1000.0);
		AssetsBegunAt = 0.0;
	}
}

int32 LaunchAhead::WishAtStart(const TCHAR* Name, int32 Held)
{
	int32 Wish = Held;
	FString Asked;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterSet="), Asked, false))
	{
		TArray<FString> Each;
		Asked.ParseIntoArray(Each, TEXT(","), true);
		for (const FString& One : Each)
		{
			FString Said, Value;
			if (One.Split(TEXT("="), &Said, &Value))
			{
				Said.TrimStartAndEndInline();
				Value.TrimStartAndEndInline();
				if (Said.Equals(Name, ESearchCase::IgnoreCase))
				{
					Wish = FCString::Atoi(*Value); // (the last one said counts, as it does when the table sets them)
				}
			}
		}
	}
	return Wish;
}

void LaunchAhead::Begin()
{
	if (!IsRunningGame() || IsRunningCommandlet())
	{
		return; // (the editor begins its own search as it starts, and a tool that needs the assets asks for them itself)
	}
	if (AssetsBegunAt != 0.0 || WishAtStart(TEXT("tc.Speed.AssetsAhead"), CVarAssetsAhead.GetValueOnGameThread()) == 0)
	{
		return;
	}
	IAssetRegistry* Registry = IAssetRegistry::Get();
	if (!Registry)
	{
		UE_LOG(LogTheater, Display, TEXT("Assets ahead: the engine has no list of assets yet as the game's module starts. Its search begins when the engine asks, as before."));
		return;
	}
	if (Registry->IsSearchAllAssets())
	{
		UE_LOG(LogTheater, Display, TEXT("Assets ahead: the engine's search of its asset files had been begun already. Nothing is begun here."));
		return;
	}
	// (Not waited for here: the engine's own thread for it reads the files while the engine goes on starting.)
	const double Began = FPlatformTime::Seconds();
	Registry->SearchAllAssets(false);
	AssetsBegunAt = FPlatformTime::Seconds();
	FCoreDelegates::OnFEngineLoopInitComplete.AddStatic(&AssetsAtTheStartsEnd);
	UE_LOG(LogTheater, Display, TEXT("Assets ahead: the engine's search of its asset files is begun as the game starts (tc.Speed.AssetsAhead); the call took %.0f ms"),
		(AssetsBegunAt - Began) * 1000.0);
}
