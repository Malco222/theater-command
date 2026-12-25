#include "Campaign/GroundAhead.h"

#include "Async/Async.h"
#include "Async/Future.h"
#include "Async/ParallelFor.h"
#include "Campaign/CampaignFilmLook.h"
#include "Campaign/CampaignGround.h"
#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignTerrain.h"
#include "Campaign/CampaignTextures.h"
#include "Campaign/CampaignTrueLand.h"
#include "Campaign/CampaignWorldJoin.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreMisc.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"

#include <atomic>

namespace
{
	TAutoConsoleVariable<int32> CVarGroundAhead(
		TEXT("tc.Speed.GroundAhead"), 0,
		TEXT("1: the map's data, Europe's ground, the world's coarse ground, their paint and the small patterns over them are begun on threads of their own as the game's module starts, some 1.6 to 1.9 s before the campaign table asks for them, and the table takes them as they are; the same ground and pictures. 0 (as it comes): the table makes them itself when it is built, as before. Read once, as the module starts: set it with -TheaterSet or in the ship list. The log tells it: \"Ground ahead: ...\" and \"Campaign table built in N s\"."));

	/** Something the table or another thread waits for. (Several may wait, and a wait for what is done is over at once.) */
	struct FStage
	{
		TPromise<void> Promise;
		TFuture<void> Done = Promise.GetFuture();
		void Say() { Promise.SetValue(); }
		void Wait() const { Done.Wait(); }
	};

	/** The patterns, in the order the table asks for them. */
	void (*const Makers[])(TArray<FColor>&) = {
		&CampaignTextures::MakeGroundDetail, &CampaignTextures::MakeGroundBumps, &CampaignTextures::MakeFields,
		&CampaignTextures::MakeWaterBumps, &CampaignTextures::MakeWaves, &CampaignTextures::MakeHaze };
	constexpr int32 HowManyPatterns = UE_ARRAY_COUNT(Makers);

	/** Everything that is made ahead. The threads and the table each hold on to it; whoever is last lets it go. */
	struct FAhead
	{
		GroundAhead::FAsked Asked;
		double Began = 0.0;
		std::atomic<bool> bLetGo{ false }; // (the table does not want it: no further piece is begun)

		// Each piece is written by one thread and read by nobody until its stage has been said.
		FStage DataRead, SeaPainted, EuropeDone, WorldDone, PatternsDone;
		bool bRead = false, bEurope = false, bWorld = false, bPatterns = false; // (whether it was made)
		FCampaignMapData Data;
		FCampaignTerrain Terrain, WorldTerrain;
		FCampaignGround Paint, WorldPaint;
		FCampaignGround Sea; // (Europe's sea alone, for the edge of the world's: the table takes Paint away as soon as it is done)
		TArray<CampaignTextures::FLevels> EuropeLevels, WorldLevels;
		TArray<FColor> Patterns[HowManyPatterns];
		double DataAt = 0.0, EuropeAt = 0.0, WorldAt = 0.0, PatternsAt = 0.0; // (when each was done, for the log)

		// The table's own: how far it has taken, and how long it stood waiting.
		bool bEuropeTaken = false, bWorldTaken = false, bPatternsWaited = false;
		double Waited = 0.0;
	};
	using FAheadRef = TSharedRef<FAhead, ESPMode::ThreadSafe>;

	TSharedPtr<FAhead, ESPMode::ThreadSafe> Ahead; // (the game thread's)
	TArray<TFuture<void>> Threads; // (the same)

	/** The smaller copies of a sheet's colour pictures: a colour is halved as light, which is slow; plain numbers are not worth it. */
	void MakeLevels(TArray<CampaignTextures::FLevels>& Out, std::initializer_list<const TArray<FColor>*> Ground, int32 NX, int32 NY, const TArray<FColor>& Water, int32 WaterNX, int32 WaterNY)
	{
		TArray<const TArray<FColor>*> Pictures(Ground);
		Out.SetNum(Pictures.Num() + 1);
		ParallelFor(Out.Num(), [&](int32 K)
		{
			if (K < Pictures.Num())
			{
				CampaignTextures::MakeLevels(NX, NY, *Pictures[K], true, Out[K]);
			}
			else
			{
				CampaignTextures::MakeLevels(WaterNX, WaterNY, Water, true, Out[K]);
			}
		});
	}

