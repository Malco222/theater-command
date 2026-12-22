#include "Campaign/SlowedMac.h"

#include "Campaign/SlowedMacWords.h"
#include "Campaign/TheaterSpeed.h"
#include "TheaterCommand.h"
#include "Async/Async.h" // (AsyncThread)
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include <atomic>

namespace
{
	TAutoConsoleVariable<int32> CVarTell(
		TEXT("tc.Speed.Tell"), 0,
		TEXT("1 says so, once and quietly, when the Mac itself slows the game: Low Power Mode on, or another copy of the game open. 0 says nothing, as before. Only in a game played from the Play icon; 2 has it in any run. Set by release 2's ship list."));

	constexpr int32 LowPower = 1, OtherCopy = 2; // (the reasons, as bits)

	std::atomic<int32> Answer{ -1 }; // (what the last look found; -1: no look has come back since it was last taken)
	std::atomic<bool> bLooking{ false }; // (a look is out)
	int32 Reasons = 0; // (what stands now)
	int32 Told = 0; // (what the news line has said in this run)
	double LookedAt = 0.0; // (when the last look was sent; 0: none yet)
	FText Said; // (Reasons in words)

	/** The two tools asked, on the look's own thread: a few hundredths of a second, most of it their starting. */
	int32 Look()
	{
		int32 Found = 0;
		int32 Code = 0;
		FString Out, Errors;
		if (FPlatformProcess::ExecProcess(TEXT("/usr/bin/pmset"), TEXT("-g"), &Code, &Out, &Errors) && SlowedMacWords::SaysLowPower(*Out))
		{
			Found |= LowPower;
		}
		Out.Reset();
		Errors.Reset();
		if (FPlatformProcess::ExecProcess(TEXT("/bin/ps"), TEXT("-Axww -o pid=,command="), &Code, &Out, &Errors) && SlowedMacWords::OtherCopies(*Out, FPlatformProcess::GetCurrentProcessId()) > 0)
		{
			Found |= OtherCopy;
		}
		return Found;
	}

	/** (Each stands in three short lines at the left of the start screen's title band, and in one on the map's news line.) */
	FString InWords(int32 Which)
	{
		return Which == (LowPower | OtherCopy) ? TEXT("Low Power Mode is on and a second copy of the game is open. Plug in, and quit the copy.")
			: Which == LowPower ? TEXT("Low Power Mode is on and can halve the speed. Plug in, or turn it off in System Settings.")
			: Which == OtherCopy ? TEXT("A second copy of the game is open and slows this one down. Quit that copy.")
			: TEXT("");
	}
}

void SlowedMac::Tick(double Now, bool bMayLook, bool bStartScreen)
{
	const int32 Asked = CVarTell.GetValueOnGameThread();
	const bool bOn = PLATFORM_MAC && (Asked >= 2 || (Asked == 1 && TheaterSpeed::IsPlayersRun()));
	const int32 Found = Answer.exchange(-1);
	const int32 Stands = !bOn ? 0 : Found >= 0 ? Found : Reasons;
	if (Stands != Reasons)
	{
		Reasons = Stands;
		Said = FText::FromString(InWords(Reasons));
		UE_LOG(LogTheater, Display, TEXT("Speed: the Mac outside the game: Low Power Mode %s, %s (tc.Speed.Tell)"),
			Reasons & LowPower ? TEXT("on") : TEXT("off"), Reasons & OtherCopy ? TEXT("another copy of the game open") : TEXT("no other copy of the game open"));
	}
	if (!bOn || !bMayLook || bLooking.load() || (LookedAt > 0.0 && Now - LookedAt < (bStartScreen ? 20.0 : 120.0)))
	{
		return;
	}
	LookedAt = Now;
	bLooking.store(true);
	AsyncThread([]()
	{
		Answer.store(Look());
		bLooking.store(false);
	}, 0, TPri_Lowest);
}

const FText& SlowedMac::Words()
{
	return Said;
}

bool SlowedMac::TakeNews(FString& OutWords)
{
	const int32 Fresh = Reasons & ~Told;
	if (Fresh == 0)
	{
		return false;
	}
	Told |= Fresh;
	OutWords = InWords(Fresh);
	return true;
}
