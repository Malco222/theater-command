// The live sea battle in the 3D scene (release 2, the row "seacommand", ON by the owner's yes of 24 December
// 2026; Battle/SEA-LIVE.md): ASeaBattle's part of it. The rules' own battle is asked for its next second by Battle/SeaLive,
// the desk he commands from is Battle/SeaAdmiral under SSeaAdmiralScreen, his camera Battle/SeaLiveEye; all three are plain
// C++, played through whole battles in the cloud (Tools/sea_live). Here they are given the engine's hands and eyes, and
// nothing is decided.

#include "Battle/SeaBattle.h"

#include "Battle/AirStage.h"
#include "Battle/ConvoyDesk.h"
#include "Battle/ConvoyDeskScreen.h"
#include "Battle/LandJson.h"
#include "Battle/ScreenRestRule.h"
#include "Battle/SeaAboard.h"
#include "Battle/SeaAdmiral.h"
#include "Battle/SeaAdmiralScreen.h"
#include "Battle/SeaBattleScreen.h"
#include "Battle/SeaDirector.h"
#include "Battle/SeaGrand.h"
#include "Battle/SeaLive.h"
#include "Battle/SeaLiveDrive.h"
#include "Battle/SeaLiveEye.h"
#include "Battle/SeaOpening.h"
#include "Battle/SeaRush.h"
#include "Battle/ShipCrewFleet.h"
#include "Campaign/CampaignGameMode.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignSession.h"
#include "Campaign/CampaignSounds.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "TheaterCommand.h"
#include "UnrealClient.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

/** What the scene keeps of the battle he commands. */
struct FSeaLivePart
{
	SeaLive::Action Action;
	SeaLiveEye::Keeper Camera;
	/** The film's own camera, while he watches it (C). */
	SeaDirector::Director Film;
	/** The one of her men running to their guns, as he takes the command (-TheaterSeaOpening=1). */
	SeaOpening::Film Opening;
	SeaFreeEye::Hands Hands;
	std::vector<SeaAdmiral::Stand> Stands;
	/** (for the check's drive) Whose each of Stands is: 0 the attacker's, 1 the defender's. */
	std::vector<int> Sides;
	SeaLiveEye::Shot Seen;
	/** What was shown from under the water last frame (FSeaUnder's window; INDEX_NONE: the surface), and for how long. */
	int32 Below = INDEX_NONE;
	double BelowFor = 0.0;
	/** The picture's width to its height, as last aimed. */
	double Aspect = 1.6;
	/** The Mac's check (-TheaterSeaLiveDrive=), and its clocks: real seconds since the battle opened, and since it was over. */
	SeaLive::Drive Drive;
	FString Pictures;
	double RealFor = 0.0, OverFor = -1.0;
	bool bSaidFailure = false;
	/** (A convoy's night.) The convoy's middle as it is shown, board metres; and after a cut over its empty hours how far it has
	 * come since the picture before, which the camera goes with it (SeaLiveEye::Keeper::Carry). */
	FVector2D Middle = FVector2D::ZeroVector, Came = FVector2D::ZeroVector;
	bool bCame = false;
	/** (And the film that has the picture of such a night, and takes it back.) */
	SeaLiveEye::NightFilm NightFilm;
};

namespace SeaLiveParts
{
	/** Where the tips he has learnt are kept between battles. */
	static const TCHAR* const TipSection = TEXT("TheaterCommand.SeaBattles");
	static const TCHAR* const TipKey = TEXT("TipsLearnt");

	static FString Broad(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}

	static std::string Slim(const FString& Text)
	{
		return std::string(TCHAR_TO_UTF8(*Text));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The doors.

bool ASeaBattle::CommandOn()
{
	FString Asked;
	return FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaCommand="), Asked) && (Asked == TEXT("1") || Asked.Equals(TEXT("on"), ESearchCase::IgnoreCase));
}

bool ASeaBattle::WantsLive(FString& OutSpec)
{
	FString File;
	if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaLive="), File) || File.IsEmpty())
	{
		return false;
	}
	const FString Path = FPaths::IsRelative(File) ? FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), File) : File;
	if (!FFileHelper::LoadFileToString(OutSpec, *Path))
	{
		UE_LOG(LogTheater, Warning, TEXT("Sea battle (live): no file %s"), *Path);
		return false;
	}
	return true;
}

void ASeaBattle::LiveWhenReady(const FString& Spec)
{
	PendingLive = Spec;
	TakeBench();
	SetActorTickEnabled(true);
}

