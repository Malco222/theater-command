#include "Campaign/ArmyPiece.h"

#include <vector>

#include "Campaign/ArmyCarry.h"
#include "Campaign/CampaignFights.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignUnitTable.h"
#include "Campaign/MapArmies.h"
#include "Campaign/TheaterSpeed.h"
#include "Campaign/TheaterStillMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"

/*
 * (Release 2, tc.Map.TrueArmies; Brian, 24 December 2026, of all the game's graphics: "Make it look great", "Make this the
 * new go forward standard on all graphics".) The campaign map's armies standing in the field: Campaign/MapArmies.h says
 * where each man and vehicle stands and marches, in metres and without Unreal; this lays them on the ground.
 *
 * What an army is made of with the switch on:
 *   its flag, plate and tags on a pole that stands on the ground (ArmyPiece.cpp, Rebuild): this part turns to the eye;
 *   its troops, one still model laid in the world's own frame, facing the enemy, from models of fewer faces (Thin): one
 *     for the usual heights, and near the eye a second from finer ones;
 *   the trodden ground under them, in the ink of the gun lines' earth;
 *   a thin bright ring on the ground round them, shown when the army is pointed at or picked.
 * They are laid a few milliseconds a frame, the nearest to the eye's point first, and again only when what they are laid
 * from changes. An army that is sent somewhere marches there: each vehicle and man a small model of his own for as long as
 * the march lasts (AArmyPiece::FTroopWalk), and what stands at the end of it takes their place.
 *
 * With the switch off nothing here does anything: a piece is the disc with its figures, as before.
 */

namespace
{
	TAutoConsoleVariable<int32> CVarTrueArmies(
		TEXT("tc.Map.TrueArmies"), 0,
		TEXT("1: the campaign map's armies stand in the field: tanks, lorries and men on the ground round their flag, facing the enemy, who march down the road when they are sent. 0: figures on a painted disc. Taken once a run; also -TheaterTrueArmies, -TheaterTrueArmies=0."));

	/** What the map lays beside what MapArmies.h counts as an army's own: the lorry of its supply column. */
	constexpr int32 SupplyLorry = 100;

	/** A model of fewer faces, in metres, its front toward -X: kept as small numbers, for there are some fifty of them. */
	struct FTroopModel
	{
		TArray<FVector3f> Points, Facings;
		TArray<FLinearColor> Inks; // (the coat's light, and in the alpha its wear as the piece's material reads it)
		TArray<int32> Triangles;
	};

	FLinearColor TroopHex(const TCHAR* Hex)
	{
		return FLinearColor(FColor::FromHex(Hex)); // sRGB in, linear out
	}

	void MakeTroopModel(int32 Kind, const FString& Tag, double Cell, FTroopModel& Out)
	{
		using TheaterMapArmies::EWhat;
		FMiniatureMesh Whole;
		const FVector Here = FVector::ZeroVector;
		const FLinearColor Vehicles = FMiniatureMesh::VehicleColour(Tag) * 1.3f;
		if (Kind == SupplyLorry)
		{
			if (!Whole.Vehicle(TEXT("Truck:") + Tag, Here, 1.0, 0.0, false))
			{
				Whole.Lorry(Here, 2.4, Vehicles, 0.0);
			}
		}
		else
		{
			switch (static_cast<EWhat>(Kind))
			{
			case EWhat::HeavyTank:
			{
				const FString Own = FMiniatureMesh::HeavyTankOf(Tag);
				if (!Own.IsEmpty() && Whole.Vehicle(Own, Here, 1.0, 0.0, false))
				{
					break;
				}
				if (!Whole.MainTank(Here, 1.0, Tag, 0.0, false))
				{
					Whole.Tank(Here, 2.3, Vehicles, 0.0);
				}
				break;
			}
			case EWhat::Tank:
				if (!Whole.MainTank(Here, 1.0, Tag, 0.0, false))
				{
					Whole.Tank(Here, 2.3, Vehicles, 0.0);
				}
				break;
			case EWhat::Carrier:
				if (!Whole.Vehicle(FMiniatureMesh::MainCarrierOf(Tag), Here, 1.0, 0.0, false))
				{
					Whole.Lorry(Here, 2.4, Vehicles, 0.0);
				}
				break;
			case EWhat::Gun:
				if (!Whole.Vehicle(FMiniatureMesh::MainGunOf(Tag), Here, 1.0, 0.0, false))
				{
					Whole.FieldGun(Here, 2.0, Vehicles, 0.0);
				}
				break;
			case EWhat::Pontoon:
				Whole.Ball(FVector(0.0, 0.0, 0.55), FVector(5.6, 1.7, 0.9), TroopHex(TEXT("5A6058")), 5, 12);
				Whole.Box(FVector(0.0, 0.0, 0.1), FVector(1.2, 1.9, 0.2), TroopHex(TEXT("6A543A")));
				break;
			case EWhat::Decking:
				Whole.Box(FVector(0.0, 0.0, 0.25), FVector(2.6, 0.9, 0.5), TroopHex(TEXT("6A543A")));
				break;
			case EWhat::Bunker:
				Whole.Bunker(Here, 2.0, FMiniatureMesh::UniformColour(Tag) * 1.25f, 0.0);
				break;
			case EWhat::Crag:
				Whole.Crag(Here, 1.6);
				break;
			case EWhat::Rider:
				Whole.Rider(Tag, Here, 1.0, 0.0, false);
				break;
			case EWhat::Pioneer:
				Whole.Pioneer(Tag, Here, 1.0, 0.0, false);
				break;
			default:
				Whole.Soldier(Tag, Here, 1.0, 0.0, false);
				break;
			}
		}
		const int32 Count = Whole.Vertices.Num();
		if (Count == 0 || Whole.Normals.Num() != Count || Whole.Colors.Num() != Count)
		{
			return;
		}
		std::vector<double> Points, Facings;
		std::vector<uint8_t> Paints;
		std::vector<int32_t> Triangles;
		Points.reserve(static_cast<size_t>(Count) * 3);
		Facings.reserve(static_cast<size_t>(Count) * 3);
		Paints.reserve(static_cast<size_t>(Count) * 4);
		Triangles.reserve(static_cast<size_t>(Whole.Triangles.Num()));
		for (int32 K = 0; K < Count; ++K)
		{
			const FVector& Point = Whole.Vertices[K];
			const FVector& Facing = Whole.Normals[K];
			const FColor& Paint = Whole.Colors[K];
			Points.insert(Points.end(), { Point.X, Point.Y, Point.Z });
			Facings.insert(Facings.end(), { Facing.X, Facing.Y, Facing.Z });
			Paints.insert(Paints.end(), { Paint.R, Paint.G, Paint.B, Paint.A });
		}
		for (const int32 Corner : Whole.Triangles)
		{
			Triangles.push_back(Corner);
		}
		const TheaterMapArmies::FFew Few = TheaterMapArmies::Thin(Points, Facings, Paints, Triangles, Cell);
		const int32 Kept = static_cast<int32>(Few.Num());
		Out.Points.Reserve(Kept);
		Out.Facings.Reserve(Kept);
		Out.Inks.Reserve(Kept);
		for (int32 K = 0; K < Kept; ++K)
		{
			const double* Point = Few.Points.data() + static_cast<size_t>(K) * 3;
			const double* Facing = Few.Facings.data() + static_cast<size_t>(K) * 3;
			const uint8_t* Paint = Few.Paints.data() + static_cast<size_t>(K) * 4;
			Out.Points.Add(FVector3f(static_cast<float>(Point[0]), static_cast<float>(Point[1]), static_cast<float>(Point[2])));
			Out.Facings.Add(FVector3f(static_cast<float>(Facing[0]), static_cast<float>(Facing[1]), static_cast<float>(Facing[2])));
			FLinearColor Ink(FColor(Paint[0], Paint[1], Paint[2], 255));
			Ink.A = Paint[3] / 255.0f;
			Out.Inks.Add(Ink);
		}
		Out.Triangles.Append(Few.Triangles.data(), static_cast<int32>(Few.Triangles.size()));
	}

	/** The model of a thing in this nation's paint, this year and this weather. Made once and kept. (The game's thread only.) */
	const FTroopModel& TroopModel(int32 Kind, const FString& Tag, bool bOnSnow, bool bFine)
	{
		using TheaterMapArmies::EWhat;
		static TMap<FString, FTroopModel> Kept;
		const bool bWashed = bOnSnow && UnitTable::WinterWash(Tag);
		const FString Own = Kind == static_cast<int32>(EWhat::Tank) ? FMiniatureMesh::MainTankOf(Tag)
			: Kind == static_cast<int32>(EWhat::HeavyTank) ? FMiniatureMesh::HeavyTankOf(Tag) + FMiniatureMesh::MainTankOf(Tag)
			: Kind == static_cast<int32>(EWhat::Carrier) ? FMiniatureMesh::MainCarrierOf(Tag)
			: Kind == static_cast<int32>(EWhat::Gun) ? FMiniatureMesh::MainGunOf(Tag) : FString();
		const FString Key = FString::Printf(TEXT("%d|%s|%s|%d|%d|%d"), Kind, *Tag, *Own, FMiniatureMesh::Year, bWashed ? 1 : 0, bFine ? 1 : 0);
		if (const FTroopModel* Known = Kept.Find(Key))
		{
			return *Known;
		}
		if (Kept.Num() >= 260)
		{
			Kept.Reset(); // (the years have gone by: what is still wanted is made again)
		}
		UnitTable::SetWash(bWashed);
		FTroopModel& Made = Kept.Add(Key);
		MakeTroopModel(Kind, Tag, TheaterMapArmies::CellOf(Kind == SupplyLorry ? EWhat::Carrier : static_cast<EWhat>(Kind), bFine), Made);
		UnitTable::SetWash(false);
		return Made;
	}

