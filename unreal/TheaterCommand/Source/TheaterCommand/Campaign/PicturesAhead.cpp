#include "Campaign/PicturesAhead.h"

#include "TheaterCommand.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/Texture.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#if WITH_EDITOR
#include "TextureCompiler.h" // (FTextureCompilingManager: waits until a picture is made)
#endif

namespace
{
	constexpr double Settle = 8.0; // (seconds after the first frame before the first of them: the map and its own pictures come first)
	constexpr double Made = 0.1; // (seconds: one that took longer had to be made, or came slowly from the store)
	constexpr int32 KeepFree = 1536; // (MB of the disk that are left alone)
	constexpr int32 Sweep = 12; // (pictures loaded before the engine is asked to let them go again)

	FTSTicker::FDelegateHandle Clock;
	TArray<FString> Waiting; // (the pictures' names as the engine loads them, the next one last)
	int32 All = 0, Ready = 0, Missing = 0, Slow = 0;
	double FirstTurn = 0.0, Began = 0.0, SlowSeconds = 0.0;
	int32 FreeBefore = -1;

	/** The megabytes free on the project's disk, or -1 where the system will not say. */
	int32 FreeMB()
	{
		uint64 Total = 0, Free = 0;
		return FPlatformMisc::GetDiskTotalAndFreeSpace(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Total, Free) ? static_cast<int32>(Free / (1024 * 1024)) : -1;
	}

	/** Every picture the project holds: what lies in a folder of Textures, or is named as one (T_). */
	void Gather()
	{
		TArray<FString> Files;
		IFileManager::Get().FindFilesRecursive(Files, *FPaths::ProjectContentDir(), TEXT("*.uasset"), true, false);
		Files.Sort();
		for (int32 Index = Files.Num() - 1; Index >= 0; --Index)
		{
			const FString Name = FPaths::GetBaseFilename(Files[Index]);
			FString Package;
			if ((Files[Index].Contains(TEXT("/Textures/")) || Name.StartsWith(TEXT("T_"))) && FPackageName::TryConvertFilenameToLongPackageName(Files[Index], Package))
			{
				Waiting.Add(Package + TEXT(".") + Name);
			}
		}
	}

	void Finish(const TCHAR* Why)
	{
		UE_LOG(LogTheater, Display, TEXT("Pictures ahead: %s: %d of %d ready in %.1f s; %d took over %.0f ms, %.1f s in all; %d not a picture or not there; %d MB free on the disk, %d before"),
			Why, Ready, All, FPlatformTime::Seconds() - Began, Slow, Made * 1000.0, SlowSeconds, Missing, FreeMB(), FreeBefore);
		FPlatformMisc::RequestExit(false);
	}

	/** One picture a turn, so that the window goes on answering between them. */
	bool Turn(float)
	{
		const double Now = FPlatformTime::Seconds();
		FirstTurn = FirstTurn == 0.0 ? Now : FirstTurn;
		if (Now - FirstTurn < Settle)
		{
			return true;
		}
		if (Began == 0.0)
		{
			Began = Now;
			FreeBefore = FreeMB();
			Gather();
			All = Waiting.Num();
			UE_LOG(LogTheater, Display, TEXT("Pictures ahead: %d to get ready (-TheaterPicturesAhead)"), All);
		}
		if (Waiting.IsEmpty())
		{
			Finish(TEXT("done"));
			return false;
		}
		const int32 Free = FreeMB();
		if (Free >= 0 && Free < KeepFree)
		{
			Finish(TEXT("STOPPED, the disk is nearly full"));
			return false;
		}
		const FString Name = Waiting.Pop();
		UTexture* const Picture = LoadObject<UTexture>(nullptr, *Name, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Picture)
		{
			++Missing;
			return true;
		}
#if WITH_EDITOR
		TArray<UTexture*> One;
		One.Add(Picture);
		FTextureCompilingManager::Get().FinishCompilation(One);
#endif
		const double Took = FPlatformTime::Seconds() - Now;
		++Ready;
		if (Took > Made)
		{
			++Slow;
			SlowSeconds += Took;
			UE_LOG(LogTheater, Display, TEXT("Pictures ahead: %s took %.0f ms (%.0f by %.0f)"), *Picture->GetName(), Took * 1000.0, Picture->GetSurfaceWidth(), Picture->GetSurfaceHeight());
		}
		if (Ready % Sweep == 0 && GEngine)
		{
			GEngine->ForceGarbageCollection(true);
		}
		return true;
	}
}

namespace PicturesAhead
{
	void Start()
	{
		if (Clock.IsValid() || !FParse::Param(FCommandLine::Get(), TEXT("TheaterPicturesAhead")))
		{
			return;
		}
		Clock = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Turn));
	}

	void Stop()
	{
		if (Clock.IsValid())
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Clock);
			Clock.Reset();
		}
	}
}
