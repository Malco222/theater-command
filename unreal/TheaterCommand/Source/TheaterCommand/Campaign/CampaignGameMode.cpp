#include "Campaign/CampaignGameMode.h"
#include "Campaign/TheaterSpeed.h"
#include "Battle/AirBattle.h"
#include "Battle/LandBattle.h"
#include "Battle/AirStage.h"
#include "Battle/MonthSeaScene.h"
#include "Battle/SeaBattle.h"

#include "Campaign/CampaignFlags.h"
#include "ImageUtils.h"

#include "Campaign/CampaignCameraPawn.h"
#include "Campaign/CampaignEnvironment.h"
#include "Campaign/CampaignHUD.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignPhotographer.h"
#include "Campaign/CampaignPlayerController.h"
#include "Campaign/CampaignSession.h"
#include "Campaign/SaveKeeping.h"
#include "TheaterCommand.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Async/Async.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "HAL/PlatformMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"

ACampaignGameMode::ACampaignGameMode()
{
	DefaultPawnClass = ACampaignCameraPawn::StaticClass();
	PlayerControllerClass = ACampaignPlayerController::StaticClass();
	HUDClass = ACampaignHUD::StaticClass();
}

namespace
{
	void SetRenderSetting(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(Value, ECVF_SetByCode);
		}
	}

	/**
	 * The campaign table is one large model under steady light, seen from above. Unreal's bounced-light
	 * system (Lumen) costs about a third of every frame and adds nothing that can be seen here, so the
	 * campaign runs without it. Battles, which are full scenes, will choose for themselves.
	 */
	void ApplyCampaignRendering()
	{
		SetRenderSetting(TEXT("r.DynamicGlobalIlluminationMethod"), 0);
		SetRenderSetting(TEXT("r.ReflectionMethod"), 2); // reflections from what is on screen
		// (But nothing is traced for them: the only thing on screen the rippled sea could mirror was a flag standing
		// over it, and that came out as a pale speckled patch on the water beside every fleet.)
		SetRenderSetting(TEXT("r.SSR.Quality"), 0);
		// The table is one very large model that is not yet in the form Unreal's shadow system likes best,
		// and from high above it says so on screen. The shadows are right; the note is switched off.
		SetRenderSetting(TEXT("r.Shadow.Virtual.AllowScreenOverflowMessages"), 0);
		// The upscaler one step below its costliest setting: the picture is the same to the eye and the frame is quicker.
		SetRenderSetting(TEXT("sg.AntiAliasingQuality"), 2);
	}

	/** Opens the game in a window that suits the screen it is on, unless the command line asks for a size ("-TheaterWindow=1600x1000"). */
	void ApplyWindow()
	{
		UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		if (!Settings)
		{
			return;
		}
		FIntPoint Size(0, 0);
		FString Asked;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterWindow="), Asked))
		{
			FString Width, Height;
			if (Asked.Split(TEXT("x"), &Width, &Height))
			{
				Size = FIntPoint(FCString::Atoi(*Width), FCString::Atoi(*Height));
			}
		}
		bool bSuited = false;
		if (Size.X < 640 || Size.Y < 400)
		{
			// (18 November 2026. The window took 86 and 84 hundredths of the screen. On Brian's Mac, whose screen is 1470
			// by 924 points under the menu bar, that is 1264 by 776: every card and every line of type at 78 hundredths of
			// the 1600 by 1000 frame the game is drawn and reviewed at, and the small type about seven points high. It
			// takes nearly all of the screen now, leaving room for the window's own title bar: 1440 by 878 there, and
			// the type an eighth larger. "-TheaterWindow=1264x776" opens it as it was.)
			const FIntPoint Desktop = Settings->GetDesktopResolution();
			// (no upper limit of its own: where the game is drawn at the panel's fine pixels the screen is counted in
			// those, 2940 by 1880 on his Mac, and a limit of 2240 by 1260 made the window a small one)
			Size.X = FMath::Max(FMath::RoundToInt32(Desktop.X * 0.98f), 1100);
			Size.Y = FMath::Max(FMath::RoundToInt32(Desktop.Y * 0.95f), 700);
			bSuited = true;
		}
		Settings->SetScreenResolution(Size);
		Settings->SetFullscreenMode(EWindowMode::Windowed);
		Settings->ApplyResolutionSettings(false);
		{
			// (said in the log, so that the size a player really plays at is known: the test pictures are 1600 by 1000,
			// and for a long time nobody had looked at the game at the size of his own window)
			const FIntPoint Desktop = Settings->GetDesktopResolution();
			UE_LOG(LogTheater, Display, TEXT("Window: the screen is %d by %d and the game's window %d by %d%s"), Desktop.X, Desktop.Y, Size.X, Size.Y,
				bSuited ? TEXT(" (98 and 95 hundredths of the screen)") : TEXT(" (asked for on the command line)"));
		}
	}
}

void ACampaignGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	ApplyCampaignRendering();
	ApplyWindow();
	// (The engine writes messages of its own across the screen: "Preparing Shaders" the first time a paint is used,
	// and how to turn such messages off. They are not for a player: the game shows none. "-TheaterEngineMessages"
	// leaves them on.)
	if (!FParse::Param(FCommandLine::Get(), TEXT("TheaterEngineMessages")))
	{
		GAreScreenMessagesEnabled = false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// (Loading, 25 December 2026: tc.Speed.RulesAhead, 0 as it comes.) The rules read their book beside the table's
	// building, where the game waited for it after the table before: FCampaignSession::BeginRulesAhead.
	FCampaignSession::BeginRulesAhead();
	World->SpawnActor<ACampaignEnvironment>(FVector::ZeroVector, FRotator::ZeroRotator);
	Table = World->SpawnActor<ACampaignMapActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (Table && Table->BuildMap())
	{
		Session = MakeShared<FCampaignSession>();
		FString Error;
		if (!Session->Prepare(Error))
		{
			UE_LOG(LogTheater, Error, TEXT("The rules could not be started: %s"), *Error);
		}
		else
		{
			// (The front door, 25 November 2026.) Each map keeps its own wars: the files are put in order once, now that
			// the rules can say which map a war was saved on, and before any war can be begun or saved.
			SettleAutosaves();
		}
		// Normally the opening screen asks which campaign to play. "-TheaterNation=FRA" on the command line skips it
		// and starts the grand campaign as that country in September 1939.
		FString Human;
		if (FParse::Value(FCommandLine::Get(), TEXT("TheaterNation="), Human))
		{
			StartCampaign(Human, 1, TEXT("grand"));
		}
	}
	FCampaignSession::DropRulesAhead(); // (tc.Speed.RulesAhead: begun, and no table stood to want it)

	// "-TheaterFlags=<file.png>" on the command line saves every flag on one sheet, for checking them.
	FString FlagSheet;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterFlags="), FlagSheet))
	{
		TArray<FString> Tags = CampaignFlags::KnownTags();
		Tags.Sort();
		const int32 PerRow = 7, Gap = 16, W = CampaignFlags::SizeX * 3 / 4, H = CampaignFlags::SizeY; // shown three by two
		const int32 SheetRows = (Tags.Num() + PerRow - 1) / PerRow;
		const int32 SheetW = PerRow * (W + Gap) + Gap, SheetH = SheetRows * (H + Gap) + Gap;
		TArray<FColor> Sheet;
		Sheet.Init(FColor(70, 70, 70), SheetW * SheetH);
		for (int32 Index = 0; Index < Tags.Num(); ++Index)
		{
			TArray<FLinearColor> Pixels;
			CampaignFlags::Paint(Tags[Index], FLinearColor::Gray, Pixels);
			const int32 X0 = Gap + (Index % PerRow) * (W + Gap), Y0 = Gap + (Index / PerRow) * (H + Gap);
			for (int32 Y = 0; Y < H; ++Y)
			{
				for (int32 X = 0; X < W; ++X)
				{
					Sheet[(Y0 + Y) * SheetW + X0 + X] = Pixels[Y * CampaignFlags::SizeX + X * CampaignFlags::SizeX / W].ToFColor(true);
				}
			}
		}
		FImageUtils::SaveImageByExtension(*FlagSheet, FImageView(Sheet.GetData(), SheetW, SheetH));
		UE_LOG(LogTheater, Display, TEXT("Flags: %s on %s"), *FString::Join(Tags, TEXT(" ")), *FlagSheet);
	}

	// "-TheaterShots=<folder>" on the command line takes a set of pictures of the table and quits.
	// (A scene that takes its own pictures, "-TheaterAirBattle=" or "-TheaterStage=", leaves the photographer at home.
	// Given beside them, "-TheaterShots=" still makes the run a picture run: its own save, the player's options and
	// campaign left alone.)
	FString ShotFolder;
	const bool bSceneTakesThem = FCString::Strifind(FCommandLine::Get(), TEXT("TheaterAirBattle=")) != nullptr
		|| FCString::Strifind(FCommandLine::Get(), TEXT("TheaterStage=")) != nullptr
		|| FCString::Strifind(FCommandLine::Get(), TEXT("TheaterLandBattle=")) != nullptr
		|| FCString::Strifind(FCommandLine::Get(), TEXT("TheaterLandLive=")) != nullptr
		|| FCString::Strifind(FCommandLine::Get(), TEXT("TheaterLandTicket=")) != nullptr
		|| FCString::Strifind(FCommandLine::Get(), TEXT("TheaterSeaBattle=")) != nullptr
		|| FCString::Strifind(FCommandLine::Get(), TEXT("TheaterSeaLive=")) != nullptr;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), ShotFolder) && !bSceneTakesThem)
	{
		if (ACampaignPhotographer* Photographer = World->SpawnActor<ACampaignPhotographer>())
		{
			Photographer->Begin(ShotFolder);
		}
	}

	// "-TheaterStage=oahu" (or "midway", "midway-fleet") raises a set piece's stage alone and plays a strike on it
	// (ruling 238): with "-TheaterStageShots=<folder>" it takes its pictures there and quits.
	FString StageKey;
	if (AAirStage::WantsTest(StageKey))
	{
		if (AAirStage* Stage = World->SpawnActor<AAirStage>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			Stage->BeginTest(StageKey);
		}
	}

	// "-TheaterAirBattle=oahu" (or "midway-fleet") plays a recorded air battle in the 3D scene (ruling 238; the recordings
	// are Content/Data/AirBattles, written by tools/air-record): with "-TheaterAirBattleShots=<folder>" it takes the art
	// director's pictures there and quits. (No campaign-screen button until the playtester passes it: ruling 217.)
	FString AirKey;
	if (AAirBattle::WantsReplay(AirKey))
	{
		if (AAirBattle* Air = World->SpawnActor<AAirBattle>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			Air->ReplayWhenReady(AirKey);
		}
	}

	// "-TheaterLandBattle=normandy-1944" plays a recorded ground battle in the 3D scene (release 2; the recordings are
	// Content/Data/LandBattles, written by Tools/land_record): with "-TheaterLandBattleShots=<folder>" it takes the art
	// director's pictures there and quits.
	FString LandKey;
	if (ALandBattle::WantsReplay(LandKey))
	{
		if (ALandBattle* Land = World->SpawnActor<ALandBattle>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			Land->ReplayWhenReady(LandKey);
		}
	}

	// "-TheaterLandLive=normandy-1944" fights a set piece live in the same scene, the player its general (release 2):
	// "-TheaterLandSide=att" (the default), "def" or "none" (a film); "-TheaterLandNoDeploy" skips the setup step.
	FString LiveKey, LiveLook;
	if (LandKey.IsEmpty() && ALandBattle::WantsLive(LiveKey))
	{
		if (ALandBattle* Land = World->SpawnActor<ALandBattle>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			Land->LiveWhenReady(LiveKey);
		}
	}
	// "-TheaterLandTicket=<file>": a campaign battle's look (TC.battleLook's answer) or ticket fought live the same way, the
	// test path for the campaign's battles opened in the land rules (release 2, the production lead's (a)).
	else if (LandKey.IsEmpty() && ALandBattle::WantsLiveTicket(LiveLook))
	{
		if (ALandBattle* Land = World->SpawnActor<ALandBattle>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			Land->LiveTicketWhenReady(LiveLook);
		}
	}

	// "-TheaterSeaBattle=two-lines" (or "light-ships", "samar") plays a recorded fleet action in the 3D scene (the ship
	// behaviour plan's B0; the recordings are Content/Data/SeaBattles, written by tools/sea-record): with
	// "-TheaterSeaBattleShots=<folder>" it takes the art director's pictures there and quits. (No campaign-screen button:
	// the live battle comes with the shared wiring.)
	FString SeaKey;
	if (ASeaBattle::WantsReplay(SeaKey))
	{
		if (ASeaBattle* Sea = World->SpawnActor<ASeaBattle>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			Sea->ReplayWhenReady(SeaKey);
		}
	}
	// "-TheaterSeaLive=<file>": a battle of his own at sea, fought by hand in the same scene (release 2, Battle/SEA-LIVE.md);
	// the file is customSeaStart's spec. The Mac's check: with "-TheaterSeaLiveDrive=<file>" it plays itself.
	FString SeaSpec;
	if (SeaKey.IsEmpty() && ASeaBattle::WantsLive(SeaSpec))
	{
		if (ASeaBattle* Sea = World->SpawnActor<ASeaBattle>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			Sea->LiveWhenReady(SeaSpec);
		}
	}

	// (D1, ruling 241) The month's submarine scene, opened with the month in a played campaign (Battle/MonthSeaScene): the
	// rules asked as the month's card lies open, the scene played once it is put away. "-TheaterSubScene=all|mine|never|off"
	// sets the viewer's setting for a run (Saved/Campaign/subscene.json keeps the player's), and asks for it in a test run.
	if (AMonthSeaScene::IsWanted())
	{
		World->SpawnActor<AMonthSeaScene>(FVector::ZeroVector, FRotator::ZeroRotator);
	}
}

