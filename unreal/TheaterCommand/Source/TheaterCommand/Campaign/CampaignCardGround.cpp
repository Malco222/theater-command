#include "Campaign/CampaignCardGround.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "TheaterCommand.h"
#include "Components/SceneCaptureComponent2D.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"

#include <vector>

/**
 * (Release 2; the Mac's pictures of 25 December 2026.) The first worn machines on the BUILD screen's cards came out right and
 * could hardly be seen: a dark Greek fighter, and every ship, on the studio's black, beside soldiers who have had a meadow and
 * a sky since 16 December. Here a tank, a lorry or a gun gets a muddy field under a low sky, an aircraft broken cloud over
 * hazy country, a ship a grey sea, with the shade or the bow wave that sets her on it. Battle/CardGround paints them (plain
 * C++, looked at in the cloud through each of the studio's cameras); this file hangs them on the stage.
 *
 * Part of the worn cards (tc.UI.WornCards, the row cardpaint): with that off, every picture is as it was. tc.UI.CardGround 0
 * takes the grounds alone away. The studio's lamp, lens and exposure are not touched, and nothing here casts a shadow, is
 * seen by the map's own camera or is asked for by a rule.
 */

namespace
{
	TAutoConsoleVariable<int32> CVarCardGround(
		TEXT("tc.UI.CardGround"), 1,
		TEXT("1 puts a muddy field behind the tanks, lorries and guns on the unit cards, a cloudy sky behind the aircraft and a sea behind the ships; 0: the studio's black, as before. Only with tc.UI.WornCards. Release 2."));

