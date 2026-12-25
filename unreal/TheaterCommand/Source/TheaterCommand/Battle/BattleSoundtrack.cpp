#include "Battle/BattleSoundtrack.h"

#include "Battle/LandJson.h"
#include "Campaign/CampaignGameMode.h"
#include "TheaterCommand.h"

#include "Async/Async.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"
#include "SubmixEffects/AudioMixerSubmixEffectDynamicsProcessor.h"

#include <atomic>
#include <cstring>

namespace BattleSoundtrack
{
	static bool MusicAsked()
	{
		return FParse::Param(FCommandLine::Get(), TEXT("TheaterLayeredScore"));
	}

	static bool AirAsked()
	{
		return FParse::Param(FCommandLine::Get(), TEXT("TheaterBattleAir"));
	}

	static FString PackFile(const FString& Name)
	{
		return FPaths::ProjectContentDir() / TEXT("Data/Score") / Name + TEXT(".ogg");
	}

	/** A layer's file for a kind of battle: the sea's and the air's three middle layers are their own, the two quiet ones
	 * and the lament are written once, for all. */
	static FString LayerFile(BattleAtmosphere::Scene Where, int32 Layer)
	{
		const bool bOwn = Layer == BattleScore::Contact || Layer == BattleScore::Fight || Layer == BattleScore::Height;
		const TCHAR* Kind = !bOwn || Where == BattleAtmosphere::Scene::Land ? TEXT("land") : Where == BattleAtmosphere::Scene::Sea ? TEXT("sea") : TEXT("air");
		return FString::Printf(TEXT("%s_%s"), Kind, UTF8_TO_TCHAR(BattleScore::LayerName[Layer]));
	}

	/** The files that play once, in Orchestra::Once's order. */
	static const TCHAR* const OnceFile[BattleScore::Orchestra::Onces] = { TEXT("salute"), TEXT("swell"), TEXT("won"), TEXT("lost") };

	static const TCHAR* SceneName(BattleAtmosphere::Scene Where)
	{
		return Where == BattleAtmosphere::Scene::Land ? TEXT("land") : Where == BattleAtmosphere::Scene::Sea ? TEXT("sea") : TEXT("air");
	}

	static bool ReadBytes(const FString& Name, std::vector<uint8_t>& Out)
	{
		TArray64<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *PackFile(Name), FILEREAD_Silent) || Bytes.IsEmpty())
		{
			return false;
		}
		Out.assign(Bytes.GetData(), Bytes.GetData() + Bytes.Num());
		return true;
	}

	static float FromDb(double Db)
	{
		return static_cast<float>(FMath::Pow(10.0, Db / 20.0));
	}

	FNumbers Read(FString& OutText)
	{
		FNumbers N;
		OutText.Reset();
		LandJson::Json Told;
		std::string Why;
		if (!FFileHelper::LoadFileToString(OutText, *(FPaths::ProjectContentDir() / TEXT("Data/Sound/score.json"))) || !LandJson::Parse(TCHAR_TO_UTF8(*OutText), Told, Why))
		{
			UE_LOG(LogTheater, Warning, TEXT("Battle music: Content/Data/Sound/score.json does not read (%s): its numbers are the game's own."), Why.empty() ? TEXT("it is missing") : UTF8_TO_TCHAR(Why.c_str()));
			OutText.Reset();
			return N;
		}
		const LandJson::Json& Play = Told["play"];
		const auto Take = [&Play](const char* Name, double& Into) { Into = Play[Name].Num(Into); };
		Take("musicDb", N.MusicDb);
		Take("softDb", N.SoftDb);
		Take("fullDb", N.FullDb);
		Take("airDb", N.AirDb);
		Take("songBackDb", N.SongBackDb);
		Take("lossBackDb", N.LossBackDb);
		Take("endBackDb", N.EndBackDb);
		Take("backSeconds", N.BackSeconds);
		Take("returnSeconds", N.ReturnSeconds);
		Take("dipShare", N.DipShare);
		Take("seaCeilingDb", N.SeaCeilingDb);
		return N;
	}

	/** What making the frames costs the sound threads, for the log. */
	struct FCost
	{
		std::atomic<int64> Bites{ 0 }, Frames{ 0 }, Cycles{ 0 }, Longest{ 0 };

		void Add(uint64 From, int32 InFrames)
		{
			const int64 Took = static_cast<int64>(FPlatformTime::Cycles64() - From);
			Bites.fetch_add(1, std::memory_order_relaxed);
			Frames.fetch_add(InFrames, std::memory_order_relaxed);
			Cycles.fetch_add(Took, std::memory_order_relaxed);
			if (Took > Longest.load(std::memory_order_relaxed))
			{
				Longest.store(Took, std::memory_order_relaxed);
			}
		}

		FString Say() const
		{
			const double Seconds = static_cast<double>(Frames.load(std::memory_order_relaxed)) / BattleScore::Rate;
			const double Ms = FPlatformTime::ToMilliseconds64(static_cast<uint64>(Cycles.load(std::memory_order_relaxed)));
			return FString::Printf(TEXT("%.0f s made in %lld bites, %.2f ms of work a second of sound, the longest bite %.2f ms"), Seconds, Bites.load(std::memory_order_relaxed),
				Seconds > 0.0 ? Ms / Seconds : 0.0, FPlatformTime::ToMilliseconds64(static_cast<uint64>(Longest.load(std::memory_order_relaxed))));
		}
	};
}