void ACampaignGameMode::LayOutWar()
{
	THEATER_SPEED_SCOPE(LayOutWar); // (release 2, map run 7: the campaign's first laying, apart from a month's turn in the speed log)
	LaySteps.Reset();
	const bool bSteps = bLayInSteps;
	bLayInSteps = false;
	if (!Table || !Session.IsValid() || !Session->IsRunning())
	{
		return;
	}
	Table->ReadPieces(Session->GetView()); // (tc.Speed.PiecesTogether: the pieces' model files, read on other threads while the land and the towns are laid)
	// (Release 2, tc.Speed.WarSpread: in map run 8 the war's first laying took 1.2 to 1.4 s of one frame.) The laying in
	// its steps, in the order it was always laid. Each reads the session's picture as the step is taken: nothing changes
	// it between them, for the opening's plate stands over the map and no order is taken until the war is entered.
	// The rivers and railways the rules know are laid on the table, then the war as it stands.
	LaySteps.Emplace([this]()
	{
		Table->SetLand(Session->Land());
	});
	LaySteps.Emplace([this]()
	{
		Table->SetTownPlots(Session->GetView().PageIds.Contains(TEXT("towns")));
		Table->SetTowns(Session->Towns());
	});
	LaySteps.Emplace([this]()
	{
		const FCampaignView& Now = Session->GetView();
		Table->SetInkAllowed(false); // (the table laid out as the campaign stands: nothing seeps in)
		Table->SetHolders(Now.RegionHolder, Now.League, Now.RegionOwner, Now.SiegePaint);
		Table->ForgetFleetPlaces(); // (the 1.5 patch, ships that sail: the fleets of the war laid out are found where they are, not sailed there)
	});
	LaySteps.Emplace([this]()
	{
		const FCampaignView& Now = Session->GetView();
		Table->ShowArmies(Now, TArray<FCorpsMove>());
		Table->ShowAgents(Now); // (ruling 153: his agents, in a campaign taken up again)
	});
	LaySteps.Emplace([this]()
	{
		const FCampaignView& Now = Session->GetView();
		Table->ShowWorks(Now.BridgesDown, Now.RailsCut);
		Table->ShowCuts(Now.Cuts);
		const bool bStandOnce = TheaterSpeed::MonthQuick() && Now.RegionWorks.Num() > 0; // (as ACampaignPlayerController::ShowWarRest has it)
		Table->ShowWorksGoing(Now.Going, !bStandOnce);
		if (bStandOnce)
		{
			Table->UseAirfields(Now.Airfields, false);
		}
		Table->ShowBuildings(Now.RegionWorks);
		Table->ShowAirfieldSigns(Now.Airfields);
		Table->ShowLanes(Now.Lanes);
		Table->ShowColumns(Now.Columns, Now.Dumps); // (release 2, columns.ts and logistics.ts: a war read in showed no supply columns until its next picture, and kept those of the war before)
		Table->ShowFreeCapitals(Now.FreeCapitals);
		Table->ShowShroud(Now.Unseen, Now.Glimpsed);
		Table->ShowMud(Now.bMud ? Now.WeatherGround : TArray<int32>());
		Table->ShowSkies(Now.Skies); // (release 2, weather.ts: none with the weather off)
	});
	LaySteps.Emplace([this]()
	{
		Table->SetSeason(Session->GetView().Turn);
	});
	LaySteps.Emplace([this]()
	{
		// (and what the war has left on the table: works in hand, scars, sieges, and who keeps the blackout)
		const FCampaignView& Now = Session->GetView();
		Table->ShowCivic(Now.Civic);
		Table->ShowScars(Now.Scars);
		Table->ShowSieges(Now.Sieges);
		Table->ShowBombed(Now.Bombed);
		Table->ShowWorksLeft(Now.WorksLeft);
		Table->ShowWrecked(Now.Wrecked);
		Table->SetWarAtNight(Now.Blackout, Now.Fronts);
		Table->ShowFrontLine(Now.Wars, Now.Human);
		Table->ShowWrecks(Now.Wrecks, Now.Turn);
		Table->ShowIdle(Now.Cold);
		Table->ShowPrizes(Now.Prizes);
	});
	LaySteps.Emplace([this]()
	{
		// (tc.Speed.ModelWarm) the model files the table could ask for are queued in the load, read on another thread, and not in some month's frame
		Table->WarmModels(Session->GetView());
	});
	LaySteps.Emplace([this]()
	{
		// (release 2, map run 7: tc.Speed.SidesKept) the sides view laid out of sight now, in the load, not on the first press
		Table->WarmSides(Session->GetView().RegionStanding);
		// (tc.Speed.SkyAside) The weather's sky, asked for four steps ago and worked out on another thread since, lies
		// before the plate is lifted (and, where the war is laid at once, in this same frame as it always did).
		Table->SettleSky();
	});
	if (!bSteps)
	{
		for (const TFunction<void()>& Step : LaySteps)
		{
			Step();
		}
		LaySteps.Reset();
	}
}

bool ACampaignGameMode::LayNextStep()
{
	if (LaySteps.Num() == 0)
	{
		return false;
	}
	THEATER_SPEED_SCOPE(LayWarStep); // (tc.Speed.WarSpread: one step of a war's laying, a frame each)
	const TFunction<void()> Step = MoveTemp(LaySteps[0]);
	LaySteps.RemoveAt(0);
	if (Table && Session.IsValid() && Session->IsRunning())
	{
		Step();
	}
	return true;
}

bool ACampaignGameMode::StartCampaign(const FString& Human, int32 From, const FString& ViewMode, int32 Seed, const FString& Level, const FString& Depth, int32 History, bool bFirstCommand)
{
	FString Error;
	// (Rules 84.3.3) bFirstCommand: the campaign the door's FIRST COMMAND opens, which the rules mark as its own.
	if (!Session.IsValid() || !Session->Begin(Human, From, ViewMode, Seed, Error, Level, Depth, History, bFirstCommand))
	{
		UE_LOG(LogTheater, Error, TEXT("The campaign could not start: %s"), *Error);
		return false;
	}
	LayOutWar();
	return true;
}

