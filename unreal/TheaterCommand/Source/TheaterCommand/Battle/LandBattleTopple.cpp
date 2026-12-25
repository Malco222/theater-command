// Hedges, trees and banks knocked down by what drives through them (release 2; Brian, 22 December: "when a tank or
// vechicle goes through a hedge row or tree knock it down"). The core, LandTopple, sweeps each moving vehicle's hull over
// the field's things and says what goes over, when and how; here its standing copy is put away among the field's many
// thousands and one of its own drawn in its place, falling, then lying there for the rest of the battle. A bank she comes
// to is torn as a hedge cutter tears it (TearBank, MakeBreaches's own). Looks only: nothing in any fight reads it.
//
// "-TheaterLandTrial=knockdown" turns it on (the ship list's "knockdown" row); without it nothing here is filled, asked or
// drawn. "-TheaterLandKnockDownCopies=N": how many of the field's great copies are touched in one frame (3).
// With "bigtrees" besides (its own row), the trees too thick for a vehicle stay up, and the rules' drill is told where they
// stand, so that it drives her round them (TrunksForTheRules).

#include "Battle/LandBattle.h"

#include "Battle/LandBattleState.h"
#include "Battle/LandCarpet.h"
#include "Campaign/TheaterSpeed.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Effects/BattleEffects.h"
#include "Engine/StaticMesh.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TheaterCommand.h"

#include <cmath>
#include <vector>

namespace
{
	/** The felled copies' squares, metres: each square's drawn at its own level of detail, and left out when it is out of
	 * the picture or past its kind's distance. */
	constexpr double FelledSquare = 160.0;

	/** How long the field's great copies may be worked on in one frame past the first of them, ms. */
	constexpr double FelledMsAFrame = 1.0;

	uint64 SquareKey(int32 Look, double X, double Y)
	{
		const uint16 Sx = static_cast<uint16>(FMath::Clamp(FMath::FloorToInt32(X / FelledSquare) + 0x4000, 0, 0xFFFF));
		const uint16 Sy = static_cast<uint16>(FMath::Clamp(FMath::FloorToInt32(Y / FelledSquare) + 0x4000, 0, 0xFFFF));
		return static_cast<uint64>(static_cast<uint32>(Look)) << 32 | static_cast<uint64>(Sx) << 16 | static_cast<uint64>(Sy);
	}

	/** A pose of the core's as the engine places a copy: the field's x and y swapped, in the place, the turns and the
	 * mesh's own sizes alike (LandParts::PlacedAt's own frame). */
	FTransform PlacedAs(const LandTopple::Pose& P, double U)
	{
		const FVector Toward = FVector(P.DirY, P.DirX, 0.0).GetSafeNormal(1e-9, FVector::ForwardVector);
		const FQuat Over(FVector::UpVector ^ Toward, P.Tilt);
		const FQuat About = FRotator(0.0, -FMath::RadiansToDegrees(P.Yaw), 0.0).Quaternion();
		return FTransform(Over * About, FVector(P.Y * U, P.X * U, P.Z * U), FVector(P.ScaleY, P.ScaleX, P.ScaleZ));
	}
}

double ALandBattle::TornGroundZ(double X, double Y) const
{
	const FLandBattleState& S = *State;
	double Z = S.Field ? S.Field->HeightAt(X, Y) : 0.0, Top = 0.0;
	if (S.Holes.TopAt(X, Y, Top) && (Top > Z || S.Holes.InCut(X, Y)))
	{
		Z = Top;
	}
	return Z;
}