	/** One thing's model set down in a larger one: its foot At, its front the way of Front (a unit), the sky the way of Up, so many of the world's units to a metre. */
	void Stamp(FMiniatureMesh& Into, const FTroopModel& Model, const FVector& At, const FVector& Front, const FVector& Up, double Scale, TheaterMapArmies::EWhat What, uint32 Seed)
	{
		const FVector Back = -(Front - Up * FVector::DotProduct(Front, Up)).GetSafeNormal(); // (a model's front is toward its own -X)
		const FVector Side = FVector::CrossProduct(Up, Back);
		const int32 First = Into.Vertices.Num();
		Into.Vertices.Reserve(First + Model.Points.Num());
		for (int32 K = 0; K < Model.Points.Num(); ++K)
		{
			const FVector3f& Point = Model.Points[K];
			const FVector3f& Facing = Model.Facings[K];
			const FVector Turned = Back * Facing.X + Side * Facing.Y + Up * Facing.Z;
			Into.Vertices.Add(At + (Back * Point.X + Side * Point.Y + Up * Point.Z) * Scale);
			Into.Normals.Add(Turned);
			float Ink[3] = { Model.Inks[K].R, Model.Inks[K].G, Model.Inks[K].B };
			TheaterMapArmies::Soil(What, Point.X, Point.Y, Point.Z, Turned.Z, Seed, Ink);
			FColor Paint = FLinearColor(Ink[0], Ink[1], Ink[2]).ToFColor(true);
			Paint.A = static_cast<uint8>(FMath::RoundToInt32(Model.Inks[K].A * 255.0f));
			Into.Colors.Add(Paint);
		}
		Into.Triangles.Reserve(Into.Triangles.Num() + Model.Triangles.Num());
		for (const int32 Corner : Model.Triangles)
		{
			Into.Triangles.Add(First + Corner);
		}
	}

	TheaterMapArmies::ECorps CorpsOf(const FViewCorps& Unit)
	{
		using TheaterMapArmies::ECorps;
		return Unit.Elite == TEXT("heavy") ? ECorps::Heavy : Unit.Kind == TEXT("arm") ? ECorps::Armour : Unit.Kind == TEXT("mot") ? ECorps::Motor : Unit.Kind == TEXT("cav") ? ECorps::Horse
			: Unit.Kind == TEXT("fort") ? ECorps::Fort : Unit.Kind == TEXT("mtn") ? ECorps::Mountain : Unit.Kind == TEXT("eng") ? ECorps::Sappers : Unit.Kind == TEXT("art") ? ECorps::Guns : ECorps::Foot;
	}

	int32 TroopSoilPoint(FMiniatureMesh& Ground, const FVector& Where, const FLinearColor& Ink, double Much)
	{
		FLinearColor Trod = Ink;
		Trod.A = static_cast<float>(FMath::Clamp(Much, 0.0, 1.0));
		Ground.Vertices.Add(Where);
		Ground.Normals.Add(FVector::UpVector);
		Ground.Colors.Add(Trod.ToFColor(false));
		return Ground.Vertices.Num() - 1;
	}
}

/** Where an army's troops stand, worked out by the map (PlanTroops) and laid from (LayTroops, MarchTroops). */
struct FTheaterTroopPlan
{
	TheaterMapArmies::FArmy Army;
	FString Tag;
	FString Made; // all that it is laid from
	bool bOnSnow = false;
	FVector Foot = FVector::ZeroVector; // of the flag, on the ground
	FVector Ahead = FVector::ForwardVector, Right = FVector::RightVector; // in the world, flat
	double Bearing = 0.0; // the way of Ahead, in degrees from the world's X toward its Y
	double Metre = 9.0; // of the world to one of theirs, up close
	double Most = 1.0; // how much larger they are ever drawn
	double Ground = 0.0; // how the ground lies there: see ACampaignMapActor::GroundOfTroops
	uint32 Seed = 0;
	bool bSupplied = false, bCutOff = false, bTents = false, bFire = false;
	bool bPitched = false; // the map has laid a camp round them (BuildCamps), with its tents and its lorries: only their fire is theirs

	/** A place of theirs (metres ahead of the flag and to its right) in the world, on no ground yet. */
	FVector Flat(double X, double Y, double Growth) const { return Foot + (Ahead * X + Right * Y) * (Metre * Growth); }
};

/** An army on the road: see AArmyPiece::WalkTroops. */
struct FTheaterTroopWalk
{
	TheaterMapArmies::FRoad Road;
	std::vector<TheaterMapArmies::FMarcher> Marchers; // one for each of the piece's Walkers, in the same order
	TArray<bool> Leans; // which of them tip with the road (what has wheels, tracks or hooves)
	TArray<bool> Raises; // and which raise dust
	TArray<TheaterMapArmies::FStride> Now;
	double Clock = 0.0, Lasts = 1.0;
	double Metre = 9.0, Most = 1.0;
	bool bFlagToo = false; // the flag goes with them; else it is there already
	bool bFile = true; // they fall into a column (TheaterMapArmies::FallsIn)
	bool bThenGone = false; // the piece was only sent to join another: it is taken off once they are in
};

// ---- The piece's side.

bool AArmyPiece::InTheField()
{
	static const bool bOn = []()
	{
		int32 Said = -1;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterTrueArmies="), Said) && FParse::Param(FCommandLine::Get(), TEXT("TheaterTrueArmies")))
		{
			Said = 1;
		}
		const bool bNow = Said >= 0 ? Said != 0 : CVarTrueArmies.GetValueOnAnyThread() != 0;
		UE_LOG(LogTheater, Display, TEXT("The campaign map's armies: %s"), bNow ? TEXT("standing in the field, and marching down its roads") : TEXT("figures on painted discs"));
		return bNow;
	}();
	return bOn;
}

UProceduralMeshComponent* AArmyPiece::StandInWorld(const TCHAR* Kind, bool bShadow)
{
	// (In the world's own frame, as the camp is: the piece turns to the eye and goes off in the hand, and these do not.)
	UProceduralMeshComponent* Laid = UTheaterStillMesh::Make(this, Kind);
	Laid->SetupAttachment(Root);
	Laid->SetUsingAbsoluteLocation(true);
	Laid->SetUsingAbsoluteRotation(true);
	Laid->SetUsingAbsoluteScale(true);
	Laid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Laid->SetCastShadow(bShadow);
	Laid->SetVisibility(false);
	Laid->RegisterComponent();
	return Laid;
}

void AArmyPiece::DropTroops()
{
	for (TObjectPtr<UProceduralMeshComponent>* Laid : { &Troops, &FineTroops, &TroopGround, &TroopRing })
	{
		if (*Laid)
		{
			(*Laid)->DestroyComponent();
			*Laid = nullptr;
		}
	}
	TroopsMade.Reset();
}

void AArmyPiece::LayTroops(const FTroopsLaid& Laid, const FMiniatureMesh& Standing, const FMiniatureMesh& Ground, const FMiniatureMesh& Ring, UMaterialInterface* Paint, UMaterialInterface* GroundInk, UMaterialInterface* RingGlow)
{
	DropTroops();
	TroopsMade = Laid.Made;
	TroopsAre = Laid;
	auto Lay = [](UProceduralMeshComponent* Into, const FMiniatureMesh& From, UMaterialInterface* Material)
	{
		Into->CreateMeshSection(0, From.Vertices, From.Triangles, From.Normals, TArray<FVector2D>(), From.Colors, TArray<FProcMeshTangent>(), false);
		Into->SetMaterial(0, Material);
	};
	if (Standing.Triangles.Num() > 0 && Paint)
	{
		Troops = StandInWorld(TEXT("Troops"), bCastsShadows);
		Lay(Troops, Standing, Paint);
	}
	if (Ground.Triangles.Num() > 0 && GroundInk)
	{
		TroopGround = StandInWorld(TEXT("TroopGround"), false);
		Lay(TroopGround, Ground, GroundInk);
	}
	if (Ring.Triangles.Num() > 0 && RingGlow)
	{
		TroopRing = StandInWorld(TEXT("TroopRing"), false);
		Lay(TroopRing, Ring, RingGlow);
	}
	TroopsAt = FVector4(0.0, 0.0, 0.0, -1.0); // (to be set where they stand and at their size)
	StandTroops(TroopsEye, true);
}

void AArmyPiece::LayFineTroops(const FMiniatureMesh& Standing, UMaterialInterface* Paint)
{
	if (FineTroops)
	{
		FineTroops->DestroyComponent();
		FineTroops = nullptr;
	}
	if (Standing.Triangles.Num() > 0 && Paint)
	{
		FineTroops = StandInWorld(TEXT("TroopsFine"), bCastsShadows);
		FineTroops->CreateMeshSection(0, Standing.Vertices, Standing.Triangles, Standing.Normals, TArray<FVector2D>(), Standing.Colors, TArray<FProcMeshTangent>(), false);
		FineTroops->SetMaterial(0, Paint);
	}
	TroopsAt.W = -1.0;
	StandTroops(TroopsEye, true);
}

void AArmyPiece::DropFineTroops()
{
	if (FineTroops)
	{
		FineTroops->DestroyComponent();
		FineTroops = nullptr;
		StandTroops(TroopsEye, true);
	}
}

double AArmyPiece::TroopsRoom() const
{
	return FMath::Max(BaseRadius, 1.1 * TroopsReach * TheaterMapArmies::Grown(TroopsEye, TroopsMost));
}