FString ACampaignGameMode::SaveFile()
{
	// (The front door, 25 November 2026.) Each map keeps its own campaign: this is the file of the map the table laid.
	// With the whole world off it is campaign.json, as it always was.
	return SaveFileOf(FCampaignMapData::ChartChoice().bWholeLaid);
}

FString ACampaignGameMode::SaveFileOf(bool bWhole)
{
	// A run that only takes pictures keeps its own save, so that it never writes over the player's campaign.
	FString Shots;
	const bool bPictures = FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Shots, false);
	// (The front door.) The whole world's war is kept beside the smaller map's, never over it: a change of map under
	// OPTIONS loses nothing, and CONTINUE picks up the war of the map that is on the table.
	if (bWhole)
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Campaign"), bPictures ? TEXT("campaign-pictures-whole.json") : TEXT("campaign-whole.json"));
	}
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Campaign"), bPictures ? TEXT("campaign-pictures.json") : TEXT("campaign.json"));
}

void ACampaignGameMode::SettleAutosaves()
{
	// (The front door, 25 November 2026.) Before each map had its own file, the game kept every war in campaign.json,
	// the whole world's too (a development run with -TheaterFar, or stage.json "far"). Such a war belongs in the whole
	// world's file now. It is moved there where that file holds nothing; where it holds a war already, this one is
	// kept as a saved war instead (once: not again while it is still kept word for word). Nothing is deleted. A game
	// whose campaign.json holds a war of the smaller map, or none, does nothing here.
	const FChartChoice& Laid = FCampaignMapData::ChartChoice();
	const FString Small = SaveFileOf(false), Whole = SaveFileOf(true);
	FString Text;
	bool bWholeInSmall = false;
	// (Only a war saved on the wider chart can be the whole world's, and such a war says "world":1: one saved on
	// Europe alone is not asked about.)
	if (Session.IsValid() && FPaths::FileExists(Small) && FFileHelper::LoadFileToString(Text, *Small) && Text.Contains(TEXT("\"world\":1")))
	{
		const FSaveChart Peeked = Session->PeekChart(Text);
		bWholeInSmall = Peeked.bValid && Peeked.Chart == TEXT("whole");
	}
	if (bWholeInSmall)
	{
		FSavedWar Kept;
		if (!FPaths::FileExists(Whole) && IFileManager::Get().Move(*Whole, *Small, false, true))
		{
			bWholeInSmall = false; // (it is in its own place now)
			UE_LOG(LogTheater, Display, TEXT("Each map keeps its own wars: the whole-world war that was kept in %s is now kept in %s."), *Small, *Whole);
		}
		else if (IsFileKeptAsWar(Small))
		{
			// (It is already among the saved wars, word for word, from an earlier start: nothing of it can be lost.)
		}
		else if (WriteSavedWar(Text, Kept))
		{
			UE_LOG(LogTheater, Display, TEXT("Each map keeps its own wars: the whole-world war kept in %s is kept as the saved war %s as well, for %s holds another."), *Small, *Kept.Id, *Whole);
		}
		else
		{
			// Neither place would take it (a full disk, or a folder that cannot be written). It is left exactly where it
			// is, and while that stands this run keeps no campaign of its own in that file (SaveCampaign), so that the
			// war in it is still there at the next start, when this is tried again.
			bWholeWarStranded = true;
			UE_LOG(LogTheater, Warning, TEXT("The whole-world war kept in %s could neither be moved to %s nor kept as a saved war. It is left where it is, and this run keeps no campaign of its own in that file."), *Small, *Whole);
		}
	}
	// Whether the OTHER map has a war kept: the opening screen says so beside CONTINUE, and how to go on with it.
	// (A whole-world war still in the smaller map's file is not a war of the smaller map: it is among the saved wars.)
	FString Shots;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Shots, false))
	{
		return; // (a run that takes pictures says nothing of the other map, so that its pictures come out the same every time)
	}
	const FString& Other = Laid.bWholeLaid ? Small : Whole;
	if (IFileManager::Get().FileSize(*Other) <= 0 || (Laid.bWholeLaid && bWholeInSmall))
	{
		return;
	}
	// Which map that war was saved on, asked of the war itself and not guessed from this run's: a map's file holds the
	// wars begun on it, and a historical scenario, which is fought on Europe's map on any table, is kept there too.
	FString OtherText;
	const FSaveChart OtherPeek = Session.IsValid() && FFileHelper::LoadFileToString(OtherText, *Other) ? Session->PeekChart(OtherText) : FSaveChart();
	const FString Word = OtherPeek.bValid ? OtherPeek.Chart : FString();
	OtherMapWar = FString::Printf(TEXT("A war on %s is kept."), Word == TEXT("whole") ? TEXT("the whole-world map")
		: Word == TEXT("americas") ? TEXT("the map of Europe and the Americas")
		: Word == TEXT("europe") ? TEXT("the map of Europe alone") : TEXT("the game's other map"));
	// The file it is in is the other map's, so the row is switched the other way to reach it. Whether that would lay the
	// ground that war was fought on: a war of Europe alone is laid on any table, and any other war wants its own map.
	bOtherMapWhole = !Laid.bWholeLaid;
	const FString Would = bOtherMapWhole ? FString(TEXT("whole")) : FString(Laid.bWideAsked ? TEXT("americas") : TEXT("europe"));
	// (A build with no chart of the whole world cannot lay the whole world's file at all, whatever war is in it: that
	// is said in its own words, for a war of Europe alone has its ground on every table.)
	bOtherMapNoChart = bOtherMapWhole && !FCampaignMapData::HasWholeChart();
	bOtherWarWhole = Word == TEXT("whole");
	bOtherMapReachable = (Word.IsEmpty() || Word == TEXT("europe") || Word == Would) && !bOtherMapNoChart;
}

FString ACampaignGameMode::OtherMapNote() const
{
	// (What happened to this map's own war comes before any word of the other map's.)
	if (!SaveTrouble.IsEmpty() || !KeptNote.IsEmpty())
	{
		return SaveTrouble.IsEmpty() ? KeptNote : SaveTrouble;
	}
	if (bWholeWarStranded && !FCampaignMapData::ChartChoice().bWholeLaid)
	{
		// (A whole-world war sits where this map's war belongs and could be put nowhere else: SettleAutosaves. While
		// that stands the game keeps no war of this map by itself, SaveCampaign, and the player is told so here, on the
		// line beside CONTINUE, before he begins one. It comes before any word of the other map's war.)
		return FString(TEXT("A whole-world war is kept where this map's war belongs and could not be moved, so a war begun here will not be kept by itself. Make room on the disk: the game tries again at each month's end."));
	}
	if (OtherMapWar.IsEmpty())
	{
		return FString();
	}
	if (bOtherMapNoChart)
	{
		// (It is kept, and nothing has been done to it, but its file is the whole world's and this build has no such map.
		// A war of another map that is kept there, a historical scenario say, is not called a whole-world war.)
		return OtherMapWar + (bOtherWarWhole
			? TEXT(" It is a whole-world war, and this build has no whole-world map, so it cannot be continued here.")
			: TEXT(" It was saved among the whole-world map's wars, and this build has no whole-world map, so it cannot be continued here."));
	}
	if (!bOtherMapReachable)
	{
		// (It is kept, and nothing has been done to it, but neither map this game lays has the ground it was fought on.)
		return OtherMapWar + TEXT(" Neither map in this game has the ground it was fought on.");
	}
	if (FCampaignMapData::ChartKept() == bOtherMapWhole)
	{
		// (The row is switched that way already: telling him to switch what he has switched would not be true.)
		return OtherMapWar + TEXT(" Quit and start the game again to go on with it.");
	}
	return OtherMapWar + FString::Printf(TEXT(" To go on with it, switch 'The map: the whole world' %s in OPTIONS and start the game again."), bOtherMapWhole ? TEXT("ON") : TEXT("OFF"));
}

bool ACampaignGameMode::FitsTable(const FString& Text, FString& Why, FString* OutChart)
{
	// (The front door, 25 November 2026.) A war is continued on the map it was saved on. The rules say which map that
	// is, and whether it is the one they play (TC.peekChart): where it is not, the sentence is theirs. What they cannot
	// know is a table laid with Europe alone, which has not the provinces and seas of a war saved on a wider map
	// (rules version 74): that is judged here, as it always was. A war saved on Europe alone plays on any table, with
	// the world beyond as its backdrop.
	return FitsPeeked(Session.IsValid() ? Session->PeekChart(Text) : FSaveChart(), Text, Why, OutChart);
}