	void MakeEurope(FAhead& All)
	{
		FString Error;
		All.bRead = All.Data.Load(Error, true);
		All.DataAt = FPlatformTime::Seconds();
		if (!All.bRead)
		{
			UE_LOG(LogTheater, Display, TEXT("Ground ahead: the map's data could not be read ahead (%s). The table reads it itself."), *Error);
		}
		All.DataRead.Say();
		if (All.bRead && !All.bLetGo)
		{
			All.Terrain.Build(All.Data, All.Asked.HeightsOnce);
			All.Paint.Build(All.Data, All.Terrain, All.Asked.VerticalScale, All.Asked.RiversNear, All.Asked.SunMarch);
			All.bEurope = true;
			All.Sea.WaterStep = All.Paint.WaterStep;
			All.Sea.WaterNX = All.Paint.WaterNX;
			All.Sea.WaterNY = All.Paint.WaterNY;
			if (All.Data.bWorld)
			{
				All.Sea.Water = All.Paint.Water;
			}
		}
		All.SeaPainted.Say();
		if (All.bEurope && !All.bLetGo)
		{
			MakeLevels(All.EuropeLevels, { &All.Paint.Ground, &All.Paint.Tint, &All.Paint.Occupied }, All.Paint.NX, All.Paint.NY, All.Paint.Water, All.Paint.WaterNX, All.Paint.WaterNY);
		}
		All.EuropeAt = FPlatformTime::Seconds();
		All.EuropeDone.Say();
	}

	void MakeWorld(FAhead& All)
	{
		All.DataRead.Wait();
		if (All.bRead && All.Data.bWorld && !All.bLetGo)
		{
			const FCampaignMapData& Data = All.Data;
			// (as ACampaignMapActor::BuildWorld makes it: the same numbers, and the painter's switches left as they come)
			All.WorldTerrain.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true, All.Asked.HeightsOnce);
			All.WorldPaint.Build(Data, All.WorldTerrain, All.Asked.VerticalScale);
			All.SeaPainted.Wait();
			if (All.bEurope)
			{
				WorldJoin::Finish(Data, All.Sea, All.WorldTerrain, All.WorldPaint);
				All.bWorld = true;
				if (!All.bLetGo)
				{
					MakeLevels(All.WorldLevels, { &All.WorldPaint.Ground, &All.WorldPaint.Tint, &All.WorldPaint.Occupied, &All.WorldPaint.WetInk }, All.WorldPaint.NX, All.WorldPaint.NY,
						All.WorldPaint.Water, All.WorldPaint.WaterNX, All.WorldPaint.WaterNY);
				}
			}
		}
		All.WorldAt = FPlatformTime::Seconds();
		All.WorldDone.Say();
	}

	void MakePatterns(FAhead& All)
	{
		ParallelFor(HowManyPatterns, [&All](int32 K) { Makers[K](All.Patterns[K]); });
		All.bPatterns = true;
		All.PatternsAt = FPlatformTime::Seconds();
		All.PatternsDone.Say();
	}

	/** One of the three on a thread of its own, with the stack the ground's other makers have (TheaterSpeed::ModelAside). */
	void Start(const FAheadRef& All, void (*Make)(FAhead&))
	{
		Threads.Add(AsyncThread([All, Make]() { Make(*All); }, 8 * 1024 * 1024, TPri_Normal));
	}

	/** What a variable of the console holds, or 0 where there is none of that name. */
	int32 Held(const TCHAR* Name)
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		return Variable ? Variable->GetInt() : 0;
	}

	/** The pairs of "-TheaterSet=a=1,b=2" that name a variable of the game's own, in their order. */
	TArray<TPair<FString, FString>> SetWords()
	{
		TArray<TPair<FString, FString>> Pairs;
		FString Asked;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterSet="), Asked, false))
		{
			TArray<FString> Each;
			Asked.ParseIntoArray(Each, TEXT(","), true);
			for (const FString& One : Each)
			{
				FString Name, Value;
				if (One.Split(TEXT("="), &Name, &Value))
				{
					Name.TrimStartAndEndInline();
					Value.TrimStartAndEndInline();
					if (Name.StartsWith(TEXT("tc."), ESearchCase::IgnoreCase))
					{
						Pairs.Emplace(Name, Value);
					}
				}
			}
		}
		return Pairs;
	}

	/** Waits for a stage, and counts how long the table stood still for it. */
	void Await(const FStage& Stage)
	{
		const double Began = FPlatformTime::Seconds();
		Stage.Wait();
		Ahead->Waited += FPlatformTime::Seconds() - Began;
	}

	void LetGo()
	{
		if (Ahead)
		{
			Ahead->bLetGo = true;
			Ahead.Reset();
		}
	}
}