bool ASeaBattle::BeginLiveCall(FCampaignSession* InSession, const FString& Function, const FString& ArgumentsJson)
{
	using namespace SeaLiveParts;
	if (bBegun || State.IsValid() || LivePart.IsValid() || !PendingReplay.IsEmpty() || !InSession)
	{
		UE_LOG(LogTheater, Warning, TEXT("Sea battle (live): %s asked for %s."), *Function, InSession ? TEXT("on a scene already playing one; a battle takes a scene of its own") : TEXT("with no rules to fight it"));
		return false;
	}
	LivePart = MakeShared<FSeaLivePart>();
	FSeaLivePart& L = *LivePart;
	// (the session is the game mode's, which outlives every scene on its map; the battle asks it only between BeginLiveCall
	// and its close)
	const SeaLive::Rules Call = [InSession](const std::string& Name, const std::string& Given, std::string& Reply, std::string& Error)
	{
		FString Answer, Why;
		const bool bAnswered = InSession->CallBattle(Broad(Name), Broad(Given), Answer, Why);
		Reply = Slim(Answer);
		Error = Slim(Why);
		return bAnswered;
	};
	std::string Why;
	if (!L.Action.Begin(Call, Slim(Function), Slim(ArgumentsJson), Why))
	{
		UE_LOG(LogTheater, Warning, TEXT("Sea battle (live): %s did not open: %s"), *Function, *Broad(Why));
		LivePart.Reset();
		return false;
	}
	if (L.Action.IsNight())
	{
		L.Action.Hours().Middle(L.Action.Hours().Now(), L.Middle.X, L.Middle.Y);
	}
	// (the tips of his first battles, kept between them)
	if (GConfig)
	{
		FString Learnt;
		TArray<FString> Tips;
		if (GConfig->GetString(TipSection, TipKey, Learnt, GGameUserSettingsIni) && Learnt.ParseIntoArray(Tips, TEXT(",")) > 0)
		{
			std::vector<std::string> Known;
			for (const FString& Tip : Tips)
			{
				Known.push_back(Slim(Tip));
			}
			L.Action.Desk().Knows(Known);
		}
	}
	bLiveBattle = true;
	ShotFolder.Empty();
	Speed = 1.0;
	if (!OpenOn(Broad(L.Action.Recording()), Function, TEXT("the live battle")))
	{
		bLiveBattle = false;
		LivePart.Reset();
		return false;
	}
	// (a night opens on hours of open sea: no gong, nobody runs to his gun yet)
	L.Action.Desk().OpensOnFilm(bSeaOpening && !L.Action.IsNight());
	L.Action.Desk().StepsAside(ScreenRest::RuleOn());
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// What its screen asks.

SeaAdmiral::Desk* ASeaBattle::Admiral()
{
	return LivePart.IsValid() ? &LivePart->Action.Desk() : nullptr;
}

UTexture2D* ASeaBattle::AdmiralFlag(int32 Which)
{
	return Which == 0 ? MyFlag.Get() : TheirFlag.Get();
}

bool ASeaBattle::LiveKey(SeaFreeEye::KeyName Key, bool bDown, bool bShift, bool bRepeat, bool bChord)
{
	// (a key pressed with Control, Command or Option is the system's; its letting go is always told, so nothing stays held)
	if (!LivePart.IsValid() || (bChord && bDown))
	{
		return false;
	}
	const SeaFreeEye::KeyTaken Taken = SeaFreeEye::KeyEvent(LivePart->Hands, Key, bDown, bShift, bRepeat);
	if (Taken == SeaFreeEye::KeyTaken::Under && Under && Under->IsFilm())
	{
		// (U: down beside the nearest of his boats, or of those found, and up again; Shift+U: never go down in these battles)
		UnderKey(bShift);
		SeaFreeEye::LetGoKeys(LivePart->Hands); // (a key still down from flying over the water does not bring him up again)
		return true;
	}
	return Taken == SeaFreeEye::KeyTaken::Mine;
}

SeaFreeEye::Hands* ASeaBattle::LiveHands()
{
	return LivePart.IsValid() ? &LivePart->Hands : nullptr;
}

void ASeaBattle::ShowLiveScreen()
{
	if (!GEngine || !GEngine->GameViewport || ScreenFrame.IsValid())
	{
		return;
	}
	// (over the whole window, no size laid on it: it reads its own from the geometry it is painted in)
	if (LiveNight())
	{
		ScreenFrame = SNew(SConvoyDeskScreen).Host(NightHost());
	}
	else
	{
		ScreenFrame = SNew(SSeaAdmiralScreen).Battle(this);
	}
	GEngine->GameViewport->AddViewportWidgetContent(ScreenFrame.ToSharedRef(), 20);
}

FConvoyDeskHost ASeaBattle::NightHost()
{
	// (the screen may be painted once more as the scene goes: it finds no desk then)
	const TWeakObjectPtr<ASeaBattle> Weak(this);
	FConvoyDeskHost Host;
	Host.Desk = [Weak]() -> ConvoyDesk::Desk* { return Weak.IsValid() && Weak->LivePart.IsValid() ? Weak->LivePart->Action.NightDesk() : nullptr; };
	Host.FreeKey = [Weak](const FKey& Key, bool bDown, bool bShift, bool bRepeat, bool bChord)
	{
		using SeaFreeEye::KeyName;
		if (!Weak.IsValid() || !Weak->LivePart.IsValid())
		{
			return false;
		}
		if (Key == EKeys::C)
		{
			// (the film, or his own view, as in a battle of fleets)
			return !bChord && !bRepeat && bDown && Weak->LivePart->Action.Desk().Press("film");
		}
		const KeyName Eye = Key == EKeys::W ? KeyName::W : Key == EKeys::A ? KeyName::A : Key == EKeys::S ? KeyName::S : Key == EKeys::D ? KeyName::D
			: Key == EKeys::Up ? KeyName::Up : Key == EKeys::Down ? KeyName::Down : Key == EKeys::Left ? KeyName::Left : Key == EKeys::Right ? KeyName::Right
			: Key == EKeys::Q ? KeyName::Q : Key == EKeys::E ? KeyName::E : Key == EKeys::U ? KeyName::U : KeyName::Other;
		return Eye != KeyName::Other && Weak->FreeKey(Eye, bDown, bShift, bRepeat, bChord);
	};
	Host.FreeLetGoKeys = [Weak]
	{
		if (Weak.IsValid())
		{
			Weak->FreeLetGoKeys();
		}
	};
	Host.FreeGesture = [Weak](double Right, double Up, double Zoom, double Turn)
	{
		if (Weak.IsValid())
		{
			Weak->FreeGesture(Right, Up, Zoom, Turn);
		}
	};
	Host.FreeWheel = [Weak](double Notches)
	{
		if (Weak.IsValid())
		{
			Weak->FreeWheel(Notches);
		}
	};
	return Host;
}

void ASeaBattle::TakeLiveHands()
{
	// (as the month's scene: the table put away under it, with every piece's hover and the controller's keys; the pointer and
	// the keys the screen's; the music down)
	if (ACampaignMapActor* Map = Cast<ACampaignMapActor>(UGameplayStatics::GetActorOfClass(this, ACampaignMapActor::StaticClass())))
	{
		Map->SetPutAway(true);
		bTablePutAway = true;
	}
	UWorld* Here = GetWorld();
	if (APlayerController* Controller = Here ? Here->GetFirstPlayerController() : nullptr; Controller && ScreenFrame.IsValid())
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(ScreenFrame);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Controller->SetInputMode(Mode);
		Controller->SetShowMouseCursor(true);
		bOwnInput = true;
	}
	if (ACampaignGameMode* Campaign = Cast<ACampaignGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		Campaign->DuckForScene(true);
	}
	// "-TheaterSeaLiveDrive=<file>": the battle plays itself, for the Mac's check (Battle/SeaLiveDrive.h)
	FString File, Text;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaLiveDrive="), File) && !File.IsEmpty())
	{
		const FString Path = FPaths::IsRelative(File) ? FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), File) : File;
		std::string Why = "no such file";
		if (!FFileHelper::LoadFileToString(Text, *Path) || !SeaLive::ReadDrive(SeaLiveParts::Slim(Text), LivePart->Drive, Why))
		{
			UE_LOG(LogTheater, Warning, TEXT("Sea battle (live): -TheaterSeaLiveDrive=%s does not read (%s): no drive."), *Path, *SeaLiveParts::Broad(Why));
		}
		LivePart->Pictures = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SeaLive"));
		FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaLivePictures="), LivePart->Pictures);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Each frame.

