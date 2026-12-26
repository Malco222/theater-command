#include "Effects/BattleEffects.h"

#include "Async/ParallelFor.h"
#include "Campaign/TheaterSpeed.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Effects/TheaterPuffMesh.h"
#include "Engine/Scene.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TheaterCommand.h"

#include <array>
#include <string_view>

namespace
{
	// (release 2's rows "landfire" and "airfire" set them: Release2Ship.cpp)
	TAutoConsoleVariable<int32> LandFireSwitch(TEXT("tc.Battle.LandFire"), 0,
		TEXT("1: burning vehicles, wrecks and houses in a land battle carry moving pictures of a real fuel fire. 0: the drawn tongues."));
	TAutoConsoleVariable<int32> ShellFilmSwitch(TEXT("tc.Battle.ShellFilm"), 0,
		TEXT("Release 2 (the row shellfilm): a land battle's shells and bombs that burst in the ground as moving pictures of a simulated burst (FBattleEffects::OfferFilmFires; needs M_LandFilm). 0: drawn piece by piece."));
	TAutoConsoleVariable<int32> CloseSmokeSwitch(TEXT("tc.Battle.CloseSmoke"), 0,
		TEXT("Release 2 (the row nearsmoke): 1: filmed smoke and shell bursts so close to the lens that a dot of their picture is wider than a pixel are rolled by eddies smaller than a dot (CloseBy in M_LandFire and M_LandFilm). 0: the picture's own dots."));
	TAutoConsoleVariable<int32> AirFireSwitch(TEXT("tc.Battle.AirFire"), 0,
		TEXT("1: a burning engine's or tank's flame in an air battle is a moving picture of a fire in the slipstream. 0: the drawn tongues."));
}

// ---------------------------------------------------------------------------------------------------------------------
// The recipe

bool FBattleFxRecipe::Load(const FString& Path, const TArray<FString>& Over)
{
	FString Text;
	TSharedPtr<FJsonObject> File;
	if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), File) || !File.IsValid())
	{
		return false;
	}
	Numbers.clear();
	Words.clear();
	Walk(MakeShared<FJsonValueObject>(File), std::string());
	// (a scene's own look laid over, file by file: the numbers it names replace the file's, the rest stay)
	for (const FString& OverPath : Over)
	{
		FString OverText;
		TSharedPtr<FJsonObject> OverFile;
		if (!FFileHelper::LoadFileToString(OverText, *OverPath) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(OverText), OverFile) || !OverFile.IsValid())
		{
			UE_LOG(LogTheater, Warning, TEXT("Battle effects: %s is missing or unreadable; the recipe stays as it is"), *OverPath);
			continue;
		}
		const size_t Before = Numbers.size();
		Walk(MakeShared<FJsonValueObject>(OverFile), std::string());
		UE_LOG(LogTheater, Display, TEXT("Battle effects: %s laid over the recipe (%d numbers added to the file's)"), *FPaths::GetCleanFilename(OverPath), static_cast<int32>(Numbers.size() - Before));
	}
	// (-TheaterFxSet=path=number,path=number: numbers set over the file's, for a switch flipped at launch)
	FString Sets;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterFxSet="), Sets, false))
	{
		TArray<FString> Parts;
		Sets.ParseIntoArray(Parts, TEXT(","), true);
		for (const FString& Part : Parts)
		{
			FString Key, Val;
			const bool bSplit = Part.Split(TEXT("="), &Key, &Val);
			Key.TrimStartAndEndInline();
			Val.TrimStartAndEndInline();
			if (bSplit && !Key.IsEmpty() && !Val.IsEmpty() && FCString::IsNumeric(*Val)) // (IsNumeric takes "" as a number)
			{
				Numbers[std::string(TCHAR_TO_UTF8(*Key))] = FCString::Atod(*Val);
				UE_LOG(LogTheater, Display, TEXT("Battle effects: the recipe's %s set to %s from the launch line"), *Key, *Val);
			}
			else
			{
				UE_LOG(LogTheater, Warning, TEXT("Battle effects: -TheaterFxSet part \"%s\" is not path=number; left out"), *Part);
			}
		}
	}
	return true;
}

void FBattleFxRecipe::Walk(const TSharedPtr<FJsonValue>& Value, const std::string& Path)
{
	if (!Value.IsValid())
	{
		return;
	}
	switch (Value->Type)
	{
	case EJson::Object:
	{
		const TSharedPtr<FJsonObject> Object = Value->AsObject();
		if (Object.IsValid())
		{
			for (const auto& Field : Object->Values) // (keyed by FString or, in newer engines, FSharedString)
			{
				const std::string Name(TCHAR_TO_UTF8(*Field.Key));
				Walk(Field.Value, Path.empty() ? Name : Path + "." + Name);
			}
		}
		break;
	}
	case EJson::Array:
	{
		const TArray<TSharedPtr<FJsonValue>>& List = Value->AsArray();
		for (int32 Index = 0; Index < List.Num(); ++Index)
		{
			Walk(List[Index], Path + "." + std::to_string(Index));
		}
		break;
	}
	case EJson::Number:
		Numbers[Path] = Value->AsNumber();
		break;
	case EJson::Boolean:
		Numbers[Path] = Value->AsBool() ? 1.0 : 0.0;
		break;
	case EJson::String:
		Words[Path] = std::string(TCHAR_TO_UTF8(*Value->AsString()));
		break;
	default:
		break;
	}
}

bool FBattleFxRecipe::Find(const char* Path, double& Out) const
{
	if (!Path)
	{
		return false;
	}
	const auto Found = Numbers.find(std::string_view(Path));
	if (Found == Numbers.end())
	{
		return false;
	}
	Out = Found->second;
	return true;
}

bool FBattleFxRecipe::FindWord(const char* Path, std::string& Out) const
{
	if (!Path)
	{
		return false;
	}
	const auto Found = Words.find(std::string_view(Path));
	if (Found == Words.end())
	{
		return false;
	}
	Out = Found->second;
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The effects

FBattleEffects::FBattleEffects() = default;

// (nothing of the engine's is touched here: it may be run while the world is being torn down; End does that. Only the
// kit's own Draw, if it is still on its worker, is waited for: it uses this)
FBattleEffects::~FBattleEffects()
{
	if (bDrawing && Drawing.IsValid())
	{
		Drawing.Wait();
	}
}

template <typename FWork>
void FBattleEffects::Do(FWork&& Work, bool bWhenReady)
{
	// (the production lead's FX2: while the kit draws on its worker, TickBegin to TickEnd, what is asked of it waits
	// here, in the order asked, with its arguments copied, and TickEnd does it. Otherwise it is done now, as ever)
	if (bWhenReady && !IsReady())
	{
		return;
	}
	if (bDrawing)
	{
		Held.Emplace(Forward<FWork>(Work));
		return;
	}
	Work();
}

void FBattleEffects::End()
{
	// (the kit drawing on its worker: waited for, and what was asked of it meanwhile let go with the rest)
	if (bDrawing && Drawing.IsValid())
	{
		Drawing.Wait();
	}
	Drawing = UE::Tasks::TTask<int32>();
	bDrawing = false;
	DrawFrame.Reset();
	Held.Reset();
	if (Mesh.IsValid())
	{
		Mesh->DestroyComponent();
	}
	for (TWeakObjectPtr<UPointLightComponent>& Lamp : LampLights)
	{
		if (Lamp.IsValid())
		{
			Lamp->DestroyComponent();
		}
		Lamp.Reset();
	}
	Mesh.Reset();
	Ink.Reset();
	bSoftInk = false;
	SoftMetres = 0.0f;
	FilmFires = EFilmFires::None;
	bFilmFires = bNoFilmFires = bFilmBursts = bNoFilmBursts = bGunFilm = bFilmShots = bNoFilmShots = false;
	Holder.Reset();
	AskedRule = TheaterFx::Battle::LampRule(); // (a kit begun again for another scene hands its lamps out as ever until that one asks)
	LampShine = UsualLampShine;
	FireLampShare = 1.0f;
	Core.SetSmokePaint(1.0);
	Core.SetSmokeNight(0.0);
	Core.Clear();
	TestShots.Reset();
	TestStart = -1.0;
	Sections = 0;
	SectionsUsed = 0;
	LeanUsed = 0;
	LeanFolds.Reset();
	bShown = false;
	LogMost = -1;
	LogFrom = -1.0;
}

double FBattleEffects::GroundHeight(void* Context, double X, double Y)
{
	const FBattleEffects* Self = static_cast<const FBattleEffects*>(Context);
	if (!Self || !Self->GroundUnder)
	{
		return 0.0;
	}
	const double U = Self->UnitsPerMetre;
	return Self->GroundUnder(FVector(X * U, Y * U, 0.0)).Z / U;
}

bool FBattleEffects::GroundColourAt(void* Context, double X, double Y, double& Red, double& Green, double& Blue)
{
	const FBattleEffects* Self = static_cast<const FBattleEffects*>(Context);
	if (!Self || !Self->GroundColour)
	{
		return false;
	}
	const double U = Self->UnitsPerMetre;
	FLinearColor Seen(0.0f, 0.0f, 0.0f, 0.0f);
	if (!Self->GroundColour(FVector(X * U, Y * U, 0.0), Seen))
	{
		return false;
	}
	Red = 255.0 * Seen.R;
	Green = 255.0 * Seen.G;
	Blue = 255.0 * Seen.B;
	return true;
}

TheaterFx::Vec FBattleEffects::ToFx(const FVector& World) const
{
	return TheaterFx::Vec(World.X / UnitsPerMetre, World.Y / UnitsPerMetre, World.Z / UnitsPerMetre);
}

TheaterFx::Vec FBattleEffects::ToFxWay(const FVector& Way) const
{
	return TheaterFx::Vec(Way.X, Way.Y, Way.Z);
}

double FBattleEffects::Time() const
{
	// (one clock for everything: the time Tick was last given, so what happens and what is drawn always agree)
	return Clock;
}

bool FBattleEffects::Begin(USceneComponent* Parent, double InUnitsPerMetre, TFunction<FVector(const FVector&)> InGroundUnder)
{
	if (IsReady())
	{
		return true;
	}
	if (!Parent || !Parent->GetOwner() || InUnitsPerMetre <= 0.0)
	{
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: no parent to hang on, or no scale; nothing will be drawn"));
		return false;
	}
	const FString Path = FPaths::ProjectContentDir() / TEXT("Effects") / TEXT("battle-fx.json");
	TArray<FString> OverPaths;
	for (const FString& Name : Over)
	{
		OverPaths.Add(FPaths::ProjectContentDir() / TEXT("Effects") / Name);
	}
	if (!Book.Load(Path, OverPaths))
	{
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: the recipe is missing or unreadable (%s); nothing will be drawn"), *Path);
		return false;
	}
	// (M_BattlePuffs reads the colours as sRGB bytes, so a dark smoke keeps its hue; without it (build_content.py not run
	// since it came), M_Highlight and plain bytes, as before)
	UMaterialInterface* Puffs = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_BattlePuffs.M_BattlePuffs"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	const bool bGammaBytes = Puffs != nullptr;
	bOwnPuffs = bGammaBytes;
	UMaterialInterface* Highlight = Puffs ? Puffs : LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Highlight.M_Highlight"));
	if (!Highlight)
	{
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: M_Highlight is missing (run Tools/build_content.sh); nothing will be drawn"));
		return false;
	}
	Holder = Parent;
	UnitsPerMetre = InUnitsPerMetre;
	GroundUnder = MoveTemp(InGroundUnder);
	AActor* Owner = Parent->GetOwner();

	// The puffs: one mesh, in world places (it takes no turn or scale from its parent), never in shadow or collision.
	UTheaterPuffMesh* Made = NewObject<UTheaterPuffMesh>(Owner, MakeUniqueObjectName(Owner, UTheaterPuffMesh::StaticClass(), TEXT("BattleEffects")));
	Made->bUseAsyncCooking = false;
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCastShadow(false);
	Made->SetupAttachment(Parent);
	Made->SetUsingAbsoluteLocation(true);
	Made->SetUsingAbsoluteRotation(true);
	Made->SetUsingAbsoluteScale(true);
	Made->RegisterComponent();
	Made->SetWorldTransform(FTransform::Identity);
	Mesh = Made;
	// (its colours are the recipe's own: Brightness 1, where the map's lines take 1.6)
	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Highlight, Made);
	Instance->SetScalarParameterValue(TEXT("Brightness"), 1.0f);
	Made->SetMaterial(0, Instance); // (held here, in the mesh's own list, before it has any section: Ink only watches it)
	Ink = Instance;

	// The flashes' lamps: a few, shadowless, out until a flash lights one.
	Core.Setup(&Book, &FBattleEffects::GroundHeight, this, 3u);
	Core.SetGroundColour(&FBattleEffects::GroundColourAt, this);
	Core.SetSrgbBytes(bGammaBytes); // (before any Draw, on this thread: no task is running yet)
	// (picture.lit_gain: the kit writes its colours that much darker and its hottest lights up to that much past white,
	// so the material's brightness must be the same number for all else to look as it did)
	InkBrightness = static_cast<float>(Core.PictureGain());
	Instance->SetScalarParameterValue(TEXT("Brightness"), InkBrightness);
	bSoftInk = false;
	double Candela = 2000.0;
	Book.Find("game.lamp_candela_at_full", Candela);
	LampsInUse = LampsAsked(); // (game.max_lamps, or the scene's SetLampRule given before Begin)
	LampCandela = Candela * FMath::Square(UnitsPerMetre / 100.0); // (the recipe's candelas are at 100 units a metre)
	for (int32 Index = 0; Index < LampsInUse; ++Index)
	{
		LampLights[Index] = MakeLamp(Owner, Parent);
	}
	Core.SetLampRule(AskedRule); // (Setup put the kit's back to the default; the scene's, given before Begin, again)
	if (AskedRule.Asks())
	{
		LampsByRule();
	}
	const UWorld* World = Parent->GetWorld();
	Clock = World ? World->GetTimeSeconds() : 0.0; // (until the first Tick)
	UE_LOG(LogTheater, Log, TEXT("Battle effects ready: %.2f world units a metre, room for %d puffs, %d lamps; colours %s"), UnitsPerMetre, Core.Room(), LampsInUse,
		bGammaBytes ? TEXT("as sRGB bytes (M_BattlePuffs)") : TEXT("as plain bytes (M_Highlight: run Tools/build_content.sh for M_BattlePuffs, darker smoke keeps its hue)"));
	return true;
}

