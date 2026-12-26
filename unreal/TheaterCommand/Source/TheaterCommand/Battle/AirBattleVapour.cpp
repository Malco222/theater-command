// The high bombers' trails in the scene (release 2, the row "flyGrandTrails"; AIR-SCENE.md item 181). Brian, 25 December 2026:
// "i want the air battles to be grand and epic feeling", "how about vapor trails for bombers at high levels".
//
// What a trail is and how it is drawn stands in Battle/AirVapour (engine-free) and Battle/AirVapourChip.inl (a dot of it, on the
// graphics chip: the material M_AirVapour, Tools/build_content.py). Here:
//  - TrailsFly, after EVERY S.Show.Advance: where each trailing aircraft is, so that a flight of minutes under a black frame
//    leaves the same trail as one that was watched;
//  - TrailsBuild, once the frame's eye is set: the ribbons for that eye, laid on a worker straight in the chip's own format;
//  - TrailsShow, at the frame's end: they are sent, one mesh (UTheaterPuffMesh, the effects kit's lean one).
// The effects kit's own contrails (item 64) stay out while this is on, and come back whole where M_AirVapour is missing.
// Looks only: nothing the rules count reads any of it. Off (-TheaterAirNoGrandTrails), nothing here runs.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirSky.h"
#include "Battle/AirVapour.h"
#include "Battle/LandLive.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Campaign/CampaignTextures.h"
#include "Effects/TheaterPuffMesh.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TheaterCommand.h"

#include <algorithm>
#include <cmath>
#include <vector>

/** How white they are against the clouds of the day (1: as the clouds' own sunlit tops). */
static TAutoConsoleVariable<float> TrailBright(TEXT("tc.Battle.TrailBright"), 1.0f,
	TEXT("How bright the high bombers' vapor trails are (the row flyGrandTrails); 1 as drawn."));
/** How thick they are; 0 draws none. */
static TAutoConsoleVariable<float> TrailThick(TEXT("tc.Battle.TrailThick"), 1.0f,
	TEXT("How solid the high bombers' vapor trails are (the row flyGrandTrails); 1 as drawn, 0 none."));

/** The most ribbon pieces a frame: about 8,000 are asked for with 48 B-17s, 24 Mustangs and their enemies in one view. */
static constexpr int32 RibbonRoom = 12000;

void AAirBattle::TrailsRead()
{
	FAirBattleState& S = *State;
	S.GrandTrailsOn = 0;
	S.Ribbons.Clear();
	S.RibbonKeys.clear();
	S.RibbonSeen.clear();
	S.RibbonAt = -1.0;
	bTrailsDrawn = false;
	if (TrailMesh)
	{
		TrailMesh->SetVisibility(false); // (a battle begun before, on this scene)
	}
	if (S.VapourOn != 1 || !FLandLive::RuleNow(TEXT("flyGrandTrails")))
	{
		return;
	}
	UMaterialInterface* Own = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_AirVapour.M_AirVapour"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Own)
	{
		UE_LOG(LogTheater, Warning, TEXT("Air battle: \"Vapor trails from every engine\" (flyGrandTrails) is on, but M_AirVapour is missing (run Tools/build_content.sh): the effects kit's own contrails are drawn, as before."));
		return;
	}
	if (!TrailSheet)
	{
		// (the lumps they are torn by: plain numbers, made by arithmetic alone, once a scene)
		std::vector<uint8_t> Made;
		AirVapour::MakeSheet(Made);
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(AirVapour::SheetWide * AirVapour::SheetLong);
		for (int32 I = 0; I < Pixels.Num(); ++I)
		{
			const uint8_t* C = &Made[static_cast<size_t>(I) * 4];
			Pixels[I] = FColor(C[0], C[1], C[2], C[3]);
		}
		TrailSheet = CampaignTextures::Create(AirVapour::SheetWide, AirVapour::SheetLong, Pixels, false, true, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("AirTrailSheet")));
	}
	if (!TrailMesh)
	{
		// One mesh in the world's own places (as the effects kit's is), never in shadow or collision, with room for so
		// many pieces of ribbon of four points; what is in them comes with each frame.
		UTheaterPuffMesh* Mesh = NewObject<UTheaterPuffMesh>(this, MakeUniqueObjectName(this, UTheaterPuffMesh::StaticClass(), TEXT("AirTrails")));
		Mesh->bUseAsyncCooking = false;
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetupAttachment(Root);
		Mesh->SetUsingAbsoluteLocation(true);
		Mesh->SetUsingAbsoluteRotation(true);
		Mesh->SetUsingAbsoluteScale(true);
		Mesh->RegisterComponent();
		Mesh->SetWorldTransform(FTransform::Identity);
		TArray<FVector> Points;
		Points.SetNumZeroed(RibbonRoom * 4);
		TArray<int32> Triangles;
		Triangles.Reserve(RibbonRoom * 6);
		for (int32 Quad = 0; Quad < RibbonRoom; ++Quad)
		{
			const int32 A = Quad * 4;
			Triangles.Append({ A, A + 1, A + 2, A, A + 2, A + 3 });
		}
		Mesh->CreateMeshSection(0, Points, Triangles, TArray<FVector>(), TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		Mesh->SetVisibility(false);
		TrailMesh = Mesh;
	}
	TrailInk = UMaterialInstanceDynamic::Create(Own, this);
	TrailInk->SetTextureParameterValue(TEXT("Sheet"), TrailSheet);
	TrailMesh->SetMaterial(0, TrailInk);
	S.Ribbons.Begin(S.Sky.Sky.CoverLaid(), AirSky::Wind);
	S.Ribbons.Is.MostQuads = RibbonRoom;
	S.GrandTrailsOn = 1;
	UE_LOG(LogTheater, Display, TEXT("Air battle: \"Vapor trails from every engine\" (flyGrandTrails) on: from %.0f m up, each hangs %.0f s (cover %.2f)."),
		S.Show.TrailM, S.Ribbons.Life(), S.Sky.Sky.CoverLaid());
}

