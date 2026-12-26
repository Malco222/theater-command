#include "Battle/AirStage.h"

#include "Battle/ShipCrew.h"
#include "Battle/ShipFineMesh.h"
#include "Effects/BattleEffects.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/ActorComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

// ---------------------------------------------------------------------------------------------------------------------
// The living crews of the stage's ships (Battle/ShipCrew, Battle/DECK-CREW.md). The owner, 25 December 2026: "What about
// soldiers on deck", "Should they be jumping off if going down?" What each man does is ShipCrewCore's and which are drawn
// ShipCrewFleet's; here they are given their ships: how each lies, what strikes her, and when she is lost.
//
// Her model has her bow toward -X and her starboard toward -Y; her crew has them toward +X and +Y (metres, from amidships
// at her waterline). A list plus lowers her port side, and a Side plus names that one.

namespace AirStageCrew
{
	static ShipCrew::Place Placed(const FVector& V)
	{
		return { V.X, V.Y, V.Z };
	}

	/** How hard a strike is for the men (ShipCrew::Crew::Strike): 1 a destroyer's shell, 4 a torpedo. */
	static double HardOf(const FString& Strike)
	{
		return Strike == TEXT("torpedo") ? 4.0 : Strike == TEXT("shell_light") ? 1.0 : Strike == TEXT("shell_medium") ? 2.0 : 3.0;
	}

	/** Whether a ship that ends so is under in about a minute: her men go over where they are. */
	static bool IsQuick(const FString& How)
	{
		return How != TEXT("settle") && How != TEXT("burn");
	}
}

void AAirStage::DropCrews()
{
	Crews.Reset(); // (waits for a navy's men still being read)
	for (const TObjectPtr<UObject>& Each : CrewKept)
	{
		if (UActorComponent* Part = Cast<UActorComponent>(Each.Get()))
		{
			Part->DestroyComponent();
		}
	}
	CrewKept.Reset();
	for (TPair<int32, FShip>& Pair : Ships)
	{
		Pair.Value.bCrew = false;
	}
}

void AAirStage::SetCrews(bool bOn, bool bAir, bool bWhites, bool bAtOnce, bool bStations)
{
	DropCrews();
	bCrewsOfAir = bAir;
	bCrewStations = bOn && bStations;
	CrewsRungAt = -1.0;
	CrewsBehind = 0.0;
	CrewsReadAt = -1.0;
	CrewsFrame = 0;
	bCrewsEase = bCrewStations && !bAtOnce; // (a picture run leaps to its pictures' moments: her men with it)
	if (!bOn || !FineShips.IsValid())
	{
		return;
	}
	Crews = MakeShared<FShipCrews>(this, Root.Get(), UnitsPerMetre, bWhites, bAtOnce, bAir, CrewKept);
	if (!Crews->IsReady())
	{
		DropCrews();
		return;
	}
	Crews->Stations(bCrewStations);
}

double AAirStage::CrewClock(double Now)
{
	const double Went = CrewsReadAt < 0.0 ? 0.0 : Now - CrewsReadAt;
	CrewsReadAt = Now;
	if (bCrewsEase && Went > 0.0)
	{
		const UWorld* Here = GetWorld();
		const double Watched = Here && CrewsFrame != GFrameCounter ? Here->GetDeltaSeconds() : 0.0;
		CrewsFrame = GFrameCounter;
		CrewsBehind += FMath::Max(0.0, Went - 1.25 * Watched);
	}
	return Now - CrewsBehind;
}

void AAirStage::CrewStations(int32 Id, double Now)
{
	if (!bCrewStations || !Crews.IsValid())
	{
		return;
	}
	if (Id == INDEX_NONE && CrewsRungAt < 0.0)
	{
		CrewsRungAt = Now - CrewsBehind;
	}
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		if (!Ship.bCrew || Ship.bCrewRung || (Id != INDEX_NONE && Pair.Key != Id))
		{
			continue;
		}
		Ship.bCrewRung = true;
		ShipCrew::Happening Gong;
		Gong.What = ShipCrew::Happening::Is::Stations;
		Gong.At = Id == INDEX_NONE ? CrewsRungAt : Now - CrewsBehind;
		Crews->Men().Tell(Pair.Key, Gong);
	}
}