void AArmyPiece::StandTroops(double EyeDistance, bool bInSight)
{
	TroopsEye = EyeDistance;
	// (The flag is planted behind them, as far as they reach at the size they are drawn: its cloth would hide those who stand
	// farther from the eye than its pole. From high up, where they are specks, it flies over the middle of them.)
	const double Behind = 0.66 * TroopsReach * TheaterMapArmies::Grown(EyeDistance, TroopsMost) * (1.0 - TheaterMapArmies::Ease(6500.0, 12000.0, EyeDistance));
	if (FMath::Abs(Behind - PoleBehind) > (Behind > 0.0 ? 1.0 : 0.0))
	{
		PoleBehind = Behind;
		ApplyStandard();
	}
	auto Show = [](UProceduralMeshComponent* Laid, bool bOn)
	{
		if (Laid && Laid->IsVisible() != bOn)
		{
			Laid->SetVisibility(bOn);
		}
	};
	// (On the road: what stands at its end is shown once they are in. Off fighting, tc.Map.TrueFight: once they are back;
	// the ground they have trodden stays where it is.)
	const bool bThere = !TroopWalk.IsValid(), bHere = bThere && !bFighting;
	const bool bFine = FineTroops && EyeDistance < TheaterMapArmies::FineUnder;
	Show(Troops, bHere && !bFine && EyeDistance < 18000.0);
	Show(FineTroops, bHere && bFine);
	Show(TroopGround, bThere && EyeDistance < 12500.0);
	Show(TroopRing, (bSelected || bHovered) && !bFighting && EyeDistance < 18000.0);
	if (!bInSight || TroopsMade.IsEmpty())
	{
		return;
	}
	// (Set again only when it would be seen: a hundredth of their size, or the other side of the world's seam.)
	const FVector Foot = Shown(TroopsAre.Foot);
	const double Grown = TheaterMapArmies::Grown(EyeDistance, TroopsAre.Most);
	if (FMath::Abs(Grown - TroopsAt.W) < 0.008 && FVector::DistSquared(Foot, FVector(TroopsAt.X, TroopsAt.Y, TroopsAt.Z)) < 0.01)
	{
		return;
	}
	TroopsAt = FVector4(Foot.X, Foot.Y, Foot.Z, Grown);
	const FTransform AtMost(FQuat::Identity, Foot, FVector(Grown / TroopsAre.Most)); // (laid at the largest they are ever drawn)
	for (UProceduralMeshComponent* Laid : { Troops.Get(), TroopGround.Get(), TroopRing.Get() })
	{
		if (Laid)
		{
			Laid->SetWorldTransform(AtMost);
		}
	}
	if (FineTroops)
	{
		FineTroops->SetWorldTransform(FTransform(FQuat::Identity, Foot, FVector(Grown))); // (and these at their life size)
	}
}

void AArmyPiece::ShadeTroops(bool bCast)
{
	for (UProceduralMeshComponent* Laid : { Troops.Get(), FineTroops.Get() })
	{
		if (Laid)
		{
			Laid->SetCastShadow(bCast);
		}
	}
	for (UProceduralMeshComponent* Walker : Walkers)
	{
		if (Walker)
		{
			Walker->SetCastShadow(bCast);
		}
	}
}

FVector AArmyPiece::TroopFire() const
{
	const double Grown = FMath::Max(TroopsAt.W, 1.0);
	return Shown(TroopsAre.Foot) + TroopsAre.Fire * Grown;
}

void AArmyPiece::WalkTroops(const TSharedPtr<FTheaterTroopWalk>& Walk, TArray<TObjectPtr<UProceduralMeshComponent>>&& InWalkers)
{
	CutWalk();
	if (!Walk.IsValid())
	{
		return;
	}
	bFighting = false;
	TroopWalk = Walk;
	Walkers = MoveTemp(InWalkers);
	bFlagOnFoot = Walk->bFlagToo;
	if (Walk->bThenGone && !bFlagOnFoot && Standard)
	{
		Standard->SetVisibility(false, true); // (the flag they join is where they are going: only they are seen on the way)
	}
	MarchTime = Walk->bThenGone ? Walk->Lasts : MarchTime; // (the army they join waits so long)
	if (bFlagOnFoot)
	{
		// (the flag is on the road itself: carried at the head of the column, on the ground all the way)
		if (bHangs)
		{
			StandStraight();
		}
		bInHand = false;
		bMarching = true;
		bLiftOnMarch = false;
		bWeighty = false;
		bRemoveOnArrival = false;
		MarchClock = 0.0;
		MarchTime = Walk->Lasts;
	}
	StepWalk(0.0);
	StandTroops(TroopsEye, true);
	SetActorTickEnabled(true);
}

void AArmyPiece::CutWalk()
{
	if (!TroopWalk.IsValid())
	{
		return;
	}
	if (bFlagOnFoot)
	{
		bMarching = false;
		bFlagOnFoot = false;
	}
	TroopWalk.Reset();
	for (UProceduralMeshComponent* Walker : Walkers)
	{
		if (Walker)
		{
			Walker->DestroyComponent();
		}
	}
	Walkers.Reset();
	StandTroops(TroopsEye, true); // (and what stands at the end of the road is there)
}

void AArmyPiece::TroopsToFight(bool bAway, const FVector* Flag)
{
	if (bFighting != bAway)
	{
		bFighting = bAway;
		StandTroops(TroopsEye, true);
		if (!bAway && !bMarching && !bInHand)
		{
			SetActorLocation(Shown(HomeLocation()));
		}
	}
	if (bAway && Flag && !bMarching && !bInHand)
	{
		SetActorLocation(Shown(*Flag));
	}
}

bool AArmyPiece::StepWalk(double Seconds)
{
	if (!TroopWalk.IsValid())
	{
		return false;
	}
	FTheaterTroopWalk& Walk = *TroopWalk;
	Walk.Clock += Seconds;
	const double Time = FMath::Clamp(Walk.Clock / FMath::Max(Walk.Lasts, 0.01), 0.0, 1.0);
	const double Grown = TheaterMapArmies::Grown(TroopsEye, Walk.Most);
	Walk.Now.SetNum(Walkers.Num());
	for (int32 K = 0; K < Walkers.Num(); ++K)
	{
		const TheaterMapArmies::FStride Stride = TheaterMapArmies::Stride(Walk.Marchers[static_cast<size_t>(K)], Walk.Road, Time, Grown);
		Walk.Now[K] = Stride;
		UProceduralMeshComponent* Walker = Walkers[K];
		if (!Walker)
		{
			continue;
		}
		const bool bSeen = Stride.bShown && TroopsEye < 14000.0;
		if (Walker->IsVisible() != bSeen)
		{
			Walker->SetVisibility(bSeen);
		}
		if (!bSeen)
		{
			continue;
		}
		const double Climb = Walk.Leans[K] ? FMath::Clamp(Stride.Climb, -0.7, 0.7) : 0.0;
		const FVector Front = FVector(FMath::Cos(Stride.Turn), FMath::Sin(Stride.Turn), Climb).GetSafeNormal();
		const FVector Right(-FMath::Sin(Stride.Turn), FMath::Cos(Stride.Turn), 0.0);
		const FVector Up = FVector::CrossProduct(Front, Right);
		const FMatrix Turned(-Front, -Right, Up, FVector::ZeroVector); // (its front is toward its own -X)
		Walker->SetWorldTransform(FTransform(Turned.ToQuat(), Shown(FVector(Stride.At[0], Stride.At[1], Stride.At[2])), FVector(Walk.Metre * Grown)));
	}
	if (bFlagOnFoot)
	{
		MarchClock = Walk.Clock;
		TheaterMapArmies::FMarcher Bearer;
		Bearer.Late = TheaterMapArmies::FlagLate;
		Bearer.bFile = Walk.bFile;
		const TheaterMapArmies::FStride Stride = TheaterMapArmies::Stride(Bearer, Walk.Road, Time, 1.0);
		SetActorLocation(Shown(Time >= 1.0 ? HomeLocation() : FVector(Stride.At[0], Stride.At[1], Stride.At[2])));
	}
	if (Time < 1.0 || (!Walk.bThenGone && AreTroopsStale() && Walk.Clock < Walk.Lasts + 2.0))
	{
		return true; // (still on the road, or in and waiting for the map to lay them where they are)
	}
	if (Walk.bThenGone)
	{
		Destroy();
		return true;
	}
	CutWalk();
	return false;
}

void AArmyPiece::GetWalkDust(TArray<FWalkDust>& Out) const
{
	if (!TroopWalk.IsValid() || IsHidden() || TroopsEye > 9000.0)
	{
		return;
	}
	const FTheaterTroopWalk& Walk = *TroopWalk;
	const double Metre = Walk.Metre * TheaterMapArmies::Grown(TroopsEye, Walk.Most);
	for (int32 K = 0; K < Walk.Now.Num(); ++K)
	{
		const TheaterMapArmies::FStride& Stride = Walk.Now[K];
		if (Walk.Raises[K] && Stride.bShown && Stride.Pace > 0.12)
		{
			const FVector Front(FMath::Cos(Stride.Turn), FMath::Sin(Stride.Turn), 0.0);
			FWalkDust& Raised = Out.AddDefaulted_GetRef();
			Raised.At = Shown(FVector(Stride.At[0], Stride.At[1], Stride.At[2])) - Front * (3.0 * Metre) + FVector(0.0, 0.0, 0.5 * Metre);
			Raised.Back = -Front;
			Raised.Pace = Stride.Pace;
			Raised.Metre = Metre;
		}
	}
}

// ---- The map's side.

bool ACampaignMapActor::IsInField(const FVector2D& Place) const
{
	const int32 Under = Data.FindRegionAt(Place.X, Place.Y);
	return Under != INDEX_NONE && FVector2D::DistSquared(Place, Data.Regions[Under].Center) > FMath::Square(TownRadius(Under));
}

double ACampaignMapActor::FieldRoom(const FVector2D& Middle, double Out) const
{
	int32 Free = 0, Asked = 0;
	for (int32 Ring = 0; Ring < 2; ++Ring)
	{
		const int32 Parts = Ring == 0 ? 6 : 14;
		for (int32 K = 0; K < Parts; ++K)
		{
			const double Round = (K + 0.5 * Ring) * UE_DOUBLE_TWO_PI / Parts;
			const FVector2D Place = Middle + FVector2D(FMath::Cos(Round), FMath::Sin(Round)) * (Ring == 0 ? 0.55 * Out : Out);
			++Asked;
			Free += IsInField(Place) ? 1 : 0;
		}
	}
	return static_cast<double>(Free) / Asked;
}

double ACampaignMapActor::GroundOfTroops(const FVector2D& Middle) const
{
	// Europe's ground is laid once. Beyond it the finer ground comes up as the eye comes near, and close to a shore it does
	// not lie where the coarse ground lay: how high it is here and round here, one number for all of it.
	if (!Data.bWorld || (Middle.X >= 0.0 && Middle.Y >= 0.0 && Middle.X <= Data.Width && Middle.Y <= Data.Height))
	{
		return 0.0;
	}
	const double Out = 5.0;
	double Sum = 0.0;
	for (const FVector2D& Aside : { FVector2D(0.0, 0.0), FVector2D(Out, 0.0), FVector2D(-Out, 0.0), FVector2D(0.0, Out), FVector2D(0.0, -Out) })
	{
		Sum += SurfacePoint(Middle.X + Aside.X, Middle.Y + Aside.Y, 0.0).Z;
	}
	return Sum;
}