bool FBattleEffects::IsReady() const
{
	return Mesh.IsValid() && Ink.IsValid();
}

UPointLightComponent* FBattleEffects::MakeLamp(AActor* Owner, USceneComponent* Parent)
{
	// (a flash's lamp: shadowless, out until a flash lights one)
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(Owner);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetupAttachment(Parent);
	Lamp->SetUsingAbsoluteLocation(true);
	Lamp->SetCastShadows(false);
	Lamp->IntensityUnits = ELightUnits::Candelas;
	Lamp->bUseInverseSquaredFalloff = true;
	Lamp->SetSpecularScale(LampShine);
	Lamp->SetIntensity(0.0f);
	Lamp->RegisterComponent();
	Lamp->SetVisibility(false);
	return Lamp;
}

void FBattleEffects::LampsByRule()
{
	// (the look review of 25 November: under a scene's rule (the sea's) a lamp is a gun flash of 6,600 to 58,000 cd
	// reaching 115 to 360 m and lit for 6 to 12 frames. Lumen's surface cache is lit over several frames and cannot
	// follow it: it would cost GPU time and leave an after-glow on hulls and water. So such lamps light directly
	// only, and put nothing into the volumetric fog. Lamps made without a rule (ground, air) are never touched: the
	// engine's defaults, 1 and 1, as ever; a rule taken back to the default puts them back. Their shine is SetLampShine's)
	const float Indirect = AskedRule.Asks() ? 0.0f : 1.0f;
	for (int32 Index = 0; Index < LampsInUse; ++Index)
	{
		if (LampLights[Index].IsValid())
		{
			LampLights[Index]->SetIndirectLightingIntensity(Indirect);
			LampLights[Index]->SetVolumetricScatteringIntensity(Indirect);
		}
	}
}

void FBattleEffects::SetFireLampShare(float Share)
{
	FireLampShare = FMath::Clamp(Share, 0.0f, 1.0f); // (the next frame's lamps have it: each is lit afresh every frame)
}

void FBattleEffects::SetLampShine(float Share)
{
	LampShine = FMath::Clamp(Share, 0.0f, 1.0f);
	for (TWeakObjectPtr<UPointLightComponent>& Lamp : LampLights)
	{
		if (Lamp.IsValid())
		{
			Lamp->SetSpecularScale(LampShine);
		}
	}
}

int32 FBattleEffects::LampsAsked() const
{
	// (the scene's rule's Most, or game.max_lamps (2); never over MostLamps, the kit's own cap)
	if (AskedRule.Most > 0)
	{
		return FMath::Clamp(AskedRule.Most, 0, MostLamps);
	}
	double Wanted = 2.0;
	Book.Find("game.max_lamps", Wanted);
	return FMath::Clamp(static_cast<int32>(Wanted), 0, MostLamps);
}

void FBattleEffects::SetLampRule(const TheaterFx::Battle::LampRule& Rule)
{
	// (the sea's night fight, 25 November: see the header. Before Begin it is kept for Begin, which makes that many lamps;
	// after it the lamps still wanted are made here, on this thread, and any no longer wanted put out. A scene that never
	// calls it makes no lamp more than game.max_lamps, and its lamps go as ever)
	AskedRule = Rule;
	AskedRule.Most = FMath::Clamp(Rule.Most, 0, MostLamps);
	if (IsReady() && Holder.IsValid() && Holder->GetOwner())
	{
		const int32 Want = LampsAsked();
		for (int32 Index = 0; Index < Want; ++Index)
		{
			if (!LampLights[Index].IsValid())
			{
				LampLights[Index] = MakeLamp(Holder->GetOwner(), Holder.Get());
			}
		}
		for (int32 Index = Want; Index < LampsInUse; ++Index)
		{
			if (LampLights[Index].IsValid())
			{
				LampLights[Index]->SetVisibility(false);
			}
		}
		LampsInUse = Want;
		LampsByRule();
		UE_LOG(LogTheater, Log, TEXT("Battle effects: lamp rule %d lamps, by the eye %s, a salvo within %.0f m and %.2f s one lamp at most %.1f times its strongest"), LampsInUse, AskedRule.bByEye ? TEXT("on") : TEXT("off"), AskedRule.MergeM, AskedRule.MergeS, AskedRule.MergeMost);
	}
	const TheaterFx::Battle::LampRule Given = AskedRule;
	Do([=, this]()
	{
		Core.SetLampRule(Given);
	}, false);
}

int32 FBattleEffects::PuffsDrawn() const
{
	return LastDrawn; // (as at the last Tick or TickEnd: never read from the kit while it may be drawing)
}

int32 FBattleEffects::PuffsAsked() const
{
	return LastAsked;
}

std::string FBattleEffects::Named(const FString& Text)
{
	// (the recipe's rows are lower case and its look-ups exact: "Earth" or "HMG" from a caller finds its row)
	return std::string(TCHAR_TO_UTF8(*Text.ToLower()));
}

void FBattleEffects::Shell(const FVector& WorldAt, const FString& Calibre, const FString& Ground, bool bOnArmour)
{
	Do([=, this]()
	{
		const std::string Size = Core.SizeOfCalibre(Named(Calibre).c_str());
		Core.Shell(Time(), ToFx(WorldAt), Size.c_str(), Named(Ground).c_str(), bOnArmour);
	});
}

void FBattleEffects::ShellOfSize(const FVector& WorldAt, const FString& Size, const FString& Ground, bool bOnArmour, const FVector& Inboard, const FVector& Goes, const FString& Dye)
{
	Do([=, this]()
	{
		Core.Shell(Time(), ToFx(WorldAt), Named(Size).c_str(), Named(Ground).c_str(), bOnArmour, ToFxWay(Inboard), ToFx(Goes), Named(Dye).c_str());
	});
}

void FBattleEffects::StandsBeside(const FVector& WorldAt, const FVector& Out, float ClearMetres)
{
	Do([=, this]()
	{
		Core.StandsBeside(ToFx(WorldAt), ToFxWay(Out), ClearMetres);
	});
}

void FBattleEffects::Skip(const FVector& WorldAt, const FVector& Heading, const FString& Ground, const FString& Nation)
{
	Do([=, this]()
	{
		Core.Skip(Time(), ToFx(WorldAt), ToFxWay(Heading), Named(Ground).c_str(), Named(Nation).c_str());
	});
}

void FBattleEffects::BowSpray(const FVector& WorldAt, const FVector& Out, const FVector& Goes, float TopMetres)
{
	Do([=, this]()
	{
		Core.BowSpray(Time(), ToFx(WorldAt), ToFxWay(Out), ToFx(Goes), TopMetres);
	});
}

void FBattleEffects::SideSpray(const FVector& WorldAt, const FVector& Out, const FVector& Goes, float TopMetres)
{
	Do([=, this]()
	{
		Core.SideSpray(Time(), ToFx(WorldAt), ToFxWay(Out), ToFx(Goes), TopMetres);
	});
}

void FBattleEffects::WaterAboard(const FVector& WorldAt, const FVector& Goes, float AfterSeconds, float TopMetres)
{
	Do([=, this]()
	{
		Core.WaterAboard(Time(), ToFx(WorldAt), ToFx(Goes), AfterSeconds, TopMetres);
	});
}

void FBattleEffects::Muzzle(const FVector& WorldAt, const FVector& Facing, const FString& Gun, const FString& Ground, float CalibreMm)
{
	Do([=, this]()
	{
		Core.Muzzle(Time(), ToFx(WorldAt), ToFxWay(Facing), Named(Gun).c_str(), Named(Ground).c_str(), CalibreMm);
	});
}

void FBattleEffects::VehicleDust(int32 Id, const FVector& SocketAt, const FVector& Velocity, const FString& Ground, bool bTracked)
{
	Do([=, this]()
	{
		Core.VehicleDust(Time(), Id, ToFx(SocketAt), ToFx(Velocity), Named(Ground).c_str(), bTracked);
	});
}

void FBattleEffects::Shots(int32 Gun, const FVector& From, const FVector& To, const FString& Weapon, int32 Rounds, float PerSecond, const FString& Ground, const FString& Nation)
{
	Do([=, this]()
	{
		Core.Shots(Time(), Gun, ToFx(From), ToFx(To), Named(Weapon).c_str(), Rounds, PerSecond, Named(Ground).c_str(), Named(Nation).c_str());
	});
}

void FBattleEffects::SolidShot(const FVector& From, const FVector& To, float Seconds, const FString& Nation)
{
	Do([=, this]()
	{
		Core.SolidShot(Time(), ToFx(From), ToFx(To), Seconds, Named(Nation).c_str());
	});
}

