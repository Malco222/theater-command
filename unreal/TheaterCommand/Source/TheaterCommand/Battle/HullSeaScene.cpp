#include "Battle/HullSeaScene.h"

#include "Battle/AirStage.h"
#include "Battle/FleetSea.h"
#include "Battle/ShipLooks.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

namespace HullSeaParts
{
	/** [EST] Waves shorter than this do not move a ship, nor show against her side from where the camera stands (metres). */
	static constexpr double LeastWave = 7.0;
}

double FHullSeaScene::FRealWater::At(double X, double Y) const
{
	return Sheet->WavesAt(X, Y, HullSeaParts::LeastWave);
}

bool FHullSeaScene::FRealWater::Shown() const
{
	return Sheet && Sheet->IsShown();
}

double FHullSeaScene::FRealWater::Significant() const
{
	return Sheet->Significant();
}

FHullSeaScene::~FHullSeaScene()
{
	End();
}

void FHullSeaScene::Begin(const FRoom& In)
{
	End();
	Room = In;
	Real.Sheet = Room.Real;
	Riders.Begin(Room.Wind, Room.Toward, Room.Seed, Room.Real ? &Real : nullptr);
	bOn = true;
}

void FHullSeaScene::End()
{
	for (FSheet& One : Sheets)
	{
		if (One.Mesh.IsValid())
		{
			One.Mesh->DestroyComponent();
		}
		One = FSheet();
	}
	Riders.End();
	Real.Sheet = nullptr;
	Plates.Reset();
	DrawSeconds = 0.0;
	Frames = Drawn = 0;
	bOn = false;
}

void FHullSeaScene::Shape(int32 Key, double Long, double Rake)
{
	Riders.Shape(Key, Long, Rake);
	Plates.Remove(Key);
}

void FHullSeaScene::Step(double Now, const FVector2D& EyeBoard, int32 LookAt)
{
	Eye = EyeBoard;
	Riders.Step(Now, EyeBoard.X, EyeBoard.Y, LookAt);
	++Frames;
}

void FHullSeaScene::Light(double Brightness, const FLinearColor& Sky, const FVector& ToSun)
{
	Room.Brightness = Brightness;
	Room.Sky = Sky;
	Room.ToSun = ToSun;
	for (FSheet& One : Sheets)
	{
		if (One.Ink.IsValid())
		{
			Dress(One);
		}
	}
}

void FHullSeaScene::Dress(FSheet& One)
{
	One.Ink->SetScalarParameterValue(TEXT("Brightness"), static_cast<float>(Room.Brightness * 1.15));
	One.Ink->SetVectorParameterValue(TEXT("Foam"), Room.White);
	One.Ink->SetVectorParameterValue(TEXT("SkyLight"), FLinearColor(Room.Sky.R, Room.Sky.G, Room.Sky.B, 1.0f));
	// (the water's own dark, as the foam's ink has it: ASeaBattle::OpenFoam)
	One.Ink->SetVectorParameterValue(TEXT("Deep"), FLinearColor(Room.Sky.R * 0.007f, Room.Sky.G * 0.018f, Room.Sky.B * 0.022f, 1.0f));
}

bool FHullSeaScene::MakeSheet(FSheet& One)
{
	if (One.Mesh.IsValid())
	{
		return true;
	}
	UMaterialInterface* Wash = Room.Owner && Room.Root ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_HullWash.M_HullWash")) : nullptr;
	if (!Wash)
	{
		return false;
	}
	One.Ink.Reset(UMaterialInstanceDynamic::Create(Wash, Room.Owner));
	One.Ink->SetTextureParameterValue(TEXT("Lace"), Room.Lace);
	Dress(One);
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Room.Owner, MakeUniqueObjectName(Room.Owner, UProceduralMeshComponent::StaticClass(), TEXT("HullWash")));
	Mesh->SetupAttachment(Room.Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->bUseAsyncCooking = false;
	Mesh->SetTranslucentSortPriority(Room.Order);
	Mesh->SetVisibility(false);
	Mesh->RegisterComponent();
	One.Mesh.Reset(Mesh);
	return true;
}

void FHullSeaScene::Hide(FSheet& One)
{
	One.Key = -1;
	if (One.Mesh.IsValid() && One.Mesh->IsVisible())
	{
		One.Mesh->SetVisibility(false);
	}
}