// ---- One endless sound ------------------------------------------------------------------------------------------

bool FBattleStream::Play(UObject* WorldContext, FFill Fill, bool bThroughPause)
{
	Stop(0.0f);
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
	Wave->SetSampleRate(BattleScore::Rate);
	Wave->NumChannels = 2;
	Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	// (never the voice the engine drops when many sound at once, and never set aside for being soft: it would come back
	// from another bar)
	Wave->Priority = 100.0f;
	Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
	struct FBites
	{
		FFill Fill;
		TArray<float> Made;
		TArray<int16> Said;
	};
	TSharedRef<FBites, ESPMode::ThreadSafe> Bites = MakeShared<FBites, ESPMode::ThreadSafe>();
	Bites->Fill = MoveTemp(Fill);
	Wave->OnSoundWaveProceduralUnderflow = FOnSoundWaveProceduralUnderflow::CreateLambda([Bites](USoundWaveProcedural* Asking, int32 Samples)
	{
		const int32 Frames = (Samples + 1) / 2;
		Bites->Made.SetNumUninitialized(Frames * 2, EAllowShrinking::No);
		Bites->Said.SetNumUninitialized(Frames * 2, EAllowShrinking::No);
		Bites->Fill(Bites->Made.GetData(), Frames);
		for (int32 K = 0; K < Frames * 2; ++K)
		{
			Bites->Said[K] = static_cast<int16>(FMath::RoundToInt32(FMath::Clamp(Bites->Made[K], -1.0f, 1.0f) * 32767.0f));
		}
		Asking->QueueAudio(reinterpret_cast<const uint8*>(Bites->Said.GetData()), Frames * 2 * static_cast<int32>(sizeof(int16)));
	});
	UAudioComponent* Made = UGameplayStatics::SpawnSound2D(WorldContext, Wave, 1.0f, 1.0f, 0.0f, nullptr, false, false);
	if (!Made)
	{
		return false;
	}
	Made->bIsUISound = bThroughPause;
	Player = TStrongObjectPtr<UAudioComponent>(Made);
	return true;
}

void FBattleStream::Stop(float FadeSeconds)
{
	if (UAudioComponent* Playing = Player.Get())
	{
		Playing->bAutoDestroy = true; // (it clears itself away once it has faded)
		if (FadeSeconds > 0.0f)
		{
			Playing->FadeOut(FadeSeconds, 0.0f);
		}
		else
		{
			Playing->Stop();
		}
	}
	Player.Reset();
}