void AAirBattle::TrailsFly()
{
	FAirBattleState& S = *State;
	if (S.GrandTrailsOn != 1)
	{
		return;
	}
	const double Now = S.Show.AirNow();
	// (the clock sought back: the sky as it was then is not known, so it begins afresh, as a battle does)
	if (Now < S.RibbonAt - 0.5)
	{
		S.Ribbons.Clear();
		S.RibbonKeys.clear();
		S.RibbonSeen.clear();
	}
	else if (Now == S.RibbonAt)
	{
		return; // (the clock stands)
	}
	S.RibbonAt = Now;
	std::vector<int> Trailing;
	for (const AirShow::PlaneOut& P : S.Show.Planes())
	{
		if (!P.bShown)
		{
			continue;
		}
		// (one that is met on its way, high and level, has flown there: its trail is behind it already)
		const bool bMet = S.RibbonSeen.insert(P.Key).second && std::fabs(P.Pitch) < 4.0 && std::fabs(P.Bank) < 8.0;
		if (P.bFalling || P.bOnGround)
		{
			continue;
		}
		// (with a hold under the height for one that trailed the step before, so that one flying at the height itself does
		// not blink: AirVapour::HoldM)
		const bool bHeld = P.Vapour <= 0.0 && S.Show.TrailM > 0.0 && P.At.Z > S.Show.TrailM - AirVapour::HoldM
			&& std::binary_search(S.RibbonKeys.begin(), S.RibbonKeys.end(), P.Key);
		if (P.Vapour <= 0.0 && !bHeld)
		{
			continue;
		}
		const std::pair<std::string, bool> Which(P.Model, P.bFighter);
		auto Shape = S.VapourEngines.find(Which);
		if (Shape == S.VapourEngines.end())
		{
			Shape = S.VapourEngines.emplace(Which, AirShow::ShapeOf(P.Model, P.bFighter).Engines).first;
		}
		AirShow::Vec Live[4];
		int32 Many = 0;
		for (size_t Engine = 0; Engine < Shape->second.size() && Many < 4; ++Engine)
		{
			if (std::find(P.DeadEngines.begin(), P.DeadEngines.end(), static_cast<int>(Engine) + 1) == P.DeadEngines.end())
			{
				Live[Many++] = Shape->second[Engine];
			}
		}
		S.Ribbons.Fly(P.Key, Now, P.At, P.Heading, P.Pitch, P.Bank, P.Speed, P.Span, Live, Many,
			bHeld ? AirVapour::HeldStrength : P.Vapour, P.bFighter, bMet);
		Trailing.push_back(P.Key);
	}
	std::sort(Trailing.begin(), Trailing.end());
	S.RibbonKeys.swap(Trailing);
	S.Ribbons.Step(Now);
}