bool ALandBattle::TearBank(double X, double Y, double Yaw, double Half, double Foot, int32 Through, bool bOver)
{
	FLandBattleState& S = *State;
	const LandField::Ground* FieldPtr = S.Field.get();
	LandCrater::Breach B;
	B.X = X;
	B.Y = Y;
	B.Yaw = Yaw;
	B.Half = Half;
	B.Foot = Foot;
	B.Through = Through;
	B.bOver = bOver;
	if (!FieldPtr || !S.Holes.AddBreach(B, [FieldPtr](double AtX, double AtY) { return FieldPtr->BankRise(AtX, AtY); }, "earth"))
	{
		return false;
	}
	++CutsTorn;
	const double Out = S.Holes.All().back().Out;
	// (bodies lying on the bank laid again on what is left of it; the grass over it and its spoil cleared)
	if (S.Men)
	{
		S.Men->Unsettle(X, Y, Out);
	}
	if (Carpet.IsValid())
	{
		Carpet->Mark(X, Y, Out + 0.5);
	}
	// (the earth she bursts out with: three low spurts thrown ahead of her across the gap)
	if (Effects)
	{
		const double Ca = std::cos(Yaw), Sa = std::sin(Yaw), OutX = -Sa * Through, OutY = Ca * Through;
		for (const double Along : { -0.6 * Half, 0.0, 0.6 * Half })
		{
			const double AtX = X + Ca * Along + OutX * (Foot + 0.3), AtY = Y + Sa * Along + OutY * (Foot + 0.3);
			Effects->Skip(World(AtX, AtY, TornGroundZ(AtX, AtY) + 0.2), WorldWay(OutX, OutY, 0.35).GetSafeNormal(), TEXT("earth"));
		}
	}
	return true;
}

void ALandBattle::BeginKnockDown()
{
	// (a battle before this one on the same actor: what it knocked down goes with it)
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Old : FelledCopies)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	FelledCopies.Reset();
	FelledBySquare.Reset();
	for (const FShadeWiper& Old : ShadeWipers)
	{
		if (UBoxComponent* Box = Old.Box.Get())
		{
			Box->DestroyComponent();
		}
	}
	ShadeWipers.Reset();
	ShadesWiped = 0;
	bKeepShade = TheaterSpeed::KeepShade();
	if (RootPlates)
	{
		RootPlates->DestroyComponent();
		RootPlates = nullptr;
	}
	ToppleSlots.Reset();
	ToppleStanding.Reset();
	FelledMoving.Reset();
	FelledWaiting.Reset();
	FelledSeen = BanksKnocked = FelledTrees = FelledBushes = FelledFences = FelledTold = 0;
	FelledMsMost = FelledToldAt = 0.0;
	if (!State.IsValid())
	{
		return;
	}
	State->Topple.Clear();
	if (!bKnockDown || !State->Field)
	{
		return;
	}
	const double Began = FPlatformTime::Seconds();
	const LandField::Ground& G = *State->Field;
	State->Topple.Begin(G, State->Life);
	// (the clutter after them, the grass and the corn, is laid round the eye and flattened by the ruts)
	const int32 Kinds = static_cast<int32>(LandField::Base::Tuft);
	ToppleSlots.SetNum(Kinds);
	for (int32 Kind = 0; Kind < Kinds; ++Kind)
	{
		ToppleSlots[Kind].SetNum(static_cast<int32>(G.Instances(static_cast<LandField::Base>(Kind)).size()));
	}
	UE_LOG(LogTheater, Display, TEXT("Land battle: %d hedge shrubs, trees, poles and fences can be knocked down (%.0f ms)"),
		static_cast<int32>(State->Topple.Things()), (FPlatformTime::Seconds() - Began) * 1000.0);
}

FString ALandBattle::TrunksForTheRules()
{
	if (!bBigTrees || !State.IsValid() || !State->Field)
	{
		return FString();
	}
	const double Began = FPlatformTime::Seconds();
	std::vector<LandTopple::Trunk> All;
	LandTopple::TrunksOf(*State->Field, State->Rec.Ground.W, State->Rec.Ground.H, 20.0, All);
	if (All.empty())
	{
		return FString();
	}
	// (a hedged country has some forty thousand: four plain numbers each, metres from the field's corner, to the centimetre)
	FString Out;
	Out.Reserve(static_cast<int32>(All.size()) * 24 + 2);
	Out.AppendChar(TEXT('['));
	int32 Big = 0;
	for (size_t K = 0; K < All.size(); ++K)
	{
		const LandTopple::Trunk& T = All[K];
		Out += FString::Printf(TEXT("%s%.2f,%.2f,%.2f,%.3f"), K ? TEXT(",") : TEXT(""), T.X, T.Y, T.Foot, T.Chest);
		Big += T.Chest > 0.15 ? 1 : 0;
	}
	Out.AppendChar(TEXT(']'));
	bTrunksKnown = true;
	UE_LOG(LogTheater, Display, TEXT("Land battle (live): %d trees' trunks handed to the rules, %d of them thicker than 30 cm (%d KB, %.0f ms)"),
		static_cast<int32>(All.size()), Big, Out.Len() / 1024, (FPlatformTime::Seconds() - Began) * 1000.0);
	return Out;
}