bool AAirStage::CrewRuns(int32 Id, std::vector<ShipCrew::Runner>& Out) const
{
	const FShip* Ship = Ships.Find(Id);
	return Ship && Ship->bCrew && Crews.IsValid() && Crews->Men().Running(Id, Out);
}

bool AAirStage::CrewDoors(int32 Id, std::vector<ShipCrew::DoorNow>& Out) const
{
	const FShip* Ship = Ships.Find(Id);
	return Ship && Ship->bCrew && Crews.IsValid() && Crews->Men().DoorsOf(Id, Out);
}

bool AAirStage::CrewForesees(int32 Id, double Every, int32 Many, double GongIn, std::vector<std::vector<ShipCrew::Foreseen>>& Out) const
{
	const FShip* Ship = Ships.Find(Id);
	return Ship && Ship->bCrew && Crews.IsValid() && Crews->Men().Foresee(Id, Every, Many, GongIn, Out);
}

bool AAirStage::CrewSuffers(int32 Id, double Every, int32 Many, std::vector<std::vector<ShipCrew::Foreseen>>& Out, ShipCrew::Hurt& OutHurt) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->bCrew || !Crews.IsValid())
	{
		return false;
	}
	return Every > 0.0 ? Crews->Men().Foresee(Id, Every, Many, -1.0, Out, &OutHurt) : Crews->Men().HurtNow(Id, OutHurt);
}

void AAirStage::LayCrew(FShip& Ship)
{
	const ShipDecks::Grid* Decks = DecksOf(Ship);
	if (!Decks)
	{
		return;
	}
	TArray<FVector> Manned;
	if (!bCrewsOfAir && Ship.Given.Class == TEXT("mv"))
	{
		for (const FShip::FGun& Gun : Ship.Guns)
		{
			if (Gun.Mount && (Gun.Part == TEXT("turret.A") || Gun.Part == TEXT("turret.Y")))
			{
				const FVector Pivot = Gun.Mount->GetRelativeLocation() / UnitsPerMetre;
				Manned.Add(FVector(-Pivot.X, -Pivot.Y, Pivot.Z));
			}
		}
	}
	Ship.bCrew = Crews->Lay(Ship.Given.Id, Ship.FineName, *Decks, Ship.Given.Class, Ship.Given.Nation, Manned);
	Ship.bCrewFire = false;
	Ship.bCrewRung = false;
	Ship.CrewFiresUntil = -1.0;
	std::vector<std::pair<uint32_t, uint32_t>> Figures;
	uint32_t NearPoints = 0;
	if (Ship.bCrew && Crews->Figures(Ship.FineName, Figures, NearPoints))
	{
		FineShips->LeaveOut(Ship.FineName, Figures, NearPoints);
	}
	if (Ship.bCrew && CrewsRungAt >= 0.0)
	{
		CrewStations(INDEX_NONE, CrewsReadAt); // (it has rung already: at her too, then)
	}
}

bool AAirStage::HasCrew(int32 Id) const
{
	const FShip* Ship = Ships.Find(Id);
	return Ship && Ship->bCrew && Crews.IsValid();
}