void GroundAhead::Begin()
{
	if (Ahead || !IsRunningGame() || IsRunningCommandlet())
	{
		return;
	}
	const TArray<TPair<FString, FString>> Words = SetWords();
	int32 Wish = CVarGroundAhead.GetValueOnGameThread();
	for (const TPair<FString, FString>& Word : Words)
	{
		if (Word.Key.Equals(TEXT("tc.Speed.GroundAhead"), ESearchCase::IgnoreCase))
		{
			Wish = FCString::Atoi(*Word.Value);
		}
	}
	if (Wish == 0)
	{
		return;
	}
	// (What the launch sets for the run is set as the table begins to be laid, TheaterSpeed::ApplyCommandLineSets, which is
	// after the first of the makers here has asked: the game's own are set now, and again then.)
	for (const TPair<FString, FString>& Word : Words)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Word.Key))
		{
			Variable->Set(*Word.Value, ECVF_SetByConsole);
		}
	}
	Ahead = MakeShared<FAhead, ESPMode::ThreadSafe>();
	Ahead->Began = FPlatformTime::Seconds();
	Ahead->Asked.HeightsOnce = Held(TEXT("tc.Speed.HeightsOnce"));
	Ahead->Asked.RiversNear = Held(TEXT("tc.Speed.RiversNear"));
	Ahead->Asked.SunMarch = Held(TEXT("tc.Speed.SunMarch"));
	// (What is taken once a run is taken here, on the game's own thread, before any other asks: which map is laid, and the film
	// look. The painter's own numbers come from the launch's words, which nothing adds to after the ship list has.)
	FCampaignMapData::ChartChoice();
	FilmLook::On();
	FilmLook::Numbers();
	const FAheadRef All = Ahead.ToSharedRef();
	Start(All, &MakeEurope);
	Start(All, &MakeWorld);
	Start(All, &MakePatterns);
	TrueLand::Begin();
	UE_LOG(LogTheater, Display, TEXT("Ground ahead: the campaign map's ground is begun as the game starts (tc.Speed.GroundAhead)."));
}

void GroundAhead::GoHome()
{
	LetGo();
	for (const TFuture<void>& Thread : Threads)
	{
		Thread.Wait();
	}
	Threads.Empty();
}

void GroundAhead::Open(const FAsked& Asked)
{
	if (!Ahead)
	{
		return;
	}
	const FAsked& Was = Ahead->Asked;
	if (Was.VerticalScale != Asked.VerticalScale || Was.HeightsOnce != Asked.HeightsOnce || Was.RiversNear != Asked.RiversNear || Was.SunMarch != Asked.SunMarch)
	{
		UE_LOG(LogTheater, Display, TEXT("Ground ahead: what was begun as the game started is not what the table asks for now. It makes its ground itself."));
		LetGo();
	}
}