void ACampaignMapActor::PlanTroops(const AArmyPiece* Piece, FTheaterTroopPlan& Plan) const
{
	using namespace TheaterMapArmies;
	const FVector2D Middle = WorldToMap(Piece->GetRestLocation());
	const int32 Home = Piece->GetRegionId();
	const double Size = Piece->GetActorScale3D().X; // (four fifths in a crowded province)
	Plan.Tag = Piece->GetNationTag();
	Plan.bOnSnow = Piece->IsOnSnow();
	Plan.Foot = SurfacePoint(Middle.X, Middle.Y, 0.0);
	// They face the enemy, to the nearest five degrees: they are not laid again for a hair's change.
	const FVector2D Toward = CampFacing(Home, Plan.Tag, Middle);
	const double Bearing = FMath::RoundToDouble(FMath::RadiansToDegrees(FMath::Atan2(Toward.X, -Toward.Y)) / 5.0) * 5.0;
	Plan.Bearing = Bearing;
	Plan.Ahead = FVector(FMath::Cos(FMath::DegreesToRadians(Bearing)), FMath::Sin(FMath::DegreesToRadians(Bearing)), 0.0);
	Plan.Right = FVector(-Plan.Ahead.Y, Plan.Ahead.X, 0.0);
	std::vector<ECorps> Kinds;
	int32 First = MAX_int32; // (its senior corps by number: the same men stand the same way wherever the army goes)
	FString Named;
	for (const FViewCorps& Unit : Piece->GetCorps())
	{
		Kinds.push_back(CorpsOf(Unit));
		First = FMath::Min(First, Unit.Id);
		Named.AppendInt(static_cast<int32>(Kinds.back()));
	}
	Plan.Seed = GetTypeHash(Plan.Tag) * 31u + static_cast<uint32>(First);
	Plan.Army = Muster(Kinds, Plan.Seed);
	Plan.Metre = MetreFor(Plan.Army, Piece->GetBaseRadius() / 7.0, 72.0) * Size;
	uint32 Missing = 0;
	for (const FTroopsFallen& Fell : TroopsFallen)
	{
		// (tc.Map.TrueFight: without those who were seen to be hit this month, if all of its corps were in that fight and no other)
		if (Fell.Corps.Num() != Piece->GetCorps().Num() || Piece->GetCorps().ContainsByPredicate([&Fell](const FViewCorps& Unit) { return !Fell.Corps.Contains(Unit.Id); }))
		{
			continue;
		}
		for (const FVector& Lost : Fell.Things)
		{
			std::vector<FThing>& Things = Plan.Army.Things;
			size_t Nearest = Things.size();
			for (size_t K = 0; K < Things.size(); ++K)
			{
				if (static_cast<int32>(Things[K].What) == static_cast<int32>(Lost.Z)
					&& (Nearest == Things.size() || std::hypot(Things[K].X - Lost.X, Things[K].Y - Lost.Y) < std::hypot(Things[Nearest].X - Lost.X, Things[Nearest].Y - Lost.Y)))
				{
					Nearest = K;
				}
			}
			if (Nearest < Things.size() && Things.size() > 3)
			{
				Things.erase(Things.begin() + static_cast<std::ptrdiff_t>(Nearest));
				Missing = Missing * 31u + static_cast<uint32>(Nearest) + 1u;
			}
		}
	}
	// The armies that stand near: no man of this one stands nearer to their flags than to his own.
	TArray<FVector2D, TInlineAllocator<8>> Others;
	for (const AArmyPiece* Other : Pieces)
	{
		if (Other && Other != Piece && !Other->IsGlimpsed())
		{
			const FVector2D Stands = WorldToMap(Other->GetRestLocation());
			if (FVector2D::DistSquared(Stands, Middle) < FMath::Square(26.0))
			{
				Others.Add(Stands);
			}
		}
	}
	auto Nearer = [&Others, &Middle](const FVector2D& Place)
	{
		const double FromFlag = FVector2D::DistSquared(Place, Middle);
		return Others.ContainsByPredicate([&Place, FromFlag](const FVector2D& Other) { return FVector2D::DistSquared(Place, Other) < FromFlag; });
	};
	// Where the land is too narrow for them (a small island, a spit, a town that fills its province, another army close by) they stand closer and
	// are drawn a little smaller, so that all of them are there.
	double Closer = 1.0;
	for (const double Try : { 1.0, 0.85, 0.7, 0.58 })
	{
		Closer = Try;
		bool bAll = true;
		for (size_t K = 0; K < Plan.Army.Things.size() && bAll; ++K)
		{
			const FThing& One = Plan.Army.Things[K];
			const FVector2D Place = WorldToMap(Plan.Flat(One.X, One.Y, Try));
			bAll = IsInField(Place) && !Nearer(Place);
		}
		if (bAll)
		{
			break;
		}
	}
	Plan.Metre *= Closer;
	Plan.bSupplied = Piece->GetSupplyState() == 1;
	Plan.bCutOff = Piece->GetSupplyState() == 2;
	Plan.bFire = Piece->IsInCamp();
	Plan.bPitched = Piece->GetCampStage() > 0;
	Plan.bTents = Plan.bFire && !Plan.bPitched;
	Plan.bSupplied &= !Plan.bPitched;

	// How much larger they may be drawn from the usual height: as much as leaves each of them on open ground of its own.
	TArray<TPair<FVector2D, double>, TInlineAllocator<16>> Rings;
	{
		TArray<int32, TInlineAllocator<12>> Around;
		Around.Append(Data.Regions[Home].Neighbors);
		Around.Add(Home);
		for (const int32 Near : Around)
		{
			if (Data.Regions.IsValidIndex(Near))
			{
				Rings.Emplace(Data.Regions[Near].Center, TownRadius(Near) + 0.6);
				if (const FVector2D* Field = AirfieldSpots.Find(Near))
				{
					Rings.Emplace(*Field, 5.4);
				}
			}
		}
	}
	auto Open = [&](const FVector2D& Place)
	{
		if (GroundAt(Place.X, Place.Y) <= 0.0f || Nearer(Place))
		{
			return false;
		}
		for (const TPair<FVector2D, double>& Ring : Rings)
		{
			if (FVector2D::DistSquared(Place, Ring.Key) < FMath::Square(Ring.Value))
			{
				return false;
			}
		}
		// (a wood that is not cut back for it: BuildTrees keeps trees off the places armies stand)
		if (Terrain.NX > 0 && Terrain.NY > 0 && Place.X >= 0.0 && Place.Y >= 0.0 && Place.X < Data.Width && Place.Y < Data.Height)
		{
			const int32 GI = FMath::Clamp(FMath::RoundToInt32(Place.X / Terrain.Cell), 0, Terrain.NX - 1);
			const int32 GJ = FMath::Clamp(FMath::RoundToInt32(Place.Y / Terrain.Cell), 0, Terrain.NY - 1);
			const int32 Painted = Terrain.Index(GI, GJ);
			if (Paint.Ground.IsValidIndex(Painted) && Paint.Ground[Painted].A >= 102)
			{
				const int32 Under = Terrain.Region.IsValidIndex(Painted) ? Terrain.Region[Painted] : INDEX_NONE;
				const TArray<FVector2D>* Cleared = TreeClearingsKept.IsValidIndex(Under) ? &TreeClearingsKept[Under] : nullptr;
				bool bCut = false;
				for (int32 K = 0; Cleared && K < Cleared->Num() && !bCut; ++K)
				{
					bCut = FVector2D::DistSquared((*Cleared)[K], Place) < FMath::Square(ArmyClearing(K));
				}
				return bCut;
			}
		}
		return true;
	};
	Plan.Most = 1.0;
	for (const double Growth : Growths)
	{
		bool bAll = true;
		for (size_t K = 0; K < Plan.Army.Things.size() && bAll; ++K)
		{
			const FThing& One = Plan.Army.Things[K];
			const double Further = 1.0 + 0.7 * ReachOf(One.What) * One.Size / FMath::Max(std::hypot(One.X, One.Y), 1.0); // (to its far side)
			bAll = Open(WorldToMap(Plan.Flat(One.X * Further, One.Y * Further, Growth)));
		}
		if (bAll)
		{
			Plan.Most = Growth;
			break;
		}
	}
	KeepTroopsDry(Plan);
	Plan.Ground = GroundOfTroops(Middle);
	if (Missing > 0u)
	{
		Named += FString::Printf(TEXT("-%u"), Missing);
	}
	Plan.Made = FString::Printf(TEXT("%s|%s|%u|%.0f,%.0f,%.1f|%.0f|%.2f|%.2f|%d%d%d%d%d%d|%s"), *Plan.Tag, *Named, Plan.Seed, Middle.X * 8.0, Middle.Y * 8.0, Plan.Ground, Bearing, Size * Closer, Plan.Most,
		Plan.bOnSnow ? 1 : 0, Plan.bSupplied ? 1 : 0, Plan.bCutOff ? 1 : 0, Plan.bTents ? 1 : 0, Plan.bFire ? 1 : 0, Plan.bPitched ? 1 : 0,
		*(FMiniatureMesh::MainTankOf(Plan.Tag) + FMiniatureMesh::HeavyTankOf(Plan.Tag) + FMiniatureMesh::MainGunOf(Plan.Tag) + FMiniatureMesh::MainCarrierOf(Plan.Tag)));
}