bool ASeaBattle::StepLive(std::vector<SeaFeed::Frame>& Views, double& OutT)
{
	FSeaLivePart& L = *LivePart;
	if (L.Action.Closed())
	{
		CloseLive(); // (the scene is taken down: nothing of it is touched after)
		return false;
	}
	L.Action.Orders();
	// (-TheaterSeaGrand=1, while the film is on: the ships at their own weight in the quiet minutes too, and the time made good
	// where one shot ends and the next begins)
	const bool bFilmed = GrandBody && L.Film.Rolling(), bOpens = bSeaOpening && L.Action.Desk().Opening();
	L.Action.Stroll = bFilmed || bOpens ? SeaGrand::Stroll : 0.0;
	L.Action.Holds = bFilmed ? L.Film.Holds() : 0.0; // (-TheaterSeaEpic=1: a ship's end is never run through)
	if (L.Below != INDEX_NONE)
	{
		L.Action.Holds = 1.0; // (what is seen under the water takes as long as it takes: a charge sinks, a torpedo runs)
	}
	if (L.Action.IsNight() && L.Camera.Craning())
	{
		L.Action.Holds = 1.0; // (the opening look over the convoy is not cut short)
	}
	L.Action.Awaits = bFilmed ? L.Film.Awaits() : -1.0;
	if (bFilmed && L.Action.Behind() > 1.0 && L.Film.Ends(FreeDt, L.Action.Desk().Chases()))
	{
		RunOnTo(L.Action.RunOn(Views));
		L.Film.Leave(); // (a fresh shot from where they have come to)
	}
	if (bOpens && L.Action.Behind() > 1.0 && L.Opening.Ends(FreeDt))
	{
		RunOnTo(L.Action.RunOn(Views)); // (and he takes over where they have come to)
	}
	if (BeganAt < 0.0 && !L.Action.Desk().Waiting())
	{
		BeganAt = RealT;
	}
	OutT = L.Action.Step(FreeDt, Views);
	if (L.Action.IsNight())
	{
		FVector2D Now = FVector2D::ZeroVector;
		L.Action.Hours().Middle(OutT, Now.X, Now.Y);
		if (L.Action.Leapt())
		{
			L.Came = Now - L.Middle;
			L.bCame = true;
		}
		L.Middle = Now;
	}
	if (L.Action.Failures > 0 && !L.bSaidFailure)
	{
		L.bSaidFailure = true;
		UE_LOG(LogTheater, Warning, TEXT("Sea battle (live): the rules did not answer: %s"), *SeaLiveParts::Broad(L.Action.LastError));
	}
	return true;
}

bool ASeaBattle::LiveLeapt() const
{
	return LivePart.IsValid() && LivePart->Action.Leapt();
}

bool ASeaBattle::LiveNight() const
{
	return LivePart.IsValid() && LivePart->Action.IsNight();
}