bool ACampaignGameMode::FitsPeeked(const FSaveChart& Peeked, const FString& Text, FString& Why, FString* OutChart) const
{
	// (FitsTable's judging, of what the rules answered: its own function since tc.Speed.ContinueAhead, which has that
	// answer before CONTINUE is pressed and judges it here, as CONTINUE will, before the rules are told to read the war.)
	const FChartChoice& Laid = FCampaignMapData::ChartChoice();
	if (!Peeked.bAsked)
	{
		// (Rules that cannot be asked, the stand-in's: judged as before the door, by the save's own mark. That mark
		// says a wider map but not which, so OutChart is "wider" for such a war: read, and not damaged.)
		const bool bWiderWar = Text.Contains(TEXT("\"world\":1"));
		if (OutChart)
		{
			*OutChart = bWiderWar ? FString(TEXT("wider")) : FString(TEXT("europe"));
		}
		if (bWiderWar && !Laid.bWideLaid)
		{
			Why = TEXT("That war was saved on the whole-world map, and this game is laid with Europe alone.");
			return false;
		}
		return true;
	}
	if (!Peeked.bValid)
	{
		Why = TEXT("That saved war could not be read.");
		return false;
	}
	if (OutChart)
	{
		*OutChart = Peeked.Chart;
	}
	if (Laid.bWideLaid && !Peeked.Now.IsEmpty() && Peeked.Now != Laid.LaidWord())
	{
		// (The rules play another map than the table laid: the opening screen says so, and no war is laid on the wrong ground.)
		Why = TEXT("The rules and the map do not agree, so no saved war is laid out. Quit and start the game again.");
		return false;
	}
	if (!Peeked.bFits)
	{
		// (The front door's mends.) The rules' sentence for a war of Europe and the Americas tells him to switch the map
		// row OFF. That lays Europe with the Americas only in a run started with -TheaterWorld: in any other, OFF lays
		// Europe alone, where such a war cannot be continued either, so the game says so in place of sending him round.
		if (Peeked.Chart == TEXT("americas") && !Laid.bWideAsked)
		{
			Why = TEXT("This war was saved on the map of Europe and the Americas, which this game does not lay, so it cannot be continued here.");
			return false;
		}
		Why = Peeked.Why.IsEmpty() ? FString(TEXT("That saved war could not be read.")) : Peeked.Why;
		return false;
	}
	if (!Laid.bWideLaid && Peeked.Chart != TEXT("europe"))
	{
		Why = Peeked.Chart == TEXT("whole")
			? TEXT("That war was saved on the whole-world map, and this game is laid with Europe alone.")
			: TEXT("That war was saved on the map of Europe and the Americas, and this game is laid with Europe alone.");
		return false;
	}
	return true;
}

void ACampaignGameMode::SaveCampaign(bool bAside)
{
	THEATER_SPEED_SCOPE(SaveCampaign); // (release 2, map run 7: the monthly save, written out, named in the speed log)
	if (!Session.IsValid() || !Session->IsRunning())
	{
		return;
	}
	if (bWholeWarStranded && !FCampaignMapData::ChartChoice().bWholeLaid)
	{
		// (The front door.) A whole-world war is still kept in this map's file, because it could be put nowhere else
		// (SettleAutosaves). Nothing of the player's is written over. Each time the campaign would be kept, the game
		// tries once more to keep that war as a saved war (the player may have made room on the disk since, or kept it
		// himself with SAVE's page): where that is done, this campaign is kept from here on as any other is. Where it
		// is not, this campaign is not kept by itself, and the opening screen says so (OtherMapNote).
		FString Stranded;
		FSavedWar Kept;
		WaitForSave();
		if (IsFileKeptAsWar(SaveFile()) || (FFileHelper::LoadFileToString(Stranded, *SaveFile()) && WriteSavedWar(Stranded, Kept)))
		{
			bWholeWarStranded = false;
			UE_LOG(LogTheater, Display, TEXT("The whole-world war kept in %s is among the saved wars now: the campaign is kept by itself again."), *SaveFile());
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("The campaign is not kept by itself: a whole-world war is still kept in %s and would be written over."), *SaveFile());
			return;
		}
	}
	const int32 Asked = ++SavesAsked;
	if (bAside && TheaterSpeed::SaveAside())
	{
		// (Release 2, tc.Speed.SaveAside.) The war written out on the rules' thread; its text onto the disk off this one.
		// A save asked after this one, at once or aside, is the one kept: this one is not written over it.
		const TWeakObjectPtr<ACampaignGameMode> Self(this);
		Session->SaveAside(true, [Self, Asked](FString Written)
		{
			ACampaignGameMode* Mode = Self.Get();
			if (Mode && Asked == Mode->SavesAsked && !Written.IsEmpty())
			{
				Mode->WriteSave(MoveTemp(Written));
			}
		});
		return;
	}
	FString Text = Session->Save();
	WaitForSave(); // (a save still being written is finished first, so that it never lands over this one)
	if (!Text.IsEmpty())
	{
		NoteSave(SaveWork(MoveTemp(Text))()); // (at once, on this thread: the game may be closing)
	}
}

void ACampaignGameMode::WriteSave(FString&& Text)
{
	THEATER_SPEED_SCOPE(SaveWrite);
	WaitForSave(); // (one at a time, in the order they were asked)
	SaveWriting = Async(EAsyncExecution::ThreadPool, SaveWork(MoveTemp(Text)));
}

namespace
{
	/** The disk as SaveKeeping asks for it. (IFileManager and FFileHelper are used on the save's worker thread as they were before.) */
	struct FSaveDisk
	{
		bool Write(const FString& Name, const FString& Text)
		{
			// (Its answer is false on a full disk. The size is asked as well: no save is shorter than its text.)
			return FFileHelper::SaveStringToFile(Text, *Name, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
				&& IFileManager::Get().FileSize(*Name) >= static_cast<int64>(Text.Len());
		}
		bool Move(const FString& To, const FString& From)
		{
			return IFileManager::Get().FileExists(*From) && IFileManager::Get().Move(*To, *From, true, true);
		}
		void Remove(const FString& Name)
		{
			IFileManager::Get().Delete(*Name, false, true, true);
		}
	};

	SaveKeeping::TFiles<FString> SaveFilesOf(const FString& Save)
	{
		const FString Stem = FPaths::Combine(FPaths::GetPath(Save), FPaths::GetBaseFilename(Save));
		return {Save, Save + TEXT(".writing"), Stem + TEXT("-before.json"), Stem + TEXT("-damaged.json")};
	}
}

TFunction<bool()> ACampaignGameMode::SaveWork(FString&& Text)
{
	// (Release 2; the playtester who tries to break the game, 26 December 2026.) Every save goes this way now: written
	// beside the last one and then put in its place (SaveKeeping.h), at a month's end on a worker thread and, when the
	// game is closed or the menu opened, on this one. The save it takes the place of is kept as the one before where it
	// is of another month, or of another war.
	SaveMark = Session.IsValid() ? FString::Printf(TEXT("%d %s"), Session->GetWarsBegun(), *Session->GetView().Date) : FString();
	const bool bKeepBefore = SaveMark != SavedMark;
	return [Written = MoveTemp(Text), Files = SaveFilesOf(SaveFile()), bKeepBefore, bDamaged = bSaveDamaged]()
	{
		FSaveDisk Disk;
		return SaveKeeping::Put(Disk, Files, Written, bKeepBefore, bDamaged);
	};
}

void ACampaignGameMode::NoteSave(bool bWritten)
{
	if (bWritten)
	{
		SavedMark = SaveMark;
		SaveTrouble.Empty();
		bTellSaveTrouble = bSaveDamaged = false;
		KeptFrom = 0;
		return;
	}
	const int64 Free = FreeDiskBytes();
	const bool bFull = Free >= 0 && Free < 256 * 1024 * 1024;
	SaveTrouble = bFull
		? TEXT("Your war could not be saved: this computer's disk is full. Your last save is safe. Make some room, and the game saves again at the next month's end or when you open the menu.")
		: TEXT("Your war could not be saved. Your last save is safe, and the game tries again at the next month's end or when you open the menu.");
	bTellSaveTrouble = true;
	UE_LOG(LogTheater, Warning, TEXT("The campaign could not be saved to %s (%lld MB free on the disk); the last save was left as it was."), *SaveFile(), Free / (1024 * 1024));
}

bool ACampaignGameMode::TakeSaveTrouble(FString& Out)
{
	if (SaveWriting.IsValid() && SaveWriting.IsReady())
	{
		WaitForSave(); // (it is written: what came of it is noted)
	}
	if (!bTellSaveTrouble)
	{
		return false;
	}
	bTellSaveTrouble = false; // (once for each save that failed)
	Out = SaveTrouble;
	return true;
}

void ACampaignGameMode::WaitForSave()
{
	if (SaveWriting.IsValid())
	{
		THEATER_SPEED_SCOPE(SaveWait);
		const bool bWritten = SaveWriting.Get();
		SaveWriting = TFuture<bool>();
		NoteSave(bWritten);
	}
}

void ACampaignGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	WaitForSave();
	if (Orchestra.IsValid())
	{
		LayeredScoreGone(0.0f);
	}
	Super::EndPlay(EndPlayReason);
}

FString ACampaignGameMode::DescribeSavedCampaign()
{
	WaitForSave(); // (tc.Speed.SaveAside: the save is read once it is wholly written)
	KeptNote.Empty();
	if (!Session.IsValid())
	{
		return FString();
	}
	// The save itself, as ever; and where it cannot be read, the one kept before it (SaveKeeping.h). KeptFrom is where
	// CONTINUE reads from: it begins further on once a save the rules could describe would not open (ReadSavedCampaign).
	const SaveKeeping::TFiles<FString> Files = SaveFilesOf(SaveFile());
	for (int32 At = KeptFrom; At < SaveKeeping::Tries; ++At)
	{
		const FString& File = SaveKeeping::Try(Files, At);
		FString Text;
		if (!FPaths::FileExists(File) || !FFileHelper::LoadFileToString(Text, *File))
		{
			continue;
		}
		const FString Line = Session->DescribeSave(Text);
		if (Line.IsEmpty() && At == 0)
		{
			// (A war of another map is not described either: it is not damaged, and CONTINUE says why it is not laid.)
			const FSaveChart Peeked = Session->PeekChart(Text);
			if (!Peeked.bAsked || (Peeked.bValid && !Peeked.Why.StartsWith(TEXT("That saved war could not be read"))))
			{
				return Line;
			}
			bSaveDamaged = true;
			UE_LOG(LogTheater, Warning, TEXT("The save %s could not be read. It is put aside at the next save, and an older one is looked for."), *File);
		}
		if (!Line.IsEmpty())
		{
			KeptFrom = At;
			if (bSaveDamaged)
			{
				KeptNote = TEXT("Your newest save could not be read. CONTINUE opens the one kept before it.");
			}
			return Line;
		}
	}
	if (bSaveDamaged)
	{
		KeptNote = TEXT("Your newest save could not be read, and there is no older one to open.");
	}
	return FString();
}