void ACampaignMapActor::KeepTroopsDry(FTheaterTroopPlan& Plan) const
{
	using namespace TheaterMapArmies;
	if (TroopRiverBoxes.Num() != RiverPaths.Num())
	{
		TroopRiverBoxes.Reset(RiverPaths.Num());
		for (int32 River = 0; River < RiverPaths.Num(); ++River)
		{
			FBox2D Box(ForceInit);
			for (int32 K = 0; K < RiverPaths[River].Num() && RiverHalf.IsValidIndex(River) && K < RiverHalf[River].Num(); ++K)
			{
				Box += RiverPaths[River][K];
			}
			TroopRiverBoxes.Add(Box);
		}
	}
	struct FWater
	{
		FVector2D From, Along;
		double Whole, HalfFrom, HalfTo;
	};
	TArray<FWater, TInlineAllocator<48>> Waters;
	const FVector2D Middle = WorldToMap(Plan.Foot);
	const double Span = Plan.Army.Reach * Plan.Metre * Plan.Most / UnitScale + 3.0;
	for (int32 River = 0; River < RiverPaths.Num(); ++River)
	{
		if (!TroopRiverBoxes[River].bIsValid || !TroopRiverBoxes[River].ExpandBy(Span).IsInside(Middle))
		{
			continue;
		}
		const TArray<FVector2D>& Path = RiverPaths[River];
		for (int32 K = 1; K < Path.Num() && K < RiverHalf[River].Num(); ++K)
		{
			if (FVector2D::DistSquared(Path[K], Middle) < FMath::Square(Span + 4.0))
			{
				const FVector2D Along = Path[K] - Path[K - 1];
				Waters.Add({ Path[K - 1], Along, FMath::Max(Along.SizeSquared(), 1.0e-9), RiverHalf[River][K - 1], RiverHalf[River][K] });
			}
		}
	}
	if (Waters.Num() == 0)
	{
		return;
	}
	const double ToMap = Plan.Metre / UnitScale;
	auto Dry = [&](const FThing& One, double X, double Y)
	{
		for (const double Growth : { 1.0, 0.5 * (1.0 + Plan.Most), Plan.Most })
		{
			const FVector2D Place = WorldToMap(Plan.Flat(X, Y, Growth));
			const double Room = (0.25 + 0.55 * ReachOf(One.What) * One.Size) * ToMap * Growth;
			for (const FWater& Water : Waters)
			{
				const double Share = FMath::Clamp(FVector2D::DotProduct(Place - Water.From, Water.Along) / Water.Whole, 0.0, 1.0);
				if (FVector2D::DistSquared(Place, Water.From + Water.Along * Share) < FMath::Square(FMath::Lerp(Water.HalfFrom, Water.HalfTo, Share) + Room))
				{
					return false;
				}
			}
		}
		return true;
	};
	std::vector<FThing>& Things = Plan.Army.Things;
	for (size_t K = 0; K < Things.size(); ++K)
	{
		FThing& One = Things[K];
		if (Dry(One, One.X, One.Y))
		{
			continue;
		}
		// (a little further each time, all round, until it is dry there and nobody stands there)
		bool bMoved = false;
		for (double Out = 0.8; Out < 9.0 && !bMoved; Out += 0.8)
		{
			for (int32 Round = 0; Round < 12 && !bMoved; ++Round)
			{
				const double Way = (Round + 0.5 * Throw(Plan.Seed, static_cast<uint32>(K))) * UE_DOUBLE_TWO_PI / 12.0;
				const double X = One.X + Out * FMath::Cos(Way), Y = One.Y + Out * FMath::Sin(Way);
				if (std::hypot(X, Y) > Plan.Army.Reach + 1.0 || !Dry(One, X, Y))
				{
					continue;
				}
				bool bFree = true;
				for (size_t Other = 0; Other < Things.size() && bFree; ++Other)
				{
					bFree = Other == K || std::hypot(X - Things[Other].X, Y - Things[Other].Y) > 0.75 * (ReachOf(One.What) * One.Size + ReachOf(Things[Other].What) * Things[Other].Size);
				}
				if (bFree)
				{
					One.X = X;
					One.Y = Y;
					bMoved = true;
				}
			}
		}
		if (!bMoved && Things.size() > 3)
		{
			Things.erase(Things.begin() + static_cast<std::ptrdiff_t>(K)); // (no room for it on this side of the water)
			--K;
		}
	}
}

void ACampaignMapActor::StandThings(const FTheaterTroopPlan& Plan, double Growth, bool bFine, FMiniatureMesh& Into) const
{
	using namespace TheaterMapArmies;
	const double Metre = Plan.Metre * Growth;
	auto OnGround = [this, &Plan, Growth](double X, double Y)
	{
		const FVector2D Place = WorldToMap(Plan.Flat(X, Y, Growth));
		return SurfacePoint(Place.X, Place.Y, 0.0) - Plan.Foot;
	};
	uint32 Which = 0;
	for (const FThing& One : Plan.Army.Things)
	{
		const uint32 Seed = Plan.Seed * 31u + Which++;
		FVector At = OnGround(One.X, One.Y);
		const FVector2D Place = WorldToMap(Plan.Foot + At);
		if (GroundAt(Place.X, Place.Y) <= 0.0f || (Growth <= 1.0 && !IsInField(Place)))
		{
			continue; // (where the land is too narrow for all of them nobody stands in the sea, nor in the houses of a town that fills its island: there the flag stands alone)
		}
		FVector Up = FVector::UpVector;
		if (Rolls(One.What) || One.What == EWhat::Gun || One.What == EWhat::Pontoon)
		{
			// What rolls lies on the slope under it.
			const double Half = 0.6 * ReachOf(One.What) * One.Size;
			const FVector Fore = OnGround(One.X + Half, One.Y), Aft = OnGround(One.X - Half, One.Y), Far = OnGround(One.X, One.Y + 0.6 * Half), Near = OnGround(One.X, One.Y - 0.6 * Half);
			Up = FVector::CrossProduct(Fore - Aft, Far - Near).GetSafeNormal();
			Up = Up.IsNearlyZero() ? FVector::UpVector : Up.Z < 0.0 ? -Up : Up;
			At.Z = (At.Z + Fore.Z + Aft.Z + Far.Z + Near.Z) / 5.0;
		}
		const double Turned = FMath::DegreesToRadians(Plan.Bearing + One.Turn);
		Stamp(Into, TroopModel(static_cast<int32>(One.What), Plan.Tag, Plan.bOnSnow, bFine), At, FVector(FMath::Cos(Turned), FMath::Sin(Turned), 0.0), Up, Metre * One.Size, One.What, Seed);
	}
}

FVector ACampaignMapActor::DressTroops(const FTheaterTroopPlan& Plan, double Growth, bool bFine, FMiniatureMesh& Into) const
{
	// What says how the army does, on the ground behind its flanks: the lorry of its supply column with its dump, or the
	// last crates lying empty; the tents of men at rest, and their fire. Each where the ground is open; straight behind is
	// left to its guns.
	using namespace TheaterMapArmies;
	const double Metre = Plan.Metre * Growth, Out = Plan.Army.Reach + (Plan.bPitched ? 1.5 : 2.9);
	const int32 Home = Data.FindRegionAt(WorldToMap(Plan.Foot).X, WorldToMap(Plan.Foot).Y);
	auto OnGround = [this, &Plan, Growth](double X, double Y)
	{
		const FVector2D Place = WorldToMap(Plan.Flat(X, Y, Growth));
		return SurfacePoint(Place.X, Place.Y, 0.0) - Plan.Foot;
	};
	TArray<double, TInlineAllocator<2>> Taken;
	auto Seat = [&](double& OutRound)
	{
		for (const double Try : { 128.0, -128.0, 100.0, -100.0, 148.0, -148.0, 75.0, -75.0 })
		{
			const double Round = FMath::DegreesToRadians(Try);
			const FVector2D Place = WorldToMap(Plan.Flat(Out * FMath::Cos(Round), Out * FMath::Sin(Round), Growth));
			const int32 Under = Data.FindRegionAt(Place.X, Place.Y);
			const bool bFree = GroundAt(Place.X, Place.Y) > 0.0f && Data.Regions.IsValidIndex(Under) && !Taken.Contains(Try)
				&& FVector2D::DistSquared(Place, Data.Regions[Under].Center) > FMath::Square(TownRadius(Under) + 1.0)
				&& (!Data.Regions.IsValidIndex(Home) || FVector2D::DistSquared(Place, Data.Regions[Home].Center) > FMath::Square(TownRadius(Home) + 1.0));
			if (bFree)
			{
				Taken.Add(Try);
				OutRound = Round;
				return true;
			}
		}
		return false;
	};
	double Round = 0.0;
	if ((Plan.bSupplied || Plan.bCutOff) && Seat(Round))
	{
		const double X = Out * FMath::Cos(Round), Y = Out * FMath::Sin(Round);
		const FLinearColor Crate = TroopHex(TEXT("5E4C33")), CrateDark = TroopHex(TEXT("4C3D29")), Drum = TroopHex(TEXT("3E4839"));
		if (Plan.bSupplied)
		{
			const double Turned = FMath::DegreesToRadians(Plan.Bearing + 22.0);
			Stamp(Into, TroopModel(SupplyLorry, Plan.Tag, Plan.bOnSnow, bFine), OnGround(X, Y), FVector(FMath::Cos(Turned), FMath::Sin(Turned), 0.0), FVector::UpVector, Metre, EWhat::Carrier, Plan.Seed + 77u);
		}
		static const double Dump[6][4] = { { -2.6, 1.9, 0.0, 20.0 }, { -3.7, 2.2, 0.0, -10.0 }, { -3.1, 2.1, 0.62, 35.0 }, { -2.5, 3.1, 0.0, 5.0 }, { -3.9, 3.3, 0.0, 48.0 }, { -1.5, 2.6, 0.0, -28.0 } };
		for (int32 K = 0; K < 6; ++K)
		{
			if (Plan.bCutOff && K % 2 == 0)
			{
				continue; // (three of them, thrown about)
			}
			Into.Box(OnGround(X + Dump[K][0], Y + Dump[K][1]) + FVector(0.0, 0.0, (Plan.bCutOff ? 0.31 : Dump[K][2] + 0.31) * Metre), FVector(1.1, 0.72, 0.62) * Metre, K % 2 == 0 ? Crate : CrateDark, Plan.Bearing + Dump[K][3], Plan.bCutOff ? 32.0 : 0.0);
		}
		for (int32 K = 0; Plan.bSupplied && K < 3; ++K)
		{
			Into.Pillar(OnGround(X + 1.4 + 0.75 * K, Y + 2.3 + 0.15 * (K % 2)), 0.32 * Metre, 0.32 * Metre, 0.9 * Metre, Drum, 7);
		}
	}
	FVector Fire = FVector::ZeroVector;
	if (Plan.bFire && Seat(Round))
	{
		const double X = Out * FMath::Cos(Round), Y = Out * FMath::Sin(Round);
		const FLinearColor Log = TroopHex(TEXT("33271C")), Flame = TroopHex(TEXT("FF8A2A")), Ember = TroopHex(TEXT("FFD060")), TentEnds = TroopHex(TEXT("3D4029"));
		const FLinearColor TentCloth[3] = { TroopHex(TEXT("4C4E32")), TroopHex(TEXT("464A2E")), TroopHex(TEXT("525136")) };
		const FVector Hearth = OnGround(X, Y);
		for (int32 K = 0; K < 3; ++K)
		{
			const double A = K * 2.094;
			const FVector Way(FMath::Cos(A), FMath::Sin(A), 0.0);
			Into.Rod(Hearth + Way * (0.62 * Metre), Hearth - Way * (0.3 * Metre) + FVector(0.0, 0.0, 0.34 * Metre), 0.1 * Metre, Log, 4);
		}
		Into.Pillar(Hearth + FVector(0.0, 0.0, 0.1 * Metre), 0.36 * Metre, 0.0, 1.0 * Metre, Flame, 6);
		Into.Pillar(Hearth + FVector(-0.05 * Metre, 0.0, 0.1 * Metre), 0.2 * Metre, 0.0, 0.62 * Metre, Ember, 5);
		Fire = (Hearth + FVector(0.0, 0.0, 0.8 * Metre)) / Growth;
		if (Plan.bTents)
		{
			// (three ridge tents behind the fire, each a little out of its place)
			for (int32 K = 0; K < 3; ++K)
			{
				const double Luck = Throw(Plan.Seed, 900u + static_cast<uint32>(K));
				Into.House(OnGround(X - 3.6 - 0.8 * Luck, Y + (K - 1) * 3.4 + 0.5 * Luck), 4.2 * Metre, 2.7 * Metre, 0.25 * Metre, 1.9 * Metre, TentEnds, TentCloth[K], Plan.Bearing + (Luck - 0.5) * 18.0);
			}
		}
	}
	return Fire;
}