	void LaySheet(UProceduralMeshComponent* Mesh, int32 Section, const CardGround::Sheet& From, double Size, double Up, UMaterialInterface* Ink)
	{
		const size_t Many = From.Points();
		TArray<FVector> Points, Normals;
		TArray<FColor> Colours;
		TArray<int32> Triangles;
		Points.Reserve(static_cast<int32>(Many));
		Colours.Reserve(static_cast<int32>(Many));
		for (size_t K = 0; K < Many; ++K)
		{
			Points.Add(FVector(From.At[K * 3] * Size, From.At[K * 3 + 1] * Size, From.At[K * 3 + 2] * Size + Up));
			Colours.Add(FColor(From.Colour[K * 4], From.Colour[K * 4 + 1], From.Colour[K * 4 + 2], From.Colour[K * 4 + 3]));
		}
		// (all of it lit as if it lay face up, as the soldiers' sweep is, so that it takes the studio's day evenly)
		Normals.Init(FVector::UpVector, static_cast<int32>(Many));
		Triangles.Reserve(static_cast<int32>(From.Corners.size()));
		for (size_t T = 0; T + 2 < From.Corners.size(); T += 3)
		{
			// (the engine draws the side whose corners run the other way round: FMiniatureMesh::Face)
			for (const size_t Corner : { T, T + 2, T + 1 }) { Triangles.Add(static_cast<int32>(From.Corners[Corner])); }
		}
		Mesh->CreateMeshSection(Section, Points, Triangles, Normals, TArray<FVector2D>(), Colours, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(Section, Ink);
	}
}

bool ACampaignMapActor::IsCardGroundStyle()
{
	return IsWornCardStyle() && CVarCardGround.GetValueOnGameThread() != 0;
}

CardGround::Place CardStudio::PlaceFor(const FString& Model)
{
	FString Kind = Model;
	Model.Split(TEXT(":"), &Kind, nullptr);
	for (const TCHAR* const Other : { TEXT("Soldier"), TEXT("Rider"), TEXT("Pioneer"), TEXT("Alpine"), TEXT("Airborne"), TEXT("Chosen"), TEXT("Team"), TEXT("Civic"), TEXT("Target") })
	{
		if (Kind.IsEmpty() || Kind == Other)
		{
			return CardGround::Place::None;
		}
	}
	if (FMiniatureMesh::VehicleAloft(Kind) > 0.0)
	{
		return CardGround::Place::Sky;
	}
	// (the campaign's own ships have room for a hundred metres and more in the parade's row; the sea battles' come from their folder)
	return Kind.StartsWith(TEXT("Ships/")) || FMiniatureMesh::VehicleRoom(Kind) >= 100.0 ? CardGround::Place::Sea : CardGround::Place::Field;
}

CardGround::Place CardStudio::PlaceNow(const FString& Model)
{
	return ACampaignMapActor::IsCardGroundStyle() ? PlaceFor(Model) : CardGround::Place::None;
}

CardGround::Sheet CardStudio::UnderOf(CardGround::Place Of, const TArray<FVector>& Points, const TArray<int32>& Triangles, double Radius, double GroundZ)
{
	if ((Of != CardGround::Place::Field && Of != CardGround::Place::Sea) || Radius <= 0.0)
	{
		return CardGround::Sheet();
	}
	std::vector<float> At;
	At.reserve(static_cast<size_t>(Points.Num()) * 3);
	for (const FVector& Point : Points)
	{
		for (const double V : { Point.X, Point.Y, Point.Z - GroundZ }) { At.push_back(static_cast<float>(V / Radius)); }
	}
	std::vector<uint32_t> Corners;
	Corners.reserve(static_cast<size_t>(Triangles.Num()));
	for (const int32 Corner : Triangles) { Corners.push_back(static_cast<uint32_t>(Corner)); }
	return CardGround::Under(Of, At, Corners);
}

void ACampaignMapActor::PutAwayCardGround(UProceduralMeshComponent* Stage)
{
	if (UProceduralMeshComponent* Ground = Stage == ShowMesh ? ShowGround.Get() : PortraitGround.Get())
	{
		Ground->SetVisibility(false);
	}
}

void ACampaignMapActor::SetCardGround(UProceduralMeshComponent* Stage, const FString& Model, double Radius, double GroundZ, const CardGround::Sheet& Under)
{
	const CardGround::Place Of = CardStudio::PlaceNow(Model);
	if (!Stage || (Stage != PortraitMesh && Stage != ShowMesh) || Of == CardGround::Place::None || Radius <= 0.0)
	{
		return;
	}
	const bool bShow = Stage == ShowMesh;
	TObjectPtr<UProceduralMeshComponent>& Ground = bShow ? ShowGround : PortraitGround;
	if (!Ground)
	{
		// (made the first time a machine stands on that stage, as the soldiers' backdrop is: SetStudioBackdrop)
		UProceduralMeshComponent* Made = NewObject<UProceduralMeshComponent>(this, FName(bShow ? TEXT("ShowGround") : TEXT("PortraitGround")));
		Made->SetupAttachment(Root);
		Made->bUseAsyncCooking = false;
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCastShadow(false);
		Made->SetVisibleInSceneCaptureOnly(true);
		Made->RegisterComponent();
		if (USceneCaptureComponent2D* Camera = bShow ? ShowCamera.Get() : PortraitCamera.Get())
		{
			Camera->ShowOnlyComponents.Add(Made);
		}
		Ground = Made;
	}
	// The one behind her: each of the three painted once a stage, and the one wanted shown. It is as large as she is.
	const int32 Wanted = static_cast<int32>(Of) - 1;
	const FProcMeshSection* Had = Ground->GetProcMeshSection(Wanted);
	if (!Had || Had->ProcVertexBuffer.Num() == 0)
	{
		const double Began = FPlatformTime::Seconds();
		// (the way to the camera: ShootPortrait's PlaneFrom for an aircraft's picture, AimStudioCamera's From for all others)
		const double Over[3] = { -0.5, -0.72, 0.5 }, Quarter[3] = { -0.78, -0.5, 0.36 };
		LaySheet(Ground, Wanted, CardGround::Behind(Of, Of == CardGround::Place::Sky && !bShow ? Over : Quarter), 1.0, 0.0, StudioMaterial);
		UE_LOG(LogTheater, Display, TEXT("Card grounds: the %s for the %s made in %.0f ms"), Of == CardGround::Place::Sky ? TEXT("sky") : Of == CardGround::Place::Sea ? TEXT("sea") : TEXT("field"),
			bShow ? TEXT("turning picture") : TEXT("cards"), (FPlatformTime::Seconds() - Began) * 1000.0);
	}
	for (int32 Section = 0; Section < Ground->GetNumSections(); ++Section)
	{
		Ground->SetMeshSectionVisible(Section, Section == Wanted);
	}
	// (still while the showpiece turns: about the stage's own middle, a field's or a sea's floor under it where she stands)
	Ground->SetRelativeLocation(Stage->GetRelativeLocation() + FVector(0.0, 0.0, Of == CardGround::Place::Sky ? 0.0 : GroundZ));
	Ground->SetRelativeScale3D(FVector(Radius));
	Ground->SetVisibility(true);
	// What she stands in, on the stage with her, and a finger's breadth up her wheels.
	if (Under.Points() > 0)
	{
		LaySheet(Stage, Stage->GetNumSections(), Under, Radius, GroundZ + 0.003 * Radius, StudioMaterial);
	}
}