void FBattleEffects::AirGun(double Now, int32 Gun, const FVector& Muzzle, const FVector& Aim, const FVector& ShooterVelocity, const FString& Kind, float RatePerMinute, float MuzzleSpeed, const FString& Nation)
{
	Do([=, this]()
	{
		// (velocities are world units a second, as places are: the same ToFx turns both to metres)
		Core.AirGun(Now, Gun, ToFx(Muzzle), ToFx(Aim), ToFx(ShooterVelocity), Named(Kind).c_str(), RatePerMinute, MuzzleSpeed / UnitsPerMetre, Named(Nation).c_str());
	});
}

void FBattleEffects::AirGunStop(int32 Gun)
{
	Do([=, this]()
	{
		Core.AirGunStop(Gun);
	});
}

void FBattleEffects::AirHit(double Now, const FVector& At, const FVector& Normal, const FVector& AircraftVelocity, const FString& Kind, const FString& Part)
{
	Do([=, this]()
	{
		Core.AirHit(Now, ToFx(At), ToFxWay(Normal), ToFx(AircraftVelocity), Named(Kind).c_str(), Named(Part).c_str());
	});
}

void FBattleEffects::TrailStart(double Now, int32 Id, const FVector& At, const FVector& Velocity, const FString& Kind, float SpanMetres, int32 Look)
{
	Do([=, this]()
	{
		Core.TrailStart(Now, Id, ToFx(At), ToFx(Velocity), Named(Kind).c_str(), SpanMetres, Look);
	});
}

void FBattleEffects::TrailMove(double Now, int32 Id, const FVector& At, const FVector& Velocity, float Power)
{
	Do([=, this]()
	{
		Core.TrailMove(Now, Id, ToFx(At), ToFx(Velocity), Power);
	});
}

void FBattleEffects::TrailStop(int32 Id, bool bGoesOn)
{
	Do([=, this]()
	{
		Core.TrailStop(Id, bGoesOn);
	});
}

TheaterFx::Battle::Handover FBattleEffects::TrailTake(FBattleEffects& From, double Now, int32 Id, const FVector& At, const FVector& Velocity)
{
	// (the two kits' cores read each other's trail: only on this thread, with neither of them at its frame on a worker)
	if (!IsReady() || !From.IsReady() || bDrawing || From.bDrawing)
	{
		return TheaterFx::Battle::Handover::No;
	}
	return Core.TrailTake(From.Core, Now, Id, ToFx(At), ToFx(Velocity));
}

void FBattleEffects::TrailTell(FBattleEffects& From, int32 Id)
{
	if (IsReady() && From.IsReady() && !bDrawing && !From.bDrawing)
	{
		Core.TrailTell(From.Core, Id);
	}
}

void FBattleEffects::VapourMove(double Now, int32 Key, const FVector& At, const FVector& Velocity, float Strength, const TArray<FVector>& Engines, float Cover, float SpanMetres)
{
	// (at most four engines, in the kit's metres, held by value for the queued call)
	std::array<TheaterFx::Vec, 4> Places;
	int Count = 0;
	for (const FVector& Engine : Engines)
	{
		if (Count >= 4)
		{
			break;
		}
		Places[static_cast<size_t>(Count)] = ToFx(Engine);
		++Count;
	}
	Do([=, this]()
	{
		Core.VapourMove(Now, Key, ToFx(At), ToFx(Velocity), Strength, Places.data(), Count, Cover, SpanMetres);
	});
}

void FBattleEffects::VapourStop(int32 Key)
{
	Do([=, this]()
	{
		Core.VapourStop(Key);
	});
}

void FBattleEffects::AirFall(double Now, int32 Id, const FVector& At, const FVector& Velocity, const FString& Kind, float SpanMetres, double DeckZ, int32 Look, bool bBombs)
{
	Do([=, this]()
	{
		Core.AirFall(Now, Id, ToFx(At), ToFx(Velocity), Named(Kind).c_str(), SpanMetres, DeckZ / UnitsPerMetre, Look, bBombs);
	});
}

void FBattleEffects::AirFallMove(double Now, int32 Id, const FVector& At, const FVector& Velocity)
{
	Do([=, this]()
	{
		Core.AirFallMove(Now, Id, ToFx(At), ToFx(Velocity));
	});
}

void FBattleEffects::AirFallStop(int32 Id)
{
	Do([=, this]()
	{
		Core.AirFallStop(Id);
	});
}

void FBattleEffects::ShipBits(const FVector& WorldAt, const FString& Kind, const FVector& Middle, const FVector& Bow, float LongMetres, float BeamMetres, const FVector& Outboard, const FVector& Goes)
{
	Do([=, this]()
	{
		TheaterFx::Battle::Hulk Ship;
		Ship.Middle = ToFx(Middle);
		Ship.Bow = ToFxWay(Bow);
		Ship.HalfLong = 0.5 * LongMetres;
		Ship.HalfBeam = 0.5 * BeamMetres;
		Ship.SeaZ = Ship.Middle.Z;
		Ship.Goes = ToFx(Goes);
		Core.ShipBits(Time(), ToFx(WorldAt), Named(Kind).c_str(), Ship, ToFxWay(Outboard));
	});
}

void FBattleEffects::Magazine(const FVector& WorldAt, const FVector& Middle, const FVector& Bow, float LongMetres, float BeamMetres, const FVector& Goes, float Share)
{
	Do([=, this]()
	{
		TheaterFx::Battle::Hulk Ship;
		Ship.Middle = ToFx(Middle);
		Ship.Bow = ToFxWay(Bow);
		Ship.HalfLong = 0.5 * LongMetres;
		Ship.HalfBeam = 0.5 * BeamMetres;
		Ship.SeaZ = Ship.Middle.Z;
		Ship.Goes = ToFx(Goes);
		Core.Magazine(Time(), ToFx(WorldAt), Ship, Share);
	});
}

void FBattleEffects::Wound(int32 Id, const FVector& WorldAt, const FString& Size)
{
	Do([=, this]()
	{
		Core.Wound(Time(), Id, ToFx(WorldAt), Named(Size).c_str());
	});
}

void FBattleEffects::WoundMove(int32 Id, const FVector& WorldAt, const FVector& Goes)
{
	Do([=, this]()
	{
		Core.WoundMove(Time(), Id, ToFx(WorldAt), ToFx(Goes));
	});
}

void FBattleEffects::WoundOut(int32 Id)
{
	Do([=, this]()
	{
		Core.WoundOut(Id);
	});
}

double FBattleEffects::WoundFor(const FString& Size) const
{
	return Core.WoundFor(Named(Size).c_str());
}

void FBattleEffects::HullSmoke(int32 Id, const FHullMouth& Mouth)
{
	Do([=, this]()
	{
		TheaterFx::Battle::HullMouth Is;
		Is.At = ToFx(Mouth.At);
		Is.Way = ToFxWay(Mouth.Way);
		Is.Wide = Mouth.Wide;
		Is.High = Mouth.High;
		Is.Share = Mouth.Share;
		Is.After = Mouth.After;
		Is.Seconds = Mouth.Seconds;
		Is.Over = Mouth.Over;
		Is.Out = Mouth.Out;
		Is.Climbs = Mouth.Climbs;
		Is.bFire = Mouth.bFire;
		Core.HullSmoke(Time(), Id, Is);
	});
}

void FBattleEffects::HullSmokeMove(int32 Id, const FVector& WorldAt, const FVector& Way, const FVector& Goes)
{
	Do([=, this]()
	{
		Core.HullSmokeMove(Time(), Id, ToFx(WorldAt), ToFxWay(Way), ToFx(Goes));
	});
}

void FBattleEffects::HullSmokeOut(int32 Id)
{
	Do([=, this]()
	{
		Core.HullSmokeOut(Id);
	});
}

void FBattleEffects::ShipFireShut(int32 Id)
{
	Do([=, this]()
	{
		Core.ShipFireShut(Id);
	});
}

void FBattleEffects::AirFlak(double Now, const FVector& At, const FString& Kind)
{
	Do([=, this]()
	{
		Core.AirFlak(Now, ToFx(At), Named(Kind).c_str());
	});
}

void FBattleEffects::BombStick(double Now, int32 Id, const FVector& First, const FVector& Last, int32 Count, const FString& Size, const FString& Ground, float OverSeconds)
{
	Do([=, this]()
	{
		Core.BombStick(Now, Id, ToFx(First), ToFx(Last), Count, Named(Size).c_str(), Named(Ground).c_str(), OverSeconds);
	});
}

void FBattleEffects::Burn(const FVector& WorldAt, float AcrossMetres, float Seconds, int32 Id, bool bOnShip)
{
	Do([=, this]()
	{
		Core.Burn(Time(), ToFx(WorldAt), AcrossMetres, Seconds, Id, bOnShip);
	});
}

void FBattleEffects::Vent(const FVector& WorldAt, float AcrossMetres, float Seconds, int32 Id)
{
	Do([=, this]()
	{
		Core.Vent(Time(), ToFx(WorldAt), AcrossMetres, Seconds, Id);
	});
}

void FBattleEffects::FuelBall(const FVector& WorldAt, float AcrossMetres, const FVector& Velocity, const FVector& Goes)
{
	Do([=, this]()
	{
		Core.FuelBall(Time(), ToFx(WorldAt), AcrossMetres, ToFx(Velocity), ToFx(Goes));
	});
}

void FBattleEffects::AirCrash(int32 Id, const FVector& WorldAt, float SpanMetres, const FVector& Velocity, const FString& Ground, const FString& Kind, double UntilSeconds)
{
	Do([=, this]()
	{
		Core.AirCrash(Time(), Id, ToFx(WorldAt), SpanMetres, ToFx(Velocity), Named(Ground).c_str(), Named(Kind).c_str(), UntilSeconds);
	});
}

bool FBattleEffects::HasAirCrash(const FString& Kind) const
{
	return Core.HasAirCrash(Named(Kind).c_str());
}

void FBattleEffects::BurnOut(int32 Id, float OverSeconds, const FString& How)
{
	Do([=, this]()
	{
		Core.BurnOut(Time(), Id, OverSeconds, Named(How).c_str());
	});
}

void FBattleEffects::BurnMove(int32 Id, const FVector& WorldAt, const FVector& Velocity)
{
	Do([=, this]()
	{
		Core.BurnMove(Time(), Id, ToFx(WorldAt), ToFx(Velocity));
	});
}

void FBattleEffects::Steam(int32 Id, const FVector& WorldAt, const FVector& Way, float AcrossMetres, float Seconds, const FString& Kind)
{
	Do([=, this]()
	{
		Core.Steam(Time(), Id, ToFx(WorldAt), ToFxWay(Way), AcrossMetres, Seconds, Named(Kind).c_str());
	});
}

void FBattleEffects::SteamStop(int32 Id)
{
	Do([=, this]()
	{
		Core.SteamStop(Time(), Id);
	});
}

void FBattleEffects::SteamMove(int32 Id, const FVector& WorldAt, const FVector& Way, const FVector& Velocity)
{
	Do([=, this]()
	{
		Core.SteamMove(Time(), Id, ToFx(WorldAt), ToFxWay(Way), ToFx(Velocity));
	});
}

void FBattleEffects::PlumePast(double Now, int32 Id, const FVector& At, const FVector& Velocity, float Power, const FVector& Eye, bool bAtOnce, const TArray<FBeen>& Way)
{
	std::vector<TheaterFx::Battle::Been> Told;
	Told.reserve(static_cast<size_t>(Way.Num()));
	for (const FBeen& Each : Way)
	{
		Told.push_back({ Each.T, ToFx(Each.At), Each.Power });
	}
	Do([=, this]()
	{
		Core.PlumePast(Now, Id, ToFx(At), ToFx(Velocity), Power, ToFx(Eye), bAtOnce, Told);
	});
}

void FBattleEffects::PlumeGone(double Now, int32 Id, bool bAtOnce)
{
	Do([=, this]()
	{
		Core.PlumeGone(Now, Id, bAtOnce);
	});
}

