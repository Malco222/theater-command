// The air battle's clouds painted once, and sent only where there are puffs: tc.Speed.AirSkyOnce and tc.Speed.AirSkyTrim, both
// 0 as they come. The thread "Improve graphics while cutting waste", 25 December 2026, for Brian's "i dont want to compromise
// the graphics but finding ways to make it run smoother".
//
// The clouds of an air battle are one mesh, made once, that the graphics chip turns to the eye (LaySky's GS6, M_CloudTurned).
// Two things in it were work for nothing, and the land battle has had the cure for both since 23 and 24 December
// (tc.Speed.SkyTrim and tc.Speed.SkyOnce: LandBattle.cpp's TrimSky and LayTurnedClouds). The air battle, where clouds fill far
// more of the picture, had neither. Here they are, by the same engine-free parts (AirSky::Chip's PieceTriangles, PiecesLaid
// and AnySeen, which Tools/air_show/air_sky_chip_test and Tools/air_sky_lean check in the cloud):
//
//  - AirSkyOnce. The mesh holds both faces of every triangle, one straight after the other, and M_CloudTurned is seen from
//    both sides, so every dot of every puff was painted twice running: the same colour C at the same strength s over what lay
//    behind it, B, which leaves C (1 - (1 - s)^2) + B (1 - s)^2. One face painted once at 1 - (1 - s)^2 leaves the same, for
//    half the triangles and half the dots painted; the ink's "Twice" (1 as made) says which strength to paint at. That holds
//    wherever the eye stands, inside a cloud too: both faces are the same three points, so they cover the same dots.
//  - AirSkyTrim. The mesh has room for 6,000 puffs, 576,000 triangles, and all of it went to the chip every frame, though a
//    raid's sky lays 1,300 to 2,600 of them. Made in pieces of 400 slots in the slots' order, only the pieces that hold puffs
//    are drawn (the table is laid far to near from slot 0, so the empty slots are the last), and none at all in a frame
//    whose picture no puff can stand in (AnySeen: never no for one that shows).
//
// Both are live, as the land's are: turned while the battle stands, or while its world is held for a still, the mesh is laid
// again the same frame (a measurement's turns; never in play). With both 0 as the battle opens LaySky makes the mesh itself,
// as before, and nothing here lays or hides anything.
// Looks: none. Nothing the rules count reads any of it.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirSky.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TheaterCommand.h"

#include <vector>

namespace AirSkyLean
{
	static TAutoConsoleVariable<int32> CVarAirSkyOnce(
		TEXT("tc.Speed.AirSkyOnce"), 0,
		TEXT("0 (as it comes): an air battle's clouds hold both faces of every triangle and each puff is painted twice, as before. 1: one face, painted once at the strength of two coats, the same picture (needs M_CloudTurned made since 24 December 2026). Live."),
		ECVF_Default);
	static TAutoConsoleVariable<int32> CVarAirSkyTrim(
		TEXT("tc.Speed.AirSkyTrim"), 0,
		TEXT("0 (as it comes): the whole of an air battle's cloud mesh is drawn every frame, as before. 1: only its pieces that hold puffs, and none while no puff can stand in the picture, the same picture. Live."),
		ECVF_Default);

	static bool Once() { return CVarAirSkyOnce.GetValueOnGameThread() != 0; }
	static bool Trim() { return CVarAirSkyTrim.GetValueOnGameThread() != 0; }

	/** How long after the battle opens the mesh is never left out whole (seconds of the real clock), and how often the
	 * trim's count goes to the log. */
	static constexpr double HoldFor = 3.0;
	static constexpr double SayEvery = 30.0;
}