// ---- The orchestra ----------------------------------------------------------------------------------------------

struct FBattleOrchestra::FMade
{
	BattleScore::Orchestra Core;
	BattleSoundtrack::FCost Cost;
	FString Fault;
	double Took = 0.0;
};

bool FBattleOrchestra::IsReady(BattleAtmosphere::Scene Where)
{
	using namespace BattleSoundtrack;
	if (!MusicAsked())
	{
		return false;
	}
	TArray<FString> Names;
	for (int32 Layer = 0; Layer < BattleScore::Layers; ++Layer)
	{
		Names.Add(LayerFile(Where, Layer));
	}
	for (const TCHAR* Name : OnceFile)
	{
		Names.Add(Name);
	}
	for (const FString& Name : Names)
	{
		if (!FPaths::FileExists(PackFile(Name)))
		{
			static bool bSaid = false;
			if (!bSaid)
			{
				bSaid = true;
				UE_LOG(LogTheater, Warning, TEXT("Battle music: Content/Data/Score/%s.ogg is missing: battles keep their older music."), *Name);
			}
			return false;
		}
	}
	return true;
}

void FBattleOrchestra::Begin(UObject* WorldContext, BattleAtmosphere::Scene Where)
{
	using namespace BattleSoundtrack;
	World = WorldContext;
	Scene = Where;
	FString Text;
	Numbers = Read(Text);
	Reading = Async(EAsyncExecution::ThreadPool, [Where, Text]() -> TSharedPtr<FMade, ESPMode::ThreadSafe>
	{
		const double From = FPlatformTime::Seconds();
		TSharedPtr<FMade, ESPMode::ThreadSafe> Out = MakeShared<FMade, ESPMode::ThreadSafe>();
		std::string Why;
		if (!Text.IsEmpty())
		{
			Out->Core.Lead.R.Read(TCHAR_TO_UTF8(*Text), Why);
		}
		for (int32 Layer = 0; Layer < BattleScore::Layers && Out->Fault.IsEmpty(); ++Layer)
		{
			std::vector<uint8_t> Bytes;
			Why = "it cannot be read";
			if (!ReadBytes(LayerFile(Where, Layer), Bytes) || !Out->Core.SetLayer(static_cast<BattleScore::Layer>(Layer), std::move(Bytes), Why))
			{
				Out->Fault = LayerFile(Where, Layer) + TEXT(": ") + UTF8_TO_TCHAR(Why.c_str());
			}
		}
		for (int32 Once = 0; Once < BattleScore::Orchestra::Onces && Out->Fault.IsEmpty(); ++Once)
		{
			std::vector<uint8_t> Bytes;
			Why = "it cannot be read";
			if (!ReadBytes(OnceFile[Once], Bytes) || !Out->Core.SetOnce(static_cast<BattleScore::Orchestra::Once>(Once), std::move(Bytes), Why))
			{
				Out->Fault = FString(OnceFile[Once]) + TEXT(": ") + UTF8_TO_TCHAR(Why.c_str());
			}
		}
		Out->Took = FPlatformTime::Seconds() - From;
		return Out;
	});
}