void FBattleEffects::CookOff(const FVector& WorldAt, const FVector& Up, float AcrossMetres, int32 Pops, float OverSeconds, float JetSeconds, float JetFromSeconds, int32 Id)
{
	Do([=, this]()
	{
		Core.CookOff(Time(), ToFx(WorldAt), ToFxWay(Up), AcrossMetres, Pops, OverSeconds, JetSeconds, JetFromSeconds, Id);
	});
}

void FBattleEffects::CookOffMove(int32 Id, const FVector& WorldAt, const FVector& Up, const FVector& Velocity)
{
	Do([=, this]()
	{
		Core.CookOffMove(Time(), Id, ToFx(WorldAt), ToFxWay(Up), ToFx(Velocity));
	});
}

void FBattleEffects::Glance(const FVector& WorldAt, const FVector& Incoming, const FVector& Normal, float CalibreMm, const FString& Ground)
{
	Do([=, this]()
	{
		Core.Glance(Time(), ToFx(WorldAt), ToFxWay(Incoming), ToFxWay(Normal), CalibreMm, Named(Ground).c_str());
	});
}

void FBattleEffects::OilFire(int32 Id, const FVector& WorldAt, float ReachMetres, const FString& Kind, double UntilSeconds, float SinceSeconds)
{
	Do([=, this]()
	{
		Core.OilFire(Time(), Id, ToFx(WorldAt), ReachMetres, Named(Kind).c_str(), UntilSeconds, SinceSeconds);
	});
}

void FBattleEffects::ShipFire(int32 Id, const FVector& WorldAt, float ReachMetres, const FString& Kind, const FVector& Lies, float HalfBeamMetres, double UntilSeconds, float SinceSeconds, float From)
{
	Do([=, this]()
	{
		Core.ShipFire(Time(), Id, ToFx(WorldAt), ReachMetres, Named(Kind).c_str(), ToFxWay(Lies), HalfBeamMetres, UntilSeconds, SinceSeconds, From);
	});
}

void FBattleEffects::ShipFireMove(int32 Id, const FVector& WorldAt, const FVector& Lies, const FVector& Velocity)
{
	Do([=, this]()
	{
		Core.ShipFireMove(Time(), Id, ToFx(WorldAt), ToFxWay(Lies), ToFx(Velocity));
	});
}

void FBattleEffects::BlockFire(int32 Id, const FVector& WorldAt, float ReachMetres, const FString& Kind, const TArray<FBurningHouse>& Houses, double UntilSeconds, float SinceSeconds)
{
	Do([=, this]()
	{
		std::vector<TheaterFx::Battle::FireSeat> Seats;
		Seats.reserve(static_cast<size_t>(Houses.Num()));
		for (const FBurningHouse& House : Houses)
		{
			TheaterFx::Battle::FireSeat Seat;
			Seat.At = ToFx(House.At);
			Seat.Size = House.Size;
			Seat.After = House.AfterSeconds;
			Seats.push_back(Seat);
		}
		Core.BlockFire(Time(), Id, ToFx(WorldAt), ReachMetres, Named(Kind).c_str(), Seats, UntilSeconds, SinceSeconds);
	});
}

void FBattleEffects::OilStop(int32 Id)
{
	Do([=, this]()
	{
		Core.OilStop(Time(), Id);
	});
}

bool FBattleEffects::OilSlick(int32 Id, FVector2D& Long, FVector2D& Wide) const
{
	TheaterFx::Vec A, B;
	if (!IsReady() || bDrawing || !Core.OilSlick(Id, A, B))
	{
		return false;
	}
	Long = FVector2D(A.X, A.Y);
	Wide = FVector2D(B.X, B.Y);
	return true;
}

void FBattleEffects::SetSeaTakesFoam(bool bOn)
{
	Do([=, this]()
	{
		Core.SetSeaTakesFoam(bOn);
	});
}

bool FBattleEffects::TakeSeaFoam(TArray<FFoamLeft>& Into)
{
	Into.Reset();
	if (!IsReady() || bDrawing)
	{
		return false;
	}
	std::vector<TheaterFx::Battle::SeaFoamLeft> Left;
	Core.TakeSeaFoam(Left);
	for (const TheaterFx::Battle::SeaFoamLeft& Is : Left)
	{
		Into.Add(FFoamLeft{ FVector(Is.At.X, Is.At.Y, Is.At.Z) * UnitsPerMetre, Is.Born, Is.Reach, Is.Down, Is.Lasts, Is.bBoil });
	}
	return Into.Num() > 0;
}

void FBattleEffects::SmokeScreen(const FVector& WorldAt, float AcrossMetres, float Seconds, const FString& Kind, int32 Id)
{
	Do([=, this]()
	{
		Core.Screen(Time(), ToFx(WorldAt), AcrossMetres, Seconds, Named(Kind).c_str(), Id);
	});
}

void FBattleEffects::ScreenLay(int32 Id, const FVector& WorldAt, const FVector& Velocity, bool bFunnel)
{
	Do([=, this]()
	{
		Core.ScreenLay(Time(), Id, ToFx(WorldAt), ToFx(Velocity), bFunnel);
	});
}

void FBattleEffects::ScreenLayStop(int32 Id)
{
	Do([=, this]()
	{
		Core.ScreenLayStop(Time(), Id);
	});
}

void FBattleEffects::SeaSplash(const FVector& WorldAt, float CalibreMm, const FString& Dye)
{
	Do([=, this]()
	{
		Core.SeaSplash(Time(), ToFx(WorldAt), CalibreMm, Named(Dye).c_str());
	});
}

void FBattleEffects::SetWind(const FVector& MetresPerSecond)
{
	Do([=, this]()
	{
		Core.SetWind(ToFxWay(MetresPerSecond));
	}, false);
}

void FBattleEffects::SetSky(const FLinearColor& OnScreen)
{
	Do([=, this]()
	{
		Core.SetSky(255.0 * OnScreen.R, 255.0 * OnScreen.G, 255.0 * OnScreen.B);
	}, false);
}

void FBattleEffects::UseAirDistance()
{
	Do([=, this]()
	{
		Core.SetDrawBeyond(Core.AirBeyond());
	});
}

void FBattleEffects::UseSeaDistance()
{
	Do([=, this]()
	{
		Core.UseSea();
	});
}

void FBattleEffects::SetLensFade(float GoneMetres, float WholeMetres, float PlaneMetres)
{
	Do([=, this]()
	{
		Core.SetLensFade(GoneMetres, WholeMetres, PlaneMetres);
	});
}

void FBattleEffects::SetCraters(bool bOn)
{
	Do([=, this]()
	{
		Core.SetScars(bOn);
	});
}

void FBattleEffects::SetLandGrade(bool bOn)
{
	Do([=, this]()
	{
		Core.SetLandGrade(bOn);
	});
}

void FBattleEffects::SetFromAbove(bool bOn)
{
	Do([=, this]()
	{
		Core.SetFromAbove(bOn);
	});
}

void FBattleEffects::SetSun(const FVector& TowardSun)
{
	Sun = TowardSun.GetSafeNormal(UE_SMALL_NUMBER, FVector(-0.45, -0.35, 0.82));
}

void FBattleEffects::SetDayLight(const FLinearColor& Light, float SunLeft)
{
	Core.SetDayLight(TheaterFx::Rgb(Light.R, Light.G, Light.B), SunLeft);
}

bool FBattleEffects::SetFireSpread(FPostProcessSettings& Lens, float Spread, float Warm)
{
	// (on this thread only: the lens and the mesh's custom depth are the scene's, and the kit's worker reads neither)
	if (UMaterialInstanceDynamic* Before = SpreadInk.Get())
	{
		Lens.WeightedBlendables.Array.RemoveAll([Before](const FWeightedBlendable& Each) { return Each.Object == Before; });
	}
	SpreadInk.Reset();
	if (!Mesh.IsValid())
	{
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: the fire's spread asked before Begin; none"));
		return false;
	}
	if (!(Spread > 1.0f))
	{
		Mesh->SetRenderCustomDepth(false);
		return true;
	}
	UMaterialInterface* Spreader = bOwnPuffs ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_FireSpread.M_FireSpread"), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	if (!Spreader)
	{
		Mesh->SetRenderCustomDepth(false);
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: %s is missing, so fire takes the scene's grade as it is (run Tools/build_content.sh with TC_REBUILD=M_BattlePuffs,M_FireSpread)"),
			bOwnPuffs ? TEXT("M_FireSpread") : TEXT("M_BattlePuffs"));
		return false;
	}
	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Spreader, Mesh.Get());
	Instance->SetScalarParameterValue(TEXT("Spread"), Spread);
	Instance->SetScalarParameterValue(TEXT("Warm"), FMath::Max(Warm, 0.0f));
	Lens.WeightedBlendables.Array.Add(FWeightedBlendable(1.0f, Instance));
	SpreadInk = Instance;
	Mesh->SetRenderCustomDepth(true);
	UE_LOG(LogTheater, Log, TEXT("Battle effects: the fire's spread after the grade, %.2f, green %.2f"), Spread, Warm);
	return true;
}

bool FBattleEffects::SetSoftContact(float Metres)
{
	// (on this thread only: the mesh's materials are the scene's, and the kit's worker lays only places and colours)
	if (!Mesh.IsValid() || !Ink.IsValid())
	{
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: soft contact asked before Begin; none"));
		return false;
	}
	if (bFilmFires || bFilmBursts || bFilmShots)
	{
		bFilmFires = bFilmBursts = bFilmShots = false; // (its material goes with the change; the next Tick hangs the pictures' again)
		HangInk(PlainInk());
	}
	const bool bWanted = Metres > 0.0f && Metres < 100.0f;
	UMaterialInterface* Soft = bWanted && bOwnPuffs ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_BattlePuffsSoft.M_BattlePuffsSoft"), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	if (bWanted && !Soft)
	{
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: %s is missing, so the kit's pieces meet the ground and hulls as before (run Tools/build_content.sh with TC_REBUILD=M_BattlePuffsSoft)"),
			bOwnPuffs ? TEXT("M_BattlePuffsSoft") : TEXT("M_BattlePuffs"));
	}
	const bool bSoft = Soft != nullptr;
	if (bSoft != bSoftInk)
	{
		// (a new instance of the other material, as bright as Begin made the first, on every section the mesh has)
		UMaterialInterface* Base = bSoft ? Soft : LoadObject<UMaterialInterface>(nullptr, bOwnPuffs ? TEXT("/Game/Campaign/Materials/M_BattlePuffs.M_BattlePuffs") : TEXT("/Game/Campaign/Materials/M_Highlight.M_Highlight"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Base)
		{
			return false; // (the plain material gone since Begin: Ink stays as it is)
		}
		UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Base, Mesh.Get());
		Instance->SetScalarParameterValue(TEXT("Brightness"), InkBrightness);
		for (int32 Section = 0; Section < FMath::Max(Sections, 1); ++Section)
		{
			Mesh->SetMaterial(Section, Instance);
		}
		Ink = Instance;
		bSoftInk = bSoft;
	}
	SoftMetres = bSoft ? Metres : 0.0f;
	if (bSoft)
	{
		Ink->SetScalarParameterValue(TEXT("FadeCm"), static_cast<float>(Metres * UnitsPerMetre)); // (the material's depths are in world units)
	}
	const double Lying = bSoft ? static_cast<double>(Metres) : 0.0;
	Do([=, this]()
	{
		Core.SetSoftContact(Lying);
	});
	if (bSoft)
	{
		UE_LOG(LogTheater, Log, TEXT("Battle effects: soft contact, %.2f m"), Metres);
	}
	return bSoft || !bWanted;
}

