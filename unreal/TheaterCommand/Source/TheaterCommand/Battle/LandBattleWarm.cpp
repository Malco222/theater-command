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
//
// The twins (tc.Speed.WarmTwins, off as it comes; with the shelf alone). What was left with the shelf hung, Mac,
// 24 December 2026: the film's first close shot of men stood 115 ms and its first close shot of a vehicle 153 ms,
// each with one paint first drawn, a shader or two and a few pipelines made in the frames before the long one and six
// shaders more just after. Those paints are worn by instanced meshes, which are Unreal's own kind: it asks for their
// pipelines as each is registered. But the game is run from the editor's binary, where a paint's shaders for a kind
// of mesh come only when one is first drawn, so asking ahead finds nothing to make them from; and a kind no instance
// of which is in the opening's picture is first drawn in the fight. The men are such: a dressed man's nearer levels
// are instanced meshes of their own on M_LandCloth, made as the men are made and empty until a man stands 50 lines
// tall in the picture, and in the general's view all of them are drawn at the farthest level, on M_LandClothFar
// (Battle/LandCloth). So is what the field lays only near the eye, and a tree's nearest level with its boughs.
// With the switch on a look also goes through every instanced mesh the battle has made, drawn yet or not, and hangs
// one twin for each kind: two copies a thousandth of their size at the sheets' two places, in the kind's own mesh
// and paints, with its shadow, its custom depth, its moving or standing and its wind, as the kind's own maker set
// them. Kinds are told apart by those and by the layout of their mesh's points, for a pipeline goes by that too.
// While the shelf hangs the look is made again every few frames, since a live battle's men come with its first
// piece, and what is hung late is stepped as the first were. Its limits: a twin's mesh is drawn at its nearest level
// alone, and a kind made after the shelf is down has no twin.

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
#include "StaticMeshResources.h" // (a mesh's buffers, for the layout of its points: WarmTwin)
#include "TheaterCommand.h"
#include "UObject/UnrealType.h" // (a property reached by its name: WarmTwin)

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
	/** Twins of instanced kinds (tc.Speed.WarmTwins): never more than so many (a field's some hundred instanced meshes
	 * are a dozen or two of kinds), and with them asked for the battle's parts looked through again every so many
	 * frames while the shelf hangs. */
	constexpr int32 TwinsMost = 48;
	constexpr int32 TwinLooks = 8;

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
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Old : WarmTwins)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	WarmTwins.Reset();
	WarmTwinKeeps.Reset();
	WarmKinds.Reset();
	WarmTwinNames.Reset();
	bWarmTwins = bWarmTwinsMoving = false;
	WarmStepTo = LandWarm::Moves;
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