void FBattleOrchestra::Tick()
{
	if (!Made.IsValid() && !bFailed && Reading.IsValid() && Reading.IsReady())
	{
		TSharedPtr<FMade, ESPMode::ThreadSafe> Read = Reading.Get();
		Reading = TFuture<TSharedPtr<FMade, ESPMode::ThreadSafe>>();
		if (!Read.IsValid() || !Read->Fault.IsEmpty())
		{
			bFailed = true;
			UE_LOG(LogTheater, Warning, TEXT("Battle music: no orchestra in this battle (%s)."), Read.IsValid() ? *Read->Fault : TEXT("nothing was read"));
			return;
		}
		Read->Core.Tell(Told);
		Read->Core.SetLevel(Gain, 0.05f);
		if (!Stream.Play(World.Get(), [Read](float* Out, int32 Frames)
			{
				const uint64 From = FPlatformTime::Cycles64();
				Read->Core.Render(Out, Frames);
				Read->Cost.Add(From, Frames);
			}, true))
		{
			bFailed = true;
			UE_LOG(LogTheater, Warning, TEXT("Battle music: no orchestra in this battle (the game has no sound)."));
			return;
		}
		Made = Read;
		UE_LOG(LogTheater, Display, TEXT("Battle music: the orchestra takes its place (%s), its files read in %.0f ms, at %.2f."), BattleSoundtrack::SceneName(Scene), Read->Took * 1000.0, Gain);
	}
	if (Made.IsValid())
	{
		const char* Doing = Made->Core.Doing();
		if (!DoingWas || std::strcmp(Doing, DoingWas) != 0)
		{
			UE_LOG(LogTheater, Display, TEXT("Battle music: %s, from bar %d (the player's side %.2f to breaking, the enemy %.2f, the fight %.2f)."),
				UTF8_TO_TCHAR(Doing), Made->Core.Bar() + 1, Told.OwnBreak, Told.EnemyBreak, Told.Meter);
			DoingWas = Doing;
		}
	}
}

void FBattleOrchestra::Tell(const BattleScore::Fortunes& F)
{
	Told = F;
	if (F.Ended != BattleScore::Result::Open && EndedAt < 0.0)
	{
		EndedAt = FPlatformTime::Seconds();
	}
	if (Made.IsValid())
	{
		Made->Core.Tell(F);
	}
	Tick();
}

void FBattleOrchestra::SetLevel(int32 Setting, float InGain, float Seconds)
{
	const double Db = Numbers.MusicDb + (Setting <= 0 ? Numbers.SoftDb : Setting >= 2 ? Numbers.FullDb : 0.0);
	Gain = InGain * BattleSoundtrack::FromDb(Db);
	if (Made.IsValid())
	{
		Made->Core.SetLevel(Gain, Seconds);
	}
}

void FBattleOrchestra::Stop(float FadeSeconds)
{
	if (Made.IsValid() && Stream.IsUp())
	{
		UE_LOG(LogTheater, Display, TEXT("Battle music: the orchestra leaves: %s."), *Made->Cost.Say());
	}
	Stream.Stop(FadeSeconds);
}

bool FBattleOrchestra::IsOver() const
{
	// (the closing pieces are under half a minute long: past a minute the sound engine has stopped asking for frames)
	return bFailed || (HasEnded() && ((Made.IsValid() && Made->Core.IsOver()) || FPlatformTime::Seconds() - EndedAt > 60.0));
}

double FBattleOrchestra::BackDb() const
{
	if (!Made.IsValid())
	{
		return 0.0;
	}
	const char* Doing = Made->Core.Doing();
	return std::strcmp(Doing, "song") == 0 ? Numbers.SongBackDb : std::strcmp(Doing, "loss") == 0 ? Numbers.LossBackDb : std::strcmp(Doing, "end") == 0 ? Numbers.EndBackDb : 0.0;
}

// ---- A battle's music and background ----------------------------------------------------------------------------

struct FBattleSoundtrack::FAir
{
	BattleAtmosphere::Mixer Core;
	BattleSoundtrack::FCost Cost;
	FString Missing;
	int32 Loops = 0;
	double Took = 0.0;
};

FBattleSoundtrack::~FBattleSoundtrack()
{
	Close();
}

bool FBattleSoundtrack::IsWanted()
{
	return BattleSoundtrack::MusicAsked() || BattleSoundtrack::AirAsked();
}