FString ACampaignGameMode::KeptFile() const
{
	return SaveKeeping::Try(SaveFilesOf(SaveFile()), KeptFrom);
}

FString ACampaignGameMode::SavedWarsFolder()
{
	// (a run that only takes pictures keeps its own, as it keeps its own campaign)
	FString Shots;
	const bool bPictures = FParse::Value(FCommandLine::Get(), TEXT("TheaterShots="), Shots, false);
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Campaign"), bPictures ? TEXT("Saves-pictures") : TEXT("Saves"));
}

bool ACampaignGameMode::IsSavedWarId(const FString& Id)
{
	// (only a name this game made, "war-" and then figures and dashes: never a path to anywhere else)
	if (!Id.StartsWith(TEXT("war-")) || Id.Len() > 32)
	{
		return false;
	}
	for (int32 Index = 4; Index < Id.Len(); ++Index)
	{
		if (!FChar::IsDigit(Id[Index]) && Id[Index] != TEXT('-'))
		{
			return false;
		}
	}
	return true;
}

bool ACampaignGameMode::WriteSavedWar(const FString& Text, FSavedWar& Out)
{
	if (Text.IsEmpty() || !Session.IsValid())
	{
		return false;
	}
	const FString Folder = SavedWarsFolder();
	IFileManager::Get().MakeDirectory(*Folder, true);
	const FDateTime Now = FDateTime::Now();
	const FString Stamp = Now.ToString(TEXT("war-%Y%m%d-%H%M%S"));
	FString Id = Stamp;
	for (int32 Second = 2; IFileManager::Get().FileExists(*(Folder / (Id + TEXT(".json")))); ++Second)
	{
		Id = FString::Printf(TEXT("%s-%d"), *Stamp, Second); // (two in the same second)
	}
	FString Line = Session->DescribeSave(Text);
	if (Line.IsEmpty())
	{
		Line = TEXT("A saved war");
	}
	if (!FFileHelper::SaveStringToFile(Text, *(Folder / (Id + TEXT(".json"))), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		// (the 1.5.1 pre-check's mend, 24 November 2026: a war that could not be written whole, the disk full, is not
		// left part-written, so the page never lists a war that will not load)
		IFileManager::Get().Delete(*(Folder / (Id + TEXT(".json"))), false, false, true);
		UE_LOG(LogTheater, Warning, TEXT("The war could not be saved to %s"), *(Folder / (Id + TEXT(".json"))));
		return false;
	}
	// (The front door, 25 November 2026.) The map it was saved on is written under its line, in the rules' own word
	// ("europe", "americas" or "whole"), so that the page of saved wars knows a war of the other map without reading
	// the war itself. Rules that cannot say leave the line alone, as it always was.
	const FSaveChart Peeked = Session->PeekChart(Text);
	const FString Chart = Peeked.bValid ? Peeked.Chart : FString();
	FFileHelper::SaveStringToFile(Chart.IsEmpty() ? Line : Line + TEXT("\n") + Chart, *(Folder / (Id + TEXT(".txt"))), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	Out.Id = Id;
	Out.Line = Line;
	Out.When = Now;
	Out.Chart = Chart;
	UE_LOG(LogTheater, Display, TEXT("War saved as %s: %s"), *Id, *Line);
	return true;
}

bool ACampaignGameMode::SaveWarAs(FSavedWar& Out)
{
	if (!Session.IsValid() || !Session->IsRunning())
	{
		return false;
	}
	return WriteSavedWar(Session->Save(), Out);
}

bool ACampaignGameMode::KeepAutosaveAsWar(FSavedWar& Out)
{
	FString Text;
	WaitForSave(); // (release 2, tc.Speed.SaveAside: the save is read once it is wholly written)
	return FFileHelper::LoadFileToString(Text, *KeptFile()) && WriteSavedWar(Text, Out);
}

TArray<FSavedWar> ACampaignGameMode::SavedWars() const
{
	TArray<FSavedWar> Out;
	const FString Folder = SavedWarsFolder();
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Folder / TEXT("war-*.json")), true, false);
	for (const FString& File : Files)
	{
		FSavedWar War;
		War.Id = FPaths::GetBaseFilename(File);
		if (!IsSavedWarId(War.Id))
		{
			continue;
		}
		FFileHelper::LoadFileToString(War.Line, *(Folder / (War.Id + TEXT(".txt"))));
		// (The front door.) Under its line, where SAVE wrote it: the map it was saved on. A war saved before that has
		// the one line, and its map is asked about when the page is shown (FitSavedWars).
		TArray<FString> Parts;
		War.Line.ParseIntoArray(Parts, TEXT("\n"), false);
		if (Parts.Num() > 1)
		{
			const FString Under = Parts[1].TrimStartAndEnd();
			War.Line = Parts[0];
			War.Chart = Under == TEXT("europe") || Under == TEXT("americas") || Under == TEXT("whole") ? Under : FString();
		}
		War.Line.TrimStartAndEndInline();
		if (War.Line.IsEmpty())
		{
			War.Line = TEXT("A saved war");
		}
		// (when it was saved, from its name: the computer's own clock, as the player read it)
		const FString Digits = War.Id.Mid(4, 15);
		const int32 Year = FCString::Atoi(*Digits.Mid(0, 4)), Month = FCString::Atoi(*Digits.Mid(4, 2)), Day = FCString::Atoi(*Digits.Mid(6, 2));
		const int32 Hour = FCString::Atoi(*Digits.Mid(9, 2)), Minute = FCString::Atoi(*Digits.Mid(11, 2)), Second = FCString::Atoi(*Digits.Mid(13, 2));
		if (Digits.Len() == 15 && FDateTime::Validate(Year, Month, Day, Hour, Minute, Second, 0))
		{
			War.When = FDateTime(Year, Month, Day, Hour, Minute, Second);
		}
		Out.Add(War);
	}
	Out.Sort([](const FSavedWar& A, const FSavedWar& B) { return A.When != B.When ? A.When > B.When : A.Id > B.Id; });
	return Out;
}

bool ACampaignGameMode::LoadSavedWar(const FString& Id, FString& Why)
{
	FString Text;
	if (!IsSavedWarId(Id) || !Session.IsValid() || !FFileHelper::LoadFileToString(Text, *(SavedWarsFolder() / (Id + TEXT(".json")))))
	{
		Why = TEXT("That saved war could not be read.");
		return false;
	}
	// (as CONTINUE: a war is laid on the map it was saved on, and Why says so where this table is another's)
	if (!FitsTable(Text, Why))
	{
		return false;
	}
	if (!Session->Load(Text))
	{
		Why = TEXT("That saved war could not be read.");
		return false;
	}
	UE_LOG(LogTheater, Display, TEXT("Saved war %s loaded"), *Id);
	LayOutWar();
	return true;
}

bool ACampaignGameMode::DeleteSavedWar(const FString& Id)
{
	if (!IsSavedWarId(Id))
	{
		return false;
	}
	const FString Folder = SavedWarsFolder();
	IFileManager::Get().Delete(*(Folder / (Id + TEXT(".txt"))), false, false, true);
	return IFileManager::Get().Delete(*(Folder / (Id + TEXT(".json"))), false, false, true);
}

int64 ACampaignGameMode::SavedWarsBytes() const
{
	const FString Folder = SavedWarsFolder();
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Folder / TEXT("war-*")), true, false);
	int64 Bytes = 0;
	for (const FString& File : Files)
	{
		Bytes += FMath::Max<int64>(0, IFileManager::Get().FileSize(*(Folder / File)));
	}
	return Bytes;
}

int64 ACampaignGameMode::FreeDiskBytes() const
{
	uint64 Total = 0, Free = 0;
	return FPlatformMisc::GetDiskTotalAndFreeSpace(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Total, Free) ? static_cast<int64>(Free) : -1;
}

bool ACampaignGameMode::IsAutosaveKept()
{
	WaitForSave(); // (release 2, tc.Speed.SaveAside: the save is read once it is wholly written)
	return IsFileKeptAsWar(KeptFile());
}