bool AAirStage::AboardOf(int32 Id, FAboard& Out) const
{
	Out = FAboard();
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->bCrew || !Crews.IsValid() || !FineShips.IsValid() || !Ship->Hull || Ship->bGone || Ship->bHidden
		|| !(bFineAtOnce || FineShips->InHand(Ship->FineName, ShipFineCore::Form::Near, Id)))
	{
		return false;
	}
	Out.Decks = DecksOf(*Ship);
	Out.Men = Crews->PlanOf(Ship->FineName);
	FShipLie Lie;
	LieOf(*Ship, Lie);
	if (!Out.Decks || !Out.Men || Lie.bBroken)
	{
		return false;
	}
	Out.Guns = Ship->LightGuns.IsValid() ? &Ship->LightGuns->Places() : nullptr;
	Crews->Men().Burns(Id, Out.Burns);
	Out.Model = Ship->FineName;
	Out.At = FShipLooks::InWorld(Lie, FVector::ZeroVector);
	Out.Ahead = FShipLooks::InWorld(Lie, FVector(-1.0, 0.0, 0.0));
	Out.Starboard = FShipLooks::InWorld(Lie, FVector(0.0, -1.0, 0.0));
	Out.Up = FShipLooks::InWorld(Lie, FVector(0.0, 0.0, 1.0));
	return true;
}

void AAirStage::FiresAboard(int32 Id, double Now, TArray<FVector4>& Out) const
{
	Looks.FiresAt(Id, Now, Out);
	for (FVector4& Fire : Out)
	{
		// (her model is built with her bow toward -X and her right hand at -Y)
		Fire.X = -Fire.X;
		Fire.Y = -Fire.Y;
	}
}

const SeaDeckEye::Shape* AAirStage::BesideShip(int32 Id) const
{
	const FShip* Ship = Ships.Find(Id);
	const ShipDecks::Grid* Decks = Ship && Ship->bCrew && Crews.IsValid() ? DecksOf(*Ship) : nullptr;
	return Decks ? Crews->Beside(Ship->FineName, *Decks) : nullptr;
}

void AAirStage::CrewFires(int32 Id, double Until)
{
	if (FShip* Ship = Ships.Find(Id))
	{
		Ship->CrewFiresUntil = Until;
		CrewsFight();
	}
}

void AAirStage::CrewGunFires(int32 Id, int32 Gun)
{
	const FShip* Ship = Ships.Find(Id);
	if (Ship && Ship->bCrew && Crews.IsValid())
	{
		// (as long as a mount's burst may pause between two rounds, ShipGunPlaces::Ship::BurstOverS, and a little over)
		Crews->Men().GunFires(Id, Gun, 0.7);
	}
}

int32 AAirStage::CrewAtGun(int32 Id, int32 Gun) const
{
	const FShip* Ship = Ships.Find(Id);
	return Ship && Ship->bCrew && Crews.IsValid() ? Crews->Men().Serves(Id, Gun) : 1;
}

bool AAirStage::CrewStandsAtGun(int32 Id, int32 Gun, std::vector<ShipCrew::GunHand>& Out) const
{
	const FShip* Ship = Ships.Find(Id);
	return Ship && Ship->bCrew && Crews.IsValid() && Crews->Men().AtGun(Id, Gun, Out);
}

bool AAirStage::CrewAtRail(int32 Id, int32 Side, std::vector<double>& Out) const
{
	const FShip* Ship = Ships.Find(Id);
	return Ship && Ship->bCrew && Crews.IsValid() && Crews->Men().AtRail(Id, Side, Out);
}

void AAirStage::CrewOff(int32 Id)
{
	FShip* Ship = Ships.Find(Id);
	if (Ship && Ship->bCrew && Crews.IsValid())
	{
		Ship->bCrew = false;
		Crews->Men().Take(Id);
	}
}

int32 AAirStage::HighSideOf(const FShip& Ship) const
{
	const int32 Id = Ship.Given.Id;
	double Side = Ship.Side;
	if (Side == 0.0 && Ship.SunkAt >= 0.0)
	{
		Side = (Id % 2) ? 1.0 : -1.0; // (as MoveShip has it)
	}
	if (Side == 0.0)
	{
		Side = Looks.SideOf(Id);
	}
	if (Side == 0.0 && Ship.Hull)
	{
		const double Roll = Ship.Hull->GetRelativeRotation().Roll;
		Side = FMath::Abs(Roll) > 1.0 ? Roll : 0.0;
	}
	if (Side == 0.0)
	{
		Side = (Id % 2) ? 1.0 : -1.0;
	}
	return Side < 0.0 ? -1 : 1; // (her port side low: her starboard high)
}