void FBattleSoundtrack::OpenAir()
{
	using namespace BattleSoundtrack;
	FString Text;
	Numbers = Read(Text);
	if (!AirAsked())
	{
		return;
	}
	ReadingAir = Async(EAsyncExecution::ThreadPool, [Text]() -> TSharedPtr<FAir, ESPMode::ThreadSafe>
	{
		const double From = FPlatformTime::Seconds();
		TSharedPtr<FAir, ESPMode::ThreadSafe> Out = MakeShared<FAir, ESPMode::ThreadSafe>();
		std::string Why;
		if (!Text.IsEmpty())
		{
			Out->Core.R.Read(TCHAR_TO_UTF8(*Text), Why);
		}
		for (int32 Bed = 0; Bed < BattleAtmosphere::Beds; ++Bed)
		{
			const FString Name(UTF8_TO_TCHAR(BattleAtmosphere::BedName[Bed]));
			std::vector<uint8_t> Bytes;
			if (ReadBytes(Name, Bytes) && Out->Core.SetBed(static_cast<BattleAtmosphere::Bed>(Bed), std::move(Bytes), Why))
			{
				++Out->Loops;
			}
			else
			{
				Out->Missing += (Out->Missing.IsEmpty() ? TEXT("") : TEXT(", ")) + Name;
			}
		}
		Out->Took = FPlatformTime::Seconds() - From;
		return Out;
	});
}

void FBattleSoundtrack::HoldSea(UObject* WorldContext)
{
	// (the land and air battles' own limiter, with their numbers: AAirBattle's note on them)
	USubmixEffectDynamicsProcessorPreset* Made = NewObject<USubmixEffectDynamicsProcessorPreset>();
	FSubmixEffectDynamicsProcessorSettings Settings;
	Settings.DynamicsProcessorType = ESubmixEffectDynamicsProcessorType::Limiter;
	Settings.PeakMode = ESubmixEffectDynamicsPeakMode::Peak;
	Settings.LinkMode = ESubmixEffectDynamicsChannelLinkMode::Peak;
	Settings.ThresholdDb = static_cast<float>(Numbers.SeaCeilingDb);
	Settings.bAnalogMode = false;
	Settings.LookAheadMsec = 1.0f;
	Settings.AttackTimeMsec = 0.02f;
	Settings.ReleaseTimeMsec = 500.0f;
	Settings.InputGainDb = 0.0f;
	Settings.OutputGainDb = 0.0f;
	Settings.KneeBandwidthDb = 0.0f;
	Made->Settings = Settings;
	Made->SetSettings(Settings);
	UAudioMixerBlueprintLibrary::AddMasterSubmixEffect(WorldContext, Made);
	Made->SetSettings(Settings); // (again once the effect is made: a preset's first effect fills its copy anew)
	SeaCeiling = TStrongObjectPtr<USoundEffectSubmixPreset>(Made);
	SeaWorld = WorldContext;
}