bool ACampaignGameMode::IsFileKeptAsWar(const FString& Path) const
{
	// (The same reading IsAutosaveKept always made, of any file: the front door asks it of the smaller map's file too.)
	FString Kept;
	const FString Folder = SavedWarsFolder();
	const int64 Size = IFileManager::Get().FileSize(*Path);
	if (Size <= 0)
	{
		return false;
	}
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Folder / TEXT("war-*.json")), true, false);
	for (const FString& File : Files)
	{
		// (only one as long as it is read word for word)
		FString Text;
		if (IFileManager::Get().FileSize(*(Folder / File)) == Size && FFileHelper::LoadFileToString(Text, *(Folder / File)))
		{
			if (Kept.IsEmpty() && !FFileHelper::LoadFileToString(Kept, *Path))
			{
				return false;
			}
			if (Text.Equals(Kept, ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
	}
	return false;
}

bool ACampaignGameMode::ContinueCampaign(FString& Why)
{
	if (!ReadSavedCampaign(Why))
	{
		return false;
	}
	LayOutWar();
	return true;
}

bool ACampaignGameMode::ReadSavedCampaign(FString& Why)
{
	// (ContinueCampaign's reading, before the war is laid: a function and a job of its own since tc.Speed.ContinueAhead,
	// which is priced by it. The file, the rules asked which map and then given the war, their picture of it read.)
	THEATER_SPEED_SCOPE(ReadSavedWar);
	FString Text;
	WaitForSave(); // (tc.Speed.SaveAside: the save is read once it is wholly written)
	if (!Session.IsValid() || !FFileHelper::LoadFileToString(Text, *KeptFile()))
	{
		Why = TEXT("That saved war could not be read.");
		return false;
	}
	// (Rules version 74: a campaign saved on the wider world has provinces and seas a table laid with Europe alone
	// does not have. It is not continued there. The other way round is no trouble: a campaign saved on Europe
	// alone plays on, with the world beyond as its backdrop.)
	// (The front door, 25 November 2026: by the rules' own reading of the war's map, set against what the table laid;
	// and the screen is told why, where it was silent.)
	if (!FitsTable(Text, Why))
	{
		UE_LOG(LogTheater, Display, TEXT("The saved campaign is not continued: %s"), *Why);
		return false;
	}
	if (!Session->Load(Text))
	{
		Why = TEXT("That saved war could not be read.");
		// (The rules could say whose war it is and still not open it. The one kept before it is offered in its place:
		// the line beside CONTINUE names it, and CONTINUE pressed again opens it.)
		bSaveDamaged = bSaveDamaged || KeptFrom == 0;
		++KeptFrom;
		if (!DescribeSavedCampaign().IsEmpty())
		{
			Why += TEXT(" An older one is kept: press CONTINUE again to open it.");
		}
		return false;
	}
	return true;
}

void ACampaignGameMode::ContinueAhead(bool bRunOfSteps)
{
	// (Loading, 25 December 2026: tc.Speed.ContinueAhead; FCampaignSession::BeginSaveAhead.) Called each frame the
	// opening screen stands with a saved campaign on offer and nothing being begun. Once a start of the game, and never
	// over a war that runs: first the rules are asked which map the saved war was saved on; when that is in, it is
	// judged as CONTINUE judges it (FitsPeeked), and only a war CONTINUE would lay is given to the rules to read.
	const int32 Wish = FCampaignSession::ContinueAheadWish();
	if (ContinueAheadStep >= 2 || Wish <= 0 || (bRunOfSteps && Wish < 2) || !Session.IsValid() || Session->IsRunning())
	{
		return;
	}
	if (ContinueAheadStep == 0)
	{
		if (Session->IsAnswering())
		{
			return; // (the opening screen's own questions first, the countries that can be led among them: next frame)
		}
		FString Text;
		WaitForSave();
		ContinueAheadStep = FFileHelper::LoadFileToString(Text, *KeptFile()) && Session->BeginSaveAhead(Text) ? 1 : 2;
		return;
	}
	FSaveChart Peeked;
	if (!Session->SaveAheadPeeked(Peeked))
	{
		if (!Session->HasSaveAhead())
		{
			ContinueAheadStep = 2; // (it was thrown away, or taken already)
		}
		return; // (not answered yet: next frame)
	}
	FString Why;
	ContinueAheadStep = 2;
	if (!FitsPeeked(Peeked, Session->SaveAheadText(), Why))
	{
		UE_LOG(LogTheater, Display, TEXT("Continue ahead: the saved war is not read ahead, since CONTINUE would not lay it (%s)"), *Why);
		return;
	}
	Session->LoadSaveAhead();
}

void ACampaignGameMode::FitSavedWars(TArray<FSavedWar>& Wars)
{
	// (The front door, 25 November 2026.) Each map keeps its own wars, and the page lists them all: a war of another
	// map than the one on the table is marked, so that its LOAD is greyed and its row says why. The page does not read
	// every saved war each time it opens. A war SAVE wrote since the door says its map beside it. One saved before
	// that is read once a run to learn it (and only asked of the rules where it was saved on a wider map at all). The
	// sentence for a map is asked of the rules once a run too, of the first such war met.
	if (!Session.IsValid())
	{
		return;
	}
	const FChartChoice& Laid = FCampaignMapData::ChartChoice();
	const FString Folder = SavedWarsFolder();
	for (FSavedWar& War : Wars)
	{
		FString Text;
		const FString File = Folder / (War.Id + TEXT(".json"));
		if (War.Chart.IsEmpty())
		{
			if (!WarCharts.Contains(War.Id))
			{
				FString Found;
				if (FFileHelper::LoadFileToString(Text, *File))
				{
					Found = Text.Contains(TEXT("\"world\":1")) ? Session->PeekChart(Text).Chart : FString(TEXT("europe"));
				}
				WarCharts.Add(War.Id, Found); // (empty where it could not be told: not asked again this run)
			}
			War.Chart = WarCharts.FindRef(War.Id);
		}
		const bool bWholeWar = War.Chart == TEXT("whole");
		if ((!bWholeWar && War.Chart != TEXT("americas")) || (Laid.bWideLaid && bWholeWar == Laid.bWholeLaid))
		{
			continue; // (Europe's own, this map's, or not known: LOAD is offered, and says so itself where it cannot)
		}
		// Another map's. Why it cannot be loaded here is asked once a run for each map, of a war the rules could read:
		// a war of that map whose own text is damaged says "could not be read", which is true of it and of no other.
		if (!ChartWhys.Contains(War.Chart))
		{
			FString Said, OfMap;
			if ((!Text.IsEmpty() || FFileHelper::LoadFileToString(Text, *File)) && FitsTable(Text, Said, &OfMap))
			{
				continue; // (the rules say it can be laid after all: LOAD is offered)
			}
			if (Said.IsEmpty() || (OfMap != War.Chart && OfMap != TEXT("wider")))
			{
				// (It could not be read, from the disk or by the rules: LOAD says so, of this war alone. "wider" is the
				// answer of rules that cannot be asked, FitsTable: the war was read, and its map is the one beside it.)
				continue;
			}
			ChartWhys.Add(War.Chart, Said);
		}
		War.bOther = true;
		War.Why = ChartWhys.FindRef(War.Chart);
	}
}

bool ACampaignGameMode::RestoreCampaign(const FString& SaveText)
{
	if (!Session.IsValid() || !Session->Load(SaveText))
	{
		return false;
	}
	LayOutWar();
	return true;
}

void ACampaignGameMode::BeginPlay()
{
	Super::BeginPlay();

	// The music: original pieces on a loop, quiet enough to think over. They are made by Tools/build_music.sh
	// and are not kept in the repository, so a copy of the game without them simply plays in silence.
	// "-TheaterQuiet" plays them too softly to hear: for checking that they play without disturbing anyone.
	// (The design director's rulings 142 and 144, b478, 18 November 2026: with the real recorded sounds in, the music
	// comes down to about 0.15, so that the guns and engines are heard over it. It stood at 0.55.)
	MusicVolume = FParse::Param(FCommandLine::Get(), TEXT("TheaterQuiet")) ? 0.0005f : 0.15f;
	const TPair<const TCHAR*, const TCHAR*> Made[] = {
		{ TEXT("theme"), TEXT("/Game/Campaign/Music/Theme.Theme") },
		{ TEXT("battle"), TEXT("/Game/Campaign/Music/Battle.Battle") },
		{ TEXT("quiet"), TEXT("/Game/Campaign/Music/MapRoom.MapRoom") },
	};
	for (const TPair<const TCHAR*, const TCHAR*>& Piece : Made)
	{
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, Piece.Value))
		{
			UAudioComponent* Player = UGameplayStatics::SpawnSound2D(this, Sound, MusicVolume, 1.0f, 0.0f, nullptr, false, false);
			if (Player)
			{
				Player->bIsUISound = true; // keeps playing if the game is paused
				Player->Stop();
				Pieces.Add(Piece.Key, Player);
			}
		}
	}
	// (Brian, 18 November 2026: "when i played the 3d game i didnt hear my sound tracks i added".) The score: his five
	// songs and the three pieces written to go with them, placed as the music thread's README sets them out. The
	// Final Salute is the opening screen's theme; at peace The Map Room, A Vigil at the Ridge and The Long Walk Home
	// take turns; at war The Silent Front, Standing To and The Long Front (the third from 19 November 2026, with the
	// sound director's mix 3); in battle The Advance and Trench Line At Twilight; and
	// The Long Walk Home is played when one of the player's wars ends. They are brought in by Tools/build_music.sh
	// from Music/Score in the game's folder (they are large, and are not kept in the repository).
	const TPair<const TCHAR*, const TCHAR*> Scored[] = {
		{ TEXT("theme"), TEXT("theme") },
		{ TEXT("quiet"), TEXT("map_room") }, { TEXT("quiet"), TEXT("vigil") }, { TEXT("quiet"), TEXT("long_walk") },
		{ TEXT("war"), TEXT("silent_front") }, { TEXT("war"), TEXT("standing_to") }, { TEXT("war"), TEXT("long_front") },
		{ TEXT("battle"), TEXT("advance") }, { TEXT("battle"), TEXT("trench_line") },
		// (a battle scene's own: Zero Hour before contact, looped; the two stingers at the end. BeginBattleScore)
		{ TEXT("battle_wait"), TEXT("zero_hour") }, { TEXT("battle_won"), TEXT("battle_won") }, { TEXT("battle_lost"), TEXT("battle_lost") },
	};
	for (const TPair<const TCHAR*, const TCHAR*>& Piece : Scored)
	{
		USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Music/Score/%s.%s"), Piece.Value, Piece.Value), nullptr, LOAD_NoWarn | LOAD_Quiet);
		UAudioComponent* Player = Sound ? UGameplayStatics::SpawnSound2D(this, Sound, MusicVolume, 1.0f, 0.0f, nullptr, false, false) : nullptr;
		if (Player)
		{
			Player->bIsUISound = true;
			Player->Stop();
			const int32 Index = ScorePlayers.Add(Player);
			ScoreOf.FindOrAdd(Piece.Key).Add(Index);
			if (FCString::Strcmp(Piece.Value, TEXT("long_walk")) == 0)
			{
				HomePiece = Index;
			}
			else if (FCString::Strcmp(Piece.Value, TEXT("zero_hour")) == 0)
			{
				ZeroHourPiece = Index;
				// (Zero Hour waits on its last chord for contact: it loops, where the score's other pieces play once through)
				if (USoundWave* Wave = Cast<USoundWave>(Sound))
				{
					Wave->bLooping = true;
				}
			}
			else if (FCString::Strcmp(Piece.Value, TEXT("advance")) == 0)
			{
				AdvancePiece = Index;
			}
			else if (FCString::Strcmp(Piece.Value, TEXT("battle_won")) == 0)
			{
				WonPiece = Index;
			}
			else if (FCString::Strcmp(Piece.Value, TEXT("battle_lost")) == 0)
			{
				LostPiece = Index;
			}
		}
	}
	Music = PieceFor(TEXT("theme"));
	if (Music)
	{
		StartPiece(4.0f);
		UE_LOG(LogTheater, Display, TEXT("Music: %d made pieces and %d of the score's twelve, the theme %s"), Pieces.Num(), ScorePlayers.Num(), Music->IsPlaying() ? TEXT("playing") : TEXT("not playing"));
	}
	else
	{
		UE_LOG(LogTheater, Display, TEXT("No music found. Run Tools/build_music.sh to make it."));
	}
}