void ALandBattle::NoteStanding(int32 Kind, int32 Index, UInstancedStaticMeshComponent* Copies, int32 Slot)
{
	if (!ToppleSlots.IsValidIndex(Kind) || !ToppleSlots[Kind].IsValidIndex(Index))
	{
		return;
	}
	if (!Copies)
	{
		State->Topple.Leave(static_cast<LandField::Base>(Kind), static_cast<uint32_t>(Index));
		return;
	}
	if (ToppleStanding.Num() == 0 || ToppleStanding.Last().Get() != Copies)
	{
		ToppleStanding.Add(Copies);
	}
	ToppleSlots[Kind][Index] = { ToppleStanding.Num() - 1, Slot };
}

// The virtual shadow map keeps the shadows of what stands still and draws again only the pages something changed in. To
// Unreal the thousands of standing copies of a kind are one part, though: one of them changed, and the pages under every
// one of them are drawn again, and all of them every frame until the part has been left alone for a hundred frames
// (UpdateCachePrimitiveAsDynamic, r.Shadow.Virtual.Cache.FramesStaticThreshold), which in a fight is never. So the
// standing copies are told to say nothing of their changes (EShadowCacheInvalidationBehavior::Static, LayThings), and the
// one page or two under the felled one are wiped by hand: a part that comes into the field has the pages under its bounds
// drawn again, so a box that throws a shadow and has nothing to draw is set round the place where it stood. Used again
// elsewhere, the box leaves the field there and comes in here, and the place it left is drawn once more, which is
// harmless. Its bounds are the thing's as it stood, and the wind's bend beside them.
void ALandBattle::WipeShade(const UStaticMesh* Mesh, const FTransform& Stood)
{
	if (!Mesh)
	{
		return;
	}
	// (one left alone for some frames, so that the renderer has taken up its last coming in; else one more)
	constexpr uint64 RestFrames = 4;
	FShadeWiper* Free = nullptr;
	for (FShadeWiper& W : ShadeWipers)
	{
		if (W.Box.IsValid() && GFrameCounter - W.Frame >= RestFrames && (!Free || W.Frame < Free->Frame))
		{
			Free = &W;
		}
	}
	const FBox Of = Mesh->GetBoundingBox();
	FVector Half = Of.GetExtent() * Stood.GetScale3D().GetAbs();
	Half += FVector(0.5 * UnitsPerMetre + 0.05 * Half.Z);
	const FTransform At(Stood.GetRotation(), Stood.TransformPosition(Of.GetCenter()), Half);
	if (!Free)
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(this, MakeUniqueObjectName(this, UBoxComponent::StaticClass(), TEXT("LandShadeWiper")));
		Box->SetupAttachment(Root);
		Box->InitBoxExtent(FVector::OneVector);
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Box->SetGenerateOverlapEvents(false);
		Box->SetCanEverAffectNavigation(false);
		// (in the scene, with a shadow to throw, and never drawn: its lines only for one selected in the editor)
		Box->SetHiddenInGame(false);
		Box->bDrawOnlyIfSelected = true;
		Box->SetCastShadow(true);
		Box->bCastDynamicShadow = true;
		Box->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;
		Box->SetCullDistance(1.0f);
		Box->SetWorldTransform(At);
		Box->RegisterComponent();
		Free = &ShadeWipers.AddDefaulted_GetRef();
		Free->Box = Box;
	}
	else
	{
		Free->Box->SetWorldTransform(At);
		Free->Box->MarkRenderStateDirty();
	}
	Free->Frame = GFrameCounter;
	++ShadesWiped;
}