void FBattleSoundtrack::Tick(UObject* WorldContext, const FTold& Told, double Real)
{
	using namespace BattleSoundtrack;
	if (!bOpened)
	{
		bOpened = true;
		OpenAir();
		const UWorld* Here = WorldContext ? WorldContext->GetWorld() : nullptr;
		Mode = Here ? Cast<ACampaignGameMode>(Here->GetAuthGameMode()) : nullptr;
		bMusic = Told.bMusic && Mode.IsValid() && Mode->BeginLayeredScore(Told.Around.Where);
		if (Told.Around.Where == BattleAtmosphere::Scene::Sea)
		{
			HoldSea(WorldContext);
		}
	}

	// The music, and how far the battle's own sounds stand back under it.
	double Want = BackWant;
	if (bMusic && Mode.IsValid())
	{
		BattleScore::Fortunes F;
		F.bMet = Told.Around.bMet;
		F.Meter = Told.Around.Meter;
		F.OwnBreak = Told.OwnBreak;
		F.EnemyBreak = Told.EnemyBreak;
		F.Ended = Told.Ended;
		Mode->TellLayeredScore(F, Told.DipDb * Numbers.DipShare);
		// (once the closing piece has been heard out the battle's sounds stay where they stood under it, for the after card)
		Want = Mode->IsLayeredScoreUp() ? Mode->LayeredScoreBackDb() : Told.Ended != BattleScore::Result::Open ? BackWant : 0.0;
	}
	if (Want != BackWant)
	{
		BackRate = FMath::Abs(Want - Back) / FMath::Max(0.05, Want < Back ? Numbers.BackSeconds : Numbers.ReturnSeconds);
		BackWant = Want;
	}
	Back += FMath::Clamp(BackWant - Back, -BackRate * Real, BackRate * Real);

	// The background.
	if (!Air.IsValid() && ReadingAir.IsValid() && ReadingAir.IsReady())
	{
		TSharedPtr<FAir, ESPMode::ThreadSafe> Read = ReadingAir.Get();
		ReadingAir = TFuture<TSharedPtr<FAir, ESPMode::ThreadSafe>>();
		if (!Read.IsValid() || Read->Loops == 0)
		{
			UE_LOG(LogTheater, Warning, TEXT("Battle background: none of its loops is in Content/Data/Score: battles sound as before."));
		}
		else
		{
			Read->Core.Tell(Told.Around);
			if (AirStream.Play(WorldContext, [Read](float* Out, int32 Frames)
				{
					const uint64 From = FPlatformTime::Cycles64();
					Read->Core.Render(Out, Frames);
					Read->Cost.Add(From, Frames);
				}, false))
			{
				Air = Read;
				UE_LOG(LogTheater, Display, TEXT("Battle background: %d of %d loops read in %.0f ms (%s)%s%s."), Read->Loops, static_cast<int32>(BattleAtmosphere::Beds), Read->Took * 1000.0,
					SceneName(Told.Around.Where), Read->Missing.IsEmpty() ? TEXT("") : TEXT("; not there: "), *Read->Missing);
			}
		}
	}
	if (Air.IsValid())
	{
		Air->Core.Tell(Told.Around);
		Air->Core.SetLevel(FromDb(Numbers.AirDb + Back + Told.DipDb) * Told.Ear, 0.05f);
		Lived += Real;
		if (Lived >= LogAt)
		{
			LogAt = Lived + 20.0;
			FString Heard;
			for (int32 Bed = 0; Bed < BattleAtmosphere::Beds; ++Bed)
			{
				if (const float Level = Air->Core.LevelOf(static_cast<BattleAtmosphere::Bed>(Bed)); Level > 0.01f)
				{
					Heard += FString::Printf(TEXT(" %s %+.0f dB"), UTF8_TO_TCHAR(BattleAtmosphere::BedName[Bed]), 20.0 * FMath::LogX(10.0, static_cast<double>(Level)));
				}
			}
			UE_LOG(LogTheater, Display, TEXT("Battle background:%s; stands back %.1f dB."), Heard.IsEmpty() ? TEXT(" silent") : *Heard, Back + Told.DipDb);
		}
	}
}

float FBattleSoundtrack::BackShare() const
{
	return Back < 0.0 ? BattleSoundtrack::FromDb(Back) : 1.0f;
}

void FBattleSoundtrack::Close()
{
	if (Air.IsValid() && AirStream.IsUp())
	{
		UE_LOG(LogTheater, Display, TEXT("Battle background: ended: %s."), *Air->Cost.Say());
	}
	AirStream.Stop(0.6f);
	if (SeaCeiling.IsValid() && SeaWorld.IsValid())
	{
		UAudioMixerBlueprintLibrary::RemoveMasterSubmixEffect(SeaWorld.Get(), SeaCeiling.Get());
	}
	SeaCeiling.Reset();
	if (bMusic && Mode.IsValid())
	{
		Mode->StopBattleScore();
	}
	bMusic = false;
	Back = BackWant = 0.0;
}
