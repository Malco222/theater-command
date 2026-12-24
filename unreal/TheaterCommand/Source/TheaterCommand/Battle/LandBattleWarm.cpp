// The paints of a land battle's own meshes drawn once as the field comes up, outside the picture (tc.Speed.WarmField,
// off as it comes: Campaign/TheaterSpeed.h).
//
// What it mends. The Mac makes a paint's shaders and its pipelines the first time a mesh wearing that paint is drawn.
// Unreal asks for them ahead for its own kinds of mesh as each is registered, a static mesh and its instanced copies
// among them; the game's procedural meshes are not of those kinds, so theirs are made in the frame that first draws
// one. On the Mac, 24 December 2026 (Vinnitsa, the engine's own frame recorder): nothing for the 34 s of the setup
// step; then, a second into the fight, as the first tree went over and threw its earth, five frames of 200 to 240 ms
// with 9 shaders of 2 paints and 11 pipelines made in them; 14 shaders more of 2 paints at the film's first close
// shot (0.4 s); and none after. A run whose film opened on a close shot, half a second in, had neither: the same work
// had been done while the field came up, where the picture stands still anyway.
//
// How. On the battle's first frame, and twice more in the frames after (the smoke's kit hangs its film's paints at the
// end of its own first frame), every procedural mesh the battle has made is looked through, and for each paint one of
// them wears a sheet is hung: a procedural mesh of its own, in that paint, with that mesh's shadow and custom depth.
// A sheet is two triangles of 2 mm, one 20 m behind the lens and one 40 m over it, so that its bounds hold the eye
// (Unreal then draws it in every pass, and never asks whether something hides it) while no picture holds either
// triangle. The paints of what is made only later are hung by name: a man near the eye, the marks of tracks and the
// shell holes, a vehicle that comes late. With them, as a knock-down makes them (LandBattleTopple.cpp, RaiseFelled):
// one fallen copy for each of the field's kinds of standing thing by its paints, and one plate of roots, two copies
// each a thousandth of their size in the same two places. The shelf goes with the eye, moved and turned as it is, so
// that what hangs behind and over the lens stays there; for its first frames it also steps a hand's breadth to one
// side and the other in turn (the picture's map of movement takes only what moved since the last frame). Once the
// frames come quick again it is taken down. The battle is not held for it, and nothing of it is in the picture.
//
// Its limits. A sheet is a procedural mesh as Unreal's plugin draws one. With tc.Speed.LeanPuffs, LeanTracks or
// StraightMesh on, the smoke, the tracks and the bodies are drawn by proxies of the game's own with points laid out
// their own way, and a pipeline goes by that layout too: whether the sheets spare those is for the Mac to say (the
// piece speed-warm-vin flown with them). And what the film's close shots first draw in a pass of their own (the
// depth of field's, a near shadow's) is spared only as far as the opening's eye asks for the same.

#include "Battle/LandBattle.h"

#include "Camera/CameraActor.h"
#include "Campaign/TheaterSpeed.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "CoreGlobals.h" // (GGameThreadTime, as the air battle's opening reads it)
#include "Engine/StaticMesh.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RenderTimer.h" // (GRenderThreadTime, as TheaterSpeed reads it)
#include "TheaterCommand.h"

/** (a name of its own, as AirParts has: the build may join this file to another) */
namespace LandWarm
{
	/** The shelf hangs so long at least and at most, seconds; and comes down once so many frames in a row were quick on
	 * both threads (the air battle's opening, AirParts::Warm*: the same bar). */
	constexpr double Least = 1.0;
	constexpr double Most = 8.0;
	constexpr int32 QuickWanted = 8;
	constexpr double QuickMs = 80.0;

	/** The frames it goes with the eye and moves; the last of the three looks through the meshes falls well inside. */
	constexpr int32 Moves = 12;
	constexpr int32 Looks[] = { 1, 4, 9 };

	/** A sheet's two triangles and a copy's two places in the eye's own frame, metres: behind and below the lens, and
	 * over it. Neither is in a picture of any width; the box round the two holds the eye. */
	const FVector Behind(-20.0, -6.0, -12.0);
	const FVector Over(3.0, 6.0, 40.0);
	constexpr double Size = 0.002;
	constexpr double CopySize = 1e-3;
	constexpr int32 CopiesMost = 16;