void ACampaignMapActor::StandGun(const AArmyPiece* Piece, const FVector2D& Place, double Bearing, double Metre, int32 Crew, uint32 Seed, FMiniatureMesh& Into) const
{
	using namespace TheaterMapArmies;
	const double Turned = FMath::DegreesToRadians(Bearing);
	const FVector Front(FMath::Cos(Turned), FMath::Sin(Turned), 0.0), Right(-Front.Y, Front.X, 0.0);
	const FVector Foot = SurfacePoint(Place.X, Place.Y, 0.0);
	auto OnGround = [&](double X, double Y)
	{
		const FVector2D Under = WorldToMap(Foot + (Front * X + Right * Y) * Metre);
		return SurfacePoint(Under.X, Under.Y, 0.0);
	};
	const FString& Tag = Piece->GetNationTag();
	const FVector Fore = OnGround(1.6, 0.0), Aft = OnGround(-1.6, 0.0);
	const FVector Slope = (Fore - Aft).GetSafeNormal(); // (it lies on the ground fore and aft)
	FVector Up = FVector::CrossProduct(Slope, Right).GetSafeNormal();
	Up = Up.IsNearlyZero() ? FVector::UpVector : Up.Z < 0.0 ? -Up : Up;
	Stamp(Into, TroopModel(static_cast<int32>(EWhat::Gun), Tag, Piece->IsOnSnow(), false), Foot, Front, Up, Metre, EWhat::Gun, Seed * 31u);
	static const double Posts[4][3] = { { -0.9, 1.25, 8.0 }, { -1.7, -1.3, -14.0 }, { -3.1, 0.9, 24.0 }, { -4.0, -0.7, -6.0 } }; // (behind the shield, one either side; one with the next round)
	for (int32 K = 0; K < FMath::Min(Crew, 4); ++K)
	{
		const double Looks = FMath::DegreesToRadians(Bearing + Posts[K][2]);
		Stamp(Into, TroopModel(static_cast<int32>(EWhat::Rifleman), Tag, Piece->IsOnSnow(), false), OnGround(Posts[K][0], Posts[K][1]), FVector(FMath::Cos(Looks), FMath::Sin(Looks), 0.0), FVector::UpVector, Metre, EWhat::Rifleman, Seed * 31u + 1u + static_cast<uint32>(K));
	}
}

void ACampaignMapActor::StandLorry(const AArmyPiece* Piece, const FVector2D& Place, double Bearing, double Metre, uint32 Seed, FMiniatureMesh& Into) const
{
	const double Turned = FMath::DegreesToRadians(Bearing);
	Stamp(Into, TroopModel(SupplyLorry, Piece->GetNationTag(), Piece->IsOnSnow(), false), SurfacePoint(Place.X, Place.Y, 0.0), FVector(FMath::Cos(Turned), FMath::Sin(Turned), 0.0), FVector::UpVector, Metre, TheaterMapArmies::EWhat::Carrier, Seed);
}

void ACampaignMapActor::LayTroops(AArmyPiece* Piece, bool bFine)
{
	using namespace TheaterMapArmies;
	THEATER_SPEED_SCOPE(LayTroops);
	FTheaterTroopPlan Plan;
	PlanTroops(Piece, Plan);
	if (bFine)
	{
		FMiniatureMesh Near;
		StandThings(Plan, 1.0, true, Near);
		DressTroops(Plan, 1.0, true, Near);
		Piece->LayFineTroops(Near, PieceMaterial);
		return;
	}
	FMiniatureMesh Standing, Ground, Ring;
	StandThings(Plan, Plan.Most, false, Standing);
	AArmyPiece::FTroopsLaid Laid;
	Laid.Made = Plan.Made;
	Laid.Foot = Plan.Foot;
	Laid.Bearing = Plan.Bearing;
	Laid.Most = Plan.Most;
	Laid.Ground = Plan.Ground;
	Laid.Fire = DressTroops(Plan, Plan.Most, false, Standing);
	const double Metre = Plan.Metre * Plan.Most;
	const bool bSand = Data.Regions.IsValidIndex(Piece->GetRegionId()) && Data.Regions[Piece->GetRegionId()].Terrain == TEXT("desert");

	// The ground they stand on: trodden in a ragged patch, dry on its high places and mud in its low ones, with the ruts of what
	// rolled in over it. It is darker than the fields round it, so that khaki shows on it.
	{
		const FLinearColor Dry = bSand ? FLinearColor(FColor(146, 120, 84)) : FLinearColor(FColor(94, 75, 52)), Wet = bSand ? FLinearColor(FColor(100, 81, 56)) : FLinearColor(FColor(55, 44, 32));
		const FLinearColor Cut = bSand ? FLinearColor(FColor(84, 68, 47)) : FLinearColor(FColor(40, 32, 24));
		const double Step = 1.0;
		const int32 Half = FMath::CeilToInt32((Plan.Army.Reach + 2.5) / Step), Across = 2 * Half + 1;
		TArray<int32> Laying;
		TArray<double> Muches;
		Laying.Init(INDEX_NONE, Across * Across);
		Muches.Init(0.0, Across * Across);
		auto Corner = [&](int32 I, int32 J) { return (J + Half) * Across + I + Half; };
		for (int32 J = -Half; J <= Half; ++J)
		{
			for (int32 I = -Half; I <= Half; ++I)
			{
				const FVector2D Place = WorldToMap(Plan.Flat(I * Step, J * Step, Plan.Most));
				Muches[Corner(I, J)] = GroundAt(Place.X, Place.Y) > 0.0f && (Plan.Most > 1.0 || IsInField(Place)) ? Trodden(Plan.Army, I * Step, J * Step, Plan.Seed) : 0.0;
			}
		}
		auto PointOf = [&](int32 I, int32 J)
		{
			int32& Known = Laying[Corner(I, J)];
			if (Known == INDEX_NONE)
			{
				const FVector2D Place = WorldToMap(Plan.Flat(I * Step, J * Step, Plan.Most));
				Known = TroopSoilPoint(Ground, SurfacePoint(Place.X, Place.Y, 0.07) - Plan.Foot, FMath::Lerp(Dry, Wet, static_cast<float>(Mud(I * Step, J * Step, Plan.Seed))), Muches[Corner(I, J)]);
			}
			return Known;
		};
		for (int32 J = -Half; J < Half; ++J)
		{
			for (int32 I = -Half; I < Half; ++I)
			{
				if (Muches[Corner(I, J)] + Muches[Corner(I + 1, J)] + Muches[Corner(I, J + 1)] + Muches[Corner(I + 1, J + 1)] < 0.02)
				{
					continue;
				}
				const int32 A = PointOf(I, J), B = PointOf(I + 1, J), C = PointOf(I, J + 1), D = PointOf(I + 1, J + 1);
				Ground.Face(A, B, C, FVector::UpVector);
				Ground.Face(B, D, C, FVector::UpVector);
			}
		}
		for (const FRut& Rut : Plan.Army.Ruts)
		{
			const int32 Count = static_cast<int32>(Rut.Line.size());
			for (const double Side : { -1.0, 1.0 })
			{
				int32 Before[4] = { INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE };
				for (int32 K = 0; K < Count; ++K)
				{
					const std::array<double, 2>& Here = Rut.Line[static_cast<size_t>(K)];
					const std::array<double, 2>& From = Rut.Line[static_cast<size_t>(FMath::Max(K - 1, 0))];
					const std::array<double, 2>& To = Rut.Line[static_cast<size_t>(FMath::Min(K + 1, Count - 1))];
					const double DX = To[0] - From[0], DY = To[1] - From[1], Long = FMath::Max(std::hypot(DX, DY), 1e-6);
					const double Fade = 0.62 * (1.0 - Ease(0.35, 1.0, static_cast<double>(K) / FMath::Max(Count - 1, 1)));
					int32 Row[4];
					for (int32 Lane = 0; Lane < 4; ++Lane)
					{
						const double Off = Side * 0.5 * Rut.Gauge + (Lane - 1.5) * 0.3;
						const FVector2D Place = WorldToMap(Plan.Flat(Here[0] - DY / Long * Off, Here[1] + DX / Long * Off, Plan.Most));
						Row[Lane] = TroopSoilPoint(Ground, SurfacePoint(Place.X, Place.Y, 0.09) - Plan.Foot, Cut, (Lane == 1 || Lane == 2) && GroundAt(Place.X, Place.Y) > 0.0f ? Fade : 0.0);
						if (K > 0 && Lane > 0)
						{
							Ground.Face(Before[Lane - 1], Before[Lane], Row[Lane - 1], FVector::UpVector);
							Ground.Face(Before[Lane], Row[Lane], Row[Lane - 1], FVector::UpVector);
						}
					}
					for (int32 Lane = 0; Lane < 4; ++Lane)
					{
						Before[Lane] = Row[Lane];
					}
				}
			}
		}
	}
	// The bright line round them, for an army that is pointed at or picked: it lies on the ground.
	{
		const int32 Parts = 72;
		const double Inner = Plan.Army.Reach + 0.9, Outer = Inner + 4.5 / Metre;
		int32 Before[2] = { INDEX_NONE, INDEX_NONE };
		for (int32 K = 0; K <= Parts; ++K)
		{
			const double Round = K * UE_DOUBLE_TWO_PI / Parts;
			int32 Row[2];
			for (int32 Edge = 0; Edge < 2; ++Edge)
			{
				const double Out = Edge == 0 ? Inner : Outer;
				const FVector2D Place = WorldToMap(Plan.Flat(Out * FMath::Cos(Round), Out * FMath::Sin(Round), Plan.Most));
				Row[Edge] = Ring.Add(SurfacePointOver(Place.X, Place.Y, 0.25) - Plan.Foot, FVector::UpVector, FColor::White);
			}
			if (K > 0)
			{
				Ring.Face(Before[0], Before[1], Row[0], FVector::UpVector);
				Ring.Face(Before[1], Row[1], Row[0], FVector::UpVector);
			}
			Before[0] = Row[0];
			Before[1] = Row[1];
		}
	}
	Piece->LayTroops(Laid, Standing, Ground, Ring, PieceMaterial, GunEarthInk ? static_cast<UMaterialInterface*>(GunEarthInk) : static_cast<UMaterialInterface*>(HighlightMaterial),
		GetSolidMaterial(FLinearColor(FColor::FromHex(TEXT("FFD27A"))), 0.4f, 0.0f, 2.5f));
}