void AAirBattle::TrailsBuild()
{
	if (State->GrandTrailsOn != 1 || !Eye || !TrailMesh || bTrailsBuilding)
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_TrailsBegin);
	const FVector At = Eye->GetActorLocation() / UnitsPerMetre;
	const FRotationMatrix Turned(Eye->GetActorRotation());
	const auto Own = [](const FVector& V) { return AirShow::Vec(V.Y, V.X, V.Z); }; // (World's way round, back again)
	AirVapour::Eye Seen;
	Seen.At = Own(At);
	Seen.Forward = Own(Turned.GetUnitAxis(EAxis::X));
	Seen.Right = Own(Turned.GetUnitAxis(EAxis::Y));
	Seen.Up = Own(Turned.GetUnitAxis(EAxis::Z));
	FVector2D Size(1600.0, 900.0);
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(Size);
	}
	// (a little past the picture's edge, for the jolt a close view's eye may still take this frame)
	Seen.HalfAcross = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(static_cast<double>(Eye->GetCameraComponent()->FieldOfView), 2.0, 160.0) * 0.5)) * 1.06;
	Seen.HalfUp = Seen.HalfAcross * FMath::Clamp(Size.Y / FMath::Max(1.0, Size.X), 0.2, 2.0);
	const AirSky::Vec Sun = State->SkyPlace.Sun;
	TrailFrame = TrailMesh->Spare();
	bTrailsBuilding = true;
	TrailsBuilding = UE::Tasks::Launch(TEXT("Air battle: the vapor trails"), [Keep = State, Frame = TrailFrame, Seen, Sun, Now = State->Show.AirNow(), Units = static_cast<double>(UnitsPerMetre)]()
	{
		const int32 Own = Keep->Ribbons.Build(Now, Seen);
		// (the row "flyTipVapor", item 214: the wisps off the wingtips after them, the nearest things in it; off, none)
		std::vector<AirVapour::Corner> Tips;
		const int32 Quads = Own + (Keep->bTipVapor ? Keep->Wisps.Build(Now, Seen, Tips, RibbonRoom - Own) : 0);
		Frame->Open(Quads, 4, true);
		const std::vector<AirVapour::Corner>& Corners = Keep->Ribbons.Corners();
		FBox Round(ForceInit);
		for (int32 Quad = 0; Quad < Quads; ++Quad)
		{
			const AirVapour::Corner* Four = Quad < Own ? &Corners[static_cast<size_t>(Quad) * 4] : &Tips[static_cast<size_t>(Quad - Own) * 4];
			const double Base = AirVapour::BaseOf(Four[0]);
			for (int32 K = 0; K < 4; ++K)
			{
				const int32 Point = Quad * 4 + K;
				const AirVapour::Corner& C = Four[K];
				const FVector Place(C.At.Y * Units, C.At.X * Units, C.At.Z * Units);
				Round += Place;
				Frame->Places[Point] = FVector3f(Place);
				Frame->Colours[Point] = FColor::White;
				float N[8];
				AirVapour::Numbers(C, Base, Seen.At, Sun, N);
				for (int32 Film = 0; Film < 4; ++Film)
				{
					Frame->Films[Point * 4 + Film] = FVector2DHalf(N[Film * 2], N[Film * 2 + 1]);
				}
			}
		}
		Frame->Round = Round;
	});
}

void AAirBattle::TrailsShow()
{
	if (!bTrailsBuilding)
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(AirBattle_TrailsEnd);
	TrailsBuilding.Wait();
	TrailsBuilding = UE::Tasks::FTask();
	bTrailsBuilding = false;
	const FTheaterPuffFrameRef Frame = MoveTemp(TrailFrame);
	TrailFrame.Reset();
	const bool bAny = Frame.IsValid() && Frame->Puffs > 0;
	if (!bAny && !bTrailsDrawn)
	{
		return; // (none last frame either)
	}
	// (once there are any the mesh stands, and an empty frame draws nothing: hidden and shown again it would be made anew)
	TrailMesh->Send(Frame, Frame->Round, RibbonRoom);
	if (!bAny)
	{
		bTrailsDrawn = false;
		return;
	}
	bTrailsDrawn = true;
	if (!TrailMesh->IsVisible())
	{
		TrailMesh->SetVisibility(true);
	}
	// (its white is the clouds' own: their sunlit tops are the paint's white times their ink's 1.3 (LaySky); a trail's lit
	// side comes a shade under it, warm where the sun strikes and blue where only the sky does)
	const float White = 1.3f * TrailBright.GetValueOnGameThread() * (State->Board.bNight ? 0.13f : 1.0f);
	TrailInk->SetVectorParameterValue(TEXT("SunInk"), FLinearColor(0.836f * White, 0.742f * White, 0.631f * White, 1.0f));
	TrailInk->SetVectorParameterValue(TEXT("SkyInk"), FLinearColor(0.139f * White, 0.189f * White, 0.270f * White, 1.0f));
	TrailInk->SetScalarParameterValue(TEXT("Thickness"), FMath::Max(0.0f, TrailThick.GetValueOnGameThread()));
	// (behind the air fight's own smoke and discs, over the clouds they hang above, under them seen from below: DrawSky's order)
	const int32 Order = SkyOrder == 2 ? -31 : -2;
	if (TrailMesh->TranslucencySortPriority != Order)
	{
		TrailMesh->SetTranslucentSortPriority(Order);
	}
}