	/** The paint a mesh is drawn by: a dynamic instance draws by its parent's shaders, whatever numbers it carries. */
	static const UMaterialInterface* PaintOf(const UMaterialInterface* Ink)
	{
		while (const UMaterialInstanceDynamic* Own = Cast<const UMaterialInstanceDynamic>(Ink))
		{
			Ink = Own->Parent.Get();
		}
		return Ink;
	}
}

void ALandBattle::BeginWarmField()
{
	// (a battle before this one on the same actor: its shelf, had it not come down, goes with it)
	for (const TObjectPtr<UProceduralMeshComponent>& Old : WarmSheets)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	WarmSheets.Reset();
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Old : WarmCopies)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	WarmCopies.Reset();
	WarmPaints.Reset();
	WarmNames.Reset();
	bWarmBegun = bWarmDone = false;
	WarmFrames = WarmQuick = 0;
	WarmBegan = -1.0;
	WarmSlowest = 0.0;
	WarmAt = FVector::ZeroVector;
	WarmTurned = FRotator::ZeroRotator;
}

bool ALandBattle::WarmSheet(UMaterialInterface* Ink, bool bShade, bool bDepth)
{
	const UMaterialInterface* Paint = LandWarm::PaintOf(Ink);
	if (!Paint)
	{
		return false;
	}
	for (const FWarmPaint& Had : WarmPaints)
	{
		if (Had.Paint == Paint && Had.bShade == bShade && Had.bDepth == bDepth)
		{
			return false;
		}
	}
	WarmPaints.Add({ Paint, bShade, bDepth });
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), TEXT("LandWarmSheet")));
	Mesh->bUseAsyncCooking = false;
	Mesh->SetupAttachment(Root);
	Mesh->SetUsingAbsoluteLocation(true);
	Mesh->SetUsingAbsoluteRotation(true);
	Mesh->SetUsingAbsoluteScale(true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(bShade);
	Mesh->SetRenderCustomDepth(bDepth);
	Mesh->RegisterComponent();
	TArray<FVector> Points;
	TArray<int32> Triangles;
	const double Half = 0.5 * LandWarm::Size * UnitsPerMetre;
	for (const FVector& Where : { LandWarm::Behind, LandWarm::Over })
	{
		const FVector At = Where * UnitsPerMetre;
		const int32 First = Points.Num();
		Points.Append({ At + FVector(0.0, -Half, -Half), At + FVector(0.0, Half, -Half), At + FVector(0.0, 0.0, Half) });
		Triangles.Append({ First, First + 1, First + 2 });
	}
	TArray<FVector> Normals;
	Normals.Init(-FVector::ForwardVector, Points.Num());
	TArray<FVector2D> Places;
	Places.Init(FVector2D(0.5, 0.5), Points.Num());
	TArray<FColor> Colours;
	Colours.Init(FColor::White, Points.Num());
	Mesh->CreateMeshSection(0, Points, Triangles, Normals, Places, Colours, TArray<FProcMeshTangent>(), false);
	Mesh->SetMaterial(0, Ink);
	WarmSheets.Add(Mesh);
	WarmNames += FString::Printf(TEXT("%s%s%s%s"), WarmNames.IsEmpty() ? TEXT("") : TEXT(", "), *Paint->GetName(), bShade ? TEXT("") : TEXT(" (no shadow)"), bDepth ? TEXT(" (custom depth)") : TEXT(""));
	return true;
}