bool AAirBattle::SkyLeanOpen(UMaterialInstanceDynamic* Ink)
{
	// As LaySky makes the chip's mesh. True: the mesh is laid here, one face or in pieces, and LaySky makes none.
	// (a material made before tc.Speed.SkyOnce has no "Twice" and answers 0: it is given both faces, as before)
	bSkyOnceKnown = Ink && Ink->K2_GetScalarParameterValue(TEXT("Twice")) > 0.5f;
	bSkyOnceSaid = false;
	bSkyOneFace = false;
	bSkyPieces = false;
	SkyPiecesShown = 1;
	SkyLeanFrames = 0;
	SkyLeanBare = 0;
	SkyLeanBegan = FPlatformTime::Seconds();
	SkyLeanSaidAt = SkyLeanBegan;
	// (a paused world ticks no actor, so SkyLeanStep is not run from Tick; the engine's ticker still turns: a measurement's
	// held view shows the clouds as the switches then stand. Not paused: one question a frame. Gone with this actor, or
	// with the next sky laid.)
	const int32 Run = ++SkyLeanRun;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, Run](float)
	{
		if (Run != SkyLeanRun || !bSkyChip || !Clouds)
		{
			return false;
		}
		if (const UWorld* Around = GetWorld(); Around && Around->IsPaused())
		{
			SkyLeanStep();
		}
		return true;
	}), 0.0f);
	const bool bOne = bSkyOnceKnown && AirSkyLean::Once();
	if (AirSkyLean::Once() && !bSkyOnceKnown)
	{
		bSkyOnceSaid = true;
		UE_LOG(LogTheater, Warning, TEXT("Air battle sky: tc.Speed.AirSkyOnce is on, but this M_CloudTurned was made before it (run Tools/build_content.sh with TC_REBUILD=M_CloudTurned): every puff is painted twice, as before."));
	}
	if (!bOne && !AirSkyLean::Trim())
	{
		return false;
	}
	SkyLeanLay(AirSkyLean::Trim(), bOne, Ink);
	return true;
}

void AAirBattle::SkyLeanLay(bool bPieces, bool bOneFace, UMaterialInstanceDynamic* Ink)
{
	// The chip's one mesh, as LaySky makes it: every slot's points with the painter's triangles, each point's place round
	// its puff and its slot's texel in the table, all at the mesh's own middle (two a centimetre off, to give it a size).
	// bPieces: in sections of a few hundred slots, in the slots' order, so that those past the puffs laid need not be drawn
	// (SkyLeanStep); one mesh has one distance, so its sections are drawn in the order they are made, and the puffs still
	// lie far to near. bOneFace: the first face of each triangle alone. Neither: LaySky's own mesh, point for point.
	if (!Clouds || !Ink || !State.IsValid() || !State->SkyChip)
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_SkyLeanLay);
	const AirSky::Chip& Laid = *State->SkyChip;
	std::vector<float> RingPlaces, SlotPlaces;
	Laid.PointPlaces(RingPlaces, SlotPlaces);
	Clouds->ClearAllMeshSections();
	const int32 Sections = bPieces ? Laid.Pieces() : 1;
	size_t From = 0;
	int32 Faces = 0;
	for (int32 Section = 0; Section < Sections; ++Section)
	{
		const int32 Count = (bPieces ? Laid.SlotsIn(Section) : Laid.Room()) * Laid.PerPuff();
		TArray<FVector> Points;
		Points.Init(FVector::ZeroVector, Count);
		TArray<FVector2D> Rings, Slots;
		Rings.SetNum(Count);
		Slots.SetNum(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const size_t P = (From + static_cast<size_t>(Index)) * 2;
			Rings[Index] = FVector2D(RingPlaces[P], RingPlaces[P + 1]);
			Slots[Index] = FVector2D(SlotPlaces[P], SlotPlaces[P + 1]);
		}
		From += static_cast<size_t>(Count);
		if (Count > 1)
		{
			Points[0] = FVector(-1.0, -1.0, -1.0);
			Points[Count - 1] = FVector(1.0, 1.0, 1.0);
		}
		const std::vector<int> Made = bPieces ? Laid.PieceTriangles(Section, bOneFace)
			: bOneFace ? AirSky::Painter(Laid.Sides()).Triangles(Laid.Room(), true) : Laid.Triangles();
		TArray<int32> Triangles;
		Triangles.Reserve(static_cast<int32>(Made.size()));
		for (const int Index : Made)
		{
			Triangles.Add(Index);
		}
		Faces += Triangles.Num() / 3;
		TArray<FVector> Normals;
		Normals.Init(FVector::UpVector, Count);
		Clouds->CreateMeshSection(Section, Points, Triangles, Normals, Rings, Slots, TArray<FVector2D>(), TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		Clouds->SetMaterial(Section, Ink);
	}
	bSkyPieces = bPieces;
	bSkyOneFace = bOneFace;
	SkyPiecesShown = Sections;
	if (bSkyOnceKnown)
	{
		Ink->SetScalarParameterValue(TEXT("Twice"), bOneFace ? 0.0f : 1.0f);
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle sky: every puff painted %s (tc.Speed.AirSkyOnce); the clouds' mesh made in %d %s, %d triangles (tc.Speed.AirSkyTrim %s)."),
		bOneFace ? TEXT("once, at the strength of two coats") : TEXT("twice, as before"), Sections, Sections == 1 ? TEXT("piece") : TEXT("pieces"), Faces,
		bPieces ? TEXT("on: only the pieces that hold puffs are drawn") : TEXT("off: the whole of it is drawn, as before"));
}