void FHullSeaScene::Draw()
{
	if (!bOn || !Room.Stage)
	{
		return;
	}
	const uint64 Began = FPlatformTime::Cycles64();
	const double U = Room.UnitsPerMetre;
	// Whose sheets are laid: the nearest ships', each keeping the sheet it has.
	TArray<int32, TInlineAllocator<SheetsMost>> Wanted;
	for (const int32 Key : Riders.Sided())
	{
		const HullSea::Ship* Her = Riders.Of(Key);
		if (Her && Her->Any() && Wanted.Num() < SheetsMost && FVector2D::Distance(Eye, FVector2D(Her->Now.X, Her->Now.Y)) < SheetsFar + 0.5 * Her->Now.Long)
		{
			Wanted.Add(Key);
		}
	}
	for (FSheet& One : Sheets)
	{
		if (One.Key >= 0 && !Wanted.Contains(One.Key))
		{
			Hide(One);
		}
	}
	for (const int32 Key : Wanted)
	{
		FSheet* One = nullptr;
		for (FSheet& Each : Sheets)
		{
			if (Each.Key == Key)
			{
				One = &Each;
				break;
			}
			if (!One && Each.Key < 0)
			{
				One = &Each;
			}
		}
		FShipLie Lie;
		const HullSea::Ship& Is = *Riders.Of(Key);
		if (!One || !Room.Stage->LieNow(Key, Lie) || !Lie.Decks || Lie.bBroken)
		{
			Riders.More(Key, HullSea::Ride());
			if (One)
			{
				Hide(*One);
			}
			continue;
		}
		// (what the stage added to her ride, for the water at her side in the next frame. Her model's +Y is her port side: a list
		// plus is a heel to port, a trim plus is down by the bow)
		const HullSea::Ride Told = Riders.Told(Key);
		HullSea::Ride More;
		More.Heel = -FRotator::NormalizeAxis(Lie.Roll) - Told.Heel;
		More.Pitch = -FRotator::NormalizeAxis(Lie.Pitch) - Told.Pitch;
		More.Heave = (Lie.Base.Z - Lie.SeaZ) / U - Told.Heave;
		Riders.More(Key, More);
		HullWash::Shape* On = Plates.Find(Key);
		if (!On)
		{
			On = &Plates.Add(Key);
			HullWash::Take(*Lie.Decks, Is.Stem, Is.Waterline, *On);
		}
		const FTransform Hull = FTransform(FRotator(Lie.Pitch, Lie.Yaw, Lie.Roll), Lie.Base) * Lie.World;
		const FVector Sun = Hull.InverseTransformVectorNoScale(Room.ToSun);
		HullWash::Lay(Is, *On, { -Sun.X, -Sun.Y, Sun.Z }, Laid);
		if (!Laid.bAny || !MakeSheet(*One))
		{
			Hide(*One);
			continue;
		}
		const int32 Many = static_cast<int32>(Laid.Points.size());
		V.SetNumUninitialized(Many);
		Flow.SetNumUninitialized(Many);
		Light.SetNumUninitialized(Many);
		Plate.SetNumUninitialized(Many);
		C.SetNumUninitialized(Many);
		auto Byte = [](float X) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(X * 255.0f), 0, 255)); };
		for (int32 K = 0; K < Many; ++K)
		{
			const HullWash::Point& P = Laid.Points[static_cast<size_t>(K)];
			V[K] = FVector(-P.Ahead, -P.Right, P.Up) * U;
			Flow[K] = FVector2D(P.Aft, P.FlowV);
			Light[K] = FVector2D(P.Sky, P.Lit);
			Plate[K] = FVector2D(P.HullV, 0.0);
			C[K] = FColor(Byte(P.White), Byte(P.Runs), Byte(P.Film), 255);
		}
		if (One->bMade)
		{
			One->Mesh->UpdateMeshSection(0, V, TArray<FVector>(), Flow, Light, Plate, TArray<FVector2D>(), C, TArray<FProcMeshTangent>());
		}
		else
		{
			TArray<FVector> N;
			N.Init(FVector::UpVector, Many);
			const std::vector<int32_t>& Order = HullWash::Order();
			TArray<int32> Index(Order.data(), static_cast<int32>(Order.size()));
			One->Mesh->CreateMeshSection(0, V, Index, N, Flow, Light, Plate, TArray<FVector2D>(), C, TArray<FProcMeshTangent>(), false);
			One->Mesh->SetMaterial(0, One->Ink.Get());
			One->bMade = true;
		}
		One->Ink->SetScalarParameterValue(TEXT("Ran"), Laid.Ran);
		One->Mesh->SetWorldTransform(Hull);
		One->Key = Key;
		if (!One->Mesh->IsVisible())
		{
			One->Mesh->SetVisibility(true);
		}
		++Drawn;
	}
	DrawSeconds += FPlatformTime::ToSeconds64(FPlatformTime::Cycles64() - Began);
}

void FHullSeaScene::Say() const
{
	if (bOn && Frames > 0)
	{
		UE_LOG(LogTheater, Display, TEXT("Hull sea: %d frames, on the game's thread %.3f ms each for the water on the ships' plating (%.1f sheets a frame)."),
			Frames, 1000.0 * DrawSeconds / Frames, static_cast<double>(Drawn) / Frames);
	}
}