bool ALandBattle::WarmCopy(const UInstancedStaticMeshComponent* Like, bool bFelled)
{
	if (!Like || !Like->GetStaticMesh() || WarmCopies.Num() >= LandWarm::CopiesMost)
	{
		return false;
	}
	// (one for each pair of paints and each way with shadows: a fallen birch and a fallen ash are one to the Mac)
	const UMaterialInterface* Paint = LandWarm::PaintOf(Like->GetMaterial(0));
	const UMaterialInterface* Leaves = LandWarm::PaintOf(Like->GetNumMaterials() > 1 ? Like->GetMaterial(1) : nullptr);
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Had : WarmCopies)
	{
		if (Had && LandWarm::PaintOf(Had->GetMaterial(0)) == Paint && LandWarm::PaintOf(Had->GetNumMaterials() > 1 ? Had->GetMaterial(1) : nullptr) == Leaves
			&& Had->CastShadow == Like->CastShadow && Had->GetNumMaterials() == Like->GetNumMaterials())
		{
			return false;
		}
	}
	// (as RaiseFelled makes a fallen thing's copies, and LayThings the plates of roots)
	UInstancedStaticMeshComponent* Own = NewObject<UInstancedStaticMeshComponent>(this, MakeUniqueObjectName(this, UInstancedStaticMeshComponent::StaticClass(), bFelled ? TEXT("LandWarmFelled") : TEXT("LandWarmPlate")));
	Own->SetupAttachment(Root);
	Own->SetStaticMesh(Like->GetStaticMesh());
	for (int32 K = 0; K < Like->GetNumMaterials(); ++K)
	{
		Own->SetMaterial(K, Like->GetMaterial(K));
	}
	Own->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Own->SetCanEverAffectNavigation(false);
	if (bFelled)
	{
		Own->SetEvaluateWorldPositionOffset(false);
	}
	Own->SetCastShadow(Like->CastShadow);
	Own->SetCullDistances(Like->InstanceStartCullDistance, Like->InstanceEndCullDistance);
	Own->RegisterComponent();
	const FTransform Frame = Eye ? FTransform(Eye->GetActorRotation(), Eye->GetActorLocation()) : FTransform::Identity;
	for (const FVector& Where : { LandWarm::Behind, LandWarm::Over })
	{
		Own->AddInstance(FTransform(Frame.GetRotation(), Frame.TransformPosition(Where * UnitsPerMetre), FVector(LandWarm::CopySize)), true);
	}
	WarmCopies.Add(Own);
	return true;
}

void ALandBattle::WarmLook()
{
	// The paints of the meshes made by now: a vehicle's bodies and tracks, the smoke's kit, the clouds.
	TArray<UProceduralMeshComponent*> Meshes;
	GetComponents(Meshes);
	for (UProceduralMeshComponent* Mesh : Meshes)
	{
		if (!Mesh)
		{
			continue;
		}
		// (a body with only its far level has its second paint and no first: two empty places in a row end it)
		int32 Empty = 0;
		for (int32 K = 0; K < 24 && Empty < 2; ++K)
		{
			if (UMaterialInterface* Ink = Mesh->GetMaterial(K))
			{
				Empty = 0;
				WarmSheet(Ink, Mesh->CastShadow, Mesh->bRenderCustomDepth);
			}
			else
			{
				++Empty;
			}
		}
	}
	// And of those made only later: a man near the eye (MenMeshes), the marks of tracks, the shell holes and the dug
	// ground (the ground's own paint, on a mesh that moves no more than they do), a vehicle that comes late.
	WarmSheet(ManInk, true, false);
	WarmSheet(GroundInk, true, false);
	WarmSheet(TracksInk, bRutsShade, false);
	WarmSheet(SteelInk, true, false);
	// What a knock-down makes: a fallen copy of each kind that can go over, and a plate of roots. (The standing copies
	// are only read: who moves or hides one elsewhere than RaiseFelled leaves its shadow on the ground, tc.Speed.KeepShade.)
	for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& Standing : ToppleStanding)
	{
		WarmCopy(Standing.Get(), true);
	}
	WarmCopy(RootPlates, false);
}