void ALandBattle::RaiseFelled(int32 Which)
{
	FLandBattleState& S = *State;
	const LandTopple::Fall F = S.Topple.Falls()[static_cast<size_t>(Which)];
	const FToppleSlot Stood = ToppleSlots[static_cast<int32>(F.Kind)][static_cast<int32>(F.Index)];
	UInstancedStaticMeshComponent* Standing = ToppleStanding[Stood.Look].Get();
	// Its standing copy put away where it stands: no size, its place kept, so the field's own tree of copies is changed in
	// place and not built again (the caller tells the renderer, once for all of them in these copies).
	FTransform Where;
	if (Standing->GetInstanceTransform(Stood.Slot, Where, true))
	{
		if (bKeepShade && Standing->CastShadow)
		{
			WipeShade(Standing->GetStaticMesh(), Where);
		}
		Where.SetScale3D(FVector(1e-3));
		Standing->UpdateInstanceTransform(Stood.Slot, Where, true, false, true);
	}
	S.Sight.Fell(F.X, F.Y);
	S.Topple.Shown(static_cast<size_t>(Which), S.Battle);
	// Its own copy, of the same mesh and paint, with those that fell near it.
	const uint64 Square = SquareKey(Stood.Look, F.X, F.Y);
	int32 In = -1;
	if (const int32* Found = FelledBySquare.Find(Square))
	{
		In = *Found;
	}
	else
	{
		UInstancedStaticMeshComponent* Own = NewObject<UInstancedStaticMeshComponent>(this, MakeUniqueObjectName(this, UInstancedStaticMeshComponent::StaticClass(), TEXT("LandFelled")));
		Own->SetupAttachment(Root);
		Own->SetStaticMesh(Standing->GetStaticMesh());
		for (int32 K = 0; K < Standing->GetNumMaterials(); ++K)
		{
			Own->SetMaterial(K, Standing->GetMaterial(K));
		}
		Own->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Own->SetCanEverAffectNavigation(false);
		// (the wind bends a thing by its height over its foot along its own axis: one that lies would swing along the ground)
		Own->SetEvaluateWorldPositionOffset(false);
		Own->SetCastShadow(Standing->CastShadow);
		Own->SetCullDistances(Standing->InstanceStartCullDistance, Standing->InstanceEndCullDistance);
		Own->RegisterComponent();
		In = FelledCopies.Add(Own);
		FelledBySquare.Add(Square, In);
	}
	FFelled Down;
	Down.Fall = Which;
	Down.Copies = In;
	const LandTopple::Fall& Now = S.Topple.Falls()[static_cast<size_t>(Which)];
	Down.Slot = FelledCopies[In]->AddInstance(PlacedAs(LandTopple::PoseAt(Now, S.Battle, S.Topple.Life()), UnitsPerMetre), true);
	if (Now.Plate > 0.0 && RootPlates)
	{
		Down.Plate = RootPlates->AddInstance(PlacedAs(LandTopple::PlateAt(Now, S.Battle, S.Topple.Life()), UnitsPerMetre), true);
	}
	FelledMoving.Add(Down);
	switch (Now.Goes)
	{
	case LandTopple::How::Tree:
	case LandTopple::How::Pole:
		++FelledTrees;
		break;
	case LandTopple::How::Fence:
		++FelledFences;
		break;
	default:
		++FelledBushes;
		break;
	}
	// (the earth its roots tear up, behind it as it goes over)
	if (Effects && Now.Plate > 0.0)
	{
		const FString Word = GroundWordAt(Now.X, Now.Y);
		for (const double Aside : { -0.5, 0.5 })
		{
			const double AtX = Now.X - Now.DirX * 0.7 * Now.Plate - Now.DirY * Aside * Now.Plate, AtY = Now.Y - Now.DirY * 0.7 * Now.Plate + Now.DirX * Aside * Now.Plate;
			Effects->Skip(World(AtX, AtY, TornGroundZ(AtX, AtY) + 0.1), WorldWay(-Now.DirX - Now.DirY * Aside, -Now.DirY + Now.DirX * Aside, 0.6).GetSafeNormal(), Word);
		}
	}
}