int32 AAirStage::CrewLeaves(int32 Id, double Now, bool bQuick, int32 Over)
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->bCrew || !Crews.IsValid())
	{
		return 0;
	}
	CrewsFight();
	ShipCrew::Happening Lost;
	Lost.What = ShipCrew::Happening::Is::Lose;
	Lost.At = Now - CrewsBehind;
	Lost.Side = HighSideOf(*Ship);
	Lost.bQuick = bQuick;
	Lost.Below = FMath::Clamp(Over - Crews->Men().Hands(Id), 0, 400);
	Crews->Men().Tell(Id, Lost);
	return Lost.Side;
}

bool AAirStage::CrewGoesOver(int32 Id, const FVector& WorldAt, FVector& OutWorld, bool& bOutSlides, uint32& OutWhose)
{
	bOutSlides = false;
	OutWhose = 0;
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->bCrew || !Crews.IsValid() || !Ship->Hull)
	{
		return false;
	}
	const FVector Mine = Ship->Hull->GetComponentTransform().InverseTransformPosition(WorldAt) / UnitsPerMetre;
	ShipCrew::Place Stood;
	uint32_t Whose = 0;
	if (!Crews->Men().GoesOver(Id, -Mine.X, Mine.Y < 0.0 ? 1 : -1, 12.0, Stood, Whose, bOutSlides))
	{
		return false;
	}
	OutWhose = Whose;
	OutWorld = GetActorTransform().TransformPosition(FVector(Stood.X, Stood.Y, Stood.Z) * UnitsPerMetre);
	return true;
}

bool AAirStage::CrewSlides(int32 Id, uint32 Whose, FVector& OutWorld) const
{
	if (!Crews.IsValid())
	{
		return false;
	}
	ShipCrew::Place Is;
	const ShipCrew::Fleet::Slide How = Crews->Men().Slides(Id, Whose, Is);
	if (How == ShipCrew::Fleet::Slide::Nowhere)
	{
		return false;
	}
	OutWorld = GetActorTransform().TransformPosition(FVector(Is.X, Is.Y, Is.Z) * UnitsPerMetre);
	return How == ShipCrew::Fleet::Slide::OnHer;
}

bool AAirStage::ShowsCrewSplash(const FVector& WorldAt) const
{
	return Crews.IsValid() && Crews->Men().ShowsSplash(AirStageCrew::Placed(GetActorTransform().InverseTransformPosition(WorldAt) / UnitsPerMetre));
}

void AAirStage::TakeCrewSplashes(TArray<FVector>& OutWorld)
{
	OutWorld.Reset();
	if (!Crews.IsValid())
	{
		return;
	}
	std::vector<ShipCrew::Place> In;
	Crews->TakeSplashes(In);
	for (const ShipCrew::Place& At : In)
	{
		OutWorld.Add(GetActorTransform().TransformPosition(FVector(At.X, At.Y, At.Z) * UnitsPerMetre));
	}
}

void AAirStage::CrewStruck(const FShip& Ship, const FString& Strike, double Side, double Now, int32 Roof, const FVector& Mine)
{
	if (!Crews.IsValid())
	{
		return;
	}
	CrewsFight();
	double Along = 0.0;
	Looks.StruckAt(Ship.Given.Id, Along); // (a share of her length, plus toward her stern)
	const double Port = Side != 0.0 ? Side : Looks.SideOf(Ship.Given.Id);
	ShipCrew::Happening Blow;
	Blow.What = ShipCrew::Happening::Is::Strike;
	Blow.At = Now - CrewsBehind;
	Blow.Along = -Along;
	Blow.Side = Port > 0.0 ? -1 : Port < 0.0 ? 1 : 0;
	Blow.Hard = AirStageCrew::HardOf(Strike);
	if (Roof != INDEX_NONE)
	{
		// (on that turret's roof, and nowhere else: a light gun up there had its men stand to it beside the fire)
		Blow.Roof = Roof;
		Blow.Foot = { -Mine.X, -Mine.Y, Mine.Z };
	}
	Crews->Men().Tell(Ship.Given.Id, Blow);
}