double ACampaignMapActor::ArmyClearing(int32 Which)
{
	// (the first place of each province is where its one army stands, drawn half as large again from the usual height)
	return AArmyPiece::InTheField() && Which == 0 ? 10.0 : 7.8;
}

void ACampaignMapActor::BuildTroops()
{
	if (!AArmyPiece::InTheField() || !Data.IsLoaded())
	{
		return;
	}
	THEATER_SPEED_SCOPE(BuildTroops);
	// What each army's troops are to be laid from now; those for which that has changed are laid again by KeepTroops.
	bool bNone = true;
	for (AArmyPiece* Piece : Pieces)
	{
		if (Piece && Piece->StandsInField() && Data.Regions.IsValidIndex(Piece->GetRegionId()))
		{
			FTheaterTroopPlan Plan;
			PlanTroops(Piece, Plan);
			bNone &= !Piece->HasTroops();
			Piece->WantTroops(Plan.Made, Plan.Army.Reach * Plan.Metre, Plan.Most);
		}
		else if (Piece)
		{
			Piece->DropTroops();
			Piece->WantTroops(FString());
		}
	}
	// (As a war is laid out there is time for those in sight; later no more than a frame can spare at once.)
	KeepTroops(LastAskedDistance, LastAskedFocus, bNone ? 0.16 : 0.012);
}

void ACampaignMapActor::KeepTroops(double CameraDistance, const FVector& CameraFocus, double Seconds)
{
	if (!AArmyPiece::InTheField())
	{
		return;
	}
	const UWorld* World = GetWorld();
	const double Clock = World ? World->GetTimeSeconds() : 0.0;
	const double Sight = FMath::Square(CameraDistance * 1.7 + 900.0), Close = FMath::Square(CameraDistance * 0.9 + 200.0);
	const bool bFineSeen = CameraDistance < TheaterMapArmies::FineUnder;
	const bool bFineGround = Data.bWorld && CameraDistance < FineSheetsBelow;
	struct FDue
	{
		AArmyPiece* Piece;
		double Far;
		bool bFine;
	};
	TArray<FDue> Due;
	for (AArmyPiece* Piece : Pieces)
	{
		if (!Piece || !Piece->StandsInField())
		{
			continue;
		}
		const double Far = FVector::DistSquared2D(Piece->GetActorLocation(), CameraFocus);
		Piece->StandTroops(CameraDistance, Far < Sight);
		if (CameraDistance > 1.3 * TheaterMapArmies::FineUnder)
		{
			Piece->DropFineTroops();
		}
		if (Piece->IsHidden())
		{
			continue; // (folded away behind another's flag: laid when it is fanned out)
		}
		if (bFineGround && Far < Sight && Piece->HasTroops() && !Piece->AreTroopsStale() && !Piece->AreTroopsWalking())
		{
			const FVector2D Stands = WorldToMap(Piece->GetRestLocation());
			if (FMath::Abs(GroundOfTroops(Stands) - Piece->GetTroops().Ground) > 2.0)
			{
				// (the finer ground has come up under them, or gone: they and their flag stand on what is there now)
				Piece->SetRestLocation(SurfacePoint(Stands.X, Stands.Y, 0.0));
				FTheaterTroopPlan Plan;
				PlanTroops(Piece, Plan);
				Piece->WantTroops(Plan.Made, Plan.Army.Reach * Plan.Metre, Plan.Most);
			}
		}
		if (Piece->AreTroopsStale())
		{
			if (Clock >= Piece->TroopsHeldTill())
			{
				Due.Add(FDue{ Piece, Far, false });
			}
		}
		else if (bFineSeen && Far < Close && !Piece->HasFineTroops() && !Piece->AreTroopsWalking())
		{
			Due.Add(FDue{ Piece, Far + Sight, true }); // (the finer ones after all that has none)
		}
	}
	for (int32 K = TroopsSent.Num() - 1; K >= 0; --K)
	{
		if (AArmyPiece* Sent = TroopsSent[K].Get())
		{
			Sent->StandTroops(CameraDistance, false); // (told how far the eye is: they march at the size of those who stand)
		}
		else
		{
			TroopsSent.RemoveAtSwap(K);
		}
	}
	bTroopsComing = false;
	if (Due.Num() == 0)
	{
		return;
	}
	Due.Sort([](const FDue& A, const FDue& B) { return A.Far < B.Far; });
	const double Until = FPlatformTime::Seconds() + Seconds;
	int32 Done = 0;
	for (; Done < Due.Num() && (Done == 0 || FPlatformTime::Seconds() < Until); ++Done)
	{
		LayTroops(Due[Done].Piece, Due[Done].bFine);
	}
	bTroopsComing = Done < Due.Num() && (Due[Done].bFine || Due[Done].Far < Sight);
}