void FBattleEffects::SetSeaUp(TFunction<double(const FVector& World)> MetresUp)
{
	TickEnd(); // (a frame half laid is ended first: the kit asks the sea inside it)
	if (!MetresUp)
	{
		Core.SetSeaUp({});
		return;
	}
	Core.SetSeaUp([Up = MoveTemp(MetresUp), Units = UnitsPerMetre](double X, double Y) { return Up(FVector(X * Units, Y * Units, 0.0)); });
}

void FBattleEffects::SetTracersOver(bool bOn)
{
	Do([=, this]()
	{
		Core.SetTracersOver(bOn);
	});
}

bool FBattleEffects::SetFilm(bool bOn, bool bWater)
{
	// (on this thread only, as SetSoftContact)
	if (!Mesh.IsValid() || !Ink.IsValid())
	{
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: filmed fires asked before Begin; none"));
		return false;
	}
	// (the picture's four corners fall on points of a puff's rings only when these divide by four; and the mesh, made at the
	// first frame drawn, must be made with room for the pictures' places)
	const bool bFits = Core.Ring() % 4 == 0 && Sections == 0 && !bSoftInk;
	const bool bMay = bOn && bOwnPuffs && bFits;
	const bool bDebris = Core.HasWreckRows();
	UMaterialInterface* Film = bMay && (bWater || bDebris) ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_SeaFilm.M_SeaFilm"), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	const bool bColumns = Film != nullptr && bWater;
	if (bMay && (bWater || bDebris) && !Film)
	{
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: M_SeaFilm is missing, so columns of water and what is torn off a ship are drawn as before (run Tools/build_content.sh with TC_REBUILD=M_SeaFilm)"));
	}
	if (bMay && !Film)
	{
		Film = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_SeaFire.M_SeaFire"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (bOn && !Film)
	{
		if (bFits)
		{
			UE_LOG(LogTheater, Warning, TEXT("Battle effects: %s is missing, so fires burn as before (run Tools/build_content.sh with TC_REBUILD=M_SeaFire)"), bOwnPuffs ? TEXT("M_SeaFire") : TEXT("M_BattlePuffs"));
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("Battle effects: filmed fires asked with %d points a ring, %d sections made and soft contact %s, so fires burn as before"), Core.Ring(), Sections, bSoftInk ? TEXT("on") : TEXT("off"));
		}
		return false;
	}
	if (!bOn)
	{
		return !bFilmInk; // (never taken off again in a scene's life: it is asked for once, as the scene opens)
	}
	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Film, Mesh.Get());
	Instance->SetScalarParameterValue(TEXT("Brightness"), InkBrightness);
	float Gain = 0.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterFilmGain="), Gain) && Gain > 0.0f && Gain < 20.0f)
	{
		Instance->SetScalarParameterValue(TEXT("FlameGain"), Gain);
	}
	// (an M_SeaFilm made before 25 December 2026 has no sheet of debris: the pieces would show whatever lies there)
	const bool bWreck = bDebris && Instance->K2_GetTextureParameterValue(TEXT("Wreck")) != nullptr;
	if (bDebris && !bWreck)
	{
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: no sheet of a ship's debris in this material, so it is flat pieces as before (run Tools/build_content.sh with TC_REBUILD=M_SeaFilm)"));
	}
	// (what a hit in the sea flings out on every side, the row seafling: the sea battle's and the air battle's columns alike)
	FString Flings;
	const bool bFlingAsked = bColumns && FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaFling="), Flings, false) && Flings == TEXT("1");
	const bool bFling = bFlingAsked && Instance->K2_GetTextureParameterValue(TEXT("Fling")) != nullptr;
	if (bFlingAsked && !bFling)
	{
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: no sheet of flung water in this material, so columns stand as before (run Tools/build_content.sh with TC_REBUILD=M_SeaFilm)"));
	}
	Mesh->SetMaterial(0, Instance);
	Ink = Instance;
	bFilmInk = true;
	bFilmedWater = bColumns;
	bFilmedFling = bFling;
	Do([=, this]()
	{
		Core.SetFilm(true, true);
		Core.SetFilmWater(bColumns);
		Core.SetFilmFling(bFling);
		Core.SetFilmWreck(bWreck);
	});
	UE_LOG(LogTheater, Log, TEXT("Battle effects: fires and their smoke from the filmed sheet (%s%s%s%s)"), *Film->GetName(),
		bColumns ? TEXT(", and the columns of water from theirs") : TEXT(""), bFling ? TEXT(", with water flung out on every side") : TEXT(""), bWreck ? TEXT(", and a ship's debris from its own") : TEXT(""));
	return true;
}

void FBattleEffects::SetFilmFunnels(bool bOn)
{
	Do([=, this]()
	{
		Core.SetFilmFunnels(bOn);
	});
}

UMaterialInterface* FBattleEffects::PlainInk() const
{
	return LoadObject<UMaterialInterface>(nullptr, bSoftInk ? TEXT("/Game/Campaign/Materials/M_BattlePuffsSoft.M_BattlePuffsSoft")
		: bOwnPuffs ? TEXT("/Game/Campaign/Materials/M_BattlePuffs.M_BattlePuffs") : TEXT("/Game/Campaign/Materials/M_Highlight.M_Highlight"), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

bool FBattleEffects::HangInk(UMaterialInterface* Base)
{
	if (!Base || !Mesh.IsValid())
	{
		return false;
	}
	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Base, Mesh.Get());
	Instance->SetScalarParameterValue(TEXT("Brightness"), InkBrightness);
	Instance->SetScalarParameterValue(TEXT("FadeCm"), FMath::Max(0.01f, static_cast<float>(SoftMetres * UnitsPerMetre))); // (soft contact off: a fade too thin to see. A material without the number passes it by)
	float Gain = 0.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterFilmGain="), Gain) && Gain > 0.0f && Gain < 20.0f)
	{
		Instance->SetScalarParameterValue(TEXT("FlameGain"), Gain);
	}
	for (int32 Section = 0; Section < FMath::Max(Sections, 1); ++Section)
	{
		Mesh->SetMaterial(Section, Instance);
	}
	Ink = Instance;
	bCloseInk = false; // (the material's own; ReadFilmFires asks again)
	return true;
}

void FBattleEffects::OfferFilmFires(EFilmFires Which)
{
	// (on this thread only, as SetSoftContact; and the mesh, made at the first frame drawn, must be made with the places the
	// pictures lie at, whose corners fall on points of a puff's rings only when these divide by four)
	const bool bFits = Mesh.IsValid() && Ink.IsValid() && bOwnPuffs && !bFilmInk && Sections == 0 && Core.Ring() % 4 == 0;
	if (Which != EFilmFires::None && !bFits)
	{
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: filmed fires asked with %d points a ring and %d sections made, M_BattlePuffs %s and the sea's film %s, so fires burn as before"),
			Core.Ring(), Sections, bOwnPuffs ? TEXT("there") : TEXT("missing"), bFilmInk ? TEXT("on") : TEXT("off"));
		return;
	}
	FilmFires = Which;
}

void FBattleEffects::ReadFilmFires()
{
	// (on this thread, the kit not drawing)
	if (FilmFires == EFilmFires::None)
	{
		return;
	}
	const bool bLand = FilmFires == EFilmFires::Land;
	const bool bClose = bLand && CloseSmokeSwitch.GetValueOnGameThread() != 0;
	if (bClose != bCloseInk && Ink.IsValid())
	{
		bCloseInk = bClose;
		Ink->SetScalarParameterValue(TEXT("CloseBy"), bClose ? 1.0f : 0.0f); // (a material without the number passes it by)
	}
	const bool bFires = !bNoFilmFires && (bLand ? LandFireSwitch : AirFireSwitch).GetValueOnGameThread() != 0;
	const bool bBursts = bLand && !bNoFilmBursts && ShellFilmSwitch.GetValueOnGameThread() != 0;
	const bool bShots = bLand && !bNoFilmShots && bGunFilm;
	if (bFires == bFilmFires && bBursts == bFilmBursts && bShots == bFilmShots)
	{
		return;
	}
	// (M_LandFilm draws all that M_LandFire does, and the bursts and the guns' smoke besides. A material that is missing is told
	// of once, and the next Tick asks again for what is left)
	const bool bFilm = bBursts || bShots;
	const TCHAR* Name = bFilm ? TEXT("M_LandFilm") : bLand ? TEXT("M_LandFire") : TEXT("M_AirFire");
	UMaterialInterface* Base = bFires || bFilm ? LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Materials/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet) : PlainInk();
	if (UTexture* ItsShot = nullptr; bShots && Base && !Base->GetTextureParameterValue(FMaterialParameterInfo(TEXT("Shot")), ItsShot))
	{
		// (one built before the guns' sheet was in it: it still has the bursts)
		bNoFilmShots = true;
		UE_LOG(LogTheater, Warning, TEXT("Battle effects: %s has no Shot sheet, so guns fire as before (run Tools/build_content.sh with TC_REBUILD=%s)"), Name, Name);
		return;
	}
	if (!HangInk(Base))
	{
		if (bFilm)
		{
			bNoFilmBursts = bNoFilmShots = true;
			UE_LOG(LogTheater, Warning, TEXT("Battle effects: %s is missing, so shells burst and guns fire as before (run Tools/build_content.sh with TC_REBUILD=%s)"), Name, Name);
		}
		else if (bFires)
		{
			bNoFilmFires = true;
			UE_LOG(LogTheater, Warning, TEXT("Battle effects: %s is missing, so fires burn as before (run Tools/build_content.sh with TC_REBUILD=%s)"), Name, Name);
		}
		return;
	}
	bFilmFires = bFires;
	bFilmBursts = bBursts;
	bFilmShots = bShots;
	Core.SetFilmFires(bFires && bLand, bFires && !bLand);
	Core.SetFilmBursts(bBursts);
	Core.SetFilmShots(bShots);
	UE_LOG(LogTheater, Log, TEXT("Battle effects: fires %s, shell bursts %s, big guns' smoke %s"), bFires ? *FString::Printf(TEXT("from the filmed sheet (%s)"), Name) : TEXT("as drawn tongues"),
		bBursts ? TEXT("from theirs (M_LandFilm)") : TEXT("piece by piece"), bShots ? TEXT("from its own") : TEXT("puff by puff"));
}

bool FBattleEffects::FillFilm(int32 FirstPuff, int32 Puffs)
{
	const int32 PerPuff = Core.PerPuff();
	constexpr int32 Told = TheaterFx::Battle::FilmTold;
	const std::vector<float>& Films = Core.Films();
	bool bAny = false;
	for (int32 Each = 0; Each < PuffsASection; ++Each)
	{
		FVector2D Shows(0.0, 0.0), Light(0.0, 0.0), Wear(0.0, 0.0);
		const size_t At = static_cast<size_t>(FirstPuff + Each) * Told;
		if (Each < Puffs && At + Told <= Films.size() && Films[At] > 0.0f)
		{
			Shows = FVector2D(Films[At], Films[At + 1]);
			Light = FVector2D(Films[At + 2], Films[At + 3]);
			Wear = FVector2D(Films[At + 4], Films[At + 5]);
			bAny = true;
		}
		for (int32 Point = Each * PerPuff; Point < (Each + 1) * PerPuff; ++Point)
		{
			FilmShows[Point] = Shows;
			FilmLight[Point] = Light;
			FilmWear[Point] = Wear;
		}
	}
	return bAny;
}