void ALandBattle::WarmField(float DeltaSeconds)
{
	if (bWarmDone)
	{
		return;
	}
	if (!bWarmBegun)
	{
		bWarmBegun = true;
		if (!TheaterSpeed::WarmField() || !Eye || !Root)
		{
			bWarmDone = true;
			return;
		}
		WarmBegan = FPlatformTime::Seconds();
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(Land_WarmField);
	THEATER_SPEED_SCOPE(LandWarmField);
	++WarmFrames;
	// (the frame just ended as the speed log reads it, and as the air battle's opening does: WarmTick)
	const double FrameMs = 1000.0 * static_cast<double>(DeltaSeconds);
	const double GameMs = FPlatformTime::ToMilliseconds(GGameThreadTime);
	const double DrawMs = FPlatformTime::ToMilliseconds(GRenderThreadTime);
	WarmSlowest = FMath::Max(WarmSlowest, FMath::Max3(FrameMs, GameMs, DrawMs));
	const bool bQuick = FrameMs < LandWarm::QuickMs && GameMs < LandWarm::QuickMs && DrawMs < LandWarm::QuickMs;
	WarmQuick = bQuick ? WarmQuick + 1 : 0;
	bool bHungNew = false;
	for (const int32 Look : LandWarm::Looks)
	{
		if (WarmFrames == Look)
		{
			const int32 Had = WarmSheets.Num() + WarmCopies.Num();
			WarmLook();
			bHungNew = WarmSheets.Num() + WarmCopies.Num() > Had;
		}
	}
	// The shelf goes with the eye, so that what hangs behind and over the lens stays there however the eye is moved or
	// turned. For its first frames it also steps 4 cm to one side and the other in turn (the picture's map of movement
	// takes only what moved since the last frame); after them it moves only as the eye does, and under a still eye the
	// shadows kept under it stand.
	const bool bStep = WarmFrames <= LandWarm::Moves;
	const FRotator Turned = Eye->GetActorRotation();
	FVector At = Eye->GetActorLocation();
	if (bStep)
	{
		At += Eye->GetActorRightVector() * (((WarmFrames & 1) ? 0.04 : -0.04) * UnitsPerMetre);
	}
	if (bStep || bHungNew || !At.Equals(WarmAt, 0.5) || !Turned.Equals(WarmTurned, 0.01))
	{
		WarmAt = At;
		WarmTurned = Turned;
		const FTransform Frame(Turned, At);
		for (const TObjectPtr<UProceduralMeshComponent>& Mesh : WarmSheets)
		{
			if (Mesh)
			{
				Mesh->SetWorldLocationAndRotation(At, Turned);
			}
		}
		for (const TObjectPtr<UInstancedStaticMeshComponent>& Copies : WarmCopies)
		{
			if (!Copies)
			{
				continue;
			}
			int32 K = 0;
			for (const FVector& Where : { LandWarm::Behind, LandWarm::Over })
			{
				// (as KnockDown moves a thing going over)
				Copies->UpdateInstanceTransform(K++, FTransform(Frame.GetRotation(), Frame.TransformPosition(Where * UnitsPerMetre), FVector(LandWarm::CopySize)), true, false, true);
			}
			Copies->MarkRenderInstancesDirty();
		}
	}
	const double Hung = FPlatformTime::Seconds() - WarmBegan;
	if (Hung >= LandWarm::Most)
	{
		WarmFieldDone(TEXT("hung its longest"));
	}
	else if (WarmFrames > LandWarm::Moves + 2 && WarmQuick >= LandWarm::QuickWanted && Hung >= LandWarm::Least)
	{
		WarmFieldDone(TEXT("the frames quick again"));
	}
	// (tc.Speed.WarmTell 2, a measurement's tool: one still of the picture with every sheet hung and the stepping over,
	// LandBattleTell.cpp)
	if (!bWarmDone && WarmFrames == LandWarm::Moves + 1)
	{
		WarmStill();
	}
}

void ALandBattle::WarmFieldDone(const TCHAR* Why)
{
	if (bWarmDone)
	{
		return;
	}
	bWarmDone = true;
	const int32 Sheets = WarmSheets.Num(), Copies = WarmCopies.Num();
	for (const TObjectPtr<UProceduralMeshComponent>& Mesh : WarmSheets)
	{
		if (Mesh)
		{
			Mesh->DestroyComponent();
		}
	}
	WarmSheets.Reset();
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Old : WarmCopies)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	WarmCopies.Reset();
	WarmPaints.Reset();
	UE_LOG(LogTheater, Display, TEXT("Land battle: the opening hung %d sheets and %d fallen copies round the eye for %.2f s (%d frames, the slowest %.0f ms; %s), so that the fight finds their paints ready: %s. (tc.Speed.WarmField 0: none, as before)"),
		Sheets, Copies, WarmBegan >= 0.0 ? FPlatformTime::Seconds() - WarmBegan : 0.0, WarmFrames, WarmSlowest, Why, WarmNames.IsEmpty() ? TEXT("none") : *WarmNames);
	WarmNames.Reset();
}