bool ACampaignMapActor::MarchTroops(AArmyPiece* Piece, const TArray<FVector>& Corners, double FromBearing, bool bFlagToo, bool bThenGone)
{
	using namespace TheaterMapArmies;
	if (!Piece || !Piece->StandsInField() || Corners.Num() < 2 || !Data.Regions.IsValidIndex(Piece->GetRegionId()))
	{
		return false;
	}
	THEATER_SPEED_SCOPE(MarchTroops);
	Piece->StandTroops(LastAskedDistance, false); // (told how far the eye is)
	// The road: the short way round the world, its corners rounded, and laid on the ground.
	const double Round = Data.bFar && Data.WorldWidth > 0.0 ? Data.WorldWidth * UnitScale : 0.0;
	const double Sight = FMath::Square(LastAskedDistance * 1.3 + 600.0);
	const bool bInSight = LastAskedDistance < 12500.0
		&& (FVector::DistSquared2D(Corners[0], LastAskedFocus) < Sight || FVector::DistSquared2D(Corners.Last(), LastAskedFocus) < Sight);
	FTheaterTroopPlan Plan;
	PlanTroops(Piece, Plan);
	const double Grown = TheaterMapArmies::Grown(LastAskedDistance, Plan.Most);
	std::vector<TheaterArmyCarry::FSpot> Straight, Bent;
	for (const FVector& Corner : Corners)
	{
		double Along = Corner.Y;
		if (!Straight.empty())
		{
			const TheaterArmyCarry::FSpot Last = Straight.back();
			Along += Round > 0.0 ? FMath::RoundToDouble((Last.Y - Along) / Round) * Round : 0.0;
			if (bInSight)
			{
				// (nobody drives over the roofs of a town: its road goes round it, half a lorry clear of its walls)
				std::vector<FTownRing> Towns;
				const FVector2D A(Last.X, Last.Y), B(Corner.X, Along);
				for (const FCampaignRegion& Region : Data.Regions)
				{
					FVector Middle = MapToWorld(Region.Center.X, Region.Center.Y, 0.0f);
					Middle.Y += Round > 0.0 ? FMath::RoundToDouble((0.5 * (A.Y + B.Y) - Middle.Y) / Round) * Round : 0.0;
					const FVector2D Town(Middle.X, Middle.Y);
					const FVector2D Way = B - A;
					const double Share = FMath::Clamp(FVector2D::DotProduct(Town - A, Way) / FMath::Max(Way.SizeSquared(), 1e-6), 0.0, 1.0);
					const double Off = FVector2D::Distance(A + Way * Share, Town);
					if (Off < 40.0 * UnitScale && Off < TownRadius(Region.Id) * UnitScale + 1.8 * Plan.Metre * Grown)
					{
						Towns.push_back(FTownRing{ Town.X, Town.Y, TownRadius(Region.Id) * UnitScale + 1.8 * Plan.Metre * Grown });
					}
				}
				std::vector<std::array<double, 2>> Past;
				PastTowns({ A.X, A.Y }, { B.X, B.Y }, Towns, [this](double X, double Y)
				{
					const FVector2D Place = WorldToMap(FVector(X, Y, 0.0));
					return GroundAt(Place.X, Place.Y) <= 0.0f;
				}, Past);
				for (size_t K = 0; K + 1 < Past.size(); ++K)
				{
					Straight.push_back(TheaterArmyCarry::FSpot{ Past[K][0], Past[K][1], Corner.Z });
				}
			}
		}
		Straight.push_back(TheaterArmyCarry::FSpot{ Corner.X, Along, Corner.Z });
	}
	TheaterArmyCarry::Round(Straight, 0.9, 260.0, Bent);
	if (Bent.size() < 2)
	{
		return false;
	}
	double Whole = 0.0;
	for (size_t K = 1; K < Bent.size(); ++K)
	{
		Whole += std::hypot(Bent[K].X - Bent[K - 1].X, Bent[K].Y - Bent[K - 1].Y);
	}
	if (Whole < 1.0)
	{
		return false;
	}
	TSharedPtr<FTheaterTroopWalk> Walk = MakeShared<FTheaterTroopWalk>();
	const double Step = FMath::Max(14.0, Whole / 360.0);
	for (size_t K = 1; K < Bent.size(); ++K)
	{
		const double Leg = std::hypot(Bent[K].X - Bent[K - 1].X, Bent[K].Y - Bent[K - 1].Y);
		const int32 Steps = FMath::Max(1, FMath::CeilToInt32(Leg / Step));
		for (int32 S = K == 1 ? 0 : 1; S <= Steps; ++S)
		{
			const double Share = static_cast<double>(S) / Steps;
			const double X = Bent[K - 1].X + (Bent[K].X - Bent[K - 1].X) * Share, Y = Bent[K - 1].Y + (Bent[K].Y - Bent[K - 1].Y) * Share;
			const FVector2D Place = WorldToMap(FVector(X, Y, 0.0));
			Walk->Road.Add(X, Y, SurfacePoint(Place.X, Place.Y, 0.0).Z, GroundAt(Place.X, Place.Y) <= 0.0f);
		}
	}
	if (bThenGone)
	{
		Piece->WantTroops(FString(), Plan.Army.Reach * Plan.Metre, Plan.Most);
	}
	Walk->Lasts = MarchLasts(Walk->Road.Long());
	Walk->Metre = Plan.Metre;
	Walk->Most = Plan.Most;
	Walk->bFlagToo = bFlagToo;
	Walk->bThenGone = bThenGone;
	// Those whose road is in sight are seen on it, up to eight armies at once; the rest are where they went when the flag is.
	int32 Seen = 0;
	for (const AArmyPiece* Other : Pieces)
	{
		Seen += Other && Other != Piece && Other->HasWalkers() ? 1 : 0;
	}
	TArray<TObjectPtr<UProceduralMeshComponent>> Walkers;
	if (bInSight && Seen < 8)
	{
		const double Long = Walk->Road.Long(), FromTurn = FMath::DegreesToRadians(FromBearing), ToTurn = FMath::DegreesToRadians(Plan.Bearing);
		const std::array<double, 2> Sets = Walk->Road.Way(0.0, 60.0), Comes = Walk->Road.Way(Long, 60.0);
		double Column = 0.0;
		const std::vector<FFile> Files = TheaterMapArmies::Column(Plan.Army, &Column, FMath::Cos(FromTurn) * Sets[0] + FMath::Sin(FromTurn) * Sets[1], FMath::Cos(FromTurn) * Sets[1] - FMath::Sin(FromTurn) * Sets[0]);
		Walk->bFile = FallsIn(Long, Column * Plan.Metre * Grown);
		const std::vector<size_t> Takes = Walk->bFile ? Berths(Plan.Army, Files, FMath::Cos(ToTurn) * Comes[0] + FMath::Sin(ToTurn) * Comes[1], FMath::Cos(ToTurn) * Comes[1] - FMath::Sin(ToTurn) * Comes[0]) : std::vector<size_t>();
		const bool bFine = LastAskedDistance < FineUnder;
		const FVector FromFoot(Walk->Road.At.front()[0], Walk->Road.At.front()[1], Walk->Road.At.front()[2]);
		const FVector ToFoot(Walk->Road.At.back()[0], Walk->Road.At.back()[1], Walk->Road.At.back()[2]);
		for (size_t K = 0; K < Files.size(); ++K)
		{
			const FThing& One = Plan.Army.Things[K];
			if (!Files[K].bGoes)
			{
				continue;
			}
			const size_t Berth = Walk->bFile ? Takes[K] : K;
			const FThing& There = Plan.Army.Things[Berth];
			FMarcher Marcher;
			auto Beside = [&](const FThing& Thing, const FVector& Foot, double Turn, double* Out)
			{
				Out[0] = (FMath::Cos(Turn) * Thing.X - FMath::Sin(Turn) * Thing.Y) * Plan.Metre;
				Out[1] = (FMath::Sin(Turn) * Thing.X + FMath::Cos(Turn) * Thing.Y) * Plan.Metre;
				const FVector2D Place = WorldToMap(FVector(Foot.X + Out[0], Foot.Y + Out[1], 0.0));
				Out[2] = SurfacePoint(Place.X, Place.Y, 0.0).Z - Foot.Z;
			};
			Beside(One, FromFoot, FromTurn, Marcher.From);
			Beside(There, ToFoot, ToTurn, Marcher.To);
			Marcher.FromTurn = FromTurn + FMath::DegreesToRadians(One.Turn);
			Marcher.ToTurn = ToTurn + FMath::DegreesToRadians(There.Turn);
			Marcher.bFile = Walk->bFile;
			Marcher.Wheel = std::remainder(ToTurn - FromTurn, 6.283185307179586);
			Marcher.Late = Column > 0.0 ? Files[K].Back / Column : 0.0;
			Marcher.Aside = Files[K].Aside * Plan.Metre;
			FMiniatureMesh Alone;
			Stamp(Alone, TroopModel(static_cast<int32>(One.What), Plan.Tag, Plan.bOnSnow, bFine), FVector::ZeroVector, -FVector::ForwardVector, FVector::UpVector, There.Size, One.What, Plan.Seed * 31u + static_cast<uint32>(Berth)); // (as the one that will stand there)
			if (Alone.Triangles.Num() == 0)
			{
				continue;
			}
			UProceduralMeshComponent* Walker = Piece->StandInWorld(TEXT("Walker"), Piece->bCastsShadows);
			Walker->CreateMeshSection(0, Alone.Vertices, Alone.Triangles, Alone.Normals, TArray<FVector2D>(), Alone.Colors, TArray<FProcMeshTangent>(), false);
			Walker->SetMaterial(0, PieceMaterial);
			Walkers.Add(Walker);
			Walk->Marchers.push_back(Marcher);
			Walk->Leans.Add(Rolls(One.What) || One.What == EWhat::Gun || One.What == EWhat::Pontoon || One.What == EWhat::Rider);
			Walk->Raises.Add(Rolls(One.What));
		}
	}
	if (!bFlagToo && Walkers.Num() == 0)
	{
		return false; // (nobody to see and no flag to wait for)
	}
	Piece->WalkTroops(Walk, MoveTemp(Walkers));
	return true;
}

// ---- What the fights seen on the map (tc.Map.TrueFight; Campaign/CampaignFights.cpp) are lent of all this.

bool ACampaignMapActor::LendTroops(const AArmyPiece* Piece, const TArray<int32>& Corps, FTroopsLent& Out) const
{
	if (!Piece || !Piece->StandsInField() || !Data.Regions.IsValidIndex(Piece->GetRegionId()))
	{
		return false;
	}
	FTheaterTroopPlan Plan;
	PlanTroops(Piece, Plan);
	Out.Tag = Plan.Tag;
	Out.bOnSnow = Plan.bOnSnow;
	Out.Metre = Plan.Metre;
	Out.Most = Plan.Most;
	Out.Bearing = Plan.Bearing;
	Out.Seed = Plan.Seed;
	Out.bWhole = true;
	std::vector<TheaterMapArmies::ECorps> Kinds;
	for (const FViewCorps& Unit : Piece->GetCorps())
	{
		if (Corps.Num() == 0 || Corps.Contains(Unit.Id))
		{
			Kinds.push_back(CorpsOf(Unit));
		}
		else
		{
			Out.bWhole = false;
		}
	}
	// (all of them: as they stand. Some of them: those are told off in front of the rest.)
	Out.Army = Out.bWhole ? Plan.Army : TheaterMapArmies::Muster(Kinds, Plan.Seed + 5u);
	return !Kinds.empty();
}

bool ACampaignMapActor::LendCamp(const AArmyPiece* Piece, bool bFine, FMiniatureMesh& Into, FVector& OutFoot, double& OutMost) const
{
	if (!Piece || !Piece->StandsInField() || !Data.Regions.IsValidIndex(Piece->GetRegionId()))
	{
		return false;
	}
	FTheaterTroopPlan Plan;
	PlanTroops(Piece, Plan);
	DressTroops(Plan, 1.0, bFine, Into);
	OutFoot = Plan.Foot;
	OutMost = Plan.Most;
	return Into.Triangles.Num() > 0;
}

void ACampaignMapActor::MusterTroops(const TArray<FBattleUnit>& Units, double Metre, uint32 Seed, FTroopsLent& Out) const
{
	std::vector<TheaterMapArmies::ECorps> Kinds;
	for (const FBattleUnit& Unit : Units)
	{
		if (Kinds.size() < 6)
		{
			FViewCorps Like;
			Like.Kind = Unit.Kind;
			Kinds.push_back(CorpsOf(Like));
		}
	}
	if (Kinds.empty())
	{
		Kinds.push_back(TheaterMapArmies::ECorps::Foot); // (a town's own guard)
	}
	Out.Tag = Units.Num() > 0 ? Units[0].Nation : FString(TEXT("ger"));
	Out.Army = TheaterMapArmies::Muster(Kinds, Seed);
	Out.Metre = TheaterMapArmies::MetreFor(Out.Army, Metre, 72.0);
	Out.Most = 1.25;
	Out.Seed = Seed;
	Out.bWhole = true;
}

void ACampaignMapActor::StampTrooper(TheaterMapArmies::EWhat What, const FString& Tag, bool bOnSnow, bool bFine, double Size, uint32 Seed, FMiniatureMesh& Into) const
{
	Stamp(Into, TroopModel(static_cast<int32>(What), Tag, bOnSnow, bFine), FVector::ZeroVector, -FVector::ForwardVector, FVector::UpVector, Size, What, Seed);
}