UAudioComponent* ACampaignGameMode::PieceFor(const FString& Mood) const
{
	if (const TArray<int32>* Theirs = ScoreOf.Find(Mood))
	{
		if (Theirs->Num() > 0)
		{
			return ScorePlayers[(*Theirs)[ScoreTurn.FindRef(Mood) % Theirs->Num()]];
		}
	}
	const TObjectPtr<UAudioComponent>* Made = Pieces.Find(Mood);
	return Made ? Made->Get() : nullptr;
}

void ACampaignGameMode::StartPiece(float FadeSeconds)
{
	if (!Music)
	{
		return;
	}
	Music->FadeIn(FadeSeconds, NowVolume());
	// (Its end is reckoned by the clock and its own length, not by asking whether it still plays: played too softly
	// to hear, as "-TheaterQuiet" plays it, a piece is put out at once by the engine, and the turn would spin.)
	const float Long = Music->Sound ? Music->Sound->GetDuration() : 0.0f;
	PieceEndsAt = FPlatformTime::Seconds() + (Long > 1.0f && Long < 3600.0f ? Long + 1.5 : 1.0e9);
	FadeInUntil = FPlatformTime::Seconds() + FadeSeconds;
	if (bBattleScore && bBattleEnding && bStingerUp)
	{
		// (a stinger begun again, as when the music is turned back on during it: heard out, and the moods a second after)
		BattleScoreEndsAt = FPlatformTime::Seconds() + (Long > 0.5f && Long < 600.0f ? Long + 1.0 : 2.0);
	}
}

float ACampaignGameMode::FadeLeft(float FadeSeconds) const
{
	// (a level change made while a piece still fades in carries on to the end of that fade-in, never jumping it: the
	// air battle sets its score's level every frame, and contact's three-second crossfade must still take three seconds)
	return FMath::Max(FadeSeconds, static_cast<float>(FadeInUntil - FPlatformTime::Seconds()));
}

float ACampaignGameMode::NowVolume() const
{
	// (The design director's ruling 142: in play the music sits at about 0.15, under the recorded guns and engines.
	// On the opening screen nothing else sounds, and the score's theme is to be clearly heard. Measured: The Final
	// Salute's recording stands 18.5 dB under full scale, where the synthesised theme it replaces stood 12.8 under
	// and played at 0.55; to be heard as loud as that was, it plays at its master's own level on the usual setting.)
	// (never while a battle scene is up: the theme that comes back after a battle's stinger plays at the in-play level
	// under the scene and its after card, and comes up when the scene closes, StopBattleScore)
	const float Opening = MusicMood == TEXT("theme") && ScoreOf.Contains(TEXT("theme")) && !bHomePlaying && !bBattleSceneUp ? 6.7f : 1.0f;
	// (a battle scene's score at the level it asks for: under the fight's thick, back up in a lull)
	const float Battle = bBattleScore ? FMath::Pow(10.0f, BattleScoreDb / 20.0f) : 1.0f;
	return FMath::Min(MusicVolume * Opening, 1.0f) * (bMusicDucked || bSceneDucked ? 0.3f : 1.0f) * Battle;
}

void ACampaignGameMode::SetMusicMood(const FString& InMood)
{
	// (the layered music of a battle holds the moods until its closing piece has been heard out: BeginLayeredScore)
	if (Orchestra.IsValid())
	{
		Orchestra->Tick();
		if (!Orchestra->IsOver())
		{
			return;
		}
		LayeredScoreGone(1.0f);
	}
	// (a battle scene's score holds the music while it runs: BeginBattleScore. Its pieces take their turns here, the
	// controller asking every frame.)
	if (bBattleScore)
	{
		const double Now = FPlatformTime::Seconds();
		if (bBattleEnding && Now > BattleScoreEndsAt)
		{
			bBattleScore = false;
			bBattleEnding = false;
			bStingerUp = false;
			BattleScoreDb = 0.0f;
			MusicMood.Reset(); // (so the mood asked for now begins its piece)
		}
		else
		{
			if (!bBattleEnding && bBattleContact && bMusicOn && Music && ScoreOf.Contains(TEXT("battle")) && Now > PieceEndsAt)
			{
				++ScoreTurn.FindOrAdd(TEXT("battle"));
				Music = PieceFor(TEXT("battle"));
				StartPiece(2.0f);
			}
			return;
		}
	}
	// (the made pieces have none for the war map: without the score the theme stands for the war, as it did)
	const FString Mood = InMood == TEXT("war") && !ScoreOf.Contains(TEXT("war")) ? FString(TEXT("theme")) : InMood;
	if (bHomePlaying)
	{
		// (The Long Walk Home is heard out, unless a battle begins)
		if (Music && FPlatformTime::Seconds() <= PieceEndsAt && Mood != TEXT("battle"))
		{
			return;
		}
		bHomePlaying = false;
		MusicMood.Reset();
	}
	if (Mood == MusicMood)
	{
		// (the score's pieces are not loops: when one has ended, the next of its mood takes its turn)
		if (bMusicOn && Music && ScoreOf.Contains(Mood) && FPlatformTime::Seconds() > PieceEndsAt)
		{
			++ScoreTurn.FindOrAdd(Mood);
			Music = PieceFor(Mood);
			UE_LOG(LogTheater, Verbose, TEXT("Music: the piece has ended; %s takes its turn"), Music && Music->Sound ? *Music->Sound->GetName() : TEXT("nothing"));
			StartPiece(2.0f);
		}
		return;
	}
	// (a mood come back to takes up its next piece, so that a war map broken by battles does not begin the same one each time)
	if (ScoreOf.Contains(Mood) && ScoreTurn.Contains(Mood))
	{
		++ScoreTurn[Mood];
	}
	else
	{
		ScoreTurn.FindOrAdd(Mood);
	}
	UAudioComponent* Next = PieceFor(Mood);
	if (!Next)
	{
		return; // that piece has not been made: what is playing goes on
	}
	MusicMood = Mood;
	if (Music == Next)
	{
		return;
	}
	UE_LOG(LogTheater, Verbose, TEXT("Music: the mood is %s; %s begins, at %.2f"), *Mood, Next->Sound ? *Next->Sound->GetName() : TEXT("a piece"), NowVolume());
	if (Music && bMusicOn)
	{
		Music->FadeOut(Mood == TEXT("battle") ? 0.8f : 2.5f, 0.0f);
	}
	Music = Next;
	if (bMusicOn)
	{
		StartPiece(Mood == TEXT("battle") ? 0.6f : 3.0f);
	}
}

void ACampaignGameMode::BeginBattleScore()
{
	bBattleSceneUp = true;
	if (Orchestra.IsValid())
	{
		LayeredScoreGone(0.8f); // (the last battle's closing piece)
	}
	// (a battle begun while the last one's stinger still plays takes over from it: the stinger fades below)
	if (bBattleScore && !bBattleEnding)
	{
		return;
	}
	UAudioComponent* Wait = ScorePlayers.IsValidIndex(ZeroHourPiece) ? ScorePlayers[ZeroHourPiece].Get() : nullptr;
	if (!Wait && !ScoreOf.Contains(TEXT("battle")))
	{
		// (without the score's battle pieces: the music goes on as it was, at the in-play level while the scene is up.
		// Asking for the battle mood here would be overruled by the map's own mood on the next frame.)
		if (Music && bMusicOn)
		{
			Music->AdjustVolume(FadeLeft(1.0f), NowVolume());
		}
		return;
	}
	bBattleScore = true;
	bBattleContact = false;
	bBattleEnding = false;
	bStingerUp = false;
	bHomePlaying = false;
	BattleScoreDb = 0.0f;
	MusicMood = TEXT("battle");
	if (!Wait)
	{
		// (no Zero Hour: the battle's piece from the start, its first one the first time; SetMusicMood's rule)
		if (int32* Turn = ScoreTurn.Find(TEXT("battle")))
		{
			++*Turn;
		}
		else
		{
			ScoreTurn.Add(TEXT("battle"), 0);
		}
		Wait = PieceFor(TEXT("battle"));
		bBattleContact = true;
	}
	UE_LOG(LogTheater, Display, TEXT("Music: a battle's score begins: %s"), Wait && Wait->Sound ? *Wait->Sound->GetName() : TEXT("nothing"));
	if (Music && Music != Wait && bMusicOn)
	{
		Music->FadeOut(0.8f, 0.0f);
	}
	Music = Wait;
	if (bMusicOn && Music)
	{
		StartPiece(0.6f);
		if (!bBattleContact)
		{
			PieceEndsAt = 1.0e18; // (Zero Hour loops until contact)
		}
	}
}

