#include "Battle/AirBands.h"

#include "Async/Async.h" // (AsyncThread)
#include "Battle/AirHands.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"

namespace
{
	/** The painters' threads, once the first job is given out; never freed, as a job may still be running as the game closes. */
	std::atomic<AirHands::Gang*> Painters{ nullptr };

	/** How many of them: two, as the engine's pool gave (more would have the town ready sooner and the Mac warmer). */
	int32 AtAnyTime()
	{
		static const int32 Many = []()
		{
			int32 Asked = 2;
			FParse::Value(FCommandLine::Get(), TEXT("TheaterAirHands="), Asked);
			return FMath::Clamp(Asked, 1, 6);
		}();
		return Many;
	}

	/** And under the opening's black: half the machine's cores, two to four. */
	int32 InAHurry()
	{
		return FMath::Max(AtAnyTime(), FMath::Clamp(FPlatformMisc::NumberOfCores() / 2, 2, 4));
	}

	AirHands::Gang& Hands()
	{
		static AirHands::Gang* const Made = []()
		{
			AirHands::Gang* const New = new AirHands::Gang(AtAnyTime(), [](std::function<void()> Work)
			{
				// (the lowest priority, so that the frame's own threads are before it for the fast cores; the stack with room to
				// spare: both as TheaterSpeed::ModelAside, which models the campaign map's ground on a thread of its own)
				AsyncThread([Day = MoveTemp(Work)]() { Day(); }, 8 * 1024 * 1024, TPri_Lowest);
			});
			UE_LOG(LogTheater, Display, TEXT("Air battle: its ground, towns and aircraft are painted on %d threads of their own, %d under the opening's black, out of the way of the picture's jobs (-TheaterAirPoolPaint: in the engine's pool, as before)."),
				AtAnyTime(), InAHurry());
			Painters = New;
			return New;
		}();
		return *Made;
	}
}

bool AirBands::OwnHands()
{
	static const bool bPool = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirPoolPaint"));
	return !bPool;
}

TFuture<void> AirBands::Aside(TUniqueFunction<void()> Work)
{
	if (!OwnHands())
	{
		return Async(EAsyncExecution::ThreadPool, MoveTemp(Work));
	}
	// (shared, since the gang's jobs can be copied and neither of these can)
	struct FJob
	{
		TUniqueFunction<void()> Work;
		TPromise<void> Promise;
	};
	const TSharedRef<FJob, ESPMode::ThreadSafe> Job = MakeShared<FJob, ESPMode::ThreadSafe>();
	Job->Work = MoveTemp(Work);
	TFuture<void> Done = Job->Promise.GetFuture();
	Hands().Do([Job](bool bDo)
	{
		{
			// (what the job holds is let go before anybody is told that it is done)
			TUniqueFunction<void()> Mine = MoveTemp(Job->Work);
			if (bDo)
			{
				Mine();
			}
		}
		Job->Promise.SetValue();
	});
	return Done;
}

void AirBands::Share(int32 Count, TFunctionRef<void(int32)> Step)
{
	Hands().Share(Count, [Step](int K) { Step(K); });
}

void AirBands::Hurry(bool bOn)
{
	if (OwnHands())
	{
		Hands().Allow(bOn ? InAHurry() : AtAnyTime());
	}
}

void AirBands::GoHome()
{
	if (AirHands::Gang* const All = Painters.load())
	{
		All->Rest();
	}
}