bool FBattleEffects::FillSpots(int32 Section)
{
	const std::vector<float>& Spots = Core.Spots();
	const bool bCut = !Spots.empty();
	if (!CutSections.IsValidIndex(Section) || (!bCut && !CutSections[Section]))
	{
		return false; // (the places it was made with)
	}
	CutSections[Section] = bCut;
	CutSpots = FilmSpots;
	const size_t First = static_cast<size_t>(Section) * PuffsASection * Core.PerPuff();
	for (int32 Index = 0; bCut && Index < CutSpots.Num() && 2 * (First + Index) + 1 < Spots.size(); ++Index)
	{
		CutSpots[Index] = FVector2D(Spots[2 * (First + Index)], Spots[2 * (First + Index) + 1]);
	}
	return true;
}

void FBattleEffects::SendSection(int32 Section, bool bFilmed)
{
	if (bFilmed || (FilmedSections.IsValidIndex(Section) && FilmedSections[Section]))
	{
		// (an empty list of places leaves the section those it has)
		Mesh->UpdateMeshSection(Section, Points, TArray<FVector>(), FillSpots(Section) ? CutSpots : TArray<FVector2D>(), FilmShows, FilmLight, FilmWear, Colours, TArray<FProcMeshTangent>());
		FilmedSections[Section] = bFilmed;
		return;
	}
	Mesh->UpdateMeshSection(Section, Points, TArray<FVector>(), TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>());
}

void FBattleEffects::Clear()
{
	TickEnd(); // (the kit drawing on its worker: it ends that frame first)
	Core.Clear();
	TestShots.Reset();
	TestStart = -1.0;
	Hide();
}