bool GroundAhead::TakeData(FCampaignMapData& Out)
{
	if (!Ahead)
	{
		return false;
	}
	Await(Ahead->DataRead);
	if (!Ahead->bRead)
	{
		LetGo(); // (the table reads it itself, and says what is wrong if it cannot either)
		return false;
	}
	Out = Ahead->Data; // (a copy: the world's sheet may still be painted from it)
	Out.TellChart();
	return true;
}

bool GroundAhead::TakeTerrain(FCampaignTerrain& Out)
{
	if (!Ahead)
	{
		return false;
	}
	Await(Ahead->EuropeDone); // (the painter reads it to the end)
	if (!Ahead->bEurope)
	{
		return false;
	}
	Out = MoveTemp(Ahead->Terrain);
	return true;
}

bool GroundAhead::TakePaint(FCampaignGround& Out)
{
	if (!Ahead)
	{
		return false;
	}
	Await(Ahead->EuropeDone);
	if (!Ahead->bEurope)
	{
		return false;
	}
	Out = MoveTemp(Ahead->Paint);
	Ahead->bEuropeTaken = true;
	return true;
}

bool GroundAhead::TakeWorld(FCampaignTerrain& OutTerrain, FCampaignGround& OutPaint)
{
	if (!Ahead)
	{
		return false;
	}
	Await(Ahead->WorldDone);
	if (!Ahead->bWorld)
	{
		return false;
	}
	OutTerrain = MoveTemp(Ahead->WorldTerrain);
	OutPaint = MoveTemp(Ahead->WorldPaint);
	Ahead->bWorldTaken = true;
	return true;
}

void GroundAhead::Pattern(void (*Make)(TArray<FColor>&), TArray<FColor>& Out)
{
	if (Ahead)
	{
		if (!Ahead->bPatternsWaited)
		{
			Await(Ahead->PatternsDone);
			Ahead->bPatternsWaited = true;
		}
		for (int32 K = 0; K < HowManyPatterns; ++K)
		{
			if (Makers[K] == Make && Ahead->bPatterns && Ahead->Patterns[K].Num() > 0)
			{
				Out = MoveTemp(Ahead->Patterns[K]);
				return;
			}
		}
	}
	Make(Out);
}

UTexture2D* GroundAhead::Picture(int32 Width, int32 Height, const TArray<FColor>& Pixels, bool bColour, bool bTile, const FName& Name, bool bSharp)
{
	if (Ahead && bColour)
	{
		// (Only a sheet that has been taken is looked through: the other may still be in the making.)
		for (const TArray<CampaignTextures::FLevels>* Sheet : { Ahead->bEuropeTaken ? &Ahead->EuropeLevels : nullptr, Ahead->bWorldTaken ? &Ahead->WorldLevels : nullptr })
		{
			if (Sheet)
			{
				for (const CampaignTextures::FLevels& Levels : *Sheet)
				{
					if (Levels.Fits(Width, Height, bColour, Pixels))
					{
						return CampaignTextures::CreateFromLevels(Levels, bTile, Name, bSharp);
					}
				}
			}
		}
	}
	return CampaignTextures::Create(Width, Height, Pixels, bColour, bTile, Name, bSharp);
}

void GroundAhead::Close()
{
	if (!Ahead)
	{
		return;
	}
	// (Everything has been taken by now, and so is done: these waits are over at once. Where the map has no world beyond
	// Europe nobody has asked for its sheet, and its thread had nothing to do.)
	Await(Ahead->EuropeDone);
	Await(Ahead->WorldDone);
	Await(Ahead->PatternsDone);
	const double Began = Ahead->Began;
	UE_LOG(LogTheater, Display, TEXT("Ground ahead: done %.2f s after the game's start for the map's data, %.2f s Europe's ground, %.2f s the world's, %.2f s the patterns; the table stood waiting for them %.2f s"),
		Ahead->DataAt - Began, Ahead->EuropeAt - Began, Ahead->WorldAt - Began, Ahead->PatternsAt - Began, Ahead->Waited);
	LetGo();
}