void AAirBattle::SkyLeanStep()
{
	// Each frame, once the eye is aimed and jolted (nothing moves it after this), and after DrawSky has laid the table
	// again where its order had gone stale: the pieces drawn follow the puffs laid in that same frame.
	if (!bSkyChip || !Clouds || !CloudInk || !State.IsValid() || !State->SkyChip)
	{
		return;
	}
	// (the switches turned while the battle stands, as a measurement's turns do; never in play)
	const bool bWantOne = bSkyOnceKnown && AirSkyLean::Once();
	if (AirSkyLean::Once() && !bSkyOnceKnown && !bSkyOnceSaid)
	{
		bSkyOnceSaid = true;
		UE_LOG(LogTheater, Warning, TEXT("Air battle sky: tc.Speed.AirSkyOnce is on, but this M_CloudTurned was made before it (run Tools/build_content.sh with TC_REBUILD=M_CloudTurned): every puff is painted twice, as before."));
	}
	if (AirSkyLean::Trim() != bSkyPieces || bWantOne != bSkyOneFace)
	{
		SkyLeanLay(AirSkyLean::Trim(), bWantOne, CloudInk);
		SkyLeanFrames = 0;
		SkyLeanBare = 0;
		SkyLeanSaidAt = FPlatformTime::Seconds();
	}
	if (!bSkyPieces)
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_SkyLeanStep);
	const AirSky::Chip& Laid = *State->SkyChip;
	int32 Want = FMath::Min(Laid.Pieces(), Laid.PiecesLaid());
	const double Now = FPlatformTime::Seconds();
	// Asked of the eye as this frame's picture will be taken. Not in the battle's first seconds, nor while something other
	// than the battle's eye has the view.
	const APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (Want > 0 && Eye && Now - SkyLeanBegan > AirSkyLean::HoldFor && Controller && Controller->GetViewTarget() == Eye.Get())
	{
		double Aspect = 16.0 / 9.0;
		if (GEngine && GEngine->GameViewport)
		{
			FVector2D Size;
			GEngine->GameViewport->GetViewportSize(Size);
			Aspect = Size.X > 0.0 && Size.Y > 0.0 ? Size.X / Size.Y : Aspect;
		}
		// (the lens a twentieth wider than it is and a little more each way: the picture is shifted by parts of a dot from
		// frame to frame to smooth its edges, and its sides are rounded to whole dots)
		const double TanAcross = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(static_cast<double>(Eye->GetCameraComponent()->FieldOfView), 1.0, 170.0) * 0.5));
		const FVector At = Eye->GetActorLocation() / UnitsPerMetre;
		const FRotationMatrix Way(Eye->GetActorRotation());
		auto Field = [](const FVector& V) { return AirSky::Vec(V.Y, V.X, V.Z); };
		if (!Laid.AnySeen(Field(At), State->Sky.DriftAt(State->Show.AirNow()), Field(Way.GetScaledAxis(EAxis::X)), Field(Way.GetScaledAxis(EAxis::Y)), Field(Way.GetScaledAxis(EAxis::Z)),
			TanAcross * 1.05 + 0.01, TanAcross / Aspect * 1.05 + 0.01))
		{
			Want = 0;
		}
	}
	++SkyLeanFrames;
	SkyLeanBare += Want == 0 ? 1 : 0;
	for (int32 Piece = FMath::Min(Want, SkyPiecesShown); Piece < FMath::Max(Want, SkyPiecesShown); ++Piece)
	{
		Clouds->SetMeshSectionVisible(Piece, Piece < Want);
	}
	SkyPiecesShown = Want;
	// (the trim's count in the log every 30 s, so that a flight proves the switch acted)
	if (Now - SkyLeanSaidAt >= AirSkyLean::SayEvery)
	{
		UE_LOG(LogTheater, Log, TEXT("Air battle sky, %.0f s (tc.Speed.AirSkyTrim): %d of the mesh's %d pieces drawn, %d puffs laid of %d puffs' room; none drawn in %d frames of %d (no cloud in the picture); every puff painted %s."),
			Now - SkyLeanSaidAt, SkyPiecesShown, Laid.Pieces(), Laid.Laid(), Laid.Room(), SkyLeanBare, SkyLeanFrames, bSkyOneFace ? TEXT("once") : TEXT("twice"));
		SkyLeanSaidAt = Now;
		SkyLeanFrames = 0;
		SkyLeanBare = 0;
	}
}