bool ALandBattle::WarmTwin(const UInstancedStaticMeshComponent* Like)
{
	if (!Like || WarmTwins.Num() >= LandWarm::TwinsMost)
	{
		return false;
	}
	// (its mesh as drawn is only read here; not held as const, so that the build does not hang on whether this engine's
	// getters of a buffer's layout are)
	UStaticMesh* Shape = Like->GetStaticMesh();
	FStaticMeshRenderData* Drawn = Shape ? Shape->GetRenderData() : nullptr;
	if (!Drawn || Drawn->LODResources.Num() == 0)
	{
		return false;
	}
	// (the shelf's own parts are no kinds of the battle's)
	for (const TArray<TObjectPtr<UInstancedStaticMeshComponent>>* Shelf : { &WarmCopies, &WarmTwins })
	{
		for (const TObjectPtr<UInstancedStaticMeshComponent>& Own : *Shelf)
		{
			if (Own.Get() == Like)
			{
				return false;
			}
		}
	}
	// Its kind, as the Mac tells kinds apart. The paints its nearest level's sections are drawn by, and whether any of
	// them throws a shadow there. How it is drawn: a part kept out of the picture for its shadow alone is drawn in the
	// shadows' passes only, and any other is taken as shown, hidden now or not (an empty one is hidden until something
	// is placed in it); its custom depth; whether the wind bends it, and whether that bending is written into the
	// picture's map of movement (tc.Speed.StillLeaves; reached by its name, as TellWindMotion reaches it); whether
	// decals fall on it. Whether it moves, and whether each instance's place a frame before is kept, which is drawn in
	// the pass of movement too: the men's (LandVat, LandCloth) and the far vehicles' pieces (LandCrowd) are made so,
	// and what those make the battle holds in VatKept, ClothKept and CrowdKept. And the layout of its mesh's points,
	// which a pipeline goes by: how many texture coordinates, how finely they and the tangents are kept, whether there
	// are colours.
	FStaticMeshLODResources& Nearest = Drawn->LODResources[0];
	FWarmKind Kind;
	bool bThrows = false;
	FString Named;
	for (const FStaticMeshSection& Section : Nearest.Sections)
	{
		bThrows |= Section.bCastShadow;
		const UMaterialInterface* Paint = LandWarm::PaintOf(Like->GetMaterial(Section.MaterialIndex));
		if (Paint && !Kind.Paints.Contains(Paint))
		{
			Kind.Paints.Add(Paint);
			Named += FString::Printf(TEXT("%s%s"), Named.IsEmpty() ? TEXT("") : TEXT(" + "), *Paint->GetName());
		}
	}
	if (Kind.Paints.Num() == 0)
	{
		return false;
	}
	const bool bShadeOnly = Like->bHiddenInGame && Like->bCastHiddenShadow;
	const bool bShade = Like->CastShadow && bThrows;
	const bool bMoves = Like->Mobility == EComponentMobility::Movable;
	const auto Holds = [Like](const TArray<TObjectPtr<UObject>>& Kept)
	{
		return Kept.ContainsByPredicate([Like](const TObjectPtr<UObject>& Held) { return Held.Get() == Like; });
	};
	const bool bKeeps = bMoves && !bShadeOnly && (Holds(ClothKept) || Holds(VatKept) || Holds(CrowdKept));
	static const FBoolProperty* const Writes = FindFProperty<FBoolProperty>(UStaticMeshComponent::StaticClass(), FName(TEXT("bWorldPositionOffsetWritesVelocity")));
	const bool bWindMoves = Writes ? Writes->GetPropertyValue_InContainer(Like) : true;
	uint32 Layout = static_cast<uint32>(Nearest.VertexBuffers.StaticMeshVertexBuffer.GetNumTexCoords()) & 15u;
	Layout |= Nearest.VertexBuffers.StaticMeshVertexBuffer.GetUseFullPrecisionUVs() ? 16u : 0u;
	Layout |= Nearest.VertexBuffers.StaticMeshVertexBuffer.GetUseHighPrecisionTangentBasis() ? 32u : 0u;
	Layout |= Nearest.bHasColorVertexData ? 64u : 0u;
	Kind.Ways = Layout | (bShade ? 256u : 0u) | (bShadeOnly ? 512u : 0u) | (Like->bRenderCustomDepth ? 1024u : 0u) | (bMoves ? 2048u : 0u) | (bKeeps ? 4096u : 0u)
		| (Like->bEvaluateWorldPositionOffset ? 8192u : 0u) | (Like->bReceivesDecals ? 16384u : 0u) | (Like->bCastShadowAsTwoSided ? 32768u : 0u)
		| (bWindMoves ? 65536u : 0u);
	for (const FWarmKind& Had : WarmKinds)
	{
		if (Had.Ways == Kind.Ways && Had.Paints == Kind.Paints)
		{
			return false;
		}
	}
	WarmKinds.Add(Kind);
	// (as the battle's own makers make an instanced mesh: LayThings, Battle/LandCloth, LandCrowd, LandVat)
	UInstancedStaticMeshComponent* Own = NewObject<UInstancedStaticMeshComponent>(this, MakeUniqueObjectName(this, UInstancedStaticMeshComponent::StaticClass(), TEXT("LandWarmTwin")));
	Own->SetupAttachment(Root);
	Own->SetStaticMesh(Shape);
	for (int32 K = 0; K < Like->GetNumMaterials(); ++K)
	{
		Own->SetMaterial(K, Like->GetMaterial(K));
	}
	Own->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Own->SetCanEverAffectNavigation(false);
	Own->SetEvaluateWorldPositionOffset(Like->bEvaluateWorldPositionOffset);
	Own->WorldPositionOffsetDisableDistance = Like->WorldPositionOffsetDisableDistance;
	// (laid as its kind's is, and only where the kind was told that the wind's bending is no movement: the men, the
	// vehicles and whatever else moves by the same means are never told, and neither are their twins; before the twin
	// is registered, so that no proxy is made twice)
	if (Writes && !bWindMoves)
	{
		Writes->SetPropertyValue_InContainer(Own, false);
	}
	Own->SetCastShadow(Like->CastShadow);
	Own->bCastShadowAsTwoSided = Like->bCastShadowAsTwoSided;
	Own->bReceivesDecals = Like->bReceivesDecals;
	Own->SetRenderCustomDepth(Like->bRenderCustomDepth);
	Own->SetCullDistances(Like->InstanceStartCullDistance, Like->InstanceEndCullDistance);
	if (Like->NumCustomDataFloats > 0)
	{
		// (the numbers a kind's paint reads of each instance: a twin's are all nought)
		Own->SetNumCustomDataFloats(Like->NumCustomDataFloats);
	}
	if (bMoves)
	{
		Own->SetMobility(EComponentMobility::Movable);
	}
	if (bKeeps)
	{
		// (set before the component is registered and never on a standing one, as LandVat's, LandCloth's and LandCrowd's)
		Own->SetHasPerInstancePrevTransforms(true);
	}
	if (bShadeOnly)
	{
		Own->SetHiddenInGame(true);
		Own->bCastHiddenShadow = true;
	}
	Own->RegisterComponent();
	const FTransform Frame = Eye ? FTransform(Eye->GetActorRotation(), Eye->GetActorLocation()) : FTransform::Identity;
	for (const FVector& Where : { LandWarm::Behind, LandWarm::Over })
	{
		Own->AddInstance(FTransform(Frame.GetRotation(), Frame.TransformPosition(Where * UnitsPerMetre), FVector(LandWarm::CopySize)), true);
	}
	WarmTwins.Add(Own);
	WarmTwinKeeps.Add(bKeeps);
	WarmTwinNames += FString::Printf(TEXT("%s%s%s%s%s%s"), WarmTwinNames.IsEmpty() ? TEXT("") : TEXT(", "), *Named, bShadeOnly ? TEXT(" (its shadow alone)") : bShade ? TEXT("") : TEXT(" (no shadow)"),
		Like->bRenderCustomDepth ? TEXT(" (custom depth)") : TEXT(""), bKeeps ? TEXT(" (moving)") : TEXT(""), Like->bEvaluateWorldPositionOffset ? TEXT("") : TEXT(" (no wind)"));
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
	// tc.Speed.WarmTwins: and a twin of every kind of instanced mesh made by now, whether one of the kind is drawn yet
	// or not (the men's nearer cloth, what is laid only near the eye, a tree's nearest level).
	if (bWarmTwins)
	{
		TArray<UInstancedStaticMeshComponent*> Kinds;
		GetComponents(Kinds);
		for (const UInstancedStaticMeshComponent* Kind : Kinds)
		{
			WarmTwin(Kind);
		}
	}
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
		bWarmTwins = TheaterSpeed::WarmTwins();
		WarmStepTo = LandWarm::Moves;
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
	// (with twins asked for, looked through again every few frames while it hangs: a live battle's men, and their
	// kinds with them, come with its first piece)
	bool bLook = bWarmTwins && WarmFrames > LandWarm::Moves && WarmFrames % LandWarm::TwinLooks == 0;
	for (const int32 Look : LandWarm::Looks)
	{
		bLook |= WarmFrames == Look;
	}
	bool bHungNew = false;
	if (bLook)
	{
		const int32 Had = WarmSheets.Num() + WarmCopies.Num() + WarmTwins.Num();
		WarmLook();
		bHungNew = WarmSheets.Num() + WarmCopies.Num() + WarmTwins.Num() > Had;
		if (bHungNew && WarmFrames > LandWarm::Looks[2])
		{
			// (what is hung late is stepped as the first were)
			WarmStepTo = WarmFrames + LandWarm::Moves;
		}
	}
	// The shelf goes with the eye, so that what hangs behind and over the lens stays there however the eye is moved or
	// turned. For its first frames it also steps 4 cm to one side and the other in turn (the picture's map of movement
	// takes only what moved since the last frame); after them it moves only as the eye does, and under a still eye the
	// shadows kept under it stand.
	const bool bStep = WarmFrames <= WarmStepTo;
	const FRotator Turned = Eye->GetActorRotation();
	FVector At = Eye->GetActorLocation();
	if (bStep)
	{
		At += Eye->GetActorRightVector() * (((WarmFrames & 1) ? 0.04 : -0.04) * UnitsPerMetre);
	}
	const bool bMoved = bStep || bHungNew || !At.Equals(WarmAt, 0.5) || !Turned.Equals(WarmTurned, 0.01);
	if (bMoved || bWarmTwinsMoving)
	{
		// (where the shelf hung a frame before, for the twins that keep such a place; the frame after its last move
		// they are told once that they stand)
		const FTransform Frame(Turned, At);
		const FTransform Was = bMoved && WarmFrames > 1 ? FTransform(WarmTurned, WarmAt) : Frame;
		WarmAt = At;
		WarmTurned = Turned;
		bool bKeeping = false;
		for (const TObjectPtr<UProceduralMeshComponent>& Mesh : WarmSheets)
		{
			if (Mesh)
			{
				Mesh->SetWorldLocationAndRotation(At, Turned);
			}
		}
		for (const TArray<TObjectPtr<UInstancedStaticMeshComponent>>* Shelf : { &WarmCopies, &WarmTwins })
		{
			for (int32 Nth = 0; Nth < Shelf->Num(); ++Nth)
			{
				UInstancedStaticMeshComponent* Copies = (*Shelf)[Nth].Get();
				if (!Copies)
				{
					continue;
				}
				if (Shelf == &WarmTwins && WarmTwinKeeps.IsValidIndex(Nth) && WarmTwinKeeps[Nth])
				{
					// (as LandCrowd's SetPlace: the engine's batch update is the one that takes the place a frame
					// before; both in the component's own frame)
					const FTransform& Home = Copies->GetComponentTransform();
					TArray<FTransform> Now, Before;
					for (const FVector& Where : { LandWarm::Behind, LandWarm::Over })
					{
						Now.Add(FTransform(Frame.GetRotation(), Frame.TransformPosition(Where * UnitsPerMetre), FVector(LandWarm::CopySize)).GetRelativeTransform(Home));
						Before.Add(FTransform(Was.GetRotation(), Was.TransformPosition(Where * UnitsPerMetre), FVector(LandWarm::CopySize)).GetRelativeTransform(Home));
					}
					Copies->BatchUpdateInstancesTransforms(0, Now, Before, false, false, false);
					Copies->MarkRenderInstancesDirty();
					bKeeping = true;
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
		bWarmTwinsMoving = bMoved && bKeeping;
	}
	const double Hung = FPlatformTime::Seconds() - WarmBegan;
	if (Hung >= LandWarm::Most)
	{
		WarmFieldDone(TEXT("hung its longest"));
	}
	else if (WarmFrames > WarmStepTo + 2 && WarmQuick >= LandWarm::QuickWanted && Hung >= LandWarm::Least)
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
	const int32 Twins = WarmTwins.Num();
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Old : WarmTwins)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	WarmTwins.Reset();
	WarmTwinKeeps.Reset();
	WarmKinds.Reset();
	bWarmTwinsMoving = false;
	WarmPaints.Reset();
	UE_LOG(LogTheater, Display, TEXT("Land battle: the opening hung %d sheets and %d fallen copies round the eye for %.2f s (%d frames, the slowest %.0f ms; %s), so that the fight finds their paints ready: %s. (tc.Speed.WarmField 0: none, as before)"),
		Sheets, Copies, WarmBegan >= 0.0 ? FPlatformTime::Seconds() - WarmBegan : 0.0, WarmFrames, WarmSlowest, Why, WarmNames.IsEmpty() ? TEXT("none") : *WarmNames);
	WarmNames.Reset();
	if (bWarmTwins)
	{
		UE_LOG(LogTheater, Display, TEXT("Land battle: the opening's shelf held %d twins of the battle's instanced kinds beside them, drawn yet or not: %s. (tc.Speed.WarmTwins 0: none, as before)"),
			Twins, WarmTwinNames.IsEmpty() ? TEXT("none") : *WarmTwinNames);
	}
	WarmTwinNames.Reset();
}