void ALandBattle::KnockDown()
{
	if (!bKnockDown || !State.IsValid() || !State->Topple.Begun() || !State->Armour)
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(Land_KnockDown);
	THEATER_SPEED_SCOPE(LandKnockDown);
	FLandBattleState& S = *State;
	// (before the battle is joined the player sets his blocks down where he likes: nothing is driven through)
	if (S.Rec.bSetup)
	{
		S.Topple.Forget();
		return;
	}
	const double Began = FPlatformTime::Seconds();
	// The vehicles as they are drawn this frame, swept from where they were: the banks they come to torn, then what they
	// meet struck.
	S.ToppleHulls.clear();
	const std::vector<LandKit::Vehicle>& All = S.Armour->Vehicles();
	for (size_t I = 0; I < All.size(); ++I)
	{
		const LandKit::Vehicle& V = All[I];
		if (V.Fade <= 0.0 || V.bDead)
		{
			continue;
		}
		const LandKit::Model& Look = V.Look();
		LandTopple::Hull H;
		H.Id = static_cast<int>(I);
		H.X = V.Root.At.X;
		H.Y = V.Root.At.Y;
		H.Heading = V.Heading;
		H.Speed = V.Speed;
		H.Fore = Look.HullHi.X;
		H.Aft = -Look.HullLo.X;
		H.Half = 0.5 * (Look.HullHi.Y - Look.HullLo.Y);
		H.bLight = Look.Kind == "gun";
		if (bTrunksKnown)
		{
			bool bTracks = false;
			for (const auto& B : Look.Bodies)
			{
				bTracks = bTracks || B.bTrack;
			}
			H.Push = LandTopple::PushesOver(bTracks, H.Fore + H.Aft, 2.0 * H.Half);
		}
		S.ToppleHulls.push_back(H);
	}
	LandTopple::Scene Scene;
	Scene.Under = [this](double X, double Y) { return TornGroundZ(X, Y); };
	Scene.Torn = [&S](double X, double Y)
	{
		double Z = 0.0;
		return S.Holes.BreachFloor(X, Y, Z);
	};
	// (a hedge cutter on her way through a bank tears it herself, when her teeth are through it: MakeBreaches)
	Scene.Kept = [this, &S](double X, double Y)
	{
		for (size_t K = 0; K < S.Rec.Cuts.size(); ++K)
		{
			const bool bTorn = CutStage.IsValidIndex(static_cast<int32>(K)) && CutStage[static_cast<int32>(K)] >= 2;
			if (!bTorn && std::hypot(S.Rec.Cuts[K].X - X, S.Rec.Cuts[K].Y - Y) < 3.0)
			{
				return true;
			}
		}
		return false;
	};
	Scene.Tear = [this](const LandTopple::Gap& Gap)
	{
		const bool bTorn = TearBank(Gap.X, Gap.Y, Gap.Yaw, Gap.Half, Gap.Foot, Gap.Through, true);
		BanksKnocked += bTorn ? 1 : 0;
		return bTorn;
	};
	S.Topple.Step(S.Battle, S.ToppleHulls, Scene);
	for (; FelledSeen < static_cast<int32>(S.Topple.Falls().size()); ++FelledSeen)
	{
		const LandTopple::Fall& F = S.Topple.Falls()[static_cast<size_t>(FelledSeen)];
		const int32 Kind = static_cast<int32>(F.Kind), Index = static_cast<int32>(F.Index);
		// (a kind whose mesh was not made is not drawn standing either)
		if (ToppleSlots.IsValidIndex(Kind) && ToppleSlots[Kind].IsValidIndex(Index) && ToppleSlots[Kind][Index].Look >= 0
			&& ToppleStanding[ToppleSlots[Kind][Index].Look].IsValid())
		{
			FelledWaiting.Add(FelledSeen);
		}
	}
	// The field's copies are some tens of thousands each, and to change one of them is to touch them all: a few a frame,
	// the first struck first, and with it every other that waits in the same copies. The core strikes ahead of her bow by
	// as much as this takes; a fall starts when its own copy is there.
	int32 CopiesMost = 3;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterLandKnockDownCopies="), CopiesMost);
	const double Swaps = FPlatformTime::Seconds();
	for (int32 Touched = 0; FelledWaiting.Num() > 0 && (Touched == 0 || (Touched < CopiesMost && (FPlatformTime::Seconds() - Swaps) * 1000.0 < FelledMsAFrame)); ++Touched)
	{
		const auto LookOf = [this, &S](int32 Which)
		{
			const LandTopple::Fall& F = S.Topple.Falls()[static_cast<size_t>(Which)];
			return ToppleSlots[static_cast<int32>(F.Kind)][static_cast<int32>(F.Index)].Look;
		};
		const int32 Look = LookOf(FelledWaiting[0]);
		TArray<int32> Later;
		for (const int32 Which : FelledWaiting)
		{
			if (LookOf(Which) == Look)
			{
				RaiseFelled(Which);
			}
			else
			{
				Later.Add(Which);
			}
		}
		ToppleStanding[Look]->MarkRenderInstancesDirty();
		FelledWaiting = MoveTemp(Later);
	}
	// Those going over, where they are now; at rest they are left as they lie.
	TSet<UInstancedStaticMeshComponent*> Moved;
	for (int32 K = FelledMoving.Num() - 1; K >= 0; --K)
	{
		const FFelled Down = FelledMoving[K];
		const LandTopple::Fall& F = S.Topple.Falls()[static_cast<size_t>(Down.Fall)];
		UInstancedStaticMeshComponent* Copies = FelledCopies[Down.Copies];
		Copies->UpdateInstanceTransform(Down.Slot, PlacedAs(LandTopple::PoseAt(F, S.Battle, S.Topple.Life()), UnitsPerMetre), true, false, true);
		Moved.Add(Copies);
		if (Down.Plate >= 0 && RootPlates)
		{
			RootPlates->UpdateInstanceTransform(Down.Plate, PlacedAs(LandTopple::PlateAt(F, S.Battle, S.Topple.Life()), UnitsPerMetre), true, false, true);
			Moved.Add(RootPlates);
		}
		if (LandTopple::StillAt(F, S.Battle, S.Topple.Life()))
		{
			FelledMoving.RemoveAtSwap(K);
		}
	}
	for (UInstancedStaticMeshComponent* Copies : Moved)
	{
		Copies->MarkRenderInstancesDirty();
	}
	// A tree landing beats the dust out of the ground all round its crown.
	S.ToppleThuds.clear();
	S.Topple.TakeThuds(S.Battle, S.ToppleThuds);
	if (S.Mix.DeepTrees.Any())
	{
		S.TreesDown.insert(S.TreesDown.end(), S.ToppleThuds.begin(), S.ToppleThuds.end()); // (row "deepsound": heard as they land)
	}
	int32 Spurts = 0;
	for (const LandTopple::Thud& T : S.ToppleThuds)
	{
		if (!Effects || T.Heavy <= 0.0)
		{
			continue;
		}
		const LandTopple::Fall& F = S.Topple.Falls()[static_cast<size_t>(T.Fall)];
		const FString Word = GroundWordAt(T.X, T.Y);
		const int32 Many = 3 + FMath::RoundToInt32(4.0 * T.Heavy);
		const double Round = FMath::Max(0.5, 0.7 * F.CrownRound), From = std::atan2(F.DirY, F.DirX);
		for (int32 K = 0; K < Many && Spurts < 12; ++K, ++Spurts)
		{
			// (the way it fell and to its two sides, none back along its trunk)
			const double A = From + (Many > 1 ? 2.2 * (2.0 * K / (Many - 1) - 1.0) : 0.0), C = std::cos(A), Sn = std::sin(A);
			const double AtX = T.X + C * Round, AtY = T.Y + Sn * Round;
			Effects->Skip(World(AtX, AtY, TornGroundZ(AtX, AtY) + 0.1), WorldWay(C, Sn, 0.3).GetSafeNormal(), Word);
		}
	}
	const double Ms = (FPlatformTime::Seconds() - Began) * 1000.0;
	FelledMsMost = FMath::Max(FelledMsMost, Ms);
	const int32 DownNow = FelledTrees + FelledBushes + FelledFences;
	if (DownNow + BanksKnocked > FelledTold && RealT - FelledToldAt >= 10.0)
	{
		int32 Largest = 0;
		for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& Standing : ToppleStanding)
		{
			Largest = FMath::Max(Largest, Standing.IsValid() ? Standing->GetInstanceCount() : 0);
		}
		UE_LOG(LogTheater, Display, TEXT("Land battle: driven through so far, battle %.0f s: %d trees and poles, %d hedge shrubs and bushes, %d fences and gates down, %d banks torn; drawn by %d copies of their own (%d waiting, %d falling), the field's largest copies %d; the longest frame of it %.2f ms; %d shadows wiped by %d boxes (tc.Speed.KeepShade %d)"),
			S.Battle, FelledTrees, FelledBushes, FelledFences, BanksKnocked, FelledCopies.Num(), FelledWaiting.Num(), FelledMoving.Num(), Largest, FelledMsMost, ShadesWiped, ShadeWipers.Num(), bKeepShade ? 1 : 0);
		FelledTold = DownNow + BanksKnocked;
		FelledToldAt = RealT;
		FelledMsMost = 0.0;
	}
}