void FBattleEffects::MakeSections(const FVector& Fill)
{
	// The mesh, made once (the production lead's FX1, 22 November): the kit's room in sections of PuffsASection puffs
	// (the map smoke's shape: a middle and two rings, of game.puff_sides points each, both faces of every triangle).
	// Before, one section grew and shrank with the puffs in steps of 300, and each step rebuilt the whole of it, up to
	// 75,002 points and 648k indices, 16 to 22 times a minute on the Mac. Now only points and colours ever change, and
	// only in the sections that hold puffs. The kit lays its puffs far to near and section k holds its puffs from
	// k x PuffsASection on, so the sections, drawn in their order, keep the far-to-near order the translucent puffs need.
	const int32 Ring = Core.Ring(), PerPuff = Core.PerPuff();
	TArray<int32> Triangles;
	Triangles.Reserve(PuffsASection * Ring * 18);
	for (int32 Each = 0; Each < PuffsASection; ++Each)
	{
		const int32 First = Each * PerPuff;
		for (int32 K = 0; K < Ring; ++K)
		{
			const int32 Next = (K + 1) % Ring;
			const int32 In0 = First + 1 + K, In1 = First + 1 + Next, Out0 = First + 1 + Ring + K, Out1 = First + 1 + Ring + Next;
			Triangles.Append({ First, In1, In0, First, In0, In1 }); // the heart
			Triangles.Append({ In0, In1, Out1, In0, Out1, In1 }); // and the rim round it
			Triangles.Append({ In0, Out1, Out0, In0, Out0, Out1 });
		}
	}
	Points.Init(Fill, PuffsASection * PerPuff); // (folded at the battle, not at the world's origin, so the bounds stay tight)
	Colours.Init(FColor(0, 0, 0, 0), PuffsASection * PerPuff);
	TArray<FVector> Normals;
	Normals.Init(FVector::UpVector, Points.Num());
	Sections = FMath::Max(1, FMath::DivideAndRoundUp(Core.Room(), PuffsASection));
	FilmSpots.Reset(); // (empty without SetFilm: the mesh as before)
	FilmedSections.Reset();
	CutSections.Reset();
	if (bFilmInk || FilmFires != EFilmFires::None)
	{
		FilmSpots.SetNum(Points.Num());
		for (int32 Index = 0; Index < Points.Num(); ++Index)
		{
			double U = 0.5, V = 0.5;
			Core.FilmSpot(Index % PerPuff, U, V);
			FilmSpots[Index] = FVector2D(U, V);
		}
		FilmShows.Init(FVector2D::ZeroVector, Points.Num());
		FilmLight.Init(FVector2D::ZeroVector, Points.Num());
		FilmWear.Init(FVector2D::ZeroVector, Points.Num());
		FilmedSections.Init(false, Sections);
		CutSections.Init(false, Sections);
	}
	for (int32 Section = 0; Section < Sections; ++Section)
	{
		Mesh->CreateMeshSection(Section, Points, Triangles, Normals, FilmSpots, Colours, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(Section, Ink.Get());
		Mesh->SetMeshSectionVisible(Section, false);
	}
	SectionsUsed = 0;
	FoldedAt = Fill;
}

void FBattleEffects::RoomLog(double Now, int32 Laid)
{
	// (-TheaterFxRoomLog: every 10 s of the kit's own clock, Tick's Now, the most puffs drawn in a frame in those 10 s,
	// when, and the room asked for at that frame. Over 3,000 asked: the room was short and the kit chose what to leave out)
	static const bool bRoomLog = FParse::Param(FCommandLine::Get(), TEXT("TheaterFxRoomLog"));
	if (!bRoomLog)
	{
		return;
	}
	if (LogFrom < 0.0 || Now < LogFrom)
	{
		LogFrom = Now;
		LogMost = -1;
	}
	if (Laid > LogMost)
	{
		LogMost = Laid;
		LogMostAt = Now;
		LogAsked = Core.PuffsAsked();
	}
	if (Now - LogFrom >= 10.0)
	{
		UE_LOG(LogTheater, Log, TEXT("Battle effects room, the kit's clock %.1f to %.1f s: the most drawn %d at %.1f s, asked %d then, of room %d; %d of %d sections in use now; land hits so far %d, %d with fewer pieces (burst.far), keeping %.2f of their pieces on average"), LogFrom, Now, LogMost, LogMostAt, LogAsked, Core.Room(), Mesh->IsLean() ? LeanUsed : SectionsUsed, Sections, Core.LandHitsMade(), Core.LandHitsThinned(), Core.LandKeptMean());
		LogFrom = Now;
		LogMost = -1;
	}
}

void FBattleEffects::Hide()
{
	if (bShown && Mesh.IsValid())
	{
		Mesh->SetVisibility(false);
	}
	bShown = false;
	for (int32 Index = 0; Index < LampsInUse; ++Index)
	{
		if (LampLights[Index].IsValid())
		{
			LampLights[Index]->SetVisibility(false);
		}
	}
}

FBattleJolt FBattleEffects::Tick(double Now, const FVector& Eye, const FRotator& Facing, float FieldOfViewDegrees, int32 ViewWidth, const FLinearColor& HourLight, int32 ViewHeight)
{
	// (all on this thread, as before FX2: the air and sea scenes' way)
	TickEnd();
	FBattleJolt Jolt;
	TheaterFx::Battle::View Sight;
	double Day = 1.0;
	if (Ahead(Now, Eye, Facing, FieldOfViewDegrees, ViewWidth, HourLight, ViewHeight, Jolt, Sight, Day))
	{
		const FPuffFrameRef Frame = LeanFrame();
		int32 Drawn = 0;
		{
			// (timed under a name of its own: until 26 December 2026 the speed log had no word for the kit where the game
			// thread draws it itself, so a sea battle's largest job stood in no line)
			THEATER_SPEED_SCOPE(EffectsKitHere);
			Drawn = Core.Draw(Now, Sight);
			if (Frame.IsValid())
			{
				FillFrame(*Frame, Drawn, IsPictured());
			}
		}
		THEATER_SPEED_SCOPE(EffectsSend);
		Lay(Now, Eye, Drawn, Day, Frame);
	}
	return Jolt;
}

FBattleJolt FBattleEffects::TickBegin(double Now, const FVector& Eye, const FRotator& Facing, float FieldOfViewDegrees, int32 ViewWidth, const FLinearColor& HourLight, int32 ViewHeight)
{
	TickEnd(); // (a TickBegin never ended: ended now)
	FBattleJolt Jolt;
	TheaterFx::Battle::View Sight;
	double Day = 1.0;
	if (Ahead(Now, Eye, Facing, FieldOfViewDegrees, ViewWidth, HourLight, ViewHeight, Jolt, Sight, Day))
	{
		// (the production lead's FX2: the kit's own frame, all it does in Draw (its sources run, the old pieces go, the
		// living ones laid far to near into its points and colours), on a worker while the scene draws its men and
		// tanks; TickEnd sends what it laid. Nothing else touches the kit until then: calls are held, Do)
		DrawNow = Now;
		DrawEye = Eye;
		DrawDay = Day;
		DrawFrame = LeanFrame();
		bDrawing = true;
		DrawCycles = 0;
		Drawing = UE::Tasks::Launch(TEXT("Battle effects: the kit's Draw"), [this, Now, Sight, Frame = DrawFrame, bFilm = IsPictured(), bTimed = TheaterSpeed::IsLogging()]()
		{
			const uint64 Began = bTimed ? FPlatformTime::Cycles64() : 0;
			const int32 Drawn = static_cast<int32>(Core.Draw(Now, Sight));
			if (Frame.IsValid())
			{
				FillFrame(*Frame, Drawn, bFilm);
			}
			if (bTimed)
			{
				DrawCycles = FPlatformTime::Cycles64() - Began; // (read at TickEnd, after this task has ended)
			}
			return Drawn;
		});
	}
	return Jolt;
}

void FBattleEffects::TickEnd()
{
	if (!bDrawing)
	{
		return;
	}
	// (the speed thread, 24 December 2026: this end is the game thread's largest named job in a land fight at the player's
	// own pace, 1.7 to 2.6 ms a frame and at worst 24, and the speed log could not say of what. Its three parts are
	// timed apart, and the worker's own time for the kit's Draw beside them: where the wait is most of it, the worker
	// was slow or late; where the sending is, tc.Speed.LeanPuffs is the mend. Only measured: nothing is done otherwise.)
	int32 Drawn = 0;
	{
		THEATER_SPEED_SCOPE(EffectsWait);
		Drawn = Drawing.GetResult(); // (waits for the worker, if it is still at it)
	}
	Drawing = UE::Tasks::TTask<int32>();
	bDrawing = false;
	if (DrawCycles != 0)
	{
		static const int32 KitSlot = TheaterSpeed::SlotFor(TEXT("EffectsKitOnWorker"));
		TheaterSpeed::AddTime(KitSlot, DrawCycles);
		DrawCycles = 0;
	}
	const FPuffFrameRef Frame = MoveTemp(DrawFrame);
	DrawFrame.Reset();
	{
		THEATER_SPEED_SCOPE(EffectsSend);
		Lay(DrawNow, DrawEye, Drawn, DrawDay, Frame);
	}
	// (what the scene asked of the kit while it drew, in the order asked: each stamped as it was asked, with this
	// frame's time, so it is first seen at the next frame, as a call made after a Tick is)
	TArray<TUniqueFunction<void()>> Asked = MoveTemp(Held);
	Held.Reset();
	THEATER_SPEED_SCOPE(EffectsAsked);
	for (TUniqueFunction<void()>& Work : Asked)
	{
		Work();
	}
}

bool FBattleEffects::Ahead(double Now, const FVector& Eye, const FRotator& Facing, float FieldOfViewDegrees, int32 ViewWidth, const FLinearColor& HourLight, int32 ViewHeight, FBattleJolt& Jolt, TheaterFx::Battle::View& Sight, double& Day)
{
	// (what must be done on this thread before the kit draws: the test barrage, the camera's jolt, the view)
	if (!IsReady())
	{
		return false;
	}
	ReadFilmFires();
	if (TheaterSpeed::BriskPuffs() != Core.Brisk())
	{
		// (between two Draws, on this thread: no task is running. The same picture either way)
		Core.SetBrisk(!Core.Brisk());
		UE_LOG(LogTheater, Log, TEXT("Speed: the effects' puffs are worked out %s from now on (tc.Speed.BriskPuffs)"), Core.Brisk() ? TEXT("all points at once") : TEXT("point by point"));
	}
	if ((TheaterSpeed::TightFilm() && IsPictured()) != Core.TightFilm())
	{
		// (likewise)
		Core.SetTightFilm(!Core.TightFilm());
		UE_LOG(LogTheater, Log, TEXT("Speed: the effects' filmed pieces are %s from now on (tc.Speed.TightFilm)"), Core.TightFilm() ? TEXT("cut to what their pictures show") : TEXT("whole squares"));
	}
	if (const bool bCores = bGroundShared && TheaterSpeed::PuffsCores(); bCores != Core.HasRun())
	{
		// (between two Draws, as above. The same picture either way)
		Core.SetRun(bCores ? TheaterFx::Battle::RunFn([](int Count, const std::function<void(int)>& Job)
		{
			ParallelFor(Count, [&Job](int32 K) { Job(K); }, EParallelForFlags::Unbalanced);
		}) : TheaterFx::Battle::RunFn());
		UE_LOG(LogTheater, Log, TEXT("Speed: the effects' puffs are laid %s from now on (tc.Speed.PuffsCores)"), bCores ? TEXT("over several cores") : TEXT("on one core"));
	}
	Clock = Now;
	PlayTest(Now);
	const TheaterFx::Vec EyeAt = ToFx(Eye);
	if (bShake)
	{
		const TheaterFx::Battle::Jolt Shaken = Core.Shake(Now, EyeAt);
		Jolt.Offset = FVector(Shaken.Offset.X, Shaken.Offset.Y, Shaken.Offset.Z) * UnitsPerMetre;
		Jolt.RollDegrees = static_cast<float>(Shaken.Roll);
	}
	if (!Core.Busy(Now))
	{
		Hide();
		LastDrawn = 0;
		LastAsked = Core.PuffsAsked();
		return false;
	}

	const FRotationMatrix Looking(Facing);
	Sight = TheaterFx::Battle::View();
	Sight.Eye = EyeAt;
	Sight.Forward = ToFxWay(Looking.GetUnitAxis(EAxis::X));
	Sight.Right = ToFxWay(Looking.GetUnitAxis(EAxis::Y));
	Sight.Up = ToFxWay(Looking.GetUnitAxis(EAxis::Z));
	const double HalfView = FMath::DegreesToRadians(FMath::Clamp(static_cast<double>(FieldOfViewDegrees), 5.0, 170.0) * 0.5);
	Sight.PixelsPerRadian = FMath::Max(1, ViewWidth) / (2.0 * FMath::Tan(HalfView));
	Sight.HalfAcross = FMath::Tan(HalfView); // (what is wholly off the screen takes no place; up and down a quarter more, when the height is not given)
	if (ViewHeight > 0 && ViewWidth > 0)
	{
		Sight.HalfUp = Sight.HalfAcross * static_cast<double>(ViewHeight) / static_cast<double>(ViewWidth); // (a window taller than wide lost pieces at its top and bottom. The pre-check, 15:02Z)
	}
	const TheaterFx::Rgb& Day_ = Core.DayLight(); // (SetDayLight: white unless a scene asked)
	Sight.SmokeLight = TheaterFx::Rgb(HourLight.R * Day_.R, HourLight.G * Day_.G, HourLight.B * Day_.B);
	Sight.Sun = ToFxWay(Sun);
	const float SunUp = static_cast<float>(Core.DayOf(Sight.SmokeLight) * Core.DaySun()); // (the sun's own light: full by day, none at night, little of it under a closed sky)
	Sight.SunLight = TheaterFx::Rgb(SunUp, SunUp, SunUp);
	Day = Core.DayOf(Sight.SmokeLight);
	return true;
}

FBattleEffects::FPuffFrameRef FBattleEffects::LeanFrame() const
{
	return TheaterSpeed::LeanPuffs() && Mesh.IsValid() ? Mesh->Spare() : FPuffFrameRef();
}

void FBattleEffects::FillFrame(FTheaterPuffFrame& Frame, int32 Drawn, bool bFilm) const
{
	// (on the thread that drew the kit's frame, before anyone else may touch the kit: the same points and colours the
	// sections are sent, and the same pictures, but at once in the form the graphics chip holds them)
	const int32 PerPuff = Core.PerPuff();
	const int32 Puffs = FMath::Clamp(Drawn, 0, FMath::Max(1, FMath::DivideAndRoundUp(Core.Room(), PuffsASection)) * PuffsASection);
	constexpr int32 Told = TheaterFx::Battle::FilmTold;
	const std::vector<float>& Shown = Core.Films();
	const int32 Filmed = bFilm ? FMath::Min(Puffs, static_cast<int32>(Shown.size() / Told)) : 0; // (none past them shows a picture)
	bool bAny = false;
	for (int32 Each = 0; Each < Filmed && !bAny; ++Each)
	{
		bAny = Shown[static_cast<size_t>(Each) * Told] > 0.0f;
	}
	Frame.Open(Puffs, PerPuff, bAny);
	const TheaterFx::Vec* From = Core.Points().data();
	const uint8_t* Rgba = Core.Colours().data();
	FVector3f* Places = Frame.Places.GetData();
	FColor* Colours_ = Frame.Colours.GetData();
	// (tc.Speed.PuffsCores: a stretch of the puffs to each core. Off, one stretch: all of them, here)
	const int32 Hands = Core.HasRun() ? FMath::Clamp(Puffs / 256, 1, 12) : 1;
	const auto Shared = [Hands](TFunctionRef<void(int32)> Stretch)
	{
		if (Hands > 1)
		{
			ParallelFor(Hands, Stretch, EParallelForFlags::Unbalanced);
		}
		else
		{
			Stretch(0);
		}
	};
	TArray<FBox, TInlineAllocator<12>> Rounds;
	Rounds.Init(FBox(ForceInit), Hands);
	Shared([&](int32 Hand)
	{
		const int32 First = Puffs * Hand / Hands * PerPuff, Last = Puffs * (Hand + 1) / Hands * PerPuff;
		FVector Low(0.0), High(0.0);
		for (int32 Index = First; Index < Last; ++Index)
		{
			const FVector At = FVector(From[Index].X, From[Index].Y, From[Index].Z) * UnitsPerMetre;
			Places[Index] = FVector3f(At);
			Low = Index == First ? At : FVector::Min(Low, At);
			High = Index == First ? At : FVector::Max(High, At);
			const uint8_t* Byte = Rgba + static_cast<size_t>(Index) * 4;
			Colours_[Index] = FColor(Byte[0], Byte[1], Byte[2], Byte[3]); // (linear already, as the sections')
		}
		if (Last > First)
		{
			Rounds[Hand] = FBox(Low, High);
		}
	});
	Frame.Round = FBox(ForceInit);
	for (const FBox& Each : Rounds)
	{
		Frame.Round += Each;
	}
	if (!bAny)
	{
		return;
	}
	TArray<FVector2DHalf, TInlineAllocator<32>> Spots; // (where the picture lies on every puff's points)
	for (int32 Point = 0; Point < PerPuff; ++Point)
	{
		double U = 0.5, V = 0.5;
		Core.FilmSpot(Point, U, V);
		Spots.Add(FVector2DHalf(FVector2f(static_cast<float>(U), static_cast<float>(V))));
	}
	const std::vector<float>& Cut = Core.Spots(); // (tc.Speed.TightFilm: each point's own place in place of those. Else none)
	const bool bCut = Cut.size() >= 2 * static_cast<size_t>(Puffs) * PerPuff && !Cut.empty();
	Shared([&](int32 Hand)
	{
		const int32 First = Puffs * Hand / Hands, Last = Puffs * (Hand + 1) / Hands;
		FVector2DHalf* Film = Frame.Films.GetData() + static_cast<int64>(First) * PerPuff * 4;
		for (int32 Each = First; Each < Last; ++Each)
		{
			const float* CutAt = bCut ? Cut.data() + 2 * static_cast<size_t>(Each) * PerPuff : nullptr;
			FVector2DHalf Shows[3] = { FVector2DHalf(FVector2f::ZeroVector), FVector2DHalf(FVector2f::ZeroVector), FVector2DHalf(FVector2f::ZeroVector) };
			const float* Tells = Each < Filmed ? Shown.data() + static_cast<size_t>(Each) * Told : nullptr;
			if (Tells && Tells[0] > 0.0f)
			{
				for (int32 Pair = 0; Pair < 3; ++Pair)
				{
					Shows[Pair] = FVector2DHalf(FVector2f(Tells[2 * Pair], Tells[2 * Pair + 1]));
				}
			}
			for (int32 Point = 0; Point < PerPuff; ++Point, Film += 4)
			{
				Film[0] = CutAt ? FVector2DHalf(FVector2f(CutAt[2 * Point], CutAt[2 * Point + 1])) : Spots[Point];
				Film[1] = Shows[0];
				Film[2] = Shows[1];
				Film[3] = Shows[2];
			}
		}
	});
}

void FBattleEffects::LayLean(const FVector& FirstAt, int32 Drawn, const FPuffFrameRef& Frame)
{
	const int32 Used = FMath::Min(Sections, FMath::DivideAndRoundUp(FMath::Max(Drawn, 0), PuffsASection));
	if (!Mesh->IsLean())
	{
		UE_LOG(LogTheater, Log, TEXT("Speed: the effects' points go straight to the graphics chip's buffers from now on (tc.Speed.LeanPuffs)"));
		LeanFolds.Init(FirstAt, Sections);
		LeanFoldedAt = FirstAt;
		LeanUsed = 0;
	}
	// (the mesh's bounds, which the engine sorts see-through things by, are to be what the sections would have made them.
	// So the places where Lay folds the ones without puffs are kept here by its two rules: one emptied since the last
	// frame lies at the first puff now, and all that lie idle follow once the battle is 500 m from where they lie)
	for (int32 Section = Used; Section < LeanUsed; ++Section)
	{
		LeanFolds[Section] = FirstAt;
	}
	const int32 Sent = FMath::Max(Used, LeanUsed);
	if (Sent >= Sections)
	{
		LeanFoldedAt = FirstAt;
	}
	else if (FVector::DistSquared(FirstAt, LeanFoldedAt) > FMath::Square(500.0 * UnitsPerMetre))
	{
		for (int32 Section = Sent; Section < Sections; ++Section)
		{
			LeanFolds[Section] = FirstAt;
		}
		LeanFoldedAt = FirstAt;
	}
	FBox Round = Frame->Round;
	for (int32 Section = Used; Section < Sections; ++Section)
	{
		Round += LeanFolds[Section];
	}
	LeanUsed = Used;
	Mesh->Send(Frame, Round, PuffsASection);
}

void FBattleEffects::Lay(double Now, const FVector& Eye, int32 Drawn, double Day, const FPuffFrameRef& Frame)
{
	// (after the kit's Draw, on this thread: its puffs into the mesh, and the lamps)
	if (!IsReady())
	{
		return;
	}
	const int32 PerPuff = Core.PerPuff();
	const std::vector<TheaterFx::Vec>& From = Core.Points();
	const std::vector<uint8_t>& Rgba = Core.Colours();
	const FVector FirstAt = Drawn > 0 ? FVector(From[0].X, From[0].Y, From[0].Z) * UnitsPerMetre : Eye;
	if (Sections == 0)
	{
		MakeSections(FirstAt);
	}
	if (Frame.IsValid())
	{
		LayLean(FirstAt, Drawn, Frame);
		LayRest(Now, Drawn, Day);
		return;
	}
	Mesh->Plain(); // (from its sections, if the switch has just been turned off: they take up where they were left)
	// (the sections that hold puffs now are sent, their slots past the last puff folded flat onto their first point; a
	// section that held puffs at the last Tick and holds none now is sent once more, all of it folded onto the first
	// puff's first point (so the mesh's bounds stay round the battle), and hidden; the rest are not touched)
	const int32 Used = FMath::Min(Sections, FMath::DivideAndRoundUp(FMath::Max(Drawn, 0), PuffsASection));
	const int32 Slots = PuffsASection * PerPuff;
	for (int32 Section = 0; Section < FMath::Max(Used, SectionsUsed); ++Section)
	{
		const int32 FirstPuff = Section * PuffsASection;
		const int32 Real = FMath::Clamp(Drawn - FirstPuff, 0, PuffsASection) * PerPuff;
		for (int32 Index = 0; Index < Real; ++Index)
		{
			const size_t At = static_cast<size_t>(FirstPuff) * PerPuff + Index;
			const TheaterFx::Vec& P = From[At];
			Points[Index] = FVector(P.X, P.Y, P.Z) * UnitsPerMetre;
			const size_t C = At * 4;
			Colours[Index] = FColor(Rgba[C], Rgba[C + 1], Rgba[C + 2], Rgba[C + 3]); // (linear already, as ToFColor(false))
		}
		const FVector Fold = Real > 0 ? Points[0] : FirstAt;
		for (int32 Index = Real; Index < Slots; ++Index)
		{
			Points[Index] = Fold;
			Colours[Index] = FColor(0, 0, 0, 0);
		}
		// (a section that held a picture is told once more that it holds none, also when the pictures are switched off)
		const bool bTell = IsPictured() || (FilmedSections.IsValidIndex(Section) && FilmedSections[Section]);
		SendSection(Section, bTell && FillFilm(FirstPuff, Real / PerPuff));
		const bool bUse = Section < Used;
		if (bUse != (Section < SectionsUsed))
		{
			Mesh->SetMeshSectionVisible(Section, bUse);
		}
	}
	// (the pre-check on FX1: a hidden section's box still counts in the mesh's bounds, and the translucent sort goes by
	// the bounds' middle, so sections folded where the battle was stretch the box as the battle moves on, a bomber
	// stream most. When the first puff is more than 500 m from where they were folded, every section not sent above is
	// sent once more, folded onto it and still hidden: the box stays within 500 m of the puffs, at a cost of one send
	// of the idle sections each 500 m the battle moves)
	const int32 Sent = FMath::Max(Used, SectionsUsed);
	if (Sent >= Sections)
	{
		FoldedAt = FirstAt; // (every section was sent at the battle as it is now)
	}
	else if (FVector::DistSquared(FirstAt, FoldedAt) > FMath::Square(500.0 * UnitsPerMetre))
	{
		for (int32 Index = 0; Index < Slots; ++Index)
		{
			Points[Index] = FirstAt;
			Colours[Index] = FColor(0, 0, 0, 0);
		}
		for (int32 Section = Sent; Section < Sections; ++Section)
		{
			Mesh->UpdateMeshSection(Section, Points, TArray<FVector>(), TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>());
		}
		FoldedAt = FirstAt;
	}
	SectionsUsed = Used;
	LayRest(Now, Drawn, Day);
}

void FBattleEffects::LayRest(double Now, int32 Drawn, double Day)
{
	LastDrawn = Drawn;
	LastAsked = Core.PuffsAsked();
	RoomLog(Now, Drawn);
	if (!bShown)
	{
		Mesh->SetVisibility(true);
		bShown = true;
	}

	// the lamps: the strongest flashes now, out the moment they are spent
	TheaterFx::Battle::Lamp Lit[MostLamps];
	const int32 NLit = Core.Lamps(Now, Lit, LampsInUse, Day); // (after Draw: a flash's lamp goes by the frames it is drawn in)
	// (-TheaterFxLampLog: a line for each frame a lamp is lit, and one for the first frame after with none)
	static const bool bLampLog = FParse::Param(FCommandLine::Get(), TEXT("TheaterFxLampLog"));
	if (bLampLog && (NLit > 0 || LampsLitBefore > 0))
	{
		FString Line = FString::Printf(TEXT("Battle effects lamps at %.3f s: %d lit"), Now, NLit);
		for (int32 Index = 0; Index < NLit; ++Index)
		{
			const TheaterFx::Battle::Lamp& L = Lit[Index];
			Line += FString::Printf(TEXT("; #%d at (%.0f, %.0f, %.0f) %.1f cd reach %.0f colour %.2f %.2f %.2f"), Index, L.At.X * UnitsPerMetre, L.At.Y * UnitsPerMetre, L.At.Z * UnitsPerMetre, L.Strength * LampCandela, L.Radius * UnitsPerMetre, L.Col.R, L.Col.G, L.Col.B);
		}
		UE_LOG(LogTheater, Log, TEXT("%s"), *Line);
	}
	LampsLitBefore = NLit;
	for (int32 Index = 0; Index < LampsInUse; ++Index)
	{
		UPointLightComponent* Lamp = LampLights[Index].Get();
		if (!Lamp)
		{
			continue;
		}
		if (Index >= NLit)
		{
			Lamp->SetVisibility(false);
			continue;
		}
		const TheaterFx::Battle::Lamp& L = Lit[Index];
		Lamp->SetWorldLocation(FVector(L.At.X, L.At.Y, L.At.Z) * UnitsPerMetre);
		Lamp->SetLightColor(FLinearColor(L.Col.R, L.Col.G, L.Col.B));
		Lamp->SetAttenuationRadius(static_cast<float>(L.Radius * UnitsPerMetre));
		Lamp->SetIntensity(static_cast<float>(L.Strength * LampCandela * (L.bFlash ? 1.0f : FireLampShare)));
		Lamp->SetVisibility(true);
	}
}

bool FBattleEffects::WantsTest()
{
	return FParse::Param(FCommandLine::Get(), TEXT("TheaterBlastTest"));
}

void FBattleEffects::RunTest(const FVector& Centre, const FString& GroundKind)
{
	// The test barrage, laid out in metres round Centre and played again every 24 s: each calibre on earth in a row
	// across the view, then sand, snow and mud, a bomb further off, a hit on armour, a skip, guns firing tracer and a
	// wreck burning. GroundKind: the kit's ground under Centre, which the tank gun's and the machine gun's dust take
	// (art director 18:28Z: dust takes the colour of the ground it rose from); the shells keep their own grounds.
	TestCentre = Centre;
	TestGround = GroundKind.IsEmpty() ? FString(TEXT("earth")) : GroundKind;
	TestStart = Time();
	TestShots.Reset();
	auto Add = [this](double When, int32 Kind, double X, double Y, const TCHAR* Size, const TCHAR* Ground)
	{
		FTestShot Shot;
		Shot.When = When;
		Shot.Kind = Kind;
		Shot.Where = FVector(X, Y, 0.0);
		Shot.Size = Size;
		Shot.Ground = Ground;
		TestShots.Add(Shot);
	};
	Add(0.5, 0, -30.0, 0.0, TEXT("light"), TEXT("earth"));
	Add(1.5, 0, -18.0, 4.0, TEXT("mortar"), TEXT("earth"));
	Add(2.7, 0, -4.0, -2.0, TEXT("gun75"), TEXT("earth"));
	Add(4.0, 0, 12.0, 3.0, TEXT("how105"), TEXT("earth"));
	Add(5.6, 0, 32.0, 6.0, TEXT("how150"), TEXT("earth"));
	Add(7.5, 0, -20.0, 30.0, TEXT("how105"), TEXT("sand"));
	Add(8.6, 0, 0.0, 34.0, TEXT("how105"), TEXT("snow"));
	Add(9.7, 0, 20.0, 30.0, TEXT("how105"), TEXT("mud"));
	Add(11.0, 0, 40.0, 90.0, TEXT("bomb250"), TEXT("earth"));
	Add(13.5, 1, -8.0, 14.0, TEXT("gun75"), TEXT("earth")); // on armour
	Add(14.2, 2, 6.0, 12.0, TEXT(""), TEXT("earth")); // a skip
	Add(15.5, 4, -36.0, -10.0, TEXT("mg"), TEXT("")); // a machine gun's burst, tracer
	Add(16.0, 5, 24.0, 18.0, TEXT(""), TEXT("")); // a wreck burning
	Add(18.0, 4, -36.0, -10.0, TEXT("mg"), TEXT(""));
	Add(19.0, 6, 0.0, 60.0, TEXT("heavy"), TEXT("")); // a heavy flak burst hanging 60 m up over the far row
	// (the tank gun fires after the machine gun's two bursts, so those are seen clean from every side: at 15.0 s its
	// smoke lay over the gun's riflemen (build 1746). A third burst half a second after it shows the men in its dust)
	Add(20.0, 3, -40.0, -6.0, TEXT("tank_gun"), TEXT("")); // a tank gun firing toward the row
	Add(20.5, 4, -36.0, -10.0, TEXT("mg"), TEXT(""));
	// (and behind it all, for the whole test, two oil fires already burning a minute and a half: a slick's black column
	// 900 m off and a burning ship's 2.5 km off, as a sea battle's lost ships stand on its horizon)
	auto Far = [this, &Centre](double X, double Y)
	{
		const FVector Flat = Centre + FVector(X, Y, 0.0) * UnitsPerMetre;
		return GroundUnder ? GroundUnder(Flat) : Flat;
	};
	OilFire(9001, Far(-250.0, 900.0), 100.0f, TEXT("sunk"), 0.0, 90.0f);
	OilFire(9002, Far(600.0, 2500.0), 70.0f, TEXT("burning"), 0.0, 90.0f);
}

void FBattleEffects::PlayTest(double Now)
{
	if (TestStart < 0.0 || TestShots.Num() == 0)
	{
		return;
	}
	const double Cycle = 24.0;
	const double Into = Now - TestStart;
	for (FTestShot& Shot : TestShots)
	{
		if (Shot.When > Into)
		{
			continue;
		}
		Shot.When += Cycle; // (the next time round)
		const FVector Flat = TestCentre + Shot.Where * UnitsPerMetre;
		const FVector Where = GroundUnder ? GroundUnder(Flat) : Flat;
		switch (Shot.Kind)
		{
		case 0:
			ShellOfSize(Where, Shot.Size, Shot.Ground, false);
			break;
		case 1:
			ShellOfSize(Where + FVector(0.0, 0.0, 1.2 * UnitsPerMetre), Shot.Size, Shot.Ground, true);
			break;
		case 2:
			Skip(Where, FVector(1.0, 0.3, 0.0), Shot.Ground);
			break;
		case 3:
		{
			const FVector Gun = Where + FVector(0.0, 0.0, 2.0 * UnitsPerMetre);
			const FVector Target = TestCentre + FVector(12.0, 3.0, 1.0) * UnitsPerMetre;
			Muzzle(Gun, (Target - Gun).GetSafeNormal(), Shot.Size, TestGround);
			break;
		}
		case 4:
		{
			const FVector Gun = Where + FVector(0.0, 0.0, 0.6 * UnitsPerMetre);
			const FVector Target = TestCentre + FVector(20.0, 20.0, 0.5) * UnitsPerMetre;
			Shots(13, Gun, Target, Shot.Size, 25, 15.0f, TestGround); // (gun 13's belt starts on a tracer, so the first frames show one)
			break;
		}
		case 5:
			Burn(Where, 3.0f, 12.0f);
			break;
		case 6:
			AirFlak(Now, Where + FVector(0.0, 0.0, 60.0 * UnitsPerMetre), Shot.Size);
			break;
		default:
			break;
		}
	}
}