FVector2D ASeaBattle::LiveCorner(double BoardSize) const
{
	return LivePart.IsValid() && LivePart->Action.IsNight() ? LivePart->Middle - FVector2D(0.5 * BoardSize, 0.5 * BoardSize) : FVector2D::ZeroVector;
}

void ASeaBattle::WatchEnds()
{
	struct FEnds : SeaDirector::Doom
	{
		explicit FEnds(const ASeaBattle& In) : Of(In) {}
		virtual bool Goes(int Key, double BattleT, ShipEnd::Hers& Out, double& OutT, double& OutPace) const override
		{
			return Of.Stage && Of.Stage->GoesDown(Key, BattleT, Out, OutT, OutPace);
		}
		const ASeaBattle& Of;
	};
	FilmDoom = MakeShared<FEnds>(*this);
}

void ASeaBattle::BoardShips()
{
	// (what every place at every gun and off every rail shows, worked out beforehand on her finest model: Tools/sea_aboard/bake.sh)
	std::string Text, Why;
	const std::shared_ptr<std::map<std::string, SeaAboard::Faces>> Faces = std::make_shared<std::map<std::string, SeaAboard::Faces>>();
	if (!LandJson::ReadFile(TCHAR_TO_UTF8(*FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Data/SeaAboard.json"))), Text) || !SeaAboard::ReadFaces(Text, *Faces, Why))
	{
		UE_LOG(LogTheater, Warning, TEXT("Sea battle: Content/Data/SeaAboard.json does not read (%s): nobody aboard is filmed from near."), Why.empty() ? TEXT("no such file") : UTF8_TO_TCHAR(Why.c_str()));
	}
	// (and the places on her decks from which her men are seen running to their guns, of the same making)
	const std::shared_ptr<std::map<std::string, SeaRush::Hers>> Rush = std::make_shared<std::map<std::string, SeaRush::Hers>>();
	if (bCrewStations && bLiveBattle
		&& (!LandJson::ReadFile(TCHAR_TO_UTF8(*FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Data/SeaRush.json"))), Text) || !SeaRush::Read(Text, *Rush, Why)))
	{
		UE_LOG(LogTheater, Warning, TEXT("Sea battle: Content/Data/SeaRush.json does not read (%s): no battle opens among the men."), Why.empty() ? TEXT("no such file") : UTF8_TO_TCHAR(Why.c_str()));
	}
	FilmMen = MakeShared<SeaAboard::Men>();
	FilmMen->Of = [this, Faces, Rush](int Key, SeaAboard::Her& Out)
	{
		AAirStage::FAboard Hers;
		if (!Stage || !Stage->AboardOf(Key, Hers))
		{
			return false;
		}
		const auto Known = Faces->find(std::string(TCHAR_TO_UTF8(*Hers.Model)));
		Out.Decks = Hers.Decks;
		Out.Men = Hers.Men;
		Out.Guns = Hers.Guns;
		Out.Burns = Hers.Burns;
		Out.Serve = [this, Key](int Gun) { return Stage ? static_cast<int>(Stage->CrewAtGun(Key, Gun)) : 0; };
		Out.Rail = [this, Key](int Side, std::vector<double>& Along) { return Stage && Stage->CrewAtRail(Key, Side, Along); };
		if (bGunsTurn)
		{
			Out.Mounts = Stage->GunMountsOf(Key);
			Out.Lay = [this, Key](int Gun, SeaAboard::Laid& Lies)
			{
				FVector2D Axis;
				FVector Trunnions;
				return Stage && Stage->LightGunPose(Key, Gun, Lies.Turn, Lies.Raise, Axis, Trunnions);
			};
			Out.Heads = [this, Key](int Gun, std::vector<SeaAboard::Vec>& Tops)
			{
				std::vector<ShipCrew::GunHand> Hands;
				if (!Stage || !Stage->CrewStandsAtGun(Key, Gun, Hands)) return false;
				Tops.clear();
				for (const ShipCrew::GunHand& One : Hands) Tops.push_back(SeaAboard::Vec{ One.Feet.X, One.Feet.Y, One.Feet.Z + One.Head });
				return true;
			};
		}
		Out.Seen = Known == Faces->end() ? nullptr : &Known->second;
		const auto Runs = Rush->find(std::string(TCHAR_TO_UTF8(*Hers.Model)));
		Out.Rush = Runs == Rush->end() ? nullptr : &Runs->second;
		Out.Foresee = [this, Key](double Every, int Many, double GongIn, SeaRush::Crew& Then) { return Stage && Stage->CrewForesees(Key, Every, Many, GongIn, Then); };
		const FVector At = BoardOf(Hers.At);
		const auto Way = [this, &At](const FVector& Metre)
		{
			const FVector Off = (BoardOf(Metre) - At).GetSafeNormal();
			return SeaAboard::Vec{ Off.X, Off.Y, Off.Z };
		};
		Out.Lies.At = SeaAboard::Vec{ At.X, At.Y, At.Z };
		Out.Lies.Ahead = Way(Hers.Ahead);
		Out.Lies.Starboard = Way(Hers.Starboard);
		Out.Lies.Up = Way(Hers.Up);
		if (bSeaDrench)
		{
			// (a camera on her weather deck keeps clear of her great guns, wherever they are trained)
			Out.Barrels = [this, Key, Lies = Out.Lies](std::vector<SeaSoak::Barrel>& Great)
			{
				TArray<FStageTurret> Turrets;
				const double* Long = DrawnLong.Find(Key);
				if (!Stage || !Stage->Turrets(Key, Turrets)) return;
				for (const FStageTurret& Each : Turrets)
				{
					TArray<FVector> Muzzles;
					FVector Bore = FVector::ForwardVector;
					bool bNear = false;
					if (!Stage->TurretMuzzles(Key, Each.Mount, Muzzles, Bore, bNear)) continue;
					const auto Hers = [&Lies](const FVector& Off)
					{
						const SeaAboard::Vec V{ Off.X, Off.Y, Off.Z };
						return SeaAboard::Vec{ V.X * Lies.Ahead.X + V.Y * Lies.Ahead.Y + V.Z * Lies.Ahead.Z, V.X * Lies.Starboard.X + V.Y * Lies.Starboard.Y + V.Z * Lies.Starboard.Z, V.X * Lies.Up.X + V.Y * Lies.Up.Y + V.Z * Lies.Up.Z };
					};
					const FVector Middle(Lies.At.X, Lies.At.Y, Lies.At.Z);
					for (const FVector& Muzzle : Muzzles)
					{
						const FVector Is = BoardOf(Muzzle);
						Great.push_back({ Hers(Is - Middle), Hers((BoardOf(Muzzle + Bore * UnitsPerMetre) - Is).GetSafeNormal()), FMath::Clamp(0.055 * (Long ? *Long : 200.0), 4.0, 16.0) });
					}
				}
			};
		}
		return true;
	};
	UE_LOG(LogTheater, Display, TEXT("Sea battle: the film camera goes among the men of the finer ships (%d models with a place at their guns)."), static_cast<int32>(Faces->size()));
}

void ASeaBattle::LiveNote(const SeaShow::Show& Show, double BattleT)
{
	LivePart->Film.Note(Show.Effects, BattleT);
}

bool ASeaBattle::OpensOn(const SeaShow::Show& Show, double Dt, SeaLiveEye::Shot& Out)
{
	FSeaLivePart& L = *LivePart;
	SeaAdmiral::Desk& Desk = L.Action.Desk();
	const bool bWaits = Desk.Waiting(), bOpens = Desk.Opening();
	int32 Flag = INDEX_NONE;
	if (Stage && (bWaits || bOpens))
	{
		const SeaShow::ShipOut* Ship = SeaLiveEye::FlagshipOf(Show, FreeSide, [this](int Key) { return Stage->HasCrew(Key); });
		Flag = bOpens && L.Opening.Rolling() ? L.Opening.On() : Ship ? Ship->Key : INDEX_NONE;
	}
	if (Stage)
	{
		Stage->KeepAtHand(Flag);
	}
	if (!bWaits && !bOpens)
	{
		L.Opening.Leave();
		return false;
	}
	L.Opening.bSun = FilmSun(L.Opening.SunFrom, L.Opening.SunUp);
	if (!L.Opening.Of)
	{
		L.Opening.Of = FilmMen->Of;
	}
	if (bWaits)
	{
		L.Opening.Waits(Flag, Dt); // (he reads the card: meanwhile it looks round aboard her for the first picture)
		return false;
	}
	if (!L.Opening.Rolling() && L.Opening.Begin(Flag))
	{
		UE_LOG(LogTheater, Display, TEXT("Sea battle (live): it opens on ship %d, among her men (-TheaterSeaOpening=1)."), Flag);
	}
	const bool bWas = L.Opening.Rolling();
	if (L.Opening.Frame(Dt, Out))
	{
		if (Out.bCut)
		{
			UE_LOG(LogTheater, Display, TEXT("Sea battle (live): the opening shows them %s, %.1f s after BEGIN."), UTF8_TO_TCHAR(SeaOpening::NameOf(L.Opening.Showing())), RealT - BeganAt);
		}
		return true;
	}
	if (!bWas)
	{
		UE_LOG(LogTheater, Display, TEXT("Sea battle (live): nothing to show aboard ship %d (she is not at hand in her finest form, or has no place for it): no opening."), Flag);
	}
	Desk.OpeningDone();
	return false;
}

bool ASeaBattle::FilmSun(double& OutFrom, double& OutUp) const
{
	const FVector Sun = bFieldDay ? DayKeyWay() : (Stage ? Stage->TowardSun() : FVector::ZeroVector);
	const FVector Origin = World(0.0, 0.0, 0.0);
	const double East = FVector::DotProduct(Sun, World(1.0, 0.0, 0.0) - Origin), North = FVector::DotProduct(Sun, World(0.0, 1.0, 0.0) - Origin);
	const bool bSun = East * East + North * North > 1.0e-6;
	OutFrom = bSun ? FMath::RadiansToDegrees(FMath::Atan2(East, North)) : 0.0;
	OutUp = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Sun.GetSafeNormal().Z, -1.0, 1.0)));
	return bSun;
}

void ASeaBattle::LiveAim(const SeaShow::Show& Show, double BattleT, FVector& From, FVector& To, double& Lens, bool& bOutCut)
{
	FSeaLivePart& L = *LivePart;
	SeaAdmiral::Desk& Desk = L.Action.Desk();
	int32 ViewW = 1600, ViewH = 1000;
	UWorld* Here = GetWorld();
	if (APlayerController* Controller = Here ? Here->GetFirstPlayerController() : nullptr)
	{
		Controller->GetViewportSize(ViewW, ViewH);
	}
	L.Aspect = ViewW > 0 && ViewH > 0 ? static_cast<double>(ViewW) / static_cast<double>(ViewH) : 1.6;
	const double Dt = FMath::Max(0.0, FreeDt);
	FreeRealNow += Dt;
	// (each hull's length as the stage fitted her, else the show's)
	SeaFreeEye::Lengths Long;
	Long.Of = [](const void* Context, int Key) -> double
	{
		const double* Found = static_cast<const TMap<int32, double>*>(Context)->Find(Key);
		return Found ? *Found : 0.0;
	};
	Long.Context = &DrawnLong;
	SeaLiveEye::Seen In;
	In.Show = &Show;
	In.Long = &Long;
	if (Stage)
	{
		// (the ships with a living crew: the wheel brings him alongside them)
		In.Beside.Of = [](const void* Context, int Key) { return static_cast<const AAirStage*>(Context)->BesideShip(Key); };
		In.Beside.Context = Stage.Get();
	}
	// (and whether a ship that goes down burns: her smoke hides her from the film on her lee side)
	struct FFireWatch { const AAirStage* Stage; double Now; } FireWatch{ Stage.Get(), BattleT };
	if (Stage)
	{
		In.Alight.Of = [](const void* Context, int Key) { const FFireWatch& Of = *static_cast<const FFireWatch*>(Context); return Of.Stage->FiresOn(Key, Of.Now) > 0; };
		In.Alight.Context = &FireWatch;
		In.Great.Of = [](const void* Context, int Key, std::vector<double>& Ahead)
		{
			TArray<FStageTurret> Has;
			if (!static_cast<const AAirStage*>(Context)->Turrets(Key, Has)) return false;
			for (const FStageTurret& Each : Has)
			{
				if (FMath::Abs(Each.Right) < 1.0) Ahead.push_back(Each.Fore);
			}
			return true;
		};
		In.Great.Context = Stage.Get();
	}
	In.MySide = FreeSide;
	In.RealDt = Dt;
	In.Pace = L.Action.Asked();
	In.Aspect = L.Aspect;
	In.Sea = &FreeFloor;
	In.BoardSize = Show.Board().Size;
	In.Ceiling = FreeCeiling;
	if (L.Action.IsNight())
	{
		// (a convoy steams a hundred kilometres in a night: his board lies round it wherever it is)
		const FVector2D Corner = LiveCorner(In.BoardSize);
		In.BoardX = Corner.X;
		In.BoardY = Corner.Y;
		In.bConvoy = true;
		const bool bTaken = L.Action.NightLook(); // (a boat he took in hand: the view goes to her)
		L.NightFilm.Frame(Desk, bTaken || SeaFreeEye::HandsMove(L.Hands), L.bCame, L.Below != INDEX_NONE);
		if (bTaken && L.Below != INDEX_NONE)
		{
			Under->LetGo();
		}
		if (L.bCame)
		{
			L.Camera.Carry(In, SeaShow::Vec(L.Came.X, L.Came.Y, 0.0));
			L.Film.Leave(); // (a fresh shot, from what there is to see now)
			L.bCame = false;
		}
	}
	SeaLiveEye::Shot Filmed;
	const bool bOpens = bSeaOpening && OpensOn(Show, Dt, Filmed);
	const bool bFilm = L.Camera.Films(Desk, Dt);
	if (bFilm && !bOpens)
	{
		// (where the sun stands on the board: a ship lit from the side has a shape)
		double SunUp = 0.0;
		L.Film.bSun = FilmSun(L.Film.SunFrom, SunUp);
		if (GrandBody)
		{
			L.Film.bGrand = true;
			L.Film.Men = FilmMen.Get();
			L.Film.bEpic = FilmDoom.IsValid();
			L.Film.Dying = FilmDoom.Get();
			L.Film.SunUp = SunUp;
			// (a bow that goes into a sea, where the bows throw their filmed sheets; a deck under the water of a near miss, where the
			// misses fling theirs over the ships)
			L.Film.bPlunge = bSeaDrench && Weather.IsValid() && Effects.IsValid() && Effects->HasFilmWater();
			L.Film.bDrench = bSeaDrench && bFlungWater && FilmMen.IsValid() && Effects.IsValid() && Effects->HasFilmFling();
		}
		Filmed = L.Film.Frame(In, BattleT);
	}
	else
	{
		L.Film.Leave();
	}
	if (SeaFreeEye::HandsMove(L.Hands))
	{
		// (the row `stepback`: a hand on the camera is a hand on the screen)
		Desk.Touched();
		if (L.Below != INDEX_NONE && L.BelowFor > 0.5)
		{
			Under->LetGo(); // (up, and it is his from there; a key still down from before is no word against it)
		}
	}
	const bool bBelow = !bOpens && LiveBelow(Show, BattleT, bFilm, Filmed);
	L.Seen = L.Camera.Frame(In, Desk, L.Hands, bFilm || bBelow ? &Filmed : nullptr);
	if (GrandBody)
	{
		// (his own view is a commander's, from high up: it trembles, where the man with the film camera is thrown about; and a
		// camera waiting beside a ship for the shells keeps some of the columns of water for them, SeaShow::ColumnRoom. Under the
		// water the blows are FSeaUnder's own, ShakeAt)
		GrandFelt = bBelow ? 0.0 : bFilm ? 1.0 : 0.35;
		GrandRoll = L.Seen.Roll;
		GrandKept = bFilm && !bOpens ? L.Film.KeepsColumns() : 0;
		GrandKeptWithin = L.Film.KeepsWithin();
	}
	FreeHero = bBelow ? INDEX_NONE : bOpens ? L.Opening.On() : bFilm ? L.Film.On() : L.Camera.Following();
	bOutCut = L.Seen.bCut;
	From = World(L.Seen.Eye.X, L.Seen.Eye.Y, L.Seen.Eye.Z);
	To = World(L.Seen.Look.X, L.Seen.Look.Y, L.Seen.Look.Z);
	Lens = L.Seen.Lens;
	// (and the desk sees the same picture: its tags, its pointing, its own clock; the screen says its size itself)
	SeaLive::StandsOf(Show, Long, L.Stands);
	if (!bShellDye)
	{
		for (SeaAdmiral::Stand& Each : L.Stands)
		{
			Each.Dyes.clear(); // (the show knows them always; the water is white all the same)
		}
	}
	if (L.Drive.On())
	{
		SeaLive::SidesOf(Show, L.Stands, L.Sides);
	}
	const SeaAdmiral::Lens Glass = SeaLive::GlassOf(L.Seen.Eye, L.Seen.Look, L.Seen.Lens, L.Aspect, L.Seen.Roll);
	Desk.See(BattleT, Dt, L.Stands, Glass, 0.0, 0.0, 1.0);
	std::vector<std::string> Sounds = Desk.TakeSounds();
	if (ConvoyDesk::Desk* Night = L.Action.NightDesk())
	{
		// (a convoy's night: that desk alone is on the screen. Under the water nothing is laid on the picture)
		Night->See(Dt, bBelow ? ConvoyDesk::Lens() : L.Action.NightGlass(Glass), 0.0, 0.0, 1.0);
		Sounds = L.Action.NightSounds();
	}
	for (const std::string& Name : Sounds)
	{
		// (a ship he picks answers as her kind does on the campaign map, and as loudly; with the row off she clicks)
		const FString Sound = SeaLiveParts::Broad(Name);
		const bool bShip = Sound.StartsWith(TEXT("ship:")), bAnswers = bShip && CampaignSounds::ShipsAnswer();
		CampaignSounds::Play(this, bAnswers ? CampaignSounds::OfOrder(Sound) : bShip ? TEXT("click") : *Sound, bAnswers ? 0.35f : 0.6f);
	}
	const std::vector<std::string> Learnt = Desk.TakeLearnt();
	if (!Learnt.empty() && GConfig)
	{
		FString Kept;
		GConfig->GetString(SeaLiveParts::TipSection, SeaLiveParts::TipKey, Kept, GGameUserSettingsIni);
		for (const std::string& Tip : Learnt)
		{
			Kept += (Kept.IsEmpty() ? TEXT("") : TEXT(",")) + SeaLiveParts::Broad(Tip);
		}
		GConfig->SetString(SeaLiveParts::TipSection, SeaLiveParts::TipKey, *Kept, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	L.RealFor += Dt;
	L.OverFor = L.Action.Over() ? FMath::Max(L.OverFor, 0.0) + Dt : -1.0;
}

bool ASeaBattle::LiveBelow(const SeaShow::Show& Show, double BattleT, bool bRolls, SeaLiveEye::Shot& Out)
{
	FSeaLivePart& L = *LivePart;
	const int32 Was = L.Below;
	L.Below = Under ? Under->LiveNow(BattleT, bRolls) : INDEX_NONE;
	FVector At = FVector::ZeroVector, Toward = FVector::ForwardVector;
	double Lens = 50.0;
	if (L.Below != INDEX_NONE && !Under->EyeFor(L.Below, Show, BattleT, At, Toward, Lens))
	{
		L.Below = INDEX_NONE;
	}
	L.BelowFor = L.Below != INDEX_NONE && L.Below == Was ? L.BelowFor + FMath::Max(0.0, FreeDt) : 0.0;
	UnderWindow = L.Below;
	if (L.Below == INDEX_NONE)
	{
		Out.bCut = Out.bCut || Was != INDEX_NONE; // (the film goes on over the water: a clean cut)
		return false;
	}
	const FVector Eye = BoardOf(At), Look = BoardOf(Toward);
	Out = SeaLiveEye::Shot();
	Out.Eye = SeaLiveEye::Vec{ Eye.X, Eye.Y, Eye.Z };
	Out.Look = SeaLiveEye::Vec{ Look.X, Look.Y, Look.Z };
	Out.Lens = Lens;
	const bool bPicture = Under->TookCut(); // (a window holds several pictures)
	Out.bCut = L.Below != Was || bPicture;
	return true;
}

FVector ASeaBattle::LiveDiveFrom() const
{
	if (!LivePart.IsValid())
	{
		return EyeAt;
	}
	const SeaAdmiral::Desk& Desk = LivePart->Action.Desk();
	const ConvoyDesk::Desk* Night = LivePart->Action.NightDesk();
	const std::vector<int> InHand = Night ? Night->InHand() : Desk.InHand();
	const int Piece = Desk.Locked() >= 0 ? Desk.Locked() : InHand.empty() ? -1 : InHand.front();
	for (const SeaAdmiral::Stand& Each : LivePart->Stands)
	{
		if (Piece >= 0 && Each.Piece == Piece && Each.bShown)
		{
			return World(Each.X, Each.Y, 0.0);
		}
	}
	return World(LivePart->Seen.Look.X, LivePart->Seen.Look.Y, 0.0);
}

void ASeaBattle::LiveCut(double BattleT)
{
	const SeaDirector::Director& Film = LivePart->Film;
	const int Hero = LivePart->Opening.Rolling() ? LivePart->Opening.On() : Film.On();
	TArray<TPair<int32, FVector>> Aims;
	if (bGunsTurn && FilmMen && Film.AtGun() > 0)
	{
		std::vector<std::pair<int, SeaAboard::Vec>> Firing;
		FilmMen->Aims(Film.On(), Film.AtGun(), BattleT, Firing);
		for (const std::pair<int, SeaAboard::Vec>& Each : Firing)
		{
			Aims.Emplace(Each.first, World(Each.second.X, Each.second.Y, Each.second.Z));
		}
	}
	Stage->CutTo(EyeAt, EyeFacing.Vector(), EyeLens, BattleT, Hero, Aims);
}

void ASeaBattle::DriveLive(double BattleT)
{
	FSeaLivePart& L = *LivePart;
	const FVector2D Room = ScreenFrame.IsValid() ? FVector2D(ScreenFrame->GetCachedGeometry().GetLocalSize()) : FVector2D::ZeroVector;
	if (!L.Drive.On() || Room.X <= 1.0 || Room.Y <= 1.0)
	{
		return;
	}
	if (L.Action.Desk().AsksChase(3.0))
	{
		L.Action.Desk().Press("no"); // (nobody at the keys to say whether to pursue: it does)
	}
	SeaLive::Bench Hand;
	Hand.Desk = &L.Action.Desk();
	Hand.Night = L.Action.NightDesk();
	Hand.Hands = &L.Hands;
	Hand.Stands = &L.Stands;
	Hand.Sides = &L.Sides;
	Hand.MySide = FreeSide;
	Hand.Glass = SeaLive::GlassOf(L.Seen.Eye, L.Seen.Look, L.Seen.Lens, L.Aspect, L.Seen.Roll);
	Hand.Wide = Room.X;
	Hand.High = Room.Y;
	// (one step a frame: the desk paints between a question and its answer, and the engine keeps only the last picture asked)
	const SeaLive::DriveStep* Step = L.Drive.Due(L.RealFor, BattleT, L.OverFor, L.Film.Rolling() ? SeaDirector::NameOf(L.Film.Showing()) : nullptr, L.Film.Age());
	if (!Step)
	{
		return;
	}
	const bool bTook = SeaLive::Do(*Step, Hand);
	const FString First = Step->Words.empty() ? FString() : SeaLiveParts::Broad(Step->Words[0]);
	UE_LOG(LogTheater, Display, TEXT("Sea battle (live): the drive at %.1f s, battle %.0f s: %s %s%s"), L.RealFor, BattleT, *SeaLiveParts::Broad(Step->Verb), *First,
		bTook ? TEXT("") : TEXT(" (nothing took it)"));
	if (Step->Verb == "picture")
	{
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(L.Pictures, First + TEXT(".png")), true, false); // (with the screen: the desk is in the picture)
		bLastFrameApart = true;
	}
	else if (Step->Verb == "quit")
	{
		Quit(TEXT("the live battle's drive is over"));
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The close.

void ASeaBattle::CloseLive()
{
	UE_LOG(LogTheater, Display, TEXT("Sea battle (live): closed after %.0f s, %d views, %d orders (%d refused), %d calls failed%s%s."), LivePart->RealFor, LivePart->Action.Views, LivePart->Action.OrdersSent,
		LivePart->Action.OrdersRefused, LivePart->Action.Failures, LivePart->Action.Answer().empty() ? TEXT("; no result") : TEXT(""),
		LivePart->Action.LastError.empty() ? TEXT("") : *(TEXT("; the last trouble: ") + SeaLiveParts::Broad(LivePart->Action.LastError)));
	if (LivePart->Drive.On())
	{
		Quit(TEXT("the live battle's drive closed it")); // (its own "quit" would go down with the scene, and the campaign stand open behind it)
		return;
	}
	// (as the month's scene ends: the keys and the pointer to a guard over the map, which gives them back once the key or the
	// click that closed it is let go; the screen down, the campaign's own eye; the scene destroyed, which gives back the room,
	// the table and the frame, and only then the answer, so the campaign finds its own map again)
	APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (bOwnInput && Controller)
	{
		bOwnInput = false;
		SSeaKeyGuard::Raise(Controller);
	}
	HideScreen();
	if (Controller)
	{
		Controller->SetViewTarget(Controller->GetPawn());
	}
	Destroy(); // (EndPlay hands the answer back, last of all)
}

void ASeaBattle::GiveBack(const FString& Answer)
{
	TFunction<void(const FString&)> Hand = MoveTemp(HandBack);
	HandBack = nullptr;
	if (Hand)
	{
		Hand(Answer);
	}
}

FString ASeaBattle::LiveAnswer() const
{
	return LivePart.IsValid() ? SeaLiveParts::Broad(LivePart->Action.Answer()) : FString();
}