void AAirStage::CrewSplashed(int32 Id, const FVector2D& Off, double Heading, double Speed, double High, double Now)
{
	if (Crews.IsValid() && High > 0.0)
	{
		Crews->Men().Tell(Id, ShipCrew::Splashed(Now - CrewsBehind, Off.X, Off.Y, Heading, Speed, High));
	}
}

void AAirStage::CrewSinks(const FShip& Ship, double Now)
{
	if (!Crews.IsValid())
	{
		return;
	}
	if (Ship.How == TEXT("explode"))
	{
		ShipCrew::Happening Gone;
		Gone.What = ShipCrew::Happening::Is::BlowUp;
		Gone.At = Now - CrewsBehind;
		Gone.Along = Ship.End == TEXT("aft") ? -0.25 : 0.25;
		Crews->Men().Tell(Ship.Given.Id, Gone);
	}
	if (bCrewsOfAir && !Ship.bDocked)
	{
		CrewLeaves(Ship.Given.Id, Now, AirStageCrew::IsQuick(Ship.How), 0);
	}
}

void AAirStage::ShowCrews(double Now)
{
	FEyeSeen Seen;
	if (!EyeNow(Seen))
	{
		return;
	}
	const double U = UnitsPerMetre;
	const FTransform Stage = GetActorTransform();
	const auto Local = [&Stage, U](const FVector& World)
	{
		return Stage.InverseTransformPosition(World) / U;
	};
	ShipCrew::Eye Eye;
	Eye.At = AirStageCrew::Placed(Local(Seen.At));
	Eye.Ahead = AirStageCrew::Placed(Stage.InverseTransformVectorNoScale(Seen.Ahead));
	const double Across = Seen.Wide > 0 ? Seen.Wide : 1440.0, High = Seen.Tall > 0 ? Seen.Tall : 900.0;
	const double Half = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(Seen.Lens, 2.0, 170.0) * 0.5));
	Eye.PerMetre = Across / (2.0 * Half);
	Eye.Wide = FMath::Atan(Half * FMath::Sqrt(1.0 + FMath::Square(High / Across))) + 0.05;
	ShipCrew::Fleet& Men = Crews->Men();
	const double CrewTime = CrewClock(Now);
	Men.bFilmWater = Effects && Effects->IsReady() && Effects->HasFilmFling();
	Men.Begin(CrewTime, Eye);
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		const int32 Id = Pair.Key;
		if (!Ship.bCrew)
		{
			continue;
		}
		const bool bFire = Looks.FiresOn(Id, Now) > 0;
		if (Ship.bCrewFire && !bFire)
		{
			ShipCrew::Happening Out;
			Out.What = ShipCrew::Happening::Is::FiresOut;
			Out.At = CrewTime;
			Men.Tell(Id, Out);
		}
		Ship.bCrewFire = bFire;
		if (!Ship.How.IsEmpty() && !Ship.bDocked && Now > Ship.SunkAt + 1.0 && !Men.Lost(Id))
		{
			CrewLeaves(Id, Now, AirStageCrew::IsQuick(Ship.How), 0);
		}
		Men.Fights(Id, Ship.How.IsEmpty() && Now < Ship.CrewFiresUntil);
		// (nobody stands on a boat that has dived; one going down is left by hers)
		if (Ship.bGone || Ship.bHidden || !Ship.Hull || (Ship.Given.Class == TEXT("ss") && Ship.How.IsEmpty() && Ship.WayHeave < -1.6)
			|| !Men.Sees(Id, AirStageCrew::Placed(Ship.Hull->GetRelativeLocation() / U)))
		{
			continue;
		}
		FShipLie Lie;
		LieOf(Ship, Lie);
		// How a part of her lies, from a place on it (metres from amidships toward her stern) and one a metre off each way.
		const auto PartAt = [&Lie, &Local](double X)
		{
			const FVector Foot = Local(FShipLooks::InWorld(Lie, FVector(X, 0.0, 0.0)));
			const FVector Ahead = Local(FShipLooks::InWorld(Lie, FVector(X - 1.0, 0.0, 0.0))) - Foot;
			ShipCrew::Frame Part;
			Part.At = AirStageCrew::Placed(Foot + Ahead * X);
			Part.Ahead = AirStageCrew::Placed(Ahead);
			Part.Starboard = AirStageCrew::Placed(Local(FShipLooks::InWorld(Lie, FVector(X, -1.0, 0.0))) - Foot);
			Part.Up = AirStageCrew::Placed(Local(FShipLooks::InWorld(Lie, FVector(X, 0.0, 1.0))) - Foot);
			return Part;
		};
		ShipCrew::Lying How;
		How.bBroken = Lie.bBroken;
		How.CutAt = Lie.bBroken ? -Lie.CutAt : 0.0;
		How.Rest = PartAt(FMath::Max(0.0, Lie.bBroken ? Lie.CutAt : 0.0) + 1.0);
		How.Fore = Lie.bBroken ? PartAt(FMath::Min(0.0, Lie.CutAt) - 1.0) : How.Rest;
		How.SeaZ = Lie.SeaZ / U;
		How.Goes = AirStageCrew::Placed(Stage.InverseTransformVector(Ship.Goes) / U);
		How.Houses.reserve(static_cast<size_t>(Ship.Guns.Num()));
		for (const FShip::FGun& Gun : Ship.Guns)
		{
			ShipCrew::House& House = How.Houses.emplace_back();
			if (Gun.Mount)
			{
				const FVector Pivot = Gun.Mount->GetRelativeLocation() / U;
				House.Pivot = { -Pivot.X, -Pivot.Y, Pivot.Z };
				House.Turn = FMath::DegreesToRadians(Gun.Mount->GetRelativeRotation().Yaw);
			}
		}
		// (her light guns that turn: their men go round with them)
		if (const ShipCrew::Plan* Plan = Ship.GunsTurn.IsValid() ? Crews->PlanOf(Ship.FineName) : nullptr)
		{
			for (const ShipCrew::Turner& Gun : Plan->Turning)
			{
				ShipCrew::Laid Laid;
				Laid.N = Gun.N;
				FVector2D Axis;
				FVector Trunnions;
				if (LightGunPose(Id, Gun.N, Laid.Turn, Laid.Raise, Axis, Trunnions))
				{
					How.Guns.push_back(Laid);
				}
			}
		}
		Men.Lies(Id, How);
	}
	Crews->Draw();
	if (!Men.bFilmWater)
	{
		return;
	}
	// (the hoses' spray and steam are the kit's, on its own clock, which is the scene's; what the men draw is the stream's heart)
	for (const ShipCrew::Spout& Hose : Crews->Spouts())
	{
		const auto World = [&Stage, U](const ShipCrew::Place& Way) { return Stage.TransformVectorNoScale(FVector(Way.X, Way.Y, Way.Z) * U); };
		Effects->HoseWater(Hose.Id, Now, Stage.TransformPosition(FVector(Hose.At.X, Hose.At.Y, Hose.At.Z) * U), World(Hose.Goes), World(Hose.Falls),
			static_cast<float>(Hose.Lasts), static_cast<float>(Hose.Flow), static_cast<float>(Hose.Off));
	}
}