void ACampaignGameMode::BattleScoreContact(float Db, float CrossfadeSeconds)
{
	if (!bBattleScore || bBattleEnding)
	{
		return;
	}
	BattleScoreDb = Db;
	if (bBattleContact)
	{
		// (no Zero Hour was playing: the battle's piece only comes down to its level)
		if (Music && bMusicOn)
		{
			Music->AdjustVolume(FadeLeft(FMath::Max(0.05f, CrossfadeSeconds)), NowVolume());
		}
		return;
	}
	bBattleContact = true;
	if (!ScoreOf.Contains(TEXT("battle")))
	{
		// (Zero Hour without the battle's pieces: it plays on, at the battle's level)
		if (Music && bMusicOn)
		{
			Music->AdjustVolume(FadeLeft(FMath::Max(0.05f, CrossfadeSeconds)), NowVolume());
		}
		return;
	}
	// (Zero Hour waits on A, the dominant of The Advance's D minor: it resolves into The Advance, whatever turn the battle
	// mood's pieces stood at, and Trench Line At Twilight takes its turn after it. mix.json music.beforeContact._piece)
	const int32 AdvanceTurn = ScoreOf.FindChecked(TEXT("battle")).IndexOfByKey(AdvancePiece);
	if (AdvanceTurn != INDEX_NONE)
	{
		ScoreTurn.Add(TEXT("battle"), AdvanceTurn);
	}
	else if (int32* Turn = ScoreTurn.Find(TEXT("battle")))
	{
		++*Turn;
	}
	else
	{
		ScoreTurn.Add(TEXT("battle"), 0);
	}
	UAudioComponent* Next = PieceFor(TEXT("battle"));
	UE_LOG(LogTheater, Display, TEXT("Music: first contact: %s comes in over %.1f s at %+.0f dB"), Next && Next->Sound ? *Next->Sound->GetName() : TEXT("nothing"), CrossfadeSeconds, Db);
	if (Music && Music != Next && bMusicOn)
	{
		Music->FadeOut(FMath::Max(0.05f, CrossfadeSeconds), 0.0f);
	}
	Music = Next;
	if (bMusicOn && Music)
	{
		StartPiece(FMath::Max(0.05f, CrossfadeSeconds));
	}
}

void ACampaignGameMode::SetBattleScoreLevel(float Db, float FadeSeconds)
{
	if (!bBattleScore || bBattleEnding || FMath::Abs(Db - BattleScoreDb) < 0.1f)
	{
		return;
	}
	BattleScoreDb = Db;
	if (Music && bMusicOn)
	{
		Music->AdjustVolume(FadeLeft(FMath::Max(0.02f, FadeSeconds)), NowVolume());
	}
}

void ACampaignGameMode::EndBattleScore(int32 Outcome)
{
	if (!bBattleScore || bBattleEnding)
	{
		return;
	}
	bBattleEnding = true;
	BattleScoreDb = 0.0f; // (the stinger at the music setting)
	const int32 Sting = Outcome == 1 ? WonPiece : Outcome == 0 ? LostPiece : INDEX_NONE;
	UAudioComponent* Stinger = ScorePlayers.IsValidIndex(Sting) ? ScorePlayers[Sting].Get() : nullptr;
	UE_LOG(LogTheater, Display, TEXT("Music: the battle is over (%s): %s"), Outcome == 1 ? TEXT("won") : Outcome == 0 ? TEXT("lost") : TEXT("neither"),
		Stinger && Stinger->Sound ? *Stinger->Sound->GetName() : TEXT("no stinger"));
	if (Music && bMusicOn && Music != Stinger)
	{
		Music->FadeOut(1.0f, 0.0f);
	}
	if (!Stinger)
	{
		BattleScoreEndsAt = FPlatformTime::Seconds() + 1.0;
		return;
	}
	Music = Stinger;
	bStingerUp = true;
	const float Long = Stinger->Sound ? Stinger->Sound->GetDuration() : 0.0f;
	if (bMusicOn)
	{
		StartPiece(0.1f);
	}
	// (heard out, and the moods a second after it: mix.json music.end.musicBackAfterStinger)
	BattleScoreEndsAt = FPlatformTime::Seconds() + (Long > 0.5f && Long < 600.0f ? Long + 1.0 : 2.0);
}

void ACampaignGameMode::StopBattleScore()
{
	// (the scene has closed: the theme, if it is what plays, comes back up to the opening screen's level)
	const bool bWasUp = bBattleSceneUp;
	bBattleSceneUp = false;
	if (Orchestra.IsValid())
	{
		if (!Orchestra->HasEnded())
		{
			LayeredScoreGone(2.0f);
		}
		return;
	}
	if (bWasUp && !bBattleScore && Music && bMusicOn)
	{
		Music->AdjustVolume(FadeLeft(1.5f), NowVolume());
	}
	if (!bBattleScore || bBattleEnding)
	{
		return;
	}
	bBattleScore = false;
	BattleScoreDb = 0.0f;
	if (Music && bMusicOn)
	{
		Music->FadeOut(2.0f, 0.0f);
	}
	MusicMood.Reset(); // (the mood asked for next begins its piece)
}

bool ACampaignGameMode::BeginLayeredScore(BattleAtmosphere::Scene Where)
{
	if (!FBattleOrchestra::IsReady(Where))
	{
		return false;
	}
	if (Orchestra.IsValid())
	{
		LayeredScoreGone(0.8f); // (the last battle's closing piece)
	}
	if (Music && bMusicOn)
	{
		Music->FadeOut(2.0f, 0.0f);
	}
	// (whatever an older battle's music was at is over)
	bBattleSceneUp = true;
	bBattleScore = bBattleContact = bBattleEnding = bStingerUp = bHomePlaying = false;
	BattleScoreDb = 0.0f;
	MusicMood = TEXT("battle");
	LayeredDipDb = 0.0;
	Orchestra = MakeShared<FBattleOrchestra>();
	Orchestra->Begin(this, Where);
	SetLayeredLevel(0.05f);
	return true;
}

void ACampaignGameMode::TellLayeredScore(const BattleScore::Fortunes& Fortunes, double DipDb)
{
	if (!Orchestra.IsValid())
	{
		return;
	}
	if (DipDb != LayeredDipDb)
	{
		LayeredDipDb = DipDb;
		SetLayeredLevel(0.05f);
	}
	Orchestra->Tell(Fortunes);
}

double ACampaignGameMode::LayeredScoreBackDb() const
{
	return Orchestra.IsValid() && bMusicOn ? Orchestra->BackDb() : 0.0;
}

void ACampaignGameMode::SetLayeredLevel(float FadeSeconds)
{
	if (Orchestra.IsValid())
	{
		static const bool bQuiet = FParse::Param(FCommandLine::Get(), TEXT("TheaterQuiet"));
		const float Dip = static_cast<float>(FMath::Pow(10.0, LayeredDipDb / 20.0));
		Orchestra->SetLevel(MusicLevel, bMusicOn ? Dip * (bMusicDucked ? 0.3f : 1.0f) * (bQuiet ? 0.003f : 1.0f) : 0.0f, FadeSeconds);
	}
}

void ACampaignGameMode::LayeredScoreGone(float FadeSeconds)
{
	Orchestra->Stop(FadeSeconds);
	Orchestra.Reset();
	Music = nullptr;   // (what played before the battle has long faded)
	MusicMood.Reset(); // (so the mood asked for next begins its piece)
}

void ACampaignGameMode::PlayHomecoming()
{
	if (!ScorePlayers.IsValidIndex(HomePiece) || MusicMood == TEXT("battle") || bHomePlaying)
	{
		return;
	}
	UAudioComponent* Home = ScorePlayers[HomePiece];
	if (Music && Music != Home && bMusicOn)
	{
		Music->FadeOut(2.0f, 0.0f);
	}
	bHomePlaying = true;
	Music = Home;
	UE_LOG(LogTheater, Verbose, TEXT("Music: a war of the player's has ended; The Long Walk Home begins"));
	if (bMusicOn)
	{
		StartPiece(2.5f);
	}
}

void ACampaignGameMode::DuckMusic(bool bDown)
{
	if (bDown == bMusicDucked)
	{
		return;
	}
	bMusicDucked = bDown;
	if (Orchestra.IsValid())
	{
		SetLayeredLevel(0.8f);
		return;
	}
	if (Music && bMusicOn)
	{
		Music->AdjustVolume(FadeLeft(0.8f), NowVolume());
	}
}

void ACampaignGameMode::DuckForScene(bool bDown)
{
	if (bDown == bSceneDucked)
	{
		return;
	}
	bSceneDucked = bDown;
	if (Orchestra.IsValid())
	{
		return; // (the layered music is the battle's own, and at its own level under it)
	}
	if (Music && bMusicOn)
	{
		Music->AdjustVolume(FadeLeft(0.8f), NowVolume());
	}
}

void ACampaignGameMode::SetMusicLevel(int32 Level)
{
	MusicLevel = FMath::Clamp(Level, 0, 2);
	const float Loud[] = { 0.08f, 0.15f, 0.3f }; // (quiet, as ruled, loud: they stood at 0.26, 0.55 and 0.9 before the real sounds)
	MusicVolume = FParse::Param(FCommandLine::Get(), TEXT("TheaterQuiet")) ? 0.0005f : Loud[MusicLevel];
	if (Orchestra.IsValid())
	{
		SetLayeredLevel(0.4f);
		return;
	}
	if (Music && bMusicOn)
	{
		Music->AdjustVolume(FadeLeft(0.4f), NowVolume());
	}
}

bool ACampaignGameMode::ToggleMusic()
{
	if (Orchestra.IsValid())
	{
		bMusicOn = !bMusicOn;
		SetLayeredLevel(1.0f);
		return bMusicOn;
	}
	if (!Music)
	{
		return false;
	}
	bMusicOn = !bMusicOn;
	if (bMusicOn && bBattleScore && bBattleEnding && !bStingerUp)
	{
		// (a battle's music that ended with no stinger is not begun again: the map's mood takes up on the next frame)
		BattleScoreEndsAt = 0.0;
	}
	else if (bMusicOn)
	{
		StartPiece(1.5f);
	}
	else
	{
		Music->FadeOut(1.0f, 0.0f);
	}
	return bMusicOn;
}
